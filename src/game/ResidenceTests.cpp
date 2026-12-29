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


#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Audience.h"
#include "BuildingLinks.h"
#include "Establishment.h"
#include "Factions.h"
#include "Family.h"
#include "Feasts.h"
#include "Household.h"
#include "Produce.h"
#include "Residence.h"
#include "Stamina.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/house/cHouse.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "traits/ids.h"

// Stage 4 of the changes to the player's house (December 2026): the residence and its wings. The rules are in Residence.h.

extern cRng g_Dice;

namespace {
    using namespace residence;
    using audience::EGuest;
    using factions::EFaction;

    cBuilding& house() { return *g_Game->buildings().building_with_type(BuildingType::HOUSE); }
    audience::cAudiences& audiences() { return g_Game->audiences(); }
    feasts::cFeasts& the_feasts() { return *feasts::of(house()); }
    int standing(EFaction faction) { return g_Game->factions().standing(faction); }

    void set_gold(int gold) {
        g_Game->gold().reset();
        g_Game->gold().misc_credit(gold - g_Game->gold().ival());
    }

    void set_talks(int talks) { g_Game->AddTalkCount(talks - g_Game->GetTalkCount()); }

    void set_standing(EFaction faction, int points) { g_Game->factions().change(faction, points - standing(faction), "test"); }

    std::shared_ptr<sGirl> make_girl(int level = 50) {
        static int number = 0;
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Nell", "", "Hart " + std::to_string(++number));
        for (SKILLS s : SkillsRange) girl->set_skill_direct(s, level);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_PCLOVE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_LEVEL, 10);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        return girl;
    }

    std::shared_ptr<sGirl> add_worker(JOBS job, int level = 95) {
        auto girl = make_girl(level);
        house().add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    /// The house is a residence with these wings, and the player has `gold`.
    void residence_with(std::vector<EWing> wings, int gold = 50000) {
        set_gold(100000);
        REQUIRE(rebuild(house()));
        for (EWing wing : wings) REQUIRE(residence::build(house(), wing));
        set_gold(gold);
    }

    std::string assign(sGirl& girl, JOBS job) { return g_Game->job_manager().assign_job(girl, job, EJobShift::FULL); }

    cBuilding& add_school() { return g_Game->buildings().AddBuilding(BrothelCreationData{10, "The Silver Quill", BuildingType::SCHOOL}); }

    void empty_town() {
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
    }
}

TEST_CASE("residence: the house is rebuilt once, for gold, and then costs gold every week") {
    test_game::sHeadlessGame game;
    CHECK_FALSE(is_residence(house()));
    set_gold(PRICE - 1);
    CHECK(why_not_rebuild(house()) == "A residence costs 25000 gold.");
    CHECK_FALSE(rebuild(house()));
    CHECK(g_Game->gold().ival() == PRICE - 1);
    CHECK(why_not_rebuild(*game.brothel) == "Only your house can become a residence.");
    CHECK_FALSE(is_residence(*game.brothel));

    residence::week();
    CHECK(house().m_Finance.total_upkeep() == 0);

    set_gold(PRICE + 1);
    REQUIRE(rebuild(house()));
    CHECK(is_residence(house()));
    CHECK(g_Game->gold().ival() == 1);
    CHECK_FALSE(rebuild(house()));
    residence::week();
    CHECK(house().m_Finance.total_upkeep() == UPKEEP);
    CHECK(game.brothel->m_Finance.total_upkeep() == 0);
}

TEST_CASE("residence: it has room for more girls; an old house keeps the rooms it has") {
    test_game::sHeadlessGame game;
    set_gold(200000);
    house().m_NumRooms = 18;
    CHECK(establishment::max_rooms(house()) == HOUSE_ROOMS);
    CHECK(establishment::rooms_to_build(house()) == 2);
    REQUIRE(establishment::build_rooms(house()));
    CHECK(house().m_NumRooms == HOUSE_ROOMS);
    CHECK(establishment::why_not_build_rooms(house()) == "Your house has at most 20 rooms. A residence can have 30.");
    CHECK_FALSE(establishment::build_rooms(house()));

    SUBCASE("an old house with more") {
        house().m_NumRooms = 40;
        CHECK(establishment::rooms_to_build(house()) == 0);
        CHECK_FALSE(establishment::build_rooms(house()));
        REQUIRE(rebuild(house()));
        CHECK(establishment::rooms_to_build(house()) == 0);
        CHECK(house().m_NumRooms == 40);
    }
    SUBCASE("a residence") {
        REQUIRE(rebuild(house()));
        REQUIRE(establishment::build_rooms(house()));
        REQUIRE(establishment::build_rooms(house()));
        CHECK(house().m_NumRooms == ROOMS);
        CHECK(establishment::why_not_build_rooms(house()) == "No more rooms can be built here.");
    }
}

