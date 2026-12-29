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


// Stage 8 of the arena: two events of the town around it, the preacher in front of the arena and the duel at the ball of a
// countess (ArenaEvents.h, TownEvents.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <tinyxml2.h>
#include "ArenaEvents.h"
#include "Factions.h"
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "TownEvents.h"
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
    using factions::ETownEvent;

    league::cLeague& the_league() { return g_Game->league(); }
    factions::cTownEvents& events() { return g_Game->town_events(); }
    int gold_now() { return g_Game->gold().ival(); }
    int standing(EFaction faction) { return g_Game->factions().standing(faction); }
    void set_standing(EFaction faction, int points) {
        g_Game->factions().change_tenths(faction, points * 10 - g_Game->factions().tenths(faction), "test");
    }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, int level, JOBS job = JOB_FIGHTARENAGIRLS) {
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
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    /// Changes the league of a girl and how her last fights ended, by way of the save.
    void put(const sGirl& girl, int league, const std::string& form = "") {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        const int id = the_league().find(girl)->Id;
        for (auto* node = el->FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
            if (node->IntAttribute("Id") != id) continue;
            node->SetAttribute("League", league);
            if (!form.empty()) node->SetAttribute("Form", form.c_str());
        }
        the_league().load(el);
    }

    /// An arena, 50 000 gold, no gangs and a town that neither likes nor hates the player.
    struct sTownGame {
        sTownGame() {
            g_Dice.seed(43);
            the_league().seed(43);
            for (const auto faction : factions::ALL) set_standing(faction, 0);
            auto& gangs = g_Game->gang_manager();
            while (gangs.GetNumGangs() > 0) gangs.FireGang(0);
            g_Game->gold().misc_debit(gold_now());
            g_Game->gold().misc_credit(50000);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        }
        std::shared_ptr<sGirl> fighter(const std::string& name, int level, int league, int style = gladiators::SWORD) {
            auto girl = hire(*arena, name, level);
            girl->m_Gladiator.Style = style;
            the_league().fighters();
            the_league().sign_up();
            put(*girl, league);
            return girl;
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cBuilding* arena = nullptr;
    };

    /// The town comes with the event, and the player takes the first of these answers that he can. Returns what he was offered.
    std::vector<std::string> run(ETownEvent event, std::vector<std::string> choose) {
        test_game::cAnswers answers(std::move(choose));
        REQUIRE(events().start(event));
        scripting::answer_headless_dialogs();
        return answers.offered;
    }
    bool offers(const std::vector<std::string>& options, const std::string& start) {
        return std::any_of(options.begin(), options.end(), [&](const std::string& option) { return option.rfind(start, 0) == 0; });
    }
    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }
}

TEST_CASE("Arena events: when they come") {
    sTownGame game;
    CHECK_FALSE(events().fits(ETownEvent::SERMON));             // nobody fights in the arena
    CHECK_FALSE(events().fits(ETownEvent::DUEL));
    CHECK_FALSE(events().start(ETownEvent::DUEL));
    auto girl = game.fighter("Mira", 60, league::BRONZE);
    CHECK(events().fits(ETownEvent::SERMON));
    CHECK_FALSE(events().fits(ETownEvent::DUEL));               // the countess wants the gold or the silver league
    put(*girl, league::SILVER);
    CHECK(events().fits(ETownEvent::DUEL));
    SUBCASE("a friendly church lets him be") {
        set_standing(EFaction::CHURCH, factions::FAVOURABLE_FROM);
        CHECK_FALSE(events().fits(ETownEvent::SERMON));
        set_standing(EFaction::CHURCH, -80);
        CHECK(events().fits(ETownEvent::SERMON));
    }
    SUBCASE("a hostile nobility does not invite") {
        set_standing(EFaction::NOBILITY, factions::HOSTILE_FROM - 5);
        CHECK_FALSE(events().fits(ETownEvent::DUEL));
    }
    SUBCASE("she is not fit for it") {
        SUBCASE("tired") { girl->set_stat(STAT_TIREDNESS, 90); }
        SUBCASE("hurt") { girl->set_stat(STAT_HEALTH, 40); }
        SUBCASE("wounded") { girl->m_Gladiator.HealedWeek = static_cast<int>(g_Game->get_weeks_played()) + 2; }
        CHECK_FALSE(events().fits(ETownEvent::DUEL));
        CHECK(events().fits(ETownEvent::SERMON));
    }
    // both have a key in the save
    for (const auto event : {ETownEvent::SERMON, ETownEvent::DUEL}) {
        CHECK(factions::town_event_from_key(factions::town_event_key(event)) == event);
        CHECK_FALSE(factions::visits(event));
    }
}

