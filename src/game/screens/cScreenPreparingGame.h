/*
 * Copyright 2019-2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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

#pragma once

#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <vector>
#include "cRmlScreen.h"

/// Starts a new game (g_ReturnInt is 1, g_ReturnText the name of the first brothel) or loads one (g_ReturnInt is 0,
/// g_ReturnText the file). That runs in a thread of its own; the page shows what it does.
class cScreenPreparingGame : public cRmlScreen
{
public:
    cScreenPreparingGame();
    void init(bool back) override;
    void process() override;

private:
    struct sStep { Rml::String text; bool now = false; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String kind, name, failure, reason;
        bool failed = false;
        std::vector<sStep> steps;
    };

    void setup() override;
    std::string backdrop() const override { return "menu_soft"; }
    void report(std::string message);       // also from the other thread
    bool new_game(const std::string& name);
    bool load_game(const std::string& file);
    void show_messages();
    void tell_left_out(std::function<void()> then);
    void fail();
    void leave();

    std::mutex m_Mutex;
    std::vector<std::string> m_NewMessages;
    std::string m_LastMessage;
    std::vector<std::string> m_LeftOut;     ///< girls with the name of a famous woman of the game
    std::future<bool> m_AsyncLoad;
    bool m_IsNewGame = false;
    sView m_View;
};
