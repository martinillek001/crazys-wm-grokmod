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

#ifndef WM_CMENUPANEL_H
#define WM_CMENUPANEL_H

#include <memory>
#include <vector>

class CGraphics;
class cUIWidget;

/// Draws the widgets of a menu screen with a dark panel between its picture and the rest, so that the texts and
/// buttons can be read on any picture. `panel` is an empty text widget that marks where the panel goes; it is hidden.
/// The panel goes over the widget `background` (the picture).
void draw_over_menu_panel(const CGraphics& gfx, const std::vector<std::unique_ptr<cUIWidget>>& widgets,
                          const cUIWidget* background, cUIWidget* panel);

#endif //WM_CMENUPANEL_H