TEST_CASE("Arena events: they are among the events of the weeks") {
    sTownGame game;
    auto girl = game.fighter("Mira", 60, league::GOLD);
    int sermons = 0, duels = 0;
    events().enabled(true);
    for (int week = 0; week < 400; ++week) {
        const int before = events().last_week();
        events().week_end();
        if (events().last_week() != before) {
            sermons += events().last() == ETownEvent::SERMON;
            duels += events().last() == ETownEvent::DUEL;
        }
        scripting::answer_headless_dialogs();
        for (const auto faction : factions::ALL) set_standing(faction, 0);
        girl->set_stat(STAT_TIREDNESS, 0);                      // the duels are tiring
        g_Game->advance_date();
    }
    MESSAGE("in 400 weeks: ", sermons, " sermons and ", duels, " duels");
    CHECK(sermons >= 5);
    CHECK(sermons <= 400 / factions::TOWN_EVENT_REPEAT + 1);
    CHECK(duels >= 5);
    CHECK(duels <= 400 / factions::TOWN_EVENT_REPEAT + 1);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The sermon
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena events: the preacher in front of the arena") {
    sTownGame game;
    auto girl = game.fighter("Mira", 60, league::BRONZE);
    const int gold = gold_now(), church = standing(EFaction::CHURCH);
    SUBCASE("a gift for the poor") {
        const auto options = run(ETownEvent::SERMON, {"Give him"});
        CHECK(options.size() == 3);                             // he has no gang
        CHECK(options[0] == "Give him 300 gold for the poor (church +5)");
        CHECK(options[1] == "Let Mira Hale speak to him (about 60 % that she wins him over)");
        CHECK(options[2] == "Let him preach (20 percent less from the crowd next week)");
        CHECK(gold_now() == gold - arena_events::GIFT);
        CHECK(standing(EFaction::CHURCH) == church + arena_events::GIFT_CHURCH);
        CHECK(events().crowd_percent(*game.arena) == 0);
    }
    SUBCASE("a rich arena gives a tenth of its week") {
        game.arena->m_Finance.arena_income(6040);
        CHECK(run(ETownEvent::SERMON, {"Give him"})[0] == "Give him 600 gold for the poor (church +5)");
        CHECK(gold_now() == gold - 600);
        CHECK(standing(EFaction::CHURCH) == church + arena_events::GIFT_CHURCH);
        g_Game->gold().misc_debit(gold_now() - 599);
        CHECK_FALSE(offers(run(ETownEvent::SERMON, {"Let him"}), "Give him"));
    }
    SUBCASE("without gold there is no gift") {
        g_Game->gold().misc_debit(gold - 299);
        CHECK_FALSE(offers(run(ETownEvent::SERMON, {"Let him"}), "Give him"));
        CHECK(events().crowd_percent(*game.arena) == -arena_events::SERMON_CROWD);
        CHECK(events().crowd_percent(*game.game.brothel) == 0);
        CHECK(events().kept_away(*game.game.brothel) == 0);
        CHECK(standing(EFaction::CHURCH) == church);
        events().week_end();                                    // for one week
        CHECK(events().crowd_percent(*game.arena) == 0);
    }
    SUBCASE("a gang") {
        g_Game->gang_manager().AddGang(std::make_unique<sGang>("The Wolves"));
        g_Game->player().suspicion(-100);
        run(ETownEvent::SERMON, {"Send a gang"});
        CHECK(standing(EFaction::CHURCH) == church + arena_events::GANG_CHURCH);
        CHECK(g_Game->player().suspicion() == arena_events::GANG_SUSPICION);
        CHECK(events().crowd_percent(*game.arena) == 0);
    }
    SUBCASE("a fighter speaks to him") {
        int won = 0;
        for (int i = 0; i < 60; ++i) {
            set_standing(EFaction::CHURCH, 0);
            girl->set_stat(STAT_FAME, 0);
            run(ETownEvent::SERMON, {"Let Mira"});
            if (events().crowd_percent(*game.arena) > 0) {
                ++won;
                CHECK(events().crowd_percent(*game.arena) == arena_events::WON_OVER_CROWD);
                CHECK(standing(EFaction::CHURCH) == arena_events::WON_OVER_CHURCH);
                CHECK(girl->fame() == arena_events::WON_OVER_FAME);
            } else {
                CHECK(events().crowd_percent(*game.arena) == -arena_events::SERMON_CROWD);
                CHECK(standing(EFaction::CHURCH) == arena_events::LOST_CHURCH);
                CHECK(girl->fame() == 0);
            }
        }
        CHECK(won >= 25);
        CHECK(won <= 47);
        CHECK(says(girl->GetEvents(), "gave her his blessing"));
    }
}

