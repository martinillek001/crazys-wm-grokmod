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

// The gangs screen: the mission of a gang is picked in its row from a list with costs and descriptions, for one gang or
// all the chosen ones, by mouse or by keys; hiring and firing, the supplies, the catacomb loot and the planned heist.

#include "doctest.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cTariff.h"
#include "interface/cRmlUi.h"
#include "screens/cMissionPicker.h"
#include "screens/cScreenGangs.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A game with three gangs of your own and more for hire.
    struct sGangsUi : test_game::sScreens {
        explicit sGangsUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            g_Game->gold().misc_credit(20000);
            auto& gangs = manager();
            while (gangs.GetNumHireableGangs() < 6) gangs.AddNewGang();
            gangs.HireGangs({0, 1, 2});
            for (auto& gang : gangs.GetPlayerGangs()) {
                gang->m_MissionID = MISS_GUARDING;
                gang->m_Num = 9;
            }
            for (auto& gang : gangs.GetHireableGangs()) gang->m_Num = 8;
            gangs.GetGang(1)->m_MissionID = MISS_PETYTHEFT;
            gangs.BuyHealingPotions(12, false);
            gangs.BuyNets(8, false);
            window_manager().SetActiveBuilding(game.brothel);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Player's Office"));
            screen = std::make_shared<cScreenGangs>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
        }

        static cGangManager& manager() { return g_Game->gang_manager(); }
        test_game::cPageProbe see() {
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Gangs");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        cMissionPicker& picker() { return screen->mission_picker(); }
        int mission(int gang) { return manager().GetGang(gang)->m_MissionID; }
        int find_row(int mission) {
            const auto& rows = picker().Rows();
            for (int i = 0; i < (int)rows.size(); ++i) if (!rows[i].heading && rows[i].mission == mission) return i;
            return -1;
        }
        void click_at(const SDL_Rect& at) {
            REQUIRE(at.w > 0);
            const int x = at.x + at.w / 2, y = at.y + at.h / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        void pick(int mission) { click_at(picker().RowRect(find_row(mission))); }
        void hold(SDL_Keycode key, bool down) {
            window_manager().OnKeyEvent(sKeyPress{SDL_GetScancodeFromKey(key, nullptr), key, SDL_KMOD_NONE}, down);
        }
        void confirm() {
            REQUIRE(top() == "ModalWindow");
            press(SDLK_TAB);
            press(SDLK_RETURN);
            for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        }

        std::shared_ptr<cScreenGangs> screen;
    };

    using ids = std::vector<int>;

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
}

TEST_CASE("gangs: the mission list offers every mission once, grouped, with its cost") {
    sGangsUi ui;
    if (!ui.ok) return;
    std::vector<const sGang*> chosen{g_Game->gang_manager().GetGang(1)};
    auto rows = make_mission_picker_rows(chosen);
    std::vector<int> missions;
    int headings = 0;
    for (const auto& row : rows) {
        if (row.heading) { ++headings; continue; }
        missions.push_back(row.mission);
        CHECK(row.cost == g_Game->tariff().goon_mission_cost(row.mission));
        CHECK_FALSE(row.icon.empty());
        CHECK(row.current == (row.mission == MISS_PETYTHEFT));
        if (row.mission == MISS_GUARDING) CHECK(row.gangs == 2);
        if (row.mission == MISS_PETYTHEFT) CHECK(row.gangs == 1);
    }
    CHECK(headings == 3);
    std::sort(missions.begin(), missions.end());
    std::vector<int> expected(GANG_MISSION_CHOICES);
    for (int i = 0; i < GANG_MISSION_CHOICES; ++i) expected[i] = i;
    expected.push_back(MISS_HEIST);     // not among the missions of the W and S keys
    CHECK(missions == expected);
    CHECK(gang_mission_choice_name(MISS_EXTORTION) == "Acquire territory");
    CHECK(gang_mission_notes(MISS_EXTORTION).find("pays you every week") != std::string::npos);
    // stage 3c: and where the gangs extort
    CHECK(gang_mission_notes(MISS_EXTORTION).find("Your gangs extort in the Market (0 of 70 are yours)") !=
          std::string::npos);
    CHECK(gang_mission_notes(MISS_SABOTAGE).find("Declare war") != std::string::npos);
    CHECK(gang_mission_notes(MISS_KIDNAPP).find("nets") != std::string::npos);
    CHECK(gang_mission_notes(MISS_GUARDING).empty());
}

