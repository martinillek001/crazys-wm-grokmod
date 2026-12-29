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

// Stage 7 of the arena: what it has with the brothel (WinnersEvening.h) and with the house of the player (Trophies.h, ShowFight.h,
// Bodyguard.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include "ScriptedUI.h"
#include <algorithm>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include <tinyxml2.h>
#include "Audience.h"
#include "Bodyguard.h"
#include "BuildingLinks.h"
#include "Establishment.h"
#include "Factions.h"
#include "Feasts.h"
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "Residence.h"
#include "RivalDiplomacy.h"
#include "ShowFight.h"
#include "Transfers.h"
#include "Trophies.h"
#include "WinnersEvening.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "screens/cScreenBuildingSetup.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    using factions::EFaction;
    using feasts::EGuests;

    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }
    int nobility() { return g_Game->factions().standing(EFaction::NOBILITY); }
    cBuilding& house() { return *g_Game->buildings().building_with_type(BuildingType::HOUSE); }
    feasts::cFeasts& the_feasts() { return *feasts::of(house()); }

    std::shared_ptr<sGirl> woman(int level, const std::string& name) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_Gladiator.Experience = 60;
        girl->m_Gladiator.Style = gladiators::SWORD;
        return girl;
    }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS job, int level = 60) {
        auto girl = woman(level, name);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    void rested(sGirl& girl) {
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl.set_stat(stat, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
    }

    /// A game with a house, a brothel, an arena and a lot of gold.
    struct sHouseGame {
        sHouseGame() {
            g_Dice.seed(23);
            the_league().seed(23);
            g_Game->gold().misc_credit(500000);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        }
        cBuilding& rose() { return *game.brothel; }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cBuilding* arena = nullptr;
    };

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }

    /// Writes into the hall of fame of the league, by way of its save.
    void remember(const char* kind, const std::string& name, int season, bool own) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().fighters();                        // a league without women is not saved
        the_league().save(*el);
        auto* node = doc.NewElement("Legend");
        node->SetAttribute("Kind", kind);
        node->SetAttribute("Season", season);
        node->SetAttribute("Name", name.c_str());
        node->SetAttribute("Text", "test");
        if (own) node->SetAttribute("Own", true);
        el->InsertEndChild(node);
        the_league().load(el);
    }
    void residence_with(std::vector<residence::EWing> wings) {
        REQUIRE(residence::rebuild(house()));
        for (auto wing : wings) REQUIRE(residence::build(house(), wing));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The evening of the winner
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena house: the winner of the big tournament gives an evening in a brothel of the player") {
    enum { EVENING, REST, ONLY_FIGHTS };
    for (const int how : {EVENING, REST, ONLY_FIGHTS}) {
        CAPTURE(how);
        sHouseGame game;
        auto whore = hire(game.rose(), "Ada", JOB_WHOREBROTHEL);
        auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 80);
        girl->set_stat(STAT_FAME, 40);
        the_league().fighters();
        evening::ask();
        CHECK(evening::text().empty());                                 // nobody has won anything
        CHECK(evening::options().empty());

        girl->m_Gladiator.EveningOffer = true;
        if (how == ONLY_FIGHTS) {
            // her contract says so
            tinyxml2::XMLDocument doc;
            auto* el = doc.NewElement("League");
            doc.InsertEndChild(el);
            the_league().save(*el);
            const int id = the_league().find(*girl)->Id;
            for (auto* node = el->FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
                if (node->IntAttribute("Id") == id) node->SetAttribute("OnlyFights", true);
            }
            the_league().load(el);
            REQUIRE(the_league().find(*girl)->Terms.OnlyFights);
        }
        girl->set_stat(STAT_TIREDNESS, 40);
        girl->set_stat(STAT_HAPPINESS, 80);
        test_game::cScriptedUI ui({how == REST ? 1 : 0});
        {
            test_game::sScopedUI scoped(ui);
            evening::ask();
            ui.answer_all();
        }
        CHECK(ui.said("Mira Hale has won the big tournament"));
        CHECK(ui.said("About 14 rich guests come more, and each pays 100 gold for a seat at her table."));
        CHECK(ui.said("She wants only to fight") == (how == ONLY_FIGHTS));
        REQUIRE(ui.offered.size() == 1);
        CHECK(ui.offered.front() == std::vector<std::string>{"An evening in " + game.rose().name(), "Let her rest"});
        CHECK_FALSE(girl->m_Gladiator.EveningOffer);
        CHECK(evening::text().empty());                                 // she is asked once

        if (how == REST) {
            CHECK(ui.said("sleeps until noon"));
            CHECK(girl->tiredness() == 40 + evening::REST_TIREDNESS);
            CHECK(girl->happiness() == 80 + evening::REST_HAPPINESS);
            CHECK_FALSE(evening::tonight(*girl));
            CHECK(league::planned(*girl));
            continue;
        }
        CHECK(evening::tonight(*girl));
        CHECK_FALSE(league::planned(*girl));                            // the league does without her this week
        CHECK(gladiators::away(*girl) == "is the guest of " + game.rose().name() + " this week");

        const int fame = girl->fame(), liked = nobility(), house_fame = game.rose().m_Fame;
        CHECK(evening::guests(game.rose(), false) == 0);
        CHECK(evening::guests(*game.arena, true) == 0);
        CHECK(evening::guests(game.rose(), true) == 14);
        evening::week();
        CHECK(girl->tiredness() == 40 + evening::TIREDNESS);
        CHECK(girl->fame() == fame + evening::FAME);
        CHECK(girl->happiness() == 80 + (how == ONLY_FIGHTS ? evening::HAPPINESS_ONLY_FIGHTS : 0));
        CHECK(int(game.rose().m_Fame) == house_fame + evening::BROTHEL_FAME);
        CHECK(nobility() == liked + evening::NOBILITY);
        CHECK(game.rose().m_Finance.total_income() == 14 * evening::SEAT);
        CHECK(says(girl->GetEvents(), how == ONLY_FIGHTS ? "she would rather have fought it" : "and she enjoyed it"));
        g_Game->advance_date();
        CHECK_FALSE(evening::tonight(*girl));
        CHECK(gladiators::away(*girl).empty());
        CHECK(league::planned(*girl));
    }
}

