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

// Stage 7 of the arena, the last part: the best fighters meet their admirers, who go on to the other buildings
// (Admirers.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include "PageProbe.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <tinyxml2.h>
#include "Admirers.h"
#include "ArenaBusiness.h"
#include "BuildingLinks.h"
#include "Factions.h"
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cCustomers.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "screens/cScreenBuildingSetup.h"

extern cRng g_Dice;

namespace {
    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS job, int level = 60) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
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

    /// A fighter of this style in this league, who has fought this week.
    std::shared_ptr<sGirl> fighter(cBuilding& arena, const std::string& name, gladiators::EStyle style, int league, int level = 70) {
        auto girl = hire(arena, name, JOB_FIGHTARENAGIRLS, level);
        girl->m_Gladiator.Style = style;
        girl->m_Gladiator.Experience = 60;
        girl->m_Gladiator.Kit.WornWeek = week_now();
        the_league().fighters();
        the_league().sign_up();
        rewrite(*girl, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("League", league);
            node.SetAttribute("Wish", "half");          // and not only to fight
            node.DeleteAttribute("Second");
        });
        return girl;
    }

    /// A game with a brothel, an arena and a casino.
    struct sStarGame {
        sStarGame() {
            g_Dice.seed(29);
            the_league().seed(29);
            g_Game->gold().misc_credit(500000);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
            casino = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Dice", BuildingType::CASINO});
            meets(admirers::ALL);
        }
        cBuilding& rose() { return *game.brothel; }
        void meets(admirers::EWho who) { arena::of(*arena)->Admirers = who; }
        void open() {
            hire(rose(), "Rosa", JOB_WHOREBROTHEL);
            hire(*casino, "Dora", JOB_DEALER);
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cBuilding* arena = nullptr;
        cBuilding* casino = nullptr;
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

TEST_CASE("Arena admirers: who has some, and where they go") {
    sStarGame game;
    using namespace gladiators;
    auto sword = fighter(*game.arena, "Runa", SWORD, league::GOLD);
    auto net = fighter(*game.arena, "Nell", NET, league::SILVER);
    auto fire = fighter(*game.arena, "Bria", FIRE, league::GOLD);
    auto bronze = fighter(*game.arena, "Tilda", SWORD, league::BRONZE);
    CHECK(admirers::count(*sword) == admirers::GOLD);
    CHECK(admirers::count(*net) == admirers::SILVER);
    CHECK(admirers::count(*bronze) == 0);
    CHECK(admirers::why_not(*bronze) == "Only a fighter of the silver or the gold league has admirers.");
    sword->set_stat(STAT_FAME, 60);
    CHECK(admirers::count(*sword) == admirers::GOLD + 2);

    // a building nobody works in is closed
    CHECK(admirers::place(*sword) == admirers::NOWHERE);
    CHECK(admirers::why_not(*sword) == "They would go on to a brothel, and you have none that is open.");
    CHECK(admirers::why_not(*net) == "They would go on to a casino, and you have none that is open.");
    CHECK(admirers::text(*net).empty());
    game.open();
    CHECK(admirers::place(*sword) == admirers::BROTHEL);
    CHECK(admirers::text(*sword) == "5 rich guests for " + game.rose().name());
    CHECK(admirers::place(*net) == admirers::CASINO);
    CHECK(admirers::text(*net) == "4 players for Casino");
    for (const sGirl* girl : {sword.get(), net.get()}) CHECK(admirers::why_not(*girl).empty());

    // each part of the crowd likes as many styles with a weapon as with magic
    int groups[3] = {0, 0, 0};
    for (int style = 0; style < NUM_STYLES; ++style) groups[arena::liked_by(style)] += data(EStyle(style)).Magic ? 1 : -1;
    for (int balance : groups) CHECK(balance == 0);

    // the poor, for the gangs or against the suspicion
    for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) gang->m_Num = sGang::max_members();
    g_Game->player().suspicion(-100);
    CHECK(admirers::why_not(*fire) == "You have no gang with room for the poor, and the guard suspects you of nothing.");
    g_Game->player().suspicion(10);
    CHECK(admirers::why_not(*fire).empty());
    CHECK(admirers::brings(*fire) == admirers::GOLD / admirers::POOR_PART);
}

TEST_CASE("Arena admirers: the evening after the fight") {
    sStarGame game;
    using namespace gladiators;
    game.open();
    auto sword = fighter(*game.arena, "Runa", SWORD, league::GOLD, 80);
    auto net = fighter(*game.arena, "Nell", NET, league::SILVER, 60);
    const double before = strength(*sword).total();

    SUBCASE("nobody goes if the player does not want it") {
        game.meets(admirers::NOBODY);
        admirers::week();
        g_Game->advance_date();
        CHECK_FALSE(admirers::tired(*sword));
        CHECK(admirers::guests(game.rose(), true) == 0);
        CHECK(game.arena->m_Given.Fans == 0);
    }
    SUBCASE("all of them") {
        admirers::week();
        CHECK(game.arena->m_Given.Fans == 4 + 4);
        CHECK(says(game.arena->m_Events, "Runa Hale: 4 rich guests for " + game.rose().name() + "."));
        CHECK(says(game.arena->m_Events, "Nell Hale: 4 players for Casino."));
        CHECK_FALSE(admirers::tired(*sword));                           // the fight of this week is over
        g_Game->advance_date();
        CHECK(admirers::tired(*sword));
        CHECK(strength(*sword).total() == doctest::Approx(before - admirers::TIRED));
        CHECK(strength(*sword).text().find("- 4 admirers") != std::string::npos);
        // they come at night, and only once
        CHECK(admirers::guests(game.rose(), false) == 0);
        CHECK(admirers::guests(game.rose(), true) == 4);
        CHECK(admirers::guests(*game.casino, true) == 4);
        CHECK(admirers::guests(*game.arena, true) == 0);
        CHECK(game.rose().m_Given.Fans == 4);
        CHECK(links::last_week(game.rose()).find("4 rich admirers of your fighters came last week.") != std::string::npos);
        CHECK(links::last_week(*game.casino).find("4 admirers of your fighters came to play last week.") != std::string::npos);
        CHECK(links::last_week(*game.arena).find("8 admirers come to your other buildings this week.") != std::string::npos);
        g_Game->advance_date();
        CHECK_FALSE(admirers::tired(*sword));
        CHECK(admirers::guests(game.rose(), true) == 0);
    }
    SUBCASE("all but the strongest") {
        game.meets(admirers::ALL_BUT_BEST);
        admirers::week();
        CHECK(sword->m_Gladiator.MetWeek < 0);
        CHECK(net->m_Gladiator.MetWeek == week_now());
    }
    SUBCASE("who has not fought or is wounded stays at home") {
        sword->m_Gladiator.Kit.WornWeek = week_now() - 1;
        net->m_Gladiator.HealedWeek = week_now() + 2;
        CHECK(admirers::why_not(*net) == "She is wounded.");
        admirers::week();
        CHECK(sword->m_Gladiator.MetWeek < 0);
        CHECK(net->m_Gladiator.MetWeek < 0);
    }
    SUBCASE("who wants only to fight does not go") {
        rewrite(*sword, [](tinyxml2::XMLElement& node) { node.SetAttribute("OnlyFights", true); });
        CHECK(admirers::why_not(*sword) == "She wants only to fight.");
        admirers::week();
        CHECK(sword->m_Gladiator.MetWeek < 0);
    }
    SUBCASE("the customers are there") {
        admirers::week();
        g_Game->advance_date();
        auto count = [&](cBuilding& building) {
            g_Dice.seed(5);
            g_Game->customers().GenerateCustomers(building, true);
            return g_Game->customers().GetNumCustomers();
        };
        const int brothel = count(game.rose()), casino = count(*game.casino);
        sword->m_Gladiator.MetWeek = net->m_Gladiator.MetWeek = -1;
        CHECK(brothel - count(game.rose()) == 4);
        CHECK(casino - count(*game.casino) == 4);
    }
}

TEST_CASE("Arena admirers: the poor") {
    sStarGame game;
    auto fire = fighter(*game.arena, "Bria", gladiators::FIRE, league::GOLD);
    auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    if (gangs.empty()) g_Game->gang_manager().AddGang(std::make_unique<sGang>());
    for (auto& gang : gangs) gang->m_Num = sGang::max_members();
    gangs.front()->m_Num = sGang::max_members() - 1;
    g_Game->player().suspicion(-100);
    g_Game->player().suspicion(10);
    const int before = men();
    admirers::week();
    CHECK(men() == before + 1);                                         // the gang has room for one more only
    CHECK(g_Game->player().suspicion() == 10 - admirers::CALM);
    CHECK(game.arena->m_Given.Men == 1);
    CHECK(game.arena->m_Given.Fans == 0);
    CHECK(says(game.arena->m_Events, "the poor will tell the guard nothing, and 1 man has joined"));
    CHECK(links::last_week(*game.arena).find("1 poor man joined your gangs.") != std::string::npos);
    g_Game->advance_date();
    fire->m_Gladiator.Kit.WornWeek = week_now();
    admirers::week();
    CHECK(men() == before + 1);
    CHECK(g_Game->player().suspicion() == 10 - 2 * admirers::CALM);
}

TEST_CASE("Arena admirers: a daughter of the player never brings guests to a brothel") {
    sStarGame game;
    game.open();
    auto girl = fighter(*game.arena, "Alma", gladiators::SWORD, league::GOLD);
    girl->gain_trait(traits::YOUR_DAUGHTER);
    CHECK(admirers::place(*girl) == admirers::FAMILY);
    const int before = g_Game->factions().tenths(factions::EFaction::NOBILITY);
    admirers::week();
    CHECK(g_Game->factions().tenths(factions::EFaction::NOBILITY) == before + admirers::GOLD / admirers::NOBLE_PART);
    CHECK(says(game.arena->m_Events, "Alma Hale: nobles, who speak well of your family."));
    CHECK(girl->m_Gladiator.Guests == 0);
    CHECK(game.arena->m_Given.Fans == 0);
    g_Game->advance_date();
    CHECK(admirers::guests(game.rose(), true) == 0);
}

TEST_CASE("Arena admirers: nobody who is invited meets them before the big tournament") {
    sStarGame game;
    game.open();
    auto girl = fighter(*game.arena, "Runa", gladiators::SWORD, league::GOLD, 95);
    girl->m_Gladiator.Experience = 95;
    bool invited = false;
    for (int week = 0; week < league::SEASON_WEEKS && !invited; ++week) {
        // she is the first of the gold league before the last round
        if (the_league().round() == league::ROUNDS) rewrite(*girl, [](tinyxml2::XMLElement& node) { node.SetAttribute("Points", 40); });
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->m_Gladiator.HealedWeek = 0;
        g_Game->NextWeek();
        invited = the_league().invited() && the_league().in_cup(*girl);
        if (invited) CHECK(girl->m_Gladiator.MetWeek < week_now() - 1);
    }
    REQUIRE(invited);
    CHECK(girl->m_Gladiator.MetWeek >= 0);                              // but she did before
    CHECK(admirers::why_not(*girl) == "She prepares for the big tournament.");
}

TEST_CASE("Arena admirers: what is saved") {
    sStarGame game;
    game.open();
    auto girl = fighter(*game.arena, "Runa", gladiators::SWORD, league::GOLD);
    game.meets(admirers::ALL_BUT_BEST);
    game.arena->m_Given.Fans = 8;
    game.arena->m_Given.Men = 2;
    girl->m_Gladiator.MetWeek = 7;
    girl->m_Gladiator.Guests = 4;

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertEndChild(el);
    game.arena->save_xml(*el);
    auto& other = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Another", BuildingType::ARENA});
    CHECK(arena::of(other)->Admirers == admirers::NOBODY);              // as in an older save
    other.load_xml(*el);
    CHECK(arena::of(other)->Admirers == admirers::ALL_BUT_BEST);
    CHECK(other.m_Given.Fans == 8);
    CHECK(other.m_Given.Men == 2);

    auto* her = doc.NewElement("Girl");
    el->InsertEndChild(her);
    girl->m_Gladiator.save(*her);
    sGladiator loaded;
    loaded.load(*her);
    CHECK(loaded.MetWeek == 7);
    CHECK(loaded.Guests == 4);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena admirers: the setup of the arena") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(29);
        g_Dice.seed(29);
        g_Game->gold().misc_credit(500000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        auto& casino = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Dice", BuildingType::CASINO});
        hire(casino, "Dora", JOB_DEALER);
        auto setup = std::make_shared<cScreenBuildingSetup>();
        ui.open(setup, arena);
        test_game::cPageProbe page(setup->page());
        CHECK(admirers::question(arena).find("None of your fighters here is in these leagues yet.") != std::string::npos);
        auto runa = fighter(arena, "Wilhelmina", gladiators::IRONCLAD, league::GOLD, 80);
        fighter(arena, "Hippolyta", gladiators::FIRE, league::SILVER, 70);
        fighter(arena, "Clementina", gladiators::NET, league::SILVER, 60);
        fighter(arena, "Philomena", gladiators::SWORD, league::SILVER, 60);
        for (const char* name : {"Ada", "Bela", "Cora", "Dana", "Edda", "Fina"}) fighter(arena, name, gladiators::WARD, league::SILVER, 50);
        CHECK(admirers::question(arena).find("\nAnd 2 more.") != std::string::npos);
        setup->init(false);
        CHECK(page.text("#card-admirers .about").find("And 2 more.") != std::string::npos);
        ui.save("admirers_question");
        page.click("#admirers-" + std::to_string(admirers::ALL));
        CHECK(arena::of(arena)->Admirers == admirers::ALL);
        CHECK(page.has_class("#admirers-" + std::to_string(admirers::ALL), "on"));
        CHECK_FALSE(page.has_class("#admirers-" + std::to_string(admirers::NOBODY), "on"));
        ui.save("admirers_all");
        CHECK(test_game::sheet(*runa, "Admirers") == "8");
        page.click("#admirers-" + std::to_string(admirers::ALL_BUT_BEST));
        CHECK(arena::of(arena)->Admirers == admirers::ALL_BUT_BEST);
        ui.save("admirers_not_best");
        window_manager().SetActiveBuilding(&casino);
        ui.screen->init(false);
        CHECK(!page.shown("#card-admirers"));
    }
}
