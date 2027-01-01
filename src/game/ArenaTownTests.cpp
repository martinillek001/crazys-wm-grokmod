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

// Stage 8 of the arena: the town and the rivals. The bet of the houses with a rival (HouseBets.h) and the parade of the winner
// of the big tournament through a district (Parade.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <tinyxml2.h>
#include "BuildingLinks.h"
#include "Districts.h"
#include "Factions.h"
#include "Fear.h"
#include "Gladiators.h"
#include "HouseBets.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "Parade.h"
#include "Races.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cCustomers.h"
#include "character/sGirl.h"
#include "screens/cScreenTown.h"

extern cRng g_Dice;

namespace {
    using diplomacy::ECharacter;
    using districts::EDistrict;

    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }
    int gold_now() { return g_Game->gold().ival(); }

    std::shared_ptr<sGirl> woman(const std::string& name, int level) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_Gladiator.Style = gladiators::SWORD;
        girl->m_Gladiator.Experience = 40;
        return girl;
    }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS job, int level = 60, bool slave = false) {
        auto girl = woman(name, level);
        if (slave) girl->set_slave();
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    /// Changes what the league has written down about her, by way of its save.
    template<class F> void rewrite(const sGirl& girl, F&& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        const int id = the_league().find(girl)->Id;
        for (auto* node = el->FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
            if (node->IntAttribute("Id") == id) change(*node);
        }
        the_league().load(el);
    }
    void put(const sGirl& girl, int league) {
        rewrite(girl, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("League", league);
            node.DeleteAttribute("Gear");
        });
    }

    /// One rival with two fighters of level 60, "Bera" in the silver and "Cilla" in the bronze league, and an arena of the player.
    struct sBetGame {
        explicit sBetGame(ECharacter character = ECharacter::PREDATORY) {
            g_Dice.seed(31);
            the_league().seed(31);
            g_Game->gold().misc_credit(500000);
            auto& rivals = g_Game->rivals();
            while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
            rival = &rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_3", 60000, 3, 0, 5);
            rival->m_Character = character;
            bera = woman("Bera", 60);
            cilla = woman("Cilla", 55);
            for (const auto& girl : {bera, cilla}) rivals.give_girl(*rival, girl);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
            the_league().fighters();
            g_Game->races().racers();           // those who come to the rival later do not race
            put(*bera, league::SILVER);
            put(*cilla, league::BRONZE);
            for (const auto& girl : {bera, cilla}) {
                girl->m_Gladiator.Style = gladiators::SWORD;
                girl->m_Gladiator.Experience = 40;
            }
        }
        std::shared_ptr<sGirl> fighter(const std::string& name, int level, int league, bool slave = false) {
            auto girl = hire(*arena, name, JOB_FIGHTARENAGIRLS, level, slave);
            the_league().sign_up();
            put(*girl, league);
            return girl;
        }
        houses::sPair pair(const sGirl& girl) {
            for (const auto& one : houses::pairs(*rival)) if (one.Girl == &girl) return one;
            return {};
        }
        bool bet(const sGirl& girl, int kind, int gold = 0) {
            const auto one = pair(girl);
            for (const auto& stake : houses::stakes(*rival, one)) {
                if (stake.Kind == kind && (gold == 0 || stake.Gold == gold)) return !houses::make(*rival, one, stake).empty();
            }
            return false;
        }
        cBuilding& rose() { return *game.brothel; }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cRival* rival = nullptr;
        std::shared_ptr<sGirl> bera, cilla;
        cBuilding* arena = nullptr;
    };

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }
    int men() {
        int all = 0;
        for (const auto& gang : g_Game->gang_manager().GetPlayerGangs()) all += gang->m_Num;
        return all;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The bet of the houses
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena town: with whom a rival bets") {
    sBetGame game;
    CHECK(houses::least_chance(ECharacter::PREDATORY) < houses::least_chance(ECharacter::VENGEFUL));
    CHECK(houses::least_chance(ECharacter::VENGEFUL) < houses::least_chance(ECharacter::CAUTIOUS));
    CHECK(houses::least_chance(ECharacter::CAUTIOUS) < 50);             // so that a better house can win something from everybody
    CHECK(houses::why_not(*game.rival) == "You have nobody who could fight or race for your house this week.");

    auto even = game.fighter("Alba", 60, league::GOLD);
    auto weak = game.fighter("Dora", 30, league::QUALIFICATION);
    auto strong = game.fighter("Edda", 100, league::BRONZE);
    // the rival sends the one with the best chance against her
    const auto pair = game.pair(*even);
    CHECK(pair.Other == the_league().find(*game.bera)->Id);
    CHECK(pair.Against == "Bera Hale");
    CHECK(pair.Chance == doctest::Approx(gladiators::win_chance(*even, the_league().as_opponent(*the_league().find(*game.bera)))));
    CHECK(pair.Taken);
    CHECK(game.pair(*weak).Taken);
    CHECK_FALSE(game.pair(*strong).Taken);
    CHECK(houses::why_not(*game.rival).empty());
    CHECK(links::last_week(*game.arena) == game.rival->m_Name + " would bet with you on a fight or a race: see its card on the map.");
    const auto all = houses::pairs(*game.rival);
    REQUIRE(all.size() == 3);
    CHECK(all[0].Girl == even.get());
    CHECK(all[1].Girl == weak.get());
    CHECK(houses::question(*game.rival).find("Too strong for it: Edda Hale.") != std::string::npos);

    // a predatory rival takes what the others do not
    even->m_Gladiator.Experience = 90;
    const double chance = 100 * (1 - game.pair(*even).Chance);
    for (auto character : {ECharacter::PREDATORY, ECharacter::VENGEFUL, ECharacter::CAUTIOUS}) {
        game.rival->m_Character = character;
        CHECK(game.pair(*even).Taken == (chance >= houses::least_chance(character)));
    }

    // who can not fight does not
    even->m_Gladiator.HealedWeek = week_now() + 2;
    CHECK(game.pair(*even).Girl == nullptr);
    weak->m_NightJob = JOB_RESTING;
    CHECK(houses::why_not(*game.rival) == "Your women are too strong for the ones of " + game.rival->m_Name + ": it does not take the bet.");
    even->m_Gladiator.HealedWeek = 0;
    for (const auto& girl : {game.bera, game.cilla}) girl->m_Gladiator.HealedWeek = week_now() + 2;
    CHECK(houses::why_not(*game.rival) == game.rival->m_Name + " has nobody who could fight or race against your women this week.");
    game.rival->m_InTrouble = true;
    CHECK(houses::why_not(*game.rival) == game.rival->m_Name + " has no gold for a bet.");
}