TEST_CASE("Arena house: who gives no evening") {
    sHouseGame game;
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 80);
    test_game::cScriptedUI ui;
    test_game::sScopedUI scoped(ui);
    SUBCASE("a daughter of the player") {
        hire(game.rose(), "Ada", JOB_WHOREBROTHEL);
        girl->gain_trait(traits::YOUR_DAUGHTER);
    }
    SUBCASE("there is no brothel with girls in it") {}
    girl->m_Gladiator.EveningOffer = true;
    evening::ask();
    ui.answer_all();
    CHECK(ui.texts.empty());
    CHECK_FALSE(girl->m_Gladiator.EveningOffer);
}

TEST_CASE("Arena house: the week of the evening in the game") {
    sHouseGame game;
    std::vector<std::shared_ptr<sGirl>> whores;
    for (int i = 0; i < 4; ++i) whores.push_back(hire(game.rose(), "Ada" + std::to_string(i), JOB_WHOREBROTHEL));
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 80);
    girl->set_stat(STAT_FAME, 60);
    g_Game->NextWeek();
    rested(*girl);
    girl->m_Gladiator.EveningOffer = true;
    REQUIRE(evening::options().size() == 2);
    evening::answer(0);
    const int fights = girl->m_Gladiator.Wins + girl->m_Gladiator.Losses;
    g_Game->NextWeek();
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == fights);
    CHECK(says(girl->GetEvents(), "so she does not fight."));
    CHECK(says(girl->GetEvents(), "She gave an evening in " + game.rose().name()));
    CHECK(says(game.rose().m_Events, "16 rich guests came to see Mira Hale, who won the big tournament. They paid 1600 gold"));
    CHECK(game.rose().m_Given.Admirers == 16);
    CHECK(links::last_week(game.rose()) == "16 rich guests came last week to see Mira Hale, who won the big tournament, for 1,600 gold.");
    // and the week after it all is as it was
    rested(*girl);
    g_Game->NextWeek();
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == fights + 1);
    CHECK(game.rose().m_Given.Admirers == 0);
}

