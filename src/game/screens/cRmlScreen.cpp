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
#include <algorithm>
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "widgets/cImageItem.h"

cRmlScreen::cRmlScreen(const char* name, std::string file) : cGameWindow(name), m_File(std::move(file)) {}

void cRmlScreen::load(cWindowManager* root) {
    cInterfaceWindow::load(root);
    if(const auto name = backdrop(); !name.empty()) add_backdrop(name);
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

/// A widget and not a picture of the document: SDL's software renderer leaves out pictures as large as the screen there.
void cRmlScreen::add_backdrop(const std::string& name) {
    const int w = GetGraphics().GetWidth(), h = GetGraphics().GetHeight();
    // windows closer to 4:3 than to 16:9 have a picture of their own
    const bool narrow = w * 2 < h * 3;
    const int ratio_w = narrow ? 4 : 16, ratio_h = narrow ? 3 : 9;
    // as large as needed to leave no edge free, in the middle
    const int width = std::max(w, (h * ratio_w + ratio_h - 1) / ratio_h);
    const int height = std::max(h, (width * ratio_h + ratio_w - 1) / ratio_w);
    AddImage("Backdrops", name + (narrow ? "_4_3.jpg" : ".jpg"), (w - width) / 2, (h - height) / 2, width, height, width, height);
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

