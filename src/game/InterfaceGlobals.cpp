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

#include <chrono>
#include "interface/sColor.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenItemManagement.h"
#include "screens/cScreenGirlDetails.h"
#include "screens/cScreenMainMenu.h"
#include "screens/cScreenLoadGame.h"
#include "screens/cScreenNewGame.h"
#include "screens/cScreenPreparingGame.h"
#include "screens/cScreenBuilding.h"
#include "screens/cScreenInfoTraits.h"
#include "screens/cScreenBuildingSetup.h"
#include "screens/cScreenGameConfig.h"
#include "screens/cScreenGameMenu.h"
#include "screens/cScreenSettings.h"
#include <tinyxml2.h>
#include "CLog.h"
#include "xml/util.h"
#include "sConfig.h"
#include "interface/cTheme.h"
#include "screens/ScreenBase.h"
#include "screens/cScreenPlayerOffice.h"
#include "screens/cHud.h"
#include "screens/cScreenDungeon.h"
#include "screens/cScreenPrison.h"
#include "screens/cScreenSlaveMarket.h"
#include "screens/cScreenTransfer.h"
#include "screens/cScreenGangs.h"
#include "screens/cScreenGallery.h"
#include "screens/cScreenGirls.h"
#include "screens/cScreenKit.h"
#include "screens/cScreenLeague.h"
#include "screens/cScreenRepertoire.h"
#include "screens/cScreenStable.h"
#include "screens/cScreenTown.h"
#include "screens/cScreenTurnSummary.h"

template<class T, class... Args>
T* load_window(const char* name, bool nonav /* = false*/, Args&&... args);

template<class T>
T* load_window(const char* name)
{
  return load_window<T>(name, false);
}

template<class T>
void load_window_easy(bool nonav)
{
    g_LogFile.log(ELogLevel::DEBUG, "Loading Window '", typeid(T).name(), '\'');
    auto window = T::create();
    if (!nonav) {
        register_global_nav_keys(*window);
        window->SetHasHud(true);
    }
    window_manager().add_window(std::move(window));
}

namespace {
    /// Game screens get the HUD bar; dialogs and the game rules of a new game do not.
    bool shows_hud(const char* name) {
        return std::string(name) != "GameSetup";
    }
}

void LoadInterface(const cConfig& cfg)
{
    using namespace screens;
    std::stringstream ss;
    std::string image; std::string text; std::string file;
    std::ifstream incol;

    g_LogFile.debug("interface", "Loading screens");
    auto start_time = std::chrono::steady_clock::now();

    // `J` Bookmark - Loading the screens
    load_window<cScreenPreparingGame>("Preparing Game", true);
    load_window<cScreenMainMenu>("Main Menu", true, cfg.saves());
    load_window<cScreenNewGame>("New Game", true);
    load_window<cScreenLoadGame>("Load Game", true, cfg.saves());
    load_window<cScreenSettings>("Settings", true);

    load_window<cScreenGirlDetails>("Girl Details");
    load_window<cScreenGangs>("Gangs");
    load_window<cScreenItemManagement>("Item Management");
    load_window<cScreenTransfer>("Transfer Screen");
    load_window<cScreenTurnSummary>("Turn Summary");
    load_window<cScreenGallery>("Gallery");

    load_window<cScreenGirls>("Girl Management");
    load_window<cScreenBuilding>("Building Management");
    load_window<cScreenDungeon>("Dungeon");
    load_window<cScreenTown>("Town");
    load_window<cScreenSlaveMarket>("Slave Market");
    load_window<cScreenBuildingSetup>("Building Setup");
    load_window<cScreenPrison>("Prison");
    load_window_easy<screens::cRivalGirlsScreenBase>(false);
    load_window<cScreenPlayerOffice>("Player's Office");
    load_window<cScreenRepertoire>("Repertoire");
    load_window<cScreenLeague>("League");
    load_window<cScreenKit>("Kit");
    load_window<cScreenStable>("Stable");
    load_window<cScreenInfoTraits>("Info Traits");
    load_window<cScreenGameMenu>("Game Menu", true);
    load_window<cScreenGameConfig>("GameSetup", false, false);
    load_window<cScreenGameConfig>("UserSettings", false, true);

    window_manager().SetHud(std::make_shared<cHud>());

    auto duration = std::chrono::steady_clock::now() - start_time;
    g_LogFile.debug("interface", "Loaded screens in ", std::chrono::duration_cast<std::chrono::milliseconds>(duration).count(), "ms");
}

template<class T, class... Args>
T* load_window(const char* name, bool nonav, Args&&... args)
{
    g_LogFile.log(ELogLevel::DEBUG, "Loading Window '", name, '\'');
    auto window = std::make_shared<T>(std::forward<Args>(args)...);
    auto result = window.get();
    if (!nonav) {
        register_global_nav_keys(*window);
        window->SetHasHud(shows_hud(name));
    }
    window->set_name(name);
    window_manager().add_window(std::move(window));
    return result;
}


void register_global_nav_keys(cInterfaceWindow& window) {
    window.AddKeyCallback(SDLK_F1, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Building Management");
        window_manager().push("Girl Management");
    });

    window.AddKeyCallback(SDLK_F2, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Gangs");
    });

    window.AddKeyCallback(SDLK_F3, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Dungeon");
    });

    window.AddKeyCallback(SDLK_F4, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Town");
        window_manager().push("Slave Market");
    });

    window.AddKeyCallback(SDLK_F5, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Item Management");
    });

    window.AddKeyCallback(SDLK_F6, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Transfer Screen");
    });

    window.AddKeyCallback(SDLK_F7, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Prison");
    });

    // the mayor and the bank are cards on the town map
    window.AddKeyCallback(SDLK_F8, []() { open_town_place("town_hall"); });
    window.AddKeyCallback(SDLK_F9, []() { open_town_place("bank"); });

    window.AddKeyCallback(SDLK_F10, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Town");
    });

    window.AddKeyCallback(SDLK_F11, []() {
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Turn Summary");
    });
    /*
    1-7: Select Brothel
    Tab: Cycle Brothel (Shitf: fwd / back)
    Esc: Back
    F5 Theatre
    e/F6 Arena
    F7 Centre
    c/F8 Clinic
    F9 Farm
    p/i Inventory
    F12 House
    u Building Setup
    */
}
