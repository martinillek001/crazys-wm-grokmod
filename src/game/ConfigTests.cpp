#include <cstdio>
#include <fstream>
#include <string>
#include "doctest.h"
#include "sConfig.h"

namespace {
    struct TempConfig {
        explicit TempConfig(const std::string& content, bool create = true) {
            static int counter = 0;
            path = "cfgtest_tmp_" + std::to_string(counter++) + ".xml";
            if(create) {
                std::ofstream out(path);
                out << content;
            } else {
                std::remove(path.c_str());
            }
        }
        ~TempConfig() { std::remove(path.c_str()); }
        std::string path;
    };

    std::string config_with(const std::string& entries) {
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Config>\n" + entries + "</Config>\n";
    }

    std::string entry(const std::string& key, const std::string& value) {
        return "    <Entry Key=\"" + key + "\" Value=\"" + value + "\"/>\n";
    }
}

TEST_CASE("a missing config file uses the defaults") {
    TempConfig file("", false);
    auto cfg = cConfig::load(file.path);
    CHECK(cfg.width() == 1024);
    CHECK(cfg.height() == 768);
    CHECK(cfg.theme() == DEFAULT_THEME);
    CHECK(cfg.saves() == "Saves");
}

TEST_CASE("an empty or malformed config file uses the defaults") {
    for(const char* content : {"", "this is not xml", "<?xml version=\"1.0\"?><Config><Entry Key=\"interface.width\"",
                              "<?xml version=\"1.0\"?><Something/>"}) {
        CAPTURE(content);
        TempConfig file(content);
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.width() == 1024);
        CHECK(cfg.height() == 768);
        CHECK(cfg.theme() == DEFAULT_THEME);
    }
}

TEST_CASE("a valid config file is read as it is") {
    TempConfig file(config_with(entry("interface.width", "1366") + entry("interface.height", "768") +
                                entry("interface.theme", "Light-4-3") + entry("folders.saves", "MySaves")));
    auto cfg = cConfig::load(file.path);
    CHECK(cfg.width() == 1366);
    CHECK(cfg.height() == 768);
    CHECK(cfg.theme() == "Light-4-3");
    CHECK(cfg.saves() == "MySaves");
}

TEST_CASE("invalid entries in the config file are ignored") {
    TempConfig file(config_with(entry("interface.width", "abc") + entry("interface.width", "-4") +
                                entry("interface.fullscreen", "maybe") + entry("interface.nope", "1") +
                                "    <Entry Key=\"interface.height\"/>\n"));
    auto cfg = cConfig::load(file.path);
    CHECK(cfg.width() == 1024);
    CHECK(cfg.height() == 768);
    CHECK(!cfg.fullscreen());
}

TEST_CASE("window sizes that the interface cannot draw are clamped") {
    SUBCASE("too small") {
        // 1x1 crashed with 'Invalid size specified for SDLSurface', and small heights crashed with some themes
        TempConfig file(config_with(entry("interface.width", "1") + entry("interface.height", "1")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.width() == MIN_WINDOW_WIDTH);
        CHECK(cfg.height() == MIN_WINDOW_HEIGHT);
    }
    SUBCASE("too large") {
        // 999999x999999 crashed with 'Could not create SDL surface'
        TempConfig file(config_with(entry("interface.width", "999999") + entry("interface.height", "999999")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.width() == MAX_WINDOW_WIDTH);
        CHECK(cfg.height() == MAX_WINDOW_HEIGHT);
    }
    SUBCASE("only one side is wrong") {
        TempConfig file(config_with(entry("interface.width", "100") + entry("interface.height", "600")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.width() == MIN_WINDOW_WIDTH);
        CHECK(cfg.height() == 600);
    }
    SUBCASE("sizes at the limits are kept") {
        TempConfig file(config_with(entry("interface.width", std::to_string(MIN_WINDOW_WIDTH)) +
                                    entry("interface.height", std::to_string(MAX_WINDOW_HEIGHT))));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.width() == MIN_WINDOW_WIDTH);
        CHECK(cfg.height() == MAX_WINDOW_HEIGHT);
    }
}

TEST_CASE("themes that cannot be loaded are replaced by the default theme") {
    SUBCASE("a theme that does not exist") {
        // this crashed on startup: the theme loader fell back to a directory 'Light-16x9' that does not exist
        TempConfig file(config_with(entry("interface.theme", "NoSuchTheme")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.theme() == DEFAULT_THEME);
    }
    SUBCASE("an empty theme") {
        TempConfig file(config_with(entry("interface.theme", "")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.theme() == DEFAULT_THEME);
    }
    SUBCASE("a theme that is a path to another file") {
        TempConfig file(config_with(entry("interface.theme", "../../config")));
        auto cfg = cConfig::load(file.path);
        CHECK(cfg.theme() == DEFAULT_THEME);
    }
    SUBCASE("themes that exist are kept") {
        for(const char* theme : {"Light-16-9", "Light-4-3", "Dark-16-9", "Dark-4-3"}) {
            CAPTURE(theme);
            CHECK(is_theme_available(theme));
            TempConfig file(config_with(entry("interface.theme", theme)));
            auto cfg = cConfig::load(file.path);
            CHECK(cfg.theme() == theme);
        }
    }
    SUBCASE("the default theme is available") {
        CHECK(is_theme_available(DEFAULT_THEME));
        CHECK(fallback_theme() == DEFAULT_THEME);
        CHECK(!is_theme_available("NoSuchTheme"));
    }
}
