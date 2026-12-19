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

#include "include/interface/cTheme.h"
#include "utils/cKeyValueStore.h"
#include "utils/DirPath.h"
#include "CLog.h"
#include "utils/FileList.h"
#include <tinyxml2.h>
#include <algorithm>
#include <cmath>
#include "xml/util.h"
#include "xml/getattr.h"

namespace {
    struct sThemeData : public cSimpleKeyValue
    {
        explicit sThemeData(std::string filename);
    };
}

sThemeData::sThemeData(std::string filename) : cSimpleKeyValue("Entry", "Key", "Value") {
    using namespace IntWithBoundsFactoryFunctions;
    add_setting("list_scroll", "List Scroll", positive(3));
    add_setting("text_scroll", "Text Scroll", positive(3));
    add_setting("font", "Font", "comic.ttf");
    add_setting("ui-font", "UI Font", "Inter-Regular.ttf");
    add_setting("ui-font-medium", "UI Font Medium", "Inter-Medium.ttf");
    add_setting("ui-font-semibold", "UI Font Semibold", "Inter-SemiBold.ttf");
    add_setting("ui-font-bold", "UI Font Bold", "Inter-Bold.ttf");
    add_setting("heading-font", "Heading Font", "Cinzel-Bold.ttf");
    add_setting("directory", "Directory", "Screens-16-9");
    add_setting("fallback-directory", "Fallback Directory", "");
    add_setting("fallback-directory-4-3", "Fallback Directory for 4:3 windows", "");
    add_setting("width-4-3", "Width of the 4:3 layouts", positive(1024));
    add_setting("height-4-3", "Height of the 4:3 layouts", positive(768));
    add_setting("images", "Image Directory", "Default");
    add_setting("color-scheme", "Color Scheme", "DefaultColors.xml");
    add_setting("width", "Width", positive(1920));
    add_setting("height", "Height", positive(1080));

    DirPath source;
    source << "Resources" << "Interface" << std::move(filename) + ".xml";
    std::string filenamedef = source.c_str();
    pXMLDocument doc;
    g_LogFile.info( "engine", "Attempting to load config file: ",filenamedef );
    try {
        doc = LoadXMLDocument(filenamedef);
        auto root = doc->RootElement();
        if(root)
            load_xml(*root);
    } catch( std::runtime_error& error ) {
        g_LogFile.error("engine", "Could not load theme file, using defaults.");
        return;
    }
}

const std::string& cTheme::directory() const {
    return m_Directory;
}

const std::string& cTheme::fallback_directory() const {
    return m_FallbackDirectory;
}

std::string cTheme::screen_file(const std::string& file) const {
    DirPath own;
    own << "Resources" << "Interface" << m_Directory << file;
    if(own.exists() || m_FallbackDirectory.empty()) {
        return own.str();
    }
    DirPath fallback;
    fallback << "Resources" << "Interface" << m_FallbackDirectory << file;
    return fallback.str();
}

int cTheme::base_width() const {
    return m_BaseWidth;
}
int cTheme::base_height() const {
    return m_BaseHeight;
}

int cTheme::list_scroll() const {
    return m_ListScroll;
}

int cTheme::text_scroll() const {
    return m_TextScroll;
}

std::string cTheme::normal_font() const {
    return m_Font;
}

namespace {
    /// Finds a font file in Resources/Fonts. Returns an empty string if there is none.
    std::string find_font(const std::string& file) {
        if(file.empty()) return {};
        DirPath path;
        path << "Resources" << "Fonts" << file;
        if(path.exists()) return path.str();
        g_LogFile.warning("theme", "Font ", path.str(), " not found, using the theme's normal font instead.");
        return {};
    }
}

std::string cTheme::ui_font(EFontWeight weight) const {
    const std::string& font = m_UIFonts[static_cast<int>(weight)];
    return font.empty() ? m_Font : font;
}

std::string cTheme::heading_font() const {
    return m_HeadingFont.empty() ? m_Font : m_HeadingFont;
}

float cTheme::ui_scale() const {
    if(m_ScreenHeight <= 0) return 1.f;
    return std::max(0.875f, static_cast<float>(m_ScreenHeight) / 1080.f);
}

int cTheme::ui_px(int layout_px) const {
    return static_cast<int>(std::lround(layout_px * ui_scale()));
}

