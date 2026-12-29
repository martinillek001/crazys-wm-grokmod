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

// The second stage of the changes to the buildings (December 2026): the demand of the town, the price of the beasts, the
// crowd of the arena, the doctor of the town, and the theatre as the road to the nobility.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <memory>
#include <tinyxml2.h>
#include "Factions.h"
#include "Gladiators.h"
#include "League.h"
#include "IGame.h"
#include "Produce.h"
#include "Theatre.h"
#include "TownDemand.h"
#include "Treatments.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "jobs/sGirlShiftData.h"

extern cRng g_Dice;

using namespace town_demand;

namespace {
    cBuilding& add_building(BuildingType type) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", type});
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job, int level = 80) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_INTELLIGENCE, STAT_CONSTITUTION,
                           STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    sInventoryItem thing(sInventoryItem::Type type, int cost) {
        sInventoryItem item;
        item.m_Type = type;
        item.m_Cost = cost;
        return item;
    }
}

TEST_CASE("town demand: 1,500 gold in full, the next 1,500 for half, the rest for a quarter") {
    CHECK(pays(0, 1000) == doctest::Approx(1000));
    CHECK(pays(0, 1500) == doctest::Approx(1500));
    CHECK(pays(0, 2500) == doctest::Approx(1500 + 500));
    CHECK(pays(0, 5000) == doctest::Approx(1500 + 750 + 500));
    CHECK(pays(1400, 200) == doctest::Approx(100 + 50));
    CHECK(pays(9000, 100) == doctest::Approx(25));
    CHECK(pays(0, -5) == doctest::Approx(0));
    // it does not matter in how many pieces it is sold
    cTownDemand town;
    double gold = 0;
    for (int i = 0; i < 50; ++i) gold += town.sell(FOOD, 100);
    CHECK(gold == doctest::Approx(pays(0, 5000)));
    CHECK(town.sold(FOOD) == doctest::Approx(5000));
    // each kind has a demand of its own
    CHECK(town.offer(DRINKS, 100) == doctest::Approx(100));
}

TEST_CASE("town demand: the materials of a thing are always paid, only the work falls") {
    test_game::sHeadlessGame game;
    const auto ring = thing(sInventoryItem::Ring, 1000);
    cTownDemand town;
    const double full = town.offer(ring);
    const int cost = materials(int(full));
    CHECK(full > 0);
    CHECK(cost > 0);
    CHECK(cost < full);
    double last = 0;
    for (int i = 0; i < 100; ++i) last = town.sell(ring);
    CHECK(last == doctest::Approx(cost + (full - cost) / 4));
    CHECK(town.sated(JEWELRY));
    // the other crafts are not touched by it
    CHECK_FALSE(town.sated(CLOTHES));
    CHECK(town.offer(thing(sInventoryItem::Dress, 1000)) == doctest::Approx(full));
    CHECK(kind_of(thing(sInventoryItem::Shoes, 1)) == SHOES);
    CHECK(kind_of(thing(sInventoryItem::Armor, 1)) == ARMS);
    CHECK(kind_of(thing(sInventoryItem::Food, 1)) == SUNDRIES);
    // a stack sells for the same as its pieces
    cTownDemand pieces, stack;
    double one_by_one = 0;
    for (int i = 0; i < 30; ++i) one_by_one += pieces.sell(ring);
    CHECK(stack.sell(ring, 30) == doctest::Approx(one_by_one));
}

TEST_CASE("town demand: a new week starts anew, and the demand is saved") {
    test_game::sHeadlessGame game;
    auto& town = g_Game->town_demand();
    town.sell(DRINKS, 2000);
    town.sell(BEASTS, 80);
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("TownDemand");
    town.save(*el);
    cTownDemand loaded;
    loaded.load(el);
    CHECK(loaded.sold(DRINKS) == doctest::Approx(2000));
    CHECK(loaded.sold(BEASTS) == doctest::Approx(80));
    // an older save has no such element
    loaded.load(nullptr);
    CHECK(loaded.sold(DRINKS) == doctest::Approx(0));

    g_Game->NextWeek();
    CHECK(town.sold(DRINKS) == doctest::Approx(0));
    CHECK(town.sold_last_week(DRINKS) == doctest::Approx(2000));
}

