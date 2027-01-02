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

// The buildings of the player: the list, how the active one is doing, who works there and what it lacks.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <set>
#include <string>
#include "PageProbe.h"
#include "ReadScreen.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cGirlSheet.h"
#include "screens/cScreenBuilding.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A brothel with three girls, the empty house, and what a test adds.
    struct sBuildingUi : test_game::sScreens {
        explicit sBuildingUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            for (const char* name : {"Player's Office", "Girl Management", "Building Setup", "Transfer Screen", "League", "Kit", "Repertoire"}) {
                window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            }
            screen = std::make_shared<cScreenBuilding>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
            ivy = add(*game.brothel, "Ivy", JOB_MATRON, JOB_MATRON);
            mela = add(*game.brothel, "Mela", JOB_CLEANING, JOB_RESTING);
            add(*game.brothel, "Nora", JOB_RESTING, JOB_CLEANING);
            game.brothel->m_SecurityLevel = 50;
        }
        static sGirl* add(cBuilding& building, const char* first, JOBS day, JOBS night) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", "Vane");
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_HAPPINESS, 80);
            girl->set_stat(STAT_TIREDNESS, 0);
            sGirl* added = girl.get();
            building.add_girl(girl);
            added->m_DayJob = day;
            added->m_NightJob = night;
            return added;
        }
        cBuilding& add_building(BuildingType type, const char* name, int rooms = 12) {
            auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{rooms, "", type});
            building.set_name(name);
            return building;
        }
        test_game::cPageProbe see(cBuilding& building) {
            window_manager().SetActiveBuilding(&building);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Building Management");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }

        sGirl* ivy = nullptr;
        sGirl* mela = nullptr;
        std::shared_ptr<cScreenBuilding> screen;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("building screen: the list, the building and what you can do fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sBuildingUi ui(width, height);
        if (!ui.ok) return;
        auto& brothel = *ui.game.brothel;
        brothel.m_TotalCustomers = 48;
        brothel.m_Happiness = 72;
        brothel.m_RejectCustomersRestrict = 4;
        brothel.m_FoodCost = 120;
        brothel.m_CraftWorth = 300;
        brothel.m_FoodEaten = 800;
        brothel.m_Filthiness = 70;
        ui.mela->set_stat(STAT_TIREDNESS, 95);
        auto& arena = ui.add_building(BuildingType::ARENA, "The Pit");
        ui.add(arena, "Cora", JOB_FIGHTTRAIN, JOB_FIGHTTRAIN);
        auto& theatre = ui.add_building(BuildingType::THEATRE, "Golden Mask");
        ui.add_building(BuildingType::FARM, "Green Hill");
        for (auto [building, name] : {std::pair{&brothel, std::string("building_brothel")}, {&arena, "building_arena"}, {&theatre, "building_theatre"}}) {
            CAPTURE(name);
            auto page = ui.see(*building);
            const SDL_Rect list = page.area("#list"), middle = page.area("#building"), doing = page.area("#doing");
            CHECK(list.x + list.w <= middle.x);
            CHECK(middle.x + middle.w <= doing.x);
            CHECK(doing.x + doing.w <= width);
            for (const char* part : {"#row-0", "#row-0 .name", "#row-0 .profit", "#row-4", "#list .foot .hint"}) {
                CAPTURE(part);
                CHECK(inside(page.area(part), list));
            }
            for (const char* part : {"#picture", "#name h1", "#week"}) {
                CAPTURE(part);
                CHECK(inside(page.area(part), middle));
            }
            for (const char* part : {"#girls", "#setup", "#state", "#you"}) {
                CAPTURE(part);
                CHECK(inside(page.area(part), doing));
            }
            if (building != &arena) CHECK(inside(page.area("#need-0"), doing));
            ui.save(name);
        }
    }
}

TEST_CASE("building screen: the list makes a building the active one") {
    sBuildingUi ui;
    if (!ui.ok) return;
    auto& farm = ui.add_building(BuildingType::FARM, "Green Hill", 7);
    auto page = ui.see(*ui.game.brothel);
    CHECK(page.text("#name h1") == "Test Brothel");
    CHECK(has(page.text("#row-0 .about"), "3 girls"));
    CHECK(page.has_class("#row-0", "chosen"));
    page.click("#row-2");
    CHECK(window_manager().GetActiveBuilding() == &farm);
    CHECK(page.text("#name h1") == "Green Hill");
    CHECK(has(page.text("#row-2 .about"), "7 rooms"));
    CHECK(page.has_class("#row-2", "chosen"));
    CHECK_FALSE(page.has_class("#row-0", "chosen"));
    ui.press(SDLK_DOWN);        // the last one: it stays
    CHECK(window_manager().GetActiveBuilding() == &farm);
    ui.press(SDLK_A);
    ui.press(SDLK_UP);
    window_manager().UpdateCurrent();
    CHECK(page.text("#name h1") == "Test Brothel");
    page.click("#row-2", 2);
    CHECK(ui.top() == "Girl Management");
    CHECK(window_manager().GetActiveBuilding() == &farm);
}

