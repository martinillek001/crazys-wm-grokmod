/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
* who meet on http://pinkpetal.org
*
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

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "interface/fwd.hpp"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "buildings/cDungeon.h"
#include "cGirls.h"
#include "cGold.h"
#include "character/cGirlPool.h"
#include "character/pregnancy.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "cEvents.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// Records everything the game wants to show to the player.
    struct CapturingSink : public IMessageSink {
        std::vector<std::pair<std::string, int>> messages;
        std::vector<std::string> errors;

        void message(const std::string& text, int color) override { messages.emplace_back(text, color); }
        void error(const std::string& text) override { errors.push_back(text); }

        bool has_message(const std::string& text) const {
            return std::any_of(messages.begin(), messages.end(), [&](auto& m) { return m.first == text; });
        }

        bool has_message_containing(const std::string& text) const {
            return std::any_of(messages.begin(), messages.end(),
                               [&](auto& m) { return m.first.find(text) != std::string::npos; });
        }
    };

    /// Provides a fresh, headless game with a capturing message sink; restores the previous global game afterwards.
    struct HeadlessGame {
        HeadlessGame() : sink(std::make_shared<CapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});

            // Like cScreenPreparingGame::NewGame, a started game always owns a brothel and a house.
            auto& brothel = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel.m_NumRooms = 20;
            brothel.m_MaxNumRooms = 250;
            brothel.set_name("Test Brothel");
            auto& house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house.m_NumRooms = 20;
            house.m_MaxNumRooms = 200;
        }

        ~HeadlessGame() {
            g_Game = std::move(previous);
        }

        std::shared_ptr<CapturingSink> sink;
        std::unique_ptr<IGame> previous;
    };
}

TEST_CASE("headless game has no window manager") {
    CHECK(!has_window_manager());
}

TEST_CASE("headless game messaging") {
    HeadlessGame game;

    SUBCASE("push_message goes to the sink") {
        g_Game->push_message("hello", 3);
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0].first == "hello");
        CHECK(game.sink->messages[0].second == 3);
        CHECK(game.sink->errors.empty());
    }

    SUBCASE("error goes to the sink") {
        g_Game->error("something broke");
        REQUIRE(game.sink->errors.size() == 1);
        CHECK(game.sink->errors[0] == "something broke");
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("error context is prepended") {
        {
            auto outer = g_Game->push_error_context("outer");
            auto inner = g_Game->push_error_context("inner");
            g_Game->error("failed");
        }
        g_Game->error("after");
        REQUIRE(game.sink->errors.size() == 2);
        CHECK(game.sink->errors[0] == "inner >> outer >> failed");
        CHECK(game.sink->errors[1] == "after");
    }

    SUBCASE("without a sink and without a window manager nothing crashes") {
        g_Game->set_message_sink(nullptr);
        g_Game->push_message("lost message", 0);
        g_Game->error("lost error");
        CHECK(game.sink->messages.empty());
        CHECK(game.sink->errors.empty());
    }
}

