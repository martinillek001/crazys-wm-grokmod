/*
 * Copyright 2023, The Pink Petal Development Team.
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
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cBuilding.h"

cScreenGameMenu::cScreenGameMenu() = default;

void cScreenGameMenu::setup_callbacks()
{
    SetButtonCallback(m_QuitBtn_id, [this]() {
        input_confirm([this]() {
            pop_to_window("Main Menu");
        }, "Leave this game and go to the main menu? What you did since the last save is lost.", "Leave", true);
    });

    SetButtonCallback(m_SaveBtn_id, [this]() {
        const bool saved = SaveGame();
        pop_window();
        if (saved) push_notice("Game saved", COLOR_POSITIVE);
    });

    SetButtonCallback(m_SaveAsBtn_id, [this]() {
        // a game of an older version has no name of its own yet
        const std::string current = g_Game->save_name().empty() ? g_Game->buildings().get_building(0).name() : g_Game->save_name();
        input_string([this](const std::string& name) {
            // nothing but blanks is no name
            if (name.find_first_not_of(' ') == std::string::npos) return;
            if (!save_exists(name)) {
                save_as(name);
                return;
            }
            input_choice("There is a saved game '" + save_file_name(name) + "' already. Do you want to replace it?",
                         {"No, keep it", "Yes, replace it"}, [this, name](int answer) {
                if (answer == 1) save_as(name);
            });
        }, current, "Under which name do you save the game?");
    });
}

void cScreenGameMenu::save_as(const std::string& name)
{
    const bool saved = SaveGameAs(name);
    // the question whether to replace a saved game is still open above the menu
    pop_to_window(this->name());
    pop_window();
    if (saved) push_notice("Game saved as '" + g_Game->save_name() + "'", COLOR_POSITIVE);
}

void cScreenGameMenu::init(bool back)
{
    Focused();
}

std::shared_ptr<cInterfaceWindow> screens::cInGameMenuBase::create() {
    return std::make_shared<cScreenGameMenu>();
}
