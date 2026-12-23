/*
* Copyright 2009-2023, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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

// Tests for the game logic that used to live in cScreenGangs and cScreenDungeon.

#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "DungeonActions.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/cDungeon.h"
#include "cGold.h"
#include "cTariff.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    struct CapturingSink : public IMessageSink {
        std::vector<std::string> messages;
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override { }
        bool contains(const std::string& part) const {
            for(auto& m : messages) if(m.find(part) != std::string::npos) return true;
            return false;
        }
    };

    /// A fresh, headless game with a brothel and an empty dungeon.
    struct TestGame {
        TestGame() : sink(std::make_shared<CapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});

            auto& b = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            b.m_NumRooms = 20;
            b.set_name("Test Brothel");
            brothel = &b;

            // start from an empty dungeon
            auto& dungeon = g_Game->dungeon();
            while(dungeon.GetNumGirls() > 0) dungeon.RemoveGirl(dungeon.GetGirl(0));
            while(dungeon.GetNumCusts() > 0) dungeon.RemoveCust(dungeon.GetCust(0));
        }
        ~TestGame() { g_Game = std::move(previous); }

        void set_gold(long amount) {
            g_Game->gold().misc_debit(g_Game->gold().ival());
            g_Game->gold().misc_credit(amount);
            REQUIRE(g_Game->gold().ival() == amount);
        }

        sGirl* add_dungeon_girl() {
            /// a free girl; tests that need a slave make her one
            auto girl = g_Game->CreateRandomGirl(SpawnReason::MEETING, 20);
            girl->remove_status(STATUS_SLAVE);
            sGirl* ptr = girl.get();
            g_Game->dungeon().AddGirl(std::move(girl), DUNGEON_GIRLWHIM);
            return ptr;
        }

        sDungeonCust* add_customer() {
            g_Game->dungeon().AddCust(DUNGEON_CUSTNOPAY, 0, false);
            return g_Game->dungeon().GetCust(g_Game->dungeon().GetNumCusts() - 1);
        }

        std::shared_ptr<CapturingSink> sink;
        std::unique_ptr<IGame> previous;
        cBuilding* brothel = nullptr;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
//  Gangs
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("gang mission descriptions") {
    TestGame game;      // the number of gang members comes from the settings
    CHECK(gang_mission_short_name(MISS_GUARDING) == "Guarding");
    CHECK(gang_mission_short_name(MISS_SERVICE) == "Serving the Community");
    CHECK(gang_mission_short_name(-5) == "Error: Unknown");
    CHECK(gang_mission_description(MISS_CATACOMBS) == "Your men will explore the catacombs for treasure.");
    CHECK(gang_mission_description(MISS_RECRUIT).find(std::to_string(sGang::max_members())) != std::string::npos);
    CHECK(gang_mission_description(99) == "Error: unexpected mission ID: 99");
}

TEST_CASE("gang management") {
    TestGame game;
    auto& gangs = g_Game->gang_manager();

    SUBCASE("weapon upgrades are paid for") {
        sGang gang;
        gang.set_weapon_level(1);
        int cost = cGangManager::WeaponUpgradeCost(gang);
        CHECK(cost == g_Game->tariff().goon_weapon_upgrade(1));
        game.set_gold(cost + 10);
        CHECK(gangs.UpgradeWeapons(gang));
        CHECK(gang.weapon_level() == 2);
        CHECK(g_Game->gold().ival() == 10);
    }

    SUBCASE("weapons are not upgraded without enough gold") {
        sGang gang;
        int cost = cGangManager::WeaponUpgradeCost(gang);
        REQUIRE(cost > 0);
        game.set_gold(cost - 1);
        CHECK_FALSE(gangs.UpgradeWeapons(gang));
        CHECK(gang.weapon_level() == 0);
        CHECK(g_Game->gold().ival() == cost - 1);
    }

    SUBCASE("weapons at the maximum level cost nothing and are not upgraded") {
        sGang gang;
        gang.set_weapon_level(sGang::MAX_WEAPON_LEVEL);
        CHECK(cGangManager::WeaponUpgradeCost(gang) == 0);
        game.set_gold(1'000'000);
        CHECK_FALSE(gangs.UpgradeWeapons(gang));
        CHECK(gang.weapon_level() == sGang::MAX_WEAPON_LEVEL);
        // this used to charge the player for the upgrade anyway
        CHECK(g_Game->gold().ival() == 1'000'000);
    }

    SUBCASE("changing the mission ends auto-recruiting") {
        sGang gang;
        gang.m_MissionID = MISS_RECRUIT;
        gang.m_AutoRecruit = true;
        gang.m_LastMissID = MISS_GUARDING;
        gangs.SetMission(gang, MISS_SABOTAGE);
        CHECK(gang.m_MissionID == MISS_SABOTAGE);
        CHECK_FALSE(gang.m_AutoRecruit);
        CHECK(gang.m_LastMissID == -1);
    }

    SUBCASE("setting the same mission changes nothing") {
        sGang gang;
        gang.m_MissionID = MISS_RECRUIT;
        gang.m_AutoRecruit = true;
        gang.m_LastMissID = MISS_GUARDING;
        gangs.SetMission(gang, MISS_RECRUIT);
        CHECK(gang.m_AutoRecruit);
        CHECK(gang.m_LastMissID == MISS_GUARDING);
    }

    SUBCASE("a new game looks for girls, items and beasts in the catacombs") {
        cGangManager fresh;
        CHECK(fresh.Gang_Gets_Girls() == 33);
        CHECK(fresh.Gang_Gets_Items() == 34);
        CHECK(fresh.Gang_Gets_Beast() == 33);
    }

    SUBCASE("saving and loading keeps the loot shares, and broken ones become the default") {
        gangs.SetLootShares(0, 0);    // beasts only is a valid choice
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        auto& saved = gangs.SaveGangsXML(*root);
        cGangManager loaded;
        REQUIRE(loaded.LoadGangsXML(&saved));
        CHECK(loaded.Gang_Gets_Girls() == 0);
        CHECK(loaded.Gang_Gets_Items() == 0);
        CHECK(loaded.Gang_Gets_Beast() == 100);
        saved.SetAttribute("Gang_Gets_Beast", 0);
        REQUIRE(loaded.LoadGangsXML(&saved));
        CHECK(loaded.Gang_Gets_Girls() == 33);
        CHECK(loaded.Gang_Gets_Items() == 34);
        CHECK(loaded.Gang_Gets_Beast() == 33);
    }

    SUBCASE("loot shares always add up to 100") {
        gangs.SetLootShares(30, 50);
        CHECK(gangs.Gang_Gets_Girls() == 30);
        CHECK(gangs.Gang_Gets_Items() == 50);
        CHECK(gangs.Gang_Gets_Beast() == 20);
        gangs.SetLootShares(80, 50);
        CHECK(gangs.Gang_Gets_Girls() == 80);
        CHECK(gangs.Gang_Gets_Items() == 20);
        CHECK(gangs.Gang_Gets_Beast() == 0);
        gangs.SetLootShares(-10, 150);
        CHECK(gangs.Gang_Gets_Girls() == 0);
        CHECK(gangs.Gang_Gets_Items() == 100);
        CHECK(gangs.Gang_Gets_Beast() == 0);
    }

    SUBCASE("hiring several gangs at once") {
        while(gangs.GetNumGangs() > 0) gangs.FireGang(0);
        while(gangs.GetNumHireableGangs() < 4) gangs.AddNewGang();
        std::string second = gangs.GetHireableGangs()[1]->name();
        std::string fourth = gangs.GetHireableGangs()[3]->name();
        int hireable = gangs.GetNumHireableGangs();

        // the indices refer to the list before hiring, and the order in which they are given does not matter
        CHECK(gangs.HireGangs({3, 1}) == 2);
        REQUIRE(gangs.GetNumGangs() == 2);
        CHECK(gangs.GetGang(0)->name() == second);
        CHECK(gangs.GetGang(1)->name() == fourth);
        CHECK(gangs.GetNumHireableGangs() == hireable - 2);
    }

    SUBCASE("hiring stops at the maximum number of gangs") {
        while(gangs.GetNumGangs() > 0) gangs.FireGang(0);
        int max = gangs.GetMaxNumGangs();
        while(gangs.GetNumHireableGangs() < max + 2) gangs.AddNewGang();
        std::vector<int> all;
        for(int i = 0; i < gangs.GetNumHireableGangs(); ++i) all.push_back(i);
        CHECK(gangs.HireGangs(all) == max);
        CHECK(gangs.GetNumGangs() == max);
        CHECK(gangs.HireGangs({0}) == 0);
    }

    SUBCASE("weekly cost of all missions") {
        while(gangs.GetNumGangs() > 0) gangs.FireGang(0);
        CHECK(gangs.WeeklyMissionCost() == 0);
        while(gangs.GetNumHireableGangs() < 2) gangs.AddNewGang();
        gangs.HireGangs({0, 1});
        gangs.SetMission(*gangs.GetGang(0), MISS_GUARDING);
        gangs.SetMission(*gangs.GetGang(1), MISS_GRANDTHEFT);
        CHECK(gangs.WeeklyMissionCost() == g_Game->tariff().goon_mission_cost(MISS_GUARDING) +
                                            g_Game->tariff().goon_mission_cost(MISS_GRANDTHEFT));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Dungeon
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("selecting dungeon rows") {
    TestGame game;
    sGirl* g0 = game.add_dungeon_girl();
    sGirl* g1 = game.add_dungeon_girl();
    sDungeonCust* c0 = game.add_customer();
    sDungeonCust* c1 = game.add_customer();

    // girls come first, then customers; invalid and duplicate rows are ignored
    auto sel = dungeon::select(g_Game->dungeon(), {3, 0, -1, 7, 2, 0});
    REQUIRE(sel.Girls.size() == 1);
    CHECK(sel.Girls[0] == g0);
    REQUIRE(sel.Customers.size() == 2);
    CHECK(sel.Customers[0] == c0);
    CHECK(sel.Customers[1] == c1);
    CHECK(dungeon::select(g_Game->dungeon(), {1}).Girls[0] == g1);
    CHECK(dungeon::select(g_Game->dungeon(), {}).empty());
}

TEST_CASE("dungeon actions") {
    TestGame game;
    auto& dungeon = g_Game->dungeon();

    SUBCASE("selling customers into slavery removes exactly the selected ones") {
        game.add_dungeon_girl();
        sDungeonCust* c0 = game.add_customer();
        sDungeonCust* c1 = game.add_customer();
        sDungeonCust* c2 = game.add_customer();
        c0->m_Weeks = 10; c1->m_Weeks = 11; c2->m_Weeks = 12;
        game.set_gold(0);

        // rows: 0 = girl, 1..3 = customers
        dungeon::enslave(dungeon, dungeon::select(dungeon, {1, 3}));
        REQUIRE(dungeon.GetNumCusts() == 1);
        CHECK(dungeon.GetCust(0)->m_Weeks == 11);
        long gold = g_Game->gold().ival();
        CHECK(gold >= 2 * 63);
        CHECK(gold <= 2 * 262);
        CHECK(game.sink->messages.size() == 2);
    }

    SUBCASE("enslaving skips slaves and dead girls") {
        sGirl* slave = game.add_dungeon_girl();
        cGirls::SetSlaveStats(*slave);
        sGirl* dead = game.add_dungeon_girl();
        dead->health(-1000);
        REQUIRE(dead->is_dead());

        dungeon::enslave(dungeon, dungeon::select(dungeon, {0, 1}));
        CHECK(dungeon.GetNumGirls() == 2);
        CHECK_FALSE(dead->is_slave());
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0] == "There's not much point in using a slave tattoo on a dead body.");
    }

    SUBCASE("an enslaved girl is either a slave afterwards or ran away") {
        sGirl* girl = game.add_dungeon_girl();
        REQUIRE_FALSE(girl->is_slave());
        dungeon::enslave(dungeon, dungeon::select(dungeon, {0}));
        if(dungeon.GetNumGirls() == 1) {
            CHECK(girl->is_slave());
        } else {
            CHECK(girl->m_RunAway == 6);
        }
    }

    SUBCASE("selling slaves") {
        sGirl* free_girl = game.add_dungeon_girl();
        sGirl* slave1 = game.add_dungeon_girl();
        sGirl* slave2 = game.add_dungeon_girl();
        cGirls::SetSlaveStats(*slave1);
        cGirls::SetSlaveStats(*slave2);
        game.add_customer();
        game.set_gold(0);

        int paid = dungeon::sell_slaves(dungeon, dungeon::select(dungeon, {0, 1, 2, 3}));
        CHECK(paid > 0);
        CHECK(g_Game->gold().ival() == paid);
        REQUIRE(dungeon.GetNumGirls() == 1);
        CHECK(dungeon.GetGirl(0)->m_Girl.get() == free_girl);
        CHECK(dungeon.GetNumCusts() == 1);
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0].find("You sold 2 slaves:") == 0);
        CHECK(game.sink->messages[0].find("For a total of " + std::to_string(paid) + " gold.") != std::string::npos);
    }

    SUBCASE("selling no slaves does nothing") {
        game.add_dungeon_girl();
        game.set_gold(0);
        CHECK(dungeon::sell_slaves(dungeon, dungeon::select(dungeon, {0})) == 0);
        CHECK(dungeon.GetNumGirls() == 1);
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("feeding") {
        game.add_dungeon_girl();
        sDungeonCust* cust = game.add_customer();
        cust->m_Feeding = true;
        dungeon::set_feeding(dungeon, dungeon::select(dungeon, {0, 1}), false);
        CHECK_FALSE(dungeon.GetGirl(0)->m_Feeding);
        CHECK_FALSE(cust->m_Feeding);
        dungeon::set_feeding(dungeon, dungeon::select(dungeon, {0}), true);
        CHECK(dungeon.GetGirl(0)->m_Feeding);
        CHECK_FALSE(cust->m_Feeding);
    }

    SUBCASE("torturing customers") {
        sDungeonCust* cust = game.add_customer();
        cust->m_Health = 40;
        auto sel = dungeon::select(dungeon, {0});
        CHECK(dungeon::can_torture(sel));

        dungeon::torture(dungeon, sel);
        CHECK(cust->m_Tort);
        CHECK(cust->m_Health == 34);
        CHECK_FALSE(dungeon::can_torture(sel));
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0].find("Customer: Screams fill the dungeon until") == 0);

        // only once per week
        dungeon::torture(dungeon, sel);
        CHECK(cust->m_Health == 34);
        REQUIRE(game.sink->messages.size() == 2);
        CHECK(game.sink->messages[1] == "Customer: You may only torture someone once per week.");
    }

    SUBCASE("torturing a customer to death") {
        sDungeonCust* cust = game.add_customer();
        cust->m_Health = 5;
        CHECK(dungeon::torture_customer(*cust));
        CHECK(cust->m_Health == 0);
        CHECK(game.sink->contains("They are dead."));
    }

    SUBCASE("torture is possible if anyone selected has not been tortured yet") {
        sGirl* girl = game.add_dungeon_girl();
        sDungeonCust* cust = game.add_customer();
        girl->m_Tort = true;
        cust->m_Tort = true;
        CHECK_FALSE(dungeon::can_torture(dungeon::select(dungeon, {0, 1})));
        cust->m_Tort = false;
        CHECK(dungeon::can_torture(dungeon::select(dungeon, {0, 1})));
        CHECK_FALSE(dungeon::can_torture(dungeon::select(dungeon, {0})));
        CHECK_FALSE(dungeon::can_torture(dungeon::select(dungeon, {})));
    }

    SUBCASE("torturing a girl marks her as tortured") {
        sGirl* girl = game.add_dungeon_girl();
        dungeon::torture(dungeon, dungeon::select(dungeon, {0}));
        CHECK(girl->m_Tort);
        CHECK_FALSE(game.sink->messages.empty());
    }

    SUBCASE("releasing girls and customers") {
        sGirl* g0 = game.add_dungeon_girl();
        sGirl* g1 = game.add_dungeon_girl();
        game.add_customer();
        int released = dungeon::release(dungeon, dungeon::select(dungeon, {0, 1, 2}), *game.brothel);
        CHECK(released == 2);
        CHECK(dungeon.GetNumGirls() == 0);
        CHECK(dungeon.GetNumCusts() == 0);
        CHECK(game.brothel->num_girls() == 2);
        CHECK(g0->m_Building == game.brothel);
        CHECK(g1->m_Building == game.brothel);
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("releasing stops when the building is full") {
        game.add_dungeon_girl();
        game.add_dungeon_girl();
        sGirl* last = game.add_dungeon_girl();
        game.brothel->m_NumRooms = 1;
        int released = dungeon::release(dungeon, dungeon::select(dungeon, {0, 1, 2}), *game.brothel);
        CHECK(released == 1);
        CHECK(dungeon.GetNumGirls() == 2);
        // as before, the girls further down the list are released first
        CHECK(last->m_Building == game.brothel);
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0].find("The current building has no more room.") == 0);
    }
}
