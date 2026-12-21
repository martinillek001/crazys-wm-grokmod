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

// Stage 3b of the rebuild: the events of the factions. At the end of a week the town may come to the player with one of
// eight events, picked by how the factions stand with him; TownEvents.lua asks him and does what he answers.

#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <vector>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScriptedUI.h"
#include "IGame.h"
#include "Establishment.h"
#include "Factions.h"
#include "Patrons.h"
#include "TownEvents.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cGirls.h"
#include "cInventory.h"
#include "cRng.h"
#include "Law.h"
#include "DungeonActions.h"
#include "cGirlTorture.h"
#include "scripting.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"

extern cRng g_Dice;

using factions::EFaction;
using factions::ETownEvent;
using test_game::cScriptedUI;
using test_game::sScopedUI;

namespace {
    factions::cFactions& town() { return g_Game->factions(); }
    factions::cTownEvents& events() { return g_Game->town_events(); }
    int standing(EFaction faction) { return town().standing(faction); }
    void set_standing(EFaction faction, int points) {
        town().change_tenths(faction, points * 10 - town().tenths(faction), "test");
    }
    void neutral() {
        for (EFaction faction : factions::ALL) set_standing(faction, 0);
        town().guard_bribe(0);
    }
    long gold() { return g_Game->gold().ival(); }
    void set_gold(long amount) {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit(amount);
    }
    int suspicion() { return g_Game->player().suspicion(); }

    /// A girl of the brothel with every stat and skill at `value`.
    sGirl& girl(cBuilding& brothel, int value) {
        auto g = std::make_shared<sGirl>(false);
        g->SetName("Town", "", "Girl");
        for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY,
                           STAT_CONSTITUTION, STAT_STRENGTH, STAT_FAME, STAT_REFINEMENT}) {
            g->set_stat(stat, value);
        }
        for (SKILLS skill : SkillsRange) g->set_skill_direct(skill, value);
        g->set_stat(STAT_HEALTH, 100);
        g->set_stat(STAT_HAPPINESS, 80);
        g->set_stat(STAT_TIREDNESS, 0);
        sGirl& ref = *g;
        brothel.add_girl(g);
        ref.m_DayJob = ref.m_NightJob = JOB_RESTING;
        return ref;
    }

    /// A slave of the brothel who weeps every night.
    sGirl& unhappy_slave(cBuilding& brothel) {
        sGirl& g = girl(brothel, 40);
        g.set_slave();
        g.set_stat(STAT_HAPPINESS, 10);
        return g;
    }

    /// Starts the event and answers it with the choices given.
    cScriptedUI run(ETownEvent event, std::deque<int> choices) {
        cScriptedUI ui(std::move(choices));
        {
            sScopedUI scoped(ui);
            REQUIRE(events().start(event));
            ui.answer_all();
        }
        return ui;
    }
}

