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
    const std::string& directory() const;
    /// Where screens are looked up that the theme's own directory does not have yet. Empty if there is no fallback.
    const std::string& fallback_directory() const;
    /// The path of a screen file (such as "girl_details_screen.xml"): in the theme's directory if it is there, otherwise in
    /// the fallback directory. A theme can so replace the old screens one at a time.
    std::string screen_file(const std::string& file) const;
    const std::string& image_dir() const;
    int base_width() const;
    int base_height() const;
    int list_scroll() const;
    int text_scroll() const;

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
    /// Also picks the layouts: a theme with 4:3 layouts uses them on windows that are closer to 4:3 than to 16:9.
    void set_screen_size(int width, int height);

    /// Height of the HUD bar at the top of the game screens: 56 kit layout pixels.
    int hud_height() const;
    /// Makes calc_y and calc_h map the theme's base height onto `height` screen rows instead of the whole screen,
    /// and puts the layout's origin at the row `top`, e.g. so that a screen fits below the HUD. A height of 0 or
    /// less goes back to the whole screen. calc_y gives coordinates relative to the origin; add layout_top().
    void set_layout_area(int top, int height);
    int layout_top() const { return m_LayoutTop; }

    std::string get_image(const std::string& dir, const std::string& filename) const;

    /// Tries to get the color for a UI element. If lookup is not found, fallback is returned
    sColor get_color(const std::string& lookup, const sColor& fallback) const;

    // queries
    /// Calculate an x coordinate in screen space
    int calc_x(int relative_x) const;
    /// Calculate a y coordinate in screen space
    int calc_y(int relative_y) const;
    /// Calculate a width in screen space
    int calc_w(int relative_w) const;
    /// Calculate the height in screen space
    int calc_h(int relative_h) const;

private:
    std::string m_Directory;
    std::string m_FallbackDirectory;
    std::string m_Fallback169;
    std::string m_Fallback43;           ///< the 4:3 layouts, empty if the theme has none
    int m_Width169 = 1920;
    int m_Height169 = 1080;
    int m_Width43 = 1024;
    int m_Height43 = 768;
    std::string m_ImageDirectory;

    int m_BaseWidth;
    int m_BaseHeight;
    int m_ScreenWidth = 0;
    int m_ScreenHeight = 0;
    int m_LayoutTop = 0;
    int m_LayoutHeight = 0;     //!< 0: the whole screen

    int layout_height() const { return m_LayoutHeight > 0 ? m_LayoutHeight : m_ScreenHeight; }

    std::string m_Font;
    std::string m_UIFonts[4];
    std::string m_HeadingFont;

    int m_ListScroll;
    int m_TextScroll;

    id_lookup_t<sColor> m_Colors;
};

#endif //WM_CTHEME_H
