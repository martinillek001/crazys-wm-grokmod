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

#ifndef WM_PLAINOFFICE_H
#define WM_PLAINOFFICE_H

#include <map>
#include <string>
#include "interface/CGraphics.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"

namespace test_game {
    enum EPlainScreen { PLAIN_OFFICE, PLAIN_TOWN };

    /// A screen of a few buttons with the name of the office or the town, without any game behind it. Only for tests of what
    /// all windows share: the HUD, the keys, tooltips, toasts and the focus.
    class cPlainScreen : public cInterfaceWindow {
    public:
        explicit cPlainScreen(EPlainScreen kind) : cInterfaceWindow(kind == PLAIN_OFFICE ? "Player's Office" : "Town"), m_Kind(kind) {}
        void process() override {}
        int get_id(const std::string& name) const { return m_Ids.at(name); }
        cButton* button(const std::string& name) { return GetButton(get_id(name)); }

        void load(cWindowManager* root) override {
            cInterfaceWindow::load(root);
            if (m_Kind == PLAIN_OFFICE) {
                add("Turn Summary", "list", 1390, 18, 200, 40, "Weekly report", "What happened last week to your girls, buildings, gangs and rivals.");
                add("Settings", "settings", 1600, 18, 170, 40, "Game rules", "Change the rules of this game.");
                add("Menu", "menu", 1780, 18, 120, 40, "Game menu", "Save the game or quit to the main menu.");
                add("Gangs", "gangs", 28, 881, 120, 34, "Gangs", "Hire gangs and send them on missions.");
                add("Next Week", "next-week", 1546, 120, 240, 48, "End the week", "Your girls work.", EButtonStyle::PRIMARY);
                HideWidget(get_id("Next Week"), true);
            } else {
                add("Next Week", "next-week", 1546, 120, 240, 48, "End the week", "Your girls work.", EButtonStyle::PRIMARY);
                SetButtonHotKey(get_id("Next Week"), SDLK_N);
                add("Back", "back", 1588, 970, 281, 56, "Back", "");
                SetButtonHotKey(get_id("Back"), SDLK_ESCAPE);
                SetButtonCallback(get_id("Back"), [this]() { pop_window(); });
            }
        }

    private:
        /// At a place of a screen of 1920 x 1080, below the HUD bar if there is one.
        void add(const std::string& name, const char* icon, int x, int y, int w, int h, const char* title, const char* text,
                 EButtonStyle style = EButtonStyle::SECONDARY) {
            const int width = GetGraphics().GetWidth(), height = GetGraphics().GetHeight();
            const int top = HasHud() ? window_manager().GetTheme().hud_height() : 0;
            const int id = AddButton("", "", "", x * width / 1920, top + y * (height - top) / 1080, w * width / 1920, h * (height - top) / 1080);
            GetButton(id)->SetLabel(name, icon, style);
            SetWidgetTooltip(id, title, text);
            m_Ids[name] = id;
        }

        EPlainScreen m_Kind;
        std::map<std::string, int> m_Ids;
    };
}

#endif
