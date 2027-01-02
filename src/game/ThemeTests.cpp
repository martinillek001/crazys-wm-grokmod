/*
 * Tests for the theme of the interface: the only one, Default, with the OFL fonts and the dark colours of the UI kit.
 */

#include <set>
#include <string>
#include "doctest.h"
#include "sConfig.h"
#include "interface/cTheme.h"
#include "utils/DirPath.h"
#include "xml/util.h"
#include <tinyxml2.h>

namespace {
    std::set<std::string> colour_names(const char* scheme) {
        DirPath path;
        path << "Resources" << "Interface" << "ColorSchemes" << scheme;
        auto doc = LoadXMLDocument(path.str());
        std::set<std::string> names;
        for (auto& el : IterateChildElements(*doc->RootElement(), "Color")) {
            names.insert(el.Attribute("Name"));
        }
        return names;
    }

    bool ends_with(const std::string& text, const std::string& end) {
        return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
    }
}

TEST_CASE("the Default theme is the default") {
    CHECK(std::string(DEFAULT_THEME) == "Default");
    CHECK(is_theme_available("Default"));
    CHECK(fallback_theme() == "Default");
    // the old Light and Dark themes are gone
    for (const char* theme : {"Screens-16-9", "Dark-16-9", "Screens-4-3", "Dark-4-3"}) {
        CAPTURE(theme);
        CHECK_FALSE(is_theme_available(theme));
    }
}

TEST_CASE("the Default theme uses the bundled fonts and the colours of the kit") {
    cTheme theme;
    theme.load("Default");
    // Inter instead of Segoe UI, which may not be passed on with the game
    CHECK(ends_with(theme.normal_font(), "Inter-Regular.ttf"));
    CHECK(DirPath(theme.normal_font().c_str()).exists());

    // the only colour scheme
    CHECK(colour_names("DefaultColors.xml").size() > 10);
    CHECK_FALSE((DirPath() << "Resources" << "Interface" << "ColorSchemes" << "LightColors.xml").exists());
    // dark windows with light text, like the kit
    sColor bg = theme.get_color("WindowBackground", sColor(255, 255, 255));
    sColor text = theme.get_color("TextColor", sColor(0, 0, 0));
    CHECK(bg.r == 20);
    CHECK(bg.g == 17);
    CHECK(bg.b == 26);
    CHECK(text.r == 242);
}