TEST_CASE("residence: four positions of the household") {
    test_game::sHeadlessGame game;
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 4; ++i) {
        girls.push_back(make_girl(95));
        house().add_girl(girls.back());
    }
    CHECK(assign(*girls[0], JOB_HEADGIRL).empty());
    CHECK(assign(*girls[1], JOB_MISTRESS).empty());
    CHECK(assign(*girls[2], JOB_HOSTESS).empty());
    CHECK_FALSE(assign(*girls[3], JOB_SCRIBE).empty());
    residence_with({});
    CHECK(assign(*girls[3], JOB_SCRIBE).empty());
    CHECK(household::positions(house()).size() == 4);
    // and nobody loses hers at the start of the week
    g_Game->NextWeek();
    CHECK(household::positions(house()).size() == 4);
    CHECK_FALSE(game.sink->has_message_containing("is no longer your"));
}

TEST_CASE("residence: a wing is built once, and only in a residence") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    for (EWing wing : ALL_WINGS) {
        CHECK(why_not_build(house(), wing) == "Only a residence has room for it.");
        CHECK_FALSE(residence::build(house(), wing));
        CHECK_FALSE(residence::has(wing));
    }
    REQUIRE(rebuild(house()));
    CHECK(wings(house()).empty());
    CHECK_FALSE(residence::build(*game.brothel, STUDY));
    set_gold(data(GREAT_HALL).Price - 1);
    CHECK(why_not_build(house(), GREAT_HALL) == "It costs 8000 gold.");
    CHECK_FALSE(residence::build(house(), GREAT_HALL));

    int spent = 0;
    set_gold(100000);
    for (EWing wing : ALL_WINGS) {
        CHECK(data(wing).Price >= 5000);
        CHECK(data(wing).Price <= 8000);
        REQUIRE(residence::build(house(), wing));
        spent += data(wing).Price;
        CHECK(residence::has(wing));
        CHECK(g_Game->gold().ival() == 100000 - spent);
        CHECK(why_not_build(house(), wing) == "It is built already.");
        CHECK_FALSE(residence::build(house(), wing));
    }
    CHECK(wings(house()) == "a great hall, a study, a chapel, a garden with baths and a trophy hall");
    CHECK(links::last_week(house()).empty() == false);
}

TEST_CASE("residence: a grand feast costs twice as much and moves the favour by half as much again, both ways") {
    using feasts::EGuests;
    for (EGuests guests : {EGuests::NOBILITY, EGuests::CITY_HALL, EGuests::CHURCH, EGuests::RIVAL}) {
        for (int grade = 0; grade < 8; ++grade) {
            const int plain = feasts::favour(guests, grade), grand = feasts::favour(guests, grade, true);
            CHECK(std::abs(grand) * 2 >= std::abs(plain) * 3);
            CHECK(std::abs(grand) * 2 <= std::abs(plain) * 3 + 1);
            CHECK(grand * plain >= 0);
        }
    }

    test_game::sHeadlessGame game;
    residence_with({GREAT_HALL});
    CHECK(the_feasts().price() == feasts::COST);
    the_feasts().grand(true);
    CHECK(the_feasts().price() == 2 * feasts::COST);
    CHECK(feasts::describe({}, true).find("1000 gold") != std::string::npos);
    set_standing(EFaction::NOBILITY, 0);
    auto prepare = [](double performance) {
        for (int week = 0; week < feasts::WEEKS; ++week) {
            for (bool night : {false, true}) {
                for (int i = 0; i < feasts::HOSTESSES; ++i) the_feasts().hostess(performance, night);
                the_feasts().cook(performance, night);
            }
            the_feasts().week(house());
        }
    };
    // too dear for now: it waits
    add_worker(JOB_RESTING);
    set_gold(900);
    prepare(200);
    CHECK(the_feasts().unpaid());
    CHECK(building_need(house()).find("1000 gold") != std::string::npos);
    set_gold(1500);
    the_feasts().hostess(200, false);
    the_feasts().week(house());
    CHECK(the_feasts().last_grade() >= 4);
    CHECK(g_Game->gold().ival() == 500);
    CHECK(standing(EFaction::NOBILITY) == feasts::favour(EGuests::NOBILITY, the_feasts().last_grade(), true));

    // and a plain one again
    the_feasts().grand(false);
    prepare(200);
    CHECK(g_Game->gold().ival() == 0);
}

