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

#include <algorithm>
#include <stdexcept>
#include "scripting.h"
#include "utils/DirPath.h"
#include "cScriptManager.h"
#include "cEventMapping.h"
#include "cLuaScript.h"
#include <tinyxml2.h>
#include "xml/util.h"
#include "xml/getattr.h"
#include "CLog.h"
#include "sLuaParameter.h"


using namespace scripting;

namespace scripting {
    class cAsyncScriptHandle : public IAsyncScriptHandle {
    public:
        bool is_finished() const override { return m_IsFinished; }
        const sScriptValue& result() const override { return m_Result; }

        void NotifyDone(sScriptValue value) {
            // an abandoned script may still finish later; nobody must hear about that a second time.
            if(m_IsFinished)
                return;
            m_Result = std::move(value);
            m_IsFinished = true;
            if(m_Callback)
                m_Callback(m_Result);
        }

        void SetDoneCallback(std::function<void(const sScriptValue& val)> callback) override {
            m_Callback = std::move(callback);
            // The script may already have run to completion (without ever yielding). In that case, nobody would
            // ever call the callback, so we do it right away.
            if(m_IsFinished && m_Callback) {
                m_Callback(m_Result);
            }
        }
    private:
        std::function<void(const sScriptValue& val)> m_Callback;
        sScriptValue m_Result = std::monostate{};
        bool m_IsFinished = false;
    };
}

sAsyncScriptHandle cScriptManager::RunEventAsync(const sEventTarget& event, std::initializer_list<sLuaParameter> params) const
{
    // check early, so that errors are reported to the caller, not when the script gets its turn.
    if(m_Scripts.count(event.script) == 0) {
        throw std::out_of_range("Unknown script '" + event.script + "'");
    }

    auto handle = std::make_shared<cAsyncScriptHandle>();
    std::vector<sLuaParameter> param_vector(params);

    // A script that is run by lua code is being waited for, so it needs to start right away.
    bool top_level = !sLuaThread::is_script_running();
    if(top_level && m_ActiveScripts > 0) {
        // Another script is waiting for the player. If we also started now, the messages of the two scripts would be
        // mixed up. Wait for our turn instead -- unless we cannot guarantee that the parameters survive until then.
        bool deferrable = std::all_of(param_vector.begin(), param_vector.end(),
                                      [](const sLuaParameter& p) { return p.is_deferrable(); });
        if(deferrable) {
            g_LogFile.info("lua", "Script '", event.function, "' has to wait for the active script to finish");
            m_Queue.push_back(sQueuedRun{event, std::move(param_vector), handle});
            return handle;
        }
        g_LogFile.warning("scripting", "Script '", event.function, "' cannot be queued, so it is run immediately.");
    }

    StartScript(event, param_vector, handle, top_level);
    return handle;
}

void cScriptManager::StartScript(const sEventTarget& event, const std::vector<sLuaParameter>& params,
                                 const std::shared_ptr<cAsyncScriptHandle>& handle, bool top_level) const
{
    cLuaScript& script = *m_Scripts.at(event.script);
    int generation = m_Generation;
    if(top_level) {
        ++m_ActiveScripts;
        m_ActiveHandles.push_back(handle);
    }

    // the handler needs to be set up before the script starts running, because the script might finish
    // right away (i.e. without yielding), in which case the lua thread is already gone when RunAsync returns.
    auto released = std::make_shared<bool>(false);
    auto release = [this, released, top_level, generation, handle]() {
        if(top_level && !*released) {
            *released = true;
            // after AbandonActiveScripts, this script no longer counts
            if(generation == m_Generation) {
                --m_ActiveScripts;
                m_ActiveHandles.erase(std::remove(m_ActiveHandles.begin(), m_ActiveHandles.end(), handle),
                                      m_ActiveHandles.end());
            }
        }
    };

    try {
        script.RunAsyncParams(event.function, params, [this, handle, release](sScriptValue val){
            // First tell the listeners, they might start more scripts. These have to take their place in the queue
            // *behind* the scripts that are already waiting, so we're still active at this point.
            try {
                handle->NotifyDone(std::move(val));
            } catch (...) {
                release();
                throw;
            }
            release();
            StartQueuedScripts();
        });
    } catch (...) {
        // the script did not run at all
        release();
        throw;
    }
}

void cScriptManager::AbandonActiveScripts()
{
    if(m_ActiveScripts > 0 || !m_Queue.empty()) {
        g_LogFile.warning("scripting", "Abandoning ", m_ActiveScripts, " active and ", m_Queue.size(), " queued scripts");
    }
    ++m_Generation;
    m_ActiveScripts = 0;
    auto active = std::move(m_ActiveHandles);
    m_ActiveHandles.clear();
    auto queued = std::move(m_Queue);
    m_Queue.clear();
    // The callbacks may start new scripts, which then run normally.
    for(auto& handle : active) {
        handle->NotifyDone(std::monostate{});
    }
    for(auto& run : queued) {
        run.Handle->NotifyDone(std::monostate{});
    }
}

