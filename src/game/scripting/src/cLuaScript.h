/*
 * Copyright 2019-2022, The Pink Petal Development Team.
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

#ifndef CRAZYS_WM_MOD_CLUASCRIPT_H
#define CRAZYS_WM_MOD_CLUASCRIPT_H

#include <string>
#include "cLuaState.h"
#include <initializer_list>
#include <functional>
#include <vector>
class sGirl;

namespace scripting {
    class sLuaParameter;

    /// The way in which scripts talk to the player. In the game, this is implemented by the window manager. Both
    /// message boxes and choice boxes share one first-in-first-out queue, so they are shown in the order in which they
    /// were requested. The script is suspended until the player has answered.
    class IScriptUI {
    public:
        virtual ~IScriptUI() = default;
        /// Shows a message. 'on_closed' is called when the player has dismissed it.
        virtual void ShowMessage(std::string text, std::function<void()> on_closed) = 0;
        /// Asks the player to choose between the given options. 'on_choice' receives the index of the option.
        virtual void ShowChoice(std::string question, std::vector<std::string> options,
                                std::function<void(int)> on_choice) = 0;
        /// The girl the script is about, or nullptr. Told before every message and choice.
        virtual void SetGirl(const sGirl* girl) {}
    };

    /// Replaces the UI used by scripts, and returns the previous one. 'nullptr' selects the default (window manager).
    IScriptUI* set_script_ui(IScriptUI* ui);

    class cLuaScript {
    public:
        explicit cLuaScript();
        void LoadSource(const std::string& file);

        bool CheckFunction(const std::string& function) const;

        /// Runs a script in asynchronous mode. The optional `done_handler` is installed *before* the script is first
        /// resumed, so it is also called for scripts that run to completion without ever yielding.
        sLuaThread* RunAsync(const std::string& event_name, std::initializer_list<sLuaParameter> params,
                             std::function<void(sScriptValue)> done_handler = nullptr);
        /// Same as 'RunAsync', but with the parameters in a vector.
        sLuaThread* RunAsyncParams(const std::string& event_name, const std::vector<sLuaParameter>& params,
                                   std::function<void(sScriptValue)> done_handler = nullptr);
        /// Runs a script in synchronous mode. This call blocks until the script has finished. This means
        /// that there cannot be any user interaction in that script.
        sScriptValue RunSynchronous(const std::string& event_name, std::initializer_list<sLuaParameter> params);
    private:
        void PushParameter(sLuaParameter param);
        cLuaInterpreter m_State;

    public:
        // lua functions
        static int ChoiceBox(lua_State* state);
        static int CancelInteraction(lua_State* state);
        static int Dialog(lua_State* state);
        static int GameOver(lua_State* state);
        static int GivePlayerRandomSpecialItem(lua_State* state);
        // player inventory
        static int PlayerHasItem(lua_State* state);
        static int GetPlayerItemCount(lua_State* state);
        static int GivePlayerItem(lua_State* state);
        static int TakePlayerItem(lua_State* state);
        static int AddCustomerToDungeon(lua_State* state);
        static int AddFamilyToDungeon(lua_State* state);
        static int UpdateImage(lua_State* state);
        static int SelectImage(lua_State* state);
        static int Interpolate(lua_State* state);
        static int IsCheating(lua_State* state);

        // random boolean with the given chance of being true
        static int Percent(lua_State* state);
        static int Range(lua_State* state);
        static int RandomName(lua_State* state);
    };
}


#endif //CRAZYS_WM_MOD_CLUASCRIPT_H