TEST_CASE("gangs: the table and the card fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sGangsUi ui(width, height);
        if (!ui.ok) return;
        ui.manager().GetGang(2)->m_Num = 4;
        ui.manager().GetGang(0)->m_MissionID = MISS_CATACOMBS;     // the longest text
        auto page = ui.see();
        ui.save("gangs");
        CHECK(page.text("#gang-0 .c-name .name") == ui.manager().GetGang(0)->name());
        CHECK(page.text("#gang-1 .mission") == "Petty theft");
        CHECK(page.text("#gang-2 .chips") == "Few men");
        CHECK(page.text("#who .title") == ui.manager().GetGang(0)->name());
        CHECK(page.text("#mission .name") == "Catacombs");
        CHECK(page.text(".about").rfind("3 of 8 gangs", 0) == 0);

        const SDL_Rect card = page.area("#card"), list = page.area("#list");
        CHECK(list.x + list.w <= card.x);
        CHECK(card.x + card.w <= width);
        for (const char* part : {"#mission", "#upgrade", "#fire", "#supply-0", "#supply-0 .b20", "#supply-0 .keep", "#supply-1 .keep", "#split",
                                 "#loot-girls", "#loot-items", "#loot-beasts"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), card));
        }
        // what is below is not covered by what is above
        CHECK(page.area("#who").y + page.area("#who").h <= page.area("#upgrade").y);
        CHECK(page.area("#who").h > height / 7);
        for (const char* part : {"#back", "#gang-0", "#gang-0 .numbers", "#recruit-0", "#plan", "#foot"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        for (auto [head, cell] : {std::pair{".heads .c-mission", "#gang-0 .c-mission"}, std::pair{".heads .numbers", "#gang-0 .numbers"},
                                  std::pair{".heads .numbers", "#recruit-0 .numbers"}}) {
            CHECK(std::abs(page.area(head).x - page.area(cell).x) <= 2);
        }
        CHECK(page.area("#gang-0 .c-name .name").w > width / 14);
        for (int i = 0; i < 8; ++i) {
            const std::string head = ".heads .numbers .s-number:nth-child(" + std::to_string(i + 1) + ") .head";
            CAPTURE(i);
            if (page.shown(head)) CHECK(inside(page.area(head), list));
        }

        // the list has two orders more with an arena, and still fits
        g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        page.click("#gang-0 .mission");
        REQUIRE(ui.picker().IsOpen());
        const SDL_Rect open = ui.picker().Rect();
        CHECK(inside(open, SDL_Rect{0, window_manager().GetTheme().hud_height(), width, height}));
        for (int row = 0; row < static_cast<int>(ui.picker().Rows().size()); ++row) CHECK(inside(ui.picker().RowRect(row), open));
        REQUIRE(ui.find_row(MISS_ESCORT) == ui.find_row(MISS_SCOUT) - 1);
        ui.save("gangs_picker");
        ui.pick(MISS_SCOUT);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mission(0) == MISS_SCOUT);
    }
}

TEST_CASE("gangs: a click on a gang's mission opens the list, and a click in it sets the mission") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK(ui.screen->chosen() == ids{0});
    page.click("#gang-1 .mission");
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.screen->chosen() == ids{1});
    // it starts on its mission
    CHECK(ui.picker().Highlighted() == ui.find_row(MISS_PETYTHEFT));
    CHECK(ui.picker().Rows()[ui.picker().Highlighted()].current);
    ui.pick(MISS_CATACOMBS);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(0) == MISS_GUARDING);
    CHECK(ui.mission(1) == MISS_CATACOMBS);
    CHECK(ui.mission(2) == MISS_GUARDING);
    CHECK(page.text("#gang-1 .mission") == "Catacombs");
    CHECK(ui.screen->chosen() == ids{1});

    // a click outside closes it and changes nothing
    page.click("#gang-0 .mission");
    REQUIRE(ui.picker().IsOpen());
    ui.click_at(SDL_Rect{ui.width - 20, ui.height - 20, 10, 10});
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(0) == MISS_GUARDING);
}