TEST_CASE("town demand: a farm that sold too much of one kind says so") {
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    CHECK(enough_text(farm).empty());
    g_Game->town_demand().sell(DRINKS, 2000);
    CHECK(enough_text(farm).find("only half for a part of these: drinks.") != std::string::npos);
    g_Game->town_demand().sell(FOOD, 4000);
    CHECK(enough_text(farm).find("only a quarter for a part of these: food.") != std::string::npos);
    // the workshop makes none of these
    CHECK(enough_text(add_building(BuildingType::WORKSHOP)).empty());
}

TEST_CASE("beasts: 80 gold each, and a marketer brings 60 to 100") {
    CHECK(produce::price(produce::BEASTS) == doctest::Approx(80));
    for (int level : {30, 95}) {
        CAPTURE(level);
        g_Dice.seed(4);
        test_game::sHeadlessGame game;
        auto& farm = add_building(BuildingType::FARM);
        auto marketer = add_worker(farm, JOB_MARKETER, level);
        g_Game->storage().add_to_beasts(10 - g_Game->storage().beasts());
        const int before = g_Game->storage().beasts();
        g_Game->NextWeek();
        const int sold = before - g_Game->storage().beasts();
        REQUIRE(sold > 0);
        // food and the like may be sold too, so only a floor for the whole
        const double worth = g_Game->town_demand().sold_last_week(BEASTS);
        CHECK(worth <= 80.0 * sold + 0.01);
        CHECK(worth > 0);
    }
}

TEST_CASE("arena: the crowd pays in full for four fights, half for four more and a quarter for the rest") {
    CHECK(sArena::share(0) == doctest::Approx(1));
    CHECK(sArena::share(3) == doctest::Approx(1));
    CHECK(sArena::share(4) == doctest::Approx(0.5));
    CHECK(sArena::share(7) == doctest::Approx(0.5));
    CHECK(sArena::share(8) == doctest::Approx(0.15));

    test_game::sHeadlessGame game;
    sArena arena;
    arena.business() = {arena::EClass::CITY, arena::STANDS | arena::INFIRMARY};      // as before the classes
    std::vector<std::shared_ptr<sGirl>> girls;
    std::vector<std::unique_ptr<sGirlShiftData>> shifts;
    for (int i = 0; i < 10; ++i) {
        girls.push_back(std::make_shared<sGirl>(false));
        girls.back()->set_stat(STAT_HEALTH, 100);
        girls.back()->m_Gladiator.Style = gladiators::ICE;        // the crowd of a city arena pays the usual for her
        shifts.push_back(std::make_unique<sGirlShiftData>(girls.back().get(), nullptr, JOB_FIGHTARENAGIRLS));
        // the best fights come last: the order of the girls does not matter
        arena.record_fight(*shifts.back(), 100, 100 + 100 * i, league::BRONZE);
    }
    girls[9]->set_stat(STAT_HEALTH, 0);
    REQUIRE(girls[9]->is_dead());
    arena.OnEndShift(true);
    CHECK(shifts[9]->Earnings == 0);        // she died in the ring
    CHECK(shifts[8]->Earnings == 900);
    CHECK(shifts[5]->Earnings == 600);
    CHECK(shifts[4]->Earnings == 250);
    CHECK(shifts[1]->Earnings == 100);
    CHECK(shifts[0]->Earnings == 15);
    CHECK(says(girls[0]->GetEvents(), "It was number 9 among the fights of the shift, and the crowd paid only 15 percent"));
    CHECK_FALSE(says(girls[8]->GetEvents(), "the crowd paid only"));
    CHECK(says(arena.m_Events, "There were 9 fights."));
}

