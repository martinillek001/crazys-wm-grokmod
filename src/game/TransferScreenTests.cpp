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

// The screen that moves girls: the right girls move, with the buttons, the keys and by dragging, as many as there are
// rooms; and it says before what comes of it.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenTransfer.h"

namespace {
    constexpr int Left = cScreenTransfer::Left, Right = cScreenTransfer::Right;

    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// The brothel with Ivy, Mela (who works) and Ada, its matron; the Silver Swan with Bea and two free rooms; and the
    /// Iron Gate, empty. The screen opens from the brothel.
    struct sTransferUi : test_game::sScreens {
        explicit sTransferUi(int width = 1920, int height = 1080, bool others = true) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            rose = game.brothel;
            // the house is in the way
            g_Game->buildings().RemoveBuilding(g_Game->buildings().buildings().back().get());
            rose->m_NumRooms = 20;
            rose->set_name("The Golden Rose");
            ivy = add(*rose, "Ivy", "Thorne");
            mela = add(*rose, "Mela", "Ross");
            ada = add(*rose, "Ada", "Moon");
            ivy->set_slave();
            mela->m_DayJob = JOB_WHOREBROTHEL;
            ada->m_DayJob = ada->m_NightJob = JOB_MATRON;
            if (others) {
                swan = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
                swan->m_NumRooms = 3;
                swan->set_name("The Silver Swan");
                gate = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
                gate->m_NumRooms = 10;
                gate->set_name("The Iron Gate");
                bea = add(*swan, "Bea", "Vane");
            }
            window_manager().SetActiveBuilding(rose);
            for (const char* name : {"Player's Office", "Girl Management"}) window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            screen = std::make_shared<cScreenTransfer>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
        }
        static sGirl* add(cBuilding& building, const char* first, const char* last) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_HAPPINESS, 80);
            girl->set_stat(STAT_TIREDNESS, 0);
            building.add_girl(girl);
            return girl.get();
        }
        test_game::cPageProbe see() {
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Transfer Screen");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        /// The row of a girl: her place in the building.
        static std::string row(int side, const sGirl* girl) {
            for (int i = 0; i < girl->m_Building->num_girls(); ++i) {
                if (girl->m_Building->get_girl(i) == girl) return "#row-" + std::to_string(side) + "-" + std::to_string(i);
            }
            return "";
        }

        cBuilding *rose = nullptr, *swan = nullptr, *gate = nullptr;
        sGirl *ivy = nullptr, *mela = nullptr, *ada = nullptr, *bea = nullptr;
        std::shared_ptr<cScreenTransfer> screen;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("transfer: both sides fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sTransferUi ui(width, height);
        if (!ui.ok) return;
        sTransferUi::add(*ui.swan, "Wilhelmina", "von Strassenberg")->set_slave();
        auto page = ui.see();
        CHECK(ui.screen->building(Left) == ui.rose);
        CHECK(ui.screen->building(Right) == ui.swan);
        page.click(ui.row(Left, ui.ivy) + " .name");
        ui.save("transfer");
        const SDL_Rect left = page.area("#side-0"), right = page.area("#side-1"), middle = page.area("#middle");
        CHECK(std::abs(left.w - right.w) <= 2);
        CHECK(left.x + left.w <= middle.x);
        CHECK(middle.x + middle.w <= right.x);
        CHECK(right.x + right.w <= width);
        for (const char* part : {"#move-0", "#move-1", "#back"}) CHECK(inside(page.area(part), middle));
        for (int side : {Left, Right}) {
            const std::string n = std::to_string(side), panel = "#side-" + n;
            for (const std::string& part : {"#pick-" + n, "#girls-" + n, "#tab-" + n + "-3", panel + " .after", "#row-" + n + "-0 .c-note .words", "#row-" + n + "-0", panel + " .foot .hint"}) {
                CAPTURE(part);
                CHECK(inside(page.area(part), page.area(panel)));
            }
            for (const char* cell : {" .c-jobs", " .s0", " .c-note"}) {
                CAPTURE(cell);
                CHECK(std::abs(page.area(panel + " .heads" + cell).x - page.area("#row-" + n + "-0" + cell).x) <= 2);
            }
            CHECK(page.area("#row-" + n + "-0 .c-girl .words").w > width / 20);
        }
    }
}

