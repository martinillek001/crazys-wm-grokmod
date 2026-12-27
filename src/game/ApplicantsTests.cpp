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

#include "doctest.h"
#include <algorithm>
#include "HeadlessTestGame.h"
#include "Applicants.h"
#include "Audience.h"
#include "CustomerDebts.h"
#include "IGame.h"
#include "Moneylender.h"
#include "TownEvents.h"
#include "cGold.h"
#include "cRng.h"
#include "cGirls.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "scripting/IScriptManager.h"

extern cRng g_Dice;

namespace {
    std::shared_ptr<sGirl> add_girl(cBuilding& building, int happiness = 90, int accommodation = 4, bool slave = false) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        building.add_girl(girl);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, happiness);
        girl->m_AccLevel = accommodation;
        if (slave) girl->set_status(STATUS_SLAVE);
        return girl;
    }

    void content_house(cBuilding& building, int girls = 4) {
        for (int i = 0; i < girls; ++i) add_girl(building);
    }
}

TEST_CASE("women ask for work only where they would want to work") {
    test_game::sHeadlessGame game;
    cBuilding& house = *game.brothel;
    CHECK(applicants::why_not(house) == "too few girls work here");
    content_house(house);
    CHECK(applicants::why_not(house) == "");

    SUBCASE("the happiness is an average") {
        auto girl = add_girl(house, 85);
        CHECK(applicants::why_not(house) == "the girls are not happy enough (89, not 90)");
        house.girls().get_girl(0)->set_stat(STAT_HAPPINESS, 95);
        CHECK(applicants::why_not(house) == "");
    }
    SUBCASE("slaves do not matter, only how they live") {
        add_girl(house, 90, 4, true);
        CHECK(applicants::why_not(house) == "");
        add_girl(house, 20, 4, true);
        CHECK(applicants::why_not(house) != "");
    }
    SUBCASE("poor rooms") {
        house.girls().apply([](sGirl& girl) { girl.m_AccLevel = 3; });
        CHECK(applicants::why_not(house) == "the girls live poorly (Adequate, not Comfortable)");
        CHECK_FALSE(g_Game->applicants().come_to(house));
    }
    SUBCASE("no free room") {
        house.m_NumRooms = 4;
        CHECK(applicants::why_not(house) == "no free room");
    }
}

TEST_CASE("every second week, half of the times, a woman comes to a good house") {
    test_game::sHeadlessGame game;
    content_house(*game.brothel);
    g_Dice.seed(5);
    int came = 0, odd = 0;
    const int weeks = 2000;
    for (int i = 0; i < weeks; ++i) {
        g_Game->applicants().week_end();
        if (g_Game->applicants().girl()) {
            ++came;
            if (g_Game->get_weeks_played() % 2 != 0) ++odd;
            scripting::cHeadlessPick pick("Send her away");
            g_Game->audiences().receive_all();
            CHECK_FALSE(g_Game->applicants().girl());
        }
        g_Game->advance_date();
    }
    CHECK(odd == 0);
    CHECK(came > 440);
    CHECK(came < 560);
    CHECK(game.brothel->num_girls() == 4);
}

TEST_CASE("the player takes the woman on") {
    test_game::sHeadlessGame game;
    content_house(*game.brothel);
    REQUIRE(g_Game->applicants().come_to(*game.brothel));
    CHECK(g_Game->applicants().building() == game.brothel);
    auto girl = g_Game->applicants().girl();
    REQUIRE(girl);
    CHECK(g_Game->applicants().text().find(girl->FullName()) == 0);
    CHECK(g_Game->applicants().text().find("Best at: ") != std::string::npos);
    // she waits in the player's house; without a window, the first option is picked: "Take her on"
    CHECK(game.brothel->num_girls() == 4);
    g_Game->audiences().receive_all();
    CHECK(game.brothel->num_girls() == 5);
    CHECK(girl->m_Building == game.brothel);
    CHECK_FALSE(girl->is_slave());
    CHECK(girl->m_AccLevel == 4);
    CHECK_FALSE(g_Game->applicants().girl());
    CHECK(game.sink->errors.empty());
}

TEST_CASE("a small note of a customer goes to the moneylender without a question, and never for nothing") {
    test_game::sHeadlessGame game;
    auto& book = g_Game->debt_book();
    auto overdue = [&](int amount) {
        sDebtor debtor;
        debtor.Who = "a porter";
        debtor.Amount = amount;
        debtor.Weeks = customer_debts::DUE_WEEKS;
        book.Debtors = {debtor};
        std::vector<std::string> report;
        for (int i = 0; i < 100; ++i) {     // until he does not pay by chance
            report = book.week_end();
            if (report.empty() || report[0].find("moneylender") != std::string::npos) break;
            book.Debtors = {debtor};
        }
        return report;
    };
    auto report = overdue(1);
    CHECK_FALSE(book.HasPending);
    REQUIRE(report.size() == 1);
    CHECK(report[0].find("for 1 gold") != std::string::npos);
    report = overdue(customer_debts::MIN_QUESTION);
    CHECK(book.HasPending);
    CHECK(report.empty());
}

TEST_CASE("the player is told for how many weeks the gold lasts") {
    test_game::sHeadlessGame game;
    auto& lender = g_Game->moneylender();
    auto& gold = g_Game->gold();
    gold.reset();
    gold.misc_credit(3000 - gold.ival());
    lender.note_change(-1000);
    CHECK(moneylender::runway() == -1);         // one week says little
    lender.note_change(-1000);
    CHECK(moneylender::runway() == 3);
    CHECK(moneylender::runway_text().find("about 3 more weeks") != std::string::npos);
    lender.note_change(3000);
    CHECK(moneylender::runway() == -1);         // it grows
    CHECK(moneylender::runway_text() == "");
    for (int i = 0; i < 4; ++i) lender.note_change(-100);
    CHECK(moneylender::runway() == 30);
    CHECK(moneylender::runway_text() == "");    // no hurry
}
