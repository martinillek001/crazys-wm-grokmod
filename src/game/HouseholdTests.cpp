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

#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "cGold.h"
#include "cObjectiveManager.hpp"
#include "cRng.h"
#include "Household.h"
#include "HouseSize.h"
#include "Kitchen.h"
#include "SaveFormat.h"
#include "scripting.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/house/Onboarding.h"
#include "buildings/src/school/cSchool.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/pregnancy.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "traits/ITraitsCollection.h"

// Stage 1 of the changes to the player's house (December 2026): the onboarding of the new girls, three of four
// positions, your own lessons, and the magic course of the school. The rules are in Household.h.

extern cRng g_Dice;

namespace settings {
    extern const char* PREG_WEEKS_GROW;
}

namespace {
    using household::EPosition;

    household::cHousehold& home() { return g_Game->household(); }
    cBuilding& house() { return *g_Game->buildings().building_with_type(BuildingType::HOUSE); }

    std::shared_ptr<sGirl> new_girl(int obedience = 30, int skill = 5) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Nell", "", "Hart");
        for (SKILLS s : SkillsRange) girl->set_skill_direct(s, skill);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY}) girl->set_stat(stat, 50);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_PCLOVE, 20);
        girl->set_stat(STAT_OBEDIENCE, obedience);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_LEVEL, 20);         // so that the caps of her skills do not hold her back
        return girl;
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job, int level = 80) {
        auto girl = new_girl(90, level);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_PCLOVE, 90);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    std::shared_ptr<sGirl> daughter() {
        auto girl = new_girl();
        girl->raw_traits().add_inherent_trait(traits::YOUR_DAUGHTER);
        girl->raw_traits().update();
        REQUIRE(is_your_daughter(*girl));
        return girl;
    }

    void rested_week() {
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([](sGirl& girl) {
                girl.set_stat(STAT_TIREDNESS, 0);
                girl.set_stat(STAT_HEALTH, 100);
                girl.set_stat(STAT_HAPPINESS, 90);
            });
        }
        g_Game->NextWeek();
    }

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    std::string assign(sGirl& girl, JOBS job) { return g_Game->job_manager().assign_job(girl, job, EJobShift::FULL); }

    bool lives_in(const sGirl& girl, const cBuilding& building) { return girl.m_Building == &building; }

    bool in_dungeon(const sGirl& girl) {
        for (auto& prisoner : g_Game->dungeon().girls()) if (prisoner.m_Girl.get() == &girl) return true;
        return false;
    }

    void no_beds(cBuilding& building) { building.m_NumRooms = building.num_girls(); }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       who moves into the house
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("household: a new girl takes a room in the house, in another building or in the dungeon") {
    test_game::sHeadlessGame game;
    auto first = new_girl();
    CHECK(home().arrive(first, DUNGEON_RECRUITED) == "She takes a room in your house and starts her onboarding.");
    CHECK(lives_in(*first, house()));
    CHECK(first->m_DayJob == JOB_TRAINING);
    CHECK(first->m_NightJob == JOB_TRAINING);

    // the house is full
    no_beds(house());
    auto second = new_girl();
    CHECK(home().arrive(second, DUNGEON_RECRUITED) == "Your house is full, so she takes a room in Test Brothel.");
    CHECK(lives_in(*second, *game.brothel));
    CHECK(second->m_DayJob == JOB_RESTING);

    // everything is full
    no_beds(*game.brothel);
    CHECK(home().free_home() == nullptr);
    auto third = new_girl();
    CHECK(home().arrive(third, DUNGEON_RECRUITED) == "None of your buildings has a free room, so she waits in your dungeon.");
    CHECK(in_dungeon(*third));
}

