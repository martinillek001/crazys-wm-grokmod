/*
 * What Martin decided on 22 December after the review: a limit of guests in each district, the court's fine with a
 * limit and a price for giving up a girl, and a slave market that always has a girl for a beginner. And what the
 * things made in a building are worth.
 */

#include "doctest.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include "HeadlessTestGame.h"
#include "cGame.h"
#include "cRng.h"
#include "Constants.h"
#include "Districts.h"
#include "Establishment.h"
#include "Factions.h"
#include "Law.h"
#include "Moneylender.h"
#include "TownLots.h"
#include "cTariff.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace {
    std::shared_ptr<sGirl> add_whore(cBuilding& brothel, JOBS job = JOB_WHOREBROTHEL) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_slave();
        for (STATS stat : {STAT_HEALTH, STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION, STAT_OBEDIENCE, STAT_HAPPINESS}) {
            girl->set_stat(stat, 100);
        }
        brothel.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    int served(const cBuilding& brothel) {
        return brothel.m_ServedByClass[0] + brothel.m_ServedByClass[1] + brothel.m_ServedByClass[2];
    }

    bool says(cBuilding& building, const std::string& text) {
        auto& events = building.m_Events;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }
}

TEST_CASE("guests: a district has only so many for the player's brothels") {
    g_Dice.seed(41);
    test_game::sHeadlessGame game;
    auto& customers = g_Game->customers();
    const int limit = districts::guests_limit(districts::home_of(game.brothel->lot()));
    REQUIRE(limit > 0);

    // a few girls do not feel it
    for (int i = 0; i < 4; ++i) add_whore(*game.brothel);
    customers.GenerateCustomers(*game.brothel, true);
    CHECK(customers.GetNumCustomers() > 4);
    CHECK(customers.GetNumCustomers() < limit);
    CHECK(game.brothel->m_GuestsMissing[1] == 0);

    // forty do
    game.brothel->m_NumRooms = 60;
    for (int i = 0; i < 36; ++i) add_whore(*game.brothel);
    customers.GenerateCustomers(*game.brothel, false);
    CHECK(customers.GetNumCustomers() == limit);
    CHECK(game.brothel->m_GuestsMissing[0] > 0);

    // a second brothel in the same district gets what the first left, one in another district has guests of its own
    auto& second = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    add_whore(second);
    second.set_lot(game.brothel->lot());
    customers.GenerateCustomers(second, false);
    CHECK(customers.GetNumCustomers() == 0);
    second.set_lot("brothel_4");
    REQUIRE(districts::home_of("brothel_4") != districts::home_of(game.brothel->lot()));
    customers.GenerateCustomers(second, false);
    CHECK(customers.GetNumCustomers() > 0);
}

TEST_CASE("guests: the girls of a brothel share them, and the player is told") {
    g_Dice.seed(42);
    test_game::sHeadlessGame game;
    game.brothel->m_NumRooms = 60;
    for (int i = 0; i < 40; ++i) add_whore(*game.brothel);
    const int limit = districts::guests_limit(districts::home_of(game.brothel->lot()));
    g_Game->NextWeek();
    CHECK(served(*game.brothel) > limit);           // the day and the night
    CHECK(served(*game.brothel) <= 2 * limit);
    CHECK(says(*game.brothel, "you need a brothel in another district"));
}

TEST_CASE("guests: the streets of a district have a limit of their own") {
    test_game::sHeadlessGame game;
    auto& customers = g_Game->customers();
    const auto rose = districts::EDistrict::ROSE_STREET;
    const int limit = districts::street_guests_limit(rose);
    CHECK(customers.take_street_customers(rose, true, 5) == 5);
    CHECK(customers.take_street_customers(rose, true, limit) == limit - 5);
    CHECK(customers.take_street_customers(rose, true, 3) == 0);
    CHECK(customers.take_street_customers(rose, false, 3) == 3);
    CHECK(customers.take_street_customers(districts::EDistrict::HARBOUR, true, 3) == 3);
}