TEST_CASE("town events: each event comes only with the standing it is written for") {
    test_game::sHeadlessGame game;
    neutral();
    // a neutral town without a bribe: the bridge and the guest
    CHECK_FALSE(events().fits(ETownEvent::CAPTAIN));
    CHECK_FALSE(events().fits(ETownEvent::STREET));
    CHECK(events().fits(ETownEvent::BRIDGE));
    CHECK_FALSE(events().fits(ETownEvent::TAXES));
    CHECK_FALSE(events().fits(ETownEvent::BALL));
    CHECK(events().fits(ETownEvent::GUEST));
    CHECK_FALSE(events().fits(ETownEvent::PREACHER));
    CHECK_FALSE(events().fits(ETownEvent::PRIEST));

    // the captain only with a bribe, and not when the guard is hostile; then the patrol closes the street
    town().guard_bribe(100);
    CHECK(events().fits(ETownEvent::CAPTAIN));
    set_standing(EFaction::GUARD, factions::HOSTILE_FROM);
    CHECK_FALSE(events().fits(ETownEvent::CAPTAIN));
    CHECK(events().fits(ETownEvent::STREET));

    // a hostile city hall sends the tax collector instead of the councillor
    set_standing(EFaction::CITY_HALL, factions::HOSTILE_FROM);
    CHECK_FALSE(events().fits(ETownEvent::BRIDGE));
    CHECK(events().fits(ETownEvent::TAXES));

    // a favourable nobility invites a girl to the ball, and no longer complains of the guests
    set_standing(EFaction::NOBILITY, factions::FAVOURABLE_FROM);
    CHECK_FALSE(events().fits(ETownEvent::BALL));      // nobody to invite yet
    sGirl& belle = girl(*game.brothel, 80);
    CHECK(events().fits(ETownEvent::BALL));
    CHECK_FALSE(events().fits(ETownEvent::GUEST));

    // the church: the preacher when it is hostile, the priest when it is not and a slave is unhappy
    CHECK_FALSE(events().fits(ETownEvent::PRIEST));
    belle.set_slave();
    belle.set_stat(STAT_HAPPINESS, factions::PRIEST_UNHAPPY);
    CHECK_FALSE(events().fits(ETownEvent::PRIEST));
    belle.set_stat(STAT_HAPPINESS, factions::PRIEST_UNHAPPY - 1);
    CHECK(events().fits(ETownEvent::PRIEST));
    set_standing(EFaction::CHURCH, factions::HOSTILE_FROM);
    CHECK_FALSE(events().fits(ETownEvent::PRIEST));
    CHECK(events().fits(ETownEvent::PREACHER));
    CHECK_FALSE(events().start(ETownEvent::PRIEST));
}

TEST_CASE("town events: about one week in three, never within three weeks of the last, the same not within 26") {
    test_game::sHeadlessGame game;
    events().enabled(true);
    neutral();
    set_gold(0);
    int started = 0;
    const int weeks = 400;
    for (int i = 0; i < weeks; ++i) {
        neutral();
        events().reset();
        events().enabled(true);
        events().week_end();
        if (events().pending() != ETownEvent::NONE) ++started;
        scripting::answer_headless_dialogs();
    }
    MESSAGE("events in ", weeks, " weeks: ", started);
    CHECK(started > weeks * factions::TOWN_EVENT_CHANCE / 100 - 40);
    CHECK(started < weeks * factions::TOWN_EVENT_CHANCE / 100 + 40);

    // turned off (the tests of other things), none
    events().enabled(false);
    for (int i = 0; i < 100; ++i) {
        events().last_week(-1000);
        events().week_end();
        CHECK(events().pending() == ETownEvent::NONE);
    }
    events().enabled(true);
    CHECK(factions::cTownEvents{}.enabled());

    // the pause
    events().last_week((int)g_Game->get_weeks_played() - factions::TOWN_EVENT_PAUSE + 1);
    for (int i = 0; i < 100; ++i) {
        events().week_end();
        CHECK(events().pending() == ETownEvent::NONE);
    }

    // the bridge and the guest fit: after the bridge comes the guest, and then nothing until half a year is over
    for (int i = 0; i < 10; ++i) {
        neutral();
        events().reset();
        events().enabled(true);
        run(ETownEvent::BRIDGE, {0});       // no gold: "Give nothing"
        REQUIRE(events().last() == ETownEvent::BRIDGE);
        REQUIRE(events().week_of(ETownEvent::BRIDGE) == (int)g_Game->get_weeks_played());
        for (int tries = 0; tries < 200 && events().pending() != ETownEvent::GUEST; ++tries) {
            events().last_week(-1000);
            events().week_end();
            CHECK(events().pending() != ETownEvent::BRIDGE);
        }
        CHECK(events().pending() == ETownEvent::GUEST);
        scripting::answer_headless_dialogs();
        neutral();
        for (int tries = 0; tries < 100; ++tries) {
            events().last_week(-1000);
            events().week_end();
            CHECK(events().pending() == ETownEvent::NONE);
        }
    }
}