TEST_CASE("residence: after a grand feast the nobility sends its gift twice as often") {
    test_game::sHeadlessGame game;
    int plain = 0, grand = 0;
    for (int i = 0; i < 400; ++i) {
        audiences().reset();
        audiences().after_feast(audience::GIFT_GRADE, i % 2 == 1);
        (i % 2 ? grand : plain) += !audiences().waiting().empty();
    }
    CHECK(plain > 25);          // 50 of 200
    CHECK(plain < 75);
    CHECK(grand > 75);          // 100 of 200
    CHECK(grand < 125);
}

TEST_CASE("residence: a letter from the study brings the guest the player wants") {
    test_game::sHeadlessGame game;
    empty_town();
    set_talks(5);
    CHECK(audiences().why_no_letter(EGuest::SHELTER) == "you have no study");
    CHECK_FALSE(audiences().write_letter(EGuest::SHELTER));
    residence_with({STUDY});
    set_standing(EFaction::CHURCH, 0);
    set_standing(EFaction::NOBILITY, 0);
    CHECK(audiences().why_no_letter(EGuest::RUNAWAY) == "nobody would answer");
    CHECK(audiences().why_no_letter(EGuest::ENVOY) == "no rival needs a truce or a loan");
    CHECK(audiences().why_no_letter(EGuest::COMMISSION) == "you have no school with a free room");
    add_school().m_NumRooms = 10;
    CHECK(audiences().why_no_letter(EGuest::COMMISSION) == "the nobility does not like you enough");
    set_standing(EFaction::NOBILITY, 30);
    CHECK(audiences().why_no_letter(EGuest::COMMISSION).empty());
    set_standing(EFaction::CHURCH, -40);
    CHECK(audiences().why_no_letter(EGuest::SHELTER) == "the church does not trust you with her");
    set_standing(EFaction::CHURCH, 0);
    CHECK(audiences().why_no_letter(EGuest::SHELTER).empty());

    // it costs an interaction
    set_talks(0);
    CHECK(audiences().why_no_letter(EGuest::COMMISSION) == "you have no interaction left for it");
    set_talks(5);
    REQUIRE(audiences().write_letter(EGuest::COMMISSION));
    CHECK(g_Game->GetTalkCount() == 4);
    CHECK(audiences().letter() == EGuest::COMMISSION);
    CHECK(audiences().why_no_letter(EGuest::SHELTER) == "you wrote a letter this week");
    CHECK(audiences().waiting().empty());
    audiences().week_end();
    REQUIRE(audiences().waiting().size() == 1);
    CHECK(audiences().waiting().front().Kind == EGuest::COMMISSION);
    CHECK_FALSE(audiences().letter());
    CHECK(audiences().why_no_letter(EGuest::SHELTER) == "your next letter can go out in 4 weeks");
    audiences().close();

    // four weeks between two letters, eight for the same guest
    for (int i = 0; i < 4; ++i) g_Game->NextWeek();
    set_talks(5);
    set_standing(EFaction::NOBILITY, 30);
    CHECK(audiences().why_no_letter(EGuest::SHELTER).empty());
    CHECK(audiences().why_no_letter(EGuest::COMMISSION) == "one came to you not long ago");

    // a good scribe writes it herself
    add_worker(JOB_SCRIBE);
    set_talks(0);
    REQUIRE(household::scribe_finds_out());
    REQUIRE(audiences().write_letter(EGuest::SHELTER));
    CHECK(g_Game->GetTalkCount() == 0);
    // and nobody comes when things have changed meanwhile
    set_standing(EFaction::CHURCH, -40);
    audiences().week_end();
    CHECK(audiences().waiting().empty());
    CHECK(game.sink->has_message_containing("Nobody answered your letter to the temple"));
}

TEST_CASE("residence: the masses in the chapel win the church over, while the player pays for them") {
    test_game::sHeadlessGame game;
    residence_with({});
    set_standing(EFaction::CHURCH, 0);
    residence::week();
    CHECK(standing(EFaction::CHURCH) == 0);
    set_gold(50000);
    REQUIRE(residence::build(house(), CHAPEL));
    const int before = house().m_Finance.total_upkeep();
    residence::week();
    CHECK(standing(EFaction::CHURCH) == MASS_CHURCH);
    CHECK(house().m_Finance.total_upkeep() == before + UPKEEP + MASS_COST);

    residence::of(house())->masses(false);
    residence::week();
    CHECK(standing(EFaction::CHURCH) == MASS_CHURCH);
    residence::of(house())->masses(true);
    set_gold(MASS_COST - 1);
    residence::week();
    CHECK(standing(EFaction::CHURCH) == MASS_CHURCH);
}

