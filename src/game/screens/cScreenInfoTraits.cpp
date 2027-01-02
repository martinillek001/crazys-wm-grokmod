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

#include "cScreenInfoTraits.h"
#include <algorithm>
#include <map>
#include <set>
#include <utility>
#include "IGame.h"
#include "RmlScreenParts.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitsManager.h"
#include "utils/string.hpp"

using namespace screen_parts;

namespace {
    constexpr const char* ALL_KINDS = "All kinds";

    /// "CuteGirl" -> "Cute girl", "BDSM" stays
    std::string words_of(const std::string& name) {
        std::string text;
        for(std::size_t i = 0; i < name.size(); ++i) {
            const auto upper = [&](std::size_t at) { return at < name.size() && std::isupper(static_cast<unsigned char>(name[at])); };
            if(i > 0 && upper(i) && !upper(i - 1) && name[i - 1] != ' ') {
                text += ' ';
                text += upper(i + 1) ? name[i] : char(std::tolower(static_cast<unsigned char>(name[i])));
            } else text += name[i];
        }
        if(!text.empty()) text[0] = char(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string stat_label(STATS stat) {
        switch(stat) {
            case STAT_PCFEAR: return "Fear of you";
            case STAT_PCLOVE: return "Love for you";
            default:          return words_of(get_stat_name(stat));
        }
    }

    /// The job of a modifier such as "halldealer".
    std::string job_label(const std::string& key) {
        static const std::map<std::string, std::string> NAMES = {
                {"beastcare", "Beast carer"}, {"customerservice", "Customer service"}, {"explorecatacombs", "Explore the catacombs"},
                {"fightarena", "Fights in the arena"}, {"halldealer", "Game dealer"}, {"hallentertainer", "Entertainer"}, {"hallxxx", "XXX entertainer"},
                {"stagehand.clean-amount", "Stagehand, cleaning"},
                {"stagehand.performance", "Stagehand"}};
        const auto found = NAMES.find(key);
        return found == NAMES.end() ? words_of(key) : found->second;
    }

    /// No job looks at these modifiers, so they change nothing.
    const std::set<std::string> NO_JOB = {"cooking", "communityservice", "housecook", "jousting", "peepshow", "research", "sleazywaitress"};

    std::string signed_number(int value) { return (value > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::abs(value)); }
}

cScreenInfoTraits::cScreenInfoTraits() : cRmlScreen("Info Traits", "traits.rml") {}

void cScreenInfoTraits::bind(Rml::DataModelConstructor& model)
{
    model.RegisterArray<std::vector<Rml::String>>();
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("category", &sRow::category);
        row.RegisterMember("hers", &sRow::hers);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto effect = model.RegisterStruct<sEffect>()) {
        effect.RegisterMember("label", &sEffect::label);
        effect.RegisterMember("value", &sEffect::value);
        effect.RegisterMember("tone", &sEffect::tone);
    }
    model.RegisterArray<std::vector<sEffect>>();
    if(auto group = model.RegisterStruct<sGroup>()) {
        group.RegisterMember("title", &sGroup::title);
        group.RegisterMember("tip", &sGroup::tip);
        group.RegisterMember("effects", &sGroup::effects);
    }
    model.RegisterArray<std::vector<sGroup>>();
    if(auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tip", &sFact::tip);
    }
    model.RegisterArray<std::vector<sFact>>();
    if(auto link = model.RegisterStruct<sLink>()) {
        link.RegisterMember("id", &sLink::id);
        link.RegisterMember("name", &sLink::name);
        link.RegisterMember("place", &sLink::place);
    }
    model.RegisterArray<std::vector<sLink>>();
    if(auto choice = model.RegisterStruct<sChoice>()) {
        choice.RegisterMember("name", &sChoice::name);
        choice.RegisterMember("count", &sChoice::count);
        choice.RegisterMember("on", &sChoice::on);
    }
    model.RegisterArray<std::vector<sChoice>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"search", &v.search}, {"category", &v.category}, {"girl", &v.girl}, {"name", &v.name}, {"kind", &v.kind}, {"text", &v.text},
                              {"nothing", &v.nothing}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"tab", &v.tab}, {"all", &v.all}, {"hers", &v.hers}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"help", &v.help}, {"any", &v.any}, {"categories_open", &v.categories_open}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"left", &v.left}, {"right", &v.right}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"excludes", &v.excludes}, {"owners", &v.owners}}) model.Bind(name, value);
    model.Bind("categories", &v.categories);
    model.Bind("rows", &v.rows);
    model.Bind("tags", &v.tags);
    model.Bind("origin", &v.origin);
}

