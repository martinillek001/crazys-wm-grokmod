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

#include "cScreenMainMenu.h"
#include <ctime>
#include <utility>
#include <SDL3/SDL.h>
#include "IGame.h"
#include "Revision.h"
#include "RmlScreenParts.h"
#include "utils/DirPath.h"

using namespace screen_parts;

extern std::string g_ReturnText;
extern int g_ReturnInt;

cScreenMainMenu::cScreenMainMenu(const std::string& saves_path) :
    cRmlScreen("Main Menu", "main_menu.rml"), m_SaveGamesPath(DirPath::expand_path(saves_path)) {}

void cScreenMainMenu::setup()
{
    page().OnBind([this](Rml::DataModelConstructor& model) {
        auto& v = m_View;
        for(auto [name, value] : {std::pair{"version", &v.version}, {"name", &v.name}, {"facts", &v.facts}, {"saved", &v.saved}, {"saves", &v.saves}}) {
            model.Bind(name, value);
        }
        model.Bind("can_continue", &v.can_continue);
    });
    // each has a button and keys
    const auto entry = [this](const char* name, std::initializer_list<SDL_Keycode> keys, std::function<void()> action) {
        page().OnAction(name, [action](const cRmlPage::sAction&) { action(); });
        for(auto key : keys) on_key(key, action);
    };
    entry("continue", {SDLK_C, SDLK_RETURN, SDLK_KP_ENTER}, [this]() { continue_game(); });
    entry("new", {SDLK_N}, [this]() { push_window("New Game"); });
    entry("load", {SDLK_L}, [this]() { load_game(); });
    entry("settings", {SDLK_S}, [this]() { push_window("Settings"); });
    entry("quit", {SDLK_Q}, []() {
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
    });
}

void cScreenMainMenu::init(bool back)
{
    g_Game = nullptr;
    page().Blur();

    SavesList list;
    list.BuildSaveGameList(m_SaveGamesPath);
    const auto saves = list.get_saves(DirPath(m_SaveGamesPath.c_str()));       // the newest comes first
    m_Latest.reset();
    if(!saves.empty()) m_Latest = saves.front();
    m_Now = (long long)std::time(nullptr);

    auto& v = m_View;
    const auto card = continue_card();
    v.version = std::string("Version ") + GAME_VERSION;
    v.name = card.title;
    v.facts = card.facts;
    v.saved = card.saved;
    v.saves = saves.empty() ? "There is no saved game yet" : count(int(saves.size()), "saved game", "saved games");
    v.can_continue = m_Latest.has_value();
    page().Refresh();
}

void cScreenMainMenu::continue_game()
{
    if(!m_Latest) return;
    g_ReturnInt = 0;
    g_ReturnText = (DirPath(m_SaveGamesPath.c_str()) << m_Latest->File).str();
    push_window("Preparing Game");
}

void cScreenMainMenu::load_game()
{
    if(m_Latest) push_window("Load Game");
}

cScreenMainMenu::sContinueCard cScreenMainMenu::continue_card() const
{
    sContinueCard card;
    if (!m_Latest) {
        card.title = "No game to continue yet";
        card.facts = "Start a new game. It saves itself each time you press Next Week.";
        return card;
    }
    card.title = "Your last game";
    {
        const sSaveData& data = m_Latest->Data;
        // a save made by an older version, or one that could not be read, has no buildings
        if (data.Buildings > 0) {
            if (!data.Name.empty()) card.title = data.Name;
            card.facts = "Week " + std::to_string(data.WeeksPlayed + 1) + " \xC2\xB7 " + gold_text(data.Money) + " gold \xC2\xB7 " +
                         count(data.Buildings, "building", "buildings");
            if (data.Girls >= 0) card.facts += " \xC2\xB7 " + count(data.Girls, "girl", "girls");
        }
        std::string when = describe_save_time(data.LastSaveTime, m_Now);
        if (!when.empty()) card.saved = (m_Latest->File == "autosave.gam" ? "Autosaved " : "Saved by you ") + when;
    }
    return card;
}