void cScriptManager::StartQueuedScripts() const
{
    // A script might finish right away, which means that this function is called again from within
    // StartScript. The loop takes care of that case, so we don't want to recurse.
    if(m_StartingQueuedScripts)
        return;
    m_StartingQueuedScripts = true;
    while(m_ActiveScripts == 0 && !m_Queue.empty()) {
        auto next = std::move(m_Queue.front());
        m_Queue.pop_front();
        try {
            StartScript(next.Target, next.Params, next.Handle, true);
        } catch (const std::exception& error) {
            // Whoever is waiting for the script must not be left hanging
            g_LogFile.error("scripting", "Could not run queued script '", next.Target.function, "': ", error.what());
            next.Handle->NotifyDone(std::monostate{});
        }
    }
    m_StartingQueuedScripts = false;
}

sScriptValue cScriptManager::RunEventSync(const sEventTarget& event, std::initializer_list<sLuaParameter> params) const
{
    cLuaScript& script = *m_Scripts.at(event.script);
    return script.RunSynchronous(event.function, params);
}

pEventMapping cScriptManager::CreateEventMapping(std::string name, const std::string& fallback)
{
    if(name.empty())
        throw std::logic_error("The EventMapping must have a (non-empty) name");

    pEventMapping fallback_mapping;
    if(!fallback.empty()) {
        fallback_mapping = m_EventMappings.at(fallback);
    }
    return std::make_shared<cEventMapping>(std::move(name), this, fallback_mapping);
}

void cScriptManager::LoadScript(std::string name, const std::string& file)
{
    auto script = std::make_unique<cLuaScript>();
    script->LoadSource(DirPath() << "Resources" << "Scripts" << "API.lua");
    script->LoadSource(DirPath() << "Resources" << "Scripts" << file);
    m_Scripts[std::move(name)] = std::move(script);
}

void cScriptManager::RegisterEventMapping(pEventMapping mapping)
{
    m_EventMappings[mapping->GetName()] = std::move(mapping);
}

const pEventMapping& cScriptManager::GetGlobalEventMapping()
{
    return m_GlobalEventMapping;
}

const sEventTarget& cScriptManager::GetGlobalEvent(const sEventID& event) const
{
    return m_GlobalEventMapping->GetEvent(event);
}

void cScriptManager::LoadEventMapping(IEventMapping& ev, const tinyxml2::XMLElement& source)
{
    // First, load all scripts
    for(auto& el : IterateChildElements(source, "Script")) {
        // Load the script
        /// TODO named scripts
    }

    for(auto& el : IterateChildElements(source, "Event")) {
        try {
            const char* name   = GetStringAttribute(el, "Name");
            const char* script = GetStringAttribute(el, "Script");
            const char* fn     = GetStringAttribute(el, "Function");
            ev.SetEventHandler(name, script, fn);
        } catch (const std::exception& error) {
            // a script that is missing costs only its event, not the girl it belongs to
            g_LogFile.log(ELogLevel::ERROR, "Could not load event handler from line ", el.GetLineNum(), ":", error.what());
        }
    }
}

void cScriptManager::LoadEventMapping(IEventMapping& ev, const std::string& source_file)
{
    auto doc = LoadXMLDocument(source_file);
    auto root = doc->FirstChildElement();
    LoadEventMapping(ev, *root);
}


cScriptManager::cScriptManager() {
    m_GlobalEventMapping = CreateEventMapping("global", "");
}

bool cScriptManager::VerifyScript(const std::string& script, const std::string& function) {
    // Verify integrity of "Script" and ensure it is loaded
    if (m_Scripts.count(script) == 0) {
        // If the file name ends in .lua, this is fine
        if (script.length() > 4 && script.substr(script.size() - 4) == ".lua") {
            // Load the script by its name
            LoadScript(script, script);
        } else {
            g_LogFile.error("lua", "Invalid script file name (", script, ")");
            return false;
        }
    }

    // check that `Function` exists
    if(!m_Scripts.at(script)->CheckFunction(function)) {
        g_LogFile.error("lua", "Could not find function ", function, "in script ", script);
        return false;
    }
    return true;
}

cScriptManager::~cScriptManager() = default;

std::unique_ptr<IScriptManager> IScriptManager::createScriptManager() {
    return std::make_unique<cScriptManager>();
}