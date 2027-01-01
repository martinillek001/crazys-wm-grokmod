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


// Stage 7 of the arena: what it has with the other buildings, the casino (ArenaBets.h) and the clinic (ArenaPatients.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include "ScriptedUI.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <tinyxml2.h>
#include "ArenaBets.h"
#include "ArenaBusiness.h"
#include "ArenaPatients.h"
#include "BuildingLinks.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Transfers.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/casino/cCasino.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "screens/cScreenBuildingSetup.h"

extern cRng g_Dice;

namespace {
    using factions::EFaction;
    using league::EOwner;
    using league::sFighter;

    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }
    int nobility() { return g_Game->factions().standing(EFaction::NOBILITY); }

    template<class T>
    T& add(BuildingType type, const std::string& name) {
        return dynamic_cast<T&>(g_Game->buildings().AddBuilding(BrothelCreationData{30, name, type}));
    }

    std::shared_ptr<sGirl> worker(int level, const std::string& name, JOBS day, JOBS night) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->m_Gladiator.Experience = 40;
        girl->m_Gladiator.Style = gladiators::ICE;
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        return girl;
    }

    /// She comes to the building and does what she is there for.
    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS day, JOBS night, int level = 60) {
        auto girl = worker(level, name, day, night);
        building.add_girl(girl);
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        return girl;
    }

    /// Fit for another week.
    void rested(cBuilding& building) {
        building.girls().apply([](sGirl& girl) {
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl.set_stat(stat, 100);
            girl.set_stat(STAT_TIREDNESS, 0);
        });
    }

    /// A game with a casino, a clinic and a lot of gold.
    struct sLinksGame {
        sLinksGame() {
            g_Dice.seed(17);
            the_league().seed(17);
            g_Game->gold().misc_credit(500000);
            casino = &add<sCasino>(BuildingType::CASINO, "Ace");
            clinic = &add<sClinic>(BuildingType::CLINIC, "Mercy");
        }
        /// The fights of a week without the rest of the game, and the book is settled.
        bets::sBook& week(double room = 1e6) {
            the_league().play_out();
            casino->book().Room = room;
            bets::settle(*casino);
            the_league().week_end();
            return casino->book();
        }
        void to_tournament() {
            for (int i = 0; i < league::SEASON_WEEKS && !the_league().invited(); ++i) {
                the_league().week_end();
                g_Game->advance_date();
            }
            REQUIRE(the_league().invited());
        }
        /// A doctor of the town, and so many nurses in both shifts.
        void staff(int nurses) {
            clinic->set_town_doctor(true);
            for (int i = 0; i < nurses; ++i) hire(*clinic, "Nurse" + std::to_string(i), JOB_NURSE, JOB_NURSE);
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        sCasino* casino = nullptr;
        sClinic* clinic = nullptr;
    };

    /// Changes what the league knows of this woman, by way of its save.
    void rewrite(int id, const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        for (auto* node = el->FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
            if (node->IntAttribute("Id") == id) change(*node);
        }
        the_league().load(el);
    }

    void wounded(int id) {
        rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("HealedWeek", week_now() + gladiators::WOUND_WEEKS + 1); });
        if (auto* her = the_league().girl(*the_league().find(id))) her->m_Gladiator.HealedWeek = week_now() + gladiators::WOUND_WEEKS + 1;
    }

    /// The best women of this league and owner whom nothing keeps away from the player.
    std::vector<int> women(int league, EOwner owner, std::size_t count) {
        std::vector<int> result;
        for (const auto* fighter : the_league().table(league)) {
            if (result.size() == count) break;
            if (the_league().owner(*fighter) == owner && the_league().transfers().stands(*fighter)) result.push_back(fighter->Id);
        }
        REQUIRE(result.size() == count);
        return result;
    }

    template<class T>
    T reloaded(const T& what) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Building");
        doc.InsertEndChild(el);
        what.save(*el);
        T loaded;
        loaded.load(*el);
        return loaded;
    }

    bool says(cBuilding& building, const std::string& text) {
        const auto& events = building.m_Events;
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The book of the casino
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena links: the town bets on every fight, and the margin stays in the book") {
    sLinksGame game;
    double part[2] = {}, stakes[2] = {};
    for (const bool high : {false, true}) {
        game.casino->book().High = high;
        double kept = 0;
        int losses = 0, cups = 0;
        for (int week = 0; week < 2 * league::SEASON_WEEKS; ++week) {
            the_league().play_out();
            const auto fights = the_league().wagers();
            the_league().play_out();                                    // once a week
            REQUIRE(the_league().wagers().size() == fights.size());
            for (const auto& fight : fights) {
                CHECK(fight.Chance > 0);
                CHECK(fight.Chance < 1);
                CHECK(fight.Winner != fight.Loser);
                cups += fight.Cup;
            }
            const auto& book = game.week();
            CHECK(the_league().wagers().empty());
            CHECK(book.Fights == static_cast<int>(fights.size()));
            CHECK_FALSE(book.Short);
            double all = 0;
            for (const auto& fight : fights) all += fight.Cup ? bets::CUP_STAKES : bets::STAKES[fight.League];
            CHECK(book.Stakes == doctest::Approx(all * (high ? bets::HIGH_STAKES / 100.0 : 1)).epsilon(0.001));
            CHECK(book.kept() > -0.1 * book.Stakes);
            CHECK(book.kept() < 0.35 * book.Stakes);
            losses += book.kept() < 0;
            kept += book.kept();
            stakes[high] += book.Stakes;
            g_Game->advance_date();
        }
        CHECK(cups == 2 * 15);
        part[high] = kept / stakes[high];
        MESSAGE("high margin ", high, ": a week ", stakes[high] / 26, " gold in bets, ", part[high] * 100, " % stay, weeks with a loss: ", losses);
    }
    CHECK(part[0] == doctest::Approx(0.08).epsilon(0.25));
    CHECK(part[1] == doctest::Approx(0.15).epsilon(0.2));
    // what the setup of the casino says is what comes in a week
    CHECK(stakes[0] / 26 == doctest::Approx(bets::stakes_of_a_week(false) - bets::race_stakes_of_a_week(false)).epsilon(0.15));
    CHECK(stakes[1] / 26 == doctest::Approx(bets::stakes_of_a_week(true) - bets::race_stakes_of_a_week(true)).epsilon(0.15));
}

