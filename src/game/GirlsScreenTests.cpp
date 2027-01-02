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

// The list of the girls of a building: its table for each kind of building, its card, and what it does to the chosen
// girls. The job list that opens from it has its own tests in JobPickerTests.cpp.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "Family.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cJobPicker.h"
#include "screens/cScreenGirls.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A brothel of 20 rooms on the screen.
    struct sGirlsUi : test_game::sScreens {
        explicit sGirlsUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            g_Game->gold().misc_credit(10000);
            house = game.brothel;
            for (const char* name : {"Player's Office", "Girl Details", "Transfer Screen", "Slave Market", "League", "Kit", "Repertoire"}) {
                window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            }
            girls = std::make_shared<cScreenGirls>();
            girls->SetHasHud(true);
            window_manager().add_window(girls);
            window_manager().PopAll();
            window_manager().push("Player's Office");
        }

        sGirl& add(const char* first, const char* last, JOBS day = JOB_RESTING, JOBS night = JOB_RESTING) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            girl->set_stat(STAT_HEALTH, 90);
            girl->set_stat(STAT_HAPPINESS, 80);
            girl->set_stat(STAT_TIREDNESS, 10);
            girl->set_stat(STAT_OBEDIENCE, 100);
            girl->set_stat(STAT_PCLOVE, 100);
            girl->set_stat(STAT_AGE, 24);
            for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION, STAT_INTELLIGENCE}) girl->set_stat(stat, 60);
            for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 50);
            house->add_girl(girl);
            girl->m_DayJob = day;
            girl->m_NightJob = night;
            return *girl;
        }
        test_game::cPageProbe see() {
            window_manager().SetActiveBuilding(house);
            window_manager().push("Girl Management");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(girls->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        void confirm() {
            REQUIRE(top() == "ModalWindow");
            press(SDLK_TAB);
            press(SDLK_RETURN);
            for (int i = 0; i < 3 && top() == "ModalWindow"; ++i) read_message();
        }

        cBuilding* house = nullptr;
        std::shared_ptr<cScreenGirls> girls;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
}

TEST_CASE("girls screen: the table and the card") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sGirlsUi ui(width, height);
        if (!ui.ok) return;
        ui.add("Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID).set_slave();
        ui.add("Ivy", "Thorne").set_stat(STAT_HEALTH, 22);
        auto& sasha = ui.add("Sasha", "Kade", JOB_CLEANING);
        sasha.set_status(STATUS_PREGNANT);
        sasha.m_WeeksPreg = 3;
        ui.add("Nadia", "Frost", JOB_SECURITY, JOB_SECURITY).set_stat(STAT_TIREDNESS, 85);
        for (int i = 0; i < 12; ++i) ui.add("Rowan", ("Ash " + std::to_string(i)).c_str(), JOB_CLEANING, JOB_MASSEUSE);
        auto page = ui.see();
        ui.save("girls");

        CHECK(page.text("#row-0 .name") == "Mela Ross");
        CHECK(page.text("#row-0 .chips") == "Slave");
        CHECK(page.text("#row-0 .day .name") == "Masseuse");
        CHECK(page.text("#row-0 .night .name") == "Brothel Barmaid");
        CHECK(page.text("#row-0 .day .rate").size() == 1);
        CHECK(page.text("#row-1 .chips") == "Low health");
        CHECK(page.text("#row-1 .day .rate").empty());
        CHECK(page.text("#row-2 .chips") == "Pregnant");
        CHECK(page.text("#row-3 .chips") == "Exhausted");
        CHECK(page.text("#who .title") == "Mela Ross");
        // everything is on the screen, and nothing covers anything else
        const SDL_Rect card = page.area("#card"), list = page.area("#list");
        CHECK(list.x + list.w <= card.x);
        CHECK(card.x + card.w <= width);
        for (const char* part : {"#frame", "#picture", "#shifts", "#details", "#free", "#sell"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), card));
        }
        for (const char* part : {"#building", "#previous", "#next", "#back", "#tabs", "#search", "#transfer", "#row-0", "#market", "#foot"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        // the heads are above their columns, and the last column is inside
        for (auto [head, cell] : {std::pair{".heads .jobs", "#row-0 .jobs"}, std::pair{".heads .stats", "#row-0 .stats"},
                                  std::pair{".heads .c-refuse", "#row-0 .c-refuse"}}) {
            CAPTURE(head);
            CHECK(std::abs(page.area(head).x - page.area(cell).x) <= 2);
            CHECK(inside(page.area(cell), list));
        }
        if (width > 1024) CHECK(inside(page.area("#row-0 .numbers"), list));
        // wide enough for her name
        CHECK(page.area("#row-0 .c-name .name").w > width / 14);
        CHECK(page.area("#search").x + page.area("#search").w <= page.area("#transfer").x);

        // several at once
        page.click("#row-1 .check");
        CHECK(page.text("#who .title") == "2 girls");
        CHECK(page.text("#shifts .day .name") == "2 different jobs");
        CHECK_FALSE(page.shown("#picture"));
        CHECK(page.shown("#sell"));
        CHECK(page.shown("#fire"));
        CHECK(inside(page.area("#fire"), card));
        ui.save("girls_many");
    }
}

