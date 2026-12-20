/*
 * Willingness, practice, performance and earnings of the jobs (the job analysis before stage 2a).
 * Step 2-0: the post shift of the jobs runs again, so the girls learn from their work and are paid once.
 * Willingness: one number against the threshold of the intensity level (willingness.h).
 */

#include <algorithm>
#include <cctype>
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
#include "jobs/JobData.h"
#include "traits/ids.h"
#include "traits/ITraitsManager.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"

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
    auto& brothel = game.casino();      // the bar moved to the casino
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
    CHECK(level(JOB_BROTHELBARMAID) == 2);
    CHECK(level(JOB_CASINOSTRIPPER) == 2);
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

TEST_CASE("practice: quick while she is bad at it, slow once she is good") {
    test_game::sHeadlessGame game;
    auto girl = plain_girl(80, 80, 0, 50, 0);
    auto at = [&](int value, bool main) {
        girl->set_skill_direct(SKILL_SERVICE, value);
        return practice::expected_gain(*girl, SKILL_SERVICE, main);
    };
    CHECK(at(15, true) == doctest::Approx(1.5));
    CHECK(at(30, true) == doctest::Approx(1.5));
    CHECK(at(50, true) == doctest::Approx(1.0));
    CHECK(at(80, true) == doctest::Approx(0.25));
    CHECK(at(90, true) == doctest::Approx(0.0));
    CHECK(at(50, false) == doctest::Approx(0.12));
    CHECK(at(70, false) == doctest::Approx(0.0));

    girl->gain_trait(traits::QUICK_LEARNER);
    CHECK(at(50, true) == doctest::Approx(1.5));
    girl->lose_trait(traits::QUICK_LEARNER);
    girl->gain_trait(traits::SLOW_LEARNER);
    CHECK(at(50, true) == doctest::Approx(0.6));
}

TEST_CASE("practice takes the main skill above the level cap, and the save keeps it") {
    test_game::sHeadlessGame game;
    auto& brothel = game.casino();      // the bar moved to the casino
    auto girl = plain_girl(100, 90, 60, 50, 0);
    girl->set_status(STATUS_SLAVE);
    brothel.add_girl(girl);
    girl->m_DayJob = JOB_BARMAID;
    girl->m_NightJob = JOB_BARMAID;
    girl->set_skill_direct(SKILL_SERVICE, 15);
    REQUIRE(g_Game->get_skill_cap(SKILL_SERVICE, *girl) < 40);

    for (int week = 0; week < 10; ++week) {
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 90);
        girl->set_stat(STAT_HEALTH, 100);
        g_Game->NextWeek();
    }
    // the job analysis expects 43 after 10 weeks (20 shifts); levels add a little
    int service = girl->get_base_skill(SKILL_SERVICE);
    CHECK(service >= 36);
    CHECK(service <= 52);

    // gains from elsewhere do not push a practised skill back down to the cap
    if (g_Game->get_skill_cap(SKILL_SERVICE, *girl) < service) {
        girl->upd_skill(SKILL_SERVICE, 1);
        CHECK(girl->get_base_skill(SKILL_SERVICE) == service);
    }

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Girls");
    doc.InsertFirstChild(root);
    auto& el = girl->SaveGirlXML(*root);
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(&el));
    CHECK(loaded.get_base_skill(SKILL_SERVICE) == service);
}