TEST_CASE("Arena links: the bookmakers write down what they have time for, and two casinos share the bets") {
    CHECK(bets::writes(0) == 900);
    CHECK(bets::writes(100) == 2100);
    CHECK(bets::writes(500) == bets::writes(200));
    sLinksGame game;
    const auto short_week = game.week(2000);
    CHECK(short_week.Stakes == 2000);
    CHECK(short_week.Short);
    CHECK(says(*game.casino, "Your bookmakers had no time for "));
    CHECK(game.casino->book().Room == 0);
    g_Game->advance_date();
    const auto nobody = game.week(0);
    CHECK(nobody.Stakes == 0);
    CHECK(nobody.Fights == 0);
    CHECK(bets::last_week(*game.casino).empty());
    g_Game->advance_date();

    // the class of the own arena brings more of them
    const int before = bets::stakes_of_a_week(false);
    add<sArena>(BuildingType::ARENA, "Sands").business().Class = arena::EClass::COLOSSEUM;
    CHECK(bets::stakes_of_a_week(false) == doctest::Approx(1.25 * before).epsilon(0.03));

    auto& other = add<sCasino>(BuildingType::CASINO, "King");
    hire(*game.casino, "Ada", JOB_BOOKMAKER, JOB_RESTING);
    CHECK(bets::has_bookmaker(*game.casino));
    CHECK_FALSE(bets::has_bookmaker(other));
    the_league().play_out();
    const auto stakes = [&](sCasino& casino) {
        casino.book().Room = 1e6;
        bets::settle(casino);
        return casino.book().Stakes;
    };
    const int alone = stakes(*game.casino);
    hire(other, "Eve", JOB_RESTING, JOB_BOOKMAKER);
    CHECK(stakes(*game.casino) == doctest::Approx(alone / 2.0).epsilon(0.001));
    CHECK(stakes(other) == doctest::Approx(alone / 2.0).epsilon(0.001));
}