TEST_CASE("town events: no event in a week when a patron asks something of the player") {
    test_game::sHeadlessGame game;
    neutral();
    game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    sGirl& g = girl(*game.brothel, 90);
    g.set_stat(STAT_OBEDIENCE, 100);
    events().enabled(true);
    g_Game->patrons().offer(g, 0);
    REQUIRE(g_Game->patrons().pending().Kind == patrons::EPending::OFFER);
    for (int i = 0; i < 100; ++i) {
        events().last_week(-1000);
        events().week_end();
        CHECK(events().pending() == ETownEvent::NONE);
    }
    scripting::answer_headless_dialogs();
}

TEST_CASE("town events: the captain wants 50 more, up to the bribe that still buys his favour") {
    test_game::sHeadlessGame game;
    neutral();
    town().guard_bribe(100);
    auto ui = run(ETownEvent::CAPTAIN, {0});
    CHECK(ui.said("50 gold more each week"));
    CHECK(town().guard_bribe() == 150);
    CHECK(standing(EFaction::GUARD) == 5);

    neutral();
    town().guard_bribe(180);
    ui = run(ETownEvent::CAPTAIN, {1});
    CHECK(ui.said("20 gold more each week"));
    CHECK(town().guard_bribe() == 180);
    CHECK(standing(EFaction::GUARD) == -5);

    // from 200 on, a bribe buys no more of his favour, and he asks no more
    neutral();
    town().guard_bribe(factions::BRIBE_PER_POINT * factions::BRIBE_MAX_POINTS);
    CHECK_FALSE(events().fits(ETownEvent::CAPTAIN));
}

TEST_CASE("town events: a hostile guard closes the street, unless the sergeant is paid") {
    test_game::sHeadlessGame game;
    neutral();
    set_standing(EFaction::GUARD, -30);
    set_gold(1000);
    auto ui = run(ETownEvent::STREET, {0});
    // no income last week: the smallest bribe
    CHECK(events().gold() == factions::STREET_MIN_BRIBE);
    CHECK(ui.said("Test Brothel"));
    CHECK(gold() == 1000 - factions::STREET_MIN_BRIBE);
    CHECK(standing(EFaction::GUARD) == -28);
    CHECK(events().kept_away(*game.brothel) == 0);

    // without the gold, or when he says no, the street stays closed next week
    set_gold(50);
    ui = run(ETownEvent::STREET, {0});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 1);
    CHECK(gold() == 50);
    CHECK(events().kept_away(*game.brothel) == 30);
    CHECK(events().kept_away_reason() == "The guard has closed the street to Test Brothel");

    // the guests stay away for one week
    for (int i = 0; i < 6; ++i) {
        auto g = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(g);
        game.brothel->add_girl(g);
        g->m_DayJob = g->m_NightJob = JOB_WHOREBROTHEL;
    }
    game.brothel->m_Events.Clear();
    g_Game->NextWeek();
    bool told = false;
    for (int i = 0; i < game.brothel->m_Events.GetNumEvents(); ++i) {
        const std::string text = game.brothel->m_Events.GetMessage(i).GetMessage();
        if (text.find("The guard has closed the street to Test Brothel:") != std::string::npos) told = true;
    }
    CHECK(told);
    CHECK(events().kept_away(*game.brothel) == 0);
}

TEST_CASE("town events: a gift for the bridge") {
    test_game::sHeadlessGame game;
    for (int choice : {0, 1, 2}) {
        neutral();
        set_gold(1000);
        run(ETownEvent::BRIDGE, {choice});
        CAPTURE(choice);
        const int paid[] = {500, 200, 0};
        const int points[] = {12, 5, -2};
        CHECK(gold() == 1000 - paid[choice]);
        CHECK(standing(EFaction::CITY_HALL) == points[choice]);
    }
    // only the gifts he can afford
    neutral();
    set_gold(300);
    auto ui = run(ETownEvent::BRIDGE, {0});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 2);
    CHECK(gold() == 100);
    CHECK(standing(EFaction::CITY_HALL) == 5);
}