TEST_CASE("building screen: last week, the state and the warnings") {
    sBuildingUi ui;
    if (!ui.ok) return;
    auto& brothel = *ui.game.brothel;
    SUBCASE("a quiet week has no lines that say nothing") {
        brothel.m_Filthiness = 0;
        auto page = ui.see(brothel);
        CHECK(has(page.text("#week"), "Profit0"));
        for (const char* part : {"Guests", "Turned away", "Food bought", "Goods in your store"}) {
            CAPTURE(part);
            CHECK_FALSE(has(page.text("#week"), part));
        }
        CHECK(has(page.text("#state"), "Free rooms17 of 20"));
        CHECK_FALSE(page.shown("#closed"));
        CHECK(page.shown("#applicants"));
    }
    SUBCASE("a busy one shows all that the old page said") {
        brothel.m_TotalCustomers = 48;
        brothel.m_Happiness = 72;
        brothel.m_RejectCustomersRestrict = 4;
        brothel.m_FoodCost = 120;
        brothel.m_CraftWorth = 300;
        brothel.m_Filthiness = 70;
        brothel.m_SecurityLevel = 3;
        auto page = ui.see(brothel);
        for (const char* part : {"Guests48", "Happy guestsMedium", "Turned away4", "Food bought120"}) {
            CAPTURE(part);
            CHECK(has(page.text("#week"), part));
        }
        CHECK(has(page.text("#state"), "Filth70"));
        CHECK(has(page.text("#needs"), "It is filthy"));
        CHECK(has(page.text("#needs"), "Low security"));
        CHECK(page.shown("#row-0 .need"));
    }
    SUBCASE("girls who are not well; a click goes to the girls") {
        ui.mela->set_stat(STAT_TIREDNESS, 95);
        ui.ivy->set_stat(STAT_HEALTH, 20);
        auto page = ui.see(brothel);
        CHECK(has(page.text("#needs"), "ExhaustedMela Vane"));
        CHECK(has(page.text("#needs"), "Low healthIvy Vane"));
        page.click("#need-0");
        CHECK(ui.top() == "Girl Management");
    }
    SUBCASE("an empty building: move girls there, or build rooms first") {
        auto& clinic = ui.add_building(BuildingType::CLINIC, "White Cross");
        auto page = ui.see(clinic);
        CHECK(page.shown("#nobody"));
        CHECK(has(page.text("#needs"), "Nobody works here"));
        page.click("#need-0");
        CHECK(ui.top() == "Transfer Screen");
    }
}

TEST_CASE("building screen: who works there, by job and shift") {
    sBuildingUi ui;
    if (!ui.ok) return;
    auto page = ui.see(*ui.game.brothel);
    const std::string jobs = page.text("#jobs");
    CAPTURE(jobs);
    CHECK(has(jobs, "11Mela Vane and Nora Vane"));      // cleaning: one by day, one by night
    CHECK(has(jobs, "11Ivy Vane"));
    CHECK(jobs.find("Ivy Vane") < jobs.find("Mela Vane"));      // the one who runs it comes first
    CHECK(has(jobs, "Night"));

    // without a matron the line says so; four girls or more are not all named; the dead are not counted
    ui.ivy->m_DayJob = ui.ivy->m_NightJob = JOB_CLEANING;
    ui.add(*ui.game.brothel, "Olga", JOB_CLEANING, JOB_CLEANING);
    ui.add(*ui.game.brothel, "Pia", JOB_CLEANING, JOB_CLEANING)->set_stat(STAT_HEALTH, 0);
    ui.see(*ui.game.brothel);
    CAPTURE(page.text("#jobs"));
    CHECK(has(page.text("#jobs"), "nobody"));
    CHECK(has(page.text("#jobs"), "33Ivy Vane, Mela Vane and 2 more"));

    // the day of the theatre is one shift
    auto& theatre = ui.add_building(BuildingType::THEATRE, "Golden Mask");
    ui.add(theatre, "Cora", JOB_RESTING, JOB_RESTING);
    ui.see(theatre);
    CHECK_FALSE(has(page.text("#jobs"), "Night"));
}