TEST_CASE("Arena house: the champion of the player is asked after the tournament") {
    // the best woman of the town, for as many seasons as she needs
    sHouseGame game;
    hire(game.rose(), "Ada", JOB_WHOREBROTHEL);
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 100);
    auto& league = the_league();
    bool won = false;
    test_game::cScriptedUI ui;
    test_game::sScopedUI scoped(ui);
    for (const char* item : {"Long Sword", "Chain Mail"}) girl->add_item(g_Game->inventory_manager().GetItem(item));
    for (int week = 0; week < 40 * league::SEASON_WEEKS && !won; ++week) {
        rested(*girl);
        girl->m_Gladiator.HealedWeek = 0;
        girl->m_Gladiator.Experience = 100;
        const bool cup = league.cup_week();
        g_Game->NextWeek();
        won = cup && league.cup().Own;
        CHECK(girl->m_Gladiator.EveningOffer == won);
    }
    REQUIRE(won);
    CHECK(evening::text().rfind("Mira Hale has won the big tournament", 0) == 0);
    CHECK(trophies::shown() >= 1);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The trophies
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena house: the trophies come from the hall of fame of the league") {
    sHouseGame game;
    CHECK(trophies::shown() == 0);
    CHECK(trophies::text().empty());
    remember("champion", "Somebody Else", 1, false);
    remember("streak", "Mira Hale", 1, true);
    CHECK(trophies::all().empty());
    remember("champion", "Mira Hale", 2, true);
    CHECK(trophies::all() == std::vector<std::string>{"the cup that Mira Hale won in season 2"});
    CHECK(trophies::quality() == trophies::QUALITY);
    CHECK(trophies::text() == "One trophy of the arena: +3 for a feast, +1 % that a woman of the arena signs.");
    remember("retired", "Sela Ward, The Hammer", 3, true);
    remember("champion", "Mira Hale", 4, true);
    CHECK(trophies::all().size() == 3);
    CHECK(trophies::all().at(1) == "what Sela Ward fought with in her last season");
    // the entrance has room for two, the hall for ten
    CHECK(trophies::shown() == trophies::SHOWN);
    CHECK(trophies::text() == "3 trophies of the arena, and room for 2: +6 for a feast, +2 % that a woman of the arena signs.");
    residence_with({residence::TROPHY_HALL});
    CHECK(trophies::shown() == 3);
    for (int i = 5; i < 15; ++i) remember("champion", "Mira Hale", i, true);
    CHECK(trophies::text().rfind("13 trophies of the arena, and room for 10: +30 for a feast", 0) == 0);
    CHECK(trophies::shown() == trophies::SHOWN_HALL);
    hire(house(), "Ada", JOB_RESTING);                  // an empty house says what it could give
    CHECK(links::last_week(house()).find("10 trophies of the arena (+30 for a feast).") != std::string::npos);
}

