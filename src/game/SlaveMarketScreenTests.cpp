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

// The slave market: who is for sale, what a buyer sees of her, where she goes, and the purchase.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/src/clinic/cClinic.h"
#include "cGold.h"
#include "cTariff.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cGirlSheet.h"
#include "screens/cScreenSlaveMarket.h"
#include "widgets/cImageItem.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A brothel (20 rooms), the house and a clinic with two rooms; Ivy, Mela and Ada are for sale.
    struct sMarketUi : test_game::sScreens {
        explicit sMarketUi(int width = 1920, int height = 1080, int gold = 1000000) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            auto& market = g_Game->GetSlaveMarket();
            while (market.num() > 0) market.TakeGirl(0);
            ivy = add("Ivy", "Thorne", 20);
            mela = add("Mela", "Ross", 60);
            ada = add("Ada", "Moon", 90);
            clinic = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
            clinic->m_NumRooms = 2;
            clinic->set_name("Mercy Clinic");
            g_Game->gold().reset();
            g_Game->gold().misc_credit(gold - g_Game->gold().ival());
            window_manager().SetActiveBuilding(game.brothel);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Player's Office"));
            screen = std::make_shared<cScreenSlaveMarket>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
        }
        static sGirl* add(const char* first, const char* last, int beauty) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            girl->set_slave();
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_BEAUTY, beauty);
            girl->set_stat(STAT_CHARISMA, beauty);
            girl->m_Desc = "Grew up on a farm outside the walls. Quiet, but learns fast.";
            g_Game->GetSlaveMarket().AddGirl(girl);
            return girl.get();
        }
        test_game::cPageProbe see() {
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Slave Market");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        void read() { for (int i = 0; i < 5 && top() != "Slave Market"; ++i) read_message(); }
        static std::string row(const sGirl* girl) { return "#row-" + std::to_string(g_Game->GetSlaveMarket().get_index(girl)); }
        static int price(sGirl& girl) { return g_Game->tariff().slave_buy_price(girl); }
        /// Without the picture of the girl.
        void shot(const std::string& name) {
            for (int i = 0; i < int(screen->NumWidgets()); ++i) if (auto* image = dynamic_cast<cImageItem*>(screen->GetWidget(i))) image->hide();
            save(name);
        }

        sGirl *ivy = nullptr, *mela = nullptr, *ada = nullptr;
        cBuilding* clinic = nullptr;
        std::shared_ptr<cScreenSlaveMarket> screen;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("slave market: the girls, the sheet and the purchase fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sMarketUi ui(width, height);
        if (!ui.ok) return;
        auto page = ui.see();
        const SDL_Rect list = page.area("#list"), her = page.area("#her"), buying = page.area("#buying");
        CHECK(list.x + list.w <= her.x);
        CHECK(her.x + her.w <= buying.x);
        CHECK(buying.x + buying.w <= width);
        for (const char* part : {"#tab-1", "#row-0", "#row-0 .c-price", "#row-0 .job .what", "#list .foot .hint"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        for (const char* part : {"#frame", "#picture", "#sheet", "#story", "#page-2", "#parts"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), her));
        }
        CHECK(page.area("#picture").h > height / 4);
        CHECK(page.area("#parts").h > height / 4);
        for (const char* part : {"#back", "#facts", "#target", "#arrives", "#buy"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), buying));
        }
        ui.shot("market");
        page.click("#page-1");
        ui.shot("market_stats");
        page.click("#page-2");
        ui.shot("market_jobs");
    }
}

TEST_CASE("slave market: a buyer sees her traits and skills, but not what only her owner knows") {
    sMarketUi ui;
    if (!ui.ok) return;
    ui.ivy->set_skill(SKILL_SERVICE, 44);
    auto page = ui.see();
    CHECK(page.text("#sheet .title") == "Ivy Thorne");
    CHECK(has(page.text("#story"), "Grew up on a farm"));
    std::string titles;
    for (int i = 0; i < 5; ++i) titles += page.text("#part-" + std::to_string(i) + " h2") + "|";
    CHECK(titles == "|At a glance|Traits|Skills|Sex skills|");
    CHECK(has(page.text("#part-3"), "Service" + std::to_string(ui.ivy->get_skill(SKILL_SERVICE))));
    CHECK(has(page.text("#part-1"), "Looks20"));
    CHECK_FALSE(has(page.text("#parts"), "Happiness"));
    ui.press(SDLK_S);
    CHECK(page.text("#part-0 h2") == "Stats");
    ui.press(SDLK_S);
    CHECK(has(page.text("#parts"), "How to read this"));
    // the page stays for the next girl
    ui.press(SDLK_D);
    CHECK(page.text("#sheet .title") == "Mela Ross");
    CHECK(has(page.text("#parts"), "How to read this"));
    ui.press(SDLK_S);
    CHECK(page.text("#part-1 h2") == "At a glance");
}

