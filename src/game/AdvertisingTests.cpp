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


// Advertising: a brothel gets richer guests, a casino more of them, the setup shows what it brought, and it is paid.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <memory>
#include <tinyxml2.h>
#include "Establishment.h"
#include "cGold.h"
#include "cRng.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cCustomers.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace {
    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        girl->set_status(STATUS_SLAVE);
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), 90);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_BEAUTY,
                           STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    cBuilding& add_building(BuildingType type) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", type});
    }

    int rich_of(cBuilding& building, int number) {
        int rich = 0;
        for (int i = 0; i < number; ++i) rich += g_Game->GetCustomer(building).m_Class == 1;
        return rich;
    }
}

TEST_CASE("Advertising: the first gold does the most") {
    using namespace establishment;
    CHECK(advertising_shift(0) == 0);
    CHECK(advertising_shift(100) == 5);
    CHECK(advertising_shift(300) == 10);
    CHECK(advertising_shift(2000) == 17);
    int poor = 50, middle = 40, rich = 10;
    more_rich(17, poor, middle, rich);
    CHECK(poor == 33);
    CHECK(middle == 40);
    CHECK(rich == 27);
    poor = 5, middle = 55, rich = 40;
    more_rich(17, poor, middle, rich);
    CHECK(poor == 0);
    CHECK(middle == 43);
    CHECK(rich == 57);
}

TEST_CASE("Advertising: a brothel gets richer guests") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    brothel.m_AdvertisingBudget = 0;
    const int before = rich_of(brothel, 4000);
    brothel.m_AdvertisingBudget = 2000;
    CHECK(rich_of(brothel, 4000) > before + 400);
}

TEST_CASE("Advertising: the week shows what it brought, and a save keeps it") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    for (int i = 0; i < 4; ++i) add_worker(brothel, JOB_WHOREBROTHEL);
    brothel.m_AdvertisingBudget = 2000;
    g_Game->gold().misc_credit(20000);
    g_Game->NextWeek();
    CHECK(brothel.m_AdvertisingGuests > 0);
    CHECK(brothel.m_AdvertisingGuests <= brothel.m_ServedByClass[0]);
    const auto text = establishment::advertising_result(brothel);
    CHECK(text.find("thanks to the advertising") != std::string::npos);
    CHECK(text.find("left without a girl") != std::string::npos);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Brothel");
    doc.InsertEndChild(root);
    brothel.save_xml(*root);
    auto& loaded = add_building(BuildingType::BROTHEL);
    loaded.load_xml(*root);
    CHECK(establishment::advertising_result(loaded) == text);
}

TEST_CASE("Advertising: a casino gets more guests, the other buildings none") {
    test_game::sHeadlessGame game;
    auto& casino = add_building(BuildingType::CASINO);
    for (int i = 0; i < 3; ++i) add_worker(casino, JOB_DEALER);
    casino.m_AdvertisingBudget = 1000;
    g_Game->NextWeek();
    CHECK(casino.m_AdvertisingGuests >= 60);
    CHECK(casino.m_AdvertisingGuests < casino.m_TotalCustomers);
    auto& farm = add_building(BuildingType::FARM);
    CHECK_FALSE(establishment::can_advertise(farm));
    CHECK(establishment::advertising_shift(farm) == 0);
}

TEST_CASE("Costs: the player pays the advertising and the empty rooms") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(50000);
    game.brothel->m_AdvertisingBudget = 1500;
    const double upkeep_free = game.brothel->m_Finance.total_upkeep();
    CHECK(upkeep_free == 0);
    const int before = g_Game->gold().ival();
    g_Game->NextWeek();
    CHECK(game.brothel->m_Finance.total_upkeep() >= 1500);
    CHECK(g_Game->gold().ival() <= before - game.brothel->m_Finance.total_upkeep());
}

TEST_CASE("Advertising: the girl who advertises is paid once") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(50000);
    auto girl = add_worker(*game.brothel, JOB_ADVERTISING);
    girl->remove_status(STATUS_SLAVE);
    g_Game->NextWeek();
    CHECK(girl->m_Money > 0);
    CHECK(g_Game->gold().total_upkeep() == 0);
}