TEST_CASE("Arena town: what two houses can bet") {
    sBetGame game;
    auto even = game.fighter("Alba", 60, league::GOLD);
    auto kinds = [&](int kind) {
        std::vector<houses::sStake> found;
        for (const auto& stake : houses::stakes(*game.rival, game.pair(*even))) if (stake.Kind == kind) found.push_back(stake);
        return found;
    };
    CHECK(kinds(houses::GOLD).size() == 3);
    CHECK(kinds(houses::SLAVE).empty());
    REQUIRE(kinds(houses::TRUCE).size() == 1);
    CHECK(kinds(houses::TRUCE)[0].Gold == g_Game->rivals().ransom(*game.rival));
    // it bets a quarter of what it can spare
    game.rival->m_Gold = game.rival->trouble_line() + houses::GOLD_PART * 3000;
    CHECK(kinds(houses::GOLD).size() == 2);
    game.rival->m_Gold = game.rival->trouble_line() + 100;
    CHECK(kinds(houses::GOLD).empty());

    // the slaves: about the same worth, no daughter, nobody who fights for her freedom, and not the two who fight
    auto own = hire(game.rose(), "Ada", JOB_WHOREBROTHEL, 50, true);
    auto theirs = woman("Gita", 50);
    theirs->set_slave();
    g_Game->rivals().give_girl(*game.rival, theirs);
    REQUIRE(kinds(houses::SLAVE).size() == 1);
    CHECK(kinds(houses::SLAVE)[0].Own == own->GetID());
    CHECK(kinds(houses::SLAVE)[0].Theirs == theirs->GetID());
    CHECK(kinds(houses::SLAVE)[0].Text.rfind("Your slave Ada Hale (", 0) == 0);
    own->m_Gladiator.FreedomFrom = 0;
    CHECK(kinds(houses::SLAVE).empty());
    own->m_Gladiator.FreedomFrom = -1;
    own->gain_trait(traits::YOUR_DAUGHTER);
    CHECK(kinds(houses::SLAVE).empty());
    own->lose_trait(traits::YOUR_DAUGHTER);
    for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA}) theirs->set_stat(stat, 100);
    for (SKILLS skill : SkillsRange) theirs->set_skill_direct(skill, 100);
    CHECK(kinds(houses::SLAVE).empty());                                // she is worth much more now

    // at war there is only the truce, and with a friend only the rest
    game.rival->m_Gold = 60000;
    game.rival->m_Relation = ERivalRelation::WAR;
    CHECK(kinds(houses::GOLD).empty());
    CHECK(kinds(houses::TRUCE).size() == 1);
    game.rival->m_Relation = ERivalRelation::ALLIED;
    CHECK(kinds(houses::GOLD).size() == 3);
    CHECK(kinds(houses::TRUCE).empty());
}

