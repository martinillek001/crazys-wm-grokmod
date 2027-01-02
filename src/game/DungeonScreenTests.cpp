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


// The dungeon screen: its table, its card, and that everything that can be done to prisoners is done to the chosen ones.

#include "doctest.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ReadScreen.h"
#include "ScreenTestGame.h"
#include "FreedomFight.h"
#include "IGame.h"
#include "cGold.h"
#include "cTariff.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "interface/cTooltip.h"
#include "screens/cScreenDungeon.h"
#include "widgets/cDialog.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A game with a brothel of 20 rooms, a clinic of two and a house, and the dungeon on the screen.
    struct sDungeonUi : test_game::sScreens {
        explicit sDungeonUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            clinic = &g_Game->buildings().AddBuilding(BrothelCreationData{2, "Mercy Clinic", BuildingType::CLINIC});
            clinic->set_name("Mercy Clinic");
            g_Game->gold().misc_credit(1000000);
            g_Game->AddTalkCount(5);
            window_manager().SetActiveBuilding(game.brothel);
            for (const char* name : {"Player's Office", "Girl Details"}) window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            dungeon = std::make_shared<cScreenDungeon>();
            dungeon->SetHasHud(true);
            window_manager().add_window(dungeon);
            window_manager().PopAll();
            window_manager().push("Player's Office");
        }

        std::shared_ptr<sGirl> add(const char* first, const char* last, int reason, int health = 80) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            girl->set_stat(STAT_HEALTH, health);
            girl->set_stat(STAT_HAPPINESS, 45);
            girl->set_stat(STAT_OBEDIENCE, 22);
            g_Game->dungeon().AddGirl(girl, reason);
            return girl;
        }
        test_game::cPageProbe see() {
            window_manager().push("Dungeon");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(dungeon->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        bool asks() { return top() == "ModalWindow"; }
        /// Answers the question whether the player is sure.
        void confirm() {
            REQUIRE(asks());
            press(SDLK_TAB);
            press(SDLK_RETURN);
            for (int i = 0; i < 3 && asks(); ++i) read_message();
        }

        cBuilding* clinic = nullptr;
        std::shared_ptr<cScreenDungeon> dungeon;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
}

TEST_CASE("dungeon screen: the table shows who is there, and the card what to do") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sDungeonUi ui(width, height);
        if (!ui.ok) return;
        ui.add("Aria", "Lune", DUNGEON_GIRLCAPTURED, 62);
        ui.add("Brenna", "Holt", DUNGEON_GIRLRUNAWAY, 41)->set_slave();
        ui.add("Celia", "Marsh", DUNGEON_GIRLSTEAL);
        ui.add("Dora", "Quill", DUNGEON_NEWSLAVE, 90)->set_slave();
        auto& prison = g_Game->dungeon();
        prison.GetGirl(1)->m_Feeding = false;
        prison.GetGirl(1)->m_Weeks = 3;
        prison.GetGirl(2)->m_Regime = EDungeonRegime::ISOLATION;
        prison.AddCust(DUNGEON_CUSTNOPAY, 0, false);
        prison.AddCust(DUNGEON_CUSTBEATGIRL, 0, false);
        auto page = ui.see();
        ui.save("dungeon");

        CHECK(ui.dungeon->chosen() == std::set<int>{0});
        CHECK(page.text("#row-0 .name") == "Aria Lune");
        CHECK(page.text("#row-1 .c-food") == "No food");
        CHECK(page.text("#row-4 .name") == "Customer 1");
        CHECK(page.text("#about .name") == "Aria Lune");
        CHECK(page.text("#hungry .words") == "Brenna Holt has no food. Health 41 and falling by 5 each week.");
        // everything is on the screen, and nothing covers anything else
        const SDL_Rect card = page.area("#card"), list = page.area("#list");
        CHECK(list.x + list.w <= card.x);
        CHECK(card.x + card.w <= width);
        for (const char* part : {"#about", "#picture", "#effects", "#release", "#fight", "#info", "#final"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), card));
        }
        for (const char* part : {"#talks", "#back", "#search", "#feed-all", "#row-0", "#row-5", "#auto", "#keys"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        CHECK(page.area("#info").y + page.area("#info").h <= page.area("#final").y);

        // the card of the other kinds
        page.click("#row-4 .name");
        CHECK(page.text("#about .name") == "Customer 1");
        CHECK_FALSE(page.shown("#picture"));
        CHECK_FALSE(page.shown("#sell"));
        CHECK(inside(page.area("#final"), card));
        ui.save("dungeon_customer");
        page.click("#all-girls");
        CHECK(ui.dungeon->chosen().size() == 5);
        CHECK(page.text("#about .name") == "5 prisoners");
        CHECK(inside(page.area("#final"), card));
        ui.save("dungeon_many");
        page.click("#place");
        CHECK(inside(page.area("#choices"), card));
        ui.save("dungeon_places");
    }
}