TEST_CASE("cGame::NextWeek runs end-to-end without a window manager") {
    HeadlessGame game;
    REQUIRE(!has_window_manager());

    const auto before = g_Game->date();

    CHECK_NOTHROW(g_Game->NextWeek());

    SUBCASE("date advances by one week") {
        const auto& after = g_Game->date();
        CHECK(after.year == before.year);
        CHECK(after.month == before.month);
        CHECK(after.day == before.day + 7);
    }

    SUBCASE("no errors were reported") {
        CHECK(game.sink->errors.empty());
    }

    SUBCASE("zero earnings tax notice and break-even summary are captured") {
        CHECK(game.sink->has_message("You didn't earn any money so didn't get taxed."));
        CHECK(game.sink->has_message_containing("You are breaking even"));
    }

    SUBCASE("many weeks in a row, across month and year boundaries") {
        // the game uses 12 months with 30 days each
        auto days = [](const Date& d) { return (d.year * 12 + (d.month - 1)) * 30 + (d.day - 1); };
        const int weeks = 60;
        for(int i = 0; i < weeks - 1; ++i) {
            CHECK_NOTHROW(g_Game->NextWeek());
        }
        CHECK(days(g_Game->date()) == days(before) + 7 * weeks);
        CHECK(g_Game->date().year > before.year);
        CHECK(game.sink->errors.empty());
        CHECK(!game.sink->messages.empty());
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Pregnancies of girls that are not in a player building (runaways, prisoners, girls in the girl pool)
// ---------------------------------------------------------------------------------------------------------------

namespace settings {
    extern const char* PREG_DURATION_HUMAN;
    extern const char* PREG_COOL_DOWN;
    extern const char* PREG_WEEKS_GROW;
}

namespace {
    int preg_duration() { return g_Game->settings().get_integer(settings::PREG_DURATION_HUMAN); }
    int preg_cooldown() { return g_Game->settings().get_integer(settings::PREG_COOL_DOWN); }

    int num_pool_girls() {
        int count = 0;
        while (g_Game->girl_pool().GetGirl(count)) ++count;
        return count;
    }

    /// Creates a healthy, free(!) girl that is carrying a customer's child and is currently not part of any building.
    std::shared_ptr<sGirl> make_pregnant_girl(int weeks_pregnant, int type = STATUS_PREGNANT) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_Building = nullptr;
        girl->m_PregCooldown = 0;
        create_pregnancy(*girl, 1, type, g_Game->player());
        // broodmothers would get multiple births, keep it a single child for predictable assertions
        girl->m_Children.back()->m_MultiBirth = 1;
        girl->m_WeeksPreg = weeks_pregnant;
        return girl;
    }
}

TEST_CASE("pregnancy of girls outside of buildings advances") {
    HeadlessGame game;

    SUBCASE("a single step advances the pregnancy and the cooldown") {
        auto girl = make_pregnant_girl(5);
        girl->m_PregCooldown = 3;
        cGirls::HandleUncontrolledPregnancy(*girl);
        CHECK(girl->is_pregnant());
        CHECK(girl->m_WeeksPreg == 6);
        CHECK(girl->m_PregCooldown == 2);
        CHECK(girl->m_Children.size() == 1);
        CHECK(girl->m_Children[0]->m_Unborn);
        // nothing is shown to the player
        CHECK(game.sink->messages.empty());
        CHECK(girl->GetEvents().IsEmpty());
    }

    SUBCASE("runaway girl") {
        auto girl = make_pregnant_girl(7);
        g_Game->AddGirlToRunaways(girl);
        girl->m_RunAway = 20;
        REQUIRE(g_Game->GetNumRunaways() == 1);

        g_Game->NextWeek();
        // a slave could be recaptured by the authorities, which puts her into the dungeon. In both cases she was
        // updated exactly once.
        CHECK(girl->m_WeeksPreg == 8);
        CHECK(girl->is_pregnant());

        g_Game->NextWeek();
        CHECK(girl->m_WeeksPreg == 9);
    }

    SUBCASE("prison girl") {
        auto girl = make_pregnant_girl(7);
        g_Game->GetPrison().AddGirl(girl);

        g_Game->NextWeek();
        // she might have been released into the girl pool during that week, but she is updated only once
        CHECK(girl->m_WeeksPreg == 8);
        CHECK(girl->is_pregnant());
    }

    SUBCASE("girl in the girl pool") {
        auto girl = make_pregnant_girl(7);
        g_Game->girl_pool().AddGirl(girl);

        g_Game->NextWeek();
        CHECK(girl->m_WeeksPreg == 8);
    }

    SUBCASE("the cooldown of runaways and prisoners counts down") {
        auto runaway = make_pregnant_girl(0);
        runaway->clear_pregnancy();
        runaway->m_PregCooldown = 4;
        runaway->m_RunAway = 20;
        g_Game->AddGirlToRunaways(runaway);

        auto prisoner = make_pregnant_girl(0);
        prisoner->clear_pregnancy();
        prisoner->m_PregCooldown = 4;
        g_Game->GetPrison().AddGirl(prisoner);

        g_Game->NextWeek();
        CHECK(runaway->m_PregCooldown == 3);
        CHECK(prisoner->m_PregCooldown == 3);
    }
}

TEST_CASE("birth of girls outside of buildings") {
    HeadlessGame game;

    auto check_birth = [&](sGirl& girl) {
        CHECK(!girl.is_pregnant());
        CHECK(!girl.carrying_human());
        CHECK(girl.m_WeeksPreg == 0);
        CHECK(girl.m_PregCooldown == preg_cooldown());
        CHECK(girl.m_JustGaveBirth);
        CHECK(girl.m_Building == nullptr);
        CHECK(!girl.is_dead());
        // the player is not notified about the births of girls that are not under his control
        CHECK(game.sink->messages.empty());
        CHECK(girl.GetEvents().IsEmpty());
    };

    SUBCASE("human birth with a runaway") {
        auto girl = make_pregnant_girl(preg_duration() - 1);
        g_Game->AddGirlToRunaways(girl);
        cGirls::HandleUncontrolledPregnancy(*girl);
        check_birth(*girl);
        // the baby either survived (and grows up) or did not
        bool survived = girl->m_ChildrenCount[CHILD00_TOTAL_BIRTHS] == 1;
        bool died = girl->m_ChildrenCount[CHILD08_MISCARRIAGES] == 1;
        CHECK(survived != died);
        REQUIRE(girl->m_Children.size() == (survived ? 1u : 0u));
        if (survived) {
            CHECK(!girl->m_Children[0]->m_Unborn);
        }
    }

    SUBCASE("human birth with a prisoner") {
        auto girl = make_pregnant_girl(preg_duration() - 1, STATUS_PREGNANT_BY_PLAYER);
        g_Game->GetPrison().AddGirl(girl);
        cGirls::HandleUncontrolledPregnancy(*girl);
        check_birth(*girl);
        for (auto& child : girl->m_Children) {
            CHECK(child->m_IsPlayers);
            CHECK(!child->m_Unborn);
        }
    }

    SUBCASE("monster birth") {
        auto girl = make_pregnant_girl(preg_duration() - 1, STATUS_INSEMINATED);
        // she is carrying a beast, so the duration is the one for monsters
        girl->m_WeeksPreg = girl->get_preg_duration() - 1;
        long gold_before = g_Game->gold().ival();
        cGirls::HandleUncontrolledPregnancy(*girl);
        check_birth(*girl);
        // the offspring is not tracked for girls not controlled by the player, and nothing is sold
        CHECK(girl->m_Children.empty());
        CHECK(g_Game->gold().ival() == gold_before);
    }

    SUBCASE("giving birth during the weekly update") {
        auto runaway = make_pregnant_girl(preg_duration() - 1);
        runaway->m_RunAway = 20;
        g_Game->AddGirlToRunaways(runaway);
        auto prisoner = make_pregnant_girl(preg_duration() - 1);
        g_Game->GetPrison().AddGirl(prisoner);

        g_Game->NextWeek();
        for (auto* girl : {runaway.get(), prisoner.get()}) {
            CHECK(!girl->is_pregnant());
            CHECK(girl->m_WeeksPreg == 0);
            CHECK(girl->m_PregCooldown == preg_cooldown());
            CHECK(girl->m_JustGaveBirth);
        }
    }
}

TEST_CASE("daughters of girls outside of buildings") {
    HeadlessGame game;

    auto girl = make_pregnant_girl(0);
    girl->clear_pregnancy();
    auto child = std::make_unique<sChild>(false, sChild::Girl, 1);
    child->m_Unborn = 0;
    // the constructor randomly rolls for multiple births, but we want exactly one daughter
    child->m_MultiBirth = 1;
    child->m_Age = g_Game->settings().get_integer(settings::PREG_WEEKS_GROW) - 1;
    girl->m_Children.push_back(std::move(child));
    g_Game->AddGirlToRunaways(girl);

    int pool_before = num_pool_girls();
    int dungeon_before = g_Game->dungeon().GetNumGirls();

    cGirls::HandleUncontrolledPregnancy(*girl);

    // the daughter grew up, but she is not thrown into the player's dungeon
    CHECK(girl->m_Children.empty());
    CHECK(g_Game->dungeon().GetNumGirls() == dungeon_before);
    CHECK(num_pool_girls() == pool_before + 1);
    CHECK(girl->GetEvents().IsEmpty());
}

TEST_CASE("dead girls outside of buildings are removed") {
    HeadlessGame game;

    auto runaway = make_pregnant_girl(0);
    runaway->m_RunAway = 20;
    g_Game->AddGirlToRunaways(runaway);
    auto prisoner = make_pregnant_girl(0);
    g_Game->GetPrison().AddGirl(prisoner);
    auto pooled = make_pregnant_girl(0);
    g_Game->girl_pool().AddGirl(pooled);

    // e.g. girls that died in childbirth
    runaway->set_stat(STAT_HEALTH, 0);
    prisoner->set_stat(STAT_HEALTH, 0);
    pooled->set_stat(STAT_HEALTH, 0);
    g_Game->NextWeek();

    // (the prisoner might have been released into the pool and the runaway recaptured, so check everywhere)
    CHECK(g_Game->GetNumRunaways() == 0);
    CHECK(g_Game->GetPrison().num() == 0);
    for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) {
        CHECK(girl != prisoner.get());
        CHECK(girl != pooled.get());
        CHECK(girl != runaway.get());
    }
}