TEST_CASE("Arena house: a free woman of the arena signs more easily in a house with trophies") {
    sHouseGame game;
    const auto& transfers = the_league().transfers();
    int id = 0, before = 0;
    for (const auto& [number, fighter] : the_league().fighters()) {
        if (the_league().owner(fighter) != league::EOwner::FREE) continue;
        before = transfers.chance(fighter, {});
        if (before > 5 && before < 80) { id = number; break; }
    }
    REQUIRE(id > 0);
    remember("champion", "Mira Hale", 2, true);
    remember("champion", "Mira Hale", 3, true);
    CHECK(the_league().transfers().chance(*the_league().find(id), {}) == before + 2 * trophies::CHANCE);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The show fight at the feasts
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena house: who fights in front of the guests") {
    sHouseGame game;
    CHECK_FALSE(show::pair(show::NOBODY));
    CHECK_FALSE(show::pair(show::BEST));
    CHECK(show::text(show::NOBODY).empty());
    CHECK(show::text(show::BEST) == "You have no two fighters for your guests now.");
    auto best = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 90);
    auto good = hire(*game.arena, "Sela", JOB_FIGHTARENAGIRLS, 70);
    auto first = hire(*game.arena, "Ivy", JOB_FIGHTARENAGIRLS, 40);
    auto second = hire(*game.arena, "Nell", JOB_FIGHTARENAGIRLS, 35);
    hire(*game.arena, "Cleo", JOB_CITYGUARD, 95);
    first->m_Gladiator.Experience = 5;
    second->m_Gladiator.Experience = 0;
    const auto two = show::pair(show::BEST), novices = show::pair(show::NOVICES);
    REQUIRE(two);
    REQUIRE(novices);
    CHECK(two->First == best.get());
    CHECK(two->Second == good.get());
    CHECK(novices->First == second.get());
    CHECK(novices->Second == first.get());
    CHECK(two->quality() > novices->quality());
    CHECK(two->quality() <= show::QUALITY_MOST);
    CHECK(novices->quality() > 0);

    // the wounded, the tired and the guest of a brothel stay at home; the bodyguard is always there
    best->set_stat(STAT_TIREDNESS, show::TOO_TIRED + 1);
    CHECK(show::pair(show::BEST)->Second == first.get());
    best->set_stat(STAT_TIREDNESS, 0);
    good->m_Gladiator.HealedWeek = week_now() + 2;
    CHECK(show::pair(show::BEST)->Second == first.get());
    good->m_Gladiator.HealedWeek = 0;
    best->m_Gladiator.EveningWeek = week_now();
    best->m_Gladiator.EveningAt = "Rose";
    CHECK(show::pair(show::BEST)->First == good.get());
    best->m_Gladiator.EveningWeek = -1;
    auto guard = hire(house(), "Vera", JOB_BODYGUARD, 50);
    CHECK(show::pair(show::BEST)->First == guard.get());
    CHECK(show::pair(show::BEST)->Second == best.get());
    CHECK(show::pair(show::NOVICES)->First == guard.get());
}

TEST_CASE("Arena house: what a show fight does for the fighters") {
    sHouseGame game;
    auto one = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 60);
    auto two = hire(*game.arena, "Sela", JOB_FIGHTARENAGIRLS, 60);
    the_league().fighters();
    SUBCASE("novices learn") {
        one->m_Gladiator.Experience = 39;
        two->m_Gladiator.Experience = 0;
        const auto text = show::fought(show::NOVICES, *show::pair(show::NOVICES), true);
        CHECK(text.find(" in a show fight.") != std::string::npos);
        CHECK(one->m_Gladiator.Experience == show::NOVICE_BELOW);
        CHECK(two->m_Gladiator.Experience == show::LESSON);
        CHECK(one->fame() == 0);
        CHECK(says(one->GetEvents(), "She has learned from it."));
    }
    SUBCASE("the best become famous") {
        show::fought(show::BEST, *show::pair(show::BEST), true);
        CHECK(one->fame() == show::FAME);
        CHECK(two->fame() == show::FAME);
        CHECK(one->m_Gladiator.Experience == 60);
        CHECK(says(one->GetEvents(), "She fought against Sela Hale at your feast, with blunt weapons, and "));
        // no noble looks at a woman of the qualification
        CHECK(the_league().find(*one)->Patron < 0);
    }
    CHECK(one->tiredness() == show::TIREDNESS);
    CHECK(two->tiredness() == show::TIREDNESS);
    CHECK(one->health() == 100);
    // it is not a fight of the league
    CHECK(one->m_Gladiator.Wins + one->m_Gladiator.Losses + two->m_Gladiator.Wins + two->m_Gladiator.Losses == 0);
    CHECK(gladiators::weeks_wounded(*one) == 0);
}

