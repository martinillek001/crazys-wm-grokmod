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

#include "cScreenGangs.h"
#include <algorithm>
#include <utility>
#include "CLog.h"
#include "IGame.h"
#include "TournamentWeek.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cMissionPicker.h"
#include "cTariff.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

namespace {
    constexpr const char* DOT = " \xC2\xB7 ";
    constexpr int FEW_MEN = 6;
    constexpr int MOST_NETS = 60;
    constexpr int MOST_POTIONS = 200;
    enum ESupply { POTIONS, NETS };

    struct sColumn { const char* label; const char* brief; const char* name; int (sGang::* value)() const; };
    constexpr sColumn COLUMNS[] = {
        {"Combat", "Comb.", "Combat", &sGang::combat},
        {"Magic", "Mag.", "Magic", &sGang::magic},
        {"Intel.", "Int.", "Intelligence", &sGang::intelligence},
        {"Agility", "Agi.", "Agility", &sGang::agility},
        {"Tough", "Tough", "Constitution", &sGang::constitution},
        {"Strength", "Str.", "Strength", &sGang::strength},
        {"Service", "Serv.", "Service", &sGang::service},
        {"Charisma", "Char.", "Charisma", &sGang::charisma},
    };

    std::string mission_text(const sGang& gang) {
        return gang.m_MissionID == MISS_CAPTURE_RIVAL_GIRL && !gang.m_TargetName.empty() ? "Taking " + gang.m_TargetName :
               gang_mission_choice_name(gang.m_MissionID);
    }

    /// Training and service can be done by a few men.
    bool needs_men(int mission) { return mission != MISS_SERVICE && mission != MISS_TRAINING; }

    cGangManager& manager() { return g_Game->gang_manager(); }
}

cScreenGangs::cScreenGangs() : cRmlScreen("Gangs", "gangs.rml"), m_Picker(std::make_unique<cMissionPicker>()) {}
cScreenGangs::~cScreenGangs() = default;

void cScreenGangs::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    if(auto number = model.RegisterStruct<sNumber>()) {
        number.RegisterMember("value", &sNumber::value);
        number.RegisterMember("best", &sNumber::best);
    }
    model.RegisterArray<std::vector<sNumber>>();
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("mission", &sRow::mission);
        row.RegisterMember("men", &sRow::men);
        row.RegisterMember("weapons", &sRow::weapons);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("numbers", &sRow::numbers);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto head = model.RegisterStruct<sHead>()) {
        head.RegisterMember("id", &sHead::id);
        head.RegisterMember("label", &sHead::label);
        head.RegisterMember("brief", &sHead::brief);
        head.RegisterMember("tip", &sHead::tip);
    }
    model.RegisterArray<std::vector<sHead>>();
    if(auto supply = model.RegisterStruct<sSupply>()) {
        supply.RegisterMember("name", &sSupply::name);
        supply.RegisterMember("icon", &sSupply::icon);
        supply.RegisterMember("about", &sSupply::about);
        supply.RegisterMember("tip", &sSupply::tip);
        supply.RegisterMember("keep", &sSupply::keep);
        supply.RegisterMember("have", &sSupply::have);
        supply.RegisterMember("most", &sSupply::most);
        supply.RegisterMember("kept", &sSupply::kept);
        supply.RegisterMember("can_keep", &sSupply::can_keep);
        supply.RegisterMember("buy_not", &sSupply::buy_not);
    }
    model.RegisterArray<std::vector<sSupply>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"about", &v.about}, {"sort", &v.sort}, {"hire_hint", &v.hire_hint}, {"hire_not", &v.hire_not},
                              {"heist", &v.heist}, {"name", &v.name}, {"mission", &v.mission}, {"cost", &v.cost}, {"text", &v.text},
                              {"note", &v.note}, {"weapons", &v.weapons}, {"upgrade", &v.upgrade}, {"upgrade_not", &v.upgrade_not}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"num_chosen", &v.num_chosen}, {"most_men", &v.most_men}, {"girls", &v.girls}, {"items", &v.items},
                              {"beasts", &v.beasts}}) {
        model.Bind(name, value);
    }
    model.Bind("down", &v.down);
    model.Bind("heads", &v.heads);
    model.Bind("gangs", &v.gangs);
    model.Bind("recruits", &v.recruits);
    model.Bind("supplies", &v.supplies);
    model.Bind("chips", &v.chips);
}