TEST_CASE("dungeon screen: the chosen ones are released to the building the player picks") {
    sDungeonUi ui;
    if (!ui.ok) return;
    for (const char* name : {"Sable", "Mira", "Ash"}) ui.add(name, "Night", DUNGEON_GIRLCAPTURED);
    auto& prison = g_Game->dungeon();
    auto page = ui.see();
    CHECK(ui.dungeon->release_target() == ui.game.brothel);
    CHECK(page.text("#place .name") == "Test Brothel");

    page.click("#place");
    CHECK(page.text("#place-0 .name") == "Test Brothel");
    page.click("#place-2");
    CHECK(ui.dungeon->release_target() == ui.clinic);
    CHECK_FALSE(page.shown("#choices"));
    page.click("#release");
    CHECK(prison.GetNumGirls() == 2);
    CHECK(ui.clinic->num_girls() == 1);
    // the clinic stays chosen, until it is full
    CHECK(ui.dungeon->release_target() == ui.clinic);
    ui.press(SDLK_R);
    CHECK(ui.clinic->num_girls() == 2);
    CHECK(page.disabled("#release"));
    CHECK(page.tip("#release") == "Mercy Clinic is full. Choose another building.");
    ui.press(SDLK_R);
    page.click("#release");
    CHECK(prison.GetNumGirls() == 1);
    // a full building cannot be chosen
    page.click("#place");
    CHECK(page.disabled("#place-2"));
    // Escape closes the list first
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(page.shown("#choices"));
    CHECK(ui.top() == "Dungeon");
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("dungeon screen: keys, the mouse, tabs, search and sorting choose prisoners") {
    sDungeonUi ui;
    if (!ui.ok) return;
    ui.add("Cara", "Night", DUNGEON_GIRLCAPTURED, 50);
    ui.add("Anna", "Lune", DUNGEON_GIRLWHIM, 90);
    ui.add("Bea", "Holt", DUNGEON_GIRLWHIM, 20);
    g_Game->dungeon().AddCust(DUNGEON_CUSTNOPAY, 0, false);
    auto page = ui.see();
    using ids = std::set<int>;
    CHECK(ui.dungeon->chosen() == ids{0});
    ui.press(SDLK_DOWN);
    CHECK(ui.dungeon->chosen() == ids{1});
    ui.press(SDLK_D);
    ui.press(SDLK_D);
    ui.press(SDLK_D);
    CHECK(ui.dungeon->chosen() == ids{3});
    ui.press(SDLK_A);
    CHECK(ui.dungeon->chosen() == ids{2});
    page.click("#row-0 .check");
    CHECK(ui.dungeon->chosen() == ids{0, 2});
    page.click("#row-2 .check");
    CHECK(ui.dungeon->chosen() == ids{0});
    page.click("#all-customers");
    CHECK(ui.dungeon->chosen() == ids{0, 3});
    page.click("#row-1 .name");
    CHECK(ui.dungeon->chosen() == ids{1});

    page.click("#tab-customers");
    CHECK_FALSE(page.shown("#row-0"));
    CHECK(page.shown("#row-3"));
    page.click("#tab-girls");
    CHECK_FALSE(page.shown("#row-3"));

    // the lowest health first, then the highest
    page.click(".head.c-stat");
    CHECK(page.area("#row-2").y < page.area("#row-0").y);
    CHECK(page.area("#row-0").y < page.area("#row-1").y);
    page.click(".head.c-stat");
    CHECK(page.area("#row-1").y < page.area("#row-0").y);

    // letters are for the search while it is open, and T, R and N do nothing else
    page.click("#search");
    window_manager().OnTextInput("lun");
    ui.press(SDLK_R);
    CHECK(g_Game->dungeon().GetNumGirls() == 3);
    CHECK(page.shown("#row-1"));
    CHECK_FALSE(page.shown("#row-0"));
    window_manager().OnTextInput("x");
    CHECK(page.text("#nobody") == "Nobody fits your search.");
    ui.press(SDLK_BACKSPACE);
    CHECK(page.shown("#row-1"));
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Dungeon");
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("dungeon screen: details, and back to the one that was seen last") {
    sDungeonUi ui;
    if (!ui.ok) return;
    ui.add("Cara", "Night", DUNGEON_GIRLCAPTURED);
    auto anna = ui.add("Anna", "Lune", DUNGEON_GIRLWHIM);
    auto bea = ui.add("Bea", "Holt", DUNGEON_GIRLWHIM);
    auto page = ui.see();
    page.click("#row-1 .name", 2);
    REQUIRE(ui.top() == "Girl Details");
    CHECK(window_manager().GetActiveGirl() == anna);
    window_manager().CycleGirlsForward();
    CHECK(window_manager().GetActiveGirl() == bea);
    window_manager().Pop();
    window_manager().UpdateCurrent();
    CHECK(ui.dungeon->chosen() == std::set<int>{2});
    ui.press(SDLK_RETURN);
    CHECK(ui.top() == "Girl Details");
}

TEST_CASE("dungeon screen: food, and what a week changes") {
    sDungeonUi ui;
    if (!ui.ok) return;
    auto cara = ui.add("Cara", "Night", DUNGEON_GIRLCAPTURED, 50);
    auto& prison = g_Game->dungeon();
    prison.AddCust(DUNGEON_CUSTNOPAY, 0, false);
    auto page = ui.see();
    CHECK_FALSE(page.shown("#hungry"));
    CHECK(page.text("#info .words") == "With food and Order she gains about 3 obedience a week and reaches 50 in about 10 weeks.");
    page.click("#all-customers");
    page.click("#starve");
    CHECK_FALSE(prison.GetGirl(0)->m_Feeding);
    CHECK_FALSE(prison.GetCust(0)->m_Feeding);
    CHECK(page.text("#hungry .words") == "2 prisoners have no food. Each of them loses 5 health a week.");
    page.click("#row-0 .name");
    CHECK(page.text("#info .words") == "Without food she dies in about 10 weeks.");
    page.click("#feed-all");
    CHECK(prison.GetGirl(0)->m_Feeding);
    CHECK(prison.GetCust(0)->m_Feeding);

    // what the card says is what happens, whatever her regime
    for (int kind = 0; kind < 3; ++kind) {
        CAPTURE(kind);
        auto& prisoner = *prison.GetGirl(0);
        prisoner.m_Feeding = kind != 2;
        prisoner.m_Regime = kind == 1 ? EDungeonRegime::ISOLATION : EDungeonRegime::ORDER;
        cara->set_stat(STAT_OBEDIENCE, 30);
        cara->set_stat(STAT_HEALTH, 90);
        cara->set_stat(STAT_HAPPINESS, 60);        // her mood counts, too
        const auto week = dungeon_week(prisoner);
        CHECK(week.Obedience == (kind == 0 ? 3 : kind == 1 ? 4 : 2));
        CHECK(week.Obedience == week.ObedienceMin);
        const int before = cara->get_base_stat(STAT_OBEDIENCE);
        prison.Update();
        CHECK(cara->get_base_stat(STAT_OBEDIENCE) == before + week.Obedience);
    }
    cara->set_stat(STAT_OBEDIENCE, 60);
    prison.GetGirl(0)->m_Feeding = true;
    prison.GetGirl(0)->m_Regime = EDungeonRegime::ORDER;
    CHECK(dungeon_week(*prison.GetGirl(0)).ObedienceMin == 0);
    CHECK(dungeon_week(*prison.GetGirl(0)).Obedience == 1);
}

TEST_CASE("dungeon screen: permanent actions ask first, and say what they cost or why they cannot be done") {
    sDungeonUi ui;
    if (!ui.ok) return;
    auto free_girl = ui.add("Mira", "Test", DUNGEON_GIRLKIDNAPPED);
    auto captured = ui.add("Ash", "Test", DUNGEON_GIRLCAPTURED);
    auto illegal = ui.add("Lene", "Test", DUNGEON_NEWSLAVE);
    illegal->set_slave();
    illegal->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    auto slave = ui.add("Vera", "Test", DUNGEON_NEWSLAVE);
    slave->set_slave();
    auto& prison = g_Game->dungeon();
    prison.AddCust(DUNGEON_CUSTNOPAY, 0, false);
    auto page = ui.see();
    CHECK(page.text("#row-0 .chip") == "Free girl");
    CHECK(page.text("#row-1 .chip") == "Catacombs");
    CHECK(page.text("#row-2 .chip") == "No papers");
    CHECK(page.text("#row-3 .chip") == "Slave");

    const auto words = [&](const char* button) {
        std::string line = button;
        return page.text(line + " + .words");
    };
    CHECK(words("#brand").find("A crime: suspicion") != std::string::npos);
    CHECK(page.disabled("#sell"));
    CHECK(words("#sell") == "Only slaves can be sold.");
    page.click("#row-1 .name");
    CHECK(words("#brand").find("catacombs") != std::string::npos);

    page.click("#row-3 .name");
    CHECK(page.disabled("#brand"));
    CHECK(words("#brand") == "She is a slave already.");
    // No is the first answer
    page.click("#sell");
    REQUIRE(ui.asks());
    ui.press(SDLK_ESCAPE);
    CHECK(prison.GetNumGirls() == 4);
    const std::string price = words("#sell");
    const int gold = g_Game->gold().ival();
    page.click("#sell");
    ui.confirm();
    CHECK(prison.GetNumGirls() == 3);
    CHECK(price == "She brings " + std::to_string(g_Game->gold().ival() - gold) + " gold and is gone for good.");

    page.click("#row-0 .name");
    page.click("#torture");
    ui.confirm();
    if (prison.GetGirlPos(free_girl.get()) >= 0) {
        CHECK(free_girl->m_Tort);
        page.click("#row-" + std::to_string(prison.GetGirlPos(free_girl.get())) + " .name");
        CHECK(page.disabled("#torture"));
        CHECK(words("#torture") == "Tortured this week already.");
    }

    // a customer: the guard takes him, but not after torture
    const std::string customer = "#row-" + std::to_string(prison.GetNumGirls());
    page.click(customer + " .name");
    CHECK_FALSE(page.disabled("#hand-over"));
    page.click("#torture");
    ui.confirm();
    page.click(customer + " .name");
    CHECK(page.disabled("#hand-over"));
    CHECK(page.text("#brand") == "Sell as slave");
    page.click("#brand");
    ui.confirm();
    CHECK(prison.GetNumCusts() == 0);
}

TEST_CASE("dungeon screen: anti-pregnancy potions and talks") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sDungeonUi ui(width, height);
        if (!ui.ok) return;
        ui.add("Sable", "Night", DUNGEON_NEWSLAVE, 100);
        auto page = ui.see();
        auto& potions = g_Game->dungeon().m_AntiPreg;
        const int gold = g_Game->gold().ival();
        page.click("#buy-potions");
        CHECK(potions.Potions == 10);
        CHECK(page.text("#potions") == "10");
        CHECK(gold - g_Game->gold().ival() == g_Game->tariff().anti_preg_price(10));
        CHECK(ui.dungeon->chosen() == std::set<int>{0});
        page.click("#auto");
        CHECK(potions.AutoBuy);
        CHECK(page.has_class("#auto .check", "on"));
        page.click("#auto");
        CHECK_FALSE(potions.AutoBuy);

        // the talk is beside her picture
        page.click("#talk");
        REQUIRE(ui.asks());
        CHECK(dynamic_cast<cDialog&>(*window_manager().GetWindow()->GetWidget(0)).IsLeft());
        ui.save("dungeon_talk");
        ui.press(SDLK_ESCAPE);
        for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        CHECK(ui.top() == "Dungeon");

        g_Game->AddTalkCount(-g_Game->GetTalkCount());
        ui.dungeon->init(true);
        CHECK(page.disabled("#talk"));
        CHECK(page.tip("#talk").find("no talks left") != std::string::npos);

        // the tooltips of the page are those of the game
        const SDL_Rect at = page.area("#talk");
        const void* key = nullptr;
        sTooltipContent content;
        REQUIRE(ui.dungeon->GetCustomTooltip(at.x + at.w / 2, at.y + at.h / 2, key, content));
        CHECK(content.title == "Talk to her");
        CHECK(content.shortcut == "T");
    }
}

