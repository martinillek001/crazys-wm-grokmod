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

    SUBCASE("an unhappy girl") {
        auto girl = add_girl(house, applicants::CONTENT_HAPPINESS - 1);
        CHECK(applicants::why_not(house) == "1 of 5 girls are not content");
        girl->set_stat(STAT_HAPPINESS, applicants::CONTENT_HAPPINESS);
        CHECK(applicants::why_not(house) == "");
    }
    SUBCASE("one unhappy girl in ten does not matter") {
        content_house(house, 5);
        add_girl(house, 10);
        CHECK(applicants::why_not(house) == "");
    }
    SUBCASE("a slave") {
        add_girl(house, 100, 9, true);
        CHECK(applicants::why_not(house) == "slaves work here");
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

TEST_CASE("every second week, half of the times, three women come to a good house") {
    test_game::sHeadlessGame game;
    content_house(*game.brothel);
    g_Dice.seed(5);
    int came = 0, odd = 0;
    const int weeks = 2000;
    for (int i = 0; i < weeks; ++i) {
        g_Game->applicants().week_end();
        const auto count = g_Game->applicants().girls().size();
        if (count > 0) {
            CHECK(count == applicants::COUNT);
            ++came;
            if (g_Game->get_weeks_played() % 2 != 0) ++odd;
            scripting::cHeadlessPick pick("Take none of them on");
            scripting::answer_headless_dialogs();
            CHECK(g_Game->applicants().girls().empty());
        }
        g_Game->advance_date();
    }
    CHECK(odd == 0);
    CHECK(came > 440);
    CHECK(came < 560);
    CHECK(game.brothel->num_girls() == 4);
}

TEST_CASE("the player takes one of the women on") {
    test_game::sHeadlessGame game;
    content_house(*game.brothel);
    REQUIRE(g_Game->applicants().come_to(*game.brothel));
    REQUIRE(g_Game->applicants().girls().size() == 3);
    CHECK(g_Game->applicants().building() == game.brothel);
    auto first = g_Game->applicants().girls()[0];
    CHECK(g_Game->applicants().label(0).find(first->FullName()) == 0);
    CHECK(g_Game->applicants().details(0).find("Best at: ") != std::string::npos);
    CHECK(g_Game->applicants().label(3) == "");
    // without a window, the first options are picked: the first woman, "Take her on"
    scripting::answer_headless_dialogs();
    CHECK(game.brothel->num_girls() == 5);
    CHECK(first->m_Building == game.brothel);
    CHECK_FALSE(first->is_slave());
    CHECK(first->m_AccLevel == 4);
    CHECK(g_Game->applicants().girls().empty());
    CHECK(game.sink->errors.empty());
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
