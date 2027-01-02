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

#include "cRmlScreen.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "widgets/cImageItem.h"

cRmlScreen::cRmlScreen(const char* name, std::string file) : cGameWindow(name), m_File(std::move(file)) {}

void cRmlScreen::load(cWindowManager* root) {
    cInterfaceWindow::load(root);
    auto page = std::make_unique<cRmlPage>(*root, this, int(NumWidgets()), m_File);
    m_Page = page.get();
    if(HasHud()) {
        const int top = root->GetTheme().hud_height();
        m_Page->SetPosition(0, top, m_Page->GetWidth(), m_Page->GetHeight() - top);
    }
    AddWidget(std::move(page));
    m_MainImageId = AddImage("", "", 0, 0, 1, 1, 1, 1);
    HideWidget(m_MainImageId, true);
    setup();
}

void cRmlScreen::go_back() { window_manager().Pop(); }

void cRmlScreen::place_picture() {
    const SDL_Rect place = m_Page->area("#picture");
    auto picture = GetImage(m_MainImageId);
    if(place.w <= 0) picture->hide();
    else picture->Place(place.x, place.y, place.w, place.h);
}

void cRmlScreen::OnKeyPress(sKeyPress key) {
    if(m_Page->HandleKey(key)) {
        MarkKeyHandled();
        return;
    }
    cGameWindow::OnKeyPress(key);
}

void cRmlScreen::TextInput(const char* text) { m_Page->HandleText(text); }

bool cRmlScreen::OnTabKey(bool backwards) { return m_Page->HandleTab(backwards); }

bool cRmlScreen::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const {
    return m_Page->GetTooltip(x, y, key, content);
}

