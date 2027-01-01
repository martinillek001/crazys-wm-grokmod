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

#include "interface/cToast.h"
#include "interface/cNineSlice.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/constants.h"
#include <algorithm>

namespace {
    // Sizes in layout pixels of the UI kit (see cTheme::ui_scale)
    constexpr int WIDTH = 380;
    constexpr int GAP = 10;
    constexpr int MARGIN = 24;
    constexpr int ICON_X = 14;
    constexpr int ICON_SIZE = 24;
    constexpr int TEXT_X = 50;
    constexpr int CLOSE_SIZE = 14;
    constexpr int CLOSE_RIGHT = 14;
    constexpr int TEXT_RIGHT = 38;
    constexpr int PADDING_Y = 12;
    constexpr int LINE_GAP = 2;
    constexpr int MIN_HEIGHT = 52;
    constexpr int MIN_HEIGHT_WITH_TEXT = 64;
    constexpr int TITLE_SIZE = 15;
    constexpr int TEXT_SIZE = 13;
    constexpr std::size_t CACHE_SIZE = 16;

    const sColor TITLE_COLOR{0xF2, 0xEC, 0xE4};
    const sColor TEXT_COLOR{0xB9, 0xAF, 0xC2};
    const sColor CLOSE_COLOR{0x9A, 0x8F, 0xA5};
    const sColor BACKGROUND_COLOR{0x1E, 0x19, 0x25};

    const char* kit_name(EToastKind kind) {
        switch (kind) {
            case EToastKind::SUCCESS: return "toast_success";
            case EToastKind::WARNING: return "toast_warning";
            case EToastKind::DANGER:  return "toast_danger";
            case EToastKind::INFO:    break;
        }
        return "toast_info";
    }

    cFont make_font(CGraphics& gfx, const std::string& file, int size, const sColor& color) {
        cFont font = gfx.LoadFont(file, size);
        font.SetColor(color);
        return font;
    }

    std::string trim(const std::string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return {};
        auto end = text.find_last_not_of(" \t\r\n");
        return text.substr(start, end - start + 1);
    }
}

const char* toast_icon(EToastKind kind) {
    switch (kind) {
        case EToastKind::SUCCESS: return "check";
        case EToastKind::WARNING: return "warning";
        case EToastKind::DANGER:  return "warning";
        case EToastKind::INFO:    break;
    }
    return "info";
}

sColor toast_color(EToastKind kind) {
    switch (kind) {
        case EToastKind::SUCCESS: return {0x4C, 0xBF, 0x82};
        case EToastKind::WARNING: return {0xEE, 0x8A, 0x3C};
        case EToastKind::DANGER:  return {0xEF, 0x6B, 0x6F};
        case EToastKind::INFO:    break;
    }
    return {0x6A, 0xA8, 0xE0};
}

EToastKind toast_kind_from_color(int color) {
    switch (color) {
        case COLOR_WARNING:  return EToastKind::WARNING;
        case COLOR_POSITIVE: return EToastKind::SUCCESS;
        default:             return EToastKind::INFO;
    }
}

sToast make_toast(EToastKind kind, const std::string& message) {
    std::string text = trim(message);
    auto line_end = text.find('\n');
    if (line_end == std::string::npos) {
        return sToast{kind, text, {}};
    }
    return sToast{kind, trim(text.substr(0, line_end)), trim(text.substr(line_end + 1))};
}

// ---------------------------------------------------------------------------------------------------------------------
//  cToastQueue
// ---------------------------------------------------------------------------------------------------------------------

std::uint32_t cToastQueue::duration(EToastKind kind) {
    switch (kind) {
        case EToastKind::WARNING: return 6000;
        case EToastKind::DANGER:  return 0;
        case EToastKind::INFO:
        case EToastKind::SUCCESS: break;
    }
    return 4000;
}

