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

// Stage 3b of the rebuild: the factions of the town (the guard, the city hall, the nobility and the church), and
// what the guard and the city hall do with their standing.

#include <memory>
#include <sstream>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Factions.h"
#include "Law.h"
#include "Establishment.h"
#include "SaveFormat.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "gang_missions.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"

extern cRng g_Dice;

using factions::EFaction;
using factions::ETier;

namespace {
    factions::cFactions& town() { return g_Game->factions(); }

    /// Sets the standing of a faction to exactly this many points, as if the player's deeds had brought it there.
    void set_standing(EFaction faction, int points) {
        town().change_tenths(faction, points * 10 - town().tenths(faction), "test");
    }

    void set_gold(long amount) {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit(amount);
    }

    bool has_message(const std::string& text) {
        const cEvents& events = town().GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }
}

TEST_CASE("stage 3b: five tiers from -100 to 100") {
    CHECK(factions::tier_of(-100) == ETier::ENEMY);
    CHECK(factions::tier_of(-60) == ETier::ENEMY);
    CHECK(factions::tier_of(-59) == ETier::HOSTILE);
    CHECK(factions::tier_of(-20) == ETier::HOSTILE);
    CHECK(factions::tier_of(-19) == ETier::NEUTRAL);
    CHECK(factions::tier_of(19) == ETier::NEUTRAL);
    CHECK(factions::tier_of(20) == ETier::FAVOURABLE);
    CHECK(factions::tier_of(59) == ETier::FAVOURABLE);
    CHECK(factions::tier_of(60) == ETier::ALLY);
    CHECK(factions::standing_text(25) == "Favourable +25");
    CHECK(factions::standing_text(-61) == "Enemy -61");
    CHECK(factions::standing_text(0) == "Neutral 0");
    CHECK(factions::to_points(14) == 1);
    CHECK(factions::to_points(15) == 2);
    CHECK(factions::to_points(-15) == -2);
}

TEST_CASE("stage 3b: the standing the week began with fades by 5% a week; steady deeds settle") {
    CHECK(factions::drift_tenths(0) == 0);
    CHECK(factions::drift_tenths(600) == -30);
    CHECK(factions::drift_tenths(-300) == 15);
    CHECK(factions::drift_tenths(599) == -29);
    // a small standing fades too
    CHECK(factions::drift_tenths(5) == -1);

    factions::cFactions f;
    f.reset(0);
    // a single deed of -30 fades by half in about a quarter of a year
    f.change(EFaction::GUARD, -30, "a deed");
    f.week_end();
    CHECK(f.standing(EFaction::GUARD) == -30);   // what happened this week counts in full
    int weeks = 0;
    while (f.standing(EFaction::GUARD) < -15 && weeks < 50) { f.week_end(); ++weeks; }
    CHECK(weeks >= 12);
    CHECK(weeks <= 15);

    // three points a week settle at 60: an ally, and no more
    f.reset(0);
    for (int week = 0; week < 200; ++week) {
        f.change(EFaction::CITY_HALL, 3, "bribes");
        f.week_end();
    }
    CHECK(f.standing(EFaction::CITY_HALL) == 60);
    CHECK(f.tier(EFaction::CITY_HALL) == ETier::ALLY);
    // four points (the most a bribe buys) settle at 80
    f.reset(0);
    for (int week = 0; week < 200; ++week) {
        f.change(EFaction::GUARD, 4, "bribes");
        f.week_end();
    }
    CHECK(f.standing(EFaction::GUARD) == 80);
}

