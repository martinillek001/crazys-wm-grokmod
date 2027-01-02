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
                                entry("interface.theme", "Default") + entry("folders.saves", "MySaves")));
    auto cfg = cConfig::load(file.path);
    CHECK(cfg.width() == 1366);
    CHECK(cfg.height() == 768);
    CHECK(cfg.theme() == "Default");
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
    SUBCASE("the old themes become the Default theme") {
        for(const char* theme : {"Screens-16-9", "Screens-4-3", "Dark-16-9", "Dark-4-3"}) {
            CAPTURE(theme);
            CHECK_FALSE(is_theme_available(theme));
            TempConfig file(config_with(entry("interface.theme", theme)));
            auto cfg = cConfig::load(file.path);
            CHECK(cfg.theme() == DEFAULT_THEME);
        }
    }
    SUBCASE("the default theme is available") {
        CHECK(is_theme_available(DEFAULT_THEME));
        CHECK(fallback_theme() == DEFAULT_THEME);
        CHECK(!is_theme_available("NoSuchTheme"));
    }
}

TEST_CASE("config files can be given with an absolute path") {
    // this got "./" in front of it, and was not found
    std::string path = "/tmp/wm_cfgtest_absolute.xml";
    {
        std::ofstream out(path);
        out << config_with(entry("interface.width", "1366"));
    }
    auto cfg = cConfig::load(path);
    CHECK(cfg.width() == 1366);
    CHECK(cfg.file_name() == path);
    std::remove(path.c_str());

    CHECK(config_file_path("/abs/config.xml") == "/abs/config.xml");
    CHECK(config_file_path("C:\\games\\config.xml") == "C:\\games\\config.xml");
    CHECK(config_file_path("C:/games/config.xml") == "C:/games/config.xml");
    CHECK(config_file_path("config.xml") != "config.xml");
    CHECK(config_file_path("config.xml").find("config.xml") != std::string::npos);
}

TEST_CASE("the config is saved to the file it was loaded from") {
    TempConfig file(config_with(entry("interface.width", "1366")));
    TempConfig default_file("", false);
    {
        auto cfg = cConfig::load(file.path);
        cfg.set_value("interface.width", 1280);
        cfg.save();
    }
    auto reloaded = cConfig::load(file.path);
    CHECK(reloaded.width() == 1280);
}

TEST_CASE("folders that do not exist are replaced by the defaults") {
    TempConfig file(config_with(entry("folders.items", "/nonexistent/wm/items") +
                                entry("folders.characters", "/nonexistent/a:/nonexistent/b") +
                                entry("folders.arena", "/nonexistent/wm/arena") +
                                entry("folders.default_images", "") +
                                entry("folders.saves", "MySaves")));
    auto cfg = cConfig::load(file.path);
    CHECK(cfg.items().find("Items") != std::string::npos);
    CHECK(cfg.items().find("nonexistent") == std::string::npos);
    CHECK(cfg.characters().find("nonexistent") == std::string::npos);
    CHECK(cfg.arena().find("Arena Stars") != std::string::npos);
    CHECK(cfg.defaultimageloc().find("DefaultImages") != std::string::npos);
    // the save folder is created when the game is saved, so it is kept
    CHECK(cfg.saves() == "MySaves");

    SUBCASE("one existing folder in a search path is enough") {
        TempConfig ok(config_with(entry("folders.items", "/nonexistent/wm/items:Resources/Items")));
        auto cfg2 = cConfig::load(ok.path);
        CHECK(cfg2.items() == "/nonexistent/wm/items:Resources/Items");
    }
}

TEST_CASE("window sizes typed in the settings are parsed safely") {
    CHECK(parse_window_dimension("1280", 800, 320, 8192) == 1280);
    CHECK(parse_window_dimension(" 1280 ", 800, 320, 8192) == 1280);
    CHECK(parse_window_dimension("abc", 800, 320, 8192) == 800);
    CHECK(parse_window_dimension("", 800, 320, 8192) == 800);
    CHECK(parse_window_dimension("12x", 800, 320, 8192) == 800);
    CHECK(parse_window_dimension("99999999999999999999", 800, 320, 8192) == 800);
    CHECK(parse_window_dimension("1", 800, 320, 8192) == 320);
    CHECK(parse_window_dimension("100000", 800, 320, 8192) == 8192);
}