void cToastQueue::Push(sToast toast, std::uint32_t now) {
    for (auto& entry : m_Visible) {
        if (entry.toast == toast) {
            entry.since = now;
            return;
        }
    }
    if (std::find(m_Waiting.begin(), m_Waiting.end(), toast) != m_Waiting.end()) {
        return;
    }
    m_Waiting.push_back(std::move(toast));
    fill(now);
}

void cToastQueue::Update(std::uint32_t now, int hovered) {
    for (std::size_t i = 0; i < m_Visible.size(); ) {
        auto& entry = m_Visible[i];
        std::uint32_t limit = duration(entry.toast.kind);
        if (static_cast<int>(i) == hovered) {
            // reading it; the time starts when the mouse leaves
            entry.since = now;
        }
        if (limit != 0 && now - entry.since >= limit) {
            m_Visible.erase(m_Visible.begin() + i);
            if (hovered > static_cast<int>(i)) --hovered;
        } else {
            ++i;
        }
    }
    fill(now);
}

void cToastQueue::Close(std::size_t index, std::uint32_t now) {
    if (index >= m_Visible.size()) return;
    m_Visible.erase(m_Visible.begin() + index);
    fill(now);
}

void cToastQueue::Clear() {
    m_Visible.clear();
    m_Waiting.clear();
}

std::vector<sToast> cToastQueue::visible() const {
    std::vector<sToast> result;
    result.reserve(m_Visible.size());
    for (auto& entry : m_Visible) result.push_back(entry.toast);
    return result;
}

