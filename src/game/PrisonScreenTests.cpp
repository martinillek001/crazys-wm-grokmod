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

// The town prison: who sits there, what you can do for each of them, and where a girl goes who comes out.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "Establishment.h"
#include "Factions.h"
#include "IGame.h"
#include "Prison.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cRival.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenPrison.h"
#include "widgets/cImageItem.h"

using namespace prison;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A brothel (20 rooms), the house and a farm with two rooms. Nobody sits in the prison.
    struct sPrisonUi : test_game::sScreens {
        explicit sPrisonUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            farm = &g_Game->buildings().AddBuilding(BrothelCreationData{2, "Green Hill", BuildingType::FARM});
            g_Game->gold().reset();
            g_Game->gold().misc_credit(1000000);
            window_manager().SetActiveBuilding(game.brothel);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Player's Office"));
            screen = std::make_shared<cScreenPrison>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
        }
        static std::shared_ptr<sGirl> make(const char* first, const char* last, bool slave = false) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            if (slave) girl->set_slave();
            girl->set_stat(STAT_HEALTH, 100);
            girl->m_Desc = "Grew up on a farm outside the walls. Quiet, but learns fast.";
            return girl;
        }
        /// A prisoner from the town, or one of yours.
        static sGirl* add(const char* first, EOffence offence, bool slave = false, bool yours = false) {
            auto girl = make(first, "Vane", slave);
            sGirl* added = girl.get();
            if (yours) lock_up(girl, offence, "");
            else {
                g_Game->GetPrison().AddGirl(girl);
                sRecord record;
                record.Offence = offence;
                g_Game->prison().record(*added) = record;
            }
            return added;
        }
        cRival& add_rival() { return g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 5, 6, 0); }
        static sGirl* arrested(cRival& rival, const char* name, bool slave) {
            auto girl = make(name, "Lane", slave);
            sGirl* added = girl.get();
            g_Game->rivals().give_girl(rival, std::move(girl));
            arrest_rival_girl(rival, *added);
            return added;
        }
        test_game::cPageProbe see() {
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Prison");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        void read() { for (int i = 0; i < 5 && top() != "Prison"; ++i) read_message(); }
        static std::string row(const sGirl* girl) { return "#row-" + std::to_string(g_Game->GetPrison().get_index(girl)); }
        /// Without the picture of the girl.
        void shot(const std::string& name) {
            for (int i = 0; i < int(screen->NumWidgets()); ++i) if (auto* image = dynamic_cast<cImageItem*>(screen->GetWidget(i))) image->hide();
            save(name);
        }

        cBuilding* farm = nullptr;
        std::shared_ptr<cScreenPrison> screen;
    };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("prison screen: the prisoners, the sheet and what you can do fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sPrisonUi ui(width, height);
        if (!ui.ok) return;
        ui.add("Bea", EOffence::THEFT);
        ui.add("Ada", EOffence::DRUGS, false, true);
        ui.add("Cora", EOffence::RUNAWAY, true);
        cRival& rival = ui.add_rival();
        ui.arrested(rival, "Berta", false);
        g_Game->prison().gang_men().push_back({"Slow Rabbit Dogs", 5, 3});
        auto page = ui.see();
        const SDL_Rect list = page.area("#list"), her = page.area("#her"), doing = page.area("#doing");
        CHECK(list.x + list.w <= her.x);
        CHECK(her.x + her.w <= doing.x);
        CHECK(doing.x + doing.w <= width);
        for (const char* part : {"#tab-2", "#row-0", "#row-0 .c-weeks", "#row-0 .c-price", "#row-1000 .name", "#list .foot .hint"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        for (const char* part : {"#frame", "#picture", "#sheet", "#page-2", "#parts"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), her));
        }
        for (const char* part : {"#back", "#facts", "#target", "#deeds", "#deed-offer button", "#deed-offer .price"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), doing));
        }
        // the others may have to be scrolled to
        CHECK(page.area("#deeds").h > height / 4);
        ui.shot("prison_town");
        page.click("#row-1");
        ui.shot("prison_own");
        page.click("#row-3");
        ui.shot("prison_rival");
        page.click("#row-1000");
        CHECK(inside(page.area("#men .title"), her));
        CHECK_FALSE(page.shown("#picture"));
        ui.shot("prison_men");
        page.click("#row-2");
        page.click("#target");
        ui.shot("prison_places");
    }
}