TEST_CASE("Arena house: the trophies and the show fight make a feast better, but not for the poor of the church") {
    sHouseGame game;
    hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 90);
    hire(*game.arena, "Sela", JOB_FIGHTARENAGIRLS, 90);
    remember("champion", "Mira Hale", 2, true);
    auto& feasts = the_feasts();
    CHECK(feasts.extra() == trophies::QUALITY);
    feasts.show(show::BEST);
    const int both = trophies::QUALITY + show::pair(show::BEST)->quality();
    CHECK(feasts.extra() == both);

    // three weeks of a hostess, and then the guests come
    auto hostess = hire(house(), "Cora", JOB_HOSTESS, 60);
    for (int i = 0; i < feasts::WEEKS && feasts.last_grade() < 0; ++i) {
        rested(*hostess);
        g_Game->NextWeek();
    }
    REQUIRE(feasts.last_grade() >= 0);
    CHECK(feasts.last_show());
    CHECK(says(house().m_Events, "in a show fight"));
    CHECK(links::last_week(house()).find(" and with a show fight, ") != std::string::npos);

    // the save keeps the choice
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("House");
    doc.InsertEndChild(el);
    feasts.save(*el);
    feasts::cFeasts loaded;
    loaded.load(el);
    CHECK(loaded.show() == show::BEST);
    CHECK(loaded.last_show());
    feasts::cFeasts older;
    CHECK(older.show() == show::NOBODY);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The bodyguard
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena house: there is one bodyguard, and she takes one of the positions") {
    sHouseGame game;
    std::vector<std::shared_ptr<sGirl>> girls;
    for (const char* name : {"Ada", "Bea", "Cleo", "Dora"}) girls.push_back(hire(house(), name, JOB_RESTING, 80));
    const auto assign = [](sGirl& girl, JOBS job) { return g_Game->job_manager().assign_job(girl, job, EJobShift::FULL); };
    CHECK(bodyguard::on_duty() == nullptr);
    CHECK(assign(*girls[0], JOB_BODYGUARD).empty());
    CHECK(bodyguard::on_duty() == girls[0].get());
    CHECK(assign(*girls[1], JOB_BODYGUARD) == "There can be only one Bodyguard.");
    CHECK(assign(*girls[1], JOB_HEADGIRL).empty());
    CHECK(assign(*girls[2], JOB_HOSTESS).empty());
    CHECK_FALSE(assign(*girls[3], JOB_MISTRESS).empty());
    girls[0]->set_stat(STAT_HEALTH, bodyguard::ABLE_FROM - 1);
    CHECK(bodyguard::on_duty() == nullptr);
    girls[0]->set_stat(STAT_HEALTH, 100);
    CHECK(links::last_week(house()).find("Ada Hale guards you") != std::string::npos);
}

TEST_CASE("Arena house: a mage guards the player as well as a fencer, and a legend of the arena does it better") {
    sHouseGame game;
    auto fencer = hire(house(), "Ada", JOB_RESTING, 70);
    auto mage = hire(house(), "Bea", JOB_RESTING, 70);
    mage->m_Gladiator.Style = gladiators::ICE;
    const double one = fencer->job_performance(JOB_BODYGUARD), other = mage->job_performance(JOB_BODYGUARD);
    CHECK(one == doctest::Approx(other).epsilon(0.02));
    CHECK(bodyguard::chance(*fencer) > 25);
    CHECK(bodyguard::chance(*fencer) < 70);
    fencer->gain_trait(traits::ARENA_LEGEND);
    CHECK(fencer->job_performance(JOB_BODYGUARD) >= one + 20);
    auto weak = hire(house(), "Cleo", JOB_RESTING, 5);
    CHECK(bodyguard::chance(*weak) == bodyguard::CHANCE_LEAST);
}

TEST_CASE("Arena house: she stops the men of a rival as often as she says, or she is hurt") {
    sHouseGame game;
    CHECK(bodyguard::stands(true).What == bodyguard::EMet::NOBODY);
    auto girl = hire(house(), "Ada", JOB_BODYGUARD, 80);
    int stopped = 0;
    constexpr int TRIES = 2000;
    const int chance = bodyguard::chance(*girl);
    for (int i = 0; i < TRIES; ++i) {
        rested(*girl);
        const auto met = bodyguard::stands(i % 2);
        REQUIRE(met.What != bodyguard::EMet::NOBODY);
        CHECK(met.Text.rfind(" Your bodyguard Ada Hale ", 0) == 0);
        const bool good = met.What == bodyguard::EMet::STOPPED;
        stopped += good;
        CHECK(girl->health() == (good ? 100 : 100 + bodyguard::HURT));
    }
    CHECK(stopped * 100.0 / TRIES == doctest::Approx(chance).epsilon(0.1));
    // she is never killed, and who is badly hurt does not stand there again
    for (int i = 0; i < 40; ++i) bodyguard::stands(false);
    CHECK(girl->health() >= 5);
    CHECK_FALSE(girl->is_dead());
}

