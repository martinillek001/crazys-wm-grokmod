/*
 * A game without a window for the unit tests of the stage 1 changes: a brothel and a house, as after
 * cScreenPreparingGame::NewGame, and a sink that records the messages for the player.
 */

#ifndef WM_HEADLESSTESTGAME_H
#define WM_HEADLESSTESTGAME_H

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "IGame.h"
#include "scripting.h"
#include "TownEvents.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "buildings/src/casino/cCasino.h"

extern std::unique_ptr<IGame> g_Game;

namespace test_game {
    /// Records everything the game wants to show to the player.
    struct sCapturingSink : public IMessageSink {
        std::vector<std::pair<std::string, int>> messages;
        std::vector<std::string> errors;

        void message(const std::string& text, int color) override { messages.emplace_back(text, color); }
        void error(const std::string& text) override { errors.push_back(text); }

        bool has_message_containing(const std::string& text) const {
            return std::any_of(messages.begin(), messages.end(),
                               [&](auto& m) { return m.first.find(text) != std::string::npos; });
        }
    };

    /// A fresh game in g_Game, with a brothel ("Test Brothel", 20 rooms) and a house; restores the previous game when
    /// it goes out of scope.
    struct sHeadlessGame {
        sHeadlessGame() : sink(std::make_shared<sCapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            // stage 3b: the events of the factions (and, stage 4c, the incidents of the theatre) would move the
            // standings, the gold and the casts at random; the tests that are about them, and the measurements, turn
            // them on
            g_Game->town_events().enabled(false);
            auto& b = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            b.m_NumRooms = 20;
            b.m_MaxNumRooms = 250;
            b.set_name("Test Brothel");
            brothel = &b;
            auto& house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house.m_NumRooms = 20;
            house.m_MaxNumRooms = 200;
        }

        ~sHeadlessGame() {
            // scripts that still wait for an answer belong to this game: answer them while it is still there
            scripting::answer_headless_dialogs();
            g_Game = std::move(previous);
        }

        sHeadlessGame(const sHeadlessGame&) = delete;
        sHeadlessGame& operator=(const sHeadlessGame&) = delete;

        /// A casino ("Test Casino", 30 rooms), made on first use: the bar, the gambling tables and the shows are there.
        cBuilding& casino() {
            if (!casino_) {
                casino_ = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sCasino()));
                casino_->m_NumRooms = 30;
                casino_->m_MaxNumRooms = 250;
                casino_->set_name("Test Casino");
            }
            return *casino_;
        }

        std::shared_ptr<sCapturingSink> sink;
        std::unique_ptr<IGame> previous;
        cBuilding* brothel = nullptr;
    private:
        cBuilding* casino_ = nullptr;
    };
}

#endif //WM_HEADLESSTESTGAME_H
