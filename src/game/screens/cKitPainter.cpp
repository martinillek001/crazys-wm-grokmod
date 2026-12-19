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
#include "cKitPainter.h"
#include <algorithm>
#include <sstream>
#include "interface/CGraphics.h"
#include "interface/cNineSlice.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"

namespace {
    const char* const ELLIPSIS = "\xE2\x80\xA6";
    // the kit's buttons, as cButton draws them
    constexpr int BUTTON_FONT[] = {14, 15, 16};     // S, M, L
    constexpr int BUTTON_ICON[] = {16, 20, 20};
    constexpr int BUTTON_PADDING[] = {10, 14, 16};
    constexpr int BUTTON_GAP = 6;
    const sColor PRIMARY_LABEL{0x14, 0x11, 0x1A};
    const sColor DISABLED_LABEL{0x9A, 0x8F, 0xA5};

    const char* size_suffix(EButtonSize size) {
        switch (size) {
            case EButtonSize::S: return "s";
            case EButtonSize::M: return "m";
            default:             return "l";
        }
    }
    const char* look_name(EKitButton look) {
        switch (look) {
            case EKitButton::PRIMARY: return "primary";
            case EKitButton::GHOST:   return "ghost";
            default:                  return "secondary";
        }
    }
}

const cTheme& kit_theme() { return window_manager().GetTheme(); }
int kit_px(int layout_px) { return kit_theme().ui_px(layout_px); }

cKitClip::cKitClip(const SDL_Rect& r) : m_Renderer(window_manager().GetGraphics().GetRenderer()) {
    m_Had = SDL_RenderIsClipEnabled(m_Renderer);
    SDL_RenderGetClipRect(m_Renderer, &m_Previous);
    SDL_Rect clip = r;
    if (m_Had) SDL_IntersectRect(&r, &m_Previous, &clip);
    SDL_RenderSetClipRect(m_Renderer, &clip);
}

cKitClip::~cKitClip() { SDL_RenderSetClipRect(m_Renderer, m_Had ? &m_Previous : nullptr); }

cKitPainter::cKitPainter() = default;
cKitPainter::~cKitPainter() = default;

void cKitPainter::BeginFrame() {
    if (m_TextCache.size() > 1000) m_TextCache.clear();
    if (m_FitCache.size() > 1000) m_FitCache.clear();
}

cFont& cKitPainter::Font(EFontWeight weight, int size) {
    const std::string file = kit_theme().ui_font(weight);
    const int pixels = std::max(6, kit_px(size));
    std::string key = file + "#" + std::to_string(pixels);
    auto found = m_Fonts.find(key);
    if (found != m_Fonts.end()) return *found->second;
    auto font = std::make_unique<cFont>(window_manager().GetGraphics().LoadFont(file, pixels));
    cFont& result = *font;
    m_Fonts.emplace(std::move(key), std::move(font));
    return result;
}

cFont& cKitPainter::Heading(int size) {
    const std::string file = kit_theme().heading_font();
    const int pixels = std::max(6, kit_px(size));
    std::string key = file + "#" + std::to_string(pixels);
    auto found = m_Fonts.find(key);
    if (found != m_Fonts.end()) return *found->second;
    auto font = std::make_unique<cFont>(window_manager().GetGraphics().LoadFont(file, pixels));
    cFont& result = *font;
    m_Fonts.emplace(std::move(key), std::move(font));
    return result;
}

cSurface& cKitPainter::Text(const std::string& value, cFont& font, const sColor& color) {
    std::ostringstream key;
    key << &font << '/' << (int)color.r << ',' << (int)color.g << ',' << (int)color.b << '/' << value;
    auto found = m_TextCache.find(key.str());
    if (found != m_TextCache.end()) return found->second;
    cSurface& surface = m_TextCache[key.str()];
    if (!value.empty()) {
        font.SetColor(color);
        surface = font.RenderText(value);
    }
    return surface;
}