void cScreenGangs::setup()
{
    for(const auto& column : COLUMNS) {
        m_View.heads.push_back({"number" + std::to_string(m_View.heads.size()), column.label, column.brief, column.name});
    }

    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows the best, or the smallest gang
        const std::string by = a.text();
        m_View.down = m_View.sort == by ? !m_View.down : by != "name" && by != "mission" && by != "men";
        m_View.sort = by;
        refresh();
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), true); });
    page().OnAction("all", [this](action) {
        const bool all = m_View.num_chosen == manager().GetNumGangs();
        m_Chosen.clear();
        if(!all) for(const auto& gang : manager().GetPlayerGangs()) m_Chosen.insert(gang.get());
        refresh();
    });
    page().OnAction("mission", [this](action a) {
        // the mission of a gang that is not chosen changes for it only
        const sGang* gang = manager().GetGang(a.number());
        if(!gang) return;
        if(!m_Chosen.count(gang)) choose(a.number());
        open_mission_picker("#gang-" + std::to_string(a.number()) + " .mission");
    });
    page().OnAction("chosen_mission", [this](action) { open_mission_picker("#mission"); });
    page().OnAction("nothing", [](action) {});
    page().OnAction("recruit", [this](action a) { m_Recruit = a.number(); refresh(); });
    page().OnAction("hire", [this](action a) { hire(a.number()); });
    page().OnAction("fire", [this](action) { fire(); });
    page().OnAction("upgrade", [this](action) { upgrade(); });
    page().OnAction("buy", [this](action a) { buy(a.number(), a.number(1)); });
    page().OnAction("keep", [this](action a) { keep(a.number()); });
    page().OnAction("loot", [this](action a) { share_loot(a.number() == 0, a.number(1)); });
    page().OnAction("heist", [this](action) { plan_heist(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    on_key(SDLK_Q, [this]() { step_recruit(-1); });
    on_key(SDLK_E, [this]() { step_recruit(1); });
    on_key(SDLK_W, [this]() { step_mission(-1); });
    on_key(SDLK_S, [this]() { step_mission(1); });
    on_key(SDLK_SPACE, [this]() { hire(m_Recruit); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() {
        if(m_Cursor < 0) return;
        const std::string row = "#gang-" + std::to_string(m_Cursor);
        page().ScrollTo(row);
        open_mission_picker(row + " .mission");
    });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGangs::init(bool)
{
    m_Picker->Close();
    page().Blur();
    refresh();
}

cScreenGangs::sRow cScreenGangs::read_gang(const sGang& gang, int id) const
{
    sRow row;
    row.id = id;
    row.name = gang.name();
    row.men = gang.m_Num;
    row.weapons = gang.weapon_level();
    for(const auto& column : COLUMNS) row.numbers.push_back({(gang.*column.value)()});
    return row;
}

void cScreenGangs::refresh()
{
    fill_rows();
    fill_card();
    fill_supplies();
    page().Refresh();
}

void cScreenGangs::fill_rows()
{
    auto& v = m_View;
    auto& gangs = manager().GetPlayerGangs();
    auto& recruits = manager().GetHireableGangs();

    // those who are gone are not chosen any more
    std::set<const sGang*> here;
    for(const auto& gang : gangs) if(m_Chosen.count(gang.get())) here.insert(gang.get());
    const bool lost = here.size() < m_Chosen.size();
    m_Chosen = std::move(here);
    const int last = int(gangs.size()) - 1;
    m_Cursor = std::min(m_Cursor, last);
    if(m_Chosen.empty() && last >= 0 && (lost || m_Cursor < 0)) {
        m_Cursor = std::max(m_Cursor, 0);
        m_Chosen = {gangs[m_Cursor].get()};
    }
    m_Recruit = std::min(m_Recruit, int(recruits.size()) - 1);
    if(m_Recruit < 0 && !recruits.empty()) m_Recruit = 0;

    v.gangs.clear();
    v.recruits.clear();
    int men = 0;
    for(const auto& gang : gangs) {
        sRow row = read_gang(*gang, int(v.gangs.size()));
        row.mission = mission_text(*gang);
        row.chosen = m_Chosen.count(gang.get()) > 0;
        if(row.men < FEW_MEN) {
            if(needs_men(gang->m_MissionID)) row.chips.push_back({"Few men", "bad", "Fewer than 6 men. Send them to recruit."});
            else row.chips.push_back({"Few men", "warn", "Fewer than 6 men. Training and service can be done by a few."});
        }
        men += row.men;
        v.gangs.push_back(row);
    }
    for(const auto& gang : recruits) {
        sRow row = read_gang(*gang, int(v.recruits.size()));
        row.chosen = row.id == m_Recruit;
        if(row.men < FEW_MEN) row.chips.push_back({"Few men", "bad", "Fewer than 6 men."});
        v.recruits.push_back(row);
    }

    // the best of all, so that those for hire can be compared with yours
    for(std::size_t i = 0; i < std::size(COLUMNS); ++i) {
        int best = 1;
        for(auto* rows : {&v.gangs, &v.recruits}) for(const auto& row : *rows) best = std::max(best, row.numbers[i].value);
        for(auto* rows : {&v.gangs, &v.recruits}) for(auto& row : *rows) row.numbers[i].best = row.numbers[i].value == best;
    }

    auto sort_by = [&](auto value) {
        for(auto* rows : {&v.gangs, &v.recruits}) {
            std::stable_sort(rows->begin(), rows->end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
        }
    };
    if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(v.sort == "mission") sort_by([](const sRow& row) { return row.mission; });
    else if(v.sort == "men") sort_by([](const sRow& row) { return row.men; });
    else if(v.sort == "weapons") sort_by([](const sRow& row) { return row.weapons; });
    else if(v.sort.rfind("number", 0) == 0) sort_by([column = v.sort.back() - '0'](const sRow& row) { return row.numbers[column].value; });

    v.num_chosen = int(m_Chosen.size());
    v.most_men = sGang::max_members();
    const int number = manager().GetNumGangs(), most = manager().GetMaxNumGangs();
    v.about = std::to_string(number) + " of " + count(most, "gang", "gangs") + DOT + count(men, "man", "men") + DOT + "missions cost " +
              std::to_string(manager().WeeklyMissionCost()) + " gold a week" + DOT + "you control " +
              count(manager().GetNumBusinessExtorted(), "business", "businesses");
    v.hire_not = number >= most ? "You have as many gangs as you can keep. Each brothel you own adds room for one more." : "";
    v.hire_hint = recruits.empty() ? "No gangs for hire this week." : !v.hire_not.empty() ? std::string(v.hire_not) :
                  "Hiring is free. You have room for " + std::to_string(most - number) + " more.";
    v.heist = manager().heist().status();
}

void cScreenGangs::fill_card()
{
    auto& v = m_View;
    for(auto* text : {&v.name, &v.mission, &v.cost, &v.text, &v.note, &v.weapons, &v.upgrade, &v.upgrade_not}) text->clear();
    v.chips.clear();
    std::vector<const sGang*> gangs;
    std::set<int> missions;
    int weekly = 0, upgrades = 0, men = 0;
    for(const int id : chosen()) {
        const sGang* gang = manager().GetGang(id);
        gangs.push_back(gang);
        missions.insert(gang->m_MissionID);
        weekly += g_Game->tariff().goon_mission_cost(gang->m_MissionID);
        upgrades += cGangManager::WeaponUpgradeCost(*gang);
        men += gang->m_Num;
    }
    if(gangs.empty()) return;
    const bool one = gangs.size() == 1;
    const sGang& first = *gangs.front();
    v.name = one ? first.name() : std::to_string(gangs.size()) + " gangs";
    v.chips.push_back({one ? std::to_string(men) + " of " + std::to_string(sGang::max_members()) + " men" : count(men, "man", "men"),
                       one && men < FEW_MEN ? needs_men(first.m_MissionID) ? "bad" : "warn" : "", ""});
    v.cost = std::to_string(weekly) + " gold a week";
    if(missions.size() == 1) {
        v.mission = mission_text(first);
        v.text = gang_mission_description(first.m_MissionID);
        v.note = gang_mission_notes(first.m_MissionID);
    } else {
        v.mission = std::to_string(missions.size()) + " different missions";
        v.text = "Click the mission to send all of them on the same one.";
    }
    v.weapons = one ? "Level " + std::to_string(first.weapon_level()) + " of " + std::to_string(sGang::MAX_WEAPON_LEVEL) :
                upgrades > 0 ? "One level more for all" : "The best there are";
    v.upgrade = upgrades > 0 ? "Upgrade" + std::string(DOT) + std::to_string(upgrades) + " gold" : "Upgrade";
    if(upgrades == 0) v.upgrade_not = one ? "They have the best weapons there are." : "They all have the best weapons there are.";
}

void cScreenGangs::fill_supplies()
{
    auto& v = m_View;
    auto& gangs = manager();
    auto supply = [](const char* name, const char* icon, int have, int most, int price, int target, const char* tip) {
        sSupply result{name, icon_file(icon), std::to_string(price) + " gold each", tip};
        result.have = have;
        result.most = most;
        result.kept = target > 0;
        // what was used up can still be turned off
        result.can_keep = have > 0 || target > 0;
        result.keep = "Buy back up to " + std::to_string(target > 0 ? target : have) + " every week";
        if(have == 0) result.keep = target > 0 ? result.keep : "Buy back every week";
        if(have >= most) result.buy_not = "You cannot keep more than " + std::to_string(most) + ".";
        return result;
    };
    v.supplies = {supply("Healing potions", "heal", gangs.GetHealingPotions(), MOST_POTIONS, g_Game->tariff().healing_price(1),
                         gangs.GetHealingRestock(), "Gangs use them to heal their men after fights."),
                  supply("Nets", "chain", gangs.GetNets(), MOST_NETS, g_Game->tariff().nets_price(1), gangs.GetNetRestock(),
                         "Gangs use nets to catch girls when kidnapping, recapturing runaways or exploring the catacombs.")};
    v.girls = gangs.Gang_Gets_Girls();
    v.items = gangs.Gang_Gets_Items();
    v.beasts = gangs.Gang_Gets_Beast();
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is chosen
// ---------------------------------------------------------------------------------------------------------------------

std::vector<int> cScreenGangs::chosen() const
{
    std::vector<int> ids;
    const auto& gangs = manager().GetPlayerGangs();
    for(int i = 0; i < int(gangs.size()); ++i) if(m_Chosen.count(gangs[i].get())) ids.push_back(i);
    return ids;
}

void cScreenGangs::choose(int id, bool add)
{
    const sGang* gang = manager().GetGang(id);
    if(!gang) return;
    if(!add) m_Chosen = {gang};
    else if(!m_Chosen.erase(gang)) m_Chosen.insert(gang);
    m_Cursor = id;
    refresh();
}

void cScreenGangs::click_row(const cRmlPage::sAction& action)
{
    const auto& rows = m_View.gangs;
    auto row_of = [&](int id) { return std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == id; }); };
    const auto from = row_of(m_Cursor), to = row_of(action.number());
    if(action.shift && from != rows.end() && to != rows.end()) {
        for(auto row = std::min(from, to); row <= std::max(from, to); ++row) m_Chosen.insert(manager().GetGang(row->id));
        m_Cursor = action.number();
        refresh();
    } else {
        choose(action.number(), action.ctrl);
    }
}

void cScreenGangs::step(int direction)
{
    const auto& rows = m_View.gangs;
    if(rows.empty()) return;
    const auto now = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == m_Cursor; });
    const int next = rows[std::clamp(int(now - rows.begin()) + direction, 0, int(rows.size()) - 1)].id;
    if(!window_manager().IsShiftHeld()) m_Chosen.clear();
    m_Chosen.insert(manager().GetGang(next));
    m_Cursor = next;
    refresh();
    page().ScrollTo("#gang-" + std::to_string(next));
}

void cScreenGangs::step_recruit(int direction)
{
    const auto& rows = m_View.recruits;
    if(rows.empty()) return;
    const auto now = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == m_Recruit; });
    m_Recruit = rows[std::clamp(int(now - rows.begin()) + direction, 0, int(rows.size()) - 1)].id;
    refresh();
    page().ScrollTo("#recruit-" + std::to_string(m_Recruit));
}