TEST_CASE("gangs: one mission for several gangs") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    page.click("#gang-0 .mission");
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.top() == "Gangs");     // Escape closed the list, not the screen

    ui.hold(SDLK_LCTRL, true);
    page.click("#gang-2 .c-name");
    ui.hold(SDLK_LCTRL, false);
    REQUIRE(ui.screen->chosen() == ids{0, 2});
    CHECK(page.text("#who .title") == "2 gangs");
    page.click("#gang-2 .mission");
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.picker().Rows()[ui.find_row(MISS_GUARDING)].current);
    ui.pick(MISS_TRAINING);
    CHECK(ui.mission(0) == MISS_TRAINING);
    CHECK(ui.mission(1) == MISS_PETYTHEFT);
    CHECK(ui.mission(2) == MISS_TRAINING);
    CHECK(ui.screen->chosen() == ids{0, 2});     // they stay chosen

    page.click("#all");
    CHECK(ui.screen->chosen() == ids{0, 1, 2});
    CHECK(page.text("#mission .name") == "2 different missions");
    page.click("#mission");
    ui.pick(MISS_RECRUIT);
    for (int i = 0; i < 3; ++i) CHECK(ui.mission(i) == MISS_RECRUIT);

    // better weapons for all of them
    const int before = g_Game->gold().ival();
    int cost = 0;
    for (int i = 0; i < 3; ++i) {
        ui.manager().GetGang(i)->set_weapon_level(i + 1);
        cost += cGangManager::WeaponUpgradeCost(*ui.manager().GetGang(i));
    }
    ui.screen->init(false);
    page.click("#upgrade");
    CHECK(before - g_Game->gold().ival() == cost);
    CHECK(ui.manager().GetGang(0)->weapon_level() == 2);
    CHECK(ui.manager().GetGang(1)->weapon_level() == 3);
    CHECK_FALSE(page.disabled("#upgrade"));
    page.click("#gang-2 .c-name");
    CHECK(page.disabled("#upgrade"));
}

TEST_CASE("gangs: keys open the list, move in it and choose; W and S step the mission") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    ui.press(SDLK_RETURN);
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.picker().Highlighted() == ui.find_row(MISS_GUARDING));
    ui.press(SDLK_DOWN);        // Spy on girls follows Guarding
    CHECK(ui.picker().Highlighted() == ui.find_row(MISS_SPYGIRLS));
    ui.press(SDLK_RETURN);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(0) == MISS_SPYGIRLS);
    ui.press(SDLK_S);
    CHECK(ui.mission(0) == MISS_SPYGIRLS + 1);
    ui.press(SDLK_W);
    CHECK(ui.mission(0) == MISS_SPYGIRLS);

    ui.press(SDLK_DOWN);
    CHECK(ui.screen->chosen() == ids{1});
    ui.press(SDLK_A);
    CHECK(ui.screen->chosen() == ids{0});
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("gangs: hire and fire") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    auto& recruits = ui.manager().GetHireableGangs();
    const std::string second = recruits[1]->name(), first = recruits[0]->name();
    page.click("#recruit-1 button");
    REQUIRE(ui.manager().GetNumGangs() == 4);
    CHECK(ui.manager().GetGang(3)->name() == second);
    CHECK(ui.screen->chosen() == ids{3});
    ui.press(SDLK_Q);
    ui.press(SDLK_SPACE);
    REQUIRE(ui.manager().GetNumGangs() == 5);
    CHECK(ui.manager().GetGang(4)->name() == first);
    page.click("#recruit-0 .c-name", 2);
    CHECK(ui.manager().GetNumGangs() == 6);

    // no room
    while (ui.manager().GetNumGangs() < ui.manager().GetMaxNumGangs()) {
        ui.manager().AddNewGang();
        ui.manager().HireGangs({0});
    }
    ui.manager().AddNewGang();
    ui.screen->init(false);
    CHECK(page.disabled("#recruit-0 button"));
    CHECK(page.text("#hire-hint").find("as many gangs as you can keep") != std::string::npos);
    const int most = ui.manager().GetNumGangs();
    page.click("#recruit-0 button");
    ui.press(SDLK_SPACE);
    CHECK(ui.manager().GetNumGangs() == most);

    // firing asks first
    const std::string stays = ui.manager().GetGang(1)->name();
    page.click("#gang-0 .c-name");
    page.click("#gang-2 .check");
    page.click("#fire");
    ui.save("gangs_fire");
    ui.press(SDLK_ESCAPE);
    window_manager().UpdateCurrent();
    CHECK(ui.manager().GetNumGangs() == most);
    page.click("#fire");
    ui.confirm();
    CHECK(ui.manager().GetNumGangs() == most - 2);
    CHECK(ui.manager().GetGang(0)->name() == stays);
    CHECK(ui.screen->chosen().size() == 1);

    ui.manager().GetPlayerGangs().clear();
    ui.manager().GetHireableGangs().clear();
    ui.screen->init(false);
    CHECK(page.shown("#nobody"));
    CHECK(page.shown("#empty"));
    CHECK(page.text("#hire-hint") == "No gangs for hire this week.");
    for (auto key : {SDLK_UP, SDLK_DOWN, SDLK_Q, SDLK_E, SDLK_W, SDLK_S, SDLK_SPACE, SDLK_RETURN}) ui.press(key);
    CHECK(ui.top() == "Gangs");
}

