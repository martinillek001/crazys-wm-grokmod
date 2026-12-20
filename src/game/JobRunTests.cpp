/*
 * Stage 1 of the rebuild: every job of every building works ten weeks without an error. An error in a job (an
 * exception) stops the shift of the girl, and before stage 1 some job texts did that every week.
 */

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "buildings/studio/cMovieStudio.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/casino/cCasino.h"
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

    /// The building that offers the job: the brothel of the headless game, or a new casino for the casino jobs.
    cBuilding& workplace(test_game::sHeadlessGame& game, JOBS job) {
        if (game.brothel->offers_job(job)) return *game.brothel;
        return game.casino();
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
            {"Casino", BuildingType::CASINO, [] { return new sCasino(); }},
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

// Not run with the other tests: it measures, it does not check. Run it to see what the balance does:
//   WhoreMasterTest -tc="measure the yield of the brothel jobs" --no-skip
// For each job, five girls (slaves, then free girls) and a cleaner work ten weeks in a new brothel, six times.
// The table shows the player's gold per week (negative: the job costs more than it brings), the fame and level the
// girls reach and how many of the five still work the job at the end.
// The job analysis: the girls learn by practice, so the yield grows; WM_YIELD_WEEKS=50 measures a year instead of the
// ten weeks.
TEST_CASE("measure the yield of the brothel jobs" * doctest::skip()) {
    const char* weeks_env = std::getenv("WM_YIELD_WEEKS");
    const int weeks = weeks_env ? std::max(1, std::atoi(weeks_env)) : WEEKS;
    const std::vector<JOBS> jobs = {
            JOB_RESTING, JOB_WHOREBROTHEL, JOB_WHORESTREETS, JOB_MASSEUSE, JOB_BROTHELSTRIPPER, JOB_BROTHELBARMAID,
            JOB_ESCORT, JOB_BARMAID, JOB_WAITRESS, JOB_SINGER, JOB_PIANO, JOB_BARCOOK, JOB_DEALER, JOB_ENTERTAINMENT,
            JOB_XXXENTERTAINMENT, JOB_CASINOSTRIPPER, JOB_CUSTOMERSERVICE, JOB_ADVERTISING, JOB_CLEANING, JOB_SECURITY};
    constexpr int RUNS = 6;
    MESSAGE("job\tgirls\tgold/week\tfame\tlevel\tstill on the job");
    for (bool slave : {true, false}) {
        for (JOBS job : jobs) {
            double gold = 0, fame = 0, level = 0, remaining = 0;
            std::string name;
            for (int run = 0; run < RUNS; ++run) {
                test_game::sHeadlessGame game;
                name = g_Game->job_manager().get_job_name(job);    // g_Game is gone after the run
                auto& brothel = workplace(game, job);     // the casino jobs run in a casino
                for (int i = 0; i < 5; ++i) add_worker(brothel, job, i + 1);
                add_worker(brothel, JOB_CLEANING, 99);
                brothel.girls().apply([&](sGirl& girl) {
                    if (slave) girl.set_status(STATUS_SLAVE); else girl.remove_status(STATUS_SLAVE);
                });
                const long start = g_Game->gold().ival();
                for (int week = 0; week < weeks; ++week) g_Game->NextWeek();
                gold += (g_Game->gold().ival() - start) / double(weeks);
                brothel.girls().apply([&](sGirl& girl) {
                    if (girl.m_DayJob != job && girl.m_PrevDayJob != job) return;
                    fame += girl.fame();
                    level += girl.level();
                    remaining += 1;
                });
            }
            std::stringstream row;
            row << std::fixed;
            row.precision(1);
            row << name << '\t' << (slave ? "slaves" : "free") << '\t'
                << gold / RUNS << '\t' << (remaining ? fame / remaining : 0.0) << '\t'
                << (remaining ? level / remaining : 0.0) << '\t' << remaining / RUNS;
            MESSAGE(row.str());
        }
    }
}

// Not run with the other tests: it measures, it does not check. Run it to see what one more girl brings to a staffed
// building (stage 2a: the customers come for the services and every service has a capacity, so a building of one
// job measures little):
//   WhoreMasterTest -tc="measure the yield of one more girl in a staffed brothel and casino" --no-skip
// The brothel has 4 whores, a masseuse, a stripper, a barmaid and two cleaners (the study's brothel of eight; one
// cleaner cannot keep up with it, and from week 8 the dirt drives the customers away); the casino 3 dealers, a barmaid,
// a waitress, a cook, a singer, an entertainer, an escort and a cleaner. One more slave rests
// there; the table shows the player's gold per week of the staffed building and what that girl adds on each job
// (against resting, like the targets of the study). WM_YIELD_WEEKS=50 measures a year, WM_YIELD_RUNS the games.
TEST_CASE("measure the yield of one more girl in a staffed brothel and casino" * doctest::skip()) {
    const char* weeks_env = std::getenv("WM_YIELD_WEEKS");
    const int weeks = weeks_env ? std::max(1, std::atoi(weeks_env)) : WEEKS;
    const char* runs_env = std::getenv("WM_YIELD_RUNS");
    const int runs = runs_env ? std::max(1, std::atoi(runs_env)) : 6;

    struct sSetup {
        const char* Name;
        bool Casino;
        std::vector<std::pair<JOBS, int>> Staff;
        std::vector<JOBS> Candidates;
    };
    const std::vector<sSetup> setups = {
            {"brothel", false,
             {{JOB_WHOREBROTHEL, 4}, {JOB_MASSEUSE, 1}, {JOB_BROTHELSTRIPPER, 1}, {JOB_BROTHELBARMAID, 1},
              {JOB_CLEANING, 2}},
             {JOB_WHOREBROTHEL, JOB_MASSEUSE, JOB_BROTHELSTRIPPER, JOB_BROTHELBARMAID, JOB_WHORESTREETS}},
            {"casino", true,
             {{JOB_DEALER, 3}, {JOB_BARMAID, 1}, {JOB_WAITRESS, 1}, {JOB_BARCOOK, 1}, {JOB_SINGER, 1},
              {JOB_ENTERTAINMENT, 1}, {JOB_ESCORT, 1}, {JOB_CLEANING, 1}},
             {JOB_DEALER, JOB_BARMAID, JOB_WAITRESS, JOB_BARCOOK, JOB_SINGER, JOB_PIANO, JOB_ENTERTAINMENT,
              JOB_XXXENTERTAINMENT, JOB_CASINOSTRIPPER, JOB_ESCORT}},
    };

    // the player's gold per week, averaged over the games
    std::string job_name;
    auto measure = [&](const sSetup& setup, JOBS candidate) {
        double gold = 0;
        for (int run = 0; run < runs; ++run) {
            // the same dice for every candidate: the same girls and mostly the same events, so the difference is
            // the candidate's job and not the luck of the game
            g_Dice.seed(7919u * (run + 1));
            test_game::sHeadlessGame game;
            job_name = g_Game->job_manager().get_job_name(candidate);    // g_Game is gone after the run
            cBuilding& building = setup.Casino ? game.casino() : *game.brothel;
            int number = 1;
            for (auto& entry : setup.Staff) {
                for (int i = 0; i < entry.second; ++i) add_worker(building, entry.first, number++);
            }
            add_worker(building, JOB_RESTING, 99);
            building.girls().apply([&](sGirl& girl) {
                girl.set_status(STATUS_SLAVE);
                // the same girl in every setup: only her job differs
                if (girl.m_DayJob == JOB_RESTING) { girl.m_DayJob = candidate; girl.m_NightJob = candidate; }
            });
            const long start = g_Game->gold().ival();
            for (int week = 0; week < weeks; ++week) g_Game->NextWeek();
            gold += (g_Game->gold().ival() - start) / double(weeks);
        }
        return gold / runs;
    };

    MESSAGE("building\tone more girl on\tgold/week\tadded by her");
    for (auto& setup : setups) {
        const double base = measure(setup, JOB_RESTING);
        std::stringstream row;
        row << std::fixed;
        row.precision(1);
        row << setup.Name << "\t(resting)\t" << base << "\t0";
        MESSAGE(row.str());
        for (JOBS candidate : setup.Candidates) {
            const double gold = measure(setup, candidate);
            std::stringstream line;
            line << std::fixed;
            line.precision(1);
            line << setup.Name << '\t' << job_name << '\t' << gold << '\t'
                 << gold - base;
            MESSAGE(line.str());
        }
    }
}

// Not run with the other tests: it measures, it does not check. Run it to see the earnings curve of the job analysis:
//   WhoreMasterTest -tc="measure the earnings curve of the jobs" --no-skip
// For each job, three slaves at the grades E, C and A (all inputs of her performance set to the same value) work eight
// weeks beside six resting girls; the table shows what the job earns per girl and week (the player's gold and her
// share), against the same girls resting. The job analysis expects E a quarter of C and A twice C.
TEST_CASE("measure the earnings curve of the jobs" * doctest::skip()) {
    const std::vector<JOBS> jobs = {
            JOB_WHOREBROTHEL, JOB_WHORESTREETS, JOB_MASSEUSE, JOB_BROTHELSTRIPPER, JOB_BROTHELBARMAID,
            JOB_BARMAID, JOB_WAITRESS, JOB_SINGER, JOB_PIANO, JOB_BARCOOK, JOB_DEALER, JOB_ENTERTAINMENT,
            JOB_XXXENTERTAINMENT, JOB_CASINOSTRIPPER, JOB_ESCORT};
    const std::vector<std::pair<const char*, int>> grades = {{"E", 40}, {"C", 100}, {"A", 185}};
    constexpr int CURVE_WEEKS = 8;
    constexpr int CURVE_RUNS = 3;
    auto set_inputs = [](sGirl& girl, const IGenericJob& job, int value) {
        // the inputs of her performance: everything the job looks at, and the sex skills for the whore
        for (auto stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY, STAT_CONFIDENCE,
                          STAT_CONSTITUTION, STAT_STRENGTH, STAT_REFINEMENT}) girl.set_stat(stat, value);
        for (int skill = 0; skill < NUM_SKILLS; ++skill) girl.set_skill_direct(static_cast<SKILLS>(skill), value);
        (void)job;
    };
    MESSAGE("job\tgrade\tperformance\tgold/girl/week");
    for (JOBS job : jobs) {
        for (auto [grade, target] : grades) {
            double gold = 0, performance = 0;
            std::string name;
            for (int run = 0; run < CURVE_RUNS; ++run) {
                for (bool working : {true, false}) {
                    test_game::sHeadlessGame game;
                    name = g_Game->job_manager().get_job_name(job);
                    const auto& the_job = *g_Game->job_manager().get_job(job);
                    auto& brothel = workplace(game, job);
                    brothel.m_NumRooms = 30;
                    for (int i = 0; i < 6; ++i) add_worker(brothel, JOB_RESTING, 90 + i);
                    std::vector<sGirl*> test_girls;
                    std::vector<int> values;
                    for (int i = 0; i < 3; ++i) {
                        add_worker(brothel, working ? job : JOB_RESTING, i + 1);
                        sGirl* girl = nullptr;
                        brothel.girls().apply([&](sGirl& g) { if (!girl && (g.m_DayJob == (working ? job : JOB_RESTING))
                                                                    && std::find(test_girls.begin(), test_girls.end(), &g) == test_girls.end()
                                                                    && g.FullName().find(std::to_string(i + 1)) != std::string::npos) girl = &g; });
                        REQUIRE(girl);
                        girl->set_status(STATUS_SLAVE);
                        girl->set_stat(STAT_LEVEL, 0);
                        int lo = 0, hi = 100;
                        for (int step = 0; step < 10; ++step) {
                            int mid = (lo + hi) / 2;
                            set_inputs(*girl, the_job, mid);
                            if (the_job.GetPerformance(*girl, true) < target) lo = mid; else hi = mid;
                        }
                        test_girls.push_back(girl);
                        values.push_back(hi);
                    }
                    const long start = g_Game->gold().ival();
                    long money = 0;
                    for (auto* girl : test_girls) money -= girl->m_Money;
                    for (int week = 0; week < CURVE_WEEKS; ++week) {
                        for (std::size_t i = 0; i < test_girls.size(); ++i) {
                            auto* girl = test_girls[i];
                            set_inputs(*girl, the_job, values[i]);
                            girl->set_stat(STAT_LEVEL, 0);
                            girl->set_stat(STAT_OBEDIENCE, 100);
                            girl->set_stat(STAT_HAPPINESS, 90);
                            girl->set_stat(STAT_HEALTH, 100);
                            girl->set_stat(STAT_TIREDNESS, 0);
                            girl->set_stat(STAT_DIGNITY, -30);
                            if (working) performance += the_job.GetPerformance(*girl, true);
                        }
                        g_Game->NextWeek();
                    }
                    for (auto* girl : test_girls) money += girl->m_Money;
                    double per_girl_week = double(g_Game->gold().ival() - start + money) / CURVE_WEEKS / test_girls.size();
                    gold += working ? per_girl_week : -per_girl_week;
                }
            }
            std::stringstream row;
            row << std::fixed;
            row.precision(0);
            row << name << '\t' << grade << '\t' << performance / (CURVE_RUNS * CURVE_WEEKS * 3) << '\t' << gold / CURVE_RUNS;
            MESSAGE(row.str());
        }
    }
}
