/*
 * Copyright 2021-2023, The Pink Petal Development Team.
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

#ifndef WM_CTHEME_H
#define WM_CTHEME_H

#include <string>
#include "utils/lookup.h"
#include "sColor.h"

/// Weights of the interface font.
enum class EFontWeight {
    REGULAR, MEDIUM, SEMIBOLD, BOLD
};

class cTheme {
public:
    const std::string& image_dir() const;

    std::string normal_font() const;
    /// The font of the new interface (Inter) in the given weight. Falls back to `normal_font()` if the file is missing.
    std::string ui_font(EFontWeight weight = EFontWeight::REGULAR) const;
    /// The font for titles (Cinzel). Falls back to `normal_font()` if the file is missing.
    std::string heading_font() const;

    /// Number of screen pixels in one layout pixel of the UI kit, whose sizes are given for a 1080 pixel high screen.
    /// It does not go below 0.875, so that text in tooltips and toasts stays readable on small screens.
    float ui_scale() const;
    /// Converts a size in kit layout pixels to screen pixels.
    int ui_px(int layout_px) const;

    void load(std::string source);
    void set_screen_size(int width, int height);

    /// Height of the HUD bar at the top of the game screens: 56 kit layout pixels.
    int hud_height() const;

    std::string get_image(const std::string& dir, const std::string& filename) const;

    /// Tries to get the color for a UI element. If lookup is not found, fallback is returned
    sColor get_color(const std::string& lookup, const sColor& fallback) const;

private:
    std::string m_ImageDirectory;

    int m_ScreenWidth = 0;
    int m_ScreenHeight = 0;

    std::string m_Font;
    std::string m_UIFonts[4];
    std::string m_HeadingFont;

    id_lookup_t<sColor> m_Colors;
};

#endif //WM_CTHEME_H