// ---------------------------------------------------------------------------------------------------------------------
//  What can be done
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGangs::hire(int id)
{
    if(id < 0 || manager().HireGangs({id}) == 0) return;
    // the new one waits for its mission
    m_Cursor = manager().GetNumGangs() - 1;
    m_Chosen = {manager().GetGang(m_Cursor)};
    refresh();
    page().ScrollTo("#gang-" + std::to_string(m_Cursor));
}

void cScreenGangs::fire()
{
    const auto ids = chosen();
    if(ids.empty()) return;
    const bool one = ids.size() == 1;
    std::string question = one ? "Fire " + manager().GetGang(ids.front())->name() + "?\n" : "Fire " + std::to_string(ids.size()) + " gangs?\n";
    question += one ? "You can hire them again as long as they are among the gangs for hire. If the list is full, they leave for good." :
                      "You can hire them again as long as they are among the gangs for hire. Those who do not fit in the list leave for good.";
    input_confirm([this, ids]() {
        // from the last, so that the places of the others stay the same
        for(auto id = ids.rbegin(); id != ids.rend(); ++id) manager().FireGang(*id);
        refresh();
    }, question, "Fire", true);
}

void cScreenGangs::upgrade()
{
    for(const int id : chosen()) manager().UpgradeWeapons(*manager().GetGang(id));
    refresh();
}

