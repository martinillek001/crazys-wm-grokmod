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


// The chariot races of the arena, first stage: a race of four, the leagues, the big race and the job (Races.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "Races.h"
#include "League.h"
#include "Stable.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "ScreenTestGame.h"
#include "screens/cScreenLeague.h"

extern cRng g_Dice;

namespace {
    using league::EOwner;

    races::cRaces& the_races() { return g_Game->races(); }

    /// All that counts in a race is `level`.
    std::shared_ptr<sGirl> racer(int level, const std::string& name = "Mira", double experience = 0) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_FAME, 0);
        girl->m_Racing.Experience = experience;
        girl->house(60);
        return girl;
    }

    void refresh(sGirl& girl, bool heal = true) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RACER;
        girl.m_NightJob = JOB_RESTING;
        if (heal) girl.m_Gladiator.HealedWeek = 0;
    }

    cBuilding& new_arena(const char* name = "Sands") {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, name, BuildingType::ARENA});
    }

    bool says(const sGirl& girl, const std::string& text) {
        for (int i = 0; i < girl.GetEvents().GetNumEvents(); ++i) {
            if (girl.GetEvents().GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    using test_game::sNames;

    void check_places() {
        for (int league = races::GOLD; league < races::QUALIFICATION; ++league) {
            CAPTURE(league);
            CHECK(the_races().table(league).size() == static_cast<std::size_t>(races::PLACES[league]));
        }
        CHECK(the_races().table(races::QUALIFICATION).size() >= static_cast<std::size_t>(races::LEAST_CANDIDATES));
    }

    /// The end of a week for the two leagues alone.
    void only_the_leagues() {
        the_races().week_end();
        g_Game->league().week_end();
        g_Game->advance_date();
    }

    void shift_week(cBuilding& arena) {
        arena.BeginWeek();
        arena.RunShift(false);
        arena.RunShift(true);
        g_Game->league().play_out();
        the_races().play_out();
        arena.EndWeek();
        only_the_leagues();
    }

    races::Field field(double strength) {
        races::Field result;
        for (int i = 0; i < races::FIELD; ++i) result[i] = {strength, i, -1, {}};
        return result;
    }
}

TEST_CASE("Races: the four ways beat each other in a circle") {
    for (int way = 0; way < races::NUM_WAYS; ++way) {
        int beaten = 0;
        for (int other = 0; other < races::NUM_WAYS; ++other) beaten += races::data(other).Beats == way;
        CHECK(beaten == 1);
        CHECK(races::data(races::data(races::data(races::data(way).Beats).Beats).Beats).Beats == way);
    }
    auto four = field(60);
    for (int i = 0; i < races::FIELD; ++i) CHECK(races::advantage(four, i) == doctest::Approx(0));
    for (int i = 1; i < races::FIELD; ++i) four[i].Way = races::LEADS;
    four[0].Way = races::FOLLOWS;
    CHECK(races::advantage(four, 0) == doctest::Approx(9));
    CHECK(races::advantage(four, 1) == doctest::Approx(-3));
    // her second way is taken only if it is better
    four[0] = {60, races::FINISHER, races::FOLLOWS, {}};
    races::choose_ways(four);
    CHECK(four[0].Way == races::FOLLOWS);
    races::choose_ways(four);
    CHECK(four[0].Way == races::FOLLOWS);
}

TEST_CASE("Races: luck is 15 percent, and the chances shown are those of the race") {
    g_Dice.seed(11);
    auto four = field(75);
    four[0].Strength = 81;
    four[3].Strength = 66;
    four[1].Parts = {-3, 9, -3, -3};
    const auto expected = races::chances(four);
    CHECK(std::accumulate(expected.begin(), expected.end(), 0.0) == doctest::Approx(1));
    constexpr int RUNS = 20000;
    std::array<int, races::FIELD> wins{};
    for (int i = 0; i < RUNS; ++i) {
        const auto race = races::run(four);
        ++wins[race.order()[0]];
        std::set<int> all(race.order().begin(), race.order().end());
        REQUIRE(all.size() == races::FIELD);
        REQUIRE(race.Gained != race.Lost);
    }
    for (int i = 0; i < races::FIELD; ++i) {
        CAPTURE(i);
        CHECK(std::abs(wins[i] / double(RUNS) - expected[i]) < 0.02);
    }
    // the strongest is the favourite, and the weakest still wins sometimes
    CHECK(expected[0] > 0.3);
    CHECK(expected[3] > 0.05);
}

TEST_CASE("Races: no way of driving is better than the others") {
    g_Dice.seed(23);
    for (const bool second : {false, true}) {
        CAPTURE(second);
        std::array<int, races::NUM_WAYS> wins{}, starts{};
        for (int i = 0; i < 40000; ++i) {
            races::Field four;
            for (auto& her : four) {
                her.Strength = gladiators::around(68, 6);
                double mean = 0;
                for (double& part : her.Parts) mean += (part = gladiators::around(0, 5)) / races::PARTS;
                for (double& part : her.Parts) part -= mean;
                const auto best = std::max_element(her.Parts.begin(), her.Parts.end());
                her.Way = static_cast<int>(best - her.Parts.begin());
                if (!second) continue;
                for (int part = 0; part < races::PARTS; ++part) {
                    if (part != her.Way && (her.Second < 0 || her.Parts[part] > her.Parts[her.Second])) her.Second = part;
                }
            }
            races::choose_ways(four);
            for (const auto& her : four) ++starts[her.Way];
            ++wins[four[races::run(four).order()[0]].Way];
        }
        const auto [least, most] = std::minmax({wins[0] / double(starts[0]), wins[1] / double(starts[1]), wins[2] / double(starts[2]), wins[3] / double(starts[3])});
        MESSAGE("the ways win from " << 100 * least << " to " << 100 * most << " % of their races");
        CHECK(most - least < 0.02);
    }
}

TEST_CASE("Races: a race teaches, and a careful driver is hurt less") {
    CHECK(races::experience_gain(0, 0) > races::experience_gain(0, 1));
    CHECK(races::experience_gain(50, 0) < races::experience_gain(0, 0));
    CHECK(races::wound_chance(races::NORMAL, true) == doctest::Approx(0.01));
    CHECK(races::wound_chance(races::NORMAL, false) == doctest::Approx(0.05));
    CHECK(races::wound_chance(races::ALL_OUT, false) == doctest::Approx(0.15));
    CHECK(races::wound_chance(races::CAREFUL, false) == doctest::Approx(0.05 / 3));
}

TEST_CASE("Races: three leagues begin by themselves and keep their places for three years") {
    const sNames names;
    test_game::sHeadlessGame game;
    check_places();
    CHECK(the_races().racers().size() >= 64);
    std::array<double, races::NUM_LEAGUES> mean{};
    for (int league = races::GOLD; league < races::NUM_LEAGUES; ++league) {
        const auto women = the_races().table(league);
        for (const auto* woman : women) mean[league] += the_races().strength(*woman).total() / static_cast<double>(women.size());
        if (league) CHECK(mean[league] < mean[league - 1]);
        // the first heats go by the strength on the screen
        for (std::size_t i = 1; i < women.size(); ++i) CHECK(the_races().strength(*women[i - 1]).total() >= the_races().strength(*women[i]).total());
    }
    std::array<int, races::NUM_WAYS> wins{}, starts{};
    std::array<int, races::NUM_LEAGUES> favourites{}, heats{};
    int champions = 0;
    for (int week = 0; week < 156; ++week) {
        const int round = g_Game->league().round();
        const bool big = g_Game->league().cup_week();
        CHECK(round == week % 13 + 1);
        std::map<int, std::vector<races::sHeat>> plan;
        std::map<int, std::pair<int, double>> before;       // the way and the strength
        std::map<int, int> won;
        for (int league = races::GOLD; league < races::NUM_LEAGUES; ++league) plan[league] = the_races().heats(league);
        for (const auto& [id, woman] : the_races().racers()) {
            before[id] = {the_races().way(woman), the_races().strength(woman).total()};
            won[id] = woman.Wins;
        }
        CHECK(plan[0].size() == (big ? 0u : 3u));
        the_races().play_out();
        if (!big) {
            for (const auto& [id, woman] : the_races().racers()) {
                if (woman.RacedWeek != week || !before.count(id)) continue;
                ++starts[before[id].first];
                wins[before[id].first] += woman.Wins - won[id];
            }
            for (auto& [league, all] : plan) {
                for (const auto& heat : all) {
                    const auto best = std::max_element(heat.Women.begin(), heat.Women.end(), [&](int a, int b) { return before[a].second < before[b].second; });
                    if (std::count(heat.Women.begin(), heat.Women.end(), 0)) continue;
                    ++heats[league];
                    const auto* favourite = the_races().find(*best);
                    favourites[league] += favourite && favourite->Wins > won[*best];
                }
            }
            // everybody raced for 5, 3, 2 and 1 points, and the main race gave 3 more
            if (round == 1) {
                int points = 0;
                for (const auto* woman : the_races().table(races::GOLD)) points += woman->Points;
                CHECK(points <= 36);
                CHECK(points >= 20);
            }
        } else {
            CHECK(the_races().big_race().Heats.size() == 7);
            CHECK_FALSE(the_races().big_race().Champion.empty());
            ++champions;
        }
        only_the_leagues();
        check_places();
        if (big) for (const auto& [id, woman] : the_races().racers()) CHECK(woman.Points == 0);
    }
    CHECK(champions == 12);
    for (int league = 0; league < races::NUM_LEAGUES; ++league) {
        MESSAGE("league " << league << ": strength at the start " << mean[league] << ", the strongest wins " << 100.0 * favourites[league] / heats[league] << " %");
        CHECK(favourites[league] > 0.3 * heats[league]);
        CHECK(favourites[league] < 0.65 * heats[league]);
    }
    for (int way = 0; way < races::NUM_WAYS; ++way) {
        MESSAGE(std::string(races::data(way).Name) << ": " << 100.0 * wins[way] / starts[way] << " % of " << starts[way]);
        CHECK(std::abs(wins[way] / double(starts[way]) - 0.25) < 0.05);
    }
}

TEST_CASE("Races: nothing else in the game notices them") {
    const sNames names;
    const auto roll = [](bool races) {
        g_Dice.seed(5);
        test_game::sHeadlessGame game;
        g_Game->league().fighters();
        if (races) for (int i = 0; i < 3; ++i) the_races().play_out(), the_races().heats(0);
        return g_Dice.random(1 << 30);
    };
    CHECK(roll(false) == roll(true));
}

TEST_CASE("Races: a girl with the job races by day, is paid for it and pays for the horses") {
    const sNames names;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = racer(60);
    arena.add_girl(mira);
    refresh(*mira);
    the_races().sign_up();
    const auto* her = the_races().find(*mira);
    REQUIRE(her);
    CHECK(her->League == races::QUALIFICATION);
    const auto [number, heat] = the_races().heat_of(*her);
    CHECK(number >= 0);
    CHECK(the_races().chance(*her, heat) > 0);
    arena.BeginWeek();
    arena.m_Finance.zero();
    arena.RunShift(false);
    CHECK(mira->m_Racing.Races == 1);
    CHECK(mira->m_Racing.Experience > 0);
    CHECK(says(*mira, "She came "));
    CHECK(says(*mira, "It was the first race of Mira"));
    CHECK(says(*mira, "The crowd paid "));
    CHECK(the_races().find(*mira)->RacedWeek == 0);
    CHECK(the_races().find(*mira)->Form.size() == 1);
    CHECK(arena.m_Finance.total_upkeep() == stable::RENT + stable::REPAIRS + stable::STEP_POINTS);
    CHECK(arena.m_Finance.total_earned() > 0);
    arena.RunShift(true);
    CHECK(mira->m_Racing.Races == 1);       // once a week
    arena.EndWeek();
    CHECK(g_Game->job_manager().get_job(JOB_RACER)->IsJobValid(*mira, false).IsValid);
    CHECK_FALSE(g_Game->job_manager().get_job(JOB_RACER)->IsJobValid(*mira, true).IsValid);
    // a wound keeps her out, and nobody races for nothing
    only_the_leagues();
    mira->m_Gladiator.HealedWeek = static_cast<int>(g_Game->get_weeks_played()) + 1;
    CHECK(the_races().heat_of(*the_races().find(*mira)).first == -1);
    arena.RunShift(false);
    CHECK(mira->m_Racing.Races == 1);
}

TEST_CASE("Races: a woman either races or fights") {
    const sNames names;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = racer(60);
    arena.add_girl(mira);
    refresh(*mira);
    mira->m_DayJob = JOB_RESTING;
    mira->m_NightJob = JOB_FIGHTARENAGIRLS;
    g_Game->league().sign_up();
    REQUIRE(g_Game->league().find(*mira));
    auto& jobs = g_Game->job_manager();
    CHECK_FALSE(jobs.get_job(JOB_RACER)->IsJobValid(*mira, false).IsValid);
    CHECK(jobs.get_job(JOB_FIGHTARENAGIRLS)->IsJobValid(*mira, true).IsValid);
    refresh(*mira);
    CHECK(jobs.get_job(JOB_RACER)->IsJobValid(*mira, false).IsValid);
    CHECK_FALSE(jobs.get_job(JOB_FIGHTARENAGIRLS)->IsJobValid(*mira, true).IsValid);
    // to look at the races changes nothing yet
    the_races().sign_up();
    CHECK(g_Game->league().find(*mira));
    arena.RunShift(false);
    CHECK_FALSE(g_Game->league().find(*mira));
    CHECK(the_races().find(*mira));
    // and back: she keeps what she knows
    const double known = mira->m_Racing.Experience;
    mira->m_DayJob = JOB_RESTING;
    mira->m_NightJob = JOB_FIGHTARENAGIRLS;
    mira->m_Gladiator.HealedWeek = 0;
    only_the_leagues();
    CHECK_FALSE(the_races().find(*mira));
    CHECK(g_Game->league().find(*mira));
    CHECK(mira->m_Racing.Experience == known);
}

TEST_CASE("Races: 24 girls of the player in two arenas race once a week each") {
    const sNames names;
    test_game::sHeadlessGame game;
    cBuilding* arenas[] = {&new_arena(), &new_arena("Dunes")};
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 24; ++i) {
        girls.push_back(racer(50 + i, "Girl" + std::to_string(i)));
        arenas[i % 2]->add_girl(girls.back());
    }
    for (int week = 0; week < 14; ++week) {
        const bool big = g_Game->league().cup_week();
        std::vector<int> before;
        for (auto& girl : girls) {
            refresh(*girl);
            before.push_back(girl->m_Racing.Races);
        }
        for (auto* arena : arenas) arena->RunShift(false);
        for (std::size_t i = 0; i < girls.size(); ++i) {
            CAPTURE(i);
            const int raced = girls[i]->m_Racing.Races - before[i];
            if (big) CHECK(raced <= 3);
            else CHECK(raced == 1);
            CHECK_FALSE(girls[i]->is_dead());
        }
        only_the_leagues();
        check_places();
    }
}

TEST_CASE("Races: the rivals send two girls each, who do not fight") {
    const sNames names;
    test_game::sHeadlessGame game;
    g_Game->rivals().CreateRandomRival();
    the_races().racers();
    int count = 0;
    for (const auto& [id, woman] : the_races().racers()) {
        if (the_races().owner(woman) != EOwner::RIVAL) continue;
        ++count;
        CHECK((woman.League == races::SILVER || woman.League == races::BRONZE));
        CHECK_FALSE(g_Game->league().find(*the_races().girl(woman)));
    }
    CHECK(count > 0);
    CHECK(count <= 2 * static_cast<int>(g_Game->rivals().GetNumRivals()));
}

TEST_CASE("Races: the save keeps them, and an older save starts with new ones") {
    const sNames names;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = racer(70, "Mira", 40);
    arena.add_girl(mira);
    mira->m_Racing.Way = races::INSIDE;
    mira->m_Racing.Effort = races::CAREFUL;
    for (int week = 0; week < 15; ++week) {
        refresh(*mira);
        arena.RunShift(false);
        only_the_leagues();
    }
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Races");
    the_races().save(*el);
    tinyxml2::XMLPrinter before, after;
    el->Accept(&before);
    the_races().load(el);
    auto* again = doc.NewElement("Races");
    the_races().save(*again);
    again->Accept(&after);
    CHECK(std::string(before.CStr()) == after.CStr());
    CHECK(the_races().big_race().Heats.size() == 7);

    auto* girl = doc.NewElement("Girl");
    mira->m_Racing.save(*girl);
    sRacing loaded;
    loaded.load(*girl);
    CHECK(loaded.Way == races::INSIDE);
    CHECK(loaded.Effort == races::CAREFUL);
    CHECK(loaded.Races == mira->m_Racing.Races);
    CHECK(loaded.Experience == doctest::Approx(mira->m_Racing.Experience));

    // her wound is saved although she has never fought
    sGladiator wounded;
    wounded.HealedWeek = 9;
    wounded.save(*girl);
    sGladiator hurt;
    hurt.load(*girl);
    CHECK(hurt.HealedWeek == 9);

    the_races().load(nullptr);
    check_places();
}

namespace {
    /// What one racer of the player brings in three years after the rent of the horses: for a race in each league, and a week.
    struct sEarnings {
        std::array<double, races::NUM_LEAGUES> Race{};
        std::array<int, races::NUM_LEAGUES> Races{};
        std::array<double, 3> Year{};
    };

    sEarnings earnings(int level, int games) {
        sEarnings result;
        for (int run = 0; run < games; ++run) {
            g_Dice.seed(100 + run);
            test_game::sHeadlessGame game;
            auto& arena = new_arena();
            auto mira = racer(level);
            arena.add_girl(mira);
            for (int week = 0; week < 156; ++week) {
                refresh(*mira, false);
                the_races().sign_up();
                const int league = the_races().find(*mira)->League, before = mira->m_Racing.Races;
                const bool big = g_Game->league().cup_week();
                arena.m_Finance.zero();
                arena.RunShift(false);
                const double net = arena.m_Finance.total_profit();
                result.Year[week / 52] += net / 52 / games;
                if (!big && mira->m_Racing.Races > before) {
                    result.Race[league] += net;
                    ++result.Races[league];
                }
                only_the_leagues();
            }
        }
        for (int league = 0; league < races::NUM_LEAGUES; ++league) {
            if (!result.Races[league]) continue;
            result.Race[league] /= result.Races[league];
            MESSAGE(level << ", " << std::string(league::name(league)) << ": " << result.Race[league] << " gold a race after the costs, " << result.Races[league] << " races");
        }
        MESSAGE(level << ", net a week in the three years: " << result.Year[0] << ", " << result.Year[1] << ", " << result.Year[2]);
        return result;
    }
}

TEST_CASE("Races: an average racer earns more than she costs in the qualification and in the bronze league") {
    const sNames names;
    const auto average = earnings(60, 8);
    REQUIRE(average.Races[races::BRONZE] > 100);
    REQUIRE(average.Races[races::QUALIFICATION] > 100);
    CHECK(average.Race[races::QUALIFICATION] > 20);
    CHECK(average.Race[races::BRONZE] > average.Race[races::QUALIFICATION]);
    CHECK(average.Year[0] > 0);
    const auto good = earnings(80, 4);
    CHECK(good.Year[2] > average.Year[2]);
    // a beginner does not lose much
    const auto weak = earnings(35, 2);
    CHECK(weak.Race[races::QUALIFICATION] > 0);
}

TEST_CASE("Races: the screen switches between the fights and the races") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        auto& arena = new_arena();
        std::vector<std::shared_ptr<sGirl>> girls;
        const char* names[] = {"Ilse", "Maren", "Odile", "Rosa", "Sabine"};
        for (int i = 0; i < 5; ++i) {
            girls.push_back(racer(58 + 9 * i, names[i], 15 * i + 20));
            arena.add_girl(girls.back());
        }
        for (int week = 0; week < league::SEASON_WEEKS + 8; ++week) {
            for (auto& girl : girls) refresh(*girl, false);
            g_Game->NextWeek();
        }
        for (auto& girl : girls) refresh(*girl);
        ui.open(std::make_shared<cScreenLeague>(), arena);
        for (const char* name : {"FightsButton", "RacesButton", "OwnRaceList", "RaceList", "BigRaceList", "WayButton", "EffortButton", "RaceContractButton", "RacePeaceButton", "RaceRetireButton"}) {
            auto* w = ui.widget(name);
            REQUIRE_MESSAGE(w, name);
            CHECK_MESSAGE(w->GetXPos() + w->GetWidth() <= size.first, name);
            CHECK_MESSAGE(w->GetYPos() + w->GetHeight() <= size.second, name);
        }
        CHECK(ui.widget("RaceList")->IsHidden());
        CHECK(ui.text("LeagueName") == "The League of the Arena");
        ui.save("fights");
        ui.click("RacesButton");
        CHECK(ui.text("LeagueName") == "The Races of the Arena");
        CHECK(ui.text("OwnHeading") == "Your Racers (5)");
        CHECK(ui.text("SeasonTxt").find("Season 2, round 9 of 12") != std::string::npos);
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("OwnRaceList")) == 5);
        for (const char* name : {"TableList", "OwnList", "KitButton", "OfferButton", "RetireButton", "ContractButton", "PeaceButton"}) CHECK_MESSAGE(ui.widget(name)->IsHidden(), name);
        CHECK_FALSE(ui.widget("WayButton")->IsHidden());
        CHECK(ui.text("WomanTxt").find("Strength ") != std::string::npos);
        ui.save("races_own");

        // 12 women and a line before each heat
        const auto table = ui.screen->get_id("RaceList");
        ui.click("GoldButton");
        CHECK(ui.text("TableHeading") == "The Gold League (12)");
        CHECK(ui.screen->GetListBoxSize(table) == 15);
        ui.screen->SetSelectedItemInList(table, -1);        // a line is nobody
        ui.check_texts({"TableTxt", "WomanTxt"});
        ui.save("races_gold");
        ui.click("BronzeButton");
        CHECK(ui.screen->GetListBoxSize(table) == 25);
        ui.check_texts({"TableTxt"});
        ui.click("QualificationButton");
        CHECK(ui.text("TableHeading").find("The Qualification") == 0);
        ui.save("races_qualification");
        ui.click("YearButton");
        CHECK(ui.text("TableHeading") == "The Ranking of the Year");
        ui.click("TournamentButton");
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("BigRaceList")) == 7);
        ui.save("races_big");

        // the player chooses how she drives, and it stays so
        const auto* her = the_races().find(*girls[0]);
        REQUIRE(her);
        ui.screen->SetSelectedItemInList(ui.screen->get_id("OwnRaceList"), her->Id);
        CHECK(ui.text("WomanHeading") == "Ilse Hale");
        ui.click("WayButton");
        ui.save("races_way");
        ui.choose(2);
        CHECK(girls[0]->m_Racing.Way == races::FOLLOWS);
        ui.click("EffortButton");
        ui.choose(0);
        CHECK(girls[0]->m_Racing.Effort == races::CAREFUL);
        CHECK(ui.text("WomanTxt").find("Way of driving: she follows the leader, chosen by you") != std::string::npos);
        CHECK(ui.text("WomanTxt").find("Effort: careful") != std::string::npos);
        ui.check_texts({"LeagueName", "SeasonTxt", "OwnHeading", "WomanTxt", "TableHeading", "TableTxt", "WayButton", "EffortButton", "RaceContractButton", "RacePeaceButton", "RaceRetireButton"});

        // a free star and a slave, and the hall of fame
        for (const char* name : {"Epona", "Medb"}) {
            for (const auto& [id, woman] : the_races().racers()) {
                if (woman.Name != name) continue;
                ui.click("GoldButton");
                ui.screen->SetSelectedItemInList(table, id);
                if (woman.League != races::GOLD) continue;
                CHECK(ui.text("WomanHeading") == name);
                CHECK_FALSE(ui.widget("OfferButton")->IsHidden());
                CHECK(ui.widget("WayButton")->IsHidden());
                ui.check_texts({"WomanTxt", "OfferButton", "ScoutButton"});
                ui.save(std::string("races_") + name);
            }
        }
        ui.click("FameButton");
        CHECK(ui.text("TableHeading") == "The Hall of Fame");
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("FameList")) > 0);
        ui.save("races_fame");
        ui.click("GoldButton");

        ui.click("FightsButton");
        CHECK(ui.text("LeagueName") == "The League of the Arena");
        CHECK_FALSE(ui.widget("KitButton")->IsHidden());
        CHECK_FALSE(ui.widget("TableList")->IsHidden());
        CHECK(ui.widget("WayButton")->IsHidden());
    }
}