TEST_CASE("Arena links: who has a bet comes to see the fight") {
    sLinksGame game;
    CHECK(bets::crowd_factor() == doctest::Approx(1));
    game.casino->book().Stakes = 2500;
    CHECK(bets::crowd_factor() == doctest::Approx(1.025));
    game.casino->book().Stakes = 20000;
    CHECK(bets::crowd_factor() == doctest::Approx(1.05));
}

TEST_CASE("Arena links: a bookmaker works in the casino, and its week pays") {
    sLinksGame game;
    auto& arena = add<sArena>(BuildingType::ARENA, "Sands");
    CHECK(game.casino->offers_job(JOB_BOOKMAKER));
    CHECK_FALSE(game.game.brothel->offers_job(JOB_BOOKMAKER));
    CHECK_FALSE(arena.offers_job(JOB_BOOKMAKER));
    CHECK(game.casino->customer_draw(JOB_BOOKMAKER).PerGirl > 2);
    game.casino->book().High = true;
    CHECK(game.casino->customer_draw(JOB_BOOKMAKER).PerGirl == doctest::Approx(1));
    game.casino->book().High = false;

    // the manager finds one after the tables and the bar
    std::stringstream ss;
    for (int i = 0; i < 4; ++i) {
        auto girl = hire(*game.casino, "Girl" + std::to_string(i), JOB_RESTING, JOB_RESTING);
        game.casino->auto_assign_job(*girl, ss, false);
    }
    CHECK(game.casino->num_girls_on_job(JOB_BOOKMAKER, false) == 1);
    CHECK(ss.str().find("take the bets on the arena.") != std::string::npos);

    for (int i = 0; i < 4; ++i) hire(arena, "Fighter" + std::to_string(i), JOB_RESTING, JOB_FIGHTARENAGIRLS, 70);
    for (int week = 0; week < 2; ++week) {
        rested(*game.casino);
        rested(arena);
        g_Game->NextWeek();
        const auto& book = game.casino->book();
        CAPTURE(week);
        CHECK(book.Fights > 40);
        CHECK(book.Stakes > 2000);
        CHECK(says(*game.casino, "The town put " + std::to_string(book.Stakes) + " gold on "));
        CHECK(links::last_week(*game.casino).find(bets::last_week(*game.casino)) != std::string::npos);
        CHECK((arena.m_Given.Bettors > 0) == (week > 0));               // those who bet last week
        CHECK(says(arena, "People who had a bet in your casino") == (week > 0));
    }
    CHECK(links::last_week(arena).find("Bettors of your casino paid it ") != std::string::npos);
}