TEST_CASE("Arena events: whom the church likes") {
    sTownGame game;
    auto girl = game.fighter("Mira", 60, league::BRONZE);
    auto chance = [&](int style) {
        girl->m_Gladiator.Style = style;
        REQUIRE(events().prepare(ETownEvent::SERMON));
        for (const auto& option : arena_events::options()) if (option.rfind("Let Mira", 0) == 0) return option;
        return std::string();
    };
    CHECK(chance(gladiators::SWORD).find("about 60 %") != std::string::npos);
    CHECK(arena_events::text().find("rages against") == std::string::npos);
    CHECK(chance(gladiators::WARD).find("about 75 %") != std::string::npos);
    CHECK(chance(gladiators::IRONCLAD).find("about 75 %") != std::string::npos);
    CHECK(chance(gladiators::ILLUSION).find("about 45 %") != std::string::npos);
    CHECK(arena_events::text().find("Most of all he rages against Mira Hale: \"She lies to your very eyes, and you clap!\"") != std::string::npos);
    CHECK(chance(gladiators::BERSERKER).find("about 45 %") != std::string::npos);
    CHECK(arena_events::text().find("\"She howls like a beast, and you clap!\"") != std::string::npos);
    // the best speaker is not the best fighter
    auto other = game.fighter("Sela", 40, league::QUALIFICATION, gladiators::WARD);
    other->set_stat(STAT_CHARISMA, 90);
    CHECK(chance(gladiators::SWORD).empty());
    CHECK(arena_events::options()[1].rfind("Let Sela Hale speak to him (about 80 %", 0) == 0);
    other->set_stat(STAT_CHARISMA, 100);
    other->set_stat(STAT_SPIRIT, 100);
    CHECK(arena_events::options()[1].find("about 90 %") != std::string::npos);
}

TEST_CASE("Arena events: what the crowd pays after the sermon") {
    auto earned = [](int percent) {
        sTownGame game;
        auto girl = game.fighter("Mira", 60, league::SILVER);
        REQUIRE(events().prepare(ETownEvent::SERMON));
        if (percent) events().keep_away(-percent, "A preacher thunders in front of The Pit");
        g_Dice.seed(77);
        the_league().seed(77);
        g_Game->NextWeek();
        const bool less = says(game.arena->m_Events, "A preacher thunders in front of The Pit: the crowd paid about ");
        CHECK(less == (percent != 0));
        CHECK(says(game.arena->m_Events, percent > 0 ? " gold more." : " gold less.") == (percent != 0));
        double paid = 0;                                        // what the crowd paid for her fights
        for (int i = 0; i < girl->GetEvents().GetNumEvents(); ++i) {
            const std::string text = girl->GetEvents().GetMessage(i).GetMessage();
            if (const auto at = text.find("who paid "); at != std::string::npos) paid += std::stoi(text.substr(at + 9));
        }
        return paid;
    };
    const double usual = earned(0);
    REQUIRE(usual > 200);
    CHECK(earned(-20) == doctest::Approx(usual * 0.8).epsilon(0.01));
    CHECK(earned(10) == doctest::Approx(usual * 1.1).epsilon(0.01));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The duel
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena events: whom the countess invites") {
    sTownGame game;
    auto girl = game.fighter("Mira", 60, league::SILVER);
    for (int i = 0; i < 30; ++i) {
        REQUIRE(events().prepare(ETownEvent::DUEL));
        const auto* other = the_league().find(events().other());
        REQUIRE(other);
        CHECK(other->League == league::SILVER);
        CHECK(the_league().owner(*other) != league::EOwner::PLAYER);
        CHECK(the_league().weeks_wounded(*other) == 0);
        const double chance = gladiators::win_chance(*girl, the_league().as_opponent(*other));
        CHECK(chance >= arena_events::DUEL_EVEN_FROM);
        CHECK(chance <= arena_events::DUEL_EVEN_TO);
        CHECK(arena_events::text().find(other->Name + " has promised me to show what she can") != std::string::npos);
        CHECK(arena_events::text().find(" of the silver league (") != std::string::npos);
    }
    // with a fighter of the gold league it is one of the gold league, and for a weak one it is the weakest there
    auto weak = game.fighter("Sela", 30, league::GOLD);
    girl->set_stat(STAT_TIREDNESS, 90);
    REQUIRE(events().prepare(ETownEvent::DUEL));
    const auto* chosen = the_league().find(events().other());
    CHECK(chosen->League == league::GOLD);
    const double best = gladiators::win_chance(*weak, the_league().as_opponent(*chosen));
    CHECK(best < arena_events::DUEL_EVEN_FROM);
    for (const auto& [id, fighter] : the_league().fighters()) {
        if (fighter.League != league::GOLD || the_league().owner(fighter) == league::EOwner::PLAYER || the_league().weeks_wounded(fighter)) continue;
        CHECK(gladiators::win_chance(*weak, the_league().as_opponent(fighter)) <= best);
    }
}