TEST_CASE("court: the fine has a limit, and the court takes a girl as well") {
    test_game::sHeadlessGame game;
    for (int i = 0; i < 8; ++i) g_Game->moneylender().week_end(0, 100000);
    CHECK(law::court_fine() == law::COURT_MAX_FINE);

    // without a slave there is only the fine
    g_Game->gold().misc_credit(100000);
    long gold = g_Game->gold().ival();
    CHECK(law::sentence(law::ACCEPT_SENTENCE).find("prison") == std::string::npos);
    CHECK(g_Game->gold().ival() == gold - law::COURT_MAX_FINE);

    add_whore(*game.brothel);
    REQUIRE(law::scapegoat());
    const int girls = game.brothel->num_girls();
    gold = g_Game->gold().ival();
    CHECK(law::sentence(law::ACCEPT_SENTENCE).find("goes to prison") != std::string::npos);
    CHECK(g_Game->gold().ival() == gold - law::COURT_MAX_FINE);
    CHECK(game.brothel->num_girls() == girls - 1);

    // a judge who takes the bribe takes no girl; one who does not takes her on top of everything else
    for (int i = 0; i < 20; ++i) {
        g_Game->gold().misc_credit(100000);
        add_whore(*game.brothel);
        const int before = game.brothel->num_girls();
        const bool saved = law::sentence(law::BRIBE_JUDGE).find("finds no evidence") != std::string::npos;
        CHECK(game.brothel->num_girls() == (saved ? before : before - 1));
    }
}

TEST_CASE("slave market: in the first four weeks a beginner always finds a girl worth her price") {
    for (unsigned seed = 1; seed <= 4; ++seed) {
        g_Dice.seed(seed);
        test_game::sHeadlessGame game;
        for (int week = 0; week < starter_market::WEEKS; ++week) {
            auto& market = g_Game->GetSlaveMarket();
            int suitable = 0;
            for (int i = 0; i < market.num(); ++i) suitable += starter_market::suits(*market.get_girl(i));
            CHECK(suitable > 0);
            g_Game->NextWeek();
        }
    }
}

TEST_CASE("crafting: a building says what the things made for the store cost and are worth") {
    g_Dice.seed(43);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(20000);
    auto& farm = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::FARM});
    auto girl = add_whore(farm, JOB_FARMER);
    for (SKILLS skill : {SKILL_FARMING, SKILL_COOKING, SKILL_CRAFTING, SKILL_SERVICE}) girl->set_skill_direct(skill, 90);
    bool made = false;
    for (int week = 0; week < 5 && !made; ++week) {
        g_Game->NextWeek();
        made = farm.m_CraftWorth > 0;
    }
    REQUIRE(made);
    CHECK(farm.m_CraftCost > 0);
    CHECK(farm.m_CraftCost < farm.m_CraftWorth);
    // the harvest counts too
    CHECK(says(farm, "would pay up to " + std::to_string(farm.store_worth()) + " gold for what they made."));
}

TEST_CASE("rooms: the class of a brothel limits them") {
    using namespace establishment;
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    g_Game->gold().misc_credit(200000);
    CHECK(class_data(EClass::DIVE).MaxRooms == 20);
    CHECK(class_data(EClass::TOWNHOUSE).MaxRooms == 40);
    CHECK(class_data(EClass::SALON).MaxRooms == 60);

    // a dive starts full, and says what the next class can have
    brothel.set_brothel_class(EClass::DIVE);
    brothel.m_NumRooms = 20;
    CHECK(max_rooms(brothel) == 20);
    CHECK(why_not_build_rooms(brothel).find("Townhouse can have 40") != std::string::npos);
    CHECK_FALSE(build_rooms(brothel));
    CHECK(brothel.m_NumRooms == 20);

    // a townhouse grows by five to forty; just below the limit it builds and pays for less
    brothel.set_brothel_class(EClass::TOWNHOUSE);
    const auto before = g_Game->gold().ival();
    CHECK(new_rooms_cost(brothel) == g_Game->tariff().add_room_cost(5));
    CHECK(build_rooms(brothel));
    CHECK(brothel.m_NumRooms == 25);
    CHECK(before - g_Game->gold().ival() == g_Game->tariff().add_room_cost(5));
    brothel.m_NumRooms = 38;
    CHECK(new_rooms_cost(brothel) == g_Game->tariff().add_room_cost(2));
    CHECK(build_rooms(brothel));
    CHECK(brothel.m_NumRooms == 40);
    CHECK_FALSE(build_rooms(brothel));

    // the rooms that stand stay when the class is lost
    CHECK(downgrade(brothel));
    CHECK(brothel.m_NumRooms == 40);
    CHECK(rooms_to_build(brothel) == 0);

    // every other building can have as many as a salon
    const cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
    REQUIRE(house);
    CHECK(max_rooms(*house) == 60);
}