TEST_CASE("prison screen: what you can do depends on who sits there") {
    sPrisonUi ui;
    if (!ui.ok) return;
    auto* thief = ui.add("Bea", EOffence::THEFT);
    auto* runaway = ui.add("Cora", EOffence::RUNAWAY, true);
    auto* held = ui.add("Dora", EOffence::HELD_SLAVE, true);
    g_Game->prison().record(*held).Owner = "a merchant";
    auto* own = ui.add("Ada", EOffence::DRUGS, false, true);
    cRival& rival = ui.add_rival();
    auto* free_girl = ui.arrested(rival, "Elsa", false);
    auto* slave = ui.arrested(rival, "Fay", true);
    auto& men = g_Game->prison().gang_men();
    men = {{"Slow Rabbit Dogs", 5, 3}, {"Brawlers", 3, 4, "", true}, {"Iron Hand", 6, 4, rival.m_Name}};
    auto page = ui.see();
    auto deeds = [&](const std::string& row) {
        page.click(row);
        std::string all;
        for (const char* kind : {"release", "offer", "buy", "bid", "send_back", "ask", "hire", "end_hire", "church", "rig", "recruit", "bail", "break_out"}) {
            if (page.shown("#deed-" + std::string(kind))) all += std::string(kind) + " ";
        }
        return all;
    };
    CHECK(page.text("#tab-1") == "Yours2");
    CHECK(deeds(ui.row(thief)) == "offer ask hire church rig ");
    CHECK(has(page.text("#facts"), "Belongs toherself"));
    CHECK(has(page.tip("#deed-offer button"), "Chance that she agrees"));
    CHECK(deeds(ui.row(runaway)) == "buy hire ");
    CHECK(deeds(ui.row(held)) == "");
    CHECK(has(page.text("#nothing"), "She belongs to a merchant"));
    CHECK_FALSE(page.shown("#target"));
    CHECK(deeds(ui.row(own)) == "release break_out ");
    CHECK(has(page.text("#deed-release"), "200 gold"));
    CHECK(deeds(ui.row(free_girl)) == "offer send_back ask rig ");
    CHECK(deeds(ui.row(slave)) == "send_back ask ");
    CHECK(deeds("#row-1000") == "bail break_out ");
    CHECK(has(page.text("#deed-bail .why"), "does not work for you"));
    CHECK(page.disabled("#deed-bail button"));
    CHECK_FALSE(ui.screen->act("bail"));
    // the look of a button does not stay from the one before
    page.click(ui.row(slave));
    CHECK_FALSE(page.disabled("#deed-send_back button"));
    page.click(ui.row(free_girl));
    CHECK(page.disabled("#deed-rig button"));
    CHECK(deeds("#row-1001") == "recruit ");
    CHECK(deeds("#row-1002") == "");
    CHECK(has(page.text("#nothing"), rival.m_Name));

    // only yours, and the order
    page.click("#tab-1");
    CHECK_FALSE(page.shown(ui.row(thief)));
    CHECK(page.shown(ui.row(own)));
    page.click("#tab-0");
    page.click(".heads .c-name");
    CHECK(page.area(ui.row(own)).y < page.area(ui.row(thief)).y);
    page.click(".heads .c-name");
    CHECK(page.area(ui.row(own)).y > page.area(ui.row(thief)).y);
}

TEST_CASE("prison screen: you choose where a girl goes") {
    sPrisonUi ui;
    if (!ui.ok) return;
    auto* ada = ui.add("Ada", EOffence::DRUGS, false, true);
    auto* bea = ui.add("Bea", EOffence::DRUGS, false, true);
    auto* thief = ui.add("Cora", EOffence::THEFT);

    SUBCASE("the active building at first, then the one you pick, or the dungeon") {
        auto page = ui.see();
        CHECK(ui.screen->target() == ui.game.brothel);
        page.click("#target");
        // brothel, house, farm, dungeon
        page.click("#place-2");
        CHECK(ui.screen->target() == ui.farm);
        const int gold = g_Game->gold().ival();
        page.click("#deed-release button");
        ui.read();
        CHECK(ada->m_Building == ui.farm);
        CHECK(gold - g_Game->gold().ival() == 200);
        // the next one is chosen, and the place stays
        CHECK(ui.screen->girl() == bea);
        CHECK(ui.screen->target() == ui.farm);
        page.click("#target");
        page.click("#place-3");
        CHECK(has(page.text("#arrives"), "as a prisoner"));
        // a free woman of the town would not go there
        page.click(ui.row(thief));
        CHECK(has(page.text("#deed-offer .why"), "not in your dungeon"));
        CHECK_FALSE(ui.screen->act("offer"));
        page.click(ui.row(bea));
        CHECK(ui.screen->act("release"));
        ui.read();
        REQUIRE(g_Game->dungeon().GetNumGirls() == 1);
        CHECK(g_Game->dungeon().GetGirl(0)->m_Girl.get() == bea);
    }
    SUBCASE("a full building is locked, and the one with the most free rooms is chosen") {
        ui.game.brothel->m_NumRooms = 0;
        g_Game->buildings().get_building(1).m_NumRooms = 1;
        auto page = ui.see();
        CHECK(ui.screen->target() == ui.farm);
        page.click("#target");
        CHECK(page.disabled("#place-0"));
        CHECK(has(page.text("#place-0"), "full"));
        ui.press(SDLK_ESCAPE);
        CHECK_FALSE(page.shown("#place-0"));
        CHECK(ui.top() == "Prison");
        // the picked one fills up
        page.click("#target");
        page.click("#place-2");
        ui.farm->m_NumRooms = 1;
        CHECK(ui.screen->act("release"));
        ui.read();
        CHECK(ada->m_Building == ui.farm);
        CHECK(ui.screen->target() == &g_Game->buildings().get_building(1));
    }
}

