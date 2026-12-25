/*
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

// The study of 25 December, decision 6: the price of a rival's house counts its girls. The girls who stay with a house
// the player buys cost half their market price, on top of the house. Before, they came with it for nothing.

#include <algorithm>
#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cRival.h"
#include "cRng.h"
#include "cGold.h"
#include "cGangs.h"
#include "cTariff.h"
#include "Takeover.h"
#include "Establishment.h"
#include "scripting.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"

extern cRng g_Dice;

using establishment::EClass;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    long market(sGirl& girl) { return std::max(1, g_Game->tariff().slave_buy_price(girl)); }

    /// The market price of the girls of the rival who stay when its house is sold.
    long staying_market(cRival& rival) {
        long sum = 0;
        rival.m_Girls.apply([&sum](sGirl& girl) { if (takeover::stays(girl)) sum += market(girl); });
        return sum;
    }

    /// A townhouse in trouble with 12 girls who are content, the first four of them slaves.
    cRival& house_for_sale() {
        cRival& rival = rivals().CreateRival(EClass::TOWNHOUSE, "brothel_3", 100, 0, 12, 10);
        REQUIRE(rival.num_girls() == 12);
        for (int i = 0; i < 12; ++i) {
            sGirl* girl = rival.m_Girls.get_girl(i);
            if (i < 4) girl->set_slave();
            else girl->remove_status(STATUS_SLAVE);
            girl->set_stat(STAT_HAPPINESS, 60);
        }
        rival.m_InTrouble = true;
        return rival;
    }

    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.m_Stats[STAT_HEALTH] = 100;
        return gang;
    }
}

TEST_CASE("rival house: the price is the house and half the market price of the girls who stay") {
    g_Dice.seed(41u);
    test_game::sHeadlessGame game;
    cRival& rival = house_for_sale();
    CHECK(takeover::GIRLS_PRICE_PERCENT == 50);
    REQUIRE(takeover::girls_bought(rival) == 12);
    const long house = takeover::house_price(rival);
    CHECK(house == takeover::brothel_value(rival) / 2);
    const long girls = staying_market(rival);
    REQUIRE(girls > 0);
    CHECK(takeover::girls_price(rival) == girls / 2);
    CHECK(takeover::buyout_price(rival) == house + girls / 2);
    CHECK(takeover::price_parts(rival) == std::to_string(house) + " for the house and " + std::to_string(girls / 2) +
                                          " for its 12 girls who stay, half their market price");

    SUBCASE("a free girl who would leave is not paid for") {
        sGirl* unhappy = rival.m_Girls.get_girl(7);
        REQUIRE_FALSE(unhappy->is_slave());
        unhappy->set_stat(STAT_HAPPINESS, takeover::STAY_HAPPINESS - 1);
        CHECK(takeover::girls_bought(rival) == 11);
        CHECK(takeover::girls_price(rival) == (girls - market(*unhappy)) / 2);
        CHECK(takeover::buyout_price(rival) < house + girls / 2);
        CHECK(takeover::price_parts(rival).find(" for its 11 girls who stay, half their market price") != std::string::npos);
    }
    SUBCASE("a slave belongs to the house and is paid for, however she feels") {
        sGirl* slave = rival.m_Girls.get_girl(0);
        REQUIRE(slave->is_slave());
        slave->set_stat(STAT_HAPPINESS, 5);
        CHECK(takeover::girls_bought(rival) == 12);
        CHECK(takeover::girls_price(rival) == staying_market(rival) / 2);
        CHECK(takeover::buyout_price(rival) == house + staying_market(rival) / 2);
    }
    SUBCASE("a better girl makes the house dearer") {
        const long before = takeover::buyout_price(rival);
        sGirl* girl = rival.m_Girls.get_girl(5);
        takeover::train_for_class(*girl, 5);          // to grade A
        CHECK(takeover::buyout_price(rival) > before);
        CHECK(takeover::house_price(rival) == house);
    }
    SUBCASE("a house with one girl, and with none") {
        while (rival.num_girls() > 1) rival.m_Girls.TakeGirl(rival.num_girls() - 1);
        sGirl* last = rival.m_Girls.get_girl(0);
        CHECK(takeover::buyout_price(rival) == house + market(*last) / 2);
        CHECK(takeover::price_parts(rival) == std::to_string(house) + " for the house and " +
                                              std::to_string(market(*last) / 2) +
                                              " for its one girl who stays, half her market price");
        rival.m_Girls.TakeGirl(0);
        CHECK(takeover::girls_price(rival) == 0);
        CHECK(takeover::buyout_price(rival) == house);
        CHECK(takeover::price_parts(rival) == std::to_string(house) + " for the house; none of its girls would stay");
    }
    SUBCASE("he needs the gold for the house and for the girls") {
        const long price = takeover::buyout_price(rival);
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit((double)house);
        CHECK(takeover::why_not_buy(rival) == "You need " + std::to_string(price - house) + " more gold.");
        g_Game->gold().misc_credit((double)(price - house));
        CHECK(takeover::why_not_buy(rival).empty());
    }
    SUBCASE("he pays it, the girls stay, and the report says what the price was made of") {
        const long price = takeover::buyout_price(rival);
        const std::string parts = takeover::price_parts(rival);
        const std::string name = rival.m_BrothelName;
        const std::string owner = rival.m_Name;
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit((double)price);
        REQUIRE(takeover::why_not_buy(rival).empty());
        cBuilding& bought = takeover::buy(rival);
        CHECK(g_Game->gold().ival() == 0);
        CHECK(bought.num_girls() == 12);
        CHECK(rivals().GetNumRivals() == 0);
        CHECK(game.sink->has_message_containing("You bought " + name + " from " + owner + " for " +
                                                std::to_string(price) + " gold (" + parts + "), and " + owner +
                                                " has left the city."));
        CHECK_FALSE(game.sink->has_message_containing("whom you courted"));
    }
}

TEST_CASE("rival house: the news of a rival in trouble says what the price is made of") {
    g_Dice.seed(3u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", -500, 4, 10, 0);
    g_Game->NextWeek();
    scripting::answer_headless_dialogs();
    REQUIRE(rivals().rival_on("brothel_2") == &rival);
    REQUIRE(rival.m_InTrouble);
    std::string news;
    const auto& events = rivals().GetEvents();
    for (int e = 0; e < events.GetNumEvents(); ++e) {
        const std::string text = events.GetMessage(e).GetMessage();
        if (text.find("cannot pay the gangs and the girls, and sells") != std::string::npos) news = text;
    }
    REQUIRE_FALSE(news.empty());
    CHECK(news.find(" gold: " + std::to_string(takeover::house_price(rival)) + " for the house") != std::string::npos);
    CHECK((news.find("who stay, half their market price. Click it on the town map") != std::string::npos ||
           news.find("who stays, half her market price. Click it on the town map") != std::string::npos ||
           news.find("none of its girls would stay. Click it on the town map") != std::string::npos));
}

TEST_CASE("rival house: a courtship of one of its girls ends with the house") {
    g_Dice.seed(41u);
    test_game::sHeadlessGame game;
    cRival& rival = house_for_sale();
    sGirl* girl = rival.m_Girls.get_girl(8);
    REQUIRE_FALSE(girl->is_slave());
    const std::string name = girl->FullName();
    rival.m_CourtGirl = girl->GetID();
    rival.m_CourtWeeks = 2;
    rival.m_CourtAsks = 900;
    rival.m_CourtPaid = 600;
    g_Game->gold().misc_credit(200000);

    SUBCASE("he buys the house and she is content there: she stays, and so do his gifts with her") {
        cBuilding& bought = takeover::buy(rival);
        CHECK(bought.num_girls() == 12);
        CHECK(game.sink->has_message_containing(" " + name + ", whom you courted, stays with the house, with your "
                                                "gifts of 600 gold."));
        // she came with the house, not for a promise
        sGirl* hers = bought.girls().find_by_id(girl->GetID());
        REQUIRE(hers);
        CHECK_FALSE(hers->house_promised());
    }
    SUBCASE("he buys the house and she is not content there: she leaves with the others") {
        girl->set_stat(STAT_HAPPINESS, 20);
        const long price = takeover::buyout_price(rival);
        const long gold = g_Game->gold().ival();
        cBuilding& bought = takeover::buy(rival);
        CHECK(bought.num_girls() == 11);
        // he did not pay for her
        CHECK(g_Game->gold().ival() == gold - price);
        CHECK(game.sink->has_message_containing(" " + name + ", whom you courted, left with the others, with your "
                                                "gifts of 600 gold."));
    }
    SUBCASE("before the first gift there is nothing to lose") {
        rival.m_CourtWeeks = 0;
        rival.m_CourtPaid = 0;
        takeover::buy(rival);
        CHECK(game.sink->has_message_containing(" " + name + ", whom you courted, stays with the house."));
    }
    SUBCASE("his gang storms the house: she runs with the other free girls") {
        sGang gang = strong_gang();
        std::string report;
        cBuilding& taken = takeover::take_by_force(rival, gang, report);
        CHECK(taken.num_girls() == 0);
        CHECK(report.find(" " + name + ", whom you courted, ran with the others, with your gifts of 600 gold.") !=
              std::string::npos);
    }
}
