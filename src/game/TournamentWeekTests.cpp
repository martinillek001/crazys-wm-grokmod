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


// Stage 8 of the arena: the week of the big tournament in the town (TournamentWeek.h). The guard watches the arena, so the
// target of a heist has a gang of guards less, and thieves come to the player.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <tinyxml2.h>
#include "Factions.h"
#include "Fear.h"
#include "Gladiators.h"
#include "Heist.h"
#include "Household.h"
#include "IGame.h"
#include "Law.h"
#include "League.h"
#include "Moneylender.h"
#include "TournamentWeek.h"
#include "Trophies.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace {
    using factions::EFaction;
    using heist::EWhen;
    using league::sLegend;

    league::cLeague& the_league() { return g_Game->league(); }
    int gold_now() { return g_Game->gold().ival(); }
    int the_guard() { return g_Game->factions().standing(EFaction::GUARD); }

    std::unique_ptr<sGang> gang_of(int skill, int mission, const char* name = "The Wolves", int men = 15) {
        auto gang = std::make_unique<sGang>(name);
        gang->m_Num = men;
        for (int& value : gang->m_Skills) value = skill;
        for (int& value : gang->m_Stats) value = skill;
        gang->m_Stats[STAT_HEALTH] = 100;
        gang->set_weapon_level(3);
        gang->give_potions(men);
        gang->m_MissionID = mission;
        return gang;
    }

    /// Only the league and the date go on.
    void a_week() {
        the_league().week_end();
        g_Game->advance_date();
    }

    /// A game without gangs, whose player has 50 000 gold. The tournament comes in twelve weeks.
    struct sWeekGame {
        sWeekGame() {
            g_Dice.seed(41);
            the_league().seed(41);
            the_league().fighters();
            auto& gangs = g_Game->gang_manager();
            while (gangs.GetNumGangs() > 0) gangs.FireGang(0);
            g_Game->gold().misc_debit(gold_now());
            g_Game->gold().misc_credit(50000);
        }
        void to_the_week_before() { while (tournament::weeks_until() > 1) a_week(); }
        void after_the_tournament() {
            while (!the_league().cup_week()) a_week();
            a_week();
        }
        /// The end of the week of the tournament, until the thieves come or for so many times. Returns what the player reads.
        std::string thieves(int times = 60) {
            for (int i = 0; i < times; ++i) {
                const auto before = game.sink->messages.size();
                tournament::week();
                if (game.sink->messages.size() > before) return game.sink->messages.back().first;
            }
            return "";
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
    };

    /// Writes into the hall of fame that a fighter of the player won the cup, or ended her career.
    void remember(int kind, const std::string& name, int season) {
        the_league().hall_of_fame().push_back({kind, 0, season, name, "test", 0, true});
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The heist
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Tournament week: the target of a heist has a gang of guards less") {
    sWeekGame game;
    for (int target = 0; target < heist::NUM_TARGETS; ++target) {
        CAPTURE(target);
        const int guards = heist::target(target).Guards;
        CHECK(heist::guards(target, false) == guards);
        CHECK(heist::guards(target, true) == std::max(1, guards - 1));
        CHECK((heist::target_text(target).find("(one less during the tournament)") != std::string::npos) == (guards > 1));
        CHECK(heist::target_line(target, false).find(", " + std::to_string(guards) + (guards == 1 ? " gang " : " gangs ") + "of guards, ") != std::string::npos);
        auto gang = gang_of(60, MISS_HEIST);
        const double odds = heist::odds({gang.get()}, target), then = heist::odds({gang.get()}, target, true);
        CHECK(then == doctest::Approx(odds * guards / std::max(1, guards - 1)));
    }
}

TEST_CASE("Tournament week: the list of the targets is short enough for a small window") {
    sWeekGame game;
    CHECK(heist::newcomer_text() == "The fence does not know you yet: until week 10 he pays half");
    CHECK(heist::target_line(1, true) == "A trade caravan: 2 weeks, 1 gang of guards, 2000 to 4000 gold, suspicion +16");
    game.to_the_week_before();
    CHECK(heist::newcomer_text().empty());
    auto gang = gang_of(1, MISS_HEIST);
    for (int target = 0; target < heist::NUM_TARGETS; ++target) {
        CHECK((heist::target_line(target, false) + " (" + heist::odds_text({gang.get()}, target) + ")").size() <= 120);
    }
}

TEST_CASE("Tournament week: when it is") {
    sWeekGame game;
    CHECK(tournament::weeks_until() == league::ROUNDS);
    CHECK_FALSE(tournament::just_held());                       // the first season has begun, but nothing was held before
    CHECK(tournament::when_text(0) == "this week");
    CHECK(tournament::when_text(1) == "next week");
    CHECK(tournament::when_text(5) == "in 5 weeks");
    game.after_the_tournament();
    CHECK(tournament::just_held());
    CHECK(tournament::weeks_until() == league::ROUNDS);
    a_week();
    CHECK_FALSE(tournament::just_held());
}

TEST_CASE("Tournament week: the gangs wait for it with the strike") {
    sWeekGame game;
    auto& plan = g_Game->gang_manager().heist();
    auto gang = gang_of(100, MISS_HEIST);
    const std::vector<sGang*> crew{gang.get()};
    plan.target(2);
    plan.when(EWhen::TOURNAMENT);
    CHECK_FALSE(plan.strike_when_ready());
    CHECK(plan.weeks_to_tournament() == 12);
    CHECK(plan.status() == "Target: a counting house. Scouted 0 of 3 weeks. They strike at the tournament in 12 weeks.");
    for (int week = 0; week < 5; ++week) {
        a_week();
        CHECK_FALSE(plan.strikes_this_week());
        plan.week(crew);
    }
    CHECK(plan.ready());
    CHECK(game.game.sink->has_message_containing("a counting house. They wait for the week of the tournament."));
    CHECK(plan.status() == "Target: a counting house. Ready: they strike at the tournament in 7 weeks.");
    while (!the_league().cup_week()) {
        a_week();
        plan.week(crew);
        CHECK(plan.resting() == 0);
    }
    CHECK(plan.status() == "Target: a counting house. Ready: they strike at the tournament this week.");
    a_week();
    CHECK(plan.strikes_this_week());
    plan.week(crew);
    CHECK(plan.resting() == heist::REST_WEEKS);
    CHECK(plan.scouted() == 0);
    CHECK(plan.loot() > 0);
    CHECK(game.game.sink->has_message_containing("Your gangs strike at a counting house while the guard of the town watches the tournament."));
    CHECK(plan.when() == EWhen::TOURNAMENT);                    // and again in the next season
    CHECK(plan.weeks_to_tournament() == 12);
}

TEST_CASE("Tournament week: who begins too late strikes in the next one") {
    sWeekGame game;
    auto& plan = g_Game->gang_manager().heist();
    plan.when(EWhen::TOURNAMENT);
    while (tournament::weeks_until() > 2) a_week();
    plan.target(2);                                             // three weeks: this one, the next and the one of the tournament
    CHECK(plan.weeks_to_tournament() == 2);
    plan.target(3);
    CHECK(plan.weeks_to_tournament() == 2 + league::SEASON_WEEKS);
    plan.target(0);
    CHECK(plan.weeks_to_tournament() == 2);
}

TEST_CASE("Tournament week: more heists succeed then") {
    int won[2] = {};
    for (const bool tournament : {false, true}) {
        sWeekGame game;
        if (tournament) game.after_the_tournament();
        REQUIRE(tournament::just_held() == tournament);
        for (int i = 0; i < 150; ++i) {
            g_Dice.seed(1000 + i);
            g_Game->player().suspicion(-100);
            auto gang = gang_of(50, MISS_HEIST, "The Wolves", 10);
            heist::cPlan plan;
            plan.target(1);
            plan.strike_when_ready(true);
            plan.week({gang.get()});
            plan.week({gang.get()});
            if (plan.loot() > 0) ++won[tournament];
        }
    }
    MESSAGE("a caravan robbed ", won[0], " of 150 times in an ordinary week, ", won[1], " times during the tournament");
    CHECK(won[1] >= won[0] + 15);
}

TEST_CASE("Tournament week: the order is saved") {
    sWeekGame game;
    for (const auto when : {EWhen::HOLD, EWhen::READY, EWhen::TOURNAMENT}) {
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        heist::cPlan plan, loaded;
        plan.when(when);
        plan.save(*root);
        loaded.load(*root);
        CHECK(loaded.when() == when);
        // an older version of the game reads a bool, and holds the strike instead of a wrong one
        CHECK(root->FirstChildElement("Heist")->BoolAttribute("Strike") == (when == EWhen::READY));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The thieves
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Tournament week: the player hears of it a week before") {
    sWeekGame game;
    auto& sink = *game.game.sink;
    tournament::week();
    CHECK_FALSE(sink.has_message_containing("the guard of the town watches the big tournament"));
    game.to_the_week_before();
    a_week();
    SUBCASE("nobody is on guard") {
        tournament::week();
        CHECK(sink.has_message_containing("Next week the guard of the town watches the big tournament."));
        CHECK(sink.has_message_containing("No gang is on guard. Your savings are safe with the moneylender, the gold in your chest is not."));
    }
    SUBCASE("a gang is on guard") {
        g_Game->gang_manager().AddGang(gang_of(50, MISS_GUARDING));
        tournament::week();
        CHECK(sink.has_message_containing("Your gang The Wolves is on guard."));
        g_Game->gang_manager().AddGang(gang_of(50, MISS_GUARDING, "The Bears"));
        tournament::week();
        CHECK(sink.has_message_containing("2 of your gangs are on guard."));
    }
    SUBCASE("he has nothing that they would want") {
        const auto before = sink.messages.size();
        g_Game->gold().misc_debit(gold_now());
        tournament::week();
        CHECK(sink.messages.size() == before);
    }
}

TEST_CASE("Tournament week: thieves take gold from the chest") {
    sWeekGame game;
    a_week();
    CHECK(game.thieves(20).empty());                            // not in an ordinary week
    game.after_the_tournament();
    const long cap = law::theft_cap(g_Game->moneylender().average_profit());
    for (int i = 0; i < 20; ++i) {
        const int gold = gold_now();
        const auto text = game.thieves();
        CHECK(text.rfind("While the guard of the town watched the tournament, thieves came to you. They got away with ", 0) == 0);
        CHECK(text.find("No gang was on guard.") != std::string::npos);
        const int taken = gold - gold_now();
        CHECK(taken >= cap / 2);
        CHECK(taken <= cap);
    }
    // a man without gold and trophies has nothing to fear
    g_Game->gold().misc_debit(gold_now() - tournament::WORTH_FROM + 1);
    CHECK(game.thieves(20).empty());
}

TEST_CASE("Tournament week: how often they come") {
    int visits[2] = {};
    for (const bool liked : {false, true}) {
        sWeekGame game;
        game.after_the_tournament();
        g_Game->factions().change(EFaction::GUARD, liked ? 40 : -10, "test");
        for (int i = 0; i < 400; ++i) visits[liked] += !game.thieves(1).empty();
    }
    MESSAGE("thieves came ", visits[0], " and with the guard as a friend ", visits[1], " of 400 times");
    CHECK(visits[0] == doctest::Approx(4 * tournament::THIEVES).epsilon(0.15));
    CHECK(visits[1] == doctest::Approx(4 * tournament::THIEVES_LIKED).epsilon(0.2));
}

TEST_CASE("Tournament week: a gang on guard meets them first, then the bodyguard") {
    sWeekGame game;
    game.after_the_tournament();
    auto& gangs = g_Game->gang_manager();
    SUBCASE("a good gang hands them over to the guard") {
        gangs.AddGang(gang_of(100, MISS_GUARDING));
        const int gold = gold_now(), standing = the_guard();
        const auto text = game.thieves();
        CHECK(text.find("Your gang The Wolves beat them and handed them over to the guard, which thanks you.") != std::string::npos);
        CHECK(gold_now() == gold);
        CHECK(the_guard() == standing + tournament::GUARD_THANKS);
    }
    SUBCASE("a gang that does something else does not help") {
        gangs.AddGang(gang_of(100, MISS_HEIST));
        CHECK(game.thieves().find("No gang was on guard.") != std::string::npos);
    }
    SUBCASE("a bad gang does not hold them") {
        gangs.AddGang(gang_of(1, MISS_GUARDING, "The Mice", 4));
        const auto text = game.thieves();
        CHECK(text.find("They got past your men. They got away with ") != std::string::npos);
        CHECK(text.find("No gang was on guard.") == std::string::npos);
    }
    SUBCASE("the bodyguard stands before the chest") {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Vera", "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 100);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        g_Game->buildings().building_with_type(BuildingType::HOUSE)->add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = JOB_BODYGUARD;
        int stopped = 0;
        for (int i = 0; i < 20; ++i) {
            girl->set_stat(STAT_HEALTH, 100);
            const int gold = gold_now();
            const auto text = game.thieves();
            if (text.find("Your bodyguard Vera Hale stood before your chest") == std::string::npos) continue;
            ++stopped;
            CHECK(gold_now() == gold);
        }
        CHECK(stopped >= 8);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The stolen trophy
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Tournament week: the thieves take a trophy, and the player is asked about it") {
    sWeekGame game;
    for (int season = 1; season <= 2; ++season) game.after_the_tournament();
    REQUIRE(the_league().season() == 3);
    remember(sLegend::CHAMPION, "Xena Hale", 1);
    remember(sLegend::RETIRED, "Mira Hale, the Iron Wall", 1);
    REQUIRE(trophies::shown() == 2);
    CHECK(tournament::text().empty());
    CHECK(tournament::options().empty());
    CHECK(tournament::answer(0).empty());

    auto& gangs = g_Game->gang_manager();
    std::string first;
    auto steal = [&](std::initializer_list<const char*> choose) {
        test_game::cAnswers answers{std::vector<std::string>(choose.begin(), choose.end())};
        while (tournament::text().empty()) game.thieves();
        CHECK(trophies::shown() == 1);
        const auto text = tournament::text();
        CHECK((text.find("took the cup that Xena Hale won in season 1.") != std::string::npos) !=
              (text.find("took what Mira Hale fought with in her last season.") != std::string::npos));
        const auto options = tournament::options();
        first = options.front();
        scripting::answer_headless_dialogs();
        CHECK(tournament::text().empty());                      // it asks once
        return options;
    };
    SUBCASE("he buys it back") {
        CHECK(steal({"Buy it back"}).size() == 2);              // he has no gang
        CHECK(first == "Buy it back for 1500 gold");
        CHECK(trophies::shown() == 2);
    }
    SUBCASE("he lets it go") {
        steal({"Let the thieves"});
        CHECK(trophies::shown() == 1);
        CHECK(trophies::all().size() == 1);
        CHECK(the_league().hall_of_fame().size() >= 2);         // the hall of fame does not forget her
        game.thieves();
        CHECK(trophies::all().size() <= 1);
    }
    SUBCASE("a gang fetches it") {
        gangs.AddGang(gang_of(5, MISS_TRAINING, "The Mice", 5));
        gangs.AddGang(gang_of(100, MISS_TRAINING));
        const auto options = steal({"Send your gang"});
        REQUIRE(options.size() == 3);
        CHECK(options[1] == "Send your gang The Wolves to fetch it (your men are stronger)");
        CHECK(trophies::shown() == 2);
    }
    SUBCASE("the gang loses") {
        gangs.AddGang(gang_of(1, MISS_TRAINING, "The Mice", 4));
        CHECK(steal({"Send your gang"})[1].find("far too strong for your men") != std::string::npos);
        CHECK(trophies::shown() == 1);
    }
    SUBCASE("without the gold he can not buy it") {
        g_Game->gold().misc_debit(gold_now() - tournament::WORTH_FROM + 1);
        CHECK(steal({"Let the thieves"}).size() == 1);
    }
}

TEST_CASE("Tournament week: nobody steals the cup that was won in this week") {
    sWeekGame game;
    game.after_the_tournament();
    REQUIRE(the_league().season() == 2);
    remember(sLegend::CHAMPION, "Xena Hale", 1);
    REQUIRE(trophies::shown() == 1);
    for (int i = 0; i < 30; ++i) CHECK(game.thieves().find(" gold.") != std::string::npos);
    CHECK(trophies::shown() == 1);
    // and nobody comes for it alone
    g_Game->gold().misc_debit(gold_now());
    CHECK(game.thieves(20).empty());
}

TEST_CASE("Tournament week: what happened to a trophy is saved") {
    sWeekGame game;
    for (int season = 1; season <= 3; ++season) remember(sLegend::CHAMPION, "Xena Hale", season);
    auto& all = the_league().hall_of_fame();
    all[all.size() - 2].Trophy = sLegend::LOST;
    all[all.size() - 1].Trophy = sLegend::STOLEN;
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("League");
    doc.InsertEndChild(el);
    the_league().save(*el);
    the_league().load(el);
    CHECK(trophies::all() == std::vector<std::string>{"the cup that Xena Hale won in season 1"});
    CHECK(tournament::text().find("the cup that Xena Hale won in season 3") != std::string::npos);
    tournament::answer(0);                                      // bought back
    CHECK(trophies::all().size() == 2);
}

TEST_CASE("Tournament week: the whole week of the game") {
    sWeekGame game;
    remember(sLegend::CHAMPION, "Xena Hale", 1);
    auto& gangs = g_Game->gang_manager();
    gangs.AddGang(gang_of(100, MISS_HEIST));
    gangs.heist().target(1);
    gangs.heist().when(EWhen::TOURNAMENT);
    auto& sink = *game.game.sink;
    while (!the_league().cup_week()) g_Game->NextWeek();
    CHECK(sink.has_message_containing("Next week the guard of the town watches the big tournament."));
    CHECK_FALSE(sink.has_message_containing("Your gangs strike at"));
    g_Game->NextWeek();
    CHECK(sink.has_message_containing("Your gangs strike at a trade caravan while the guard of the town watches the tournament."));
}
