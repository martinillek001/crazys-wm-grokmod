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

// The menu during a game: saving, saving under another name, and leaving.

#include "doctest.h"
#include <filesystem>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "InterfaceProcesses.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "sConfig.h"
#include "screens/cScreenGameMenu.h"

extern cConfig cfg;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    struct sGameMenuUi : test_game::sScreens {
        explicit sGameMenuUi(int w = 1920, int h = 1080) : sScreens(w, h), old_saves(cfg.saves()) {
            std::filesystem::create_directory("gamemenu_tmp");
            cfg.set_value("folders.saves", std::string("gamemenu_tmp"));
            if (!ok) return;
            g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Golden Rose", BuildingType::BROTHEL});
            g_Game->save_name("Rose");
            for (const char* name : {"Main Menu", "Before", "Settings"}) {
                auto window = std::make_shared<cEmptyScreen>(name);
                window->SetHasHud(std::string(name) == "Before");
                window_manager().add_window(window);
            }
            menu = std::make_shared<cScreenGameMenu>();
            window_manager().add_window(menu);
            window_manager().PopAll();
            window_manager().push("Main Menu");
            window_manager().push("Before");
            open();
        }
        ~sGameMenuUi() {
            cfg.set_value("folders.saves", old_saves);
            std::filesystem::remove_all("gamemenu_tmp");
        }
        void open() { window_manager().push("Game Menu"); window_manager().UpdateCurrent(); }
        void settle() { for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent(); }
        void hit(SDL_Keycode key) { press(key); settle(); }
        std::string top() { return window_manager().GetWindow()->name(); }
        /// Answers the question for a name.
        void write(const std::string& name) {
            for (int i = 0; i < 30; ++i) { press(SDLK_END); press(SDLK_BACKSPACE); }
            window_manager().OnTextInput(name.c_str());
            hit(SDLK_RETURN);
        }
        std::string old_saves;
        std::shared_ptr<cScreenGameMenu> menu;
    };
}

TEST_CASE("game menu: fits the window and shows which game it is") {
    for (auto [w, h] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(w);
        sGameMenuUi ui(w, h);
        if (!ui.ok) return;
        test_game::cPageProbe page(ui.menu->page());
        const SDL_Rect card = page.area("#card"), last = page.area("#quit");
        CHECK(card.y >= 0);
        CHECK(card.y + card.h <= h);
        CHECK(last.y + last.h <= card.y + card.h);
        CHECK(page.text("#about") == g_Game->buildings().get_building(0).name() + " \xC2\xB7 week 1");
        CHECK(page.text("#saved") == "not saved yet");
        ui.save("game_menu");
    }
}

TEST_CASE("game menu: save, and save under another name") {
    sGameMenuUi ui;
    if (!ui.ok) return;
    test_game::cPageProbe page(ui.menu->page());
    page.click("#save");
    CHECK(ui.top() == "Before");
    CHECK(std::filesystem::exists("gamemenu_tmp/Rose.gam"));
    ui.open();
    CHECK(page.text("#saved") == "last saved just now");

    page.click("#save-as");
    ui.settle();
    ui.write("Harbour");
    CHECK(ui.top() == "Before");
    CHECK(g_Game->save_name() == "Harbour");
    CHECK(std::filesystem::exists("gamemenu_tmp/Harbour.gam"));

    // a name that is taken: asks first, and the safe answer keeps both
    ui.open();
    ui.hit(SDLK_A);
    ui.write("Rose");
    CHECK(ui.top() == "ModalWindow");
    ui.hit(SDLK_RETURN);
    CHECK(ui.top() == "Game Menu");
    CHECK(g_Game->save_name() == "Harbour");
    ui.hit(SDLK_A);
    ui.write("Rose");
    ui.press(SDLK_TAB);
    ui.hit(SDLK_RETURN);
    CHECK(ui.top() == "Before");
    CHECK(g_Game->save_name() == "Rose");
}

TEST_CASE("game menu: leaving asks first") {
    sGameMenuUi ui;
    if (!ui.ok) return;
    test_game::cPageProbe page(ui.menu->page());
    page.click("#main-menu");
    ui.settle();
    CHECK(ui.top() == "ModalWindow");
    ui.hit(SDLK_RETURN);
    CHECK(ui.top() == "Game Menu");
    ui.hit(SDLK_M);
    ui.press(SDLK_TAB);
    ui.hit(SDLK_RETURN);
    CHECK(ui.top() == "Main Menu");

    window_manager().push("Before");
    ui.open();
    ui.hit(SDLK_T);
    CHECK(ui.top() == "Settings");
    window_manager().Pop();
    ui.hit(SDLK_ESCAPE);
    CHECK(ui.top() == "Before");

    // quitting too
    ui.open();
    SDL_FlushEvent(SDL_EVENT_QUIT);
    page.click("#quit");
    ui.settle();
    CHECK_FALSE(SDL_HasEvent(SDL_EVENT_QUIT));
    ui.press(SDLK_TAB);
    ui.hit(SDLK_RETURN);
    CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
    SDL_FlushEvent(SDL_EVENT_QUIT);
}
