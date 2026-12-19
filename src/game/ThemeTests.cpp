/*
 * Tests for the theme of the interface: the only one, Default. It takes its screens from Screens-16-9, or from
 * Screens-4-3 on 4:3 windows, and uses the OFL fonts and the dark colours of the UI kit.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots of old screens in the new theme are written.
 */

#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <SDL.h>
#include "doctest.h"
#include "sConfig.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindowXML.h"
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

TEST_CASE("the Default theme takes its screens from Screens-16-9, or Screens-4-3 on a 4:3 window") {
    cTheme theme;
    theme.load("Default");
    CHECK(theme.directory() == "Default");
    CHECK(theme.fallback_directory() == "Screens-16-9");
    std::string town = theme.screen_file("town_screen.xml");
    CHECK(town.find("Screens-16-9") != std::string::npos);
    CHECK(ends_with(town, "town_screen.xml"));
    CHECK(DirPath(town.c_str()).exists());
    CHECK(theme.base_width() == 1920);
    CHECK(theme.base_height() == 1080);
    // its own folder exists, ready for screens that replace the layouts
    CHECK((DirPath() << "Resources" << "Interface" << "Default").is_directory());

    // wide windows keep the 16:9 layouts
    for (auto size : {std::pair<int, int>{1366, 768}, std::pair<int, int>{2560, 1440}, std::pair<int, int>{1680, 1050}}) {
        CAPTURE(size.first);
        theme.set_screen_size(size.first, size.second);
        CHECK(theme.fallback_directory() == "Screens-16-9");
    }
    // 4:3 and 5:4 windows get the 4:3 layouts and their size
    for (auto size : {std::pair<int, int>{1024, 768}, std::pair<int, int>{1280, 1024}, std::pair<int, int>{1600, 1200}}) {
        CAPTURE(size.first);
        theme.set_screen_size(size.first, size.second);
        CHECK(theme.fallback_directory() == "Screens-4-3");
        CHECK(theme.base_width() == 1024);
        CHECK(theme.base_height() == 768);
        std::string file = theme.screen_file("town_screen.xml");
        CHECK(file.find("Screens-4-3") != std::string::npos);
        CHECK(DirPath(file.c_str()).exists());
    }
    // and back
    theme.set_screen_size(1920, 1080);
    CHECK(theme.fallback_directory() == "Screens-16-9");
    CHECK(theme.base_width() == 1920);
}

TEST_CASE("the Default theme uses the bundled fonts and the colours of the kit") {
    cTheme theme;
    theme.load("Default");
    // Inter instead of Segoe UI, which may not be passed on with the game
    CHECK(ends_with(theme.normal_font(), "Inter-Regular.ttf"));
    CHECK(DirPath(theme.normal_font().c_str()).exists());

    // the only colour scheme
    CHECK(colour_names("DefaultColors.xml").size() > 60);
    CHECK_FALSE((DirPath() << "Resources" << "Interface" << "ColorSchemes" << "LightColors.xml").exists());
    // dark windows with light text, like the kit
    sColor bg = theme.get_color("WindowBackground", sColor(255, 255, 255));
    sColor text = theme.get_color("TextColor", sColor(0, 0, 0));
    CHECK(bg.r == 20);
    CHECK(bg.g == 17);
    CHECK(bg.b == 26);
    CHECK(text.r == 242);
}

namespace {
    class cPlainScreen : public cInterfaceWindowXML {
    public:
        explicit cPlainScreen(const char* file) : cInterfaceWindowXML(file) {}
    private:
        void set_ids() override {}
        void process() override {}
    };
}

TEST_CASE("old screens in the Default theme") {
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    CGraphics gfx;
    if (!gfx.InitGraphics("test", 1920, 1080, false)) return;
    auto theme = std::make_unique<cTheme>();
    theme->load("Default");
    gfx.SetTheme(*theme);
    InitInterface(&gfx, std::move(theme));

    const char* folder = std::getenv("WM_UI_SHOTS");
    for (const char* file : {"player_office_screen.xml", "girl_details_screen.xml", "dungeon_screen.xml",
                             "main_menu.xml", "town_screen.xml", "TurnSummary.xml", "gangs_screen.xml"}) {
        CAPTURE(file);
        auto screen = std::make_shared<cPlainScreen>(file);
        // loads from the fallback folder
        window_manager().add_window(screen);
        window_manager().PopAll();
        window_manager().push(screen->name());
        if (!folder) continue;
        SDL_Renderer* renderer = gfx.GetRenderer();
        SDL_RenderClear(renderer);
        window_manager().Draw();
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        std::string name = file;
        SDL_SaveBMP(shot, (std::string(folder) + "/theme_" + name.substr(0, name.find('.')) + ".bmp").c_str());
        SDL_FreeSurface(shot);
    }
    ShutdownInterface();
}
