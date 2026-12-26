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
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "HeadlessTestGame.h"
#include "Treatments.h"
#include "cEvents.h"
#include "cGold.h"
#include "cRng.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "traits/ids.h"

namespace {
    struct sClinicGame : test_game::sHeadlessGame {
        sClinicGame() {
            clinic = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
            clinic->m_NumRooms = 20;
            clinic->set_name("Test Clinic");
            g_Game->gold().misc_credit(20000);
        }

        /// Not a random girl: random traits could make her refuse work or block a treatment.
        std::shared_ptr<sGirl> girl(cBuilding& building, JOBS day, JOBS night) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName("Test", "", "Girl");
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_PCLOVE, STAT_CONFIDENCE}) girl->set_stat(stat, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_INTELLIGENCE, 80);
            girl->set_stat(STAT_CONSTITUTION, 50);
            girl->set_stat(STAT_AGE, 22);
            girl->set_skill_direct(SKILL_MEDICINE, 80);
            girl->enjoyment(EActivity::SOCIAL, 100);
            girl->enjoyment(EActivity::MENTAL, 100);
            building.add_girl(girl);
            girl->m_DayJob = day;
            girl->m_NightJob = night;
            return girl;
        }
        void staff() {
            for (JOBS job : {JOB_DOCTOR, JOB_NURSE, JOB_COUNSELOR}) workers.push_back(girl(*clinic, job, job));
        }
        /// A week in which the staff stays fit.
        void week() {
            for (auto& worker : workers) {
                for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) worker->set_stat(stat, 100);
                worker->set_stat(STAT_TIREDNESS, 0);
            }
            g_Game->NextWeek();
        }

        cBuilding* clinic = nullptr;
        std::vector<std::shared_ptr<sGirl>> workers;
    };

    treatments::sOffer offer(const sGirl& girl, JOBS job) {
        for (auto& offer : treatments::offers(girl)) if (offer.Job == job) return offer;
        return {};
    }

    bool told(sGirl& girl, const std::string& text) {
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }
}

TEST_CASE("treatments: the card says what the clinic can do for her, what it costs, and why not") {
    test_game::sHeadlessGame none;
    auto poor = std::make_shared<sGirl>(false);
    none.brothel->add_girl(poor);
    CHECK(treatments::blocked(*poor) == "You have no clinic.");
    CHECK_FALSE(offer(*poor, JOB_BOOBJOB).Possible);

    sClinicGame game;
    auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_SECURITY);
    CHECK(treatments::offers(*girl).size() == 16);
    CHECK(offer(*girl, JOB_BOOBJOB).StaffMissing);
    CHECK_FALSE(treatments::send(*girl, JOB_BOOBJOB));
    CHECK(girl->m_Building == game.brothel);

    game.staff();
    CHECK(offer(*girl, JOB_BOOBJOB).Possible);
    CHECK(offer(*girl, JOB_BOOBJOB).text() == "Boob Job: 300 gold, about 3 weeks");
    CHECK_FALSE(offer(*girl, JOB_CUREDISEASES).Possible);
    CHECK_FALSE(offer(*girl, JOB_GETABORT).Possible);
    CHECK_FALSE(offer(*girl, JOB_REHAB).Possible);
    CHECK_FALSE(offer(*girl, JOB_GETHEALING).Possible);
    girl->gain_trait(traits::HERPES);
    girl->gain_trait(traits::ALCOHOLIC);
    girl->set_stat(STAT_HEALTH, 60);
    CHECK(offer(*girl, JOB_CUREDISEASES).Price == 150);
    CHECK(offer(*girl, JOB_CUREDISEASES).Possible);
    CHECK(offer(*girl, JOB_REHAB).Price == 250);
    CHECK(offer(*girl, JOB_REHAB).Possible);
    CHECK(offer(*girl, JOB_GETHEALING).text() == "Get Healing: no charge, until she is well");

    game.clinic->m_NumRooms = game.clinic->num_girls();
    CHECK(treatments::blocked(*girl) == "The clinic has no free room.");
}

TEST_CASE("treatments: a girl gets one treatment for its price and comes back to her work") {
    for (int seed = 1; seed <= 5; ++seed) {
        g_Dice.seed(seed);
        sClinicGame game;
        game.staff();
        auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_SECURITY);
        const int before = girl->breast_size();
        REQUIRE(before < 9);
        REQUIRE(treatments::send(*girl, JOB_BOOBJOB));
        CHECK(girl->m_Building == game.clinic);
        CHECK(girl->m_DayJob == JOB_BOOBJOB);
        CHECK(girl->m_NightJob == JOB_BOOBJOB);

        int weeks = 0, paid = 0;
        while (girl->m_Building == game.clinic && weeks < 10) {
            game.week();
            ++weeks;
            if (told(*girl, "You paid 300 gold for the operation")) ++paid;
        }
        CHECK(weeks >= 2);
        CHECK(weeks <= 4);
        CHECK(paid == 1);
        CHECK(girl->m_Building == game.brothel);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
        CHECK(girl->breast_size() == before + 1);
        CHECK_FALSE(treatments::sent(*girl));
        CHECK(told(*girl, "came back from the clinic"));
    }
}

