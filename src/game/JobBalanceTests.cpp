/*
 * Willingness, practice, performance and earnings of the jobs (the job analysis before stage 2a).
 * Step 2-0: the post shift of the jobs runs again, so the girls learn from their work and are paid once.
 * Willingness: one number against the threshold of the intensity level (willingness.h).
 */

#include <algorithm>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "cEvents.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "jobs/cBasicJob.h"
#include "character/willingness.h"
#include "traits/ids.h"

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

namespace {
    /// a girl without traits, with the values of the examples in the job analysis
    std::shared_ptr<sGirl> plain_girl(int obedience, int happiness, int love, int spirit, int dignity) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, obedience);
        girl->set_stat(STAT_HAPPINESS, happiness);
        girl->set_stat(STAT_PCLOVE, love);
        girl->set_stat(STAT_PCFEAR, 0);
        girl->set_stat(STAT_SPIRIT, spirit);
        girl->set_stat(STAT_DIGNITY, dignity);
        girl->set_stat(STAT_LUST, 50);
        for (auto activity : ActivityRange) {
            girl->enjoyment(activity, -girl->enjoyment(activity));     // a new girl starts with random likes
        }
        return girl;
    }

    int chance_at(const sGirl& girl, int level) {
        willingness::sDemand demand;
        demand.Level = level;
        return willingness::evaluate(girl, demand).WillChance;
    }
}

TEST_CASE("willingness matches the table of the job analysis") {
    test_game::sHeadlessGame game;

    SUBCASE("a new slave serves, teases sometimes and mostly refuses sex") {
        auto girl = plain_girl(35, 100, 0, 45, 0);
        willingness::sDemand demand;
        CHECK(willingness::evaluate(*girl, demand).Score == 42);
        CHECK(chance_at(*girl, 0) == 0);
        CHECK(chance_at(*girl, 1) == 0);
        CHECK(chance_at(*girl, 2) == 9);
        CHECK(chance_at(*girl, 3) == 54);
        CHECK(chance_at(*girl, 4) == 84);
    }

    SUBCASE("an obedient, happy girl refuses nothing") {
        auto girl = plain_girl(98, 94, 30, 45, 0);
        willingness::sDemand demand;
        CHECK(willingness::evaluate(*girl, demand).Score == 83);
        for (int level = 0; level < willingness::NUM_LEVELS; ++level) {
            CHECK(chance_at(*girl, level) == 0);
        }
    }

    SUBCASE("dignity raises the threshold from level 2 on") {
        auto girl = plain_girl(98, 94, 30, 45, 80);
        CHECK(chance_at(*girl, 1) == 0);
        CHECK(chance_at(*girl, 4) == 9);
        willingness::sDemand demand;
        demand.Level = 4;
        CHECK(willingness::evaluate(*girl, demand).Reason == willingness::EReason::DIGNITY);
    }

    SUBCASE("a very unhappy obedient girl sometimes refuses sex") {
        auto girl = plain_girl(98, 20, 30, 45, 0);
        CHECK(chance_at(*girl, 3) == 0);
        CHECK(chance_at(*girl, 4) == 5);
        willingness::sDemand demand;
        demand.Level = 4;
        CHECK(willingness::evaluate(*girl, demand).Reason == willingness::EReason::HAPPINESS);
    }

    SUBCASE("three percent a missing point, at most 90") {
        auto girl = plain_girl(0, 0, 0, 100, 100);
        CHECK(chance_at(*girl, 4) == 90);
        willingness::sDemand demand;
        demand.Level = 4;
        CHECK(willingness::evaluate(*girl, demand).Reason == willingness::EReason::OBEDIENCE);
    }

    SUBCASE("the street and extreme content ask more") {
        auto girl = plain_girl(80, 80, 30, 50, 20);
        willingness::sDemand brothel;
        brothel.Level = 4;
        willingness::sDemand street = brothel;
        street.Extra = 10;
        willingness::sDemand extreme = brothel;
        extreme.Extreme = true;
        int base = willingness::evaluate(*girl, brothel).WillChance;
        CHECK(willingness::evaluate(*girl, street).WillChance == std::min(90, base + 30));
        CHECK(willingness::evaluate(*girl, extreme).WillChance == std::min(90, base + 45));
    }
}

