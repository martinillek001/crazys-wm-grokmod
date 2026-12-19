/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "cMenuPanel.h"
#include "cKitPainter.h"
#include "interface/cInterfaceObject.h"

void draw_over_menu_panel(const CGraphics& gfx, const std::vector<std::unique_ptr<cUIWidget>>& widgets,
                          const cUIWidget* background, cUIWidget* panel) {
    if (panel && !panel->IsHidden()) panel->SetHidden(true);
    bool drawn = false;
    auto draw_panel = [&]() {
        if (drawn || !panel) return;
        drawn = true;
        cKitPainter kit;
        kit.Panel(SDL_Rect{panel->GetXPos(), panel->GetYPos(), panel->GetWidth(), panel->GetHeight()}, "card");
    };
    if (!background) draw_panel();
    for (auto& widget : widgets) {
        widget->Draw(gfx);
        if (widget.get() == background) draw_panel();
    }
    draw_panel();
}