const std::string& cKitPainter::Fit(const std::string& value, cFont& font, int width) {
    std::ostringstream key;
    key << &font << '/' << width << '/' << value;
    auto found = m_FitCache.find(key.str());
    if (found != m_FitCache.end()) return found->second;
    std::string& result = m_FitCache[key.str()];
    int w = 0, h = 0;
    font.GetSize(value, w, h);
    if (w <= width || value.empty()) {
        result = value;
        return result;
    }
    // the longest start that fits with the ellipsis, cut between whole UTF-8 characters
    std::size_t lo = 0;
    std::size_t hi = value.size();
    while (lo < hi) {
        std::size_t mid = (lo + hi + 1) / 2;
        while (mid > 0 && mid < value.size() && ((unsigned char)value[mid] & 0xC0) == 0x80) --mid;
        if (mid <= lo) { hi = lo; break; }
        font.GetSize(value.substr(0, mid) + ELLIPSIS, w, h);
        if (w <= width) lo = mid; else hi = mid - 1;
    }
    std::string start = value.substr(0, lo);
    while (!start.empty() && start.back() == ' ') start.pop_back();
    result = start.empty() ? std::string() : start + ELLIPSIS;
    return result;
}

int cKitPainter::Width(const std::string& value, cFont& font) {
    if (value.empty()) return 0;
    int w = 0, h = 0;
    font.GetSize(value, w, h);
    return w;
}

int cKitPainter::DrawText(const std::string& value, cFont& font, const sColor& color, int x, int y) {
    cSurface& surface = Text(value, font, color);
    if (!surface) return 0;
    surface.DrawSurface(x, y);
    return surface.GetWidth();
}

int cKitPainter::DrawTextRight(const std::string& value, cFont& font, const sColor& color, int right, int y) {
    cSurface& surface = Text(value, font, color);
    if (!surface) return 0;
    surface.DrawSurface(right - surface.GetWidth(), y);
    return surface.GetWidth();
}

int cKitPainter::DrawTextMid(const std::string& value, cFont& font, const sColor& color, int x, int mid) {
    cSurface& surface = Text(value, font, color);
    if (!surface) return 0;
    surface.DrawSurface(x, mid - surface.GetHeight() / 2);
    return surface.GetWidth();
}

int cKitPainter::DrawTextRightMid(const std::string& value, cFont& font, const sColor& color, int right, int mid) {
    cSurface& surface = Text(value, font, color);
    if (!surface) return 0;
    surface.DrawSurface(right - surface.GetWidth(), mid - surface.GetHeight() / 2);
    return surface.GetWidth();
}

void cKitPainter::Fill(const SDL_Rect& r, const sColor& color) {
    if (r.w <= 0 || r.h <= 0) return;
    window_manager().GetGraphics().FillRect(r, color);
}

void cKitPainter::FillAlpha(const SDL_Rect& r, const sColor& color, std::uint8_t alpha) {
    if (r.w <= 0 || r.h <= 0) return;
    SDL_Renderer* renderer = window_manager().GetGraphics().GetRenderer();
    SDL_BlendMode mode;
    SDL_GetRenderDrawBlendMode(renderer, &mode);
    Uint8 cr, cg, cb, ca;
    SDL_GetRenderDrawColor(renderer, &cr, &cg, &cb, &ca);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(renderer, &r);
    SDL_SetRenderDrawColor(renderer, cr, cg, cb, ca);
    SDL_SetRenderDrawBlendMode(renderer, mode);
}

void cKitPainter::Outline(const SDL_Rect& r, const sColor& color, int thickness) {
    Fill(SDL_Rect{r.x, r.y, r.w, thickness}, color);
    Fill(SDL_Rect{r.x, r.y + r.h - thickness, r.w, thickness}, color);
    Fill(SDL_Rect{r.x, r.y, thickness, r.h}, color);
    Fill(SDL_Rect{r.x + r.w - thickness, r.y, thickness, r.h}, color);
}

void cKitPainter::Panel(const SDL_Rect& r, const char* look) {
    if (r.w <= 0 || r.h <= 0) return;
    if (const cNineSlice& panel = window_manager().GetUIKit().get(look)) {
        panel.Draw(r.x, r.y, r.w, r.h, kit_theme().ui_scale());
    } else {
        Fill(r, kit_color::BG_900);
    }
}