TEST_CASE("treatments: an abortion and a therapy end, and a second therapy starts anew") {
    g_Dice.seed(7);
    sClinicGame game;
    game.staff();
    auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_CLEANING);
    girl->set_status(STATUS_PREGNANT);
    REQUIRE(offer(*girl, JOB_GETABORT).Possible);
    REQUIRE(treatments::send(*girl, JOB_GETABORT));
    int weeks = 0;
    while (girl->m_Building == game.clinic && weeks < 10) { game.week(); ++weeks; }
    CHECK_FALSE(girl->is_pregnant());
    CHECK(girl->m_Building == game.brothel);
    CHECK(weeks == 2);

    girl->gain_trait(traits::NERVOUS);
    girl->gain_trait(traits::DEPENDENT);
    girl->lose_trait(traits::PESSIMIST);
    REQUIRE(treatments::send(*girl, JOB_THERAPY));
    for (weeks = 0; girl->m_Building == game.clinic && weeks < 20; ++weeks) game.week();
    CHECK(girl->m_Building == game.brothel);
    CHECK(girl->get_active_treatment() == JOB_UNSET);
    CHECK(weeks >= 3);
    CHECK(offer(*girl, JOB_THERAPY).Price == 150);
    CHECK((int)girl->has_active_trait(traits::NERVOUS) + (int)girl->has_active_trait(traits::DEPENDENT) == 1);
}

TEST_CASE("treatments: without a room or a building to come back to she waits in the clinic") {
    sClinicGame game;
    game.staff();
    auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_CLEANING);
    REQUIRE(treatments::send(*girl, JOB_BOOBJOB));
    game.brothel->m_NumRooms = game.brothel->num_girls();
    treatments::take_home(*girl);
    CHECK(girl->m_Building == game.clinic);
    CHECK(girl->is_resting());
    CHECK_FALSE(treatments::sent(*girl));

    // her building is gone
    game.brothel->m_NumRooms = 20;
    auto second = game.girl(game.casino(), JOB_CLEANING, JOB_CLEANING);
    REQUIRE(treatments::send(*second, JOB_BOOBJOB));
    REQUIRE(g_Game->buildings().RemoveBuilding(&game.casino()));
    treatments::take_home(*second);
    CHECK(second->m_Building == game.clinic);
    CHECK(second->is_resting());

    // the only matron: somebody else took over
    auto matron = game.girl(*game.brothel, JOB_MATRON, JOB_MATRON);
    REQUIRE(treatments::send(*matron, JOB_BOOBJOB));
    game.girl(*game.brothel, JOB_MATRON, JOB_MATRON);
    treatments::take_home(*matron);
    CHECK(matron->m_Building == game.brothel);
    CHECK(matron->is_resting());

    // moved by hand, she stays where the player put her
    auto moved = game.girl(*game.brothel, JOB_CLEANING, JOB_CLEANING);
    REQUIRE(treatments::send(*moved, JOB_BOOBJOB));
    game.brothel->add_girl(game.clinic->remove_girl(moved.get()), false);
    CHECK_FALSE(treatments::sent(*moved));
}

TEST_CASE("treatments: a girl taken out keeps what she has paid for") {
    g_Dice.seed(3);
    sClinicGame game;
    game.staff();
    auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_CLEANING);
    REQUIRE(treatments::send(*girl, JOB_COSMETICSURGERY));
    game.week();
    const int done = girl->get_treatment_progress();
    CHECK(done > 0);
    treatments::take_home(*girl);
    CHECK(girl->m_Building == game.brothel);
    CHECK(girl->m_DayJob == JOB_CLEANING);
    CHECK(offer(*girl, JOB_COSMETICSURGERY).Price == 0);
    REQUIRE(treatments::send(*girl, JOB_COSMETICSURGERY));
    game.week();
    CHECK(girl->get_treatment_progress() > done);
    CHECK_FALSE(told(*girl, "You paid"));
}

TEST_CASE("treatments: a save keeps where she belongs, and a patient of an older save finishes and rests") {
    g_Dice.seed(4);
    sClinicGame game;
    game.staff();
    auto girl = game.girl(*game.brothel, JOB_CLEANING, JOB_SECURITY);
    girl->SetName("Ivy", "", "Sent");
    REQUIRE(treatments::send(*girl, JOB_BOOBJOB));
    // planned in the schedule, as before
    auto old = game.girl(*game.clinic, JOB_BOOBJOB, JOB_BOOBJOB);
    old->SetName("Ida", "", "Planned");

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    g_Game->buildings().SaveXML(*root);

    cBuildingManager loaded;
    loaded.LoadXML(*root);
    int found = 0;
    for (auto& building : loaded.buildings()) {
        building->girls().apply([&](sGirl& other) {
            if (other.FullName() == girl->FullName()) {
                ++found;
                CHECK(treatments::sent(other));
                REQUIRE(other.m_Stay.Home != nullptr);
                CHECK(other.m_Stay.Home->name() == "Test Brothel");
                CHECK(other.m_Stay.DayJob == JOB_CLEANING);
                CHECK(other.m_Stay.NightJob == JOB_SECURITY);
            } else if (other.FullName() == old->FullName()) {
                ++found;
                CHECK_FALSE(treatments::sent(other));
                CHECK(other.m_DayJob == JOB_BOOBJOB);
            }
        });
    }
    CHECK(found == 2);

    for (int week = 0; week < 12 && old->m_DayJob == JOB_BOOBJOB; ++week) game.week();
    CHECK(old->is_resting());
    CHECK(old->m_Building == game.clinic);
}

TEST_CASE("treatments: the schedule of the clinic has only work") {
    sClinicGame game;
    auto& jobs = g_Game->job_manager();
    for (JOBS job : treatments::all()) CHECK_FALSE(jobs.is_in_filter(JOBFILTER_CLINICSTAFF, job));
    for (JOBS job : {JOB_CHAIRMAN, JOB_DOCTOR, JOB_NURSE, JOB_INTERN, JOB_JANITOR, JOB_COUNSELOR, JOB_RESTING}) {
        CHECK(jobs.is_in_filter(JOBFILTER_CLINICSTAFF, job));
    }
}