TEST_CASE("Arena events: the player chooses among his best three") {
    sTownGame game;
    int level = 50;
    for (const char* name : {"Ada", "Bea", "Cleo", "Dina", "Elsa"}) game.fighter(name, level += 5, league::GOLD);
    REQUIRE(events().prepare(ETownEvent::DUEL));
    const auto options = arena_events::options();
    REQUIRE(options.size() == arena_events::DUEL_CHOICES + 1);
    CHECK(options[0].rfind("Send Elsa Hale", 0) == 0);
    CHECK(options[1].rfind("Send Dina Hale", 0) == 0);
    CHECK(options[2].rfind("Send Cleo Hale", 0) == 0);
    CHECK(options[3] == "Decline politely");
}

TEST_CASE("Arena events: the duel at the ball") {
    sTownGame game;
    auto girl = game.fighter("Mira", 85, league::GOLD);
    const int nobility = standing(EFaction::NOBILITY);
    SUBCASE("he declines") {
        const int gold = gold_now();
        run(ETownEvent::DUEL, {"Decline"});
        CHECK(gold_now() == gold);
        CHECK(standing(EFaction::NOBILITY) == nobility);
        CHECK(girl->tiredness() == 0);
    }
    SUBCASE("she fights") {
        int won = 0, patrons = 0;
        const int rounds = 60;
        for (int i = 0; i < rounds; ++i) {
            set_standing(EFaction::NOBILITY, 0);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_FAME, 0);
            girl->m_Gladiator.Experience = 70;
            const int gold = gold_now(), fights = girl->m_Gladiator.Wins + girl->m_Gladiator.Losses;
            const bool patron = the_league().find(*girl)->Patron >= 0;
            run(ETownEvent::DUEL, {"Send Mira"});
            CHECK(girl->tiredness() == arena_events::DUEL_TIREDNESS);
            CHECK(girl->m_Gladiator.Experience == 70 + arena_events::DUEL_LESSON);
            CHECK(girl->health() == 100);
            CHECK_FALSE(gladiators::wounded(*girl));
            // it is no fight of the league, and she fights there as in any other week
            CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == fights);
            CHECK_FALSE(gladiators::fought(*girl));
            if (gold_now() > gold) {
                ++won;
                CHECK(gold_now() == gold + arena_events::PURSE);
                CHECK(standing(EFaction::NOBILITY) == arena_events::DUEL_NOBILITY);
                CHECK(girl->fame() == arena_events::DUEL_FAME);
            } else {
                CHECK(standing(EFaction::NOBILITY) == arena_events::DUEL_LOST);
                CHECK(girl->fame() == 0);
            }
            if (i < rounds / 2) CHECK(the_league().find(*girl)->Patron < 0);        // nobles want one who wins in the league
            if (i == rounds / 2) put(*girl, league::GOLD, "WWW");
            patrons += !patron && the_league().find(*girl)->Patron >= 0;
        }
        CHECK(won >= 10);
        CHECK(won <= 50);
        CHECK(patrons == 1);                                    // she keeps the one she has found
        CHECK(says(girl->GetEvents(), "at the ball of a countess, with blunt weapons, and won."));
    }
}

TEST_CASE("Arena events: what is saved") {
    sTownGame game;
    game.fighter("Mira", 60, league::GOLD);
    for (const int percent : {arena_events::SERMON_CROWD, -arena_events::WON_OVER_CROWD}) {
        REQUIRE(events().prepare(ETownEvent::SERMON));
        events().keep_away(percent, "A preacher");
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("TownEvents");
        doc.InsertEndChild(el);
        events().save(*el);
        events().reset();
        CHECK(events().crowd_percent(*game.arena) == 0);
        events().load(el);
        CHECK(events().crowd_percent(*game.arena) == -percent);
        CHECK(events().last() == ETownEvent::SERMON);
        CHECK(events().week_of(ETownEvent::SERMON) == static_cast<int>(g_Game->get_weeks_played()));
        CHECK(events().week_of(ETownEvent::DUEL) == -1000);
    }
}