void cKitPainter::Icon(const std::string& name, int x, int y, int size, const sColor& color) {
    if (const cSurface& symbol = window_manager().GetUIKit().icon(name)) symbol.DrawTinted(x, y, size, size, color);
}

void cKitPainter::Bar(const SDL_Rect& r, float fraction, const sColor& color) {
    Fill(r, kit_color::TRACK);
    fraction = std::clamp(fraction, 0.f, 1.f);
    int w = (int)((float)r.w * fraction + 0.5f);
    // a value above nothing shows at least a sliver
    if (fraction > 0.f) w = std::max(w, std::min(r.w, std::max(2, r.h)));
    Fill(SDL_Rect{r.x, r.y, w, r.h}, color);
}

int cKitPainter::KeyWidth(const std::string& key) {
    const int h = kit_px(20);
    return std::max(h, Width(key, Font(EFontWeight::SEMIBOLD, 11)) + kit_px(10));
}

int cKitPainter::DrawKey(const std::string& key, int x, int y) {
    const int h = kit_px(20);
    const int w = KeyWidth(key);
    if (const cNineSlice& chip = window_manager().GetUIKit().get("input_normal")) {
        chip.Draw(x, y, w, h, kit_theme().ui_scale());
    }
    cSurface& label = Text(key, Font(EFontWeight::SEMIBOLD, 11), kit_color::TEXT_200);
    if (label) label.DrawSurface(x + (w - label.GetWidth()) / 2, y + (h - label.GetHeight()) / 2);
    return w;
}

int cKitPainter::ButtonWidth(const std::string& label, const std::string& icon, int height) {
    const EButtonSize size = button_size_for(height, kit_theme().ui_scale());
    const int i = (int)size;
    int w = 2 * kit_px(BUTTON_PADDING[i]) + Width(label, Font(EFontWeight::SEMIBOLD, BUTTON_FONT[i]));
    if (!icon.empty()) w += kit_px(BUTTON_ICON[i]) + (label.empty() ? 0 : kit_px(BUTTON_GAP));
    return w;
}

void cKitPainter::DrawButton(const SDL_Rect& r, const std::string& label, const std::string& icon, EKitButton look,
                             bool hover, bool pressed, bool disabled) {
    if (r.w <= 0 || r.h <= 0) return;
    const EButtonSize size = button_size_for(r.h, kit_theme().ui_scale());
    const int i = (int)size;
    const char* state = disabled ? "disabled" : pressed ? "pressed" : hover ? "hover" : "normal";
    const bool box = !(look == EKitButton::GHOST && (disabled || (!hover && !pressed)));
    if (box) {
        std::string name = std::string("btn_") + look_name(look) + "_" + state + "_" + size_suffix(size);
        if (const cNineSlice& image = window_manager().GetUIKit().get(name)) {
            image.Draw(r.x, r.y, r.w, r.h, kit_theme().ui_scale());
        }
    }
    const sColor color = disabled ? DISABLED_LABEL : look == EKitButton::PRIMARY ? PRIMARY_LABEL : kit_color::TEXT_100;
    cFont& font = Font(EFontWeight::SEMIBOLD, BUTTON_FONT[i]);
    const int padding = kit_px(BUTTON_PADDING[i]);
    const int icon_size = kit_px(BUTTON_ICON[i]);
    const int gap = kit_px(BUTTON_GAP);
    const bool with_icon = !icon.empty() && Width(label, font) + icon_size + gap + padding <= r.w;
    const std::string& shown = Fit(label, font, std::max(0, r.w - padding - (with_icon ? icon_size + gap : 0)));
    cSurface& text = Text(shown, font, color);
    const int text_w = text ? text.GetWidth() : 0;
    const int content = text_w + (with_icon ? icon_size + (text_w > 0 ? gap : 0) : 0);
    int x = r.x + (r.w - content) / 2;
    const int mid = r.y + r.h / 2 + (pressed ? std::max(1, kit_px(1)) : 0);
    if (with_icon) {
        Icon(icon, x, mid - icon_size / 2, icon_size, color);
        x += icon_size + gap;
    }
    if (text) text.DrawSurface(x, mid - text.GetHeight() / 2);
}