TEST_CASE("performance: the level helps up to level 10, traits add at most +30, S only with both") {
    test_game::sHeadlessGame game;
    auto girl = plain_girl(80, 80, 0, 50, 0);
    girl->set_stat(STAT_SANITY, 50);
    for (STATS stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY}) girl->set_stat(stat, 100);
    girl->set_skill_direct(SKILL_SERVICE, 100);
    const auto* waitress = g_Game->job_manager().get_job(JOB_WAITRESS);
    REQUIRE(waitress);

    girl->set_stat(STAT_LEVEL, 0);
    CHECK(waitress->GetPerformance(*girl, true) == doctest::Approx(200).epsilon(0.001));
    girl->set_stat(STAT_LEVEL, 10);
    double best = waitress->GetPerformance(*girl, true);
    CHECK(best == doctest::Approx(230).epsilon(0.001));
    CHECK(std::string(cGirls::JobRatingGrade(best)) == "A");     // not S
    girl->set_stat(STAT_LEVEL, 20);
    CHECK(waitress->GetPerformance(*girl, true) == doctest::Approx(230).epsilon(0.001));

    // Waitress +25, Fleet of Foot +10, Maid +10: 45 together, but only 30 count
    girl->set_stat(STAT_LEVEL, 10);
    for (auto trait : {traits::WAITRESS, traits::FLEET_OF_FOOT, traits::MAID}) girl->gain_trait(trait);
    double with_traits = waitress->GetPerformance(*girl, true);
    CHECK(with_traits == doctest::Approx(260).epsilon(0.001));
    CHECK(std::string(cGirls::JobRatingGrade(with_traits)) == "S");

    // penalties count in full (Clumsy -20), they are not hidden in the bonus over +30;
    // Clumsy also lowers her agility, which counts with the weight 1 of 6
    girl->gain_trait(traits::CLUMSY);
    double factors = 2.0 * (3 * 100 + 100 + 100 + girl->agility()) / 6;
    CHECK(waitress->GetPerformance(*girl, true) == doctest::Approx(factors + 30 + 30 - 20).epsilon(0.001));
}

TEST_CASE("performance of a whore: the skill of the act counts more than her looks") {
    test_game::sHeadlessGame game;
    const auto* whore = g_Game->job_manager().get_job(JOB_WHOREBROTHEL);
    REQUIRE(whore);
    auto girl = plain_girl(80, 80, 0, 50, 0);
    girl->set_stat(STAT_SANITY, 50);
    girl->set_stat(STAT_LEVEL, 0);
    girl->set_stat(STAT_CONSTITUTION, 50);
    auto set_girl = [&](int skill, int looks) {
        for (SKILLS act : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_TITTYSEX, SKILL_HANDJOB})
            girl->set_skill_direct(act, skill);
        girl->set_stat(STAT_BEAUTY, looks);
        girl->set_stat(STAT_CHARISMA, looks);
        return whore->GetPerformance(*girl, true);
    };
    // skill 3, beauty 2, charisma 1, constitution 1
    double skilled = set_girl(100, 30);
    double pretty = set_girl(20, 90);
    CHECK(skilled == doctest::Approx(2.0 * (300 + 60 + 30 + 50) / 7).epsilon(0.01));
    CHECK(pretty == doctest::Approx(2.0 * (60 + 180 + 90 + 50) / 7).epsilon(0.01));
    CHECK(skilled > pretty);
}

TEST_CASE("earnings: one curve M for all jobs") {
    CHECK(income::multiplier(0) == doctest::Approx(0.1));
    CHECK(income::multiplier(40) == doctest::Approx(0.25));     // E: a quarter of C
    CHECK(income::multiplier(70) == doctest::Approx(0.55));
    CHECK(income::multiplier(100) == doctest::Approx(1.0));     // C: the base of the job
    CHECK(income::multiplier(145) == doctest::Approx(1.5));
    CHECK(income::multiplier(185) == doctest::Approx(2.0));     // A: twice C
    CHECK(income::multiplier(245) == doctest::Approx(3.0));     // S: three times C
    CHECK(income::multiplier(350) == doctest::Approx(4.0));
    CHECK(income::multiplier(500) == doctest::Approx(4.0));
    CHECK(income::multiplier(120) == doctest::Approx(1.0 + 0.5 * 20 / 45));
    // a shift earns half of the weekly base
    CHECK(income::shift_income(140, 100) == 70);
    CHECK(income::shift_income(70, 40) == 9);
    CHECK(income::shift_income(70, 185) == 70);
}