void cScreenGangs::buy(int supply, int amount)
{
    auto& gangs = manager();
    // the number to buy back up to only grows here: with a few used up, one more must not lower it
    if(supply == POTIONS) {
        gangs.BuyHealingPotions(amount, false);
        if(gangs.GetHealingRestock() > 0) gangs.KeepHealStocked(std::max(gangs.GetHealingRestock(), gangs.GetHealingPotions()));
    } else if(supply == NETS) {
        gangs.BuyNets(amount, false);
        if(gangs.GetNetRestock() > 0) gangs.KeepNetStocked(std::max(gangs.GetNetRestock(), gangs.GetNets()));
    }
    refresh();
}

void cScreenGangs::keep(int supply)
{
    auto& gangs = manager();
    if(supply == POTIONS) gangs.KeepHealStocked(gangs.GetHealingRestock() > 0 ? 0 : gangs.GetHealingPotions());
    else if(supply == NETS) gangs.KeepNetStocked(gangs.GetNetRestock() > 0 ? 0 : gangs.GetNets());
    refresh();
}

void cScreenGangs::share_loot(bool girls, int percent)
{
    auto& gangs = manager();
    // showing a value asks for it too
    if(percent == (girls ? gangs.Gang_Gets_Girls() : gangs.Gang_Gets_Items())) return;
    percent = std::clamp(percent, 0, 100);
    if(girls) gangs.SetLootShares(percent, gangs.Gang_Gets_Items());
    else gangs.SetLootShares(std::min(gangs.Gang_Gets_Girls(), 100 - percent), percent);
    refresh();
}