TEST_CASE("Arena house: the envoys give in more often with a bodyguard in the room") {
    sHouseGame game;
    auto& rivals = g_Game->rivals();
    cRival& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 50000, 0, 0, 0);
    rival.m_Character = diplomacy::ECharacter::CAUTIOUS;
    audience::sGuest envoy;
    envoy.Kind = audience::EGuest::ENVOY;
    envoy.Name = rival.m_Name;
    const int before = g_Game->audiences().more_chance(envoy);
    REQUIRE(before > 5);
    hire(house(), "Ada", JOB_BODYGUARD, 60);
    CHECK(g_Game->audiences().more_chance(envoy) == before + bodyguard::ENVOY);
}

TEST_CASE("Arena house: the evening is saved with her") {
    test_game::sHeadlessGame game;
    auto girl = woman(60, "Mira");
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Girl");
    doc.InsertEndChild(el);
    SUBCASE("nothing to save") {
        girl->m_Gladiator.save(*el);
        sGladiator loaded;
        loaded.load(*el);
        CHECK_FALSE(loaded.EveningOffer);
        CHECK(loaded.EveningWeek == -1);
        CHECK(loaded.EveningAt.empty());
    }
    SUBCASE("an offer and an evening") {
        girl->m_Gladiator.EveningOffer = true;
        girl->m_Gladiator.EveningWeek = 31;
        girl->m_Gladiator.EveningAt = "Rose";
        girl->m_Gladiator.save(*el);
        sGladiator loaded;
        loaded.load(*el);
        CHECK(loaded.EveningOffer);
        CHECK(loaded.EveningWeek == 31);
        CHECK(loaded.EveningAt == "Rose");
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena house: the setup of the house") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(23);
        g_Dice.seed(23);
        g_Game->gold().misc_credit(500000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        const auto texts = {"ClassInfo", "EquipmentInfo", "ResidenceInfo", "MassToggle", "GrandFeastToggle"};

        ui.open(std::make_shared<cScreenBuildingSetup>(), house());
        CHECK_FALSE(ui.widget("ShowFightButton")->IsHidden());
        CHECK(ui.text("ResidenceInfo").find("three of the five positions") != std::string::npos);
        ui.check_texts({"ClassInfo", "EquipmentInfo", "ResidenceInfo"});
        ui.save("house_setup");
        ui.click("ShowFightButton");
        ui.save("house_show_nobody");
        ui.choose(show::BEST);
        CHECK(the_feasts().show() == show::BEST);

        hire(arena, "Wilhelmina", JOB_FIGHTARENAGIRLS, 90);
        hire(arena, "Hippolyta", JOB_FIGHTARENAGIRLS, 80);
        for (int i = 0; i < 4; ++i) remember("champion", "Wilhelmina Hale", 2 + i, true);
        residence_with({residence::GREAT_HALL, residence::STUDY, residence::CHAPEL, residence::GARDEN, residence::TROPHY_HALL});
        the_feasts().grand(true);
        ui.screen->init(false);
        CHECK(show::text(show::BEST).find("Wilhelmina Hale and Hippolyta Hale fight for your guests (+") == 0);
        ui.check_texts(texts);
        ui.save("house_residence");
        ui.click("ShowFightButton");
        ui.save("house_show");
        ui.choose(show::NOVICES);
        CHECK(the_feasts().show() == show::NOVICES);
        ui.click("ShowFightButton");
        ui.choose(show::NOBODY);
        CHECK(the_feasts().show() == show::NOBODY);

        // the other buildings have no such button
        window_manager().SetActiveBuilding(&arena);
        ui.screen->init(false);
        CHECK(ui.widget("ShowFightButton")->IsHidden());
        ui.save("house_arena");
    }
}