TEST_CASE("Arena town: the two meet in the league, whatever their leagues are, and the winner gets the gold") {
    int wins = 0, losses = 0;
    for (int seed = 0; seed < 12 && (wins == 0 || losses == 0); ++seed) {
        CAPTURE(seed);
        sBetGame game;
        auto girl = game.fighter("Alba", 60, league::GOLD);
        auto second = game.fighter("Dora", 60, league::SILVER);
        g_Dice.seed(100 + seed);
        const int before = gold_now(), theirs = game.rival->m_Gold;
        REQUIRE(game.bet(*girl, houses::GOLD, 6000));
        CHECK(gold_now() == before - 6000);
        CHECK(game.rival->m_Gold == theirs - 6000);
        CHECK(houses::text(*game.rival) == "Alba Hale meets Bera Hale this week, for 6000 gold of each house.");
        CHECK(houses::why_not(*game.rival) == "The bet is on: " + houses::text(*game.rival));
        CHECK(links::last_week(*game.arena) == "A bet with " + game.rival->m_Name + ": " + houses::text(*game.rival));
        // the arena shows it at once, and nobody else gets the same opponent
        CHECK(gladiators::opponent(*girl).Name == "Bera Hale");
        CHECK(gladiators::opponent(*second).Name != "Bera Hale");
        g_Game->NextWeek();
        const auto& hers = *the_league().find(*girl);
        const auto& others = *the_league().find(*game.bera);
        CHECK(hers.FoughtWeek == week_now() - 1);
        CHECK(others.FoughtWeek == week_now() - 1);
        CHECK(hers.Met == std::vector<int>{others.Id});
        CHECK(hers.Wins + hers.Losses == 1);
        CHECK(others.Wins == hers.Losses);
        const bool won = hers.Wins == 1;
        ++(won ? wins : losses);
        CHECK(says(girl->GetEvents(), "Your house and the one of " + game.rival->m_Name + " had a bet on this fight, and the whole town wanted to see it. " +
                                      (won ? "You have won the bet." : "You have lost the bet.")));
        CHECK(says(girl->GetEvents(), "Everybody wanted to see just these two"));
        CHECK_FALSE(game.rival->m_Bet.open());
        const std::string result = std::string("The bet of the houses: Alba Hale has ") + (won ? "beaten" : "lost to") + " Bera Hale of " + game.rival->m_Name +
                                   ". You " + (won ? "win" : "lose") + " 6000 gold.";
        CHECK(says(g_Game->rivals().GetEvents(), result));
        CHECK(game.rival->m_Attitude.points() == (won ? houses::WON : houses::LOST));
        // once a season
        CHECK(houses::why_not(*game.rival) == game.rival->m_Name + " bets once a season: again in 12 weeks.");
    }
    CHECK(wins > 0);
    CHECK(losses > 0);
}