TEST_CASE("girls screen: every kind of building has its columns, its jobs and its links") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1024, 768}}) {
        sGirlsUi ui(width, height);
        if (!ui.ok) return;
        for (auto type : {BuildingType::BROTHEL, BuildingType::ARENA, BuildingType::CASINO, BuildingType::CLINIC, BuildingType::FARM,
                          BuildingType::HOUSE, BuildingType::SCHOOL, BuildingType::THEATRE, BuildingType::WORKSHOP}) {
            const std::string name = get_building_type_name(type);
            CAPTURE(name);
            ui.house = &g_Game->buildings().AddBuilding(BrothelCreationData{20, name, type});
            ui.house->set_name("The Golden " + name);
            ui.add("Mela", "Ross");
            auto page = ui.see();
            ui.save("girls_" + name);
            CHECK(page.text("#building") == "The Golden " + name);
            CHECK(page.text("#top .about").rfind(name, 0) == 0);
            // no column without a value
            const std::string numbers = page.text("#row-0 .numbers");
            CHECK(numbers.find("Error") == std::string::npos);
            CHECK(numbers.find("Not found") == std::string::npos);
            CHECK(page.text("#facts").find("Error") == std::string::npos);
            if (width > 1024) CHECK(numbers.rfind("24", 0) == 0);
            CHECK(inside(page.area("#link-0").w ? page.area("#link-0") : page.area("#back"), page.area("#list")));
            CHECK(page.shown("#link-0") == (type == BuildingType::ARENA || type == BuildingType::THEATRE));
            CHECK(page.shown("#row-0 .day") == (type != BuildingType::THEATRE));
            page.click("#row-0 .night");
            REQUIRE(ui.girls->job_picker().IsOpen());
            CHECK(ui.girls->job_picker().Rows().size() > 2);
            ui.press(SDLK_ESCAPE);
            CHECK_FALSE(ui.girls->job_picker().IsOpen());
            if (type == BuildingType::ARENA) {
                ui.press(SDLK_L);
                CHECK(ui.top() == "League");
                window_manager().Pop();
                page.click("#link-1");
                CHECK(ui.top() == "Kit");
                window_manager().Pop();
            } else if (type == BuildingType::THEATRE) {
                ui.press(SDLK_R);
                CHECK(ui.top() == "Repertoire");
                window_manager().Pop();
            }
            ui.press(SDLK_ESCAPE);
            CHECK(ui.top() == "Player's Office");
        }
    }
}

