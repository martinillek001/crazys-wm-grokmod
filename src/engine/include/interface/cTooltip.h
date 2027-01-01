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

#ifndef WM_CTOOLTIP_H
#define WM_CTOOLTIP_H

#include <cstdint>
#include <string>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/sColor.h"
#include "interface/fwd.hpp"

class cUIKit;

/// The text of a tooltip.
struct sTooltipContent {
    std::string title;      ///< one short line, drawn bold
    std::string body;       ///< optional longer explanation
    std::string shortcut;   ///< optional name of the key that does the same

    bool empty() const { return title.empty() && body.empty() && shortcut.empty(); }
    bool operator==(const sTooltipContent& other) const {
        return title == other.title && body == other.body && shortcut == other.shortcut;
    }
    bool operator!=(const sTooltipContent& other) const { return !(*this == other); }
};

/*!
 * \brief Decides when a tooltip shows. It does not draw anything, so it can be tested on its own.
 * \details The tooltip appears once the mouse has stayed on the same widget for `delay` milliseconds, at the place
 * where the mouse was at that moment, and stays until the mouse leaves the widget. A click or a key press hides it
 * until the mouse goes to another widget.
 */
class cTooltipTimer {
public:
    explicit cTooltipTimer(std::uint32_t delay_ms = 300) : m_Delay(delay_ms) {}

    /// Reports the widget under the mouse (nullptr if there is none) at the time `now`, in milliseconds.
    void Hover(const void* widget, int mouse_x, int mouse_y, std::uint32_t now);
    /// Hides the tooltip until the mouse is on another widget.
    void Dismiss();
    /// Forgets the widget, for example because a window was opened or closed.
    void Reset();

    bool IsVisible(std::uint32_t now) const;

    /// The mouse position next to which the tooltip is drawn.
    int anchor_x() const { return m_AnchorX; }
    int anchor_y() const { return m_AnchorY; }

    void SetDelay(std::uint32_t delay_ms) { m_Delay = delay_ms; }
    std::uint32_t delay() const { return m_Delay; }

private:
    const void* m_Widget = nullptr;
    std::uint32_t m_Since = 0;
    std::uint32_t m_Delay;
    bool m_Dismissed = false;
    int m_AnchorX = 0;
    int m_AnchorY = 0;
};

/// Where a tooltip of the size `w` x `h` goes for the mouse at (`mouse_x`, `mouse_y`): `offset_x` right of and
/// `offset_y` below the cursor. Where it would leave the screen it goes to the other side of the cursor instead,
/// and it never starts outside the screen.
SDL_Rect place_tooltip(int mouse_x, int mouse_y, int w, int h, int screen_w, int screen_h, int offset_x, int offset_y);

/*!
 * \brief Draws tooltips: a dark box from the UI kit with a bold title, an explanation and the keyboard shortcut.
 * \details All sizes follow the UI kit (`cTheme::ui_scale`). The text is rendered again only when it changes.
 */
class cTooltipView {
public:
    cTooltipView(CGraphics& gfx, const cTheme& theme, cUIKit& kit);

    /// Draws `content` next to the mouse at (`mouse_x`, `mouse_y`).
    void Draw(const sTooltipContent& content, int mouse_x, int mouse_y);

    /// The rectangle, in screen pixels, of the tooltip `content` placed for the mouse at (`mouse_x`, `mouse_y`).
    SDL_Rect Layout(const sTooltipContent& content, int mouse_x, int mouse_y);

private:
    void prepare(const sTooltipContent& content);

    struct sPiece {
        cSurface surface;
        int x;
        int y;
    };

    CGraphics* m_GFX;
    const cTheme* m_Theme;
    cUIKit* m_Kit;

    cFont m_TitleFont;
    cFont m_BodyFont;
    cFont m_HintFont;
    cFont m_KeyFont;

    sTooltipContent m_Content;
    bool m_Prepared = false;
    std::vector<sPiece> m_Pieces;
    int m_Width = 0;
    int m_Height = 0;
};

#endif //WM_CTOOLTIP_H
