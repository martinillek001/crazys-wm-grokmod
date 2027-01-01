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
#ifndef WM_CKITPAINTER_H
#define WM_CKITPAINTER_H

#include <map>
#include <memory>
#include <string>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/cTheme.h"
#include "interface/sColor.h"

/// The colours of the kit, for screens that draw themselves.
namespace kit_color {
    inline const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    inline const sColor TEXT_200{0xD9, 0xD1, 0xDE};
    inline const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    inline const sColor TEXT_500{0x7C, 0x72, 0x86};
    inline const sColor BRASS{0xD9, 0xA4, 0x41};
    inline const sColor RULE{0x2E, 0x27, 0x36};
    inline const sColor BG_900{0x14, 0x11, 0x1A};
    inline const sColor ROW_BG{0x1E, 0x19, 0x25};
    inline const sColor ROW_HOVER_BG{0x27, 0x21, 0x2E};
    inline const sColor TRACK{0x2A, 0x24, 0x31};
    inline const sColor GAIN{0x4C, 0xBF, 0x82};
    inline const sColor LOSS{0xEF, 0x6B, 0x6F};
    inline const sColor WARN{0xEE, 0x8A, 0x3C};
    inline const sColor INFO{0x6A, 0xA8, 0xE0};
}

/// The theme of the window manager.
const cTheme& kit_theme();
/// Layout pixels (1920x1080) in screen pixels.
int kit_px(int layout_px);

/// Restricts drawing to a rectangle while it exists.
class cKitClip {
public:
    explicit cKitClip(const SDL_Rect& r);
    ~cKitClip();
    cKitClip(const cKitClip&) = delete;
    cKitClip& operator=(const cKitClip&) = delete;
private:
    SDL_Renderer* m_Renderer;
    SDL_Rect m_Previous{0, 0, 0, 0};
    bool m_Had = false;
};

/// How a button drawn by a screen looks: the kit's button images.
enum class EKitButton { PRIMARY, SECONDARY, GHOST };

/*!
 * \brief Draws with the kit: text, panels, bars, key chips and buttons, for screens that draw themselves.
 * \details Fonts and rendered texts are kept, so that drawing the same thing every frame costs nothing. Sizes are in
 * layout pixels, and grow or shrink with the screen like the rest of the kit.
 */
class cKitPainter {
public:
    cKitPainter();
    ~cKitPainter();

    /// Call at the start of each frame: it lets go of old texts when there are many.
    void BeginFrame();

    /// A font of the kit, `size` in layout pixels.
    cFont& Font(EFontWeight weight, int size);
    /// The heading font (Cinzel), `size` in layout pixels.
    cFont& Heading(int size);

    /// A text rendered in a colour; empty for an empty text. Valid until the next BeginFrame.
    cSurface& Text(const std::string& value, cFont& font, const sColor& color);
    /// The text cut to `width` pixels, with "..." at the end if it had to be cut.
    const std::string& Fit(const std::string& value, cFont& font, int width);
    int Width(const std::string& value, cFont& font);
    /// Draws a text with its top left at (x, y); returns its width.
    int DrawText(const std::string& value, cFont& font, const sColor& color, int x, int y);
    /// Draws a text right-aligned at `right`; returns its width.
    int DrawTextRight(const std::string& value, cFont& font, const sColor& color, int right, int y);
    /// Draws a text in the middle of its line: `mid` is the vertical middle.
    int DrawTextMid(const std::string& value, cFont& font, const sColor& color, int x, int mid);
    /// Draws a text right-aligned at `right`, in the middle of its line.
    int DrawTextRightMid(const std::string& value, cFont& font, const sColor& color, int right, int mid);

    void Fill(const SDL_Rect& r, const sColor& color);
    void FillAlpha(const SDL_Rect& r, const sColor& color, std::uint8_t alpha);
    void Outline(const SDL_Rect& r, const sColor& color, int thickness = 1);
    /// A nine-slice image of the kit, e.g. "panel" or "card"; falls back to a dark fill.
    void Panel(const SDL_Rect& r, const char* look = "panel");
    /// A kit icon, tinted.
    void Icon(const std::string& name, int x, int y, int size, const sColor& color);
    /// A thin bar: the track, and `fraction` (0 to 1) of it in a colour.
    void Bar(const SDL_Rect& r, float fraction, const sColor& color);

    /// A key in a chip, e.g. "Esc". Returns its width; it is kit_px(20) high.
    int KeyWidth(const std::string& key);
    int DrawKey(const std::string& key, int x, int y);

    /// The width a button needs for its label and icon at a height.
    int ButtonWidth(const std::string& label, const std::string& icon, int height);
    void DrawButton(const SDL_Rect& r, const std::string& label, const std::string& icon, EKitButton look,
                    bool hover, bool pressed, bool disabled = false);

private:
    std::map<std::string, std::unique_ptr<cFont>> m_Fonts;
    std::map<std::string, cSurface> m_TextCache;
    std::map<std::string, std::string> m_FitCache;
};

#endif //WM_CKITPAINTER_H
