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

#include "cScreenGameMenu.h"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <functional>
#include <utility>
#include <SDL3/SDL.h>
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "SavesList.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "interface/cWindowManager.h"
#include "sConfig.h"
#include "utils/DirPath.h"

extern cConfig cfg;

namespace {
    /// The name under which the game is saved. A game of an older version has none of its own yet.
    std::string current_name()
    {
        return g_Game->save_name().empty() ? g_Game->buildings().get_building(0).name() : g_Game->save_name();
    }

    /// When this game was saved last, by the player or by itself; 0 if it was not.
    long long last_saved()
    {
        const DirPath folder(DirPath::expand_path(cfg.saves()).c_str());
        const DirPath file = DirPath(folder) << ".saves.xml";
        if(!std::ifstream(file.c_str()).good()) return 0;
        SavesList list;
        try {
            list.LoadXML(file.c_str());
        } catch(const std::exception&) {
            return 0;       // a broken list
        }
        long long latest = 0;
        const std::string mine = save_file_name(current_name()) + ".gam";
        for(const auto& save : list.get_saves(folder)) {
            const bool is_mine = save.File == mine || (save.File == "autosave.gam" && save.Data.Name == g_Game->buildings().get_building(0).name());
            if(is_mine) latest = std::max<long long>(latest, save.Data.LastSaveTime);
        }
        return latest;
    }
}

cScreenGameMenu::cScreenGameMenu() : cRmlScreen("Game Menu", "game_menu.rml") {}

void cScreenGameMenu::setup()
{
    page().OnBind([this](Rml::DataModelConstructor& model) {
        model.Bind("about", &m_View.about);
        model.Bind("saved", &m_View.saved);
        model.Bind("file", &m_View.file);
    });
    // each has a button and keys
    const auto entry = [this](const char* name, std::initializer_list<SDL_Keycode> keys, std::function<void()> action) {
        page().OnAction(name, [action](const cRmlPage::sAction&) { action(); });
        for(auto key : keys) on_key(key, action);
    };
    entry("continue", {SDLK_ESCAPE, SDLK_RETURN, SDLK_KP_ENTER}, [this]() { go_back(); });
    entry("save", {SDLK_S}, [this]() { save(); });
    entry("save_as", {SDLK_A}, [this]() { ask_name(); });
    entry("settings", {SDLK_T}, [this]() { push_window("Settings"); });
    entry("main_menu", {SDLK_M}, [this]() {
        leave("Leave this game and go to the main menu?", [this]() { pop_to_window("Main Menu"); });
    });
    entry("quit", {SDLK_Q}, [this]() {
        leave("Leave this game and quit?", []() {
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&event);
        });
    });
}

void cScreenGameMenu::init(bool back)
{
    page().Blur();
    const auto when = describe_save_time(last_saved(), (long long)std::time(nullptr));
    m_View.about = g_Game->buildings().get_building(0).name() + " \xC2\xB7 week " + std::to_string(g_Game->get_weeks_played() + 1);
    m_View.saved = when.empty() ? "not saved yet" : "last saved " + when;
    m_View.file = "As " + save_file_name(current_name());
    page().Refresh();
}

void cScreenGameMenu::leave(const std::string& question, std::function<void()> action)
{
    input_confirm(std::move(action), question + "\nWhat you did since the last save is lost (" + m_View.saved + ").", "Leave", true);
}

void cScreenGameMenu::save()
{
    const bool saved = SaveGame();
    pop_window();
    if(saved) push_notice("Game saved", COLOR_POSITIVE);
}

void cScreenGameMenu::ask_name()
{
    input_string([this](const std::string& name) {
        // nothing but blanks is no name
        if(name.find_first_not_of(' ') == std::string::npos) return;
        if(!save_exists(name)) return save_as(name);
        input_confirm([this, name]() { save_as(name); },
                      "Replace the saved game " + save_file_name(name) + "?\nThere is one with this name already.", "Replace", true);
    }, current_name(), "Under which name do you save the game?");
}

void cScreenGameMenu::save_as(const std::string& name)
{
    const bool saved = SaveGameAs(name);
    // the question whether to replace a saved game is still open above the menu
    pop_to_window(this->name());
    pop_window();
    if(saved) push_notice("Game saved as '" + g_Game->save_name() + "'", COLOR_POSITIVE);
}