TEST_CASE("gangs: the order is the same for yours and those for hire") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto& gangs = ui.manager();
    for (int i = 0; i < 3; ++i) {
        gangs.GetGang(i)->m_Skills[SKILL_COMBAT] = 20 + 10 * i;
        gangs.GetHireableGangs()[i]->m_Skills[SKILL_COMBAT] = 30 + 20 * i;
    }
    auto page = ui.see();
    auto above = [&](const char* a, const char* b) { return page.area(a).y < page.area(b).y; };
    page.click(".heads .numbers .head");
    CHECK(above("#gang-2", "#gang-1"));
    CHECK(above("#gang-1", "#gang-0"));
    CHECK(above("#gang-0", "#recruit-2"));
    CHECK(above("#recruit-2", "#recruit-0"));
    CHECK(page.has_class("#recruit-2 .number", "best"));
    CHECK_FALSE(page.has_class("#gang-2 .number", "best"));
    page.click(".heads .numbers .head");
    CHECK(above("#gang-0", "#gang-1"));
    // the arrow keys follow the order that is shown
    page.click(".heads .numbers .head");
    page.click("#gang-2 .c-name");
    ui.press(SDLK_DOWN);
    CHECK(ui.screen->chosen() == ids{1});
}

TEST_CASE("gangs: supplies") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    auto& gangs = ui.manager();
    const int gold = g_Game->gold().ival();
    page.click("#supply-0 .b10");
    CHECK(gangs.GetHealingPotions() == 22);
    CHECK(gold - g_Game->gold().ival() == g_Game->tariff().healing_price(10));
    page.click("#supply-1 .b1");
    CHECK(gangs.GetNets() == 9);
    CHECK(page.text("#supply-1 .have") == "9");

    page.click("#supply-1 .keep");
    CHECK(gangs.GetNetRestock() == 9);
    CHECK(page.text("#supply-1 .keep") == "Buy back up to 9 every week");
    page.click("#supply-1 .b10");
    CHECK(gangs.GetNetRestock() == 19);
    // a few are used up: one more does not lower the number to buy back up to
    gangs.BuyNets(-15, false);
    REQUIRE(gangs.GetNets() == 4);
    page.click("#supply-1 .b1");
    CHECK(gangs.GetNetRestock() == 19);
    // it can be turned off when all are used up
    gangs.BuyNets(-5, false);
    ui.screen->init(false);
    page.click("#supply-1 .keep");
    CHECK(gangs.GetNetRestock() == 0);
    CHECK(page.disabled("#supply-1 .keep"));

    for (int i = 0; i < 3; ++i) page.click("#supply-1 .b20");
    CHECK(gangs.GetNets() == 60);
    CHECK(page.disabled("#supply-1 .b1"));
}

