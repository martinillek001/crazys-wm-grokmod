/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "cRowDrag.h"
#include <algorithm>
#include <cstdlib>
#include "cKitPainter.h"
#include "interface/CGraphics.h"
#include "interface/cWindowManager.h"
#include "widgets/IListBox.h"

void cRowDrag::Press(IListBox* list, int side, int x, int y) {
    if (!list || list->IsHidden() || !list->IsOver(x, y) || list->HoveredRow() < 0) return;
    m_Side = side;
    m_Row = list->HoveredRow();
    m_StartX = m_X = x;
    m_StartY = m_Y = y;
    m_Active = false;
}

void cRowDrag::Start(int side, int row, int x, int y) {
    m_Side = side;
    m_Row = row;
    m_StartX = m_X = x;
    m_StartY = m_Y = y;
    m_Active = false;
}

void cRowDrag::Move(int x, int y) {
    if (m_Side < 0) return;
    m_X = x;
    m_Y = y;
    if (std::abs(x - m_StartX) + std::abs(y - m_StartY) > kit_px(12)) m_Active = true;
}

void cRowDrag::Cancel() {
    m_Side = -1;
    m_Row = -1;
    m_Active = false;
}

cRowDrag::sDrop cRowDrag::Release() {
    sDrop drop{m_Side, m_Row, m_Active && m_Side >= 0};
    Cancel();
    return drop;
}

bool cRowDrag::Contains(const SDL_Rect& r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

SDL_Rect cRowDrag::Around(const cUIWidget* a, const cUIWidget* b) {
    if (!a && !b) return SDL_Rect{0, 0, 0, 0};
    if (!a) a = b;
    if (!b) b = a;
    int x0 = std::min(a->GetXPos(), b->GetXPos());
    int y0 = std::min(a->GetYPos(), b->GetYPos());
    int x1 = std::max(a->GetXPos() + a->GetWidth(), b->GetXPos() + b->GetWidth());
    int y1 = std::max(a->GetYPos() + a->GetHeight(), b->GetYPos() + b->GetHeight());
    return SDL_Rect{x0, y0, x1 - x0, y1 - y0};
}

int cRowDrag::Moving(IListBox& list, int row) {
    bool in_selection = false;
    int count = list.HandleSelectedIndices([&](int id) { if (id == row) in_selection = true; });
    return in_selection ? count : 1;
}

void cRowDrag::SelectDragged(IListBox& list, int row) {
    bool in_selection = false;
    list.HandleSelectedIndices([&](int id) { if (id == row) in_selection = true; });
    if (!in_selection) list.SetSelectedID(row, true, true);
}

void cRowDrag::Draw(const SDL_Rect& target, bool over, const std::string& what, const std::string& hint) const {
    if (!Active()) return;
    cKitPainter kit;
    // the place to drop on
    const int pad = kit_px(6);
    SDL_Rect frame{target.x - pad, target.y - pad, target.w + 2 * pad, target.h + 2 * pad};
    kit.FillAlpha(frame, kit_color::BRASS, over ? 36 : 14);
    kit.Outline(frame, over ? kit_color::BRASS : kit_color::RULE, std::max(1, kit_px(over ? 3 : 1)));

    // what moves, at the mouse
    cFont& name_font = kit.Font(EFontWeight::SEMIBOLD, 16);
    cFont& hint_font = kit.Font(EFontWeight::REGULAR, 14);
    int w = std::max(kit.Width(what, name_font), kit.Width(hint, hint_font)) + kit_px(28);
    w = std::min(w, kit_px(420));
    const int h = kit_px(58);
    const CGraphics& gfx = window_manager().GetGraphics();
    const int x = std::max(0, std::min(m_X + kit_px(18), gfx.GetWidth() - w - kit_px(4)));
    const int y = std::max(0, std::min(m_Y + kit_px(14), gfx.GetHeight() - h - kit_px(4)));
    kit.Panel(SDL_Rect{x, y, w, h}, "popover");
    kit.DrawText(kit.Fit(what, name_font, w - kit_px(28)), name_font, kit_color::TEXT_100, x + kit_px(14), y + kit_px(8));
    kit.DrawText(kit.Fit(hint, hint_font, w - kit_px(28)), hint_font, over ? kit_color::BRASS : kit_color::TEXT_300,
                 x + kit_px(14), y + kit_px(32));
}
