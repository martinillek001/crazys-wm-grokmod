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

#ifndef CRAZYS_WM_MOD_CSCRIPTMANAGER_H
#define CRAZYS_WM_MOD_CSCRIPTMANAGER_H

#include <deque>
#include <memory>
#include <vector>
#include "IScriptManager.h"
#include "utils/lookup.h"

class sGirl;

namespace scripting {
    class cAsyncScriptHandle;
    class sLuaParameter;

    class cScriptManager : public IScriptManager {
    public:
        cScriptManager();
        ~cScriptManager() override;

        /// Runs an event in async mode.
        /// Scripts that interact with the player (messages, choices) are suspended until the player has answered.
        /// To keep the output of different scripts from being mixed up, only one such "top level" script is active at
        /// a time: If an event is started while another script is waiting, it is put into a queue and started when
        /// all scripts before it have finished. (The returned handle is finished when the script has run.)
        /// Scripts that are started by another script (i.e. from within lua code) are not queued, because the
        /// calling script is waiting for them.
        sAsyncScriptHandle RunEventAsync(const sEventTarget& event, LuaParamsList params) const override;

        /// Runs an event in synchronous mode
        sScriptValue RunEventSync(const sEventTarget& event, LuaParamsList params) const override;

        // registering
        /// Load the script from `file` and save under the name `name`.
        void LoadScript(std::string name, const std::string& file) override;

        /// Ensures that `script` is loaded and checks that `function` exists. Generates error messages if
        /// that is not the case, and also returns whether the script was valid.
        bool VerifyScript(const std::string& script, const std::string& function) override;

        pEventMapping CreateEventMapping(std::string name, const std::string& fallback) override;
        void RegisterEventMapping(pEventMapping mapping) override;

        // global event mapping
        const pEventMapping& GetGlobalEventMapping() override;
        const sEventTarget& GetGlobalEvent(const sEventID& event) const override;

        void LoadEventMapping(IEventMapping& ev, const tinyxml2::XMLElement& source) override;
        void LoadEventMapping(IEventMapping& ev, const std::string& source_file) override;

        void AbandonActiveScripts() override;
    private:
        id_lookup_t<std::unique_ptr<cLuaScript>> m_Scripts;
        id_lookup_t<pEventMapping> m_EventMappings;

        pEventMapping m_GlobalEventMapping;

        /// An event that is waiting for its turn.
        struct sQueuedRun {
            sEventTarget Target;
            std::vector<sLuaParameter> Params;
            std::shared_ptr<cAsyncScriptHandle> Handle;
        };

        void StartScript(const sEventTarget& event, const std::vector<sLuaParameter>& params,
                         const std::shared_ptr<cAsyncScriptHandle>& handle, bool top_level) const;
        void StartQueuedScripts() const;

        mutable std::deque<sQueuedRun> m_Queue;
        /// the number of top level scripts that have been started but not finished yet.
        mutable int m_ActiveScripts = 0;
        mutable bool m_StartingQueuedScripts = false;
        /// handles of the top level scripts that are running (waiting for the player)
        mutable std::vector<std::shared_ptr<cAsyncScriptHandle>> m_ActiveHandles;
        /// incremented when scripts are abandoned; scripts of an older generation no longer count as active.
        mutable int m_Generation = 0;
    };
}

#endif //CRAZYS_WM_MOD_CSCRIPTMANAGER_H