TEST_CASE("stage 3b: a standing keeps within -100 and 100 and remembers why it moved") {
    factions::cFactions f;
    f.reset(0);
    CHECK(f.change(EFaction::GUARD, 150, "a lot") == 100);
    CHECK(f.change(EFaction::GUARD, 10, "more") == 0);
    CHECK(f.standing(EFaction::GUARD) == 100);
    f.reset(0);
    f.change(EFaction::GUARD, -5, "slaves without papers");
    f.change(EFaction::GUARD, -5, "slaves without papers");
    f.change(EFaction::GUARD, 3, "bribes to the captain");
    f.change_tenths(EFaction::GUARD, -3, "crimes in town");   // a third of a point: too small to list
    auto why = f.reasons(EFaction::GUARD, 3);
    REQUIRE(why.size() == 2);
    CHECK(why[0] == std::make_pair(std::string("slaves without papers"), -10));
    CHECK(why[1] == std::make_pair(std::string("bribes to the captain"), 3));
    const std::string text = f.explain(EFaction::GUARD);
    CHECK(text.find("The guard is neutral to you: -7 of 100.") == 0);
    CHECK(text.find("slaves without papers -10") != std::string::npos);
    CHECK(text.find("Raids come") != std::string::npos);

    // the reasons of the last four weeks
    for (int week = 0; week < 3; ++week) f.week_end();
    CHECK(f.reasons(EFaction::GUARD, 3).size() == 2);
    f.week_end();
    CHECK(f.reasons(EFaction::GUARD, 3).empty());
}

TEST_CASE("stage 3b: the town report says what moved a faction and when it changes its tier") {
    factions::cFactions f;
    f.reset(0);
    f.change(EFaction::GUARD, 25, "bribes to the captain");
    f.change(EFaction::CITY_HALL, -2, "the court's sentence");
    f.week_end();
    const cEvents& events = f.GetEvents();
    REQUIRE(events.GetNumEvents() == 2);
    bool guard = false, city_hall = false;
    for (int i = 0; i < events.GetNumEvents(); ++i) {
        const std::string& text = events.GetMessage(i).GetMessage();
        if (text.find("The guard is now favourable to you (+25). Bribes to the captain +25.") == 0) {
            guard = true;
            CHECK(events.GetMessage(i).GetEvent() == EVENT_GOODNEWS);
        }
        if (text.find("The city hall: -2, neutral (-2 this week). The court's sentence -2.") == 0) city_hall = true;
    }
    CHECK(guard);
    CHECK(city_hall);
    // a quiet week says nothing, apart from a tier the fading crosses
    f.clear_events();
    f.week_end();
    CHECK(f.GetEvents().IsEmpty());
}

TEST_CASE("stage 3b: the factions go into the save and come back") {
    factions::cFactions f;
    f.reset(40);
    CHECK(f.standing(EFaction::CHURCH) == 20);
    f.change(EFaction::GUARD, 12, "bribes to the captain");
    f.change_tenths(EFaction::NOBILITY, -7, "a scandal");
    f.week_end();
    f.change(EFaction::GUARD, -4, "crimes in town");
    f.guard_bribe(150);
    f.raid_warned(true);
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Factions");
    doc.InsertFirstChild(root);
    f.save(*root);

    factions::cFactions g;
    g.load(root, 0);
    for (auto faction : factions::ALL) {
        CHECK(g.tenths(faction) == f.tenths(faction));
        CHECK(g.trend(faction) == f.trend(faction));
    }
    CHECK(g.reasons(EFaction::GUARD, 3) == f.reasons(EFaction::GUARD, 3));
    CHECK(g.guard_bribe() == 150);
    CHECK(g.raid_warned());

    // without the element (a save before stage 3b): everyone neutral, the church at half the disposition
    factions::cFactions h;
    h.load(nullptr, -50);
    CHECK(h.standing(EFaction::GUARD) == 0);
    CHECK(h.standing(EFaction::CHURCH) == -25);
}

TEST_CASE("stage 3b: save format 7: the factions start neutral and the old bribe stays with the city hall") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="6" BribeRate="150"><Player Disposition="40"/></Root>)") ==
            tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(report.From == 6);
    CHECK(save_format::format_of(root) == save_format::CURRENT);
    CHECK(root.IntAttribute("BribeRate") == 150);
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes[0].find("150 gold a week goes to the officials of the city hall") != std::string::npos);
    CHECK(report.Notes[0].find("captain of the guard") != std::string::npos);

    factions::cFactions f;
    f.load(root.FirstChildElement("Factions"), 0);
    CHECK(f.standing(EFaction::GUARD) == 0);
    CHECK(f.standing(EFaction::CITY_HALL) == 0);
    CHECK(f.standing(EFaction::CHURCH) == 20);
    CHECK(f.guard_bribe() == 0);
}