TEST_CASE("the jobs ask for their intensity level") {
    test_game::sHeadlessGame game;
    auto& jobs = g_Game->job_manager();
    auto level = [&](JOBS job) {
        auto* basic = dynamic_cast<const cBasicJob*>(jobs.get_job(job));
        REQUIRE(basic);
        return basic->demand().Level;
    };
    CHECK(level(JOB_CLEANING) == 0);
    CHECK(level(JOB_BARMAID) == 0);
    CHECK(level(JOB_DEALER) == 0);
    CHECK(level(JOB_ESCORT) == 1);
    CHECK(level(JOB_BROTHELSTRIPPER) == 2);
    CHECK(level(JOB_SLEAZYBARMAID) == 2);
    CHECK(level(JOB_MASSEUSE) == 3);
    CHECK(level(JOB_WHOREBROTHEL) == 4);
    CHECK(level(JOB_WHORESTREETS) == 4);
    auto* street = dynamic_cast<const cBasicJob*>(jobs.get_job(JOB_WHORESTREETS));
    auto* brothel = dynamic_cast<const cBasicJob*>(jobs.get_job(JOB_WHOREBROTHEL));
    CHECK(street->demand().Extra == brothel->demand().Extra + 10);
    CHECK(dynamic_cast<const cBasicJob*>(jobs.get_job(JOB_FIGHTBEASTS))->demand().Danger > 0);
    CHECK(dynamic_cast<const cBasicJob*>(jobs.get_job(JOB_BARMAID))->demand().Danger == 0);
}

TEST_CASE("the job lists show the main reason for a refusal") {
    test_game::sHeadlessGame game;
    auto girl = plain_girl(98, 94, 30, 45, 80);
    game.brothel->add_girl(girl);
    const auto* whore = g_Game->job_manager().get_job(JOB_WHOREBROTHEL);
    auto estimate = whore->EstimateRefusal(*girl);
    CHECK(estimate.Chance == 9);
    CHECK(estimate.Reason == "ashamed (dignity)");
    CHECK(whore->EstimateRefuseChance(*girl) == 9);

    const auto* cleaning = g_Game->job_manager().get_job(JOB_CLEANING);
    auto none = cleaning->EstimateRefusal(*girl);
    CHECK(none.Chance == 0);
    CHECK(none.Reason.empty());
}

TEST_CASE("a slave who must work does not refuse, but pays with happiness") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    // without traits, so that nothing makes her willing (Nymphomaniac, Whore, ...)
    auto girl = plain_girl(0, 90, 0, 50, 50);
    girl->set_status(STATUS_SLAVE);
    brothel.add_girl(girl);
    girl->m_DayJob = JOB_WHOREBROTHEL;
    girl->m_NightJob = JOB_WHOREBROTHEL;
    const auto* whore = g_Game->job_manager().get_job(JOB_WHOREBROTHEL);
    REQUIRE(whore->EstimateRefuseChance(*girl) >= 50);

    SUBCASE("a free girl cannot be forced") {
        girl->remove_status(STATUS_SLAVE);
        girl->m_ForcedToWork = true;
        CHECK_FALSE(willingness::is_forced(*girl));
        CHECK(whore->EstimateRefuseChance(*girl) >= 50);
    }

    SUBCASE("forced, she works every shift and gets unhappy") {
        girl->m_ForcedToWork = true;
        auto estimate = whore->EstimateRefusal(*girl);
        CHECK(estimate.Forced);
        CHECK(estimate.Reason.find("forced") == 0);
        int worked = 0;
        int happiness_lost = 0;
        for (int week = 0; week < 3; ++week) {
            girl->set_stat(STAT_OBEDIENCE, 0);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_LUST, 0);       // no masturbating instead of working
            girl->set_stat(STAT_HAPPINESS, 90);
            g_Game->NextWeek();
            worked += girl->m_ObedienceTracker.WorkedLastWeek;
            happiness_lost += 90 - girl->happiness();
        }
        CHECK(worked == 6);
        CHECK(happiness_lost > 0);
    }

    SUBCASE("the flag is saved") {
        girl->m_ForcedToWork = true;
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Girls");
        doc.InsertFirstChild(root);
        auto& el = girl->SaveGirlXML(*root);
        sGirl loaded(false);
        REQUIRE(loaded.LoadGirlXML(&el));
        CHECK(loaded.m_ForcedToWork);

        // girls who are not forced write nothing, and old saves load as "not forced"
        girl->m_ForcedToWork = false;
        auto& el2 = girl->SaveGirlXML(*root);
        CHECK(el2.Attribute("ForcedToWork") == nullptr);
        sGirl old(false);
        REQUIRE(old.LoadGirlXML(&el2));
        CHECK_FALSE(old.m_ForcedToWork);
    }
}
