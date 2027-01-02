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

#include "cScreenPreparingGame.h"
#include <chrono>
#include <algorithm>
#include <utility>
#include "CLog.h"
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "SavesList.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/cBuildingManager.h"
#include "buildings/house/cHouse.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cScreenLoadGame.h"
#include "interface/cWindowManager.h"
#include "interface/constants.h"
#include "sConfig.h"
#include "utils/DirPath.h"
#include "utils/string.hpp"

namespace settings {
    extern const char* INITIAL_RANDOM_GANGS;
    extern const char* INITIAL_BOOSTED_GANGS;
}

extern cConfig cfg;
extern std::string g_ReturnText;
extern int g_ReturnInt;

namespace { const std::string NOTICE = "NOTICE: "; }

cScreenPreparingGame::cScreenPreparingGame() : cRmlScreen("Preparing Game", "preparing_game.rml") {}

void cScreenPreparingGame::setup()
{
    page().OnBind([this](Rml::DataModelConstructor& model) {
        if(auto step = model.RegisterStruct<sStep>()) {
            step.RegisterMember("text", &sStep::text);
            step.RegisterMember("now", &sStep::now);
        }
        model.RegisterArray<std::vector<sStep>>();
        auto& v = m_View;
        for(auto [name, value] : {std::pair{"kind", &v.kind}, {"name", &v.name}, {"failure", &v.failure}, {"reason", &v.reason}}) {
            model.Bind(name, value);
        }
        model.Bind("failed", &v.failed);
        model.Bind("steps", &v.steps);
    });
    page().OnAction("back", [this](const cRmlPage::sAction&) { leave(); });
    for(auto key : {SDLK_ESCAPE, SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { leave(); });
}

void cScreenPreparingGame::init(bool back)
{
    if(g_ReturnInt < 0) return page().Refresh();
    LoadNames();
    if(!g_Game) g_Game = IGame::CreateGame();
    // make sure we clear any remaining active girl from the previous game
    set_active_girl(nullptr);
    // the messages of the previous game do not belong to this one
    window_manager().ClearToastLog();

    m_IsNewGame = std::exchange(g_ReturnInt, -1) != 0;
    m_NewMessages.clear();
    m_LeftOut.clear();
    m_LastMessage.clear();
    auto& v = m_View;
    v.failed = false;
    v.reason.clear();
    v.steps.clear();
    const std::string what = g_ReturnText;
    if(m_IsNewGame) {
        v.kind = "Starting a new game";
        v.name = what;
        v.failure = "The game could not be started.";
    } else {
        g_LogFile.info("prepare", "Loading game from ", what);
        v.kind = "Loading";
        v.name = cScreenLoadGame::save_title(what.substr(what.find_last_of("/\\") + 1), "");
        v.failure = "This game could not be loaded.";
    }
    page().Blur();
    page().Refresh();
    m_AsyncLoad = std::async(std::launch::async, [this, what]() { return m_IsNewGame ? new_game(what) : load_game(what); });
}

void cScreenPreparingGame::report(std::string message)
{
    std::lock_guard<std::mutex> lock(m_Mutex);
    m_NewMessages.push_back(std::move(message));
}

bool cScreenPreparingGame::new_game(const std::string& name)
{
    g_Game->NewGame([this](std::string message) { report(std::move(message)); });

    report("Setting up buildings");
    g_LogFile.info("prepare", "Adding Brothel");
    auto& new_brot = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    new_brot.m_NumRooms = 20;
    new_brot.set_name(name);
    new_brot.set_background_image("Brothel0.jpg");

    g_LogFile.info("prepare", "Adding House");
    auto& new_house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
    new_house.m_NumRooms = 20;
    new_house.set_background_image("House.jpg");

    report("Setting up gangs and rivals");
    g_LogFile.info("prepare", "Setting Up Gangs");
    int start_random_gangs = g_Game->settings().get_integer(settings::INITIAL_RANDOM_GANGS);
    int start_boosted_gangs = g_Game->settings().get_integer(settings::INITIAL_BOOSTED_GANGS);
    for (int i = 0; i < start_random_gangs; i++)     g_Game->gang_manager().AddNewGang(false);
    for (int i = 0; i < start_boosted_gangs; i++)    g_Game->gang_manager().AddNewGang(true);

    g_LogFile.info("prepare", "Setting Up Rivals");
    // stage 3a: the rivals of a new game run brothels on the free lots of the brothel street
    g_Game->rivals().CreateStartingRivals();

    report("Saving the game");
    g_LogFile.info("prepare", "Saving");
    if(name == "Cheat") {
        g_Game->enable_cheating();
    }
    // a save of its own, even if there is another game with a first building of the same name
    g_Game->save_name(new_save_name(DirPath::expand_path(cfg.saves()), name));
    SaveGame();
    return true;
}

bool cScreenPreparingGame::load_game(const std::string& file)
{
    return SavesList::LoadGame(file, [this](std::string message) { report(std::move(message)); }, *g_Game);
}

/// Shows what the other thread has reported. The last step is the one that is going on.
void cScreenPreparingGame::show_messages()
{
    std::vector<std::string> messages;
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        messages.swap(m_NewMessages);
    }
    if(messages.empty()) return;
    for(auto& message : messages) {
        if(starts_with(message, NOTICE)) {
            m_LeftOut.push_back(message.substr(NOTICE.size()));
            continue;
        }
        m_LastMessage = message;
        if(starts_with(message, "ERROR:")) {
            push_error(message);
            continue;
        }
        // how long a step took is in the log too
        if(starts_with(message, "Loaded ")) continue;
        if(!message.empty() && message.back() == '.') message.pop_back();
        if(!m_View.steps.empty()) m_View.steps.back().now = false;
        m_View.steps.push_back({message, true});
    }
    page().Refresh();
    page().ScrollTo(".step.now");
}