TEST_CASE("stage 3b: a new game starts with everyone neutral") {
    test_game::sHeadlessGame game;
    for (auto faction : factions::ALL) CHECK(town().standing(faction) == 0);
    CHECK(town().guard_bribe() == 0);
}

TEST_CASE("stage 3b: the bribes win the guard and the city hall over; the captain's bribe is paid apart") {
    test_game::sHeadlessGame game;
    set_gold(10000);
    town().guard_bribe(150);
    g_Game->SetBribeRate(500);
    g_Game->NextWeek();
    // 150 gold: 3 points with the guard; 500 gold: the most, 4 points with the city hall
    CHECK(town().standing(EFaction::GUARD) == 3);
    CHECK(town().standing(EFaction::CITY_HALL) == 4);
    CHECK(g_Game->gold().ival() <= 10000 - 650);
    CHECK(has_message("Bribes to the captain +3"));

    // a year of them: the guard is favourable, the city hall an ally
    for (int week = 0; week < 52; ++week) {
        set_gold(10000);
        g_Game->player().suspicion(-g_Game->player().suspicion());
        g_Game->NextWeek();
    }
    CHECK(town().tier(EFaction::GUARD) == ETier::FAVOURABLE);
    CHECK(town().tier(EFaction::CITY_HALL) == ETier::ALLY);
}

TEST_CASE("stage 3b: the guard takes the crimes in the streets personally, the rest only when it comes out") {
    test_game::sHeadlessGame game;
    set_gold(10000);
    cPlayer& player = g_Game->player();
    player.suspicion(9, "extortion");
    player.suspicion(6, "torture");
    g_Game->NextWeek();
    // a third of the 9 points of extortion; the torture behind closed doors does not count
    CHECK(town().standing(EFaction::GUARD) == -3);
    CHECK(has_message("Crimes in town -3"));
}

TEST_CASE("stage 3b: a raid that finds slaves without papers costs 5 with the guard for each") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    for (int i = 0; i < 40; ++i) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_slave();
        girl->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
        game.brothel->add_girl(girl);
    }
    std::stringstream ss;
    const int taken = law::search(ss);
    REQUIRE(taken > 0);
    CHECK(town().standing(EFaction::GUARD) == std::max(-100, -5 * taken));
}

TEST_CASE("stage 3b: the guard's standing scales the raids") {
    CHECK(factions::raid_percent(0) == 100);
    CHECK(factions::raid_percent(60) == 70);
    CHECK(factions::raid_percent(-60) == 130);
    CHECK(factions::raid_percent(100) == 50);
    // suspicion 60 without a bribe: 40%; an ally at 60 leaves 28%, an enemy at -60 makes it 52%
    CHECK(law::raid_chance(60, 0, 0, 0) == 40);
    CHECK(law::raid_chance(60, 0, 0, 60) == 28);
    CHECK(law::raid_chance(60, 0, 0, -60) == 52);
    // with the captain's 100 gold too
    CHECK(law::raid_chance(60, 100, 0, 60) == 14);
    CHECK(law::raid_chance(20, 0, 0, -100) == 0);
}

TEST_CASE("stage 3b: a guard that is your ally warns you a week before the raid") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    cPlayer& player = g_Game->player();
    bool warned = false;
    for (int week = 0; week < 40 && !warned; ++week) {
        set_standing(EFaction::GUARD, 90);
        player.suspicion(100 - player.suspicion());
        game.sink->messages.clear();
        g_Game->NextWeek();
        warned = game.sink->has_message_containing("raid you next week");
        if (!warned) {
            CHECK_FALSE(game.sink->has_message_containing("perform a bust"));
        }
    }
    REQUIRE(warned);
    CHECK(town().raid_warned());
    // the raid comes next week, for sure
    player.suspicion(100 - player.suspicion());
    game.sink->messages.clear();
    g_Game->NextWeek();
    CHECK(game.sink->has_message_containing("perform a bust"));
    CHECK_FALSE(town().raid_warned());
}