TEST_CASE("Arena links: the book is in the save") {
    bets::sBook book;
    CHECK(reloaded(book).Noble.Noble.empty());
    book.High = true;
    book.Stakes = 4000;
    book.Paid = 3700;
    book.Fights = 61;
    book.Short = true;
    book.Noble = {"Lady Ysolde Marr", true, 12, "Freya", 3000, 12000, 0.2, true};
    const auto loaded = reloaded(book);
    CHECK(loaded.High);
    CHECK(loaded.kept() == 300);
    CHECK(loaded.Fights == 61);
    CHECK(loaded.Short);
    CHECK(loaded.Noble.Noble == book.Noble.Noble);
    CHECK(loaded.Noble.Lady);
    CHECK(loaded.Noble.Fighter == 12);
    CHECK(loaded.Noble.Name == "Freya");
    CHECK(loaded.Noble.Stake == 3000);
    CHECK(loaded.Noble.Pays == 12000);
    CHECK(loaded.Noble.Chance == doctest::Approx(0.2));
    CHECK(loaded.Noble.Taken);

    // by way of the building, as the game does it
    sLinksGame game;
    game.casino->book() = book;
    game.clinic->ward().Beds = patients::EVERYBODY;
    game.clinic->ward().Strangers = {"Freya of the gold league"};
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertEndChild(el);
    static_cast<cBuilding&>(*game.casino).save_xml(*el);
    auto* second = doc.NewElement("Building");
    doc.InsertEndChild(second);
    static_cast<cBuilding&>(*game.clinic).save_xml(*second);
    sCasino casino;
    static_cast<cBuilding&>(casino).load_xml(*el);
    CHECK(casino.book().High);
    CHECK(casino.book().Noble.Pays == 12000);
    sClinic clinic;
    static_cast<cBuilding&>(clinic).load_xml(*second);
    CHECK(clinic.ward().Beds == patients::EVERYBODY);
    CHECK(clinic.ward().Strangers.size() == 1);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The bet of the noble
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena links: the chances to win the tournament are those of its fights") {
    sLinksGame game;
    game.to_tournament();
    const auto chances = the_league().title_chances();
    CHECK(chances.size() == 16);
    double sum = 0, best = 0;
    for (const auto& [id, chance] : chances) {
        CHECK(chance > 0);
        sum += chance;
        best = std::max(best, chance);
    }
    CHECK(sum == doctest::Approx(1));
    CHECK(best > 1.0 / 16);
    CHECK(best < 0.7);
}