TEST_CASE("Arena town: who gets what after the fight") {
    sBetGame game;
    auto girl = game.fighter("Alba", 60, league::GOLD);
    const int before = gold_now();

    SUBCASE("gold") {
        const int theirs = game.rival->m_Gold;
        for (bool won : {true, false}) {
            CAPTURE(won);
            game.rival->m_Bet = {};
            const int mine = gold_now(), its = game.rival->m_Gold;
            REQUIRE(game.bet(*girl, houses::GOLD, 3000));
            CHECK(houses::fought(*girl, won) == game.rival->m_Name);
            houses::week();
            CHECK(gold_now() == mine + (won ? 3000 : -3000));
            CHECK(game.rival->m_Gold == its + (won ? -3000 : 3000));
        }
        CHECK(gold_now() == before);
        CHECK(game.rival->m_Gold == theirs);
    }
    SUBCASE("they have not fought") {
        const int theirs = game.rival->m_Gold;
        REQUIRE(game.bet(*girl, houses::GOLD, 6000));
        houses::week();
        CHECK(gold_now() == before);
        CHECK(game.rival->m_Gold == theirs);
        CHECK(houses::why_not(*game.rival).empty());                    // they can bet again
        CHECK(game.game.sink->has_message_containing("Everybody keeps what is his."));
    }
    SUBCASE("the rival is gone") {
        REQUIRE(game.bet(*girl, houses::GOLD, 6000));
        g_Game->rivals().RemoveRival(game.rival);
        CHECK(gold_now() == before);
    }
    SUBCASE("a truce ends the war") {
        g_Game->rivals().declare_war(*game.rival);
        const int asks = g_Game->rivals().ransom(*game.rival), theirs = game.rival->m_Gold;
        REQUIRE(game.bet(*girl, houses::TRUCE));
        CHECK(gold_now() == before - asks);
        houses::fought(*girl, true);
        houses::week();
        CHECK(game.rival->m_Relation == ERivalRelation::TRUCE);
        CHECK(game.rival->m_TruceWeeks == diplomacy::TRUCE_WEEKS);
        CHECK(gold_now() == before);
        CHECK(game.rival->m_Gold == theirs);
    }
    SUBCASE("or it goes on") {
        g_Game->rivals().declare_war(*game.rival);
        const int asks = g_Game->rivals().ransom(*game.rival), theirs = game.rival->m_Gold;
        REQUIRE(game.bet(*girl, houses::TRUCE));
        houses::fought(*girl, false);
        houses::week();
        CHECK(game.rival->at_war());
        CHECK(gold_now() == before - asks);
        CHECK(game.rival->m_Gold == theirs + asks);
    }
    SUBCASE("a slave changes her house") {
        auto own = hire(game.rose(), "Ada", JOB_WHOREBROTHEL, 50, true);
        auto theirs = woman("Gita", 50);
        theirs->set_slave();
        g_Game->rivals().give_girl(*game.rival, theirs);
        SUBCASE("the rival's") {
            REQUIRE(game.bet(*girl, houses::SLAVE));
            CHECK(houses::text(*game.rival) == "Alba Hale meets Bera Hale this week, for Ada Hale against Gita Hale.");
            houses::fought(*girl, true);
            houses::week();
            CHECK(game.rose().girls().find_by_id(theirs->GetID()) == theirs.get());
            CHECK(game.rose().girls().find_by_id(own->GetID()) == own.get());
            CHECK(game.rival->m_Girls.find_by_id(theirs->GetID()) == nullptr);
        }
        SUBCASE("there is no bed for her") {
            REQUIRE(game.bet(*girl, houses::SLAVE));
            for (const auto& building : g_Game->buildings().buildings()) building->m_NumRooms = building->num_girls();
            const int its = game.rival->m_Gold;
            houses::fought(*girl, true);
            houses::week();
            CHECK(game.rival->m_Girls.find_by_id(theirs->GetID()) == theirs.get());
            CHECK(gold_now() > before);
            CHECK(gold_now() - before == its - game.rival->m_Gold);
        }
        SUBCASE("the player's") {
            REQUIRE(game.bet(*girl, houses::SLAVE));
            houses::fought(*girl, false);
            houses::week();
            CHECK(game.rose().girls().find_by_id(own->GetID()) == nullptr);
            CHECK(game.rival->m_Girls.find_by_id(own->GetID()) == own.get());
        }
        SUBCASE("he has sold her meanwhile") {
            REQUIRE(game.bet(*girl, houses::SLAVE));
            const int worth = game.rival->m_Bet.Gold;
            game.rose().remove_girl(own.get());
            houses::fought(*girl, false);
            houses::week();
            CHECK(gold_now() == before - worth);
        }
        CHECK_FALSE(game.rival->m_Bet.open());
    }
}