void cScreenGangs::plan_heist()
{
    auto& gangs = g_Game->gang_manager();
    const auto crew = gangs.gangs_on_mission(MISS_HEIST);
    std::vector<std::string> options;
    // the two other orders than the one they have
    std::vector<heist::EWhen> orders;
    for (const auto when : {heist::EWhen::READY, heist::EWhen::TOURNAMENT, heist::EWhen::HOLD}) {
        if (when != gangs.heist().when()) orders.push_back(when);
    }
    for (const auto when : orders) {
        options.emplace_back(when == heist::EWhen::READY ? "Strike as soon as the target is scouted"
                           : when == heist::EWhen::HOLD  ? std::string("Hold the strike until I say so")
                           : "Strike during the big tournament, when the guard watches the arena (" +
                             tournament::when_text(gangs.heist().weeks_to_tournament()) + ")");
    }
    const bool tournament = gangs.heist().when() == heist::EWhen::TOURNAMENT;
    for (int i = 0; i < heist::NUM_TARGETS; ++i) {
        std::string text = heist::target_line(i, tournament);
        if (!crew.empty()) text += " (" + heist::odds_text(crew, i, tournament) + ")";
        options.push_back(std::move(text));
    }
    options.emplace_back("Change nothing");
    std::string question = gangs.heist().status() + "\n" +
            (crew.empty() ? std::string("No gang is on the heist yet: send some with the mission Planned heist.")
                          : std::to_string(crew.size()) + (crew.size() == 1 ? " gang is" : " gangs are") + " on it.") +
            " A new target must be scouted from the start.\nDuring the tournament there is a gang of guards less, but at least one.";
    if (const std::string newcomer = heist::newcomer_text(); !newcomer.empty()) question += "\n" + newcomer + ".";
    input_choice(std::move(question), std::move(options), [this, orders](int choice) {
        auto& plan = g_Game->gang_manager().heist();
        const int first = static_cast<int>(orders.size());
        if (choice >= 0 && choice < first) plan.when(orders[choice]);
        else if (choice >= first && choice < first + heist::NUM_TARGETS) plan.target(choice - first);
        refresh();
    });
}

