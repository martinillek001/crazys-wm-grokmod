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

#ifndef WM_CRMLSCREEN_H
#define WM_CRMLSCREEN_H

#include <string>
#include "cGameWindow.h"
#include "widgets/cRmlPage.h"

/*!
 * \brief A screen that is laid out by a document of Resources/Interface/Rml instead of by widgets.
 *
 * The document fills the screen below the HUD bar. If it has an element with the id "picture", the picture of the girl
 * (see cGameWindow::UpdateImage) is shown there. Keys go to the document first while the player types or has marked
 * something with Tab, and then to the key callbacks of the screen.
 */
class cRmlScreen : public cGameWindow {
public:
    /// `name` is the name of the window, `file` the document.
    cRmlScreen(const char* name, std::string file);
    void load(cWindowManager* root) override;
    void process() override {}
    void OnKeyPress(sKeyPress key) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    cRmlPage& page() const { return *m_Page; }

protected:
    /// Binds the data and the actions of the document, and the keys of the screen.
    virtual void setup() = 0;
    /// A key that works wherever the focus is, except in a text field.
    void on_key(SDL_Keycode key, std::function<void()> action) { AddKeyCallback(key, std::move(action)); }
    /// Goes back to the screen before this one.
    void go_back();
    /// Puts the picture where the document has room for it. After a change of the layout.
    void place_picture();
    /// A picture of the menus (its name in Backdrops, without "_4_3" and ".jpg") that is behind the document, or nothing.
    /// The background of the document has to let it through, see menu.rcss.
    virtual std::string backdrop() const { return ""; }

private:
    void add_backdrop(const std::string& name);
    void set_ids() override {}
    std::string m_File;
    cRmlPage* m_Page = nullptr;
};

#endif