TEST_CASE("Arena links: a noble bets on the winner of the tournament, if the player lets him") {
    enum { REFUSED, WON, LOST, POOR };
    for (const int how : {REFUSED, WON, LOST, POOR}) {
        CAPTURE(how);
        sLinksGame game;
        game.to_tournament();
        auto& bet = game.casino->book().Noble;
        bets::noble_comes();
        CHECK(bet.Noble.empty());                                       // nobody takes it down
        CHECK(bets::noble_text().empty());
        hire(*game.casino, "Ada", JOB_BOOKMAKER, JOB_BOOKMAKER);

        test_game::cScriptedUI ui({how == REFUSED ? 1 : 0});
        const long gold = g_Game->gold().ival();
        const int liked = nobility();
        {
            test_game::sScopedUI scoped(ui);
            bets::noble_comes(false);
            CHECK_FALSE(bet.Taken);
            REQUIRE_FALSE(bet.Race);
            CHECK(bet.Stake >= 500);
            CHECK(bet.Stake % 100 == 0);
            CHECK(bet.Pays <= bets::NOBLE_MOST);
            CHECK(bet.Pays == doctest::Approx(bet.Stake * 0.85 / bet.Chance).epsilon(0.01));
            CHECK(the_league().find(bet.Fighter)->Name == bet.Name);
            CHECK(bets::noble_status(*game.casino).empty());
            ui.answer_all();
        }
        CHECK(ui.said(" sits down at the table of your bookmaker"));
        REQUIRE(ui.offered.size() == 1);
        CHECK(ui.offered.front().size() == 2);
        if (how == REFUSED) {
            CHECK(ui.said("takes the purse to a bookmaker of the town."));
            CHECK(bet.Noble.empty());
            CHECK(g_Game->gold().ival() == gold);
            CHECK(nobility() == liked + bets::NOBLE_REFUSED);
            continue;
        }
        REQUIRE(bet.Taken);
        const auto taken = bet;
        CHECK(g_Game->gold().ival() == gold + taken.Stake);
        CHECK(nobility() == liked);
        CHECK(bets::noble_status(*game.casino).find(taken.Name) != std::string::npos);
        bets::noble_comes();                                            // one at a time
        CHECK(bet.Noble == taken.Noble);

        the_league().play_out();
        REQUIRE(the_league().cup().Played);
        bet.Name = how == LOST ? "Somebody Else" : the_league().cup().Champion;
        if (how == POOR) g_Game->gold().misc_debit(g_Game->gold().ival() - 100);
        const long before = g_Game->gold().ival();
        bets::settle(*game.casino);
        CHECK(bet.Noble.empty());
        CHECK(before - g_Game->gold().ival() == (how == LOST ? 0 : how == POOR ? 100 : taken.Pays));
        CHECK(nobility() == liked + (how == LOST ? 0 : how == POOR ? bets::NOBLE_CHEATED : bets::NOBLE_PAID));
        CHECK(says(*game.casino, how == LOST ? "stay in your casino." : how == POOR ? "will not forget that." : "likes a house that pays at once."));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The wounded in the clinic
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena links: the clinic closes the wounds of the player's fighters in one week") {
    sLinksGame game;
    auto& arena = add<sArena>(BuildingType::ARENA, "Sands");
    arena.business() = {arena::EClass::CITY, arena::STANDS | arena::INFIRMARY};
    const auto hurt = [&] {
        auto girl = hire(arena, "Runa", JOB_RESTING, JOB_FIGHTARENAGIRLS);
        gladiators::sResult result;
        for (int tries = 0; tries < 2000 && !result.Wounded; ++tries) {
            girl->set_stat(STAT_HEALTH, 100);
            result = {};
            gladiators::suffer(*girl, result);
        }
        REQUIRE(result.Wounded);
        CHECK(girl->m_Gladiator.HealedWeek == week_now() + result.WeeksOut + 1);
        return result;
    };
    CHECK_FALSE(patients::works(*game.clinic));
    auto result = hurt();                                               // no doctor and no nurse: the infirmary, once in four weeks
    CHECK_FALSE(result.Clinic);
    CHECK(result.Infirmary);
    game.clinic->set_town_doctor(true);
    CHECK_FALSE(patients::works(*game.clinic));
    game.staff(1);
    CHECK(patients::works(*game.clinic));

    for (int i = 0; i < 2; ++i) {                                       // one for each nurse and shift
        result = hurt();
        CHECK(result.Clinic);
        CHECK_FALSE(result.Infirmary);
        CHECK(result.WeeksOut == patients::WEEKS);
    }
    result = hurt();
    CHECK_FALSE(result.Clinic);
    CHECK(result.WeeksOut == gladiators::WOUND_WEEKS);
    CHECK(game.clinic->ward().Own == 2);

    // they take the care that is there first, and it costs nothing
    game.clinic->ward().Beds = patients::NOBODY;
    CHECK(patients::week(*game.clinic, 20) == 20 - 2 * patients::CARE);
    CHECK(game.clinic->ward().LastOwn == 2);
    CHECK(game.clinic->ward().Own == 0);
    CHECK(game.clinic->ward().Fees == 0);
    CHECK(says(*game.clinic, "Your clinic nurses 2 wounded fighters of yours."));
    CHECK(patients::last_week(*game.clinic) == "Last week it took in 2 wounded fighters of yours.");
    CHECK(hurt().Clinic);
}

TEST_CASE("Arena links: the wounded of the others pay, are back sooner and remember it") {
    sLinksGame game;
    game.staff(3);
    the_league().play_out();
    std::vector<int> hurt;
    for (int league = league::GOLD; league <= league::QUALIFICATION; ++league) hurt.push_back(women(league, EOwner::FREE, 1).front());
    auto& ward = game.clinic->ward();
    // those who were wounded this week in the fights of the league
    int others[2] = {};
    for (const auto* fighter : the_league().fresh_wounds()) {
        if (the_league().transfers().stands(*fighter)) ++others[fighter->League > league::SILVER];
        CHECK(std::count(hurt.begin(), hurt.end(), fighter->Id) == 0);
    }
    for (const int id : hurt) wounded(id);

    ward.Beds = patients::NOBODY;
    CHECK(patients::week(*game.clinic, 100) == 100);
    CHECK(ward.Strangers.empty());

    // the best leagues first; what the nurses have no time for is turned away
    ward.Beds = patients::BEST;
    const int best = 2 + others[0];
    CHECK(patients::week(*game.clinic, patients::CARE * best - 1) == patients::CARE - 1);
    CHECK(static_cast<int>(ward.Strangers.size()) == best - 1);
    CHECK(ward.TurnedAway == 1);
    const auto& gold = *the_league().find(hurt[0]);
    CHECK(the_league().weeks_wounded(gold) == patients::WEEKS + 1);
    CHECK(gold.Terms.NursedWeek == week_now());
    CHECK(gold.Terms.Scouted);
    CHECK(the_league().find(hurt[3])->Terms.NursedWeek == -1);
    CHECK(the_league().weeks_wounded(*the_league().find(hurt[3])) == gladiators::WOUND_WEEKS + 1);

    // everybody who is still there; the fees by the league
    ward.Beds = patients::EVERYBODY;
    const int rest = 1 + 2 + others[1];
    CHECK(patients::week(*game.clinic, 100) == 100 - patients::CARE * rest);
    CHECK(static_cast<int>(ward.Strangers.size()) == rest);
    CHECK(ward.TurnedAway == 0);
    CHECK(ward.Fees >= patients::FEE[2] + patients::FEE[3]);
    CHECK(says(*game.clinic, "They will remember it."));
    for (const int id : hurt) CHECK(the_league().find(id)->Terms.NursedWeek == week_now());
    CHECK(patients::last_week(*game.clinic).find("wounded fighters of others, for " + std::to_string(ward.Fees) + " gold.") != std::string::npos);
    CHECK(links::last_week(*game.clinic).find("Last week it took in ") != std::string::npos);

    sFighter star, novice;
    star.Star = true;
    novice.League = league::QUALIFICATION;
    CHECK(patients::fee(star) == patients::FEE_STAR);
    CHECK(patients::fee(novice) == 40);
    CHECK(ward.Fees < 100 * static_cast<int>(ward.Strangers.size()));

    // she comes to the player more easily for half a year
    const int id = hurt[3];
    const auto chance = [&] { return the_league().transfers().chance(*the_league().find(id)); };
    const int now = chance();
    rewrite(id, [](tinyxml2::XMLElement& node) { node.DeleteAttribute("NursedWeek"); });
    REQUIRE(the_league().find(id)->Terms.NursedWeek == -1);
    CHECK(now - chance() == patients::CHANCE_NURSED);
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("NursedWeek", week_now()); });
    CHECK(chance() == now);
    for (int week = 0; week < patients::NURSED_WEEKS; ++week) g_Game->advance_date();
    CHECK(now - chance() == patients::CHANCE_NURSED);
}