TEST_CASE("transfer: the chosen girls move, also in a sorted table, and it says before what comes of it") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK(page.disabled("#move-0"));
    CHECK(page.disabled("#move-1"));
    // Mela, Ivy, Ada
    page.click("#side-0 .heads .c-girl");
    page.click("#side-0 .heads .c-girl");
    CHECK(page.area(ui.row(Left, ui.mela)).y < page.area(ui.row(Left, ui.ada)).y);
    page.click(ui.row(Left, ui.ivy) + " .name");
    page.click(ui.row(Left, ui.ada) + " .check");
    REQUIRE(ui.screen->chosen(Left).size() == 2);
    CHECK(page.text("#move-0") == "Move 2");
    CHECK(has(page.text("#side-0 .rooms"), "3 / 20 rooms17 freeAfter the move: 1 / 20 rooms19 free"));
    CHECK(has(page.text("#side-1 .rooms"), "1 / 3 rooms2 freeAfter the move: 3 / 3 roomsfull"));

    page.click("#move-0");
    CHECK(ui.ivy->m_Building == ui.swan);
    CHECK(ui.ada->m_Building == ui.swan);
    CHECK(ui.mela->m_Building == ui.rose);
    CHECK(ui.mela->m_DayJob == JOB_WHOREBROTHEL);
    // who moves starts resting there
    CHECK(ui.ada->m_DayJob == JOB_RESTING);
    CHECK(ui.ada->m_NightJob == JOB_RESTING);
    // those who moved are chosen where they are now
    CHECK(ui.screen->chosen(Left).empty());
    CHECK(ui.screen->chosen(Right) == std::set<std::uint64_t>{ui.ivy->GetID(), ui.ada->GetID()});
    CHECK(has(page.text("#side-1 .rooms"), "3 / 3 roomsfull"));

    // it is full now
    page.click(ui.row(Left, ui.mela) + " .name");
    CHECK(page.disabled("#move-0"));
    CHECK(page.tip("#move-0") == "The Silver Swan is full.");
    page.click("#move-0");
    ui.press(SDLK_RIGHT);
    CHECK(ui.mela->m_Building == ui.rose);
    page.click("#move-1");
    CHECK(ui.rose->num_girls() == 3);
}

TEST_CASE("transfer: a building takes as many girls as fit") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    page.click("#all-0");
    CHECK(ui.screen->chosen(Left).size() == 3);
    CHECK(has(page.text("#side-0 .rooms"), "Only 2 of 3 fit: 1 / 20 rooms"));
    page.click("#move-0");
    CHECK(ui.swan->num_girls() == 3);
    CHECK(ui.rose->num_girls() == 1);
}

TEST_CASE("transfer: what it means if she goes") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK(page.text(ui.row(Left, ui.ivy) + " .c-note") == "Free to move");
    CHECK(page.text(ui.row(Left, ui.mela) + " .c-note") == "Stops her work");
    CHECK(has(page.text(ui.row(Left, ui.ada) + " .c-note"), "Matron here"));

    // a doctor whose patients are there by night only is needed too
    auto& clinic = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
    clinic.m_NumRooms = 5;
    auto* doctor = ui.add(clinic, "Dana", "Pike");
    auto* patient = ui.add(clinic, "Pia", "Hale");
    doctor->m_DayJob = doctor->m_NightJob = JOB_DOCTOR;
    ui.screen->show(Right, &clinic);
    CHECK(page.text(ui.row(Right, doctor) + " .c-note") == "Has no patients");
    patient->m_NightJob = JOB_GETHEALING;
    patient->set_stat(STAT_HEALTH, 40);
    ui.screen->init(true);
    CHECK(page.text(ui.row(Right, doctor) + " .c-note") == "Has patients");
    CHECK(page.text(ui.row(Right, patient) + " .c-note") == "Still healing");
    patient->set_stat(STAT_HEALTH, 90);
    ui.screen->init(true);
    CHECK(page.text(ui.row(Right, patient) + " .c-note") == "Has recovered");
    ui.save("transfer_clinic");
}

TEST_CASE("transfer: the lists of buildings") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    page.click("#pick-1");
    REQUIRE(page.shown("#place-1-2"));
    ui.save("transfer_places");
    // Escape closes the list first
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(page.shown("#place-1-2"));
    CHECK(ui.top() == "Transfer Screen");
    page.click("#pick-1");
    page.click("#place-1-2");
    CHECK(ui.screen->building(Right) == ui.gate);
    CHECK_FALSE(page.shown("#place-1-2"));
    CHECK(has(page.text("#side-1 .nobody"), "Nobody lives here."));
    // the building of the other side: they change places
    page.click("#pick-0");
    page.click("#place-0-2");
    CHECK(ui.screen->building(Left) == ui.gate);
    CHECK(ui.screen->building(Right) == ui.rose);
    page.click("#girls-1");
    window_manager().UpdateCurrent();
    CHECK(ui.top() == "Girl Management");
    CHECK(window_manager().GetActiveBuilding() == ui.rose);
}