TEST_CASE("town events: the tax collector, paid or bribed") {
    test_game::sHeadlessGame game;
    neutral();
    set_standing(EFaction::CITY_HALL, -30);
    set_gold(1000);
    run(ETownEvent::TAXES, {0});
    CHECK(events().gold() == factions::TAX_MIN_FINE);
    CHECK(events().chance() == 35);
    CHECK(gold() == 1000 - factions::TAX_MIN_FINE);
    CHECK(standing(EFaction::CITY_HALL) == -30);

    // the bribe is a quarter of the fine; if he reports it, the fine is still owed
    bool taken = false, reported = false;
    for (unsigned seed = 1; seed <= 200 && !(taken && reported); ++seed) {
        set_standing(EFaction::CITY_HALL, -30);
        g_Game->player().suspicion(-suspicion());
        set_gold(1000);
        g_Dice.seed(seed);
        run(ETownEvent::TAXES, {1});
        if (gold() == 1000 - 80) {
            taken = true;
            CHECK(standing(EFaction::CITY_HALL) == -30);
            CHECK(suspicion() == 0);
        } else {
            reported = true;
            CHECK(gold() == 1000 - 80 - factions::TAX_MIN_FINE);
            CHECK(standing(EFaction::CITY_HALL) == -35);
            CHECK(suspicion() == 10);
        }
    }
    CHECK(taken);
    CHECK(reported);

    // he cannot pay it all: the collector takes what there is, and the council hears of it
    set_standing(EFaction::CITY_HALL, -30);
    set_gold(50);
    auto ui = run(ETownEvent::TAXES, {0});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 1);         // not even the bribe
    CHECK(gold() == 0);
    CHECK(standing(EFaction::CITY_HALL) == -35);
}

TEST_CASE("town events: the ball at court") {
    test_game::sHeadlessGame game;
    const sInventoryItem* gown = g_Game->inventory_manager().GetItem(factions::BALL_GOWN);
    REQUIRE(gown);
    neutral();
    set_standing(EFaction::NOBILITY, 30);
    sGirl& belle = girl(*game.brothel, 90);
    set_gold(5000);
    run(ETownEvent::BALL, {0});
    CHECK(events().gold() == gown->m_Cost);
    CHECK(gold() == 5000 - gown->m_Cost);
    CHECK(belle.has_item(factions::BALL_GOWN));
    CHECK(standing(EFaction::NOBILITY) == 35);
    CHECK(belle.fame() == 93);
    CHECK(belle.tiredness() == 10);

    // with her gown, the ball costs nothing
    set_standing(EFaction::NOBILITY, 30);
    auto ui = run(ETownEvent::BALL, {0});
    CHECK(events().gold() == 0);
    CHECK(gold() == 5000 - gown->m_Cost);
    CHECK(standing(EFaction::NOBILITY) == 35);

    // declined
    set_standing(EFaction::NOBILITY, 30);
    run(ETownEvent::BALL, {1});
    CHECK(standing(EFaction::NOBILITY) == 30);

    // a girl who does not know how to behave at court; without the gold for her gown, she cannot go
    test_game::sHeadlessGame other;
    neutral();
    set_standing(EFaction::NOBILITY, 30);
    sGirl& clumsy = girl(*other.brothel, 10);
    CHECK(factions::ball_outcome(clumsy) == 0);
    set_gold(10);
    ui = run(ETownEvent::BALL, {0});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 1);
    CHECK(standing(EFaction::NOBILITY) == 30);
    CHECK(gold() == 10);
    set_gold(5000);
    ui = run(ETownEvent::BALL, {0});
    CHECK(ui.said("does not know how to behave at court"));
    CHECK(standing(EFaction::NOBILITY) == 25);
}

