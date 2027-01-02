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
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "InterfaceProcesses.h"
#include "cHud.h"
#include "Family.h"
#include "Household.h"
#include "Audience.h"
#include "cOfficeView.h"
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

    sOfficeLine line(std::string label, std::string value, sColor dot = kit_color::TEXT_500,
                     sColor value_color = kit_color::TEXT_300, std::string tooltip = {}) {
        sOfficeLine l;
        l.label = std::move(label);
        l.value = std::move(value);
        l.dot = dot;
        l.value_color = value_color;
        l.tooltip = std::move(tooltip);
        return l;
    }

    std::string mission_name(int mission) {
        if (mission == MISS_DUNGEON) return "Breaking girls";
        std::string name = gang_mission_short_name(mission);
        return name.rfind("Error", 0) == 0 ? "On a mission" : name;
    }
}

cScreenPlayerOffice::cScreenPlayerOffice() = default;
cScreenPlayerOffice::~cScreenPlayerOffice() = default;

void cScreenPlayerOffice::setup_callbacks()
{
    m_View = std::make_unique<cOfficeView>();

    SetButtonCallback(m_BuyInteract_id, [this]() { buy_interactions(1); });
    SetButtonCallback(m_BuyInteract10_id, [this]() { buy_interactions(10); });

    // the office's letters stay as they were
    SetButtonHotKey(m_Menu_id, SDLK_ESCAPE);
    SetButtonHotKey(m_VisitTown_id, SDLK_T);
    SetButtonHotKey(m_VisitBuildings_id, SDLK_B);
    SetButtonHotKey(m_Dungeon_id, SDLK_D);

    SetButtonHotKey(m_GangManagement_id, SDLK_G);
    SetButtonHotKey(m_InventoryBtn_id, SDLK_I);
    SetButtonHotKey(m_Settings_id, SDLK_S);
    SetButtonHotKey(m_NextWeek_id, SDLK_N);
    SetButtonHotKey(m_TurnSummary_id, SDLK_M);

    SetButtonCallback(m_NextWeek_id, [this]() { next_week(); });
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
    Focused();
    refresh();
}

void cScreenPlayerOffice::process()
{
    if (!m_View) return;
    update_area();
    // e.g. another building made active in the HUD
    if (signature() != m_Signature) refresh();
    place_widgets();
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
    if (!m_View) return;
    m_Signature = signature();
    update_area();
    m_View->SetContent(build());

    // the interactions are bought with the buttons in the player's card
    const bool cheats = g_Game->allow_cheats();
    if (m_BuyInteract_id >= 0) DisableWidget(m_BuyInteract_id, cheats || !g_Game->gold().afford(1000));
    if (m_BuyInteract10_id >= 0) DisableWidget(m_BuyInteract10_id, cheats || !g_Game->gold().afford(10000));
    place_widgets();
}