TEST_CASE("earnings: a waitress at grade C earns about the base of her job in a week") {
    test_game::sHeadlessGame game;
    auto& brothel = game.casino();      // the tables moved to the casino
    auto girl = add_worker(brothel, JOB_WAITRESS);
    // Service 3, Charisma 1, Intelligence 1, Agility 1: all at 50 is grade C (100) at level 0
    for (auto& trait : girl->get_trait_info()) girl->lose_trait(trait.trait->name().c_str());
    for (STATS stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY}) girl->set_stat(stat, 50);
    girl->set_skill_direct(SKILL_SERVICE, 50);
    girl->set_stat(STAT_LEVEL, 0);
    const auto* waitress = g_Game->job_manager().get_job(JOB_WAITRESS);
    REQUIRE(waitress->GetPerformance(*girl, true) == doctest::Approx(100).epsilon(0.01));

    int total = 0, shifts = 0;
    for (int week = 0; week < 3; ++week) {
        for (STATS stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY}) girl->set_stat(stat, 50);
        girl->set_skill_direct(SKILL_SERVICE, 50);
        girl->set_stat(STAT_LEVEL, 0);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 90);
        brothel.m_Fame = 100;           // a full house, so that she is not short of customers (the week resets it)
        g_Game->NextWeek();
        auto& events = girl->GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            const auto& text = events.GetMessage(i).GetMessage();
            // the pay summary of the shift: "... made 35 ..."
            auto at = text.find(" made ");
            if (at == std::string::npos || at + 6 >= text.size() || !std::isdigit((unsigned char)text[at + 6])) continue;
            total += std::stoi(text.substr(at + 6));
            ++shifts;
        }
    }
    REQUIRE(shifts >= 4);
    // the base of the waitress is 70 a week, 35 a shift; the events of the shift move her performance a little
    double mean = double(total) / shifts;
    CHECK(mean >= 26);
    CHECK(mean <= 44);
}

TEST_CASE("traits act where they describe the work (the trait table of the job analysis)") {
    test_game::sHeadlessGame game;
    auto girl = plain_girl(80, 80, 0, 50, 0);
    girl->set_stat(STAT_SANITY, 50);
    girl->set_stat(STAT_LEVEL, 0);
    // every factor at 100, so the stat effects of the traits do not show: only their direct bonus does
    for (STATS stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY, STAT_CONFIDENCE, STAT_CONSTITUTION,
                       STAT_REFINEMENT, STAT_BEAUTY}) girl->set_stat(stat, 100);
    for (SKILLS skill : {SKILL_SERVICE, SKILL_PERFORMANCE}) girl->set_skill_direct(skill, 100);
    auto perf = [&](JOBS job) { return g_Game->job_manager().get_job(job)->GetPerformance(*girl, true); };
    auto bonus = [&](JOBS job, const char* trait) {
        double before = perf(job);
        girl->gain_trait(trait);
        double after = perf(job);
        girl->lose_trait(trait);
        return after - before;
    };

    SUBCASE("a beautiful voice helps the singer, and is the opposite of Tone Deaf") {
        CHECK(bonus(JOB_SINGER, traits::BEAUTIFUL_VOICE) == doctest::Approx(25));
        const auto* spec = g_Game->traits().lookup(traits::BEAUTIFUL_VOICE);
        REQUIRE(spec);
        const auto& excluded = spec->exclusions();
        CHECK(std::find(excluded.begin(), excluded.end(), traits::TONE_DEAF) != excluded.end());
    }
    SUBCASE("Psychic reads the players at the card table, and nowhere else") {
        CHECK(bonus(JOB_DEALER, traits::PSYCHIC) == doctest::Approx(20));
        CHECK(bonus(JOB_WAITRESS, traits::PSYCHIC) == doctest::Approx(0));
    }
    SUBCASE("learning and meekness do not change how well she works") {
        for (auto trait : {traits::QUICK_LEARNER, traits::SLOW_LEARNER, traits::MEEK}) {
            CAPTURE(trait);
            CHECK(bonus(JOB_WAITRESS, trait) == doctest::Approx(0));
            CHECK(bonus(JOB_DEALER, trait) == doctest::Approx(0));
        }
    }
    SUBCASE("Aggressive hurts serving guests, not making music") {
        CHECK(bonus(JOB_WAITRESS, traits::AGGRESSIVE) == doctest::Approx(-15));
        CHECK(bonus(JOB_PIANO, traits::AGGRESSIVE) == doctest::Approx(0));
    }
    SUBCASE("the experts learn their skill half again as fast") {
        double plain = practice::multiplier(*girl, SKILL_SERVICE);
        girl->gain_trait(traits::WAITRESS);
        CHECK(practice::multiplier(*girl, SKILL_SERVICE) == doctest::Approx(1.5 * plain));
        girl->gain_trait(traits::SINGER);
        CHECK(practice::multiplier(*girl, SKILL_PERFORMANCE) == doctest::Approx(1.5 * plain));
    }
    SUBCASE("the Whore trait no longer makes her plainer") {
        int beauty = girl->beauty();
        girl->gain_trait(traits::WHORE);
        CHECK(girl->beauty() == beauty);
    }
}