TEST_CASE("town events: a lord complains of a rough guildmaster") {
    test_game::sHeadlessGame game;
    neutral();
    run(ETownEvent::GUEST, {0});
    CHECK(standing(EFaction::NOBILITY) == 3);
    CHECK(standing(EFaction::CITY_HALL) == -3);
    neutral();
    run(ETownEvent::GUEST, {1});
    CHECK(standing(EFaction::NOBILITY) == -5);
    CHECK(standing(EFaction::CITY_HALL) == 0);
}

TEST_CASE("town events: a preacher in front of the brothel") {
    test_game::sHeadlessGame game;
    // no gold and no gang: he preaches, and some guests stay away next week
    neutral();
    set_standing(EFaction::CHURCH, -30);
    set_gold(0);
    auto ui = run(ETownEvent::PREACHER, {0});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 1);
    CHECK(events().kept_away(*game.brothel) == 20);
    CHECK(standing(EFaction::CHURCH) == -30);

    // a gift to the temple
    set_gold(1000);
    run(ETownEvent::PREACHER, {0});
    CHECK(gold() == 800);
    CHECK(standing(EFaction::CHURCH) == -25);

    // a gang chases him away: the church, the suspicion, and the guard takes it as a crime in the streets
    REQUIRE(factions::street_crime("attacking a preacher"));
    auto gang = std::make_unique<sGang>("The Red Fist");
    gang->m_Num = 10;
    g_Game->gang_manager().AddGang(std::move(gang));
    set_standing(EFaction::CHURCH, -30);
    g_Game->player().suspicion(-suspicion());
    ui = run(ETownEvent::PREACHER, {1});
    REQUIRE(ui.offered.size() == 1);
    CHECK(ui.offered[0].size() == 3);
    CHECK(standing(EFaction::CHURCH) == -40);
    CHECK(suspicion() == 10);
    CHECK(gold() == 800);
}

TEST_CASE("town events: a priest asks the player to set an unhappy slave free") {
    test_game::sHeadlessGame game;
    neutral();
    sGirl& slave = unhappy_slave(*game.brothel);
    auto ui = run(ETownEvent::PRIEST, {0});
    CHECK(ui.said("Town Girl"));
    CHECK_FALSE(slave.is_slave());
    CHECK(standing(EFaction::CHURCH) == 5 + factions::FREEING_CHURCH);

    neutral();
    sGirl& other = unhappy_slave(*game.brothel);
    run(ETownEvent::PRIEST, {1});
    CHECK(other.is_slave());
    CHECK(standing(EFaction::CHURCH) == -3);
}

TEST_CASE("town events: the last event and the guests kept away are saved") {
    test_game::sHeadlessGame game;
    neutral();
    set_standing(EFaction::GUARD, -30);
    set_gold(0);
    run(ETownEvent::STREET, {0});
    REQUIRE(events().kept_away(*game.brothel) == 30);
    const int week = events().last_week();

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("TownEvents");
    doc.InsertFirstChild(el);
    events().save(*el);

    factions::cTownEvents loaded;
    loaded.load(el);
    CHECK(loaded.last() == ETownEvent::STREET);
    CHECK(loaded.week_of(ETownEvent::STREET) == week);
    CHECK(loaded.week_of(ETownEvent::BRIDGE) == -1000);
    CHECK(loaded.last_week() == week);
    CHECK(loaded.kept_away(*game.brothel) == 30);
    CHECK(loaded.kept_away_reason() == "The guard has closed the street to Test Brothel");

    // an older save has none
    factions::cTownEvents old;
    old.load(nullptr);
    CHECK(old.last() == ETownEvent::NONE);
    CHECK(old.kept_away(*game.brothel) == 0);
}