TEST_CASE("dungeon screen: Tab goes through what can be pressed, and Enter presses it") {
    sDungeonUi ui;
    if (!ui.ok) return;
    ui.add("Sable", "Night", DUNGEON_NEWSLAVE, 100);
    auto page = ui.see();
    // Back is the first
    ui.press(SDLK_TAB);
    ui.press(SDLK_TAB);
    ui.press(SDLK_TAB);
    ui.save("dungeon_tab");
    ui.press(SDLK_RETURN);
    CHECK(page.has_class("#tab-girls", "on"));
    CHECK(ui.top() == "Dungeon");
}

TEST_CASE("dungeon screen: Enter opens the details right away") {
    sDungeonUi ui;
    if (!ui.ok) return;
    ui.add("Sable", "Night", DUNGEON_NEWSLAVE);
    ui.see();
    ui.press(SDLK_RETURN);
    CHECK(ui.top() == "Girl Details");
}

TEST_CASE("dungeon screen: empty") {
    sDungeonUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    ui.save("dungeon_empty");
    CHECK(page.text("#nobody") == "Nobody is in your dungeon.");
    CHECK(page.shown("#empty"));
    CHECK_FALSE(page.shown("#final"));
    CHECK(page.disabled("#all-girls"));
    for (auto key : {SDLK_DOWN, SDLK_RETURN, SDLK_T, SDLK_R}) ui.press(key);
    CHECK(ui.top() == "Dungeon");
}