TEST_CASE("stage 3b: a guard that is your enemy arrests a gang on a criminal mission from suspicion 40") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    auto& gangs = g_Game->gang_manager();
    cPlayer& player = g_Game->player();
    bool raided = false;
    for (int week = 0; week < 60 && !raided; ++week) {
        set_standing(EFaction::GUARD, -90);
        player.suspicion(52 - player.suspicion());
        if (gangs.GetPlayerGangs().empty()) {
            while (gangs.GetNumHireableGangs() < 1) gangs.AddNewGang();
            gangs.HireGangs({0});
        }
        gangs.GetPlayerGangs().front()->m_MissionID = MISS_PETYTHEFT;
        gangs.GetPlayerGangs().front()->m_Num = 15;
        game.sink->messages.clear();
        g_Game->NextWeek();
        raided = game.sink->has_message_containing("perform a bust");
    }
    REQUIRE(raided);
    // the suspicion was 52 + this week's: below 60, the old line of arrests
    CHECK(game.sink->has_message_containing("in the act"));
}

TEST_CASE("stage 3b: the city hall sets the price of a licence and the judge's price") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    cBuilding& brothel = *game.brothel;
    brothel.add_equipment(establishment::ALL_EQUIPMENT);
    const int price = establishment::class_data(establishment::EClass::TOWNHOUSE).Licence;
    CHECK(establishment::licence_price(brothel) == price);
    set_standing(EFaction::CITY_HALL, 60);
    CHECK(establishment::licence_price(brothel) == price * 75 / 100);
    set_standing(EFaction::CITY_HALL, -60);
    CHECK(establishment::licence_price(brothel) == price * 125 / 100);
    REQUIRE(establishment::why_not_upgrade(brothel).empty());
    const long before = g_Game->gold().ival();
    REQUIRE(establishment::upgrade(brothel));
    CHECK(g_Game->gold().ival() == before - price * 125 / 100);

    // a hostile city hall does not license a noble salon
    set_standing(EFaction::CITY_HALL, -20);
    CHECK(establishment::why_not_upgrade(brothel).find("will not license a noble salon") != std::string::npos);
    set_standing(EFaction::CITY_HALL, -19);
    CHECK(establishment::why_not_upgrade(brothel).empty());

    // the judge
    set_standing(EFaction::CITY_HALL, 0);
    CHECK(law::judge_bribe_chance() == 50);
    set_standing(EFaction::CITY_HALL, 60);
    CHECK(law::judge_bribe_chance() == 80);
    set_standing(EFaction::CITY_HALL, -100);
    CHECK(law::judge_bribe_chance() == 5);
}

TEST_CASE("stage 3b: a sentence of the court costs 10 with the guard and 15 with the city hall") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    law::sentence(law::ACCEPT_SENTENCE);
    CHECK(town().standing(EFaction::GUARD) == factions::COURT_GUARD);
    CHECK(town().standing(EFaction::CITY_HALL) == factions::COURT_CITY_HALL);
    // a judge who looks away convicts nobody
    set_standing(EFaction::GUARD, 0);
    set_standing(EFaction::CITY_HALL, 100);
    for (int i = 0; i < 50; ++i) {
        set_gold(100000);
        const int hall = town().standing(EFaction::CITY_HALL);
        law::sentence(law::BRIBE_JUDGE);
        if (g_Game->gold().ival() == 100000 - law::COURT_MIN_FINE / 2) {
            CHECK(town().standing(EFaction::CITY_HALL) == hall);
        } else {
            CHECK(town().standing(EFaction::CITY_HALL) == hall + factions::COURT_CITY_HALL);
        }
        set_standing(EFaction::CITY_HALL, 100);
    }
}