TEST_CASE("town events: the quests and missions without content are gone") {
    test_game::sHeadlessGame game;
    for (const char* name : {"Mission.lua", "Quests.lua"}) {
        std::FILE* file = std::fopen((std::string("Resources/Scripts/") + name).c_str(), "r");
        CHECK(file == nullptr);
        if (file) std::fclose(file);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The measurement of stage 3b (step 6 of the study): the players of the study, a year each, with the events on.

namespace {
    enum class EPlayer { IDLE, GOOD, CRUEL, CAPTAIN, CAPTAIN_PAYS, CAPTAIN_FULL };
    constexpr int PLAYERS = 6;
    const char* const PLAYER_NAMES[PLAYERS] = {
            "a) idle: nothing for the factions, the passive answer to every event",
            "b) good: 200 a week to the temple, no torture, the first answer to every event",
            "c) cruel: a kidnapped girl every 2 weeks, 2 tortures a week, illegal enslavement, passive answers",
            "d) 150 a week to the captain, passive answers (he refuses the captain's share)",
            "e) 150 a week to the captain, the first answer to every event (he pays the share)",
            "f) 200 a week to the captain, passive answers",
    };

    /// The answer of a player who does nothing for the factions: the option that costs nothing.
    int passive_choice(const std::vector<std::string>& options) {
        static const char* const PASSIVE[] = {"The price stays", "Let them keep it closed", "Give nothing", "Pay the",
                                              "Decline politely", "Do nothing", "Let him preach",
                                              "Send the priest away"};
        for (int i = 0; i < (int)options.size(); ++i) {
            for (const char* key : PASSIVE) {
                if (options[i].find(key) != std::string::npos) return i;
            }
        }
        return 0;
    }

    struct sFactionYear {
        int Standing[factions::COUNT][3] = {};     ///< in weeks 13, 26 and 52
        int WeeksHostile[factions::COUNT] = {};     ///< hostile or worse
        int WeeksFavourable[factions::COUNT] = {};  ///< favourable or better
        std::map<std::string, int> Events;
        int Raids = 0;
        int Bribe = 0;                              ///< the captain's bribe at the end
    };

    sFactionYear faction_year(EPlayer kind, unsigned seed) {
        test_game::sHeadlessGame game;
        events().enabled(true);
        g_Dice.seed(seed);
        cBuilding& brothel = *game.brothel;
        brothel.m_NumRooms = 80;
        for (int i = 0; i < 8; ++i) {
            auto g = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
            g->set_slave();
            brothel.add_girl(g);
            g->m_DayJob = g->m_NightJob = JOB_WHOREBROTHEL;
        }
        auto torturer = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 25);
        torturer->set_slave();
        brothel.add_girl(torturer);
        g_Game->gold().misc_credit(500000);
        if (kind == EPlayer::CAPTAIN || kind == EPlayer::CAPTAIN_PAYS) town().guard_bribe(150);
        if (kind == EPlayer::CAPTAIN_FULL) town().guard_bribe(200);
        const bool passive = kind != EPlayer::GOOD && kind != EPlayer::CAPTAIN_PAYS;
        cScriptedUI ui(passive ? std::function<int(const std::vector<std::string>&)>(passive_choice)
                               : [](const std::vector<std::string>&) { return 0; });
        sScopedUI scoped(ui);
        auto& dungeon = g_Game->dungeon();

        sFactionYear year;
        for (int week = 0; week < 52; ++week) {
            if (kind == EPlayer::GOOD) g_Game->DonateToTemple(200);
            if (kind == EPlayer::CRUEL) {
                if (week % 2 == 0) {
                    auto g = g_Game->girl_pool().CreateRandomGirl(SpawnReason::KIDNAPPED, 20);
                    law::kidnapped(*g);
                    dungeon.AddGirl(g, DUNGEON_GIRLKIDNAPPED);
                }
                std::vector<sGirl*> prisoners;
                for (auto& prisoner : dungeon.girls()) {
                    sGirl* g = prisoner.m_Girl.get();
                    if (g && !g->is_dead() && !g->is_slave()) prisoners.push_back(g);
                }
                int tortures = 0;
                for (sGirl* g : prisoners) {
                    if (g->m_TimesTortured < 3) {
                        if (tortures++ >= 2) continue;
                        if (sDungeonGirl* dgirl = dungeon.GetGirlByID(g->GetID())) cGirlTorture torture(dgirl, torturer.get());
                        continue;
                    }
                    dungeon::sSelection selection;
                    selection.Girls = {g};
                    dungeon::enslave(dungeon, selection);
                    if (g->is_slave() && dungeon.GetGirlPos(g) >= 0) {
                        dungeon::release(dungeon, selection, brothel);
                        if (g->m_Building == &brothel) g->m_DayJob = g->m_NightJob = JOB_WHOREBROTHEL;
                    }
                }
            }
            game.sink->messages.clear();
            g_Game->NextWeek();
            ui.answer_all();
            for (auto& message : game.sink->messages) {
                if (message.first.find("perform a bust") != std::string::npos) ++year.Raids;
            }
            if (events().pending() != ETownEvent::NONE) {
                ++year.Events[factions::town_event_key(events().pending())];
            }
            for (int f = 0; f < factions::COUNT; ++f) {
                const int value = standing(factions::ALL[f]);
                if (value <= factions::HOSTILE_FROM) ++year.WeeksHostile[f];
                if (value >= factions::FAVOURABLE_FROM) ++year.WeeksFavourable[f];
                for (int i = 0; i < 3; ++i) {
                    if (week + 1 == (i == 0 ? 13 : i == 1 ? 26 : 52)) year.Standing[f][i] = value;
                }
            }
        }
        year.Bribe = town().guard_bribe();
        return year;
    }
}

TEST_CASE("factions measurement: the players of the study, a year each" * doctest::skip()) {
    int runs = 16;
    if (const char* env = std::getenv("WM_RUNS")) runs = std::atoi(env);
    for (int p = 0; p < PLAYERS; ++p) {
        const auto kind = static_cast<EPlayer>(p);
        double at[factions::COUNT][3] = {}, hostile[factions::COUNT] = {}, favourable[factions::COUNT] = {};
        int enemy13[factions::COUNT] = {}, ally26[factions::COUNT] = {};
        double raids = 0, bribe = 0;
        int min52[factions::COUNT], max52[factions::COUNT];
        for (int f = 0; f < factions::COUNT; ++f) { min52[f] = 100; max52[f] = -100; }
        std::map<std::string, int> events_by;
        for (int run = 0; run < runs; ++run) {
            const sFactionYear year = faction_year(kind, 3000 + run);
            for (int f = 0; f < factions::COUNT; ++f) {
                for (int i = 0; i < 3; ++i) at[f][i] += year.Standing[f][i];
                hostile[f] += year.WeeksHostile[f];
                favourable[f] += year.WeeksFavourable[f];
                if (year.Standing[f][0] <= factions::ENEMY_FROM) ++enemy13[f];
                if (year.Standing[f][1] >= factions::ALLY_FROM) ++ally26[f];
                min52[f] = std::min(min52[f], year.Standing[f][2]);
                max52[f] = std::max(max52[f], year.Standing[f][2]);
            }
            raids += year.Raids;
            bribe += year.Bribe;
            for (auto& entry : year.Events) events_by[entry.first] += entry.second;
        }
        std::stringstream ss;
        ss << PLAYER_NAMES[p] << "\n";
        for (int f = 0; f < factions::COUNT; ++f) {
            ss << "    " << factions::short_name(factions::ALL[f]) << ": weeks 13/26/52 " << at[f][0] / runs << " / "
               << at[f][1] / runs << " / " << at[f][2] / runs << " (week 52 from " << min52[f] << " to " << max52[f]
               << "), weeks hostile or worse " << hostile[f] / runs << ", favourable or better "
               << favourable[f] / runs << "; runs an enemy in week 13: " << enemy13[f] << ", an ally in week 26: "
               << ally26[f] << "\n";
        }
        int total = 0;
        for (auto& entry : events_by) total += entry.second;
        ss << "    raids " << raids / runs << ", captain's bribe at the end " << bribe / runs << ", events a year "
           << (double)total / runs << ":";
        for (auto& entry : events_by) ss << " " << entry.first << " " << (double)entry.second / runs;
        MESSAGE(ss.str());
    }
}