TEST_CASE("clinic: the doctor of the town works for 200 gold a week when no girl is a doctor") {
    g_Dice.seed(3);
    test_game::sHeadlessGame game;
    auto& clinic = add_building(BuildingType::CLINIC);
    auto patient = add_worker(clinic, JOB_COSMETICSURGERY);
    patient->set_stat(STAT_BEAUTY, 20);
    auto tired = add_worker(*game.brothel, JOB_RESTING);
    CHECK_FALSE(clinic.has_doctor(false));

    SUBCASE("not hired: nobody operates") {
        g_Game->NextWeek();
        CHECK(patient->get_treatment_progress() == 0);
        CHECK_FALSE(says(clinic.m_Events, "The doctor of the town"));
    }
    SUBCASE("hired: she operates and looks after the worst off") {
        clinic.set_town_doctor(true);
        CHECK(clinic.has_doctor(false));
        tired->set_stat(STAT_HEALTH, 30);
        tired->set_stat(STAT_TIREDNESS, 60);
        g_Game->NextWeek();
        CHECK(patient->get_treatment_progress() > 0);
        CHECK(says(clinic.m_Events, "The doctor of the town worked in your clinic for 200 gold this week."));
        CHECK(says(clinic.m_Events, "The rounds of your clinic: it cared for"));
    }
    SUBCASE("a doctor of your own makes her unnecessary") {
        clinic.set_town_doctor(true);
        add_worker(clinic, JOB_DOCTOR);
        g_Game->NextWeek();
        CHECK_FALSE(says(clinic.m_Events, "The doctor of the town"));
    }
    SUBCASE("without the gold she does not come") {
        clinic.set_town_doctor(true);
        g_Game->gold().reset();
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->NextWeek();
        CHECK(patient->get_treatment_progress() == 0);
        CHECK(says(clinic.m_Events, "The doctor of the town did not come"));
    }
    SUBCASE("the choice is saved") {
        clinic.set_town_doctor(true);
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Building");
        clinic.save_xml(*el);
        sClinic loaded;
        loaded.load_xml(*el);
        CHECK(loaded.town_doctor());
    }
    SUBCASE("only a clinic can hire her") {
        game.brothel->set_town_doctor(true);
        CHECK_FALSE(game.brothel->town_doctor());
    }
}

TEST_CASE("theatre: the first fifty seats cost nothing, a bigger hall costs no fame") {
    using namespace theatre;
    CHECK(hall_upkeep(START_SEATS) == 0);
    CHECK(hall_upkeep(50) == 0);
    CHECK(hall_upkeep(70) == 20);
    // 250 spectators nearly fill 50 seats of 6 evenings, and count the same in a hall of 100
    CHECK(fame_fullness(250, 50 * EVENINGS) == doctest::Approx(250.0 / 300));
    CHECK(fame_fullness(250, 100 * EVENINGS) == doctest::Approx(250.0 / 300));
    CHECK(fame_fullness(400, 100 * EVENINGS) == doctest::Approx(1));
    CHECK(fame_fullness(90, START_SEATS * EVENINGS) == doctest::Approx(0.5));
}

TEST_CASE("theatre: a good cast wins the nobility, sex on the stage does not") {
    using namespace theatre;
    const auto& farce = genre(EGenre::FARCE);
    CHECK(nobility_tenths(2, false, farce) == 0);
    CHECK(nobility_tenths(3, false, farce) == 5);
    CHECK(nobility_tenths(4, false, farce) == 10);
    CHECK(nobility_tenths(5, false, farce) == 15);
    CHECK(nobility_tenths(6, false, farce) == 15);
    CHECK(nobility_tenths(4, true, farce) == 5);
    for (EGenre g : ALL_GENRES) {
        if (genre(g).Licence > 0) CHECK(nobility_tenths(6, false, genre(g)) == 0);
    }
}