TEST_CASE("Arena town: what she gets after the bet does not help her") {
    sBetGame game;
    auto girl = game.fighter("Alba", 60, league::GOLD);
    const double chance = game.pair(*girl).Chance;
    REQUIRE(game.bet(*girl, houses::GOLD, 1000));
    CHECK(gladiators::win_chance(*girl, gladiators::opponent(*girl)) == doctest::Approx(chance));
    girl->m_Gladiator.Experience = 100;
    for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 90);
    const double now = gladiators::win_chance(*girl, gladiators::opponent(*girl));
    CHECK(now <= chance + 1e-6);
    CHECK(now > chance - 0.03);                                         // whole points only
    // but it is her own fault if she is weaker
    for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 20);
    girl->m_Gladiator.Experience = 0;
    CHECK(gladiators::win_chance(*girl, gladiators::opponent(*girl)) < chance - 0.1);
}

TEST_CASE("Arena town: nobody bets on the week of the big tournament") {
    sBetGame game;
    game.fighter("Alba", 60, league::BRONZE);
    while (!the_league().cup_week()) g_Game->NextWeek();
    CHECK(houses::why_not(*game.rival).rfind("The big tournament is held this week", 0) == 0);
}

TEST_CASE("Arena town: a bet is saved") {
    sBetGame game;
    auto girl = game.fighter("Alba", 60, league::GOLD);
    REQUIRE(game.bet(*girl, houses::GOLD, 6000));
    const auto bet = game.rival->m_Bet;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->rivals().SaveRivalsXML(*root);
    REQUIRE(g_Game->rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    const auto& loaded = g_Game->rivals().rival_on("brothel_3")->m_Bet;
    CHECK(loaded.open());
    CHECK(loaded.Week == bet.Week);
    CHECK(loaded.Girl == bet.Girl);
    CHECK(loaded.Other == bet.Other);
    CHECK(loaded.Stake == bet.Stake);
    CHECK(loaded.Gold == 6000);
    CHECK(loaded.Lead == doctest::Approx(bet.Lead));
    CHECK(loaded.Result == -1);
    houses::sBet none;
    auto* empty = doc.NewElement("Rival");
    root->InsertEndChild(empty);
    none.save(*empty);
    CHECK(empty->NoChildren());
    none.load(*empty);
    CHECK_FALSE(none.open());
}

// ---------------------------------------------------------------------------------------------------------------------
//  The parade
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena town: the winner of the big tournament goes through a district") {
    sBetGame game;
    auto girl = game.fighter("Alba", 80, league::GOLD);
    CHECK(parade::text().empty());
    CHECK(parade::options().empty());
    const auto home = districts::home_of(game.rose().lot());
    for (auto district : districts::ALL) g_Game->fear().add(district, 40);
    the_league().parade().Girl = girl->GetID();
    CHECK(parade::text().find("25 percent more guests") != std::string::npos);
    const auto options = parade::options();
    REQUIRE(options.size() == districts::COUNT);
    auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    if (gangs.empty()) g_Game->gang_manager().AddGang(std::make_unique<sGang>());
    for (auto& gang : gangs) gang->m_Num = 2;
    CHECK(parade::options()[int(EDistrict::MARKET)].rfind("Market: 1000 gold from the inns and shops, fear 40 to 15", 0) == 0);
    CHECK(parade::options()[int(EDistrict::UPPER_TOWN)].rfind("Upper Town: +5 with the nobility", 0) == 0);
    CHECK(parade::options()[int(EDistrict::LOWER_TOWN)].rfind("Lower Town: 6 men for your gangs", 0) == 0);
    CHECK(options[int(home)].find(", more guests") != std::string::npos);

    const int gold = gold_now(), nobles = g_Game->factions().standing(factions::EFaction::NOBILITY), before = men();
    SUBCASE("the shops pay") {
        parade::answer(int(EDistrict::MARKET));
        CHECK(gold_now() == gold + parade::GOLD);
        CHECK(g_Game->fear().value(EDistrict::MARKET) == 15);
        CHECK(g_Game->fear().value(EDistrict::HARBOUR) == 40);
        CHECK(parade::weeks_left(EDistrict::MARKET) == parade::WEEKS);
        CHECK(parade::weeks_left(EDistrict::HARBOUR) == 0);
    }
    SUBCASE("the nobility") {
        parade::answer(int(EDistrict::UPPER_TOWN));
        CHECK(g_Game->factions().standing(factions::EFaction::NOBILITY) == nobles + parade::NOBILITY);
        CHECK(gold_now() == gold);
    }
    SUBCASE("men for the gangs") {
        CHECK(parade::answer(int(EDistrict::HARBOUR)).find("6 men join your gangs.") != std::string::npos);
        CHECK(men() == before + parade::MEN);
    }
    SUBCASE("a daughter brings nobody to a brothel, and the district thanks him twice") {
        girl->gain_trait(traits::YOUR_DAUGHTER);
        CHECK(parade::text().find("brothel") == std::string::npos);
        for (const auto& option : parade::options()) CHECK(option.find("guests") == std::string::npos);
        parade::answer(int(home));
        CHECK(gold_now() == gold + 2 * parade::GOLD);
        CHECK(parade::weeks_left(home) == 0);
    }
    CHECK(parade::text().empty());                                      // it asks once
    CHECK(parade::answer(0).empty());
}