TEST_CASE("Arena links: the women of an enemy and who can not stand the player do not come") {
    sLinksGame game;
    game.staff(3);
    auto& rivals = g_Game->rivals();
    while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
    auto& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
    const int id = [] {
        for (const auto& [id, fighter] : the_league().fighters()) if (the_league().owner(fighter) == EOwner::RIVAL) return id;
        return 0;
    }();
    REQUIRE(id);
    const auto* girl = the_league().girl(*the_league().find(id));
    const std::string her_name = the_league().find(id)->Name;
    rewrite(id, [](tinyxml2::XMLElement& node) { node.DeleteAttribute("Dislike"); });
    auto& ward = game.clinic->ward();
    ward.Beds = patients::EVERYBODY;

    const auto comes = [&] {
        wounded(id);
        patients::week(*game.clinic, 100);
        return std::any_of(ward.Strangers.begin(), ward.Strangers.end(), [&](const std::string& name) { return name.find(her_name) == 0; });
    };
    rival.m_Attitude.change(-rival.m_Attitude.points(), "test");
    const int before = rival.m_Attitude.points();
    CHECK(comes());
    CHECK(rival.m_Attitude.points() == before + patients::RIVAL_THANKS);
    CHECK(girl->m_Gladiator.HealedWeek == week_now() + patients::WEEKS + 1);
    rival.m_Attitude.change(-90 - rival.m_Attitude.points(), "test");
    CHECK_FALSE(comes());
    CHECK(girl->m_Gladiator.HealedWeek == week_now() + gladiators::WOUND_WEEKS + 1);
}

