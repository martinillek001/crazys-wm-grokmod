/*
 * Copyright 2023, The Pink Petal Development Team.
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

#include "cScreenPlayerOffice.h"
#include <algorithm>
#include <sstream>
#include "IGame.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "cGold.h"
#include "sStorage.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "Law.h"
#include "Factions.h"
#include "Rule.h"
#include "Moneylender.h"
#include "CustomerDebts.h"
#include "Establishment.h"
#include "cObjectiveManager.hpp"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "jobs/cJobManager.h"
#include "interface/cWindowManager.h"
#include "InterfaceProcesses.h"
#include "cHud.h"
#include "Family.h"
#include "Household.h"
#include "Audience.h"
#include "cScreenTown.h"
#include "cScreenTurnSummary.h"

std::string get_objective();

namespace {
    // what the office shows as a problem; the game's own rules are unchanged
    constexpr int HURT = 30;            // health at or below: badly hurt (as the girls table marks it)
    constexpr int EXHAUSTED = 80;       // tiredness at or above
    constexpr int UNHAPPY = 30;         // happiness at or below
    constexpr int FILTHY = 50;          // as the town map's badge
    constexpr int LOW_SECURITY = 10;    // as the town map's badge, for brothels with girls
    constexpr int DEADLINE = 2;         // weeks left of an objective
    constexpr int MAX_NAMES = 4;

    const char* const DOT = " \xC2\xB7 ";

    // classes of the texts
    const char* const GAIN = "text-good";
    const char* const WARN = "text-warn";
    const char* const LOSS = "text-bad";
    const char* const QUIET = "text-none";
    const char* const BRASS = "brass";

    const char* gain_tone(long long value) { return value > 0 ? GAIN : value < 0 ? LOSS : ""; }

    std::string with_thousands(long long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        std::string result;
        int count = 0;
        for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
            if (count > 0 && count % 3 == 0) result.insert(result.begin(), ' ');
            result.insert(result.begin(), *it);
            ++count;
        }
        return value < 0 ? "\xE2\x88\x92" + result : result;
    }

    std::string signed_gold(long long value) { return (value > 0 ? "+" : "") + with_thousands(value); }

    std::string plural(long long count, const char* one, const char* many) {
        return std::to_string(count) + " " + (count == 1 ? one : many);
    }

    std::string jobs_text(const sGirl& girl) {
        const auto& jobs = g_Game->job_manager();
        std::string day = jobs.get_job_name(girl.m_DayJob);
        std::string night = jobs.get_job_name(girl.m_NightJob);
        if (day.empty()) return night;
        if (night.empty() || night == day) return day;
        return day + " / " + night;
    }

    const char* type_name(BuildingType type) {
        switch (type) {
            case BuildingType::BROTHEL: return "Brothel";
            case BuildingType::THEATRE: return "Theatre";
            case BuildingType::CLINIC:  return "Clinic";
            case BuildingType::ARENA:   return "Arena";
            case BuildingType::CASINO:  return "Casino";
            case BuildingType::HOUSE:   return "Your house";
            case BuildingType::FARM:    return "Farm";
            case BuildingType::SCHOOL:  return "School";
            case BuildingType::WORKSHOP: return "Workshop";
        }
        return "Building";
    }

    bool had_danger(const cBuilding& building) {
        if (building.m_Events.HasDanger()) return true;
        bool danger = false;
        building.girls().visit([&](const sGirl& girl) { danger = danger || girl.GetEvents().HasDanger(); });
        return danger;
    }

    bool unsafe(const cBuilding& building) {
        return building.type() == BuildingType::BROTHEL && building.num_girls() > 0 && building.security() < LOW_SECURITY;
    }

    /// "Ivy 22, Mela 28 and 2 more"
    template<class T, class F>
    std::string names(const std::vector<T>& list, F describe) {
        std::string text;
        const int shown = std::min((int)list.size(), MAX_NAMES);
        for (int i = 0; i < shown; ++i) text += (i > 0 ? ", " : "") + describe(list[i]);
        if ((int)list.size() > shown) text += " and " + std::to_string(list.size() - shown) + " more";
        return text;
    }

    struct sGirlAt {
        std::shared_ptr<sGirl> girl;
        cBuilding* building;
        int value;
    };

    sOfficeLine line(std::string label, std::string value, const char* tone = "", std::string tip = {}) {
        return sOfficeLine{std::move(label), std::move(value), tone, std::move(tip)};
    }

    std::string mission_name(int mission) {
        if (mission == MISS_DUNGEON) return "Breaking girls";
        std::string name = gang_mission_short_name(mission);
        return name.rfind("Error", 0) == 0 ? "On a mission" : name;
    }
}

cScreenPlayerOffice::cScreenPlayerOffice() : cRmlScreen("Player's Office", "office.rml") {}

void cScreenPlayerOffice::bind(Rml::DataModelConstructor& model)
{
    if (auto action = model.RegisterStruct<sOfficeAction>()) {
        action.RegisterMember("label", &sOfficeAction::label);
        action.RegisterMember("icon", &sOfficeAction::icon);
        action.RegisterMember("tip", &sOfficeAction::tip);
        action.RegisterMember("off", &sOfficeAction::off);
    }
    model.RegisterArray<std::vector<sOfficeAction>>();
    if (auto alert = model.RegisterStruct<sOfficeAlert>()) {
        alert.RegisterMember("look", &sOfficeAlert::look);
        alert.RegisterMember("icon", &sOfficeAlert::icon);
        alert.RegisterMember("title", &sOfficeAlert::title);
        alert.RegisterMember("detail", &sOfficeAlert::detail);
        alert.RegisterMember("actions", &sOfficeAlert::actions);
    }
    model.RegisterArray<std::vector<sOfficeAlert>>();
    if (auto row = model.RegisterStruct<sOfficeBuilding>()) {
        row.RegisterMember("name", &sOfficeBuilding::name);
        row.RegisterMember("icon", &sOfficeBuilding::icon);
        row.RegisterMember("type", &sOfficeBuilding::type);
        row.RegisterMember("rooms", &sOfficeBuilding::rooms);
        row.RegisterMember("active", &sOfficeBuilding::active);
        row.RegisterMember("filth", &sOfficeBuilding::filth);
        row.RegisterMember("security", &sOfficeBuilding::security);
        row.RegisterMember("profit", &sOfficeBuilding::profit_text);
        row.RegisterMember("tone", &sOfficeBuilding::profit_tone);
        row.RegisterMember("dirty", &sOfficeBuilding::dirty);
        row.RegisterMember("unsafe", &sOfficeBuilding::unsafe);
        row.RegisterMember("danger", &sOfficeBuilding::danger);
        row.RegisterMember("losing", &sOfficeBuilding::losing);
    }
    model.RegisterArray<std::vector<sOfficeBuilding>>();
    if (auto money = model.RegisterStruct<sOfficeMoney>()) {
        money.RegisterMember("label", &sOfficeMoney::label);
        money.RegisterMember("text", &sOfficeMoney::text);
        money.RegisterMember("width", &sOfficeMoney::width);
    }
    model.RegisterArray<std::vector<sOfficeMoney>>();
    if (auto step = model.RegisterStruct<sOfficeGuideStep>()) {
        step.RegisterMember("title", &sOfficeGuideStep::title);
        step.RegisterMember("text", &sOfficeGuideStep::text);
        step.RegisterMember("done", &sOfficeGuideStep::done);
        step.RegisterMember("now", &sOfficeGuideStep::now);
        step.RegisterMember("actions", &sOfficeGuideStep::actions);
    }
    model.RegisterArray<std::vector<sOfficeGuideStep>>();
    if (auto line = model.RegisterStruct<sOfficeLine>()) {
        line.RegisterMember("label", &sOfficeLine::label);
        line.RegisterMember("value", &sOfficeLine::value);
        line.RegisterMember("tone", &sOfficeLine::tone);
        line.RegisterMember("tip", &sOfficeLine::tip);
    }
    model.RegisterArray<std::vector<sOfficeLine>>();
    if (auto card = model.RegisterStruct<sOfficeCard>()) {
        card.RegisterMember("kicker", &sOfficeCard::kicker);
        card.RegisterMember("icon", &sOfficeCard::icon);
        card.RegisterMember("title", &sOfficeCard::title);
        card.RegisterMember("title_tone", &sOfficeCard::title_tone);
        card.RegisterMember("subtitle", &sOfficeCard::subtitle);
        card.RegisterMember("tip", &sOfficeCard::tip);
        card.RegisterMember("window", &sOfficeCard::window);
        card.RegisterMember("window_tip", &sOfficeCard::window_tip);
        card.RegisterMember("lines", &sOfficeCard::lines);
        card.RegisterMember("progress", &sOfficeCard::progress);
        card.RegisterMember("progress_text", &sOfficeCard::progress_text);
        card.RegisterMember("actions", &sOfficeCard::actions);
    }
    model.RegisterArray<std::vector<sOfficeCard>>();
    if (auto key = model.RegisterStruct<sOfficeKey>()) {
        key.RegisterMember("key", &sOfficeKey::key);
        key.RegisterMember("label", &sOfficeKey::label);
        key.RegisterMember("tip", &sOfficeKey::tip);
    }
    model.RegisterArray<std::vector<sOfficeKey>>();

    auto& c = m_Content;
    for (auto [name, value] : {std::pair{"note", &c.note}, {"income", &m_Income}, {"expenses", &m_Expenses}, {"profit", &m_Profit},
                               {"profit_tone", &m_ProfitTone}, {"money_note", &m_MoneyNote}, {"week", &m_Week}, {"total", &m_Total},
                               {"total_rooms", &m_TotalRooms}}) {
        model.Bind(name, value);
    }
    model.Bind("keys", &c.keys);
    model.Bind("alerts", &c.alerts);
    model.Bind("current", &m_Current);
    model.Bind("buildings", &c.buildings);
    model.Bind("income_by", &c.finance.income_by);
    model.Bind("expenses_by", &c.finance.expenses_by);
    model.Bind("guide", &c.guide);
    model.Bind("guide_done", &m_GuideDone);
    model.Bind("cards", &c.cards);
    model.Bind("visitor", &m_HasVisitor);
}

void cScreenPlayerOffice::setup()
{
    using action = const cRmlPage::sAction&;
    // the button number `second` of the line, step or card number `first` of a list
    const auto button = [](const auto& list, action a) -> std::function<void()> {
        const int first = a.number(0), second = a.number(1);
        if (first < 0 || first >= (int)list.size() || second < 0 || second >= (int)list[first].actions.size()) return nullptr;
        return list[first].actions[second].run;
    };
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("open", [this](action a) { push_window(a.text()); });
    page().OnAction("pick", [this](action a) { pick(a.number()); });
    page().OnAction("fix", [this, button](action a) { run(button(m_Content.alerts, a)); });
    page().OnAction("guide", [this, button](action a) { run(button(m_Content.guide, a)); });
    page().OnAction("card", [this, button](action a) { run(button(m_Content.cards, a)); });
    page().OnAction("key", [this](action a) {
        if (a.number() >= 0 && a.number() < (int)m_Content.keys.size()) run(m_Content.keys[a.number()].run);
    });
    page().OnAction("manage", [this](action a) {
        if (a.number() >= 0 && a.number() < g_Game->buildings().num_buildings()) manage(&g_Game->buildings().get_building(a.number()));
    });

    on_key(SDLK_UP, [this]() { pick(m_Current - 1); });
    on_key(SDLK_DOWN, [this]() { pick(m_Current + 1); });
    for (auto key : {SDLK_RETURN, SDLK_KP_ENTER}) {
        on_key(key, [this]() {
            if (m_Current >= (int)m_Content.alerts.size() || m_Content.alerts[m_Current].actions.empty()) return;
            run(m_Content.alerts[m_Current].actions.front().run);
        });
    }
    for (auto [key, window] : {std::pair{SDLK_ESCAPE, "Game Menu"}, {SDLK_T, "Town"}, {SDLK_B, "Building Management"}, {SDLK_D, "Dungeon"},
                               {SDLK_G, "Gangs"}, {SDLK_I, "Item Management"}, {SDLK_S, "UserSettings"}, {SDLK_M, "Turn Summary"}}) {
        on_key(key, [this, window = window]() { push_window(window); });
    }
    on_key(SDLK_N, [this]() { next_week(); });
}

void cScreenPlayerOffice::next_week()
{
    if (!is_ctrl_held()) { AutoSaveGame(); }
    // need to switch the windows first, so that any new events will show up!
    push_window("Turn Summary");
    g_Game->NextWeek();
}

void cScreenPlayerOffice::init(bool back)
{
    page().Blur();
    refresh();
}

void cScreenPlayerOffice::process()
{
    // e.g. another building made active in the HUD
    if (signature() != m_Signature) refresh();
}

std::vector<long long> cScreenPlayerOffice::signature() const
{
    std::vector<long long> now{(long long)g_Game->get_weeks_played(), g_Game->gold().ival(), g_Game->GetBankMoney(),
            g_Game->moneylender().Debt,
            g_Game->debt_book().total(),
            g_Game->GetTalkCount(), g_Game->household().lessons(), (long long)(std::intptr_t)window_manager().GetActiveBuilding(),
            g_Game->buildings().num_buildings(), get_total_player_girls(), g_Game->gang_manager().GetNumGangs(),
            g_Game->dungeon().GetNumGirls() + g_Game->dungeon().GetNumCusts(), g_Game->CanWalkAround() ? 1 : 0};
    // who waits in the house, and who talks to the player right now
    auto& audiences = g_Game->audiences();
    now.push_back(audiences.present() ? audiences.present()->Id : 0);
    for (const auto& guest : audiences.waiting()) now.push_back(guest.Id);
    return now;
}

void cScreenPlayerOffice::refresh()
{
    m_Signature = signature();
    m_Content = build();
    auto& c = m_Content;
    m_Current = std::clamp(m_Current, 0, std::max(0, (int)c.alerts.size() - 1));
    for (auto& alert : c.alerts) {
        alert.look = alert.tone == EOfficeTone::DANGER ? "danger" : alert.tone == EOfficeTone::WARNING ? "warning" : "chance";
    }

    const auto& finance = c.finance;
    m_Income = with_thousands(finance.income);
    m_Expenses = with_thousands(finance.expenses);
    m_Profit = signed_gold(finance.profit);
    m_ProfitTone = gain_tone(finance.profit);
    m_MoneyNote = finance.goods > 0 ? "With goods for your store worth " + with_thousands(finance.goods) + ". " : "";
    m_MoneyNote += "Gangs, bribes and taxes are not counted here.";
    m_Week = g_Game->get_weeks_played() == 0 ? "No week played yet" : "Week " + std::to_string(g_Game->get_weeks_played());
    int girls = 0, rooms = 0;
    for (const auto& building : g_Game->buildings().buildings()) {
        girls += building->num_girls();
        rooms += building->num_rooms();
    }
    m_Total = plural((long long)c.buildings.size(), "building", "buildings");
    m_TotalRooms = std::to_string(girls) + " / " + std::to_string(rooms);
    m_GuideDone = (int)std::count_if(c.guide.begin(), c.guide.end(), [](const auto& step) { return step.done; });
    page().Refresh();
}

void cScreenPlayerOffice::pick(int alert)
{
    if (m_Content.alerts.empty()) return;
    m_Current = std::clamp(alert, 0, (int)m_Content.alerts.size() - 1);
    page().Refresh();
    page().ScrollTo("#alert-" + std::to_string(m_Current));
}

void cScreenPlayerOffice::ShowVisitor(const sGirl* girl)
{
    m_Visitor = girl;
    m_HasVisitor = girl != nullptr;
    page().Refresh();
    // first its size, which says which of her pictures fits
    place_picture();
    if (girl) PrepareImage(m_MainImageId, *girl, EImageBaseType::PROFILE);
    HideWidget(m_MainImageId, girl == nullptr);
}

void cScreenPlayerOffice::buy_interactions(int num)
{
    if (g_Game->gold().misc_debit(1000 * num)) g_Game->AddTalkCount(num);
    refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
//  Where the buttons go
// ---------------------------------------------------------------------------------------------------------------------

void cScreenPlayerOffice::open_girl(const std::shared_ptr<sGirl>& girl, cBuilding* building)
{
    if (!girl || girl->is_dead()) return;
    if (building) set_active_building(building);
    set_active_girl(girl);
    push_window("Girl Details");
}

void cScreenPlayerOffice::open_girls(cBuilding* building)
{
    if (building) set_active_building(building);
    push_window("Girl Management");
}

void cScreenPlayerOffice::manage(cBuilding* building)
{
    if (building) set_active_building(building);
    push_window("Building Management");
}

void cScreenPlayerOffice::open_summary(bool important)
{
    push_window("Turn Summary");
    if (!important) return;
    if (auto* summary = dynamic_cast<cScreenTurnSummary*>(window_manager().GetWindow())) {
        summary->feed().SetFilter(sFeedFilter::important_only());
    }
}

void cScreenPlayerOffice::open_town(const char* place)
{
    push_window("Town");
    if (place) push_window(place);
}

void cScreenPlayerOffice::walk_around()
{
    push_window("Town");
    if (auto* town = dynamic_cast<cScreenTown*>(window_manager().GetWindow())) {
        // as the town's own walk button
        town->do_walk();
        g_Game->DoWalkAround();
        town->init(false);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the office shows
// ---------------------------------------------------------------------------------------------------------------------

sOfficeContent cScreenPlayerOffice::build()
{
    sOfficeContent content;
    auto& buildings = g_Game->buildings();
    // the girls in the buildings; the prisoners are on the dungeon card
    const int girls = buildings.total_girls();
    const int gangs = g_Game->gang_manager().GetNumGangs();
    content.note = "Week " + std::to_string(g_Game->get_weeks_played() + 1) + DOT +
                   plural(buildings.num_buildings(), "building", "buildings") + DOT + plural(girls, "girl", "girls") +
                   DOT + plural(gangs, "gang", "gangs");

    auto key = [&](const char* k, const char* label, const char* tooltip, std::function<void()> run) {
        content.keys.push_back(sOfficeKey{k, label, tooltip, std::move(run)});
    };
    key("F1", "Girls", "The girls of the active building, and their jobs.", [this]() {
        push_window("Building Management");
        push_window("Girl Management");
    });
    key("F2", "Gangs", "Hire gangs and send them on missions.", [this]() { push_window("Gangs"); });
    key("F3", "Dungeon", "Your prisoners.", [this]() { push_window("Dungeon"); });
    key("F4", "Slave market", "Buy girls for your buildings.", [this]() { open_town("Slave Market"); });
    key("F10", "Town", "The town map: buy buildings, visit the shops.", [this]() { open_town(nullptr); });

    content.alerts = build_alerts();

    build_buildings(content);
    content.guide = build_guide();
    for (auto& step : content.guide) {
        if (step.done) continue;
        step.now = true;
        break;
    }

    // two in a row
    content.cards = {objective_card(), dungeon_card(), gangs_card(), player_card(), town_card(), rule_card()};
    return content;
}

void cScreenPlayerOffice::build_buildings(sOfficeContent& content)
{
    auto& buildings = g_Game->buildings();
    cBuilding* active = window_manager().GetActiveBuilding();
    sOfficeFinance& finance = content.finance;
    for (int i = 0; i < buildings.num_buildings(); ++i) {       // in the order of the building list
        const cBuilding* building = &buildings.get_building(i);
        sOfficeBuilding row;
        row.name = building->name();
        row.icon = screen_parts::icon_file(hud_building_icon(building->type()));
        // stage R2: a brothel shows its class
        row.type = building->type() == BuildingType::BROTHEL
                   ? establishment::class_data(building->brothel_class()).Name : type_name(building->type());
        row.active = building == active;
        row.girls = building->num_girls();
        row.rooms = std::to_string(row.girls) + " / " + std::to_string(building->num_rooms());
        row.filth = building->filthiness();
        row.security = building->security();
        row.profit = building->week_profit();
        row.profit_text = signed_gold(row.profit);
        row.profit_tone = gain_tone(row.profit);
        row.dirty = row.filth >= FILTHY;
        row.unsafe = unsafe(*building);
        row.danger = had_danger(*building);
        row.losing = row.profit < 0;
        content.buildings.push_back(std::move(row));

        const long income = building->m_Finance.total_earned() + building->goods_worth();
        const long expenses = building->m_Finance.total_upkeep() + building->m_CraftCost;
        finance.goods += building->goods_worth();
        finance.income += income;
        finance.expenses += expenses;
        if (income > 0) finance.income_by.push_back(sOfficeMoney{building->name(), income});
        if (expenses > 0) finance.expenses_by.push_back(sOfficeMoney{building->name(), expenses});
    }
    finance.profit = finance.income - finance.expenses;

    long most = 1;
    for (auto* lines : {&finance.income_by, &finance.expenses_by}) {
        std::stable_sort(lines->begin(), lines->end(), [](const sOfficeMoney& a, const sOfficeMoney& b) { return a.value > b.value; });
        // the rest in one line
        if (lines->size() > 6) {
            long rest = 0;
            for (std::size_t i = 5; i < lines->size(); ++i) rest += (*lines)[i].value;
            lines->resize(5);
            lines->push_back(sOfficeMoney{"Other buildings", rest});
        }
        for (const auto& money : *lines) most = std::max(most, money.value);
    }
    for (auto* lines : {&finance.income_by, &finance.expenses_by}) {
        for (auto& money : *lines) {
            money.text = with_thousands(money.value);
            money.width = (int)(100LL * money.value / most);
        }
    }
}

std::vector<sOfficeGuideStep> cScreenPlayerOffice::build_guide()
{
    std::vector<sOfficeGuideStep> steps;
    if (g_Game->get_weeks_played() > 0) return steps;
    auto action = [](std::string label, const char* icon, std::string tooltip, std::function<void()> run) {
        return sOfficeAction{std::move(label), screen_parts::icon_file(icon), std::move(tooltip), std::move(run)};
    };
    auto add = [&](std::string title, std::string text, bool done, std::vector<sOfficeAction> actions) {
        // a step that is done needs no buttons any more
        steps.push_back(sOfficeGuideStep{std::move(title), std::move(text), done, false, done ? std::vector<sOfficeAction>{} : std::move(actions)});
    };
    auto& buildings = g_Game->buildings();
    auto& gangs = g_Game->gang_manager();

    std::vector<sOfficeAction> find_girls{
            action("Slave market", "b-slave-market", "Buy girls for your brothel.", [this]() { open_town("Slave Market"); })};
    if (g_Game->CanWalkAround()) {
        find_girls.push_back(action("Walk", "walk", "Walk around town: you may meet a girl who wants to work for you.",
                                    [this]() { walk_around(); }));
    }
    add("Get your first girls",
        "Buy them at the slave market, or walk around town and meet one. They live in your brothel.",
        buildings.total_girls() > 0, std::move(find_girls));

    const bool working = buildings.total_girls_with([](const sGirl& girl) { return !girl.is_resting(); }) > 0;
    add("Give them jobs",
        "On the Girls page, choose what each girl does in the day shift and at night. New girls only rest.",
        working, {action("Girls", "girls", "The girls of the active building, and their jobs.",
                         [this]() { open_girls(nullptr); })});

    const int hireable = gangs.GetNumHireableGangs();
    add("Hire a gang",
        "Gangs guard your buildings and work for you in town." +
        (hireable > 0 ? std::string(" ") + plural(hireable, "gang is", "gangs are") + " for hire now." : std::string()),
        gangs.GetNumGangs() > 0, {action("Gangs", "gangs", "Hire gangs and send them on missions.",
                                         [this]() { push_window("Gangs"); })});

    bool extorting = gangs.GetNumBusinessExtorted() > 0;
    for (const auto& gang : gangs.GetPlayerGangs()) {
        if (gang && gang->m_MissionID == MISS_EXTORTION) extorting = true;
    }
    add("Send a gang to extort businesses",
        "Businesses you control pay you every week, and you need them to buy more buildings.",
        extorting, {action("Gangs", "gangs", "Choose its mission: Acquire territory, under Raid and earn.", [this]() { push_window("Gangs"); })});

    add("Play the week",
        "Next Week (N) plays the week. Then the week summary shows what each girl and gang did.",
        false, {action("Next Week", "next-week", "Play the week. The game saves first.", [this]() { next_week(); })});
    return steps;
}

std::vector<sOfficeAlert> cScreenPlayerOffice::build_alerts()
{
    std::vector<sOfficeAlert> alerts;
    auto add = [&](EOfficeTone tone, const char* icon, std::string title, std::string detail,
                   std::vector<sOfficeAction> actions) {
        sOfficeAlert alert;
        alert.tone = tone;
        alert.icon = screen_parts::icon_file(icon);
        alert.title = std::move(title);
        alert.detail = std::move(detail);
        alert.actions = std::move(actions);
        alerts.push_back(std::move(alert));
    };
    auto action = [](std::string label, const char* icon, std::string tooltip, std::function<void()> run) {
        return sOfficeAction{std::move(label), screen_parts::icon_file(icon), std::move(tooltip), std::move(run)};
    };

    auto& buildings = g_Game->buildings();

    // who waits in the house; they leave when the week ends, so they come before everything else
    for (const auto& guest : g_Game->audiences().waiting()) {
        add(EOfficeTone::WARNING, "talk", audience::cAudiences::title(guest), audience::cAudiences::matter(guest),
            {action("Receive", "talk", "Receive the guest now. Who still waits when you end the week leaves.",
                    [id = guest.Id]() { g_Game->audiences().receive(id); })});
    }
    const std::size_t guests = alerts.size();

    // debt
    const long long gold = g_Game->gold().ival();
    const sMoneylender& lender = g_Game->moneylender();
    if (lender.Step > 0 || lender.Debt >= moneylender::DEBT_WARNING) {
        // stage 2c: the moneylender's steps, the last one is the assassin
        static const char* steps[] = {"Your debt is near the moneylender's limit", "The moneylender sent a reminder",
                                      "The moneylender sent a second reminder", "The moneylender's collector came",
                                      "The moneylender's last chance"};
        add(lender.Step > 0 ? EOfficeTone::DANGER : EOfficeTone::WARNING, "coins", steps[std::min(lender.Step, 4)],
            "You owe " + with_thousands(lender.Debt) + DOT + "at most " + with_thousands(moneylender::DEBT_LIMIT),
            {action("Moneylender", "b-bank", "Repay him, or give him slaves or an empty building.",
                    []() { open_town_place("bank"); })});
    } else if (gold < 0) {
        const long bank = g_Game->GetBankMoney();
        add(EOfficeTone::DANGER, "coins", "You are in debt",
            "Gold " + with_thousands(gold) + (bank > 0 ? DOT + std::string("you have ") + with_thousands(bank) + " saved"
                                                      : DOT + std::string("the costs come every week")),
            {action("Moneylender", "b-bank", "Take out your savings, or borrow gold.", []() { open_town_place("bank"); })});
    }

    const int weeks_left = moneylender::runway();
    if (weeks_left >= 0 && weeks_left <= moneylender::INCOME_WEEKS && gold >= 0) {
        const cBuilding* worst = moneylender::worst_building();
        add(EOfficeTone::WARNING, "coins",
            weeks_left < 1 ? "Your gold does not last another week"
                           : "Your gold lasts for about " + std::to_string(weeks_left) + (weeks_left == 1 ? " week" : " weeks"),
            worst ? worst->name() + " cost the most last week: " + with_thousands(-worst->cash_profit())
                  : std::string("You spend more than you earn"), {});
    }

    // the girls
    std::vector<sGirlAt> hurt, tired, unhappy;
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding* building = &buildings.get_building(i);
        building->girls().visit([&](const sGirl& girl) {
            if (girl.is_dead()) return;
            auto shared = std::const_pointer_cast<sGirl>(girl.shared_from_this());
            if (girl.health() <= HURT) hurt.push_back({shared, building, girl.health()});
            else if (girl.tiredness() >= EXHAUSTED) tired.push_back({shared, building, girl.tiredness()});
            if (girl.happiness() <= UNHAPPY) unhappy.push_back({shared, building, girl.happiness()});
        });
    }
    std::stable_sort(hurt.begin(), hurt.end(), [](const sGirlAt& a, const sGirlAt& b) { return a.value < b.value; });
    std::stable_sort(tired.begin(), tired.end(), [](const sGirlAt& a, const sGirlAt& b) { return a.value > b.value; });
    std::stable_sort(unhappy.begin(), unhappy.end(), [](const sGirlAt& a, const sGirlAt& b) { return a.value < b.value; });
    auto name_value = [](const sGirlAt& g) { return g.girl->FirstName() + " " + std::to_string(g.value); };

    if (hurt.size() == 1) {
        const sGirlAt g = hurt.front();
        add(EOfficeTone::DANGER, "health", g.girl->FullName() + " is badly hurt",
            "Health " + std::to_string(g.value) + DOT + g.building->name() + DOT + jobs_text(*g.girl),
            {action("Open", "girls", "Her details: health, jobs and items.", [this, g]() { open_girl(g.girl, g.building); }),
             action("Girls", "list", "Change her jobs, e.g. to rest.", [this, g]() { open_girls(g.building); })});
    } else if (hurt.size() > 1) {
        const sGirlAt g = hurt.front();
        add(EOfficeTone::DANGER, "health", std::to_string(hurt.size()) + " girls are badly hurt",
            "Health: " + names(hurt, name_value),
            {action("Girls", "list", "The girls of " + g.building->name() + ", where the worst hurt works.",
                    [this, g]() { open_girls(g.building); }),
             action("Open " + g.girl->FirstName(), "girls", "The worst hurt of them.",
                    [this, g]() { open_girl(g.girl, g.building); })});
    }

    // prisoners who could die
    std::vector<sGirlAt> prisoners;
    for (auto& prisoner : g_Game->dungeon().girls()) {
        if (prisoner.m_Girl && !prisoner.m_Girl->is_dead() && prisoner.m_Girl->health() <= HURT) {
            prisoners.push_back({prisoner.m_Girl, nullptr, prisoner.m_Girl->health()});
        }
    }
    if (!prisoners.empty()) {
        add(EOfficeTone::DANGER, "dungeon",
            prisoners.size() == 1 ? prisoners.front().girl->FullName() + " is badly hurt in the dungeon"
                                  : std::to_string(prisoners.size()) + " prisoners are badly hurt",
            "Health: " + names(prisoners, name_value),
            {action("Dungeon", "dungeon", "Your prisoners.", [this]() { push_window("Dungeon"); })});
    }

    // what went wrong last week
    int dangers = 0;
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding& building = buildings.get_building(i);
        if (building.m_Events.HasDanger()) ++dangers;
        building.girls().visit([&](const sGirl& girl) { if (girl.GetEvents().HasDanger()) ++dangers; });
    }
    if (dangers > 0) {
        add(EOfficeTone::DANGER, "warning",
            dangers == 1 ? "Something dangerous happened last week" : std::to_string(dangers) + " dangerous events last week",
            "The week summary lists them first",
            {action("Read", "list", "The week summary, only what needs you.", [this]() { open_summary(true); })});
    }

    // runaways
    const auto& runaways = g_Game->GetRunaways();
    if (!runaways.empty()) {
        std::vector<std::string> list;
        for (const auto& girl : runaways) list.push_back(girl->FullName());
        add(EOfficeTone::WARNING, "exit",
            runaways.size() == 1 ? list.front() + " ran away" : std::to_string(runaways.size()) + " girls ran away",
            "A gang on the mission \"Recapture\" can bring them back",
            {action("Gangs", "gangs", "Send a gang to find them.", [this]() { push_window("Gangs"); })});
    }

    // the buildings
    std::vector<cBuilding*> losing, filthy, unguarded;
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding* building = &buildings.get_building(i);
        if (building->week_profit() < 0) losing.push_back(building);
        if (building->filthiness() >= FILTHY) filthy.push_back(building);
        if (unsafe(*building)) unguarded.push_back(building);
    }
    std::stable_sort(losing.begin(), losing.end(), [](cBuilding* a, cBuilding* b) {
        return a->week_profit() < b->week_profit();
    });
    std::stable_sort(filthy.begin(), filthy.end(), [](cBuilding* a, cBuilding* b) { return a->filthiness() > b->filthiness(); });
    if (!losing.empty()) {
        cBuilding* b = losing.front();
        add(EOfficeTone::WARNING, "loss",
            losing.size() == 1 ? b->name() + " lost " + with_thousands(-b->week_profit()) + " last week"
                               : std::to_string(losing.size()) + " buildings lost money last week",
            losing.size() == 1 ? "Income " + with_thousands(b->m_Finance.total_earned() + b->goods_worth()) + DOT + "expenses " +
                                 with_thousands(b->m_Finance.total_upkeep() + b->m_CraftCost)
                               : names(losing, [](cBuilding* x) { return x->name() + " " + with_thousands(x->week_profit()); }),
            {action("Manage", "buildings", "Its girls, rooms and money.", [this, b]() { manage(b); })});
    }
    // what a building lacks to earn with its girls
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding* b = &buildings.get_building(i);
        const std::string need = building_need(*b);
        if (need.empty()) continue;
        if (b->can_auto_sell()) {
            add(EOfficeTone::WARNING, "coins", b->name() + " does not sell", need,
                {action("Setup", "buildings", "Turn on the automatic sale there.", [this, b]() {
                    set_active_building(b);
                    push_window("Building Setup");
                })});
        } else {
            add(EOfficeTone::WARNING, "buildings", b->name() + " lacks something", need,
                {action("Girls", "list", "Give a girl of " + b->name() + " the job.", [this, b]() { open_girls(b); })});
        }
    }
    if (!filthy.empty()) {
        cBuilding* b = filthy.front();
        add(EOfficeTone::WARNING, "filth",
            filthy.size() == 1 ? b->name() + " is filthy" : std::to_string(filthy.size()) + " buildings are filthy",
            filthy.size() == 1 ? "Filth " + std::to_string(b->filthiness()) + DOT + "a girl on a cleaning job brings it down"
                               : names(filthy, [](cBuilding* x) { return x->name() + " " + std::to_string(x->filthiness()); }),
            {action("Girls", "list", "Give a girl of " + b->name() + " a cleaning job.", [this, b]() { open_girls(b); })});
    }
    if (!unguarded.empty()) {
        cBuilding* b = unguarded.front();
        add(EOfficeTone::WARNING, "shield-low",
            unguarded.size() == 1 ? b->name() + " has low security" : std::to_string(unguarded.size()) + " brothels have low security",
            unguarded.size() == 1 ? "Security " + std::to_string(b->security()) + DOT + "a girl on security raises it"
                                  : names(unguarded, [](cBuilding* x) { return x->name() + " " + std::to_string(x->security()); }),
            {action("Girls", "list", "Give a girl of " + b->name() + " a security job.", [this, b]() { open_girls(b); })});
    }

    if (!tired.empty()) {
        const sGirlAt g = tired.front();
        add(EOfficeTone::WARNING, "tiredness",
            tired.size() == 1 ? g.girl->FullName() + " is exhausted" : std::to_string(tired.size()) + " girls are exhausted",
            tired.size() == 1 ? "Tiredness " + std::to_string(g.value) + DOT + g.building->name() + DOT + "rest helps"
                              : "Tiredness: " + names(tired, name_value),
            {action("Girls", "list", "Let them rest for a shift.", [this, g]() { open_girls(g.building); })});
    }
    if (!unhappy.empty()) {
        const sGirlAt g = unhappy.front();
        add(EOfficeTone::WARNING, "happiness",
            unhappy.size() == 1 ? g.girl->FullName() + " is unhappy" : std::to_string(unhappy.size()) + " girls are unhappy",
            unhappy.size() == 1 ? "Happiness " + std::to_string(g.value) + DOT + g.building->name()
                                : "Happiness: " + names(unhappy, name_value),
            {action("Open", "girls", "Her details.", [this, g]() { open_girl(g.girl, g.building); })});
    }

    // the objective
    if (sObjective* obj = g_Game->get_objective()) {
        if (obj->m_Limit >= 0 && obj->m_Limit <= DEADLINE) {
            std::string text = get_objective();
            text = text.substr(0, text.find('\n'));
            add(EOfficeTone::WARNING, "flag",
                obj->m_Limit <= 1 ? "Objective: last week" : "Objective: " + std::to_string(obj->m_Limit) + " weeks left",
                text, {});
        }
    }

    // chances
    int free_rooms = 0;
    std::vector<cBuilding*> with_rooms;
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding* building = &buildings.get_building(i);
        if (building->type() != BuildingType::BROTHEL) continue;
        const int free = building->free_rooms();
        if (free > 0) {
            free_rooms += free;
            with_rooms.push_back(building);
        }
    }
    if (free_rooms > 0) {
        add(EOfficeTone::INFO, "free-room",
            with_rooms.size() == 1 ? plural(free_rooms, "free room", "free rooms") + " in " + with_rooms.front()->name()
                                   : plural(free_rooms, "free room", "free rooms") + " in " + std::to_string(with_rooms.size()) + " brothels",
            "Empty rooms still cost upkeep",
            {action("Slave market", "b-slave-market", "Buy girls for the empty rooms.", [this]() { open_town("Slave Market"); })});
    }
    if (g_Game->CanWalkAround()) {
        add(EOfficeTone::INFO, "walk", "You can walk around town",
            std::string("Once a week") + DOT + "you may meet a girl who wants to work for you",
            {action("Walk", "walk", "Walk around town now.", [this]() { walk_around(); })});
    }

    // the most urgent first
    std::stable_sort(alerts.begin() + (std::ptrdiff_t)guests, alerts.end(), [](const sOfficeAlert& a, const sOfficeAlert& b) {
        return a.tone > b.tone;
    });
    return alerts;
}

sOfficeCard cScreenPlayerOffice::objective_card()
{
    sOfficeCard card;
    card.kicker = "Objective";
    card.icon = screen_parts::icon_file("flag");
    sObjective* obj = g_Game->get_objective();
    if (!obj) {
        card.title = "None right now";
        card.title_tone = QUIET;
        card.subtitle = "A new one can come any week";
        return card;
    }
    const int target = obj->m_Target;
    int now = -1;
    switch (obj->m_Objective) {
        case OBJECTIVE_REACHGOLDTARGET:
            card.title = "Bank " + with_thousands(target) + " gold";
            now = (int)std::min<long>(g_Game->GetBankMoney(), 2000000000L);
            break;
        case OBJECTIVE_GETNEXTBROTHEL:
            card.title = "Buy the next brothel";
            break;
        case OBJECTIVE_LAUNCHSUCCESSFULATTACK:
            card.title = "Win an attack";
            break;
        case OBJECTIVE_HAVEXGOONS:
            card.title = "Have " + plural(target, "gang", "gangs");
            now = g_Game->gang_manager().GetNumGangs();
            break;
        case OBJECTIVE_STEALXAMOUNTOFGOLD:
            card.title = "Steal " + with_thousands(target) + " gold";
            now = obj->m_SoFar;
            break;
        case OBJECTIVE_CAPTUREXCATACOMBGIRLS:
            card.title = "Capture " + std::to_string(target) + " catacomb girls";
            now = obj->m_SoFar;
            break;
        case OBJECTIVE_HAVEXMONSTERGIRLS:
            card.title = "Have " + std::to_string(target) + " monster girls";
            now = get_total_player_monster_girls();
            break;
        case OBJECTIVE_KIDNAPXGIRLS:
            card.title = "Kidnap " + plural(target, "girl", "girls");
            now = obj->m_SoFar;
            break;
        case OBJECTIVE_EXTORTXNEWBUSINESS:
            card.title = "Control " + plural(target, "business", "businesses");
            now = obj->m_SoFar;
            break;
        case OBJECTIVE_HAVEXAMOUNTOFGIRLS:
            card.title = "Have " + plural(target, "girl", "girls");
            now = get_total_player_girls();
            break;
        default:
            card.title = "Objective";
            break;
    }
    const std::string time = obj->m_Limit < 0 ? "No time limit"
                                              : obj->m_Limit <= 1 ? "Last week" : std::to_string(obj->m_Limit) + " weeks left";
    card.subtitle = time;
    if (now >= 0 && target > 0) {
        card.progress = (int)std::clamp(100LL * now / target, 0LL, 100LL);
        card.progress_text = with_thousands(now) + " / " + with_thousands(target);
    }
    card.tip = get_objective();
    return card;
}

sOfficeCard cScreenPlayerOffice::gangs_card()
{
    sOfficeCard card;
    card.kicker = "Gangs";
    card.icon = screen_parts::icon_file("gangs");
    auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    int men = 0;
    for (const auto& gang : gangs) men += gang->m_Num;
    if (gangs.empty()) {
        card.title = "No gangs";
        card.title_tone = QUIET;
        card.subtitle = "Hire one to guard and earn";
    } else {
        card.title = plural((long long)gangs.size(), "gang", "gangs");
        card.subtitle = plural(men, "man", "men") + DOT + plural(g_Game->gang_manager().GetNumBusinessExtorted(),
                                                                  "business", "businesses");
        for (const auto& gang : gangs) {
            card.lines.push_back(line(gang->name(), mission_name(gang->m_MissionID), "",
                                      plural(gang->m_Num, "man", "men") + ", " + mission_name(gang->m_MissionID) + "."));
        }
    }
    card.window = "Gangs";
    card.window_tip = "Hire gangs, send them on missions and equip them.";
    return card;
}

sOfficeCard cScreenPlayerOffice::dungeon_card()
{
    sOfficeCard card;
    card.kicker = "Dungeon";
    card.icon = screen_parts::icon_file("dungeon");
    cDungeon& dungeon = g_Game->dungeon();
    const int girls = dungeon.GetNumGirls();
    const int customers = dungeon.GetNumCusts();
    if (girls + customers == 0) {
        card.title = "Empty";
        card.title_tone = QUIET;
        card.subtitle = "No prisoners";
    } else {
        card.title = plural(girls + customers, "prisoner", "prisoners");
        card.subtitle = plural(girls, "girl", "girls") + DOT + plural(customers, "customer", "customers");
        for (auto& prisoner : dungeon.girls()) {
            if (!prisoner.m_Girl) continue;
            const bool hurt = prisoner.m_Girl->health() <= HURT;
            card.lines.push_back(line(prisoner.m_Girl->FullName(),
                                      prisoner.m_Weeks == 0 ? std::string("new") : plural(prisoner.m_Weeks, "week", "weeks"),
                                      hurt ? LOSS : "",
                                      "Health " + std::to_string(prisoner.m_Girl->health()) + ", " +
                                      plural(prisoner.m_Weeks, "week", "weeks") + " in the dungeon."));
        }
    }
    card.window = "Dungeon";
    card.window_tip = "Your prisoners: break, release or sell them.";
    return card;
}

sOfficeCard cScreenPlayerOffice::player_card()
{
    sOfficeCard card;
    card.kicker = "You";
    card.icon = screen_parts::icon_file("crown");
    const int talks = g_Game->GetTalkCount();
    if (g_Game->allow_cheats()) {
        card.title = "Unlimited interactions";
        card.subtitle = "Cheats are on";
    } else {
        card.title = plural(talks, "interaction", "interactions") + " left";
        card.title_tone = talks > 0 ? "" : WARN;
        card.subtitle = "More cost 1 000 gold each";
    }
    card.tip = "You need an interaction each time you talk to a girl. You get new ones every week.";
    {
        const int lessons = g_Game->household().lessons();
        card.lines.push_back(line("Your time", std::to_string(lessons) + " of " + std::to_string(household::LESSONS_A_WEEK),
                                  lessons < household::LESSONS_A_WEEK ? "" : WARN,
                                  "Your lessons and evenings this week. Choose \"Train\" when you talk to a girl: you teach her a sex skill yourself. Or "
                                  "invite her for an evening, which brings you closer. Each costs another interaction, and each girl has one lesson and "
                                  "one evening a week."));
        const sGirl* wife = g_Game->family().wife();
        const sGirl* favourite = g_Game->family().favourite();
        if (wife) {
            card.lines.push_back(line("Wife", wife->FirstName(), "",
                                      "You are married to " + wife->FullName() + "."));
        }
        if (favourite && favourite != wife) {
            card.lines.push_back(line("Favourite", favourite->FirstName(), "",
                                      favourite->FullName() + " has the best room of your house."));
        }
    }
    card.lines.push_back(line("Savings", with_thousands(g_Game->GetBankMoney())));
    {
        // stage 2c: the loan from the moneylender
        const sMoneylender& lender = g_Game->moneylender();
        if (lender.owes()) {
            std::string why = "You pay " + with_thousands(lender.interest()) + " gold of interest a week. Above " +
                              with_thousands(moneylender::DEBT_LIMIT) + " he sends reminders, then his collector, then "
                              "an assassin.";
            card.lines.push_back(line("Debt", with_thousands(lender.Debt), LOSS, why));
        }
    }
    {
        // stage R2: the customers who signed a note
        const sDebtBook& book = g_Game->debt_book();
        if (book.count() > 0) {
            card.lines.push_back(line("Customers owe", with_thousands(book.total()) + " (" +
                                      plural(book.count(), "note", "notes") + ")", "",
                                      "Customers who could not pay the full price signed a note for the rest and half "
                                      "again. Most pay within four weeks; the rest you sell, collect or forgive."));
        }
    }
    for (const auto& loan : g_Game->audiences().loans()) {
        card.lines.push_back(line(loan.Rival + " owes", with_thousands(loan.Due), "",
                                  loan.WeeksLeft > 0 ? "It pays you back in " + plural(loan.WeeksLeft, "week", "weeks") + "."
                                                     : std::string("It pays you back what it can each week.")));
    }
    card.lines.push_back(line("Disposition", g_Game->player().disposition_text()));
    // stage 3b: the suspicion and the raids moved to the town card
    card.lines.push_back(line("Beasts in your store", std::to_string(g_Game->storage().beasts()),
                              "",
                              "Beasts for the fights in the arena. A rancher on the farm breeds them, gangs bring them from "
                              "the catacombs, and the shop sells up to five a week."));
    if (g_Game->GetNumRunaways() > 0) {
        card.lines.push_back(line("Runaways", std::to_string(g_Game->GetNumRunaways()), LOSS));
    }
    for (int number : {1, 10}) {
        sOfficeAction buy{plural(number, "talk", "talks"), screen_parts::icon_file("buy"),
                          number == 1 ? "Costs 1 000 gold. You need an interaction each time you talk to a girl. You get new ones every week."
                                      : "Costs 10 000 gold.",
                          [this, number]() { buy_interactions(number); }};
        buy.off = g_Game->allow_cheats() || !g_Game->gold().afford(1000 * number);
        card.actions.push_back(std::move(buy));
    }
    return card;
}

sOfficeCard cScreenPlayerOffice::town_card()
{
    sOfficeCard card;
    card.kicker = "Town";
    card.icon = screen_parts::icon_file("b-mayor");
    const auto& town = g_Game->factions();
    int for_you = 0, against = 0;
    for (auto faction : factions::ALL) {
        const auto tier = town.tier(faction);
        if (tier == factions::ETier::FAVOURABLE || tier == factions::ETier::ALLY) ++for_you;
        if (tier == factions::ETier::HOSTILE || tier == factions::ETier::ENEMY) ++against;
    }
    if (for_you == 0 && against == 0) {
        card.title = "All neutral";
    } else if (against == 0) {
        card.title = std::to_string(for_you) + " on your side";
        card.title_tone = GAIN;
    } else if (for_you == 0) {
        card.title = std::to_string(against) + " against you";
        card.title_tone = LOSS;
    } else {
        card.title = std::to_string(for_you) + " for you" + DOT + std::to_string(against) + " against";
        card.title_tone = WARN;
    }
    card.subtitle = "How the town stands to you";
    card.tip = "How the factions of the town stand to you, from -100 to 100. Your deeds move them, and each week "
                   "they drift 5% back toward 0.";
    for (auto faction : factions::ALL) {
        const int standing = town.standing(faction);
        const char* tone = "";
        switch (factions::tier_of(standing)) {
            case factions::ETier::ALLY:
            case factions::ETier::FAVOURABLE: tone = GAIN; break;
            case factions::ETier::HOSTILE: tone = WARN; break;
            case factions::ETier::ENEMY: tone = LOSS; break;
            default: break;
        }
        card.lines.push_back(line(factions::short_name(faction), factions::standing_text(standing), tone,
                                  town.explain(faction)));
    }
    // stage 2c: the suspicion and the chance of a raid, with what raised it lately in the tooltip
    const int chance = law::raid_chance_now();
    const std::string why = law::explain_now();
    card.lines.push_back(line("Suspicion", g_Game->player().suss_text(), "", why));
    card.lines.push_back(line("Raids", chance > 0 ? std::to_string(chance) + "% a week" : "none",
                              chance > 0 ? LOSS : "", why));
    return card;
}

sOfficeCard cScreenPlayerOffice::rule_card()
{
    sOfficeCard card;
    card.kicker = "Rule of the town";
    card.icon = screen_parts::icon_file("town");
    const int held = rule::districts_held();
    const int beaten = rule::rivals_beaten();
    const int left = rule::rivals_left();
    if (left == 0 && beaten > 0) {
        // the last rival is beaten: the town is his (see cRivalManager::victory_text); the districts still show
        card.title = "The town is yours";
        card.title_tone = GAIN;
    } else {
        card.title = std::to_string(held) + " of " + std::to_string(districts::COUNT) + " districts";
        card.title_tone = held > 0 ? GAIN : "";
    }
    card.subtitle = beaten + left == 0 ? std::string("No rivals")
                                       : std::to_string(beaten) + " of " + std::to_string(beaten + left) + " rivals beaten";
    const int tributaries = rule::tributaries();
    const int allies = rule::allies();
    if (tributaries > 0) card.subtitle += DOT + plural(tributaries, "tributary", "tributaries");
    if (allies > 0) card.subtitle += DOT + plural(allies, "ally", "allies");
    card.tip = "You rule the town when you hold the majority of the businesses in each district and no rival "
                   "keeps a brothel. A rival is beaten when you take his brothel. Tributaries pay you each week; "
                   "allies keep the peace with you.";
    for (auto district : districts::ALL) {
        const bool yours = districts::player_majority(district);
        card.lines.push_back(line(districts::name(district), rule::district_value(district),
                                  yours ? GAIN : "", rule::district_text(district)));
    }
    // the brothels he took, with their class
    for (const cBuilding* brothel : rule::taken_brothels()) {
        card.lines.push_back(line(brothel->name(), establishment::class_data(brothel->brothel_class()).Name,
                                  "",
                                  "You took " + brothel->name() + " from a rival."));
    }
    return card;
}

static std::string fmt_objective(std::stringstream &ss, std::string desc, int limit, int sofar = -1)
{
    ss << desc;
    if (limit != -1) { ss << " in " << limit << " weeks"; }
    if (sofar > -1) { ss << "\n\t" << sofar << " acquired so far"; }
    ss << ".";
    return ss.str();
}

std::string get_objective() {
    std::stringstream ss;
    sObjective* obj = g_Game->get_objective();
    if (obj)
    {
        switch (obj->m_Objective)
        {
            case OBJECTIVE_REACHGOLDTARGET:
                ss << "End the week with " << obj->m_Target << " gold in the bank";
                if (obj->m_Limit != -1) ss << " within " << obj->m_Limit << " weeks";
                ss << "\n\t" << g_Game->GetBankMoney() << " gathered so far.";
                break;
            case OBJECTIVE_GETNEXTBROTHEL:
                fmt_objective(ss, "Purchase the next brothel", obj->m_Limit);
                break;
                /*----
                case OBJECTIVE_PURCHASENEWGAMBLINGHALL:
                fmt_objective(ss, "Purchase a gambling hall", obj->m_Limit);
                break;
                case OBJECTIVE_PURCHASENEWBAR:
                fmt_objective(ss, "Purchase a bar", obj->m_Limit);
                break;
                ----*/
            case OBJECTIVE_LAUNCHSUCCESSFULATTACK:
                fmt_objective(ss, "Launch a successful attack", obj->m_Limit);
                break;
            case OBJECTIVE_HAVEXGOONS:
                ss << "Have " << obj->m_Target << " gangs";
                fmt_objective(ss, "", obj->m_Limit);
                break;
            case OBJECTIVE_STEALXAMOUNTOFGOLD:
                ss << "Steal " << obj->m_Target << " gold";
                fmt_objective(ss, "", obj->m_Limit, obj->m_SoFar);
                break;
            case OBJECTIVE_CAPTUREXCATACOMBGIRLS:
                ss << "Capture " << obj->m_Target << " girls from the catacombs";
                fmt_objective(ss, "", obj->m_Limit, obj->m_SoFar);
                break;
            case OBJECTIVE_HAVEXMONSTERGIRLS:
                ss << "Have a total of " << obj->m_Target << " monster (non-human) girls";
                fmt_objective(ss, "", obj->m_Limit, get_total_player_monster_girls());
                break;
            case OBJECTIVE_KIDNAPXGIRLS:
                ss << "Kidnap " << obj->m_Target << " girls from the streets";
                fmt_objective(ss, "", obj->m_Limit, obj->m_SoFar);
                break;
            case OBJECTIVE_EXTORTXNEWBUSINESS:
                ss << "Control " << obj->m_Target << " city business";
                fmt_objective(ss, "", obj->m_Limit, obj->m_SoFar);
                break;
            case OBJECTIVE_HAVEXAMOUNTOFGIRLS:
                ss << "Have a total of " << obj->m_Target << " girls";
                fmt_objective(ss, "", obj->m_Limit, get_total_player_girls());
                break;
        }
    }
    else ss << "None";
    return ss.str();
}