TEST_CASE("building screen: the buttons and the keys") {
    sBuildingUi ui;
    if (!ui.ok) return;
    auto& arena = ui.add_building(BuildingType::ARENA, "The Pit");
    auto& theatre = ui.add_building(BuildingType::THEATRE, "Golden Mask");
    for (auto [what, window] : {std::pair{"#girls", "Girl Management"}, {"#setup", "Building Setup"}, {"#link-0", "League"}, {"#link-1", "Kit"}}) {
        CAPTURE(what);
        auto page = ui.see(arena);
        page.click(what);
        CHECK(ui.top() == window);
    }
    ui.see(arena);
    ui.press(SDLK_R);           // no repertoire here
    CHECK(ui.top() == "Building Management");
    ui.press(SDLK_L);
    CHECK(ui.top() == "League");
    ui.see(theatre);
    ui.press(SDLK_R);
    CHECK(ui.top() == "Repertoire");
    ui.see(*ui.game.brothel);
    ui.press(SDLK_RETURN);
    CHECK(ui.top() == "Girl Management");
    auto page = ui.see(*ui.game.brothel);
    CHECK_FALSE(page.shown("#link-0"));
    CHECK_FALSE(page.shown("#meet"));       // nobody to meet in a brothel
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("building screen: meeting a girl is for once a week") {
    sBuildingUi ui;
    if (!ui.ok) return;
    auto& clinic = ui.add_building(BuildingType::CLINIC, "White Cross");
    auto page = ui.see(clinic);
    REQUIRE(page.shown("#meet"));
    CHECK_FALSE(page.disabled("#meet"));
    page.click("#meet");
    for (int i = 0; i < 12 && ui.top() != "Building Management"; ++i) ui.read_message();
    CHECK_FALSE(clinic.CanEncounter());
    ui.see(clinic);
    CHECK(page.disabled("#meet"));
    CHECK(has(page.tip("#meet"), "next week"));
    page.click("#meet");
    CHECK(ui.top() == "Building Management");
}

TEST_CASE("building screen: the picture of the building is drawn") {
    sBuildingUi ui;
    if (!ui.ok) return;
    const auto colours = [&ui](const char* picture) {
        ui.game.brothel->set_background_image(picture);
        const SDL_Rect at = ui.see(*ui.game.brothel).area("#picture");
        SDL_RenderClear(ui.gfx.GetRenderer());
        window_manager().Draw();
        SDL_Surface* shot = read_screen(ui.gfx.GetRenderer());
        std::set<Uint32> found;
        for (int y = at.y + 10; y < at.y + at.h / 2; y += 5) {
            for (int x = at.x + 10; x < at.x + at.w - 10; x += 5) {
                Uint8 r, g, b, a;
                SDL_ReadSurfacePixel(shot, x, y, &r, &g, &b, &a);
                found.insert(r << 16 | g << 8 | b);
            }
        }
        SDL_DestroySurface(shot);
        return found.size();
    };
    CHECK(colours("Brothel0.jpg") > 200);
    CHECK(colours("") < 5);
    CHECK(colours("Brothel0.jpg") > 200);
}

TEST_CASE("building screen: 15 buildings and 300 girls do not slow it down") {
    sBuildingUi ui;
    if (!ui.ok) return;
    for (int i = 0; i < 13; ++i) ui.add_building(BuildingType::BROTHEL, ("House " + std::to_string(i)).c_str(), 400);
    for (int i = 0; i < 300; ++i) ui.add(g_Game->buildings().get_building(2), ("Girl" + std::to_string(i)).c_str(), JOB_CLEANING, JOB_RESTING);
    auto page = ui.see(*ui.game.brothel);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) {
        ui.press(i % 4 < 2 ? SDLK_DOWN : SDLK_UP);
        window_manager().UpdateCurrent();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() / 20.;
    MESSAGE("one step: " << ms << " ms");
    CHECK(ms < 200);
}

TEST_CASE("the bar of a stat that can be below zero is empty at zero") {
    sBuildingUi ui;
    if (!ui.ok) return;
    const auto bar = [&ui](STATS stat, int value, const std::string& label) {
        ui.ivy->set_stat(stat, value);
        for (const auto& page : build_girl_sheet(*ui.ivy).pages) {
            for (const auto& section : page.sections) {
                for (const auto& row : section.rows) if (row.label == label) return row;
            }
        }
        FAIL(label);
        return sSheetRow{};
    };
    for (auto [stat, label] : {std::pair{STAT_LACTATION, "Lactation"}, {STAT_PCFEAR, "Fear of you"}}) {
        CAPTURE(label);
        CHECK(bar(stat, 0, label).fraction == doctest::Approx(0));
        CHECK(bar(stat, 50, label).fraction == doctest::Approx(0.5));
        CHECK(bar(stat, 100, label).fraction == doctest::Approx(1));
        const auto below = bar(stat, -40, label);
        CHECK(below.fraction == doctest::Approx(0.4));
        CHECK(below.tone == ESheetTone::MUTED);
    }
}