TEST_CASE("girls screen: tabs, search and order") {
    sGirlsUi ui;
    if (!ui.ok) return;
    ui.add("Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID).set_slave();
    ui.add("Ivy", "Thorne").set_stat(STAT_HEALTH, 22);
    ui.add("Aria", "Lune", JOB_CLEANING).set_stat(STAT_HAPPINESS, 25);
    auto page = ui.see();
    auto shown = [&]() {
        std::string rows;
        for (int i = 0; i < 3; ++i) rows += page.shown("#row-" + std::to_string(i)) ? std::to_string(i) : "-";
        return rows;
    };
    CHECK(page.text("#tab-0") == "All3");
    CHECK(page.text("#tab-1") == "Needs attention2");
    page.click("#tab-1");
    CHECK(shown() == "-12");
    page.click("#tab-2");
    CHECK(shown() == "0--");
    page.click("#tab-3");
    CHECK(shown() == "-12");
    page.click("#tab-4");
    CHECK(shown() == "-1-");
    page.click("#tab-0");
    CHECK(shown() == "012");

    // the search looks at the names and the jobs; the letters do not reach the keys of the screen
    page.click("#search");
    window_manager().OnTextInput("mass");
    window_manager().UpdateCurrent();
    CHECK(shown() == "0--");
    ui.press(SDLK_BACKSPACE);
    for (int i = 0; i < 3; ++i) ui.press(SDLK_BACKSPACE);
    window_manager().OnTextInput("nobody");
    window_manager().UpdateCurrent();
    CHECK(page.text("#nobody") == "Nobody fits your search.");
    for (int i = 0; i < 6; ++i) ui.press(SDLK_BACKSPACE);
    window_manager().UpdateCurrent();
    CHECK(shown() == "012");

    auto above = [&](int a, int b) { return page.area("#row-" + std::to_string(a)).y < page.area("#row-" + std::to_string(b)).y; };
    page.click(".heads .c-name");
    CHECK(above(2, 1));
    CHECK(above(1, 0));
    page.click(".heads .c-name");
    CHECK(above(0, 1));
    // the lowest health first
    page.click(".heads .stats .head");
    CHECK(above(1, 0));
    CHECK(above(1, 2));

    page.click("#all");
    CHECK(ui.girls->chosen().size() == 3);
    page.click("#all");
    CHECK(ui.girls->chosen().empty());
    CHECK(page.shown("#empty"));
    page.click("#tab-2");
    page.click("#row-0 .name");
    CHECK(ui.girls->chosen().size() == 1);
}

TEST_CASE("girls screen: the keys, the details and the way back") {
    sGirlsUi ui;
    if (!ui.ok) return;
    ui.add("Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID);
    auto& ivy = ui.add("Ivy", "Thorne");
    auto& aria = ui.add("Aria", "Lune");
    auto page = ui.see();
    ui.press(SDLK_DOWN);
    CHECK(page.text("#who .title") == "Ivy Thorne");
    CHECK(ui.girls->get_image_girl() == &ivy);
    ui.press(SDLK_SPACE);
    CHECK(ui.top() == "Girl Details");
    CHECK(window_manager().GetActiveGirl().get() == &ivy);
    // the details go on to the next girl, and the table follows
    window_manager().CycleGirlsForward();
    CHECK(window_manager().GetActiveGirl().get() == &aria);
    window_manager().Pop();
    window_manager().UpdateCurrent();
    CHECK(page.text("#who .title") == "Aria Lune");
    page.click("#row-0 .c-name", 2);
    CHECK(ui.top() == "Girl Details");
    window_manager().Pop();

    page.click("#transfer");
    CHECK(ui.top() == "Transfer Screen");
    window_manager().Pop();
    page.click("#market");
    CHECK(ui.top() == "Slave Market");
    window_manager().Pop();

    // the job from the card is for all who are chosen
    page.click("#row-0 .name");
    page.click("#row-1 .check");
    page.click("#shifts .day");
    REQUIRE(ui.girls->job_picker().IsOpen());
    for (char c : std::string("clean")) ui.press(SDL_Keycode(c));
    ui.press(SDLK_RETURN);
    CHECK(ivy.m_DayJob == JOB_CLEANING);
    CHECK(ivy.m_NightJob == JOB_RESTING);
    CHECK(ui.game.brothel->get_girl(0)->m_DayJob == JOB_CLEANING);
    CHECK(aria.m_DayJob == JOB_RESTING);
    CHECK(page.text("#row-1 .day .name") == "Cleaning");

    // the next building
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{2, "Mercy Clinic", BuildingType::CLINIC});
    clinic.set_name("Mercy Clinic");
    for (int i = 0; i < g_Game->buildings().num_buildings() && page.text("#building") != "Mercy Clinic"; ++i) page.click("#next");
    CHECK(page.text("#building") == "Mercy Clinic");
    CHECK(page.text("#nobody") == "Nobody is here yet.");
    CHECK(page.shown("#empty"));
    for (auto key : {SDLK_DOWN, SDLK_RETURN, SDLK_SPACE, SDLK_Q, SDLK_W, SDLK_Z}) ui.press(key);
    CHECK(ui.top() == "Girl Management");
    page.click("#previous");
    CHECK(page.text("#building") != "Mercy Clinic");
}

TEST_CASE("girls screen: free, sell and fire") {
    sGirlsUi ui;
    if (!ui.ok) return;
    ui.add("Mela", "Ross").set_slave();
    ui.add("Ivy", "Thorne");
    ui.add("Aria", "Lune").set_slave();
    ui.add("Dora", "Quill");
    auto page = ui.see();
    auto& brothel = *ui.game.brothel;

    CHECK(page.shown("#sell"));
    CHECK_FALSE(page.shown("#fire"));
    const int gold = g_Game->gold().ival();
    page.click("#sell");
    ui.save("girls_sell");
    // no is the first answer
    ui.press(SDLK_ESCAPE);
    window_manager().UpdateCurrent();
    CHECK(brothel.num_girls() == 4);
    page.click("#sell");
    ui.confirm();
    REQUIRE(brothel.num_girls() == 3);
    CHECK(g_Game->gold().ival() > gold);
    CHECK(page.text("#row-0 .name") == "Ivy Thorne");
    CHECK(page.text("#who .title") == "Ivy Thorne");

    CHECK_FALSE(page.shown("#free"));
    page.click("#fire");
    ui.confirm();
    REQUIRE(brothel.num_girls() == 2);
    CHECK(page.text("#row-0 .name") == "Aria Lune");

    page.click("#free");
    ui.choose(0);
    for (int i = 0; i < 3 && ui.top() != "Girl Management"; ++i) ui.read_message();
    CHECK_FALSE(brothel.get_girl(0)->is_slave());
    CHECK(page.text("#row-0 .chips").find("Slave") == std::string::npos);
    CHECK_FALSE(page.shown("#sell"));
}

TEST_CASE("girls screen: a full building is quick") {
    sGirlsUi ui;
    if (!ui.ok) return;
    ui.house->m_NumRooms = 60;
    for (int i = 0; i < 60; ++i) ui.add("Rowan", ("Ash " + std::to_string(i)).c_str(), JOB_CLEANING, JOB_MASSEUSE);
    auto page = ui.see();
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    for (int i = 0; i < 10; ++i) {
        ui.press(SDLK_DOWN);
        window_manager().UpdateCurrent();
        window_manager().Draw();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start).count() / 10;
    MESSAGE("ms for a step in a list of 60: " << ms);
    CHECK(ms < 250);
    CHECK(ui.girls->chosen().front() == ui.house->get_girl(10));
}