TEST_CASE("gangs: the catacomb loot") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto& gangs = ui.manager();
    auto page = ui.see();
    auto shares = [&]() { return ids{gangs.Gang_Gets_Girls(), gangs.Gang_Gets_Items(), gangs.Gang_Gets_Beast()}; };
    // looking changes nothing; a new game starts with a third of each
    CHECK(shares() == ids{33, 34, 33});
    gangs.SetLootShares(30, 50);
    ui.screen->init(false);
    window_manager().UpdateCurrent();
    CHECK(shares() == ids{30, 50, 20});
    CHECK(page.text("#loot-beasts") == "20 %");

    auto drag = [&](const char* slider, int from, int to) {
        const SDL_Rect at = page.area(slider);
        const int y = at.y + at.h / 2, bar = at.h * 4 / 5;
        auto x = [&](int percent) { return at.x + bar / 2 + (at.w - bar) * percent / 100; };
        window_manager().UpdateMouseMovement(x(from), y);
        window_manager().OnMouseClick(x(from), y, true);
        window_manager().Draw();
        window_manager().UpdateMouseMovement(x(from) + 1, y);
        for (int i = 1; i <= 4; ++i) {
            window_manager().UpdateMouseMovement(x(from + (to - from) * i / 4), y);
            window_manager().UpdateCurrent();
            window_manager().Draw();
        }
        // it follows while the button is down
        CHECK(std::abs((slider == std::string("#loot-girls") ? gangs.Gang_Gets_Girls() : gangs.Gang_Gets_Items()) - to) <= 1);
        window_manager().OnMouseClick(x(to), y, false);
        window_manager().UpdateCurrent();
    };
    // more girls take from the beasts first
    drag("#loot-girls", 30, 45);
    CHECK(std::abs(gangs.Gang_Gets_Girls() - 45) <= 1);
    CHECK(gangs.Gang_Gets_Items() == 50);
    // and then from the items
    drag("#loot-girls", 45, 80);
    CHECK(std::abs(gangs.Gang_Gets_Girls() - 80) <= 1);
    CHECK(gangs.Gang_Gets_Beast() == 0);
    drag("#loot-items", 20, 60);
    CHECK(std::abs(gangs.Gang_Gets_Items() - 60) <= 1);
    CHECK(gangs.Gang_Gets_Girls() + gangs.Gang_Gets_Items() + gangs.Gang_Gets_Beast() == 100);
    // the arrow keys move the slider that was used last; the others still go through the gangs
    const int items = gangs.Gang_Gets_Items();
    ui.press(SDLK_LEFT);
    CHECK(gangs.Gang_Gets_Items() == items - 1);
    ui.press(SDLK_DOWN);
    CHECK(ui.screen->chosen() == ids{1});
    ui.save("gangs_loot");
}

TEST_CASE("gangs: the plan of a heist: the target and the order to strike") {
    sGangsUi ui(1024, 768);
    if (!ui.ok) return;
    auto& plan = ui.manager().heist();
    ui.manager().GetGang(0)->m_MissionID = MISS_HEIST;
    auto page = ui.see();
    CHECK(gang_mission_notes(MISS_HEIST).find("merchant") != std::string::npos);
    CHECK(page.text("#heist .words") == plan.status());
    ui.save("gangs_heist");
    auto pick = [&](int option) {
        page.click("#plan");
        REQUIRE(ui.top() != "Gangs");
        if (option == 0) ui.save("gangs_heist_plan");
        ui.choose(option);
        CHECK(ui.top() == "Gangs");
    };
    pick(0);
    CHECK(plan.strike_when_ready());
    // the first two are the orders they do not have, then the targets
    pick(4);
    CHECK(plan.target() == 2);
    CHECK(page.text("#heist .words") == plan.status());
    pick(6);
    CHECK(plan.target() == 2);
    CHECK(plan.strike_when_ready());
    pick(0);
    CHECK(plan.when() == heist::EWhen::TOURNAMENT);
    ui.save("gangs_heist_tournament");
    CHECK(gang_mission_notes(MISS_HEIST).find("They strike at the tournament in 12 weeks.") != std::string::npos);
    pick(1);
    CHECK(plan.when() == heist::EWhen::HOLD);
}