TEST_CASE("Arena town: the guests of the parade come for four weeks") {
    sBetGame game;
    for (const char* name : {"Ada", "Bea", "Cora", "Dina"}) hire(game.rose(), name, JOB_WHOREBROTHEL);
    auto girl = game.fighter("Alba", 80, league::GOLD);
    const auto home = districts::home_of(game.rose().lot());
    auto guests = [&] {
        g_Dice.seed(5);
        g_Game->customers().GenerateCustomers(game.rose(), true);
        return g_Game->customers().GetNumCustomers();
    };
    const int before = guests();
    REQUIRE(before >= 10);
    the_league().parade().Girl = girl->GetID();
    parade::answer(int(home));
    CHECK(parade::more_guests(*game.arena, 100, true) == 0);
    for (int week = parade::WEEKS; week > 0; --week) {
        CHECK(parade::weeks_left(home) == week);
        game.rose().m_Given.Parade = 0;
        CHECK(guests() == before + before * parade::GUESTS / 100);
        CHECK(says(game.rose().m_Events, "more nighttime customers drank to her for " + std::to_string(before * parade::GUESTS / 100 * parade::WINE) + " gold."));
        CHECK(game.rose().m_Given.Parade == before * parade::GUESTS / 100);
        g_Game->advance_date();
    }
    CHECK(links::last_week(game.rose()).find("more came last week after the parade of your winner.") != std::string::npos);
    CHECK(parade::weeks_left(home) == 0);
    CHECK(guests() == before);
}

