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

#include "interface/cTooltip.h"
#include "interface/cNineSlice.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include <algorithm>

namespace {
    // Sizes in layout pixels of the UI kit (see cTheme::ui_scale)
    constexpr int PADDING_X = 14;
    constexpr int PADDING_Y = 11;
    constexpr int MAX_WIDTH = 330;
    constexpr int BLOCK_GAP = 5;
    constexpr int KEY_GAP = 6;
    constexpr int OFFSET_X = 16;
    constexpr int OFFSET_Y = 20;
    constexpr int TITLE_SIZE = 15;
    constexpr int BODY_SIZE = 14;
    constexpr int HINT_SIZE = 13;

    // Colours of the UI kit. The tooltip box is always dark, so these do not depend on the colour scheme,
    // but a scheme can still change them.
    const sColor TITLE_COLOR{0xF2, 0xEC, 0xE4};
    const sColor BODY_COLOR{0xB9, 0xAF, 0xC2};
    const sColor HINT_COLOR{0x9A, 0x8F, 0xA5};
    const sColor KEY_COLOR{0xD9, 0xA4, 0x41};
    const sColor BACKGROUND_COLOR{0x14, 0x11, 0x1A};

    cFont make_font(CGraphics& gfx, const std::string& file, int size, const sColor& color) {
        cFont font = gfx.LoadFont(file, size);
        font.SetColor(color);
        return font;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  cTooltipTimer
// ---------------------------------------------------------------------------------------------------------------------

void cTooltipTimer::Hover(const void* widget, int mouse_x, int mouse_y, std::uint32_t now) {
    if(widget != m_Widget) {
        m_Widget = widget;
        m_Since = now;
        m_Dismissed = false;
        m_AnchorX = mouse_x;
        m_AnchorY = mouse_y;
        return;
    }

    // until it shows, the tooltip follows the mouse; afterwards it stays where it is
    if(m_Widget && !m_Dismissed && !IsVisible(now)) {
        m_AnchorX = mouse_x;
        m_AnchorY = mouse_y;
    }
}

void cTooltipTimer::Dismiss() {
    m_Dismissed = true;
}

void cTooltipTimer::Reset() {
    m_Widget = nullptr;
    m_Dismissed = false;
}

bool cTooltipTimer::IsVisible(std::uint32_t now) const {
    return m_Widget != nullptr && !m_Dismissed && (now - m_Since) >= m_Delay;
}

SDL_Rect place_tooltip(int mouse_x, int mouse_y, int w, int h, int screen_w, int screen_h, int offset_x, int offset_y) {
    int x = mouse_x + offset_x;
    if(x + w > screen_w) {
        x = mouse_x - offset_x / 2 - w;
    }
    int y = mouse_y + offset_y;
    if(y + h > screen_h) {
        y = mouse_y - offset_y / 2 - h;
    }
    x = std::max(0, std::min(x, screen_w - w));
    y = std::max(0, std::min(y, screen_h - h));
    return SDL_Rect{x, y, w, h};
}

// ---------------------------------------------------------------------------------------------------------------------
//  cTooltipView
// ---------------------------------------------------------------------------------------------------------------------

cTooltipView::cTooltipView(CGraphics& gfx, const cTheme& theme, cUIKit& kit) :
    m_GFX(&gfx), m_Theme(&theme), m_Kit(&kit),
    m_TitleFont(make_font(gfx, theme.ui_font(EFontWeight::SEMIBOLD), theme.ui_px(TITLE_SIZE),
                          theme.get_color("TooltipTitle", TITLE_COLOR))),
    m_BodyFont(make_font(gfx, theme.ui_font(EFontWeight::REGULAR), theme.ui_px(BODY_SIZE),
                         theme.get_color("TooltipText", BODY_COLOR))),
    m_HintFont(make_font(gfx, theme.ui_font(EFontWeight::REGULAR), theme.ui_px(HINT_SIZE),
                         theme.get_color("TooltipHint", HINT_COLOR))),
    m_KeyFont(make_font(gfx, theme.ui_font(EFontWeight::SEMIBOLD), theme.ui_px(HINT_SIZE),
                        theme.get_color("TooltipKey", KEY_COLOR)))
{
}

void cTooltipView::prepare(const sTooltipContent& content) {
    m_Content = content;
    m_Prepared = true;
    m_Pieces.clear();

    const int pad_x = m_Theme->ui_px(PADDING_X);
    const int pad_y = m_Theme->ui_px(PADDING_Y);
    const int gap = m_Theme->ui_px(BLOCK_GAP);
    const int max_text = m_Theme->ui_px(MAX_WIDTH) - 2 * pad_x;

    int y = pad_y;
    int widest = 0;
    bool first = true;

    auto add_text = [&](const cFont& font, const std::string& text) {
        if(text.empty()) return;
        if(!first) y += gap;
        first = false;
        for(auto& line : font.break_lines(text, max_text)) {
            if(!line.empty()) {
                cSurface rendered = font.RenderText(line);
                if(rendered) {
                    widest = std::max(widest, rendered.GetWidth());
                    m_Pieces.push_back({std::move(rendered), pad_x, y});
                }
            }
            y += font.GetFontLineSkip();
        }
    };

    add_text(m_TitleFont, content.title);
    add_text(m_BodyFont, content.body);

    if(!content.shortcut.empty()) {
        if(!first) y += gap;
        int x = pad_x;
        cSurface label = m_HintFont.RenderText("Shortcut:");
        if(label) {
            x += label.GetWidth() + m_Theme->ui_px(KEY_GAP);
            m_Pieces.push_back({std::move(label), pad_x, y});
        }
        cSurface key = m_KeyFont.RenderText(content.shortcut);
        if(key) {
            int key_x = x;
            x += key.GetWidth();
            m_Pieces.push_back({std::move(key), key_x, y});
        }
        widest = std::max(widest, x - pad_x);
        y += m_HintFont.GetFontLineSkip();
    }

    m_Width = widest + 2 * pad_x;
    m_Height = y + pad_y;
}

SDL_Rect cTooltipView::Layout(const sTooltipContent& content, int mouse_x, int mouse_y) {
    if(!m_Prepared || content != m_Content) {
        prepare(content);
    }
    return place_tooltip(mouse_x, mouse_y, m_Width, m_Height, m_GFX->GetWidth(), m_GFX->GetHeight(),
                         m_Theme->ui_px(OFFSET_X), m_Theme->ui_px(OFFSET_Y));
}

void cTooltipView::Draw(const sTooltipContent& content, int mouse_x, int mouse_y) {
    if(content.empty()) return;
    SDL_Rect box = Layout(content, mouse_x, mouse_y);
    float scale = m_Theme->ui_scale();

    if(const cNineSlice& shadow = m_Kit->get("shadow_e2_r8")) {
        shadow.Draw(box.x, box.y, box.w, box.h, scale);
    }
    if(const cNineSlice& background = m_Kit->get("tooltip")) {
        background.Draw(box.x, box.y, box.w, box.h, scale);
    } else {
        // a theme without the UI kit still gets a readable box
        m_GFX->CreateSurface(box.w, box.h, BACKGROUND_COLOR).DrawSurface(box.x, box.y);
    }

    for(auto& piece : m_Pieces) {
        piece.surface.DrawSurface(box.x + piece.x, box.y + piece.y);
    }
}