TEST_CASE("prison screen: the trial and the break-out ask first") {
    sPrisonUi ui;
    if (!ui.ok) return;
    auto* thief = ui.add("Bea", EOffence::THEFT);
    auto* own = ui.add("Ada", EOffence::DRUGS, false, true);
    auto& gangs = g_Game->gang_manager();
    gangs.AddNewGang(false);
    gangs.HireGang(0);
    gangs.GetPlayerGangs().back()->m_Num = 10;
    auto page = ui.see();
    CHECK(has(page.text("#deed-rig .why"), "favourable"));
    g_Game->factions().change(factions::EFaction::GUARD, 40, "test");
    ui.screen->init(true);
    page.click("#deed-rig button");
    CHECK(ui.top() != "Prison");
    ui.save("prison_trial");
    ui.choose(1);                   // "Cancel"
    REQUIRE(ui.top() == "Prison");
    CHECK(g_Game->GetPrison().num() == 2);
    page.click("#deed-rig button");
    ui.choose(0);
    ui.read();
    CHECK(g_Game->GetPrison().num() == 1);      // a slave or free, but not here any more
    CHECK_FALSE(thief->m_Building == ui.farm);

    REQUIRE(ui.screen->girl() == own);
    page.click("#deed-break_out button");
    ui.choose(1);
    CHECK(g_Game->prison().alert() == 0);
    page.click("#deed-break_out button");
    ui.choose(0);
    ui.read();
    CHECK(g_Game->prison().alert() > 0);
}

TEST_CASE("prison screen: hiring, asking, the church and the auction") {
    sPrisonUi ui;
    if (!ui.ok) return;
    auto* thief = ui.add("Bea", EOffence::BRAWL);
    cRival& rival = ui.add_rival();
    auto* slave = ui.arrested(rival, "Fay", true);
    auto page = ui.see();
    page.click("#deed-hire button");
    ui.read();
    CHECK(is_hired(*thief));
    CHECK(has(page.text(ui.row(thief)), "At work"));
    CHECK_FALSE(page.shown("#deed-hire"));
    page.click("#deed-end_hire button");
    CHECK_FALSE(is_hired(*thief));

    page.click(ui.row(slave));
    page.click("#deed-ask button");
    ui.read();
    CHECK(ui.screen->girl() == slave);
    CHECK(has(page.text("#deed-ask .why"), "all she knows"));
    page.click("#deed-send_back button");
    ui.read();
    CHECK(rival.m_Attitude.points() == SEND_BACK_THANKS);
    CHECK(ui.screen->girl() == thief);
    page.click("#deed-church button");
    ui.read();
    CHECK(g_Game->GetPrison().num() == 0);
    CHECK(page.shown("#nobody"));
    for (auto key : {SDLK_A, SDLK_D, SDLK_S}) ui.press(key);
    ui.shot("prison_empty");

    // a rival answers the first bid, and she stays chosen
    auto* lot = open_auction();
    REQUIRE(lot);
    ui.add("Gwen", EOffence::THEFT);
    rival.m_Gold = 1000000;
    auto& auction = g_Game->prison().auction();
    auction.Bidders = {{rival.m_Name, auction.Start + auction.Step}};
    ui.screen->init(false);
    page.click(ui.row(lot));
    ui.shot("prison_auction");
    page.click("#deed-bid button");
    ui.read();
    CHECK(ui.screen->girl() == lot);
    CHECK(has(page.text("#deed-bid"), rival.m_Name + " has bid"));
    page.click("#deed-bid button");
    ui.read();
    CHECK(auction.Girl == 0);
    CHECK(lot->m_Building == ui.game.brothel);
}

TEST_CASE("prison screen: a full prison is quick") {
    sPrisonUi ui;
    if (!ui.ok) return;
    for (int i = 0; i < 20; ++i) ui.add("Joan", EOffence::THEFT);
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