void cScreenPlayerOffice::ShowVisitor(const sGirl* girl)
{
    m_Visitor = girl;
    if (girl) PrepareImage(m_GuestImage_id, *girl, EImageBaseType::PROFILE);
    HideWidget(m_GuestImage_id, girl == nullptr);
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

    // the buildings, in the order of the building list
    cBuilding* active = window_manager().GetActiveBuilding();
    sOfficeFinance& finance = content.finance;
    for (int i = 0; i < buildings.num_buildings(); ++i) {
        cBuilding* building = &buildings.get_building(i);
        sOfficeBuilding row;
        row.name = building->name();
        row.icon = hud_building_icon(building->type());
        // stage R2: a brothel shows its class
        row.type = building->type() == BuildingType::BROTHEL
                   ? establishment::class_data(building->brothel_class()).Name : type_name(building->type());
        row.active = building == active;
        row.girls = building->num_girls();
        row.rooms = building->num_rooms();
        row.filth = building->filthiness();
        row.security = building->security();
        row.profit = building->week_profit();
        row.dirty = row.filth >= FILTHY;
        row.unsafe = unsafe(*building);
        row.danger = had_danger(*building);
        row.open = [this, building]() { manage(building); };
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
    auto largest_first = [](std::vector<sOfficeMoney>& lines) {
        std::stable_sort(lines.begin(), lines.end(), [](const sOfficeMoney& a, const sOfficeMoney& b) {
            return a.value > b.value;
        });
        // the rest in one line
        if (lines.size() > 6) {
            long rest = 0;
            for (std::size_t i = 5; i < lines.size(); ++i) rest += lines[i].value;
            lines.resize(5);
            lines.push_back(sOfficeMoney{"Other buildings", rest});
        }
    };
    largest_first(finance.income_by);
    largest_first(finance.expenses_by);
    finance.note = g_Game->get_weeks_played() == 0 ? "No week played yet"
                                                   : "Week " + std::to_string(g_Game->get_weeks_played());

    // the same as a card, for narrow screens
    sOfficeCard& money = content.finance_card;
    money.kicker = "Last week";
    money.icon = "coins";
    money.title = signed_gold(finance.profit);
    money.title_color = finance.profit > 0 ? kit_color::GAIN : finance.profit < 0 ? kit_color::LOSS : kit_color::TEXT_100;
    money.subtitle = "Profit of your buildings";
    money.lines.push_back(line("Income", with_thousands(finance.income), kit_color::GAIN));
    money.lines.push_back(line("Expenses", with_thousands(finance.expenses), kit_color::LOSS));
    if (finance.goods > 0) {
        money.lines.push_back(line("Of it goods", with_thousands(finance.goods), kit_color::BRASS, kit_color::TEXT_300,
                                   "A part of the income is not gold: goods that went to your store, at what they sell for."));
    }
    if (!content.buildings.empty()) {
        auto best = std::max_element(content.buildings.begin(), content.buildings.end(),
                                     [](const sOfficeBuilding& a, const sOfficeBuilding& b) { return a.profit < b.profit; });
        auto worst = std::min_element(content.buildings.begin(), content.buildings.end(),
                                      [](const sOfficeBuilding& a, const sOfficeBuilding& b) { return a.profit < b.profit; });
        money.lines.push_back(line(best->name, signed_gold(best->profit), kit_color::TEXT_500,
                                   best->profit > 0 ? kit_color::GAIN : kit_color::TEXT_300, "Your best building last week."));
        if (worst != best) {
            money.lines.push_back(line(worst->name, signed_gold(worst->profit), kit_color::TEXT_500,
                                       worst->profit < 0 ? kit_color::LOSS : kit_color::TEXT_300,
                                       "Your weakest building last week."));
        }
    }
    money.tooltip = "Only your buildings: gangs, bribes and taxes are paid from your gold and are not counted here.";

    // in the first week there is no money yet to show: the guide takes its place
    content.guide = build_guide();
    if (!content.guide.empty()) {
        sOfficeCard guide;
        guide.kicker = "Getting started";
        guide.icon = "flag";
        int done = 0;
        const sOfficeGuideStep* now = nullptr;
        for (const auto& step : content.guide) {
            if (step.done) ++done;
            else if (!now) now = &step;
        }
        guide.title = now ? now->title : "Ready for the week";
        guide.subtitle = std::to_string(done) + " of " + std::to_string(content.guide.size()) + " steps done";
        for (const auto& step : content.guide) {
            guide.lines.push_back(line(step.title, step.done ? "Done" : (&step == now ? "Now" : ""),
                                       step.done ? kit_color::GAIN : (&step == now ? kit_color::BRASS : kit_color::TEXT_500),
                                       step.done ? kit_color::GAIN : kit_color::BRASS, step.text));
        }
        if (now) guide.actions = now->actions;
        guide.tooltip = "The first steps of a new game. They tick themselves as you do them, in any order.";
        content.finance_card = std::move(guide);
    }

    content.cards.push_back(objective_card());
    content.cards.push_back(gangs_card());
    content.cards.push_back(dungeon_card());
    content.cards.push_back(player_card());
    content.cards.push_back(town_card());
    content.cards.push_back(rule_card());
    return content;
}

std::vector<sOfficeGuideStep> cScreenPlayerOffice::build_guide()
{
    std::vector<sOfficeGuideStep> steps;
    if (g_Game->get_weeks_played() > 0) return steps;
    auto action = [](std::string label, const char* icon, std::string tooltip, std::function<void()> run) {
        return sOfficeAction{std::move(label), icon, std::move(tooltip), std::move(run)};
    };
    auto add = [&](const char* icon, std::string title, std::string text, bool done, std::vector<sOfficeAction> actions) {
        steps.push_back(sOfficeGuideStep{icon, std::move(title), std::move(text), done, std::move(actions)});
    };
    auto& buildings = g_Game->buildings();
    auto& gangs = g_Game->gang_manager();

    std::vector<sOfficeAction> find_girls{
            action("Slave market", "b-slave-market", "Buy girls for your brothel.", [this]() { open_town("Slave Market"); })};
    if (g_Game->CanWalkAround()) {
        find_girls.push_back(action("Walk", "walk", "Walk around town: you may meet a girl who wants to work for you.",
                                    [this]() { walk_around(); }));
    }
    add("girls", "Get your first girls",
        "Buy them at the slave market, or walk around town and meet one. They live in your brothel.",
        buildings.total_girls() > 0, std::move(find_girls));

    const bool working = buildings.total_girls_with([](const sGirl& girl) { return !girl.is_resting(); }) > 0;
    add("list", "Give them jobs",
        "On the Girls page, choose what each girl does in the day shift and at night. New girls only rest.",
        working, {action("Girls", "girls", "The girls of the active building, and their jobs.",
                         [this]() { open_girls(nullptr); })});

    const int hireable = gangs.GetNumHireableGangs();
    add("gangs", "Hire a gang",
        "Gangs guard your buildings and work for you in town." +
        (hireable > 0 ? std::string(" ") + plural(hireable, "gang is", "gangs are") + " for hire now." : std::string()),
        gangs.GetNumGangs() > 0, {action("Gangs", "gangs", "Hire gangs and send them on missions.",
                                         [this]() { push_window("Gangs"); })});

    bool extorting = gangs.GetNumBusinessExtorted() > 0;
    for (const auto& gang : gangs.GetPlayerGangs()) {
        if (gang && gang->m_MissionID == MISS_EXTORTION) extorting = true;
    }
    add("coins", "Send a gang to extort businesses",
        "Businesses you control pay you every week, and you need them to buy more buildings.",
        extorting, {action("Gangs", "gangs", "Choose the gang's mission: Extortion.", [this]() { push_window("Gangs"); })});

    add("next-week", "Play the week",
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
        alert.icon = icon;
        alert.title = std::move(title);
        alert.detail = std::move(detail);
        alert.actions = std::move(actions);
        alerts.push_back(std::move(alert));
    };
    auto action = [](std::string label, const char* icon, std::string tooltip, std::function<void()> run) {
        return sOfficeAction{std::move(label), icon, std::move(tooltip), std::move(run)};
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
            "A gang on \"Finding escaped girls\" can bring them back",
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
    card.icon = "flag";
    sObjective* obj = g_Game->get_objective();
    if (!obj) {
        card.title = "None right now";
        card.title_color = kit_color::TEXT_300;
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
        card.lines.push_back(line("Now", with_thousands(now), now >= target ? kit_color::GAIN : kit_color::WARN));
        card.lines.push_back(line("Goal", with_thousands(target), kit_color::INFO));
        card.progress = std::clamp((float)now / (float)target, 0.f, 1.f);
        card.progress_left = with_thousands(now) + " / " + with_thousands(target);
        card.progress_right = obj->m_Limit < 0 ? "" : time;
    }
    if (obj->m_Limit >= 0) {
        card.lines.push_back(line("Time left", time, obj->m_Limit <= DEADLINE ? kit_color::WARN : kit_color::INFO,
                                  obj->m_Limit <= DEADLINE ? kit_color::WARN : kit_color::TEXT_300));
    }
    card.tooltip = get_objective();
    return card;
}

sOfficeCard cScreenPlayerOffice::gangs_card()
{
    sOfficeCard card;
    card.kicker = "Gangs";
    card.icon = "gangs";
    auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    int men = 0;
    for (const auto& gang : gangs) men += gang->m_Num;
    if (gangs.empty()) {
        card.title = "No gangs";
        card.title_color = kit_color::TEXT_300;
        card.subtitle = "Hire one to guard and earn";
    } else {
        card.title = plural((long long)gangs.size(), "gang", "gangs");
        card.subtitle = plural(men, "man", "men") + DOT + plural(g_Game->gang_manager().GetNumBusinessExtorted(),
                                                                  "business", "businesses");
        for (const auto& gang : gangs) {
            card.lines.push_back(line(gang->name(), mission_name(gang->m_MissionID), kit_color::INFO, kit_color::TEXT_300,
                                      plural(gang->m_Num, "man", "men") + ", " + mission_name(gang->m_MissionID) + "."));
        }
    }
    card.actions.push_back(sOfficeAction{"Gangs", "gangs", "Hire gangs, send them on missions and equip them.",
                                         [this]() { push_window("Gangs"); }});
    return card;
}

sOfficeCard cScreenPlayerOffice::dungeon_card()
{
    sOfficeCard card;
    card.kicker = "Dungeon";
    card.icon = "dungeon";
    cDungeon& dungeon = g_Game->dungeon();
    const int girls = dungeon.GetNumGirls();
    const int customers = dungeon.GetNumCusts();
    if (girls + customers == 0) {
        card.title = "Empty";
        card.title_color = kit_color::TEXT_300;
        card.subtitle = "No prisoners";
    } else {
        card.title = plural(girls + customers, "prisoner", "prisoners");
        card.subtitle = plural(girls, "girl", "girls") + DOT + plural(customers, "customer", "customers");
        for (auto& prisoner : dungeon.girls()) {
            if (!prisoner.m_Girl) continue;
            const bool hurt = prisoner.m_Girl->health() <= HURT;
            card.lines.push_back(line(prisoner.m_Girl->FullName(),
                                      prisoner.m_Weeks == 0 ? std::string("new") : plural(prisoner.m_Weeks, "week", "weeks"),
                                      hurt ? kit_color::LOSS : kit_color::TEXT_500, kit_color::TEXT_300,
                                      "Health " + std::to_string(prisoner.m_Girl->health()) + ", " +
                                      plural(prisoner.m_Weeks, "week", "weeks") + " in the dungeon."));
        }
    }
    card.actions.push_back(sOfficeAction{"Dungeon", "dungeon", "Your prisoners: break, release or sell them.",
                                         [this]() { push_window("Dungeon"); }});
    return card;
}

sOfficeCard cScreenPlayerOffice::player_card()
{
    sOfficeCard card;
    card.kicker = "You";
    card.icon = "crown";
    const int talks = g_Game->GetTalkCount();
    if (g_Game->allow_cheats()) {
        card.title = "Unlimited interactions";
        card.subtitle = "Cheats are on";
    } else {
        card.title = plural(talks, "interaction", "interactions") + " left";
        card.title_color = talks > 0 ? kit_color::TEXT_100 : kit_color::WARN;
        card.subtitle = "More cost 1 000 gold each";
    }
    card.tooltip = "You need an interaction each time you talk to a girl. You get new ones every week.";
    {
        const int lessons = g_Game->household().lessons();
        card.lines.push_back(line("Your time", std::to_string(lessons) + " of " + std::to_string(household::LESSONS_A_WEEK),
                                  lessons < household::LESSONS_A_WEEK ? kit_color::TEXT_300 : kit_color::WARN, kit_color::TEXT_300,
                                  "Your lessons and evenings this week. Choose \"Train\" when you talk to a girl: you teach her a sex skill yourself. Or "
                                  "invite her for an evening, which brings you closer. Each costs another interaction, and each girl has one lesson and "
                                  "one evening a week."));
        const sGirl* wife = g_Game->family().wife();
        const sGirl* favourite = g_Game->family().favourite();
        if (wife) {
            card.lines.push_back(line("Wife", wife->FirstName(), kit_color::BRASS, kit_color::TEXT_300,
                                      "You are married to " + wife->FullName() + "."));
        }
        if (favourite && favourite != wife) {
            card.lines.push_back(line("Favourite", favourite->FirstName(), kit_color::BRASS, kit_color::TEXT_300,
                                      favourite->FullName() + " has the best room of your house."));
        }
    }
    card.lines.push_back(line("Savings", with_thousands(g_Game->GetBankMoney()), kit_color::BRASS));
    {
        // stage 2c: the loan from the moneylender
        const sMoneylender& lender = g_Game->moneylender();
        if (lender.owes()) {
            std::string why = "You pay " + with_thousands(lender.interest()) + " gold of interest a week. Above " +
                              with_thousands(moneylender::DEBT_LIMIT) + " he sends reminders, then his collector, then "
                              "an assassin.";
            card.lines.push_back(line("Debt", with_thousands(lender.Debt), kit_color::LOSS,
                                      kit_color::LOSS, why));
        }
    }
    {
        // stage R2: the customers who signed a note
        const sDebtBook& book = g_Game->debt_book();
        if (book.count() > 0) {
            card.lines.push_back(line("Customers owe", with_thousands(book.total()) + " (" +
                                      plural(book.count(), "note", "notes") + ")", kit_color::GAIN, kit_color::TEXT_300,
                                      "Customers who could not pay the full price signed a note for the rest and half "
                                      "again. Most pay within four weeks; the rest you sell, collect or forgive."));
        }
    }
    for (const auto& loan : g_Game->audiences().loans()) {
        card.lines.push_back(line(loan.Rival + " owes", with_thousands(loan.Due), kit_color::GAIN, kit_color::TEXT_300,
                                  loan.WeeksLeft > 0 ? "It pays you back in " + plural(loan.WeeksLeft, "week", "weeks") + "."
                                                     : std::string("It pays you back what it can each week.")));
    }
    card.lines.push_back(line("Disposition", g_Game->player().disposition_text(), kit_color::INFO));
    // stage 3b: the suspicion and the raids moved to the town card
    card.lines.push_back(line("Beasts in your store", std::to_string(g_Game->storage().beasts()),
                              kit_color::TEXT_500, kit_color::TEXT_300,
                              "Beasts for the fights in the arena. A rancher on the farm breeds them, gangs bring them from "
                              "the catacombs, and the shop sells up to five a week."));
    if (g_Game->GetNumRunaways() > 0) {
        card.lines.push_back(line("Runaways", std::to_string(g_Game->GetNumRunaways()), kit_color::LOSS, kit_color::LOSS));
    }
    card.widget_rows = 1;
    return card;
}

sOfficeCard cScreenPlayerOffice::town_card()
{
    sOfficeCard card;
    card.kicker = "Town";
    card.icon = "b-mayor";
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
        card.title_color = kit_color::GAIN;
    } else if (for_you == 0) {
        card.title = std::to_string(against) + " against you";
        card.title_color = kit_color::LOSS;
    } else {
        card.title = std::to_string(for_you) + " for you" + DOT + std::to_string(against) + " against";
        card.title_color = kit_color::WARN;
    }
    card.subtitle = "How the town stands to you";
    card.tooltip = "How the factions of the town stand to you, from -100 to 100. Your deeds move them, and each week "
                   "they drift 5% back toward 0.";
    for (auto faction : factions::ALL) {
        const int standing = town.standing(faction);
        sColor color = kit_color::TEXT_300;
        sColor dot = kit_color::TEXT_500;
        switch (factions::tier_of(standing)) {
            case factions::ETier::ALLY:
            case factions::ETier::FAVOURABLE: color = dot = kit_color::GAIN; break;
            case factions::ETier::HOSTILE: color = dot = kit_color::WARN; break;
            case factions::ETier::ENEMY: color = dot = kit_color::LOSS; break;
            default: break;
        }
        card.lines.push_back(line(factions::short_name(faction), factions::standing_text(standing), dot, color,
                                  town.explain(faction)));
    }
    // stage 2c: the suspicion and the chance of a raid, with what raised it lately in the tooltip
    const int chance = law::raid_chance_now();
    const std::string why = law::explain_now();
    card.lines.push_back(line("Suspicion", g_Game->player().suss_text(), kit_color::INFO, kit_color::TEXT_300, why));
    card.lines.push_back(line("Raids", chance > 0 ? std::to_string(chance) + "% a week" : "none",
                              chance > 0 ? kit_color::LOSS : kit_color::TEXT_500,
                              chance > 0 ? kit_color::LOSS : kit_color::TEXT_300, why));
    return card;
}

sOfficeCard cScreenPlayerOffice::rule_card()
{
    sOfficeCard card;
    card.kicker = "Rule of the town";
    card.icon = "town";
    const int held = rule::districts_held();
    const int beaten = rule::rivals_beaten();
    const int left = rule::rivals_left();
    if (left == 0 && beaten > 0) {
        // the last rival is beaten: the town is his (see cRivalManager::victory_text); the districts still show
        card.title = "The town is yours";
        card.title_color = kit_color::GAIN;
    } else {
        card.title = std::to_string(held) + " of " + std::to_string(districts::COUNT) + " districts";
        card.title_color = held > 0 ? kit_color::GAIN : kit_color::TEXT_100;
    }
    card.subtitle = beaten + left == 0 ? std::string("No rivals")
                                       : std::to_string(beaten) + " of " + std::to_string(beaten + left) + " rivals beaten";
    const int tributaries = rule::tributaries();
    const int allies = rule::allies();
    if (tributaries > 0) card.subtitle += DOT + plural(tributaries, "tributary", "tributaries");
    if (allies > 0) card.subtitle += DOT + plural(allies, "ally", "allies");
    card.tooltip = "You rule the town when you hold the majority of the businesses in each district and no rival "
                   "keeps a brothel. A rival is beaten when you take his brothel. Tributaries pay you each week; "
                   "allies keep the peace with you.";
    for (auto district : districts::ALL) {
        const bool yours = districts::player_majority(district);
        card.lines.push_back(line(districts::name(district), rule::district_value(district),
                                  yours ? kit_color::GAIN : kit_color::TEXT_500,
                                  yours ? kit_color::GAIN : kit_color::TEXT_300, rule::district_text(district)));
    }
    // the brothels he took, with their class
    for (const cBuilding* brothel : rule::taken_brothels()) {
        card.lines.push_back(line(brothel->name(), establishment::class_data(brothel->brothel_class()).Name,
                                  kit_color::BRASS, kit_color::TEXT_300,
                                  "You took " + brothel->name() + " from a rival."));
    }
    return card;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Drawing and input
// ---------------------------------------------------------------------------------------------------------------------

void cScreenPlayerOffice::update_area()
{
    const CGraphics& gfx = window_manager().GetGraphics();
    const int top = HasHud() ? window_manager().GetTheme().hud_height() : 0;
    SDL_Rect area{0, top, gfx.GetWidth(), gfx.GetHeight() - top};
    const SDL_Rect& now = m_View->Area();
    if (area.x != now.x || area.y != now.y || area.w != now.w || area.h != now.h) m_View->SetArea(area);

    // the buttons of the title row, at their own widths
    int width = 0;
    int shown = 0;
    for (int id : {m_TurnSummary_id, m_Settings_id, m_Menu_id}) {
        cUIWidget* widget = id >= 0 ? GetWidget(id) : nullptr;
        if (!widget || widget->IsHidden()) continue;
        width += widget->GetWidth();
        ++shown;
    }
    if (shown > 1) width += (shown - 1) * window_manager().GetTheme().ui_px(8);
    m_View->SetHeaderWidth(width);
}

void cScreenPlayerOffice::place_widgets()
{
    if (!m_View) return;
    const cTheme& theme = window_manager().GetTheme();
    const SDL_Rect header = m_View->HeaderButtons();
    int x = header.x;
    for (int id : {m_TurnSummary_id, m_Settings_id, m_Menu_id}) {
        cUIWidget* widget = id >= 0 ? GetWidget(id) : nullptr;
        if (!widget || widget->IsHidden()) continue;
        widget->SetPosition(x, header.y, widget->GetWidth(), header.h);
        x += widget->GetWidth() + theme.ui_px(8);
    }

    // Buy 1 and Buy 10 at the bottom of the player's card
    const auto& cards = m_View->Cards();
    for (int c = 0; c < (int)cards.size(); ++c) {
        if (cards[c]->widget_rows <= 0) continue;
        const SDL_Rect row = m_View->CardWidgets(c);
        const int gap = theme.ui_px(8);
        const int w = (row.w - gap) / 2;
        if (cUIWidget* one = m_BuyInteract_id >= 0 ? GetWidget(m_BuyInteract_id) : nullptr) {
            one->SetPosition(row.x, row.y, w, row.h);
        }
        if (cUIWidget* ten = m_BuyInteract10_id >= 0 ? GetWidget(m_BuyInteract10_id) : nullptr) {
            ten->SetPosition(row.x + w + gap, row.y, row.w - w - gap, row.h);
        }
    }
}

bool cScreenPlayerOffice::widget_at(int x, int y) const
{
    for (const auto& widget : m_Widgets) {
        if (widget->IsHidden()) continue;
        if (widget->IsOver(x, y)) return true;
    }
    return false;
}

void cScreenPlayerOffice::Draw(const CGraphics& gfx)
{
    if (!m_View) {
        cPlayerOfficeScreenBase::Draw(gfx);
        return;
    }
    place_widgets();
    m_View->Draw();
    for (auto& widget : m_Widgets) widget->Draw(gfx);
}

void cScreenPlayerOffice::MouseClick(int x, int y, bool down)
{
    if (!m_View) {
        cPlayerOfficeScreenBase::MouseClick(x, y, down);
        return;
    }
    if (down) {
        m_ClickOnWidget = widget_at(x, y);
        if (m_ClickOnWidget || !m_View->MouseDown(x, y)) cPlayerOfficeScreenBase::MouseClick(x, y, down);
        return;
    }
    if (m_ClickOnWidget) {
        m_ClickOnWidget = false;
        cPlayerOfficeScreenBase::MouseClick(x, y, down);
        return;
    }
    if (!m_View->MouseUp(x, y)) cPlayerOfficeScreenBase::MouseClick(x, y, down);
}

void cScreenPlayerOffice::MouseWheel(int x, int y, bool down)
{
    if (m_View && !widget_at(x, y) && m_View->Wheel(x, y, down)) return;
    cPlayerOfficeScreenBase::MouseWheel(x, y, down);
}

void cScreenPlayerOffice::UpdateWindow(int x, int y)
{
    cPlayerOfficeScreenBase::UpdateWindow(x, y);
    if (!m_View) return;
    if (widget_at(x, y)) m_View->MouseMove(-1, -1);
    else m_View->MouseMove(x, y);
}

void cScreenPlayerOffice::OnKeyPress(sKeyPress keysym)
{
    if (m_View && m_View->Key(keysym)) {
        MarkKeyHandled();
        return;
    }
    cPlayerOfficeScreenBase::OnKeyPress(keysym);
}

bool cScreenPlayerOffice::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    if (!m_View || widget_at(x, y)) return false;
    return m_View->TooltipAt(x, y, key, content);
}

std::shared_ptr<cInterfaceWindow> screens::cPlayerOfficeScreenBase::create() {
    return std::make_shared<cScreenPlayerOffice>();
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
