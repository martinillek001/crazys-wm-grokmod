/*
* Copyright 2009, 2010, The Pink Petal Development Team.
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

#include <memory>
#include <string>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "SlaveMarketPurchase.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/src/clinic/cClinic.h"
#include "buildings/cDungeon.h"
#include "cGold.h"
#include "cTariff.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"

extern std::unique_ptr<IGame> g_Game;

using namespace slave_market;

namespace {
    struct CapturingSink : public IMessageSink {
        std::vector<std::string> messages;
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override { }
    };

    /// A fresh, headless game with a brothel, a clinic and girls on the slave market.
    struct MarketGame {
        MarketGame() : sink(std::make_shared<CapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});

            auto& b = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            b.m_NumRooms = 20;
            b.set_name("Test Brothel");
            brothel = &b;
            auto& c = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
            c.m_NumRooms = 20;
            clinic = &c;

            // a new game already fills the market; make sure there are at least four girls
            while(g_Game->GetSlaveMarket().num() < 4) {
                g_Game->GetSlaveMarket().AddGirl(g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20));
            }
            market_size = static_cast<int>(g_Game->GetSlaveMarket().num());
        }
        int market_now() const { return static_cast<int>(g_Game->GetSlaveMarket().num()); }
        ~MarketGame() { g_Game = std::move(previous); }

        sGirl* market_girl(int i) { return g_Game->GetSlaveMarket().get_girl(i); }

        void set_gold(long amount) {
            g_Game->gold().misc_debit(g_Game->gold().ival());
            g_Game->gold().misc_credit(amount);
            REQUIRE(g_Game->gold().ival() == amount);
        }

        void set_disposition(int target) {
            // cPlayer::disposition(n) changes the disposition by a scaled amount, so step towards the target
            for(int i = 0; i < 1000 && g_Game->player().disposition() != target; ++i) {
                int diff = target - g_Game->player().disposition();
                g_Game->player().disposition(diff > 0 ? 1 : -1);
            }
            REQUIRE(g_Game->player().disposition() == target);
        }

        std::shared_ptr<CapturingSink> sink;
        std::unique_ptr<IGame> previous;
        cBuilding* brothel = nullptr;
        cBuilding* clinic = nullptr;
        int market_size = 0;    ///< number of girls on the market at the start
    };
}

TEST_CASE("disposition levels of the slave market") {
    CHECK(disposition_level(100) == eDisposition::BENEVOLENT);
    CHECK(disposition_level(80) == eDisposition::BENEVOLENT);
    CHECK(disposition_level(79) == eDisposition::NICE);
    CHECK(disposition_level(50) == eDisposition::NICE);
    CHECK(disposition_level(49) == eDisposition::PLEASANT);
    CHECK(disposition_level(10) == eDisposition::PLEASANT);
    CHECK(disposition_level(9) == eDisposition::NEUTRAL);
    CHECK(disposition_level(-10) == eDisposition::NEUTRAL);
    CHECK(disposition_level(-11) == eDisposition::NOT_NICE);
    CHECK(disposition_level(-50) == eDisposition::NOT_NICE);
    CHECK(disposition_level(-51) == eDisposition::MEAN);
    CHECK(disposition_level(-80) == eDisposition::MEAN);
    CHECK(disposition_level(-81) == eDisposition::EVIL);
    CHECK(disposition_level(-100) == eDisposition::EVIL);
}

TEST_CASE("buying girls at the slave market") {
    MarketGame game;
    cPurchase purchase;

    SUBCASE("destination texts") {
        CHECK(destination_text(nullptr) == "the Dungeon");
        CHECK(destination_text(game.brothel) == "your brothel: Test Brothel");
        CHECK(destination_text(game.clinic) == "the Clinic");
    }

    SUBCASE("a girl is paid for and sent to the brothel") {
        sGirl* girl = game.market_girl(0);
        int price = g_Game->tariff().slave_buy_price(*girl);
        game.set_gold(price + 100);

        auto result = purchase.buy({girl}, game.brothel);
        REQUIRE(result.success());
        CHECK(result.TotalCost == price);
        CHECK(g_Game->gold().ival() == 100);
        CHECK(game.market_now() == game.market_size - 1);
        CHECK(game.brothel->num_girls() == 1);
        REQUIRE(result.Girls.size() == 1);
        CHECK(result.Girls[0].get() == girl);
        CHECK(result.Message.find("You buy a girl,   " + girl->FullName() + "   and send her to your brothel: Test Brothel.") == 0);
        // the message is shown exactly once
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0] == result.Message);
    }

    SUBCASE("several girls are sent to the dungeon") {
        std::vector<sGirl*> girls = {game.market_girl(0), game.market_girl(1), game.market_girl(2)};
        int price = total_price(girls);
        game.set_gold(price);
        int dungeon_before = g_Game->dungeon().GetNumGirls();

        auto result = purchase.buy(girls, nullptr);
        REQUIRE(result.success());
        CHECK(g_Game->gold().ival() == 0);
        CHECK(g_Game->dungeon().GetNumGirls() == dungeon_before + 3);
        CHECK(game.market_now() == game.market_size - 3);
        CHECK(result.Message.find("You buy 3 girls and send them to the Dungeon.") == 0);
        for(auto& girl : result.Girls) {
            CHECK(girl->m_AccLevel == 0);
        }
    }

    SUBCASE("the clinic gives the girls a checkup") {
        sGirl* girl = game.market_girl(0);
        girl->health(-50);
        game.set_gold(total_price({girl}));
        auto result = purchase.buy({girl}, game.clinic);
        REQUIRE(result.success());
        CHECK(game.clinic->num_girls() == 1);
        CHECK(result.Message.find("brought to the Clinic") != std::string::npos);
        // the checkup heals her completely; the disposition effects afterwards can lower her health by at most 4
        CHECK(girl->health() >= 96);
    }

    SUBCASE("her log says what was paid, also if her worth changes on the way") {
        // on the way to the farm she always learns something
        auto& farm = g_Game->buildings().AddBuilding(BrothelCreationData{10, "Green Hill", BuildingType::FARM});
        sGirl* girl = game.market_girl(0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_skill(SKILL_FARMING, 0);
        girl->set_skill(SKILL_ANIMALHANDLING, 0);
        const int price = g_Game->tariff().slave_buy_price(*girl);
        game.set_gold(price);
        REQUIRE(purchase.buy({girl}, &farm).success());
        bool found = false;
        for (int i = 0; i < girl->GetEvents().GetNumEvents(); ++i) {
            found |= girl->GetEvents().GetMessage(i).GetMessage() == "Purchased from the Slave Market for " + std::to_string(price) + " gold.";
        }
        CHECK(found);
    }

    SUBCASE("nothing happens without enough gold") {
        std::vector<sGirl*> girls = {game.market_girl(0), game.market_girl(1)};
        int price = total_price(girls);
        REQUIRE(price > 0);
        game.set_gold(price - 1);

        auto result = purchase.buy(girls, game.brothel);
        CHECK(result.Error == ePurchaseError::NOT_ENOUGH_GOLD);
        CHECK(result.Girls.empty());
        CHECK(g_Game->gold().ival() == price - 1);
        CHECK(game.market_now() == game.market_size);
        CHECK(game.brothel->num_girls() == 0);
        CHECK(result.Message == "You don't have enough money to purchase these two girls.");
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0] == result.Message);
    }

    SUBCASE("nothing happens if the building is full") {
        game.set_gold(1'000'000);
        game.brothel->m_NumRooms = 0;
        auto result = purchase.buy({game.market_girl(0)}, game.brothel);
        CHECK(result.Error == ePurchaseError::NO_ROOM);
        CHECK(g_Game->gold().ival() == 1'000'000);
        CHECK(game.market_now() == game.market_size);
        CHECK(game.sink->messages.size() == 1);
    }

    SUBCASE("nothing happens if not all girls fit into the building") {
        game.set_gold(1'000'000);
        game.brothel->m_NumRooms = 1;
        auto result = purchase.buy({game.market_girl(0), game.market_girl(1)}, game.brothel);
        CHECK(result.Error == ePurchaseError::NOT_ENOUGH_ROOM);
        CHECK(g_Game->gold().ival() == 1'000'000);
        CHECK(game.market_now() == game.market_size);
        CHECK(game.brothel->num_girls() == 0);
    }

    SUBCASE("the dungeon has no room limit") {
        game.set_gold(1'000'000);
        std::vector<sGirl*> girls;
        for(int i = 0; i < 4; ++i) girls.push_back(game.market_girl(i));
        auto result = purchase.buy(girls, nullptr);
        CHECK(result.success());
        CHECK(game.market_now() == game.market_size - 4);
    }

    SUBCASE("buying nobody is an error") {
        auto result = purchase.buy({}, game.brothel);
        CHECK(result.Error == ePurchaseError::NO_GIRLS);
        CHECK(game.sink->messages.size() == 1);
    }

    SUBCASE("the dungeon text depends on the player's disposition") {
        game.set_gold(1'000'000);
        game.set_disposition(100);
        auto kind = purchase.buy({game.market_girl(0)}, nullptr);
        CHECK(kind.Message.find("I'm only sending you there until I find room for you somewhere better") != std::string::npos);
        game.set_disposition(-100);
        auto evil = purchase.buy({game.market_girl(0)}, nullptr);
        CHECK(evil.Message.find("where my dreams happen and your dreams become nightmares") != std::string::npos);
    }
}

TEST_CASE("a neutral player does not change the stats of girls sent to a building") {
    MarketGame game;
    game.set_disposition(0);
    sGirl* girl = game.market_girl(0);
    int happiness = girl->happiness();
    int obedience = girl->obedience();
    affect_girl_by_disposition(*girl, 0);
    CHECK(girl->happiness() == happiness);
    CHECK(girl->obedience() == obedience);
}
