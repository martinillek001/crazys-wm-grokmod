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