TEST_CASE("Arena town: the script of the parade, and what is saved") {
    sBetGame game;
    auto girl = game.fighter("Alba", 80, league::GOLD);
    SUBCASE("the player chooses") {
        the_league().parade().Girl = girl->GetID();
        const int gold = gold_now();
        test_game::cAnswers answers({"Market"});
        parade::ask();
        scripting::answer_headless_dialogs();
        CHECK(answers.offers("Harbour"));
        CHECK(gold_now() == gold + parade::GOLD);
        CHECK(the_league().parade().Girl == 0);
    }
    SUBCASE("she is not with him any more") {
        the_league().parade().Girl = girl->GetID();
        game.arena->remove_girl(girl.get());
        parade::ask();
        CHECK(the_league().parade().Girl == 0);
    }
    SUBCASE("the save") {
        the_league().parade() = {77, int(EDistrict::HARBOUR), week_now(), "Alba Hale"};
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        the_league().parade() = {};
        the_league().load(el);
        CHECK(the_league().parade().Girl == 77);
        CHECK(parade::weeks_left(EDistrict::HARBOUR) == parade::WEEKS);
        CHECK(the_league().parade().Name == "Alba Hale");
        game.rose().m_Given.Parade = 3;
        auto* building = doc.NewElement("Building");
        el->InsertEndChild(building);
        game.rose().save_xml(*building);
        game.rose().m_Given.Parade = 0;
        game.rose().load_xml(*building);
        CHECK(game.rose().m_Given.Parade == 3);
        the_league().reset();
        CHECK(the_league().parade().District < 0);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena town: the card of a rival and of a district") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        g_Dice.seed(31);
        the_league().seed(31);
        g_Game->gold().misc_credit(500000);
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
        auto& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_3", 60000, 3, 12, 5);
        rival.m_Character = ECharacter::PREDATORY;
        auto town = std::make_shared<cScreenTown>();
        town->set_name("Town");
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        ui.open(town, *ui.game.brothel);
        auto& map = town->town_map();
        auto card = [&]() -> const sTownLotInfo& { return map.info(map.layout().index_of("brothel_3")); };
        auto action = [&](const std::string& label) {
            for (const auto& one : card().actions) if (one.label == label) return one;
            FAIL("no action " << label);
            return sTownLotAction{};
        };
        town->open_place("brothel_3");
        ui.save("bet_nobody");
        CHECK(action("Bet on a fight or race").enabled);
        ui.press(action("Bet on a fight or race").keycode);                    // a notice says why not
        CHECK_FALSE(rival.m_Bet.open());
        for (const char* name : {"Wilhelmina", "Hippolyta", "Clementina", "Philomena", "Ada", "Bela"}) hire(arena, name, JOB_FIGHTARENAGIRLS, 55);
        for (const char* name : {"Theodora", "Leontina"}) hire(arena, name, JOB_FIGHTARENAGIRLS, 100);
        for (int level : {40, 50, 60}) hire(*ui.game.brothel, "Slave" + std::to_string(level), JOB_WHOREBROTHEL, level, true);
        the_league().fighters();
        the_league().sign_up();
        town->init(true);
        town->open_place("brothel_3");
        REQUIRE(houses::why_not(rival).empty());
        ui.press(action("Bet on a fight or race").keycode);
        ui.save("bet_fighter");
        ui.choose(0);
        ui.save("bet_stake");
        ui.choose(1);
        CHECK(rival.m_Bet.open());
        CHECK(rival.m_Bet.Gold == 3000);
        ui.save("bet_made");
        CHECK_FALSE(action("Bet on a fight or race").enabled);
        CHECK(card().description.rfind("Your bet: ", 0) == 0);

        the_league().parade() = {0, int(EDistrict::HARBOUR), week_now(), "Wilhelmina Hale"};
        town->init(true);
        town->open_place("district_harbour");
        ui.save("parade_district");
    }
}