TEST_CASE("slave market: where bought girls go") {
    sMarketUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK(ui.screen->target() == ui.game.brothel);
    CHECK(page.text("#target .name") == "Test Brothel");
    const int gold = g_Game->gold().ival(), price = ui.price(*ui.ivy);
    page.click("#target");
    ui.shot("market_places");
    // brothel, house, clinic, dungeon; Escape closes the list
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(page.shown("#place-3"));
    page.click("#target");
    CHECK(page.text("#place-3") == "Dungeonno limit");
    page.click("#place-3");
    CHECK(ui.screen->target() == nullptr);
    CHECK(has(page.text("#arrives"), "as a prisoner"));
    page.click("#buy");
    ui.read();
    REQUIRE(g_Game->dungeon().GetNumGirls() == 1);
    CHECK(g_Game->dungeon().GetGirl(0)->m_Girl.get() == ui.ivy);
    CHECK(gold - g_Game->gold().ival() == price);
    // it stays for the next one, who is chosen
    CHECK(ui.screen->target() == nullptr);
    CHECK(page.text("#sheet .title") == "Mela Ross");

    // the clinic has two rooms
    page.click("#target");
    page.click("#place-2");
    CHECK(ui.screen->target() == ui.clinic);
    ui.press(SDLK_SPACE);
    ui.read();
    CHECK(ui.mela->m_Building == ui.clinic);
    // opened again, the active building is chosen
    ui.see();
    CHECK(ui.screen->target() == ui.game.brothel);
}

TEST_CASE("slave market: several girls at once, and what stands against it") {
    sMarketUi ui;
    if (!ui.ok) return;
    ui.clinic->m_NumRooms = 1;
    auto page = ui.see();
    const int both = ui.price(*ui.ivy) + ui.price(*ui.mela);
    page.click(ui.row(ui.mela) + " .check");
    CHECK(ui.screen->chosen().size() == 2);
    CHECK(page.text("#buying .title") == "Buy 2 girls");
    ui.shot("market_two");
    page.click("#target");
    // not both fit there
    CHECK(page.disabled("#place-2"));
    ui.press(SDLK_ESCAPE);

    SUBCASE("they are bought together") {
        const int gold = g_Game->gold().ival();
        page.click("#buy");
        ui.read();
        CHECK(ui.game.brothel->num_girls() == 2);
        CHECK(gold - g_Game->gold().ival() == both);
        CHECK(ui.screen->chosen() == std::set<std::uint64_t>{ui.ada->GetID()});
        ui.press(SDLK_RETURN);
        ui.read();
        CHECK(g_Game->GetSlaveMarket().num() == 0);
        CHECK(page.shown("#nobody"));
        CHECK_FALSE(page.shown("#picture"));
        CHECK(page.disabled("#buy"));
        for (auto key : {SDLK_SPACE, SDLK_A, SDLK_D, SDLK_S}) ui.press(key);
        ui.shot("market_empty");
        CHECK(ui.top() == "Slave Market");
    }
    SUBCASE("there is no room") {
        ui.game.brothel->m_NumRooms = 1;
        ui.screen->init(true);
        CHECK(page.text("#not") == "Test Brothel has only 1 free room.");
        ui.game.brothel->m_NumRooms = 0;
        ui.screen->init(true);
        CHECK(page.text("#not") == "Test Brothel is full. Send them to another place.");
        CHECK(page.disabled("#buy"));
        ui.press(SDLK_SPACE);
        CHECK(g_Game->GetSlaveMarket().num() == 3);
    }
    SUBCASE("there is not enough gold") {
        g_Game->gold().misc_credit(both - 1 - g_Game->gold().ival());
        ui.screen->init(true);
        CHECK(page.text("#not") == "You need 1 more gold.");
        ui.shot("market_poor");
        CHECK_FALSE(ui.screen->buy());
        CHECK(g_Game->GetSlaveMarket().num() == 3);
    }
}

TEST_CASE("slave market: whom you can afford, and the order") {
    sMarketUi ui;
    if (!ui.ok) return;
    const int cheap = ui.price(*ui.ivy), dear = ui.price(*ui.ada);
    REQUIRE(cheap < dear);
    g_Game->gold().misc_credit(cheap - g_Game->gold().ival());
    auto page = ui.see();
    CHECK(page.text("#tab-1") == "You can afford1");
    CHECK(page.has_class(ui.row(ui.ada) + " .c-price", "dear"));
    CHECK_FALSE(page.has_class(ui.row(ui.ivy) + " .c-price", "dear"));
    page.click(".heads .c-price");
    page.click(".heads .c-price");
    CHECK(page.area(ui.row(ui.ada)).y < page.area(ui.row(ui.ivy)).y);
    page.click("#tab-1");
    CHECK_FALSE(page.shown(ui.row(ui.ada)));
    CHECK(page.shown(ui.row(ui.ivy)));
}

TEST_CASE("slave market: a full market is quick") {
    sMarketUi ui;
    if (!ui.ok) return;
    for (int i = 0; i < 20; ++i) ui.add("Joan", std::to_string(i).c_str(), 50);
    auto page = ui.see();
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 5; ++i) {
        ui.press(SDLK_DOWN);
        window_manager().UpdateCurrent();
        window_manager().Draw();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() / 5;
    MESSAGE("ms for a step: " << ms);
    CHECK(ms < 400);
}