void cScreenInfoTraits::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); refresh(); });
    page().OnAction("categories", [this](action) { m_View.categories_open = !m_View.categories_open; page().Refresh(); });
    page().OnAction("category", [this](action a) {
        m_View.categories_open = false;
        if(a.number() >= 0 && a.number() < int(m_View.categories.size())) m_View.category = m_View.categories[a.number()].name;
        refresh();
    });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("girl", [this](action a) { open_girl(a.number()); });
    page().OnAction("help", [this](action) { m_View.help = !m_View.help; page().Refresh(); });
    page().OnAction("back", [this](action) { go_back(); });

    on_key(SDLK_ESCAPE, [this]() {
        if(m_View.categories_open || m_View.help) {
            m_View.categories_open = m_View.help = false;
            page().Refresh();
        } else go_back();
    });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
}

void cScreenInfoTraits::init(bool back)
{
    page().Blur();
    if(m_Traits.empty()) read_traits();
    auto& v = m_View;
    const auto girl = window_manager().GetActiveGirl();
    v.girl = girl ? girl->FirstName() : "";
    if(!back) {
        v.search.clear();
        v.category = ALL_KINDS;
        v.help = v.categories_open = false;
        v.tab = girl && !girl->get_trait_info().empty();
    } else if(!girl) v.tab = 0;
    refresh();
    page().ScrollTo("#row-" + std::to_string(m_Chosen));
}

/// The traits do not change while the game runs.
void cScreenInfoTraits::read_traits()
{
    auto& manager = g_Game->traits();
    auto names = manager.get_all_traits();
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    for(const auto& name : names) {
        sTrait trait;
        trait.spec = manager.lookup(name.c_str());
        if(!trait.spec) continue;
        // what a girl has who has only this one
        auto collection = manager.create_collection();
        collection->add_permanent_trait(trait.spec);
        collection->update();

        sGroup stats{"Stats", "Added to her stats while she has the trait.", {}}, skills{"Skills", "Added to her skills while she has the trait.", {}};
        sGroup caps{"Limits of her skills", "How far she can learn a skill.", {}}, enjoys{"What she enjoys", "How much she likes to do this.", {}};
        sGroup guests{"Guests who like it", "How attractive she is to guests with this taste.", {}}, sex{"Happiness of her guests", "How happy sex with her makes guests with this taste.", {}};
        sGroup jobs{"Jobs", "How well she does the job.", {}};
        const auto add = [](sGroup& group, const std::string& label, int value, bool bad = false) {
            if(value != 0) group.effects.push_back({label, signed_number(value), (value > 0) != bad ? "text-good" : "text-bad"});
        };
        for(auto stat : StatsRange) add(stats, stat_label(stat), collection->stat_effects()[stat], stat == STAT_TIREDNESS || stat == STAT_PCFEAR);
        for(auto skill : SkillsRange) {
            add(skills, words_of(get_skill_name(skill)), collection->skill_effects()[skill]);
            add(caps, words_of(get_skill_name(skill)), collection->skill_cap_effects()[skill]);
        }
        for(auto activity : ActivityRange) add(enjoys, words_of(get_activity_name(activity)), collection->enjoy_effects()[int(activity)]);
        std::vector<std::pair<std::string, double>> modifiers(collection->get_all_modifiers().begin(), collection->get_all_modifiers().end());
        std::sort(modifiers.begin(), modifiers.end());
        for(const auto& [key, exact] : modifiers) {
            const int value = (int)exact;
            if(starts_with(key, "fetish:")) add(guests, words_of(key.substr(7)), value);
            else if(key == "sex:*") add(sex, "Any guest", value);
            else if(starts_with(key, "sex:")) add(sex, words_of(key.substr(4)), value);
            else if(starts_with(key, "work.")) {
                if(NO_JOB.count(key.substr(5)) == 0) add(jobs, job_label(key.substr(5)), value);
            }
            else if(starts_with(key, "tag:")) trait.tags.push_back(words_of(key.substr(4)));
            else if(exact != 0) trait.hidden = true;
        }
        std::string words = name + " " + trait.spec->category();
        for(auto* group : {&stats, &skills, &caps, &enjoys, &guests, &sex, &jobs}) {
            for(const auto& effect : group->effects) words += "\n" + effect.label;
            if(!group->effects.empty()) trait.groups.push_back(std::move(*group));
        }
        trait.words = lower(words);
        m_Traits.push_back(std::move(trait));
    }
}

