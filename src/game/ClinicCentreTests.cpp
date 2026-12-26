/*
 * Clinic treatments and therapies (the therapies moved here from the Community Centre), run through real weeks on a headless game:
 * a doctor operates on one patient per day shift, Cure Diseases works, and therapy makes progress
 * with a counselor (two patients per counselor and shift).
 */

#include <memory>
#include <string>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/clinic/cClinic.h"
#include "cEvents.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// A fresh headless game with one extra building; restores the previous global game afterwards.
    struct TreatmentGame {
        explicit TreatmentGame(cBuilding* building_) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
            building = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(building_));
            building->m_NumRooms = 20;
        }
        ~TreatmentGame() {
            g_Game = std::move(previous);
        }

        std::unique_ptr<IGame> previous;
        cBuilding* building = nullptr;
    };

    /// Not a random girl: random traits could make her refuse work or block a treatment.
    std::shared_ptr<sGirl> add_girl(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 100);
        girl->set_stat(STAT_CONFIDENCE, 100);
        girl->set_stat(STAT_INTELLIGENCE, 80);
        girl->set_stat(STAT_CONSTITUTION, 50);
        girl->set_skill_direct(SKILL_MEDICINE, 80);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }

    std::shared_ptr<sGirl> add_staff(cBuilding& building, JOBS job) {
        auto girl = add_girl(building, job);
        // counseling is social work: a girl who does not like it may refuse even when obedient
        girl->enjoyment(EActivity::SOCIAL, 100);
        girl->enjoyment(EActivity::MENTAL, 100);
        REQUIRE(g_Game->job_manager().get_job(job)->EstimateRefuseChance(*girl) == 0);
        return girl;
    }

    bool has_event_containing(sGirl& girl, const std::string& text) {
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos)
                return true;
        }
        return false;
    }
}

TEST_CASE("a doctor operates on two patients per day shift, the third one waits") {
    TreatmentGame game(new sClinic());
    auto& clinic = *game.building;
    add_staff(clinic, JOB_DOCTOR);
    auto first = add_girl(clinic, JOB_COSMETICSURGERY);
    auto second = add_girl(clinic, JOB_COSMETICSURGERY);
    auto third = add_girl(clinic, JOB_COSMETICSURGERY);

    CHECK_NOTHROW(g_Game->NextWeek());

    // two of them were operated on; the third one is told why she waits (this text was missing, and the error stopped
    // the rest of the clinic's shift)
    int treated = 0;
    for (const auto& girl : {first, second, third}) {
        if (girl->get_treatment_progress() > 0) ++treated;
        else CHECK(has_event_containing(*girl, "no doctor free"));
        // all stay in the clinic for their surgery
        CHECK(girl->m_DayJob == JOB_COSMETICSURGERY);
    }
    CHECK(treated == 2);
}

TEST_CASE("cure diseases makes progress with a doctor and a nurse") {
    TreatmentGame game(new sClinic());
    auto& clinic = *game.building;
    add_staff(clinic, JOB_DOCTOR);
    add_staff(clinic, JOB_NURSE);
    auto patient = add_girl(clinic, JOB_CUREDISEASES);
    patient->gain_trait("Herpes");
    REQUIRE(patient->has_active_trait("Herpes"));

    // Cure Diseases has no fixed duration; dividing by it crashed the game
    CHECK_NOTHROW(g_Game->NextWeek());
    CHECK(patient->get_treatment_progress() > 0);
    CHECK(has_event_containing(*patient, "to get her diseases treated"));
}

TEST_CASE("every therapy makes progress with a counselor") {
    // Two bugs sent every patient back to the waiting room: the counselor was looked for before she had started her
    // shift, and Rehab, Therapy and Extreme Therapy listed the traits they remove in a form the game did not read.
    struct Case { JOBS job; const char* trait; };
    for (auto [job, trait] : {Case{JOB_REHAB, traits::ALCOHOLIC}, Case{JOB_THERAPY, traits::NERVOUS},
                              Case{JOB_ANGER, traits::AGGRESSIVE}, Case{JOB_EXTHERAPY, traits::BROKEN_WILL}}) {
        CAPTURE(trait);
        TreatmentGame game(new sClinic());
        auto& clinic = *game.building;
        add_staff(clinic, JOB_COUNSELOR);
        auto patient = add_girl(clinic, job);
        patient->gain_trait(trait);
        REQUIRE(patient->has_active_trait(trait));
        REQUIRE(g_Game->job_manager().get_job(job)->IsJobValid(*patient, false).IsValid);

        CHECK_NOTHROW(g_Game->NextWeek());
        CHECK(patient->m_DayJob == job);
        // a patient may fight with her counselor (a fixed chance per shift, up to 25 %), which takes the night's
        // progress away again; otherwise the week brings progress
        bool fought = has_event_containing(*patient, "fought");
        CHECK((patient->get_treatment_progress() > 0 || fought));
        CHECK(has_event_containing(*patient, "in progress"));
        CHECK_FALSE(has_event_containing(*patient, "waiting room"));
    }
}

TEST_CASE("a counselor takes two patients per shift, a third one waits in therapy") {
    TreatmentGame game(new sClinic());
    auto& clinic = *game.building;
    add_staff(clinic, JOB_COUNSELOR);
    std::vector<std::shared_ptr<sGirl>> patients;
    for (int i = 0; i < 3; ++i) {
        auto patient = add_girl(clinic, JOB_THERAPY);
        patient->gain_trait(traits::NERVOUS);
        REQUIRE(patient->has_active_trait(traits::NERVOUS));
        patients.push_back(patient);
    }

    for (int week = 0; week < 3; ++week) {
        CHECK_NOTHROW(g_Game->NextWeek());
    }

    int waited = 0;
    for (auto& patient : patients) {
        // nobody is sent away, and nobody is stuck: each one either still is in therapy or has finished it
        CHECK((patient->m_DayJob == JOB_THERAPY || !patient->has_active_trait(traits::NERVOUS)));
        if (has_event_containing(*patient, "has no counselor")) ++waited;
    }
    CHECK(waited >= 1);
}

TEST_CASE("without any counselor a patient goes back to the waiting room") {
    TreatmentGame game(new sClinic());
    auto patient = add_girl(*game.building, JOB_THERAPY);
    patient->gain_trait(traits::NERVOUS);
    REQUIRE(patient->has_active_trait(traits::NERVOUS));

    CHECK_NOTHROW(g_Game->NextWeek());
    CHECK(patient->m_DayJob == JOB_RESTING);
    CHECK(patient->get_treatment_progress() == 0);
}
