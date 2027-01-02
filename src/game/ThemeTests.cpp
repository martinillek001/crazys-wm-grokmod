/*
 * Tests for the theme of the interface: the only one, Default. It has the size of the layout, another one on 4:3
 * windows, and uses the OFL fonts and the dark colours of the UI kit.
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

TEST_CASE("the Default theme has another layout size on a 4:3 window") {
    cTheme theme;
    theme.load("Default");
    CHECK(theme.directory() == "Default");
    CHECK((DirPath() << "Resources" << "Interface" << "Default").is_directory());
    CHECK(theme.screen_file("a.xml") == (DirPath() << "Resources" << "Interface" << "Default" << "a.xml").str());
    CHECK(theme.base_width() == 1920);
    CHECK(theme.base_height() == 1080);

    // wide windows keep the 16:9 layout
    for (auto size : {std::pair<int, int>{1366, 768}, std::pair<int, int>{2560, 1440}, std::pair<int, int>{1680, 1050}}) {
        CAPTURE(size.first);
        theme.set_screen_size(size.first, size.second);
        CHECK(theme.base_width() == 1920);
        CHECK(theme.base_height() == 1080);
    }
    // 4:3 and 5:4 windows get the 4:3 layout
    for (auto size : {std::pair<int, int>{1024, 768}, std::pair<int, int>{1280, 1024}, std::pair<int, int>{1600, 1200}}) {
        CAPTURE(size.first);
        theme.set_screen_size(size.first, size.second);
        CHECK(theme.base_width() == 1024);
        CHECK(theme.base_height() == 768);
    }
    // and back
    theme.set_screen_size(1920, 1080);
    CHECK(theme.base_width() == 1920);
}

TEST_CASE("the Default theme uses the bundled fonts and the colours of the kit") {
    cTheme theme;
    theme.load("Default");
    // Inter instead of Segoe UI, which may not be passed on with the game
    CHECK(ends_with(theme.normal_font(), "Inter-Regular.ttf"));
    CHECK(DirPath(theme.normal_font().c_str()).exists());

    // the only colour scheme
    CHECK(colour_names("DefaultColors.xml").size() > 50);
    CHECK_FALSE((DirPath() << "Resources" << "Interface" << "ColorSchemes" << "LightColors.xml").exists());
    // dark windows with light text, like the kit
    sColor bg = theme.get_color("WindowBackground", sColor(255, 255, 255));
    sColor text = theme.get_color("TextColor", sColor(0, 0, 0));
    CHECK(bg.r == 20);
    CHECK(bg.g == 17);
    CHECK(bg.b == 26);
    CHECK(text.r == 242);
}