TEST_CASE("household: a game without a house or without any building does not lose a new girl") {
    test_game::sHeadlessGame game;
    auto& buildings = g_Game->buildings();
    buildings.RemoveBuilding(&house());
    REQUIRE(buildings.building_with_type(BuildingType::HOUSE) == nullptr);
    auto girl = new_girl();
    CHECK(home().arrive(girl, DUNGEON_NEWGIRL) == "She takes a room in Test Brothel.");
    CHECK(lives_in(*girl, *game.brothel));
    home().begin_week();
    home().shifts_done();
    home().week_end();

    game.brothel->remove_girl(girl.get());
    buildings.RemoveBuilding(game.brothel);
    home().arrive(girl, DUNGEON_NEWGIRL);
    CHECK(in_dungeon(*girl));
    CHECK(home().after_onboarding() == nullptr);
}

TEST_CASE("household: who arrives while the week runs moves in when it is over, and never into a full house") {
    g_Dice.seed(712u);
    test_game::sHeadlessGame game;
    house().m_NumRooms = 1;
    game.brothel->m_NumRooms = 2;
    auto recruiter = add_worker(*game.brothel, JOB_RECRUITER, 100);
    int brought = 0;
    for (int week = 0; week < 80 && brought < 3; ++week) {
        recruiter->set_stat(STAT_OBEDIENCE, 100);
        // only the recruiter may bring girls here, not an objective that is met by chance
        if (auto* objective = g_Game->get_objective(); objective && objective->m_Reward == REWARD_GIRLS) objective->m_Reward = REWARD_GOLD;
        rested_week();
        const auto& events = recruiter->GetEvents();
        const int before = brought;
        for (int i = 0; i < events.GetNumEvents(); ++i) {       // by day and at night
            if (events.GetMessage(i).GetMessage().find("convinced her to work for you") != std::string::npos) ++brought;
        }
        if (brought == before) continue;
        CAPTURE(brought);
        if (before == 0) {
            // she keeps the news of how she came, and her first week has not begun
            REQUIRE(house().num_girls() == 1);
            const sGirl& girl = *house().girls().get_girl(0);
            CHECK(girl.m_DayJob == JOB_TRAINING);
            CHECK(girl.m_OnboardingWeeks == 0);
            CHECK(says(girl.GetEvents(), "was recruited at the city gate"));
            house().girls().get_girl(0)->m_OnboardingWeeks = -100;      // she stays, so that the house is full
        }
        CHECK(house().num_girls() <= 1);
        CHECK(game.brothel->num_girls() <= 2);
    }
    CHECK(brought >= 3);
    CHECK(house().num_girls() + game.brothel->num_girls() - 1 + g_Game->dungeon().GetNumGirls() == brought);
}

TEST_CASE("household: a room that a new girl was promised is not given to one who ends her onboarding") {
    g_Dice.seed(712u);
    test_game::sHeadlessGame game;
    house().m_NumRooms = 1;
    game.brothel->m_NumRooms = 2;
    auto recruiter = add_worker(*game.brothel, JOB_RECRUITER, 100);
    auto learner = new_girl(90);
    bool brought = false;
    for (int week = 0; week < 80 && !brought; ++week) {
        // the house is full, the brothel has one room, and this week ends her onboarding
        if (learner->m_Building) learner->m_Building->remove_girl(learner.get());
        house().add_girl(learner);
        learner->m_DayJob = learner->m_NightJob = JOB_TRAINING;
        learner->m_OnboardingWeeks = household::ONBOARDING_MAX_WEEKS - 1;
        recruiter->set_stat(STAT_OBEDIENCE, 100);
        rested_week();
        brought = says(recruiter->GetEvents(), "convinced her to work for you");
        CHECK(game.brothel->num_girls() == 2);
        CHECK(lives_in(*learner, brought ? static_cast<cBuilding&>(house()) : *game.brothel));
        CHECK(learner->m_OnboardingWeeks == (brought ? household::WAITS_FOR_ROOM : household::ONBOARDED));
    }
    CHECK(brought);
}

