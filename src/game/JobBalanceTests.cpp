/*
 * Willingness, practice, performance and earnings of the jobs (the job analysis before stage 2a).
 * Step 2-0: the post shift of the jobs runs again, so the girls learn from their work and are paid once.
 */

#include <algorithm>
#include <memory>
#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "cEvents.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"

namespace {
    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        girl->set_status(STATUS_SLAVE);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 60);
        girl->set_stat(STAT_HAPPINESS, 90);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }

    int count_events_containing(const sGirl& girl, const std::string& text) {
        auto& events = girl.GetEvents();
        int count = 0;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos)
                ++count;
        }
        return count;
    }

    /// experience that counts the levels, so that a level up does not look like a loss
    int total_experience(const sGirl& girl) {
        int total = girl.exp();
        for (int level = 0; level < girl.level(); ++level) {
            total += std::min(32000, (level + 1) * 100);    // cGirls::GetRequiredXP
        }
        return total;
    }
}

TEST_CASE("a barmaid learns from her work and is paid once a shift") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    auto girl = add_worker(brothel, JOB_BARMAID);
    girl->set_skill(SKILL_SERVICE, 15);
    const int start_xp = total_experience(*girl);
    const int start_service = girl->service();

    for (int week = 0; week < 10; ++week) {
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 90);
        g_Game->NextWeek();
        REQUIRE(girl->m_Building == &brothel);
        // one summary for each shift she worked, not a second one from the building
        int worked = count_events_containing(*girl, "She gained:");
        CHECK(count_events_containing(*girl, "In total, she got") == worked);
        CHECK(worked <= 2);
    }

    CHECK(total_experience(*girl) > start_xp + 100);
    CHECK(girl->service() > start_service);
    CHECK(game.sink->errors.empty());
}