TEST_CASE("dungeon screen: the card shows the whole picture, whatever its shape") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sDungeonUi ui(width, height);
        if (!ui.ok) return;
        ui.add("Aria", "Lune", DUNGEON_NEWSLAVE);
        auto page = ui.see();
        const SDL_Rect place = page.area("#picture");
        REQUIRE(place.w > 0);
        for (auto [w, h] : {std::pair{500, 590}, std::pair{300, 900}, std::pair{900, 300}, std::pair{400, 400}, std::pair{60, 90}}) {
            CAPTURE(w);
            CAPTURE(h);
            // a green card with a magenta edge: if a side were cut off, its edge would be missing
            const std::string file = "dungeon_picture_tmp.bmp";
            SDL_Surface* card = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
            SDL_FillSurfaceRect(card, nullptr, SDL_MapSurfaceRGB(card, 255, 0, 255));
            const int edge = std::min(w, h) / 8;
            const SDL_Rect inner{edge, edge, w - 2 * edge, h - 2 * edge};
            SDL_FillSurfaceRect(card, &inner, SDL_MapSurfaceRGB(card, 0, 255, 0));
            REQUIRE(SDL_SaveBMP(card, file.c_str()));
            SDL_DestroySurface(card);
            ui.gfx.GetImageCache().Clear();
            ui.dungeon->UpdateImage(file);

            SDL_Renderer* renderer = ui.gfx.GetRenderer();
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = read_screen(renderer);
            REQUIRE(shot);
            auto box = [&](bool magenta) {
                int left = width, top = height, right = -1, bottom = -1;
                for (int y = place.y; y < place.y + place.h; ++y)
                    for (int x = place.x; x < place.x + place.w; ++x) {
                        Uint8 r, g, b, a;
                        SDL_ReadSurfacePixel(shot, x, y, &r, &g, &b, &a);
                        if (magenta ? r > 200 && g < 60 && b > 200 : r < 60 && g > 200 && b < 60) {
                            left = std::min(left, x), right = std::max(right, x);
                            top = std::min(top, y), bottom = std::max(bottom, y);
                        }
                    }
                return SDL_Rect{left, top, right - left + 1, bottom - top + 1};
            };
            const SDL_Rect whole = box(true), middle = box(false);
            SDL_DestroySurface(shot);
            std::remove(file.c_str());
            // as large as it fits, in its own shape, and with an edge on each side
            CHECK(std::max(whole.w, whole.h) >= std::max(place.w, place.h) - 2);
            CHECK(std::abs(whole.w * h - whole.h * w) <= 2 * std::max(w, h));
            CHECK(middle.x > whole.x);
            CHECK(middle.y > whole.y);
            CHECK(middle.x + middle.w < whole.x + whole.w);
            CHECK(middle.y + middle.h < whole.y + whole.h);
        }
    }
}
