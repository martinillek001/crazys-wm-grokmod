/*
 * Copyright 2019-2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "cScreenGameConfig.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <tinyxml2.h>
#include "CLog.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/pregnancy.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include "utils/string.hpp"
#include "xml/util.h"

namespace settings {
    extern const char* USER_ANTIPREG;
    extern const char* USER_HOROSCOPE;
}

namespace {
    const char* const GROUPS[] = {"user", "initial", "money", "tax", "world", "slave_market", "gang", "pregnancy", "player", "interact", "balancing"};

    /// The first may not be more than the second.
    const std::pair<const char*, const char*> RANGES[] = {
            {"gang.min_start_members", "gang.max_start_members"}, {"gang.min_weekly_new", "gang.max_weekly_new"}, {"gang.min_rival_members", "gang.max_rival_members"},
            {"gang.min_rival_skill", "gang.max_rival_skill"}, {"slave_market.min_weekly_new", "slave_market.max_weekly_new"}, {"tax.minimum", "tax.rate"}};

    std::string group_of(const std::string& key) { return key.substr(0, key.find('.')); }

    bool is_accommodation(const std::string& key) { return starts_with(key, "user.accommodation."); }

    std::string unit_of(const std::string& key)
    {
        if(starts_with(key, "user.house_percent.")) return "%";
        if(starts_with(key, "pregnancy.duration.")) return "weeks";
        if(starts_with(key, "money.cost.") || key == "initial.gold" || key == "gang.weapon_upgrade_cost") return "gold";
        if(key == "gang.wages_factor" || key == "pregnancy.good_sex_factor") return "times";
        return "";
    }

    std::string text_of(const settings_value_t& value)
    {
        if(const auto* flag = std::get_if<bool>(&value)) return *flag ? "1" : "0";
        if(const auto* whole = std::get_if<sIntWithBounds>(&value)) return std::to_string(whole->value);
        if(const auto* number = std::get_if<float>(&value)) return cSettingsPage::number_text(*number);
        if(const auto* percent = std::get_if<sPercent>(&value)) return cSettingsPage::number_text(percent->as_percentage());
        if(const auto* text = std::get_if<std::string>(&value)) return *text;
        return "";
    }
}

std::pair<std::string, std::string> cScreenGameConfig::heading_of(const std::string& group)
{
    static const std::map<std::string, std::pair<std::string, std::string>> HEADINGS{
            {"initial",      {"Starting conditions", "What you begin the game with"}},
            {"gang",         {"Gangs", "Your gangs, those you can hire and those of your rivals"}},
            {"user",         {"House rules", "How you treat your girls by default, and what the game tells you"}},
            {"slave_market", {"Slave market", "Who is for sale"}},
            {"world",        {"World and encounters", "What happens around your buildings"}},
            {"pregnancy",    {"Pregnancy", "How likely it is, and how long it takes"}},
            {"tax",          {"Taxes", "What the city takes"}},
            {"money",        {"Money and prices", "What things cost, and what you get for what you sell"}},
            {"player",       {"Your time", "What you can do in a week"}},
            {"interact",     {"Dungeon", "Torture and discipline"}},
            {"balancing",    {"Recovery", "How fast girls recover"}},
    };
    const auto found = HEADINGS.find(group);
    return found == HEADINGS.end() ? std::pair<std::string, std::string>{} : found->second;
}

cScreenGameConfig::cScreenGameConfig(bool use_in_game_mode) :
    cSettingsPage(use_in_game_mode ? "UserSettings" : "GameSetup"), m_InGameMode(use_in_game_mode) {}

std::vector<cSettingsPage::sGroup> cScreenGameConfig::groups() const
{
    std::vector<sGroup> groups;
    for(const char* key : GROUPS) {
        if(m_InGameMode && key != std::string("user") && key != std::string("world")) continue;
        const auto [name, text] = heading_of(key);
        groups.push_back({key, name, text});
    }
    return groups;
}

std::vector<cSettingsPage::sSetting> cScreenGameConfig::read()
{
    m_Rules = dynamic_cast<cGameSettings&>(g_Game->settings());
    return shown();
}

std::vector<cSettingsPage::sSetting> cScreenGameConfig::shown() const
{
    const cGameSettings normal;
    auto rules = m_Rules.list_all_settings();
    std::sort(rules.begin(), rules.end(), [](const auto* a, const auto* b) { return a->place < b->place; });
    std::vector<sSetting> result;
    for(const auto* rule : rules) {
        const std::string key = rule->tag;
        // the others can be changed only before the game
        if(m_InGameMode && !starts_with(key, "user.") && !starts_with(key, "world.encounter.")) continue;
        sSetting setting{key, group_of(key), rule->name, rule->description};
        setting.value = text_of(rule->value);
        setting.normal = text_of(normal.get_value(rule->tag));
        setting.unit = unit_of(key);
        if(key == settings::USER_ANTIPREG) {
            setting.kind = EKind::CHOICE;
            for(auto mode : {EAntiPregMode::PER_GIRL, EAntiPregMode::ALL_ON, EAntiPregMode::ALL_OFF}) {
                setting.options.push_back({anti_preg_mode_name(mode), anti_preg_mode_name(mode)});
            }
        } else if(key == settings::USER_HOROSCOPE) {
            setting.kind = EKind::CHOICE;
            setting.options = {{"1", "Western"}, {"2", "Hindu"}};
            if(setting.value == "0") setting.value = "1";       // older games; it always meant the same
        } else if(const auto* whole = std::get_if<sIntWithBounds>(&rule->value)) {
            setting.kind = EKind::NUMBER;
            setting.min = whole->Min;
            setting.max = whole->Max;
            setting.slider = whole->Min == 0 && whole->Max == 100;
            const int usual = std::atoi(setting.normal.c_str());
            setting.step = usual >= 1000 ? 100 : usual >= 100 ? 10 : 1;
            if(is_accommodation(key)) setting.unit = cGirls::Accommodation(whole->value);
        } else if(std::holds_alternative<sPercent>(rule->value)) {
            setting.kind = EKind::NUMBER;
            setting.max = 100;
            setting.slider = true;
            setting.whole = false;
            setting.unit = "%";
        } else if(std::holds_alternative<float>(rule->value)) {
            setting.kind = EKind::NUMBER;
            setting.max = 100;
            setting.step = 0.1;
            setting.whole = false;
        } else if(std::holds_alternative<std::string>(rule->value)) setting.kind = EKind::TEXT;
        result.push_back(std::move(setting));
    }
    return result;
}

void cScreenGameConfig::changed(const sSetting& changed)
{
    const std::string key = changed.key;
    if(is_accommodation(key)) mine(key).unit = cGirls::Accommodation(std::atoi(changed.value.c_str()));
    for(const auto& [low, high] : RANGES) {
        if(key != low && key != high) continue;
        if(std::atof(setting(low).value.c_str()) > std::atof(setting(high).value.c_str())) mine(key == low ? high : low).value = setting(key).value;
    }
}

void cScreenGameConfig::save()
{
    for(const auto& setting : settings()) {
        const char* key = setting.key.c_str();
        const double number = std::atof(setting.value.c_str());
        const auto& old = static_cast<const cGameSettings&>(m_Rules).get_value(key);
        if(text_of(old) == setting.value) continue;     // as exact as it was
        if(std::holds_alternative<bool>(old)) m_Rules.set_value(key, setting.value == "1");
        else if(std::holds_alternative<sIntWithBounds>(old)) m_Rules.set_value(key, int(std::lround(number)));
        else if(std::holds_alternative<sPercent>(old)) m_Rules.set_value(key, sPercent(std::clamp(float(number / 100), 0.f, 1.f)));
        else if(std::holds_alternative<float>(old)) m_Rules.set_value(key, float(number));
        else m_Rules.set_value(key, setting.value);
    }
    dynamic_cast<cGameSettings&>(g_Game->settings()) = m_Rules;
}

void cScreenGameConfig::load_ready_made()
{
    DirPath folder("Resources");
    folder << "Presets";
    FileList files(folder, "*.xml");
    std::vector<std::pair<std::string, std::string>> found;     // name and path
    for(int i = 0; i < files.size(); ++i) {
        const std::string file = files[i].leaf();
        found.emplace_back(file.substr(0, file.find_last_of('.')), files[i].full());
    }
    // the easy ones first
    const auto place = [](const std::string& name) { return name == "Easy" ? 0 : name == "Medium" ? 1 : name == "Hard" ? 2 : 3; };
    std::sort(found.begin(), found.end(), [&](const auto& a, const auto& b) { return std::pair{place(a.first), a.first} < std::pair{place(b.first), b.first}; });
    std::vector<std::string> names;
    for(const auto& preset : found) names.push_back(preset.first);
    input_choice(m_InGameMode ? "Which rules?\nThey also change rules that are not shown during a game, such as prices." : "Which rules?", names, [this, found](int choice) {
        if(choice < 0 || choice >= int(found.size())) return;
        g_LogFile.info("preset", "Loading preset from ", found[choice].second);
        const auto file = LoadXMLDocument(found[choice].second);
        m_Rules.load_xml(*file->RootElement());
        for(const auto& loaded : shown()) {
            auto& shown_rule = mine(loaded.key);
            shown_rule.value = loaded.value;
            shown_rule.unit = loaded.unit;
        }
        m_Note = found[choice].first + " rules loaded";
        refresh();
    });
}