TEST_CASE("residence: nobody suspects a runaway slave in a house with a chapel") {
    test_game::sHeadlessGame game;
    empty_town();
    auto suspicion_of_a_week = [] {
        const int before = g_Game->player().suspicion();
        g_Dice.seed(3);
        audiences().week_end();
        return g_Game->player().suspicion() - before;
    };
    auto slave = make_girl();
    slave->set_slave();
    house().add_girl(slave);
    slave->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    slave->m_HidesFrom = "a merchant";
    slave->add_temporary_trait(traits::HIDDEN_SLAVE, audience::HIDING_WEEKS);
    CHECK(suspicion_of_a_week() == audience::HIDING_SUSPICION);
    residence_with({CHAPEL});
    CHECK(suspicion_of_a_week() == 0);
    // elsewhere the customers see her as before
    game.brothel->add_girl(house().remove_girl(slave.get()));
    CHECK(suspicion_of_a_week() == audience::HIDING_SUSPICION_WORK);
}

TEST_CASE("residence: the garden heals the girls of the house, and a tired one can come for an evening") {
    test_game::sHeadlessGame game;
    set_talks(10);
    auto girl = make_girl();
    house().add_girl(girl);
    auto other = make_girl();
    game.brothel->add_girl(other);
    const double before = stamina::week(*girl, JOB_RESTING, JOB_RESTING);
    girl->set_stat(STAT_TIREDNESS, 90);
    other->set_stat(STAT_TIREDNESS, 90);
    CHECK(family::why_no_evening(*girl) == "she is too tired");
    residence_with({GARDEN});
    CHECK(house().has_baths());
    CHECK_FALSE(game.brothel->has_baths());
    CHECK(stamina::week(*girl, JOB_RESTING, JOB_RESTING) == doctest::Approx(before - establishment::BATH_TIREDNESS));

    for (auto& guest : {girl, other}) {
        CHECK(family::why_no_evening(*guest).empty());
        REQUIRE(g_Game->family().begin_evening(*guest));
        REQUIRE(g_Game->family().end_evening(*guest));
        CHECK(guest->tiredness() == 90 + GARDEN_TIREDNESS);
    }
    // she still has to be well
    auto hurt = make_girl();
    house().add_girl(hurt);
    hurt->set_stat(STAT_HEALTH, 30);
    CHECK(family::why_no_evening(*hurt) == "she is too weak");
}

TEST_CASE("residence: it is saved with the game; an older game has a house") {
    test_game::sHeadlessGame game;
    empty_town();
    set_talks(5);
    residence_with({STUDY, CHAPEL, GREAT_HALL});
    set_standing(EFaction::CHURCH, 0);
    residence::of(house())->masses(false);
    the_feasts().grand(true);
    REQUIRE(audiences().write_letter(EGuest::SHELTER));

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    g_Game->SaveGame(*root);
    auto load = [&] {
        g_Game = IGame::CreateGame();
        g_Game->set_message_sink(game.sink);
        g_Game->LoadGame(*root, [](const std::string&) {});
        g_Game->town_events().enabled(false);
    };
    load();
    CHECK(is_residence(house()));
    CHECK(wings(house()) == "a great hall, a study and a chapel");
    CHECK_FALSE(residence::of(house())->masses());
    CHECK(the_feasts().grand());
    CHECK(audiences().letter() == EGuest::SHELTER);
    CHECK(audiences().why_no_letter(EGuest::SHELTER) == "you wrote a letter this week");

    std::vector<tinyxml2::XMLElement*> found;
    std::function<void(tinyxml2::XMLElement*)> find = [&](tinyxml2::XMLElement* el) {
        if (std::string(el->Name()) == "Residence") found.push_back(el);
        for (auto* child = el->FirstChildElement(); child; child = child->NextSiblingElement()) find(child);
    };
    find(root);
    REQUIRE(found.size() == 1);
    found.front()->Parent()->DeleteChild(found.front());
    load();
    CHECK_FALSE(is_residence(house()));
    CHECK(household::positions(house()).empty());
    CHECK(establishment::max_rooms(house()) == HOUSE_ROOMS);
}