TEST_CASE("stage 3b: a city hall that is your ally stops a rival setting the guard on you") {
    test_game::sHeadlessGame game;
    cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::DIVE, "brothel_3", 6000, 0, 10, 10);
    rival.m_Influence = 40;
    g_Game->rivals().declare_war(rival);   // at war, the player is no longer safe from the rivals
    REQUIRE(law::rival_influence_now() == 40);
    set_standing(EFaction::CITY_HALL, 60);
    CHECK(law::rival_influence_now() == 0);
    g_Game->player().suspicion(60 - g_Game->player().suspicion());
    CHECK(law::raid_chance_now() == 40);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the church
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("stage 3b: the church likes donations, freed slaves and your girls at church") {
    CHECK(factions::donation_points(49) == 0);
    CHECK(factions::donation_points(50) == 2);
    CHECK(factions::donation_points(200) == 5);
    CHECK(factions::donation_points(500) == 10);

    test_game::sHeadlessGame game;
    set_gold(1000);
    REQUIRE(g_Game->DonateToTemple(200) > 0);
    CHECK(town().standing(EFaction::CHURCH) == 5);
    CHECK(town().reasons(EFaction::CHURCH, 1).front().first == "donations to the temple");

    // two visits a week give a point, more do not give more
    factions::cFactions f;
    f.reset(0);
    f.church_visit();
    CHECK(f.church_visit_points() == 0);
    for (int i = 0; i < 9; ++i) f.church_visit();
    CHECK(f.church_visit_points() == 1);
    CHECK(f.church_visit_points() == 0);
}

TEST_CASE("stage 3b: what the church does") {
    CHECK(factions::sermon_percent(0) == 0);
    CHECK(factions::sermon_percent(-20) == 10);
    CHECK(factions::sermon_percent(-60) == 20);
    CHECK(factions::blessing_disease_percent(59) == 100);
    CHECK(factions::blessing_disease_percent(60) == 75);
    CHECK_FALSE(factions::church_hides_runaways(-59));
    CHECK(factions::church_hides_runaways(-60));
    CHECK(factions::church_returns_runaways(60));
}

TEST_CASE("stage 3b: a church against you preaches the middle class away from your brothels") {
    test_game::sHeadlessGame game;
    for (int i = 0; i < 8; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(girl);
        game.brothel->add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
    }
    auto customers = [&]() {
        int total = 0;
        for (unsigned seed = 1; seed <= 40; ++seed) {
            g_Dice.seed(seed);
            g_Game->customers().GenerateCustomers(*game.brothel, true);
            total += g_Game->customers().GetNumCustomers();
        }
        return total;
    };
    const int neutral = customers();
    game.brothel->m_Events.Clear();
    set_standing(EFaction::CHURCH, -80);
    const int enemy = customers();
    MESSAGE("customers in 40 nights: ", neutral, " with a neutral church, ", enemy, " with an enemy");
    CHECK(enemy < neutral);
    // only a fifth of the middle class goes, so far fewer than a fifth of all
    CHECK(enemy > neutral * 80 / 100);
    bool told = false;
    for (int i = 0; i < game.brothel->m_Events.GetNumEvents(); ++i) {
        if (game.brothel->m_Events.GetMessage(i).GetMessage().find("preach against your brothels") != std::string::npos) {
            told = true;
        }
    }
    CHECK(told);
}

TEST_CASE("stage 3b: an enemy church hides your runaways, an allied one talks them into coming back") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    auto girl = std::make_shared<sGirl>(false);
    girl->set_stat(STAT_HEALTH, 100);
    girl->m_RunAway = 100;
    g_Game->AddGirlToRunaways(girl);
    REQUIRE(g_Game->GetNumRunaways() == 1);

    set_standing(EFaction::CHURCH, -80);
    sGang gang("Test Gang");
    gang.m_Num = 15;
    for (int& skill : gang.m_Skills) skill = 100;
    for (int& stat : gang.m_Stats) stat = 100;
    cMissionRecapture recapture;
    for (int i = 0; i < 10; ++i) recapture.run(gang);
    CHECK(g_Game->GetNumRunaways() == 1);
    CHECK(g_Game->dungeon().GetNumGirls() == 0);

    bool back = false;
    for (int week = 0; week < 40 && !back; ++week) {
        set_standing(EFaction::CHURCH, 90);
        game.sink->messages.clear();
        g_Game->NextWeek();
        back = game.sink->has_message_containing("talked");
    }
    REQUIRE(back);
    CHECK(g_Game->GetNumRunaways() == 0);
    CHECK(girl->m_RunAway == 0);
}