void cToastQueue::fill(std::uint32_t now) {
    while (m_Visible.size() < MAX_VISIBLE && !m_Waiting.empty()) {
        m_Visible.push_back(sEntry{std::move(m_Waiting.front()), now});
        m_Waiting.pop_front();
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  cToastLog
// ---------------------------------------------------------------------------------------------------------------------

void cToastLog::Add(sToast toast, std::string stamp) {
    ++m_Version;
    if (!m_Entries.empty() && m_Entries.front().toast == toast && m_Entries.front().stamp == stamp) {
        ++m_Entries.front().count;
        // seen before, but it came again
        if (m_Unread == 0) m_Unread = 1;
        return;
    }
    m_Entries.push_front(sToastLogEntry{std::move(toast), std::move(stamp), 1});
    if (m_Entries.size() > MAX_ENTRIES) m_Entries.pop_back();
    m_Unread = std::min(m_Unread + 1, m_Entries.size());
}

void cToastLog::MarkRead() {
    if (m_Unread == 0) return;
    m_Unread = 0;
    ++m_Version;
}

void cToastLog::Clear() {
    m_Entries.clear();
    m_Unread = 0;
    ++m_Version;
}

std::vector<SDL_Rect> layout_toasts(const std::vector<int>& heights, int width, int gap, int margin,
                                    int screen_w, int screen_h) {
    std::vector<SDL_Rect> result(heights.size());
    int bottom = screen_h - margin;
    for (std::size_t i = heights.size(); i-- > 0; ) {
        result[i] = SDL_Rect{screen_w - margin - width, bottom - heights[i], width, heights[i]};
        bottom -= heights[i] + gap;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
//  cToastView
// ---------------------------------------------------------------------------------------------------------------------

cToastView::cToastView(CGraphics& gfx, const cTheme& theme, cUIKit& kit) :
        m_GFX(&gfx), m_Theme(&theme), m_Kit(&kit),
        m_TitleFont(make_font(gfx, theme.ui_font(EFontWeight::SEMIBOLD), theme.ui_px(TITLE_SIZE),
                              theme.get_color("ToastTitle", TITLE_COLOR))),
        m_TextFont(make_font(gfx, theme.ui_font(EFontWeight::REGULAR), theme.ui_px(TEXT_SIZE),
                             theme.get_color("ToastText", TEXT_COLOR)))
{
    // prepare() hands out references into the cache, so it must never reallocate
    m_Cache.reserve(CACHE_SIZE);
}

const cToastView::sPrepared& cToastView::prepare(const sToast& toast) {
    for (auto& prepared : m_Cache) {
        if (prepared.toast == toast) return prepared;
    }
    if (m_Cache.size() >= CACHE_SIZE) {
        m_Cache.erase(m_Cache.begin());
    }

    sPrepared result{toast, {}, 0};
    const int text_x = m_Theme->ui_px(TEXT_X);
    const int max_width = m_Theme->ui_px(WIDTH) - text_x - m_Theme->ui_px(TEXT_RIGHT);

    int y = 0;
    auto add_text = [&](const cFont& font, const std::string& text) {
        for (auto& line : font.break_lines(text, max_width)) {
            if (!line.empty()) {
                cSurface rendered = font.RenderText(line);
                if (rendered) result.pieces.push_back({std::move(rendered), text_x, y});
            }
            y += font.GetFontLineSkip();
        }
    };
    add_text(m_TitleFont, toast.title);
    if (!toast.text.empty()) {
        if (y > 0) y += m_Theme->ui_px(LINE_GAP);
        add_text(m_TextFont, toast.text);
    }

    int min_height = m_Theme->ui_px(toast.text.empty() ? MIN_HEIGHT : MIN_HEIGHT_WITH_TEXT);
    result.height = std::max(min_height, y + 2 * m_Theme->ui_px(PADDING_Y));
    // centre the text vertically
    int offset = (result.height - y) / 2;
    for (auto& piece : result.pieces) piece.y += offset;

    m_Cache.push_back(std::move(result));
    return m_Cache.back();
}

std::vector<SDL_Rect> cToastView::Layout(const std::vector<sToast>& toasts, bool at_top) {
    std::vector<int> heights;
    heights.reserve(toasts.size());
    for (auto& toast : toasts) heights.push_back(prepare(toast).height);
    auto rects = layout_toasts(heights, m_Theme->ui_px(WIDTH), m_Theme->ui_px(GAP), m_Theme->ui_px(MARGIN),
                               m_GFX->GetWidth(), m_GFX->GetHeight());
    if (at_top && !rects.empty()) {
        int top = rects.front().y;
        for (auto& rect : rects) top = std::min(top, rect.y);
        for (auto& rect : rects) rect.y += m_Theme->hud_height() + m_Theme->ui_px(MARGIN) - top;
    }
    return rects;
}

std::vector<SDL_Rect> cToastView::Draw(const std::vector<sToast>& toasts, bool at_top) {
    auto rects = Layout(toasts, at_top);
    const float scale = m_Theme->ui_scale();
    const cNineSlice& shadow = m_Kit->get("shadow_e1_r8");
    const int icon_size = m_Theme->ui_px(ICON_SIZE);
    const int close_size = m_Theme->ui_px(CLOSE_SIZE);

    for (std::size_t i = 0; i < toasts.size(); ++i) {
        const sToast& toast = toasts[i];
        const SDL_Rect& box = rects[i];
        const sPrepared& prepared = prepare(toast);

        if (shadow) shadow.Draw(box.x, box.y, box.w, box.h, scale);
        if (const cNineSlice& background = m_Kit->get(kit_name(toast.kind))) {
            background.Draw(box.x, box.y, box.w, box.h, scale);
        } else {
            m_GFX->CreateSurface(box.w, box.h, BACKGROUND_COLOR).DrawSurface(box.x, box.y);
        }

        if (const cSurface& icon = m_Kit->icon(toast_icon(toast.kind))) {
            icon.DrawTinted(box.x + m_Theme->ui_px(ICON_X), box.y + (box.h - icon_size) / 2, icon_size, icon_size,
                            toast_color(toast.kind));
        }
        if (const cSurface& close = m_Kit->icon("close")) {
            close.DrawTinted(box.x + box.w - m_Theme->ui_px(CLOSE_RIGHT) - close_size, box.y + (box.h - close_size) / 2,
                             close_size, close_size, CLOSE_COLOR);
        }
        for (auto& piece : prepared.pieces) {
            piece.surface.DrawSurface(box.x + piece.x, box.y + piece.y);
        }
    }
    return rects;
}