TEST_CASE("Arena links: a year of the clinic in the game") {
    sLinksGame game;
    game.staff(3);
    int fees = 0, strangers = 0;
    for (int week = 0; week < league::SEASON_WEEKS; ++week) {
        rested(*game.clinic);
        g_Game->NextWeek();
        const auto& ward = game.clinic->ward();
        fees += ward.Fees;
        strangers += static_cast<int>(ward.Strangers.size());
        CHECK(ward.Own == 0);
        CHECK((ward.Fees > 0) == !ward.Strangers.empty());
    }
    MESSAGE("in a quarter of a year ", strangers, " women of the gold and the silver league for ", fees, " gold");
    CHECK(strangers > 2);
    CHECK(fees > 500);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena links: the setup of the casino and of the clinic") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(17);
        auto& casino = add<sCasino>(BuildingType::CASINO, "Ace");
        auto& clinic = add<sClinic>(BuildingType::CLINIC, "Mercy");
        const auto book = {"ClassInfo", "EquipmentInfo", "HighMarginToggle", "PlayOnCreditToggle"};
        const auto ward = {"ClassInfo", "EquipmentInfo", "TownDoctorToggle", "FighterBedsButton"};

        ui.open(std::make_shared<cScreenBuildingSetup>(), casino);
        CHECK(ui.text("ClassHeading") == "Bets on the arena");
        CHECK(ui.text("ClassInfo").find("Nobody writes the bets down") != std::string::npos);
        CHECK(ui.widget("FighterBedsButton")->IsHidden());
        ui.check_texts(book);
        ui.save("casino_empty");
        hire(casino, "Ada", JOB_BOOKMAKER, JOB_BOOKMAKER);
        casino.book().Stakes = 12400;
        casino.book().Paid = 11650;
        casino.book().Fights = 62;
        casino.book().Noble = {"Lady Evelyne Ashcombe-Montclair", true, 12, "Yennefer of Vengerberg", 12800, 14990, 0.2, true};
        ui.screen->init(false);
        ui.check_texts(book);
        ui.save("casino_book");
        ui.click("HighMarginToggle");
        CHECK(casino.book().High);
        CHECK(ui.text("ClassInfo").find("15% of it stay") != std::string::npos);
        ui.check_texts(book);

        window_manager().SetActiveBuilding(&clinic);
        ui.screen->init(false);
        CHECK(ui.text("EquipmentHeading") == "Fighters of the arena");
        CHECK(ui.widget("HighMarginToggle")->IsHidden());
        CHECK(ui.text("EquipmentInfo").find("It needs a doctor and a nurse") != std::string::npos);
        ui.check_texts(ward);
        ui.save("clinic_empty");
        ui.click("FighterBedsButton");
        ui.save("clinic_beds");
        ui.choose(patients::EVERYBODY);
        CHECK(clinic.ward().Beds == patients::EVERYBODY);
        ui.click("FighterBedsButton");
        ui.choose(patients::BEST);
        CHECK(clinic.ward().Beds == patients::BEST);
        clinic.set_town_doctor(true);
        hire(clinic, "Eve", JOB_NURSE, JOB_NURSE);
        clinic.ward().LastOwn = 12;
        clinic.ward().Strangers.assign(12, "Freya of the gold league");
        clinic.ward().Fees = 1950;
        ui.screen->init(false);
        ui.check_texts(ward);
        ui.save("clinic_ward");
    }
}
