/*
 * Tests for stage 2a of the rebuild (see CHANGES.md and the study of the jobs and buildings): free time, the
 * customers a brothel attracts, the casino, the merged jobs, the clinic, the school and the workshop.
 */

#include <memory>
#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "jobs/FreeTime.h"

namespace {
    /// Not a random girl: random traits could make her refuse work or run away.
    std::shared_ptr<sGirl> plain_girl(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 50);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }
}

TEST_CASE("free time no longer trains a girl faster than work") {
    test_game::sHeadlessGame game;
    auto* house = g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    REQUIRE(house);
    auto girl = plain_girl(*house, JOB_RESTING);
    REQUIRE(girl->level() == 0);
    for (int week = 0; week < 10; ++week) g_Game->NextWeek();
    // 20 shifts of 5 experience reach level 1 at most. It used to be 101 a shift: level 5 after ten weeks.
    CHECK(FREE_TIME_EXPERIENCE == 5);
    CHECK(girl->level() <= 1);
}