namespace {
    /// a waitress of grade C (performance about 120), so the shift's performance neither adds to nor takes from her
    /// enjoyment
    /// her traits would move her performance and her enjoyment, and she may gain some at work
    void lose_all_traits(sGirl& girl) {
        for (const auto& info : girl.get_trait_info()) {
            girl.lose_trait(info.trait->name().c_str());
        }
    }

    void make_grade_c_waitress(sGirl& girl) {
        const auto* waitress = g_Game->job_manager().get_job(JOB_WAITRESS);
        lose_all_traits(girl);
        girl.set_stat(STAT_LEVEL, 0);
        girl.set_stat(STAT_EXP, 0);
        for (int v = 0; v <= 100; ++v) {
            for (STATS stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY}) girl.set_stat(stat, v);
            girl.set_skill_direct(SKILL_SERVICE, v);
            if (waitress->GetPerformance(girl, true) >= 115) break;
        }
    }
}

TEST_CASE("enjoyment: an ordinary shift leaves her liking of the work alone, an unhappy one lowers it") {
    test_game::sHeadlessGame game;
    auto& brothel = game.casino();      // the tables moved to the casino
    auto girl = add_worker(brothel, JOB_WAITRESS);
    const auto* waitress = g_Game->job_manager().get_job(JOB_WAITRESS);
    REQUIRE(waitress);
    lose_all_traits(*girl);
    girl->enjoyment(EActivity::SERVICE, -girl->enjoyment(EActivity::SERVICE));      // she starts at 0

    // happiness 75 (what the formula takes as neutral), rested, grade C: an ordinary shift. Only a rare unlucky shift
    // (the worst random roll together with a bad event) may teach her something.
    int lessons = 0;
    for (int week = 0; week < 10; ++week) {
        make_grade_c_waitress(*girl);
        girl->set_stat(STAT_HAPPINESS, 75);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        double performance = waitress->GetPerformance(*girl, true);
        REQUIRE(performance >= 100);
        REQUIRE(performance < 145);
        g_Game->NextWeek();
        lessons += count_events_containing(*girl, "working today");
    }
    lose_all_traits(*girl);
    CHECK(lessons <= 1);
    CHECK(std::abs(girl->enjoyment(EActivity::SERVICE)) <= 4);

    // very unhappy: every shift is clearly worse than an ordinary one, and she comes to dislike the work
    int start = girl->enjoyment(EActivity::SERVICE);
    int disliked = 0;
    for (int week = 0; week < 10; ++week) {
        make_grade_c_waitress(*girl);
        girl->set_stat(STAT_HAPPINESS, 10);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        g_Game->NextWeek();
        disliked += count_events_containing(*girl, "disliked working today");
    }
    lose_all_traits(*girl);
    CHECK(disliked >= 3);
    CHECK(girl->enjoyment(EActivity::SERVICE) <= start - 5);
    CHECK(game.sink->errors.empty());
}

TEST_CASE("happiness: an ordinary shift does not make a happy girl unhappy") {
    test_game::sHeadlessGame game;
    auto& brothel = game.casino();      // the tables moved to the casino
    auto girl = add_worker(brothel, JOB_WAITRESS);
    lose_all_traits(*girl);
    girl->enjoyment(EActivity::SERVICE, -girl->enjoyment(EActivity::SERVICE));
    girl->enjoyment(EActivity::SOCIAL, -girl->enjoyment(EActivity::SOCIAL));

    // she neither likes nor dislikes the work; a week of it should leave her about as happy as she was
    int total_loss = 0;
    const int weeks = 6;
    for (int week = 0; week < weeks; ++week) {
        make_grade_c_waitress(*girl);
        girl->set_stat(STAT_HAPPINESS, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        g_Game->NextWeek();
        total_loss += 90 - girl->happiness();
    }
    MESSAGE("happiness lost in a week: " << total_loss / double(weeks));
    CHECK(total_loss <= weeks);      // the old rule took about 2.5 a week
    CHECK(game.sink->errors.empty());
}