TEST_CASE("household: your daughter moves into the house and is free") {
    test_game::sHeadlessGame game;
    auto mom = add_worker(*game.brothel, JOB_RESTING);
    auto child = std::make_unique<sChild>(true, sChild::Girl, 1);
    child->m_Unborn = 0;
    child->m_MultiBirth = 1;
    child->m_GirlsBorn = 1;
    child->m_Sex = sChild::Girl;
    child->m_Age = g_Game->settings().get_integer(settings::PREG_WEEKS_GROW);
    mom->m_Children.push_back(std::move(child));
    std::string summary;
    handle_children(*mom, summary, true);
    REQUIRE(house().num_girls() == 1);
    sGirl& girl = *house().girls().get_girl(0);
    CHECK(is_your_daughter(girl));
    CHECK(girl.m_DayJob == JOB_RESTING);
    CHECK(girl.m_NightJob == JOB_RESTING);
    CHECK(g_Game->dungeon().GetNumGirls() == 0);
    CHECK(summary.find("in your house") != std::string::npos);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the onboarding
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("onboarding: it ends after four weeks if she obeys, and she goes to the first brothel") {
    g_Dice.seed(701u);
    test_game::sHeadlessGame game;
    auto girl = new_girl(100);
    home().arrive(girl, DUNGEON_RECRUITED);
    for (int week = 1; week < household::ONBOARDING_MIN_WEEKS; ++week) {
        girl->set_stat(STAT_OBEDIENCE, 100);
        rested_week();
        CHECK(girl->m_OnboardingWeeks == week);
        CHECK(lives_in(*girl, house()));
    }
    game.sink->messages.clear();
    girl->set_stat(STAT_OBEDIENCE, 100);
    rested_week();
    CHECK(lives_in(*girl, *game.brothel));
    CHECK(girl->m_OnboardingWeeks == household::ONBOARDED);
    CHECK(girl->m_DayJob == JOB_RESTING);
    CHECK(game.sink->has_message_containing("Nell Hart has finished her onboarding and goes to Test Brothel."));
}

TEST_CASE("onboarding: a girl who does not obey stays eight weeks, and not longer") {
    g_Dice.seed(702u);
    test_game::sHeadlessGame game;
    auto girl = new_girl(0);
    home().arrive(girl, DUNGEON_RECRUITED);
    int weeks = 0;
    while (lives_in(*girl, house()) && weeks < 20) {
        girl->set_stat(STAT_OBEDIENCE, 0);
        rested_week();
        ++weeks;
    }
    CHECK(weeks == household::ONBOARDING_MAX_WEEKS);
    CHECK(lives_in(*girl, *game.brothel));
}

TEST_CASE("onboarding: she waits for a room, and the player may keep her or choose another building") {
    g_Dice.seed(703u);
    test_game::sHeadlessGame game;
    auto girl = new_girl();
    home().arrive(girl, DUNGEON_RECRUITED);
    girl->m_OnboardingWeeks = household::ONBOARDING_MAX_WEEKS - 1;

    SUBCASE("the brothel is full: she rests in the house until there is a room, and the player hears of it once") {
        game.brothel->m_NumRooms = 0;
        game.sink->messages.clear();
        rested_week();
        CHECK(lives_in(*girl, house()));
        CHECK(girl->m_OnboardingWeeks == household::WAITS_FOR_ROOM);
        CHECK(girl->m_DayJob == JOB_RESTING);
        CHECK(game.sink->has_message_containing("but Test Brothel is full. She rests in your house until there is a room."));
        game.sink->messages.clear();
        rested_week();
        CHECK_FALSE(game.sink->has_message_containing("onboarding"));
        game.brothel->m_NumRooms = 20;
        rested_week();
        CHECK(lives_in(*girl, *game.brothel));
        CHECK(girl->m_OnboardingWeeks == household::ONBOARDED);
    }
    SUBCASE("they stay in the house") {
        home().after_onboarding(nullptr);
        CHECK(home().after_onboarding() == nullptr);
        rested_week();
        CHECK(lives_in(*girl, house()));
        CHECK(girl->m_OnboardingWeeks == household::ONBOARDED);
        CHECK(game.sink->has_message_containing("Nell Hart has finished her onboarding and stays in your house."));
    }
    SUBCASE("they go to the casino") {
        auto& casino = game.casino();
        casino.set_lot("casino_1");
        home().after_onboarding(&casino);
        CHECK(home().after_onboarding() == &casino);
        rested_week();
        CHECK(lives_in(*girl, casino));
    }
    SUBCASE("a girl who gets other work is not in the onboarding any more") {
        girl->m_DayJob = girl->m_NightJob = JOB_CLEANHOUSE;
        rested_week();
        CHECK(lives_in(*girl, house()));
        CHECK(girl->m_OnboardingWeeks == 0);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the positions
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("positions: the house has room for three of them, however the player asks") {
    test_game::sHeadlessGame game;
    auto head = add_worker(house(), JOB_RESTING);
    auto mistress = add_worker(house(), JOB_RESTING);
    auto hostess = add_worker(house(), JOB_RESTING);
    auto other = add_worker(house(), JOB_RESTING);
    CHECK(assign(*head, JOB_HEADGIRL).empty());
    CHECK(assign(*mistress, JOB_MISTRESS).empty());
    CHECK(assign(*hostess, JOB_HOSTESS).empty());
    CHECK(household::positions(house()).size() == 3);

    // a fourth position, or a second girl in one
    CHECK(assign(*other, JOB_SCRIBE) == "Your house has room for three positions, a residence for four.");
    CHECK(assign(*other, JOB_HEADGIRL) == "There can be only one Head Girl!");
    CHECK(assign(*other, JOB_MISTRESS) == "There can be only one Mistress in your house.");
    CHECK(other->m_DayJob == JOB_RESTING);
    // two more hostesses share the third
    CHECK(assign(*other, JOB_HOSTESS).empty());

    // who has a position may take the free one
    CHECK(assign(*head, JOB_SCRIBE).empty());
    CHECK(assign(*other, JOB_HEADGIRL) == "Your house has room for three positions, a residence for four.");

    // auto rest gives a girl a week off, and her position back after it
    mistress->m_AutoRestDayJob = mistress->m_AutoRestNightJob = JOB_MISTRESS;
    mistress->m_DayJob = mistress->m_NightJob = JOB_RESTING;
    CHECK(household::positions(house()).size() == 3);
    CHECK(assign(*other, JOB_MISTRESS) == "There can be only one Mistress in your house.");
}

TEST_CASE("positions: the Head Girl fills none of them, and the first hostess is the player's decision") {
    g_Dice.seed(704u);
    test_game::sHeadlessGame game;
    house().m_NumRooms = 40;
    add_worker(house(), JOB_HEADGIRL);
    auto count = [](JOBS job) { return house().num_girls_on_job(job, true); };
    for (int i = 0; i < 24; ++i) {
        auto girl = add_worker(house(), JOB_RESTING);
        girl->lose_trait(traits::VIRGIN);
        std::stringstream message;
        house().auto_assign_job(*girl, message, false);
    }
    CHECK(count(JOB_HEADGIRL) == 1);
    CHECK(count(JOB_MISTRESS) == 0);
    CHECK(count(JOB_SCRIBE) == 0);
    CHECK(count(JOB_HOSTESS) == 0);
    add_worker(house(), JOB_HOSTESS);
    for (int i = 0; i < 6; ++i) {
        std::stringstream message;
        house().auto_assign_job(*add_worker(house(), JOB_RESTING), message, false);
    }
    CHECK(count(JOB_HOSTESS) == 3);
}

TEST_CASE("positions: two girls who come back to the same one, or to a fourth, do not both keep it") {
    test_game::sHeadlessGame game;
    auto first = add_worker(house(), JOB_HEADGIRL);
    auto second = add_worker(house(), JOB_HEADGIRL);
    add_worker(house(), JOB_MISTRESS);
    add_worker(house(), JOB_HOSTESS);
    auto scribe = add_worker(house(), JOB_SCRIBE);
    auto guard = add_worker(house(), JOB_BODYGUARD);
    game.sink->messages.clear();
    home().begin_week();
    CHECK(guard->m_DayJob == JOB_RESTING);
    CHECK(first->m_DayJob == JOB_HEADGIRL);
    CHECK(second->m_DayJob == JOB_RESTING);
    CHECK(scribe->m_NightJob == JOB_RESTING);
    CHECK(game.sink->has_message_containing("is no longer your Head Girl: another girl has the position."));
    CHECK(game.sink->has_message_containing("is no longer your Scribe: your house has room for three positions."));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the housekeeper and the scribe
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("housekeeper: she saves a share of the bills by her performance, up to 1 000 gold a week") {
    test_game::sHeadlessGame game;
    CHECK(household::saves_percent(60) == 0);
    CHECK(household::saves_percent(80) == 20);
    CHECK(household::saves_percent(120) == 30);
    CHECK(household::saves_percent(160) == 40);
    CHECK(household::saves_percent(200) == 50);
    CHECK(household::saves_percent(300) == 50);

    home().begin_week();
    CHECK(home().save_on(1000) == 0);
    home().housekeeper(200, false);
    home().housekeeper(200, true);
    CHECK(home().save_on(1000) == 500);
    CHECK(home().save_on(600) == 300);
    CHECK(home().save_on(2000) == household::SAVES_AT_MOST - 800);
    CHECK(home().save_on(2000) == 0);
    home().week_end();
    CHECK(home().saved_last_week() == household::SAVES_AT_MOST);

    // only one of her two shifts: half of the performance
    home().begin_week();
    home().housekeeper(200, false);
    CHECK(home().save_on(1000) == 100 * household::saves_percent(100) / 10);
}

TEST_CASE("housekeeper: a slave may be one, and is as good as a free girl of the same skills") {
    test_game::sHeadlessGame game;
    auto free = add_worker(house(), JOB_RESTING);
    auto slave = add_worker(house(), JOB_RESTING);
    slave->set_slave();
    slave->set_stat(STAT_OBEDIENCE, 90);
    const auto* job = g_Game->job_manager().get_job(JOB_HEADGIRL);
    CHECK(job->GetPerformance(*free, true) == job->GetPerformance(*slave, true));
    CHECK(job->GetPerformance(*slave, true) > 100);
    CHECK(assign(*slave, JOB_HEADGIRL).empty());
}

TEST_CASE("housekeeper: the player pays less for the food, and she tells what she saved") {
    g_Dice.seed(705u);
    long paid[2] = {0, 0};
    for (bool with : {false, true}) {
        g_Dice.seed(705u);
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(10000);
        for (int i = 0; i < 15; ++i) add_worker(*game.brothel, JOB_RESTING);
        auto head = add_worker(house(), with ? JOB_HEADGIRL : JOB_RESTING, 95);
        house().m_Filthiness = 300;
        home().begin_week();
        if (with) for (bool night : {false, true}) home().housekeeper(200, night);
        kitchen::week();
        for (auto& building : g_Game->buildings().buildings()) paid[with] += building->m_FoodCost;
        home().week_end();
        CHECK(home().saved_last_week() == (with ? 80 : 0));
        CHECK(says(head->GetEvents(), "saved you 80 gold of the food and the profit tax this week.") == with);
    }
    CHECK(paid[false] == 160);
    CHECK(paid[true] == 80);
}

TEST_CASE("housekeeper: she keeps a small house clean herself") {
    g_Dice.seed(706u);
    test_game::sHeadlessGame game;
    add_worker(house(), JOB_HEADGIRL);
    for (int i = 0; i < 9; ++i) add_worker(house(), JOB_RESTING)->m_OnboardingWeeks = household::ONBOARDED;
    house().m_Filthiness = 500;
    rested_week();
    CHECK(house().m_Filthiness < 100);
}

TEST_CASE("scribe: she leaves the player one or two more interactions, and without her there are ten") {
    CHECK(household::talks(60) == 0);
    CHECK(household::talks(80) == 1);
    CHECK(household::talks(144) == 1);
    CHECK(household::talks(150) == 2);
    CHECK(household::talks(400) == 2);

    g_Dice.seed(707u);
    test_game::sHeadlessGame game;
    rested_week();
    const int usual = g_Game->GetTalkCount();
    CHECK(usual == 10);
    auto girl = add_worker(house(), JOB_SCRIBE, 95);
    girl->set_stat(STAT_OBEDIENCE, 100);
    rested_week();
    CHECK(g_Game->GetTalkCount() == usual + 2);
    CHECK(says(girl->GetEvents(), "That leaves you time for two more interactions next week."));
    // a slave does not read your letters
    girl->set_slave();
    CHECK_FALSE(assign(*girl, JOB_SCRIBE).empty());
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       your lessons
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("lessons: eight to twelve points for one more interaction, one a week for each girl and five in all") {
    g_Dice.seed(708u);
    test_game::sHeadlessGame game;
    auto girl = new_girl(80, 20);
    game.brothel->add_girl(girl);
    g_Game->AddTalkCount(10 - g_Game->GetTalkCount());
    CHECK(household::why_no_lesson(*girl).empty());
    CHECK(household::lesson_gain(*girl, SKILL_ORALSEX) == std::pair<int, int>(8, 12));
    const int gained = home().give_lesson(*girl, SKILL_ORALSEX);
    CHECK(gained >= 8);
    CHECK(gained <= 12);
    CHECK(girl->get_skill(SKILL_ORALSEX) == 20 + gained);
    CHECK(g_Game->GetTalkCount() == 9);
    CHECK(girl->tiredness() == 0);
    // not twice in a week
    CHECK(household::why_no_lesson(*girl) == "she had her lesson this week");
    CHECK(home().give_lesson(*girl, SKILL_ORALSEX) == 0);
    CHECK(g_Game->GetTalkCount() == 9);

    std::vector<std::shared_ptr<sGirl>> others;
    for (int i = 0; i < 5; ++i) {
        others.push_back(new_girl(80, 20));
        game.brothel->add_girl(others.back());
    }
    for (int i = 0; i < 4; ++i) CHECK(home().give_lesson(*others[i], SKILL_ANAL) > 0);
    CHECK(home().lessons() == household::LESSONS_A_WEEK);
    CHECK(household::why_no_lesson(*others[4]) == "you have no more time this week");
    CHECK(home().give_lesson(*others[4], SKILL_ANAL) == 0);
    g_Game->advance_date();
    CHECK(home().lessons() == 0);
    CHECK(household::why_no_lesson(*others[4]).empty());
    CHECK(household::why_no_lesson(*others[0]).empty());
    g_Game->AddTalkCount(-g_Game->GetTalkCount());
    CHECK(household::why_no_lesson(*others[4]) == "you have no interaction left for it");
}

TEST_CASE("lessons: half as fast from 60, never above 80, and the rules of the building hold") {
    test_game::sHeadlessGame game;
    auto girl = new_girl(80, 60);
    game.brothel->add_girl(girl);
    CHECK(household::lesson_gain(*girl, SKILL_GROUP) == std::pair<int, int>(4, 6));
    girl->gain_trait(traits::QUICK_LEARNER);
    CHECK(household::lesson_gain(*girl, SKILL_GROUP) == std::pair<int, int>(5, 7));
    girl->set_skill_direct(SKILL_GROUP, 78);
    const auto near = household::lesson_gain(*girl, SKILL_GROUP);
    CHECK(near.second <= 2);
    girl->set_skill_direct(SKILL_GROUP, 80);
    auto offers = [&](SKILLS skill) {
        const auto skills = household::lesson_skills(*girl);
        return std::find(skills.begin(), skills.end(), skill) != skills.end();
    };
    CHECK_FALSE(offers(SKILL_GROUP));
    CHECK(home().give_lesson(*girl, SKILL_GROUP) == 0);
    CHECK_FALSE(offers(SKILL_BEASTIALITY));
    CHECK(offers(SKILL_ANAL));
    game.brothel->set_sex_type_allowed(SKILL_ANAL, false);
    CHECK_FALSE(offers(SKILL_ANAL));
}

TEST_CASE("lessons: your daughter gets none, and nobody sends her to the onboarding") {
    test_game::sHeadlessGame game;
    auto girl = daughter();
    girl->lose_trait(traits::VIRGIN);
    house().add_girl(girl);
    CHECK(household::why_no_lesson(*girl) == "she is your daughter");
    CHECK(home().give_lesson(*girl, SKILL_ORALSEX) == 0);
    CHECK_FALSE(household::needs_onboarding(*girl));
    std::stringstream message;
    house().auto_assign_job(*girl, message, false);
    CHECK(girl->m_DayJob == JOB_RESTING);
    CHECK(girl->m_NightJob == JOB_RESTING);
    CHECK(message.str().empty());
}

TEST_CASE("lessons: the talk offers one, says why not, and is paid before") {
    g_Dice.seed(709u);
    test_game::sHeadlessGame game;
    std::vector<std::string> seen;
    // "Interact with her", then the lesson, then its first skill
    auto previous = scripting::set_headless_chooser([&](const std::string&, const std::vector<std::string>& options) {
        seen.insert(seen.end(), options.begin(), options.end());
        for (std::size_t i = 0; i < options.size(); ++i) {
            if (options[i].rfind("Train", 0) == 0) return static_cast<int>(i);
        }
        return 0;
    });
    auto count = [&](const std::string& text) {
        return std::count_if(seen.begin(), seen.end(), [&](const std::string& s) { return s.rfind(text, 0) == 0; });
    };

    auto girl = new_girl(100, 20);
    girl->set_stat(STAT_PCLOVE, 100);
    game.brothel->add_girl(girl);
    g_Game->AddTalkCount(5 - g_Game->GetTalkCount());
    g_Game->TalkToGirl(*girl);
    CHECK(g_Game->GetTalkCount() == 4);
    scripting::answer_headless_dialogs();
    CAPTURE(seen);
    CHECK(home().lessons() == 1);
    CHECK(g_Game->GetTalkCount() == 3);
    CHECK(count("Train") == 1);
    CHECK(seen.end() != std::find(seen.begin(), seen.end(), "Go Back"));

    // her daughter is not even asked
    seen.clear();
    auto other = daughter();
    game.brothel->add_girl(other);
    g_Game->TalkToGirl(*other);
    scripting::answer_headless_dialogs();
    CHECK(count("Train") == 0);
    CHECK(count("Reward") == 1);
    CHECK(home().lessons() == 1);
    scripting::set_headless_chooser(std::move(previous));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the school
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("school: the magic course teaches magic, for 100 gold a shift without a teacher") {
    g_Dice.seed(710u);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(100000);
    auto& school = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::SCHOOL});
    auto student = new_girl(100, 10);
    school.add_girl(student);
    CHECK(assign(*student, JOB_COURSE_MAGIC).empty());

    SUBCASE("a mage from the town") {
        const long before = g_Game->gold().ival();
        school.RunShift(false);
        CHECK(before - g_Game->gold().ival() == school::MAGE_FEE);
        for (int week = 0; week < 4; ++week) {
            student->set_stat(STAT_OBEDIENCE, 100);
            rested_week();
        }
        CHECK(student->magic() >= 18);
    }
    SUBCASE("without gold, she learns nothing") {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        const int before = student->magic();
        school.RunShift(false);
        CHECK(student->magic() == before);
    }
}

TEST_CASE("school: the courses give their traits, about a quarter of a year of lessons each") {
    g_Dice.seed(711u);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(100000);
    auto& school = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::SCHOOL});
    auto student = new_girl(100, 10);
    for (const char* trait : {traits::TOUGH, traits::FRAGILE}) student->lose_trait(trait);
    school.add_girl(student);
    REQUIRE(assign(*student, JOB_COURSE_CRAFTS).empty());
    int weeks = 0;
    while (!student->has_active_trait(traits::TOUGH) && weeks < 40) {
        student->set_stat(STAT_OBEDIENCE, 100);
        student->set_skill_direct(SKILL_CRAFTING, 10);      // above 60 a tutor cannot teach her any more
        rested_week();
        ++weeks;
    }
    CHECK(weeks >= 8);
    CHECK(weeks <= 16);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the save
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("household: the save keeps the onboarding, the lessons and where the girls go") {
    test_game::sHeadlessGame game;
    auto girl = new_girl(80, 20);
    home().arrive(girl, DUNGEON_RECRUITED);
    girl->m_OnboardingWeeks = 3;
    REQUIRE(home().give_lesson(*girl, SKILL_ORALSEX) > 0);
    home().after_onboarding(nullptr);
    home().begin_week();
    home().housekeeper(200, false);
    home().housekeeper(200, true);
    home().save_on(400);
    home().week_end();
    const int weeks = girl->m_OnboardingWeeks;
    const auto id = girl->GetID();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    auto loaded = house().girls().find_by_id(id);
    REQUIRE(loaded);
    CHECK(loaded->m_OnboardingWeeks == weeks);
    CHECK(home().lessons() == 1);
    CHECK(household::why_no_lesson(*loaded) == "she had her lesson this week");
    CHECK(home().after_onboarding() == nullptr);
    CHECK(home().saved_last_week() == 200);
}

TEST_CASE("save format 15: the house becomes a household") {
    tinyxml2::XMLDocument doc;
    const std::string recruited = std::to_string(DUNGEON_RECRUITED), kidnapped = std::to_string(DUNGEON_GIRLKIDNAPPED);
    const std::string xml = R"(<Root SaveFormat="14"><Buildings>
        <Brothel Name="B"><Girls/></Brothel>
        <House Name="H" NumRooms="8"><Girls>
            <Girl Name="Ann" DayJob="Personal Training" NightJob="Personal Training" PrevDayJob="House Pet"><Name Full="Ann Lee"/></Girl>
            <Girl Name="Bea" DayJob="House Pet" NightJob="House Pet"><Name Full="Bea Moss"/></Girl>
            <Girl Name="Cyd" DayJob="Mistress" NightJob="Mistress"><Name Full="Cyd Fox"/><Stats/><Skills Service="20"/></Girl>
            <Girl Name="Dot" DayJob="Free Time" NightJob="Bed Warmer"><Name Full="Dot Ray"/><Traits><Trait Name="Your Daughter"/></Traits></Girl>
            <Girl Name="Eve" DayJob="Head Girl" NightJob="Head Girl"><Name Full="Eve Ash"/></Girl>
        </Girls></House>
    </Buildings><Dungeon><Dungeon_Girls>
        <Girl Name="Fay" DayJob="In Dungeon" NightJob="In Dungeon"><Name Full="Fay Orr"/><Dungeon_Data Reason=")" + recruited + R"("/></Girl>
        <Girl Name="Gia" DayJob="In Dungeon" NightJob="In Dungeon"><Name Full="Gia Poe"/><Dungeon_Data Reason=")" + kidnapped + R"("/></Girl>
    </Dungeon_Girls></Dungeon></Root>)";
    REQUIRE(doc.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    const auto report = save_format::upgrade(root);
    CHECK(save_format::format_of(root) == save_format::CURRENT);
    auto job = [&](const char* name, const char* attribute) -> std::string {
        auto* el = root.FirstChildElement("Buildings")->FirstChildElement("House")->FirstChildElement("Girls")->FirstChildElement("Girl");
        while (el && std::string(el->Attribute("Name")) != name) el = el->NextSiblingElement("Girl");
        return el ? el->Attribute(attribute) : "nowhere";
    };
    CHECK(job("Ann", "DayJob") == "Practice Skills");
    CHECK(job("Ann", "PrevDayJob") == "Free Time");
    CHECK(job("Bea", "NightJob") == "Free Time");
    CHECK(job("Cyd", "DayJob") == "Mistress");
    CHECK(job("Dot", "NightJob") == "Free Time");
    CHECK(job("Eve", "DayJob") == "Head Girl");
    // the woman who came to work left the dungeon; the kidnapped one is still there
    CHECK(job("Fay", "DayJob") == "Practice Skills");
    CHECK(job("Gia", "DayJob") == "nowhere");
    REQUIRE(report.Notes.size() == 1);
    CAPTURE(report.Notes[0]);
    CHECK(report.Notes[0].find("Fay Orr has moved from your dungeon into your house.") != std::string::npos);
    CHECK(report.Notes[0].find("Ann Lee is in the onboarding now.") != std::string::npos);
    CHECK(report.Notes[0].find("have free time now.") != std::string::npos);
}
