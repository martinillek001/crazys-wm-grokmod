/*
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


#ifndef WM_SCREENTESTGAME_H
#define WM_SCREENTESTGAME_H

// A game whose screens a test can look at and click on, without a window.

#include "ReadScreen.h"
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "PageProbe.h"
#include <cstdlib>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <SDL3/SDL.h>
#include "InterfaceProcesses.h"
#include "cNameList.h"
#include "cRng.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cGameWindow.h"
#include "screens/cGirlSheet.h"
#include "screens/cRmlScreen.h"
#include "screens/cHud.h"
#include "widgets/cTextItem.h"

extern cRng g_Dice;
extern cNameList g_GirlNameList, g_BoysNameList, g_SurnameList;

namespace test_game {
    /// The names of the game while it lives: without them all girls have the same one.
    struct sNames {
        sNames() { LoadNames(); }
        ~sNames() {
            g_GirlNameList = girls;
            g_BoysNameList = boys;
            g_SurnameList = surnames;
        }
        const cNameList girls = g_GirlNameList, boys = g_BoysNameList, surnames = g_SurnameList;
    };

    /// What her sheet says about a line of the arena.
    inline std::string sheet(sGirl& girl, const std::string& label) {
        for (const auto& page : build_girl_sheet(girl).pages) {
            for (const auto& section : page.sections) {
                if (section.title != "Arena") continue;
                for (const auto& row : section.rows) if (row.label == label) return row.value;
            }
        }
        return "";
    }

    /// With WM_UI_SHOTS=<folder> save() writes pictures of the screens there.
    struct sScreens {
        sScreens(int width, int height) : width(width), height(height) {
            g_Dice.seed(41);
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetHud(std::make_shared<cHud>());
            ok = true;
        }
        ~sScreens() {
            if (ok) ShutdownInterface();
        }

        void open(const std::shared_ptr<cInterfaceWindowXML>& window, cBuilding& building) {
            window->SetHasHud(true);
            screen = window.get();
            window_manager().SetActiveBuilding(&building);
            if (known.insert(window->name()).second) window_manager().add_window(window);
            window_manager().PopAll();
            window_manager().push(window->name());
            window_manager().UpdateCurrent();
        }
        cUIWidget* widget(const std::string& name) {
            auto* w = screen->GetWidget(screen->get_id(name));
            REQUIRE_MESSAGE(w, name);
            return w;
        }
        std::string text(const std::string& name) { return dynamic_cast<cTextItem*>(widget(name))->GetText(); }
        void click(const std::string& name) {
            auto* w = widget(name);
            const int x = w->GetXPos() + w->GetWidth() / 2, y = w->GetYPos() + w->GetHeight() / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        /// The document of a screen that has one.
        cPageProbe page() { return cPageProbe(dynamic_cast<cRmlScreen&>(*screen).page()); }
        /// These parts of the document are shown, inside of the window.
        void inside(std::initializer_list<const char*> parts) {
            for (const char* what : parts) {
                CAPTURE(what);
                const SDL_Rect at = page().area(what);
                CHECK(at.w > 0);
                CHECK(at.h > 0);
                CHECK(at.x + at.w <= width);
                CHECK(at.y + at.h <= height);
            }
        }
        void press(SDL_Keycode key) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, SDL_KMOD_NONE};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
        }
        void choose(int option) {
            window_manager().UpdateCurrent();
            for (int i = 0; i <= option; ++i) press(SDLK_DOWN);
            press(SDLK_RETURN);
            for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        }
        void read_message() {
            press(SDLK_RETURN);
            for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        }
        /// Every text fits its box and nothing is outside of the window.
        void check_texts(std::initializer_list<const char*> names) {
            for (const char* name : names) {
                CAPTURE(name);
                auto* w = widget(name);
                CHECK(w->GetXPos() + w->GetWidth() <= width);
                CHECK(w->GetYPos() + w->GetHeight() <= height);
                if (auto* item = dynamic_cast<cTextItem*>(w)) {
                    CAPTURE(item->GetText());
                    CHECK(item->HeightTotal() <= item->GetHeight());
                }
            }
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = read_screen(renderer);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + "_" + std::to_string(width) + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        const sNames names_of_the_game;
        sHeadlessGame game;
        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        std::set<std::string> known;
        cInterfaceWindowXML* screen = nullptr;
    };
}

#endif // WM_SCREENTESTGAME_H