TEST_CASE("transfer: keys, tabs and the search") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    ui.press(SDLK_DOWN);
    ui.press(SDLK_DOWN);
    CHECK(ui.screen->chosen(Left) == std::set<std::uint64_t>{ui.mela->GetID()});
    ui.press(SDLK_RIGHT);
    CHECK(ui.mela->m_Building == ui.swan);
    ui.press(SDLK_LEFT);
    CHECK(ui.mela->m_Building == ui.rose);
    ui.press(SDLK_D);
    CHECK(ui.screen->active_side() == Right);
    ui.press(SDLK_UP);
    CHECK(ui.screen->chosen(Right) == std::set<std::uint64_t>{ui.bea->GetID()});

    page.click("#all-0");
    page.click("#tab-0-3");
    CHECK(page.shown(ui.row(Left, ui.ivy)));
    CHECK_FALSE(page.shown(ui.row(Left, ui.ada)));
    // who is not shown is not chosen any more
    CHECK(ui.screen->chosen(Left) == std::set<std::uint64_t>{ui.ivy->GetID()});
    page.click("#tab-0-0");
    page.click("#search-0");
    window_manager().OnTextInput("matron");
    window_manager().UpdateCurrent();
    CHECK(page.shown(ui.row(Left, ui.ada)));
    CHECK_FALSE(page.shown(ui.row(Left, ui.ivy)));
    CHECK(page.shown(ui.row(Right, ui.bea)));
}

TEST_CASE("transfer: girls are dragged to the other side") {
    sTransferUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    auto drag = [&](const std::string& from, const std::string& to, const char* shot = nullptr) {
        const SDL_Rect a = page.area(from), b = page.area(to);
        REQUIRE(a.w > 0);
        REQUIRE(b.w > 0);
        const int x = a.x + 15, y = a.y + a.h / 2, dx = b.x + b.w / 2 - x, dy = b.y + b.h / 2 - y;
        window_manager().UpdateMouseMovement(x, y);
        window_manager().OnMouseClick(x, y, true);
        for (int i = 1; i <= 4; ++i) window_manager().UpdateMouseMovement(x + dx * i / 4, y + dy * i / 4);
        if (shot) {
            CHECK(page.has_class("#side-1", "target"));
            ui.save(shot);
        }
        window_manager().OnMouseClick(x + dx, y + dy, false);
        window_manager().UpdateCurrent();
        CHECK_FALSE(page.has_class("#side-1", "target"));
        CHECK_FALSE(page.has_class("#side-0", "target"));
    };
    drag(ui.row(Left, ui.ivy) + " .c-girl", "#side-1", "transfer_drag");
    CHECK(ui.ivy->m_Building == ui.swan);
    // back on her own side: nothing
    drag(ui.row(Left, ui.mela) + " .c-girl", "#side-0");
    CHECK(ui.mela->m_Building == ui.rose);
    drag(ui.row(Right, ui.ivy) + " .c-girl", "#side-0 .foot");
    CHECK(ui.ivy->m_Building == ui.rose);
}

TEST_CASE("transfer: with one building, and after one was sold") {
    sTransferUi ui(1920, 1080, false);
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK(ui.screen->building(Right) == nullptr);
    CHECK(page.text("#pick-1") == "No other building");
    page.click("#all-0");
    CHECK(page.disabled("#move-0"));
    for (auto key : {SDLK_RIGHT, SDLK_LEFT, SDLK_D, SDLK_DOWN, SDLK_UP}) ui.press(key);
    page.click("#girls-1");
    page.click("#all-1");
    page.click("#side-1 .heads .c-note");
    ui.save("transfer_one");
    CHECK(ui.rose->num_girls() == 3);
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("transfer: many girls are quick") {
    sTransferUi ui;
    if (!ui.ok) return;
    ui.rose->m_NumRooms = ui.gate->m_NumRooms = 200;
    for (int i = 0; i < 100; ++i) {
        sTransferUi::add(*ui.rose, "Ann", std::to_string(i).c_str());
        sTransferUi::add(*ui.gate, "Joan", std::to_string(i).c_str());
    }
    auto page = ui.see();
    ui.screen->show(Right, ui.gate);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 5; ++i) {
        ui.press(SDLK_DOWN);
        window_manager().UpdateCurrent();
        window_manager().Draw();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() / 5;
    MESSAGE("ms for a step with 200 girls: " << ms);
    CHECK(ms < 400);
}