void cScreenPreparingGame::process()
{
    if(!m_AsyncLoad.valid()) return;
    // asked before the messages are shown, so that none of them is missed
    const bool done = m_AsyncLoad.wait_for(std::chrono::milliseconds(1)) != std::future_status::timeout;
    show_messages();
    if(!done) return;
    try {
        if(!m_AsyncLoad.get()) {
            if(m_View.reason.empty()) m_View.reason = m_LastMessage;
            return fail();
        }
    } catch(const std::exception& error) {
        m_View.reason = error.what();
        return fail();
    }
    if(g_Game->buildings().num_buildings() == 0) {
        m_View.reason = "There is no building in it.";
        return fail();
    }
    g_LogFile.info("prepare", "Finished");
    set_active_building(&g_Game->buildings().get_building(0));
    replace_window("Player's Office");
    // the story begins after the notice, which would otherwise stand in the middle of it
    const auto begin = [is_new = m_IsNewGame]() { if(is_new) g_Game->PushEvent("intro"); };
    if(m_LeftOut.empty()) begin();
    else tell_left_out(begin);
}

/// The player has girls with the name of a famous fighter or racer: those of the game go first.
void cScreenPreparingGame::tell_left_out(std::function<void()> then)
{
    constexpr std::size_t SHOWN = 6;
    std::string text = "Some of your girls have the name of a famous fighter or racer of the game. The game uses its own files and pictures of her, "
                       "so yours are left out. Give your girls other names to meet them:";
    for(std::size_t i = 0; i < std::min(SHOWN, m_LeftOut.size()); ++i) text += "\n" + m_LeftOut[i];
    if(m_LeftOut.size() > SHOWN) text += "\nand " + std::to_string(m_LeftOut.size() - SHOWN) + " more, see gamelog.txt";
    for(const auto& one : m_LeftOut) g_LogFile.warning("prepare", "Left out, as the game has its own: ", one);
    window_manager().PushMessage(text, COLOR_WARNING, std::move(then));
}

void cScreenPreparingGame::fail()
{
    g_LogFile.error("prepare", m_View.failure, " ", m_View.reason);
    m_View.failed = true;
    // what went wrong is below
    if(!m_View.steps.empty() && m_View.steps.back().text == m_View.reason) m_View.steps.pop_back();
    for(auto& step : m_View.steps) step.now = false;
    page().Refresh();
}

void cScreenPreparingGame::leave()
{
    if(m_View.failed) pop_to_window("Main Menu");
}