void cScreenGangs::open_mission_picker(const std::string& anchor)
{
    std::vector<const sGang*> gangs;
    for(const int id : chosen()) gangs.push_back(manager().GetGang(id));
    if(gangs.empty()) return;
    const SDL_Rect cell = page().area(anchor);
    m_Picker->Open(std::move(gangs), cell.w > 0 ? cell : page().area("#rows"), [this](int mission) { set_mission(mission); });
}

void cScreenGangs::step_mission(int steps)
{
    const sGang* gang = manager().GetGang(m_Cursor);
    if(!gang) return;
    set_mission(std::clamp(gang->m_MissionID + steps, 0, GANG_MISSION_CHOICES - 1));
}

void cScreenGangs::set_mission(int mission)
{
    for(const int id : chosen()) manager().SetMission(*manager().GetGang(id), mission);
    refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
//  The open mission list
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGangs::Draw(const CGraphics& gfx)
{
    cRmlScreen::Draw(gfx);
    m_Picker->Draw();
}

void cScreenGangs::MouseClick(int x, int y, bool down)
{
    if(m_Picker->IsOpen() && m_Picker->HandleClick(x, y, down)) return;
    cRmlScreen::MouseClick(x, y, down);
}

void cScreenGangs::MouseWheel(int x, int y, bool down)
{
    // the table stays where it is below the list
    if(!m_Picker->IsOpen()) cRmlScreen::MouseWheel(x, y, down);
}

void cScreenGangs::UpdateWindow(int x, int y)
{
    if(m_Picker->IsOpen()) m_Picker->HandleMouseMove(x, y);
    else cRmlScreen::UpdateWindow(x, y);
}

void cScreenGangs::OnKeyPress(sKeyPress key)
{
    if(!m_Picker->IsOpen()) {
        cRmlScreen::OnKeyPress(key);
        return;
    }
    m_Picker->HandleKey(key);
    MarkKeyHandled();
}

void cScreenGangs::TextInput(const char* text) { if(!m_Picker->IsOpen()) cRmlScreen::TextInput(text); }

bool cScreenGangs::OnTabKey(bool backwards) { return m_Picker->IsOpen() || cRmlScreen::OnTabKey(backwards); }

bool cScreenGangs::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return !m_Picker->IsOpen() && cRmlScreen::GetCustomTooltip(x, y, key, content);
}