void cScreenInfoTraits::refresh()
{
    auto& v = m_View;
    const auto girl = window_manager().GetActiveGirl();
    const std::string wanted = lower(v.search);
    std::map<std::string, int> kinds;
    v.rows.clear();
    v.hers = 0;
    v.all = int(m_Traits.size());
    for(int i = 0; i < int(m_Traits.size()); ++i) {
        const auto& trait = m_Traits[i];
        const bool hers = girl && girl->has_active_trait(trait.spec->name().c_str());
        v.hers += hers;
        ++kinds[trait.spec->category()];
        if(v.tab == 1 && !hers) continue;
        if(v.category != ALL_KINDS && trait.spec->category() != v.category) continue;
        if(trait.words.find(wanted) == std::string::npos) continue;
        v.rows.push_back({i, trait.spec->display_name(), trait.spec->category(), hers, false});
    }
    v.categories = {{ALL_KINDS, v.all, v.category == ALL_KINDS}};
    for(const auto& [kind, count] : kinds) v.categories.push_back({kind, count, v.category == kind});
    if(std::none_of(v.rows.begin(), v.rows.end(), [&](const sRow& row) { return row.id == m_Chosen; })) m_Chosen = v.rows.empty() ? -1 : v.rows.front().id;
    for(auto& row : v.rows) row.chosen = row.id == m_Chosen;
    show_trait();
    page().Refresh();
}

void cScreenInfoTraits::show_trait()
{
    auto& v = m_View;
    v.any = m_Chosen >= 0;
    v.left.clear();
    v.right.clear();
    v.excludes.clear();
    v.owners.clear();
    v.origin.clear();
    v.tags.clear();
    v.nothing.clear();
    if(!v.any) return;
    const auto& trait = m_Traits[m_Chosen];
    v.name = trait.spec->display_name();
    v.kind = trait.spec->category();
    v.text = trait.spec->desc();
    v.tags = trait.tags;
    // the shorter column takes the next group
    std::size_t left = 0, right = 0;
    for(const auto& group : trait.groups) {
        auto& length = left <= right ? left : right;
        (left <= right ? v.left : v.right).push_back(group);
        length += group.effects.size() + 2;
    }
    if(trait.hidden) v.nothing = trait.groups.empty() ? "It has effects that are not shown in numbers." : "It has more effects that are not shown in numbers.";
    else if(trait.groups.empty()) v.nothing = "It has no fixed numbers, but it can change what the girl says and what happens to her.";

    std::set<int> others;       // a trait may be named twice
    for(const auto& name : trait.spec->exclusions()) {
        const auto found = std::find_if(m_Traits.begin(), m_Traits.end(), [&](const sTrait& other) { return iequals(other.spec->name(), name); });
        if(found != m_Traits.end()) others.insert(int(found - m_Traits.begin()));
    }
    for(int id : others) v.excludes.push_back({id, m_Traits[id].spec->display_name(), ""});

    int id = 0;
    for(const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& girl) {
            if(!girl.is_dead() && girl.has_active_trait(trait.spec->name().c_str())) v.owners.push_back({id, girl.FullName(), building->name()});
            ++id;
        });
    }

    auto& properties = trait.spec->get_properties();
    auto keys = properties.keys();
    std::sort(keys.begin(), keys.end());
    for(const auto& key : keys) {
        v.origin.push_back({properties.get_display_name(key.c_str()), std::to_string(int(properties.get_percent(key.c_str()).as_percentage())) + "%", properties.get_description(key.c_str())});
    }
}

void cScreenInfoTraits::choose(int id)
{
    if(id < 0 || id >= int(m_Traits.size())) return;
    auto& v = m_View;
    m_Chosen = id;
    v.help = false;
    if(std::none_of(v.rows.begin(), v.rows.end(), [&](const sRow& row) { return row.id == id; })) {
        // one that this one excludes: the list has to show it
        v.tab = 0;
        v.category = ALL_KINDS;
        v.search.clear();
    }
    refresh();
    page().ScrollTo("#row-" + std::to_string(id));
}

void cScreenInfoTraits::step(int direction)
{
    const auto& rows = m_View.rows;
    const auto now = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == m_Chosen; });
    if(now == rows.end()) return;
    choose(rows[std::clamp(int(now - rows.begin()) + direction, 0, int(rows.size()) - 1)].id);
}

void cScreenInfoTraits::open_girl(int id)
{
    for(const auto& building : g_Game->buildings().buildings()) {
        if(id >= building->num_girls()) {
            id -= building->num_girls();
            continue;
        }
        auto* girl = building->get_girl(id);
        if(!girl) return;
        set_active_building(building.get());
        reset_cycle_list();
        add_to_cycle_list(girl->shared_from_this());
        push_window("Girl Details");
        return;
    }
}
