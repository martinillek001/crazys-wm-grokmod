/*
 * Stage 1 of the rebuild: every job of every building works ten weeks without an error. An error in a job (an
 * exception) stops the shift of the girl, and before stage 1 some job texts did that every week.
 */

#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cJobManager.h"
#include "buildings/studio/cMovieStudio.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/centre/cCentre.h"
#include "buildings/src/clinic/cClinic.h"
#include "buildings/src/farm/cFarm.h"

namespace {
    constexpr int GIRLS_PER_JOB = 2;
    constexpr int WEEKS = 10;
    constexpr int GAMES = 3;            // the jobs are random; a few games reach the rarer texts

    void add_worker(cBuilding& building, JOBS job, int number) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        // the name tells which job an error came from
        girl->SetName(g_Game->job_manager().get_job_name(job), "", std::to_string(number));
        girl->set_stat(STAT_OBEDIENCE, 80);
        girl->set_stat(STAT_PCLOVE, 30);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
    }

    /// Puts girls on every job of the building and runs the weeks; returns the errors the player would have seen.
    std::vector<std::string> run_all_jobs(test_game::sHeadlessGame& game, cBuilding& building) {
        building.m_NumRooms = 250;
        building.m_MaxNumRooms = 250;
        for (int job = building.m_FirstJob; job <= building.m_LastJob; ++job) {
            for (int i = 1; i <= GIRLS_PER_JOB; ++i) {
                add_worker(building, static_cast<JOBS>(job), i);
            }
        }
        for (int week = 0; week < WEEKS; ++week) {
            g_Game->NextWeek();
        }
        return game.sink->errors;
    }

    std::string joined(const std::vector<std::string>& errors) {
        std::stringstream ss;
        for (auto& e : errors) ss << "\n  " << e;
        return ss.str();
    }
}

TEST_CASE("every job works ten weeks without an error") {
    struct sKind {
        const char* Name;
        BuildingType Type;
        std::function<cBuilding*()> Make;     // nullptr: the brothel or house of the headless game
    };
    const std::vector<sKind> kinds = {
            {"Brothel", BuildingType::BROTHEL, nullptr},
            {"House", BuildingType::HOUSE, nullptr},
            {"Clinic", BuildingType::CLINIC, [] { return new sClinic(); }},
            {"Centre", BuildingType::CENTRE, [] { return new sCentre(); }},
            {"Arena", BuildingType::ARENA, [] { return new sArena(); }},
            {"Farm", BuildingType::FARM, [] { return new sFarm(); }},
            {"Studio", BuildingType::STUDIO, [] { return new sMovieStudio(); }},
    };
    for (int round = 0; round < GAMES; ++round)
    for (const auto& kind : kinds) {
        test_game::sHeadlessGame game;
        cBuilding* building = nullptr;
        if (kind.Make) {
            building = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(kind.Make()));
        } else {
            building = g_Game->buildings().building_with_type(kind.Type, 0);
        }
        REQUIRE(building);
        auto errors = run_all_jobs(game, *building);
        INFO(std::string(kind.Name), ": ", errors.size(), " errors", joined(errors));
        CHECK(errors.empty());
    }
}