void cTheme::load(std::string source) {
    auto data = sThemeData(std::move(source));
    m_ListScroll = data.get_integer("list_scroll");
    m_TextScroll = data.get_integer("text_scroll");
    m_Directory = data.get_str("directory");
    m_FallbackDirectory = data.get_str("fallback-directory");
    m_BaseWidth = data.get_integer("width");
    m_BaseHeight = data.get_integer("height");
    m_Fallback169 = m_FallbackDirectory;
    m_Width169 = m_BaseWidth;
    m_Height169 = m_BaseHeight;
    m_Fallback43 = data.get_str("fallback-directory-4-3");
    m_Width43 = data.get_integer("width-4-3");
    m_Height43 = data.get_integer("height-4-3");
    m_Font = data.get_str("font");
    // a font from Resources/Fonts, or a path from the game's folder (the old themes use segoeui.ttf there)
    if(!m_Font.empty()) {
        DirPath bundled;
        bundled << "Resources" << "Fonts" << m_Font;
        if(bundled.exists()) m_Font = bundled.str();
    }
    m_UIFonts[static_cast<int>(EFontWeight::REGULAR)] = find_font(data.get_str("ui-font"));
    m_UIFonts[static_cast<int>(EFontWeight::MEDIUM)] = find_font(data.get_str("ui-font-medium"));
    m_UIFonts[static_cast<int>(EFontWeight::SEMIBOLD)] = find_font(data.get_str("ui-font-semibold"));
    m_UIFonts[static_cast<int>(EFontWeight::BOLD)] = find_font(data.get_str("ui-font-bold"));
    m_HeadingFont = find_font(data.get_str("heading-font"));
    m_ImageDirectory = data.get_str("images");

    // load interface colors
    try {
        DirPath dp = DirPath() << "Resources" << "Interface" << "ColorSchemes" << data.get_str("color-scheme");
        auto docInterfaceColors = LoadXMLDocument(dp.c_str());
        g_LogFile.log("theme", ELogLevel::NOTIFY, "Loading ", dp.str());
        const std::string& m_filename = dp.str();
        for (auto& el : IterateChildElements(*docInterfaceColors->RootElement())) {
            std::string tag = el.Value();
            if (tag == "Color") {
                try {
                    std::string name = GetStringAttribute(el, "Name");
                    sColor target{0, 0, 0};
                    GetColorAttribute(el, target);
                    m_Colors.emplace(name, target);
                } catch(std::runtime_error& error) {
                    g_LogFile.log("theme", ELogLevel::ERROR, "Could not load color definition from ", m_filename,
                                  "(", el.GetLineNum(), "): ", error.what());
                    continue;
                }
                // ItemRarity is loaded in sConfig.cpp
            }
        }
    } catch(std::runtime_error& error) {
        g_LogFile.log("theme", ELogLevel::ERROR, "Could not load interface colors: ", error.what());
        g_LogFile.log("theme", ELogLevel::NOTIFY, "Keeping Default InterfaceColors");
    }
}

void cTheme::set_screen_size(int width, int height) {
    m_ScreenWidth = width;
    m_ScreenHeight = height;
    if(m_Fallback43.empty() || width <= 0 || height <= 0) return;
    // 4:3 is 1.33 and 16:9 is 1.78; 16:10 (1.6) still gets the wide layouts
    const bool narrow = width * 100 < height * 155;
    m_FallbackDirectory = narrow ? m_Fallback43 : m_Fallback169;
    m_BaseWidth = narrow ? m_Width43 : m_Width169;
    m_BaseHeight = narrow ? m_Height43 : m_Height169;
}

sColor cTheme::get_color(const std::string& lookup, const sColor& fallback) const {
    auto found = m_Colors.find(lookup);
    if(found == m_Colors.end()) {
        g_LogFile.log("theme", ELogLevel::WARNING, "Color ", lookup, " missing in current theme.");
        return fallback;
    }
    return found->second;
}

int cTheme::calc_x(int relative_x) const {
    return (relative_x * m_ScreenWidth) / m_BaseWidth;
}

int cTheme::calc_y(int relative_y) const {
    return (relative_y * layout_height()) / m_BaseHeight;
}

int cTheme::calc_w(int relative_w) const {
    return (relative_w * m_ScreenWidth) / m_BaseWidth;
}

int cTheme::calc_h(int relative_h) const {
    return (relative_h * layout_height()) / m_BaseHeight;
}

int cTheme::hud_height() const {
    return ui_px(56);
}

void cTheme::set_layout_area(int top, int height) {
    if(height <= 0) {
        m_LayoutTop = 0;
        m_LayoutHeight = 0;
    } else {
        m_LayoutTop = top;
        m_LayoutHeight = height;
    }
}

const std::string& cTheme::image_dir() const {
    return m_ImageDirectory;
}

std::string cTheme::get_image(const std::string& dir, const std::string& filename) const {
    DirPath path;
    path << "Resources" << "Themes" << image_dir() << dir << filename;
    if(path.exists()) {
        return path;
    } else {
        DirPath fallback;
        fallback << "Resources" << "Themes" << "Default" << dir << filename;
        return fallback;
    }
}
