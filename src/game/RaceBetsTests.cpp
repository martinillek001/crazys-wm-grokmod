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

// The bets on the chariot races, their fifth stage: the book of the casino and the noble (ArenaBets.h), and the bet of the
// houses (HouseBets.h). And what the kick of an animal on the farm does.

#include "doctest.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "ArenaBets.h"
#include "Factions.h"
#include "Gladiators.h"
#include "HeadlessTestGame.h"
#include "HouseBets.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "Patrons.h"
#include "Races.h"
#include "ScreenTestGame.h"
#include "ScriptedUI.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/casino/cCasino.h"
#include "character/sGirl.h"
#include "screens/cScreenLeague.h"
#include "screens/cScreenTown.h"

extern cRng g_Dice;

namespace {
    races::cRaces& the_races() { return g_Game->races(); }
    league::cLeague& the_league() { return g_Game->league(); }
    int gold_now() { return g_Game->gold().ival(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS day, int level) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_Racing.Experience = 40;
        building.add_girl(girl);
        girl->m_DayJob = day;
        girl->m_NightJob = JOB_RESTING;
        return girl;
    }

    void fresh(sGirl& girl) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_Gladiator.HealedWeek = 0;
    }

    /// She is in this league, and the last one of it makes way for her.
    void put(const sGirl& girl, int league) {
        int last = 0;
        if (league < races::QUALIFICATION) {
            for (const auto* racer : the_races().table(league)) if (the_races().owner(*racer) != league::EOwner::PLAYER) last = racer->Id;
        }
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Races");
        doc.InsertEndChild(el);
        the_races().save(*el);
        const int id = the_races().find(girl)->Id;
        for (auto* node = el->FirstChildElement("Racer"); node; node = node->NextSiblingElement("Racer")) {
            if (last && node->IntAttribute("Id") == last) node->SetAttribute("League", races::QUALIFICATION);
            if (node->IntAttribute("Id") == id) node->SetAttribute("League", league);
        }
        the_races().load(el);
    }

    /// One rival, whose two racers come from its twelve girls, and an arena and a casino of the player.
    struct sBetGame {
        explicit sBetGame(int seed = 23) {
            g_Dice.seed(seed);
            the_league().seed(seed);
            g_Game->gold().misc_credit(500000);
            arena = &dynamic_cast<sArena&>(g_Game->buildings().AddBuilding(BrothelCreationData{30, "Sands", BuildingType::ARENA}));
            casino = &dynamic_cast<sCasino&>(g_Game->buildings().AddBuilding(BrothelCreationData{30, "Ace", BuildingType::CASINO}));
            auto& rivals = g_Game->rivals();
            while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
            rival = &rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_3", 60000, 0, 12, 5);
            rival->m_Character = diplomacy::ECharacter::PREDATORY;
            the_races().racers();
        }
        std::shared_ptr<sGirl> racer(const std::string& name, int level, int league) {
            auto girl = hire(*arena, name, JOB_RACER, level);
            the_races().sign_up();
            put(*girl, league);
            return girl;
        }
        houses::sPair pair(const sGirl& girl) const {
            for (const auto& one : houses::pairs(*rival)) if (one.Girl == &girl) return one;
            return {};
        }
        bool bet(const sGirl& girl, int gold) const {
            const auto one = pair(girl);
            for (const auto& stake : houses::stakes(*rival, one)) if (stake.Kind == houses::GOLD && stake.Gold == gold) return !houses::make(*rival, one, stake).empty();
            return false;
        }
        /// The arenas and nothing else.
        void races_of_the_week(sGirl* girl = nullptr) const {
            if (girl) the_races().race(*girl, [](const sGirl&) { return true; });
            the_races().play_out();
            the_league().play_out();
        }
        void next_week() const {
            the_races().week_end();
            the_league().week_end();
            g_Game->advance_date();
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        sArena* arena = nullptr;
        sCasino* casino = nullptr;
        cRival* rival = nullptr;
    };

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }

    /// Everybody is in one heat only, and there are four in each.
    void everybody_once() {
        std::set<int> seen;
        for (int league = races::GOLD; league < races::NUM_LEAGUES; ++league) {
            for (const auto& heat : the_races().heats(league)) {
                CHECK(heat.Women.size() == races::FIELD);
                CHECK(heat.League == league);
                for (const int id : heat.Women) if (id) CHECK(seen.insert(id).second);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The book of the casino and the noble
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Race bets: the town bets on every race, and the margin stays in the book") {
    sBetGame game;
    for (const bool high : {false, true}) {
        auto& book = game.casino->book();
        book.High = high;
        double kept = 0, stakes = 0, usual = 0;
        int big = 0, weeks = 0, usual_weeks = 0;
        for (; weeks < 6 * league::SEASON_WEEKS; ++weeks) {
            the_races().play_out();                                     // without the fights
            const auto races = the_races().wagers();
            the_races().play_out();
            REQUIRE(the_races().wagers().size() == races.size());
            double all = 0;
            for (const auto& race : races) {
                CHECK(race.Favour > -0.35);
                CHECK(race.Favour < 0.5);
                big += race.Big;
                all += race.Big ? bets::BIG_RACE_STAKES : bets::RACE_STAKES[race.League];
            }
            book.Room = 1e6;
            bets::settle(*game.casino);
            CHECK(book.Fights == 0);
            CHECK(book.Races == static_cast<int>(races.size()));
            CHECK(book.Stakes == doctest::Approx(all * (high ? bets::HIGH_STAKES / 100.0 : 1)).epsilon(0.001));
            CHECK(bets::last_week(*game.casino).find(" on " + std::to_string(races.size()) + " races of the arena, and ") != std::string::npos);
            if (!the_league().cup_week()) usual += book.Stakes, ++usual_weeks;
            kept += book.kept();
            stakes += book.Stakes;
            game.next_week();
            CHECK(the_races().wagers().empty());
        }
        CHECK(big == 6 * 7);
        MESSAGE("high margin ", high, ": ", stakes / weeks, " gold a week in bets on races, ", 100 * kept / stakes, " % stay");
        CHECK(kept / stakes == doctest::Approx((high ? bets::HIGH_MARGIN : bets::LOW_MARGIN) / 100.0).epsilon(high ? 0.25 : 0.45));
        CHECK(usual / usual_weeks == doctest::Approx(bets::race_stakes_of_a_week(high)).epsilon(0.15));
    }
    CHECK(says(game.casino->m_Events, " won her race."));
}

TEST_CASE("Race bets: a race that is known brings no more than any other one") {
    // what the town puts on all four by their chances is what it has put on the race, whoever is known
    sBetGame game;
    double sum = 0;
    int races = 0;
    for (int week = 0; week < 8 * league::SEASON_WEEKS; ++week) {
        the_races().play_out();
        for (const auto& race : the_races().wagers()) sum += race.Favour, ++races;
        game.next_week();
    }
    CHECK(std::abs(sum / races) < 0.02);
}

TEST_CASE("Race bets: the book and its bet are in the save") {
    bets::sBook book;
    book.Stakes = 2000;
    book.Paid = 1800;
    book.Races = 17;
    book.Noble = {"Lady Ysolde Marr", true, 12, "Epona", 3000, 12000, 0.2, true, true};
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertEndChild(el);
    book.save(*el);
    bets::sBook loaded;
    loaded.load(*el);
    CHECK(loaded.Races == 17);
    CHECK(loaded.Fights == 0);
    CHECK(loaded.kept() == 200);
    CHECK(loaded.Noble.Race);
    CHECK(loaded.Noble.Fighter == 12);
}

TEST_CASE("Race bets: the chances to win the big race, and a noble who bets on it") {
    for (const bool wins : {true, false}) {
        sBetGame game;
        hire(*game.casino, "Ada", JOB_BOOKMAKER, 60);
        while (!the_league().invited()) {
            game.races_of_the_week();
            game.next_week();
        }
        cRng before = g_Dice;
        const auto chances = the_races().title_chances();
        cRng after = g_Dice;
        CHECK(before.random(1 << 30) == after.random(1 << 30));         // nothing of it is left
        CHECK(chances.size() > 8);
        CHECK(chances.size() <= 16);
        double sum = 0;
        for (const auto& [id, chance] : chances) sum += chance;
        CHECK(sum == doctest::Approx(1));

        auto& bet = game.casino->book().Noble;
        test_game::cScriptedUI ui(std::deque<int>{0});
        {
            test_game::sScopedUI scoped(ui);
            bets::noble_comes(true);
            REQUIRE(bet.Race);
            CHECK(bet.Stake >= 500);
            CHECK(bet.Pays <= bets::NOBLE_MOST);
            CHECK(the_races().find(bet.Fighter)->Name == bet.Name);
            CHECK(chances.at(bet.Fighter) == doctest::Approx(bet.Chance).epsilon(0.25));
            const auto& nobles = patrons::all();
            const auto noble = std::find_if(nobles.begin(), nobles.end(), [&](const auto& one) { return one.Name == bet.Noble; });
            REQUIRE(noble != nobles.end());
            CHECK(std::count(noble->Drivers.begin(), noble->Drivers.end(), the_races().way(*the_races().find(bet.Fighter))) == 1);
            ui.answer_all();
        }
        CHECK(ui.said(", for the big race next week."));
        REQUIRE(bet.Taken);
        CHECK(bets::noble_status(*game.casino).find(" in the big race. You pay ") != std::string::npos);
        while (!the_league().cup_week()) {
            bets::settle(*game.casino);
            CHECK(bet.Taken);                                           // too early
            game.races_of_the_week();
            game.next_week();
        }
        game.races_of_the_week();
        bet.Name = wins ? the_races().big_race().Champion : "Somebody Else";
        const int pays = bet.Pays, gold = gold_now();
        bets::settle(*game.casino);
        CHECK(bet.Noble.empty());
        CHECK(gold - gold_now() == (wins ? pays : 0));
        CHECK(says(game.casino->m_Events, wins ? " has won the big race, and your casino pays " : "Somebody Else has not won the big race. "));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The bet of the houses
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Race bets: two houses bring their racers into one heat, whatever their leagues are") {
    int wins = 0, losses = 0, guests = 0;
    for (int seed = 0; seed < 12; ++seed) {
        CAPTURE(seed);
        sBetGame game(100 + seed);
        auto girl = game.racer("Alba", 55, seed % 2 ? races::SILVER : races::QUALIFICATION);
        auto other_one = game.racer("Dora", 55, races::BRONZE);
        const auto pair = game.pair(*girl);
        REQUIRE(pair.Race);
        REQUIRE(pair.Taken);
        CHECK(houses::text(pair).find("Alba Hale in a race against " + pair.Against + " (") == 0);
        CHECK(houses::question(*game.rival, pair).find("Alba Hale comes in before " + pair.Against + " with a chance of ") == 0);
        const int before = gold_now(), theirs = game.rival->m_Gold;
        REQUIRE(game.bet(*girl, 6000));
        CHECK(gold_now() == before - 6000);
        CHECK(houses::text(*game.rival) == "Alba Hale races against " + pair.Against + " this week, for 6000 gold of each house.");
        CHECK(houses::agreed(*girl, week_now()) == nullptr);            // it is no fight

        const auto& hers = *the_races().find(*girl);
        const auto [number, heat] = the_races().heat_of(hers);
        REQUIRE(number >= 0);
        CHECK(heat.League == hers.League);
        CHECK(std::count(heat.Women.begin(), heat.Women.end(), pair.Other) == 1);
        const auto [others_number, others_heat] = the_races().heat_of(*the_races().find(pair.Other));
        CHECK(others_heat.Women == heat.Women);
        everybody_once();
        const int others_league = the_races().find(pair.Other)->League;
        const auto form = the_races().find(pair.Other)->Form;
        const int points = the_races().find(pair.Other)->Points;
        guests += others_league != hers.League;

        g_Game->NextWeek();
        CHECK_FALSE(game.rival->m_Bet.open());
        const bool won = says(girl->GetEvents(), "had a bet on this race, and the crowd paid a quarter more to see it. You have won the bet.");
        CHECK(won != says(girl->GetEvents(), "You have lost the bet."));
        ++(won ? wins : losses);
        CHECK(says(g_Game->rivals().GetEvents(), std::string("The bet of the houses: Alba Hale came in ") + (won ? "before " : "after ") + pair.Against + " of " +
                                                 game.rival->m_Name + ". You " + (won ? "win" : "lose") + " 6000 gold."));
        CHECK(game.rival->m_Attitude.points() == (won ? houses::WON : houses::LOST));
        CHECK(theirs >= 0);
        // the race counts for the rival's one, too, in her own league
        const auto* other = the_races().find(pair.Other);
        REQUIRE(other);
        CHECK(other->RacedWeek == week_now() - 1);
        if (other->League == others_league && others_league < races::QUALIFICATION) CHECK(other->Points > points);
        CHECK(other->Form != form);
    }
    CHECK(wins > 0);
    CHECK(losses > 0);
    CHECK(guests > 0);
}

TEST_CASE("Race bets: the chance shown is the one of the race") {
    sBetGame game;
    auto girl = game.racer("Alba", 100, races::SILVER);
    double expected = 0;
    int won = 0, races = 0;
    for (int week = 0; week < 400; ++week) {
        fresh(*girl);
        girl->m_Racing.Experience = 100;
        game.rival->m_Gold = 60000;
        g_Game->gold().misc_credit(10000);
        game.rival->m_Bet = {};
        const auto pair = game.pair(*girl);
        if (pair.Girl && pair.Taken && houses::why_not(*game.rival).empty()) {
            REQUIRE(game.bet(*girl, 1000));
            game.races_of_the_week(girl.get());
            REQUIRE(game.rival->m_Bet.Result >= 0);
            expected += pair.Chance;
            won += game.rival->m_Bet.Result;
            ++races;
        } else {
            game.races_of_the_week(girl.get());
        }
        game.rival->m_Bet = {};
        game.next_week();
    }
    MESSAGE("expected ", expected, " of ", races, ", won ", won);
    CHECK(races > 200);
    CHECK(expected > 0.1 * races);
    CHECK(std::abs(won - expected) < 3.5 * 0.5 * std::sqrt(races));
}

TEST_CASE("Race bets: what she gets after the bet does not help her") {
    sBetGame game;
    auto girl = game.racer("Alba", 50, races::BRONZE);
    const auto pair = game.pair(*girl);
    REQUIRE(pair.Taken);
    REQUIRE(game.bet(*girl, 1000));
    const auto chance = [&](int id) {
        const auto& racer = *the_races().find(id);
        return the_races().chance(racer, the_races().heat_of(racer).second);
    };
    const int hers = the_races().find(*girl)->Id;
    const double part = chance(hers) / (chance(hers) + chance(pair.Other));
    for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 95);
    girl->set_stat(STAT_AGILITY, 95);
    CHECK(chance(hers) / (chance(hers) + chance(pair.Other)) < part + 0.1);          // without it about a half
}

TEST_CASE("Race bets: a bet is saved, and it is off if she does not race") {
    sBetGame game;
    auto girl = game.racer("Alba", 55, races::BRONZE);
    const int gold = gold_now(), theirs = game.rival->m_Gold;
    REQUIRE(game.bet(*girl, 3000));
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Rival");
    doc.InsertEndChild(root);
    game.rival->m_Bet.save(*root);
    houses::sBet loaded;
    loaded.load(*root);
    CHECK(loaded.Race);
    CHECK(loaded.Other == game.rival->m_Bet.Other);
    CHECK(loaded.Lead == doctest::Approx(game.rival->m_Bet.Lead));

    girl->m_DayJob = JOB_RESTING;
    everybody_once();
    game.races_of_the_week();
    houses::week();
    CHECK_FALSE(game.rival->m_Bet.open());
    CHECK(gold_now() == gold);
    CHECK(game.rival->m_Gold == theirs);
}

TEST_CASE("Race bets: there is one bet on a heat, and none in the week of the big race") {
    sBetGame game;
    auto girl = game.racer("Alba", 55, races::BRONZE);
    auto& second = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 60000, 0, 12, 5);
    second.m_Character = diplomacy::ECharacter::PREDATORY;
    for (int week = 0; week < 4; ++week) game.next_week();              // its girls come to the races
    for (const char* name : {"Dora", "Edda", "Frida", "Gerda", "Hanna"}) game.racer(name, 55, races::QUALIFICATION);
    sGirl* she = nullptr;
    for (const auto& pair : houses::pairs(*game.rival)) {
        int own = 0;
        for (const int id : the_races().heat_of(*the_races().find(*pair.Girl)).second.Women) own += id && the_races().owner(*the_races().find(id)) == league::EOwner::PLAYER;
        if (!she && own > 1 && pair.Taken) she = pair.Girl;
    }
    REQUIRE(she);
    REQUIRE(game.bet(*she, 1000));
    const auto heat = the_races().heat_of(*the_races().find(*she)).second;
    const auto pairs = houses::pairs(second);
    CHECK_FALSE(pairs.empty());
    for (const auto& pair : pairs) CHECK(std::count(heat.Women.begin(), heat.Women.end(), the_races().find(*pair.Girl)->Id) == 0);
    everybody_once();
    while (!the_league().cup_week()) game.next_week();
    CHECK(the_races().heats(races::GOLD).empty());
    game.rival->m_Bet = {};
    CHECK(houses::why_not(*game.rival).find("the houses bet on the fights and races of the league.") != std::string::npos);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Race bets: the card of a rival and the screen of the races") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        g_Dice.seed(31);
        the_league().seed(31);
        g_Game->gold().misc_credit(500000);
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
        auto& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_3", 60000, 0, 12, 5);
        rival.m_Character = diplomacy::ECharacter::PREDATORY;
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        the_races().racers();
        for (const char* name : {"Wilhelmina", "Hippolyta", "Clementina", "Philomena"}) hire(arena, name, JOB_RACER, 55);
        for (const char* name : {"Ada", "Bela", "Theodora"}) hire(arena, name, JOB_RESTING, 55)->m_NightJob = JOB_FIGHTARENAGIRLS;
        the_league().sign_up();
        the_races().sign_up();
        auto town = std::make_shared<cScreenTown>();
        town->set_name("Town");
        ui.open(town, *ui.game.brothel);
        auto& map = town->town_map();
        const auto press = [&] {
            for (const auto& one : map.info(map.layout().index_of("brothel_3")).actions) if (one.label == "Bet on a fight or race") return ui.press(one.keycode);
            FAIL("no bet");
        };
        town->open_place("brothel_3");
        REQUIRE(houses::why_not(rival).empty());
        // the best of both are among eight, however many there are
        for (const char* name : {"Cora", "Dora", "Edda", "Frida", "Gerda", "Hanna"}) hire(arena, name, JOB_RESTING, 62)->m_NightJob = JOB_FIGHTARENAGIRLS;
        the_league().sign_up();
        const auto choice = houses::choice(rival);
        CHECK(choice.size() == houses::FIGHTERS);
        CHECK(std::count_if(choice.begin(), choice.end(), [](const auto& pair) { return pair.Race; }) >= 3);
        press();
        ui.save("racebet_who");
        const auto race = std::find_if(choice.begin(), choice.end(), [](const auto& pair) { return pair.Race; });
        REQUIRE(race != choice.end());
        ui.choose(static_cast<int>(race - choice.begin()));
        ui.save("racebet_stake");
        ui.choose(0);
        CHECK(rival.m_Bet.open());
        CHECK(rival.m_Bet.Race);
        ui.save("racebet_made");
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The farm
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Farm: nobody dies of the kick of an animal, and the player hears of a bad one") {
    sBetGame game;
    auto& farm = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Meadow", BuildingType::FARM});
    auto girl = hire(farm, "Alba", JOB_SHEPHERD, 20);
    int kicks = 0, warnings = 0;
    for (int shift = 0; shift < 1500 && warnings == 0; ++shift) {
        fresh(*girl);
        girl->set_stat(STAT_HEALTH, 6);
        girl->GetEvents().Clear();
        farm.BeginWeek();
        farm.RunShift(false);
        REQUIRE_FALSE(girl->is_dead());
        if (!says(girl->GetEvents(), "One of the animals kicked")) continue;
        ++kicks;
        CHECK(girl->health() >= 5);
        warnings += game.game.sink->has_message_containing("An animal on the farm has kicked Alba Hale");
    }
    CHECK(kicks > 0);
    CHECK(warnings > 0);
}
