/*
 * Tests for the main menu and the load game screen: Continue shows what it continues (the building, the week, the gold,
 * the buildings and girls, when it was saved), and the load screen lists every save with the same numbers, the newest
 * first and selected, so that Enter loads it. Drawing uses SDL's "dummy" video driver, so it needs neither a display nor
 * a graphics card. If the video cannot be initialized, the tests do nothing. If the environment variable WM_UI_SHOTS is
 * set to a folder, screenshots are written there.
 */
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "IGame.h"
#include "character/cPlayer.h"
#include "SavesList.h"
#include "sConfig.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenLoadGame.h"
#include "screens/cScreenMainMenu.h"
#include "screens/cScreenSettings.h"
#include "screens/cScreenNewGame.h"
#include "screens/cScreenPreparingGame.h"
#include "widgets/cDialog.h"
#include "PageProbe.h"
#include "widgets/cButton.h"
#include "widgets/cImageItem.h"
#include "cRival.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "interface/cInterfaceObject.h"

extern std::unique_ptr<IGame> g_Game;
extern std::string g_ReturnText;
extern int g_ReturnInt;
bool SaveGameXML(const std::string& filename);
extern cConfig cfg;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    /// A saves folder: the autosave (week 34 of the Golden Rose, saved two minutes ago), a save of the Golden Rose
    /// from yesterday, and an old save that a former version listed without its buildings.
    struct sSavesFolder {
        explicit sSavesFolder(bool autosave = true) {
            static int counter = 0;
            dir = "menutest_tmp_" + std::to_string(counter++);
            std::filesystem::create_directory(dir);
            const long long now = (long long)std::time(nullptr);
            std::string list = "<?xml version=\"1.0\" ?>\n<SavesList>\n";
            if (autosave) {
                write("autosave.gam");
                list += "<SaveGame File=\"autosave.gam\" Money=\"12500\" WeeksPlayed=\"33\" LastSaveTime=\"" +
                        std::to_string(now - 120) + "\" Buildings=\"3\" Girls=\"18\" Name=\"The Golden Rose\"/>\n";
            }
            write("The Golden Rose.gam");
            list += "<SaveGame File=\"The Golden Rose.gam\" Money=\"8200\" WeeksPlayed=\"30\" LastSaveTime=\"" +
                    std::to_string(now - 26 * 3600) + "\" Buildings=\"2\" Girls=\"11\" Name=\"The Golden Rose\"/>\n";
            write("Old.gam");
            list += "<SaveGame File=\"Old.gam\" Money=\"400\" WeeksPlayed=\"4\" LastSaveTime=\"" +
                    std::to_string(now - 40 * 24 * 3600) + "\"/>\n";
            list += "</SavesList>\n";
            std::ofstream(dir + "/.saves.xml") << list;
        }
        ~sSavesFolder() {
            for (auto& f : {"autosave.gam", "The Golden Rose.gam", "Old.gam", ".saves.xml"}) {
                std::remove((dir + "/" + f).c_str());
            }
            std::filesystem::remove(dir);
        }
        void write(const std::string& name) { std::ofstream(dir + "/" + name) << "x"; }
        std::string dir;
    };

    struct sMenuUi {
        explicit sMenuUi(bool autosave = true, int width = 1920, int height = 1080, const char* theme_name = "Default") :
            saves(autosave), width(width), height(height) {
            previous = std::move(g_Game);
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load(theme_name);
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            for (const char* name : {"Preparing Game", "New Game", "Settings", "GameSetup", "Player's Office"}) {
                window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            }
            auto main = std::make_shared<cScreenMainMenu>(saves.dir + "/");
            menu = main.get();
            window_manager().add_window(main);
            auto load = std::make_shared<cScreenLoadGame>(saves.dir + "/");
            loader = load.get();
            window_manager().add_window(load);
            window_manager().PopAll();
            window_manager().push("Main Menu");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sMenuUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        void press(SDL_Keycode key) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, SDL_KMOD_NONE};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        void settle() { for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent(); }
        test_game::cPageProbe probe(cRmlScreen& screen) { return test_game::cPageProbe(screen.page()); }
        void write(cRmlScreen& screen, const std::string& where, const std::string& text) {
            probe(screen).click(where);
            for (int i = 0; i < 30; ++i) { press(SDLK_END); press(SDLK_BACKSPACE); }
            if (!text.empty()) screen.TextInput(text.c_str());
            press(SDLK_RETURN);     // leaves the field
        }
        void add_preparing() {
            preparing = std::make_shared<cScreenPreparingGame>();
            window_manager().add_window(preparing);     // replaces the empty "Preparing Game"
        }
        /// Waits until the game is there or cannot be, at most a minute.
        void wait_for_game() {
            const Uint64 start = SDL_GetTicks();
            while (top() == "Preparing Game" && !probe(*preparing).shown("#failed") && SDL_GetTicks() - start < 60000) window_manager().UpdateCurrent();
        }
        void save(const std::string& name) {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = read_screen(renderer);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        sSavesFolder saves;
        int width;
        int height;
        std::unique_ptr<IGame> previous;
        CGraphics gfx;
        bool ok = false;
        cScreenMainMenu* menu = nullptr;
        cScreenLoadGame* loader = nullptr;
        std::shared_ptr<cScreenPreparingGame> preparing;
    };
}

TEST_CASE("main menu: Continue shows the game it continues") {
    sMenuUi ui;
    if (!ui.ok) return;
    auto card = ui.menu->continue_card();
    CHECK(card.title == "The Golden Rose");
    CHECK(card.facts == "Week 34 \xC2\xB7 12 500 gold \xC2\xB7 3 buildings \xC2\xB7 18 girls");
    CHECK(card.saved == "Autosaved 2 minutes ago");
    CHECK(ui.menu->continue_file() == "autosave.gam");
    CHECK(ui.probe(*ui.menu).shown("#continue"));
    CHECK_FALSE(ui.probe(*ui.menu).disabled("#load"));
    CHECK(ui.probe(*ui.menu).text("#load .about") == "3 saved games");
    ui.save("main_menu");
}

TEST_CASE("main menu: every entry works with the mouse and its key, and fits the window") {
    for (auto [w, h] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(w);
        sMenuUi ui(true, w, h);
        if (!ui.ok) return;
        auto page = ui.probe(*ui.menu);
        const SDL_Rect panel = page.area("#menu .panel");
        CHECK(panel.y >= 0);
        CHECK(panel.y + panel.h <= h);
        for (const char* part : {"#title", "#last", "#continue", "#quit", "#tip"}) {
            CAPTURE(part);
            const SDL_Rect at = page.area(part);
            REQUIRE(at.w > 0);
            CHECK(at.x + at.w <= panel.x + panel.w);
            CHECK(at.y + at.h <= panel.y + panel.h);
        }
        struct sEntry { const char* id; SDL_Keycode key; const char* window; };
        for (auto [id, key, window] : {sEntry{"#new", SDLK_N, "New Game"}, {"#load", SDLK_L, "Load Game"}, {"#settings", SDLK_S, "Settings"}, {"#continue", SDLK_RETURN, "Preparing Game"}}) {
            CAPTURE(id);
            page.click(id);
            CHECK(ui.top() == window);
            window_manager().PopToWindow("Main Menu");
            window_manager().UpdateCurrent();
            ui.press(key);
            CHECK(ui.top() == window);
            window_manager().PopToWindow("Main Menu");
            window_manager().UpdateCurrent();
        }
    }
}

TEST_CASE("main menu: Continue loads the newest save, also one of the player") {
    sMenuUi ui(false);
    if (!ui.ok) return;
    auto card = ui.menu->continue_card();
    CHECK(card.title == "The Golden Rose");
    CHECK(card.saved.rfind("Saved by you ", 0) == 0);
    CHECK(ui.menu->continue_file() == "The Golden Rose.gam");
    CHECK(ui.probe(*ui.menu).shown("#continue"));
    g_ReturnText.clear();
    ui.press(SDLK_C);
    CHECK(ui.top() == "Preparing Game");
    CHECK(g_ReturnText.find("The Golden Rose.gam") != std::string::npos);
}

TEST_CASE("main menu: without any save, Continue is off and the card says how to start") {
    sMenuUi ui(false);
    if (!ui.ok) return;
    std::remove((ui.saves.dir + "/The Golden Rose.gam").c_str());
    std::remove((ui.saves.dir + "/Old.gam").c_str());
    ui.menu->init(true);
    auto card = ui.menu->continue_card();
    CHECK(card.title == "No game to continue yet");
    CHECK_FALSE(ui.probe(*ui.menu).shown("#continue"));
    CHECK(ui.probe(*ui.menu).disabled("#load"));
    ui.press(SDLK_L);
    CHECK(ui.top() == "Main Menu");
}

TEST_CASE("main menu: an older save that the menu finds is listed without a word, only loading it tells what changed") {
    sMenuUi ui(false);
    if (!ui.ok) return;
    const std::string file = ui.saves.dir + "/Dira.gam";
    std::filesystem::copy_file("src/game/test_data/saves/Dira.gam", file);
    ui.menu->init(true);
    window_manager().UpdateCurrent();
    CHECK(ui.top() == "Main Menu");
    CHECK(ui.probe(*ui.menu).text("#load .about") == "3 saved games");

    auto game = IGame::CreateGame();
    REQUIRE(SavesList::LoadGame(file, [](std::string) {}, *game));
    window_manager().UpdateCurrent();
    CHECK(ui.top() != "Main Menu");
    std::remove(file.c_str());
}

TEST_CASE("load game: every save with its week, gold, buildings and girls, the newest selected") {
    sMenuUi ui;
    if (!ui.ok) return;
    window_manager().push("Load Game");
    window_manager().UpdateCurrent();
    auto page = ui.probe(*ui.loader);
    REQUIRE(ui.loader->saves().size() == 3);
    CHECK(ui.loader->selected_file() == "autosave.gam");
    CHECK(page.has_class("#save-0", "chosen"));
    CHECK(page.text("#save-0 .c-week") == "34");
    CHECK(page.text("#save-0 .c-gold") == "12 500");
    CHECK(page.text("#save-0 .c-girls") == "18");
    CHECK(page.text("#save-0 .c-saved") == "2 minutes ago");
    CHECK(page.text("#save-2 .c-buildings") == "-");        // an older version did not note it
    ui.save("load_game");

    CHECK(cScreenLoadGame::save_title("autosave.gam", "The Golden Rose") == "Autosave \xC2\xB7 The Golden Rose");
    CHECK(cScreenLoadGame::save_title("autosave.gam", "") == "Autosave");
    CHECK(cScreenLoadGame::save_title("The Golden Rose.gam", "The Golden Rose") == "The Golden Rose");

    SUBCASE("Enter loads the selected save") {
        g_ReturnText.clear();
        ui.press(SDLK_RETURN);
        CHECK(ui.top() == "Preparing Game");
        CHECK(g_ReturnText.size() >= std::string("autosave.gam").size());
        CHECK(g_ReturnText.substr(g_ReturnText.size() - 12) == "autosave.gam");
    }
    SUBCASE("a double click loads too") {
        g_ReturnText.clear();
        page.click("#save-1", 2);
        CHECK(ui.top() == "Preparing Game");
        CHECK(g_ReturnText.find("The Golden Rose.gam") != std::string::npos);
    }
    SUBCASE("Escape goes back to the menu") {
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Main Menu");
    }
    SUBCASE("the heads sort, and the same save stays marked") {
        page.click("#head-name");
        CHECK(ui.loader->saves().front().File == "autosave.gam");
        CHECK(ui.loader->saves()[1].File == "Old.gam");
        page.click("#head-name");
        CHECK(ui.loader->saves().front().File == "The Golden Rose.gam");
        CHECK(ui.loader->selected_file() == "autosave.gam");
        page.click("#head-gold");
        CHECK(ui.loader->saves().front().File == "autosave.gam");
        ui.press(SDLK_DOWN);
        CHECK(ui.loader->selected_file() == "The Golden Rose.gam");
    }
    SUBCASE("deleting asks first") {
        ui.press(SDLK_DOWN);
        ui.press(SDLK_DELETE);
        CHECK(ui.top() == "ModalWindow");
        ui.press(SDLK_RETURN);      // the safe answer is marked first
        ui.settle();
        CHECK(ui.top() == "Load Game");
        CHECK(ui.loader->saves().size() == 3);
        CHECK(ui.loader->selected_file() == "The Golden Rose.gam");
        page.click("#delete");
        ui.press(SDLK_TAB);
        ui.press(SDLK_RETURN);
        ui.settle();
        CHECK(ui.loader->saves().size() == 2);
        CHECK_FALSE(std::filesystem::exists(ui.saves.dir + "/The Golden Rose.gam"));
        CHECK(std::filesystem::exists(ui.saves.dir + "/autosave.gam"));
    }
}

TEST_CASE("when a game was saved, in words") {
    std::tm noon{};
    noon.tm_year = 2026 - 1900;
    noon.tm_mon = 11;
    noon.tm_mday = 19;
    noon.tm_hour = 15;
    noon.tm_min = 30;
    noon.tm_isdst = -1;
    const long long now = (long long)std::mktime(&noon);
    CHECK(describe_save_time(now - 20, now) == "just now");
    CHECK(describe_save_time(now - 60, now) == "1 minute ago");
    CHECK(describe_save_time(now - 25 * 60, now) == "25 minutes ago");
    CHECK(describe_save_time(now - 3 * 3600 - 5 * 60, now) == "today at 12:25");
    CHECK(describe_save_time(now - 24 * 3600, now) == "yesterday at 15:30");
    std::tm early = noon;
    early.tm_mday = 3;
    early.tm_hour = 10;
    CHECK(describe_save_time((long long)std::mktime(&early), now) == "3 Dec 2026");
    CHECK(describe_save_time(0, now).empty());
}

TEST_CASE("main menu and load game on small screens") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"}}) {
        sMenuUi ui(true, w, h, theme);
        if (!ui.ok) return;
        ui.save(std::string("main_menu_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
        window_manager().push("Load Game");
        window_manager().UpdateCurrent();
        ui.save(std::string("load_game_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}

TEST_CASE("settings: the window sizes that are offered") {
    // the list: common sizes that fit on the screen, the screen's own size and the current one, the smallest first
    auto sizes = cScreenSettings::offered_sizes({1920, 1080}, {1500, 1000});
    REQUIRE_FALSE(sizes.empty());
    CHECK(sizes.front() == sWindowSize{1024, 768});
    CHECK(std::find(sizes.begin(), sizes.end(), sWindowSize{1920, 1080}) != sizes.end());
    CHECK(std::find(sizes.begin(), sizes.end(), sWindowSize{1500, 1000}) != sizes.end());
    CHECK(std::find(sizes.begin(), sizes.end(), sWindowSize{2560, 1440}) == sizes.end());
    CHECK(std::is_sorted(sizes.begin(), sizes.end(), [](const sWindowSize& a, const sWindowSize& b) {
        return a.width != b.width ? a.width < b.width : a.height < b.height; }));
    CHECK(cScreenSettings::offered_sizes({0, 0}, {1366, 768}).back() == sWindowSize{3840, 2160});
    CHECK(cScreenSettings::shape_of({1920, 1080}) == "16:9");
    CHECK(cScreenSettings::shape_of({1366, 768}) == "16:9");
    CHECK(cScreenSettings::shape_of({1920, 1200}) == "16:10");
    CHECK(cScreenSettings::shape_of({1024, 768}) == "4:3");
    CHECK(cScreenSettings::shape_of({3440, 1440}) == "21:9");
    CHECK(cScreenSettings::shape_of({1000, 1000}).empty());
}

TEST_CASE("new game: names, birthday and rivals") {
    for (auto [w, h] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(w);
        sMenuUi ui(true, w, h);
        if (!ui.ok) return;
        auto screen = std::make_shared<cScreenNewGame>();
        window_manager().add_window(screen);   // replaces the empty "New Game"
        window_manager().push("New Game");
        window_manager().UpdateCurrent();
        REQUIRE(g_Game);
        auto page = ui.probe(*screen);
        // the picture behind it covers the whole window
        const auto* picture = screen->GetImage(0);
        REQUIRE(picture);
        CHECK(picture->GetXPos() <= 0);
        CHECK(picture->GetYPos() <= 0);
        CHECK(picture->GetXPos() + picture->GetWidth() >= w);
        CHECK(picture->GetYPos() + picture->GetHeight() >= h);
        const SDL_Rect form = page.area("#form");
        CHECK(form.x >= 0);
        CHECK(form.y >= 0);
        CHECK(form.x + form.w <= w);
        CHECK(form.y + form.h <= h);
        for (const char* part : {"#rival-3 .tabs", "#rival-3 .about", "#day", "#sign", "#start", "#another", "#month-12"}) {
            CAPTURE(part);
            const SDL_Rect at = page.area(part);
            REQUIRE(at.w > 0);
            CHECK(at.x + at.w <= form.x + form.w);
            CHECK(at.y + at.h <= form.y + form.h);
        }

        // a game needs all three names
        CHECK(page.disabled("#start"));
        ui.press(SDLK_RETURN);
        CHECK(ui.top() == "New Game");
        ui.write(*screen, "#brothel", "  The Golden Rose ");
        CHECK_FALSE(page.disabled("#start"));
        ui.write(*screen, "#first", " ");
        CHECK(page.disabled("#start"));
        CHECK(page.text("#foot .note") == "You need a first and a last name.");
        page.click("#another");
        CHECK_FALSE(page.disabled("#start"));
        ui.write(*screen, "#first", "Edmund");
        ui.write(*screen, "#last", "Ashdown");

        page.click("#month-3");
        for (int i = 0; i < 30; ++i) ui.press(SDLK_HOME);
        CHECK(page.text("#birthday") == "March 1");
        CHECK(page.text("#sign strong") == "Pisces");
        for (int i = 0; i < 24; ++i) ui.press(SDLK_END);
        CHECK(page.text("#birthday") == "March 25");
        CHECK(page.text("#sign strong") == "Aries");

        // the characters of the four rivals, left to chance at first; each in its district
        CHECK(page.text("#rival-0 .name") == "Harbour Dive");
        CHECK(page.text("#rival-3 .name") == "Lower Town Dive");
        CHECK(page.text("#difficulty") == "Difficulty: Normal");
        for (int i = 0; i < 4; ++i) {
            CHECK_FALSE(g_Game->rivals().starting_character(i));
            page.click("#rival-" + std::to_string(i) + " .predatory");
            CHECK(g_Game->rivals().starting_character(i));
        }
        CHECK(page.text("#difficulty") == "Difficulty: Hard");
        ui.save("new_game_" + std::to_string(w));
        page.click("#rival-0 .random");
        CHECK_FALSE(g_Game->rivals().starting_character(0));

        // the game rules keep what was entered, and the star sign follows the horoscope
        page.click("#rules");
        CHECK(ui.top() == "GameSetup");
        g_Game->settings().set_value("user.horoscopetype", 2);
        window_manager().Pop();
        window_manager().UpdateCurrent();
        CHECK(page.text("#birthday") == "March 25");
        CHECK(page.text("#sign strong") == "Pisces");
        ui.press(SDLK_RETURN);
        CHECK(ui.top() == "Preparing Game");
        CHECK(g_ReturnText == "The Golden Rose");
        CHECK(g_Game->player().FirstName() == "Edmund");
        CHECK(g_Game->player().BirthMonth() == 3);
        CHECK(g_Game->player().BirthDay() == 25);
    }
}

TEST_CASE("preparing a game: a new one starts, and its save can be loaded") {
    sMenuUi ui;
    if (!ui.ok) return;
    ui.add_preparing();
    const auto old_saves = cfg.saves();
    cfg.set_value("folders.saves", ui.saves.dir);
    g_ReturnInt = 1;
    g_ReturnText = "The Blue Lantern";
    window_manager().push("Preparing Game");
    window_manager().UpdateCurrent();
    auto page = ui.probe(*ui.preparing);
    CHECK(page.text("#name") == "The Blue Lantern");
    ui.press(SDLK_ESCAPE);      // it cannot be left now
    CHECK(ui.top() == "Preparing Game");
    ui.save("preparing_game");
    ui.wait_for_game();
    CHECK(ui.top() == "ModalWindow");       // the story begins, over the office
    REQUIRE(g_Game->buildings().num_buildings() == 2);
    CHECK(g_Game->buildings().get_building(0).name() == "The Blue Lantern");

    g_Game.reset();
    window_manager().PopAll();
    window_manager().push("Main Menu");
    g_ReturnInt = 0;
    g_ReturnText = ui.saves.dir + "/The Blue Lantern.gam";
    window_manager().push("Preparing Game");
    window_manager().UpdateCurrent();
    CHECK(page.text("#name") == "The Blue Lantern");
    ui.wait_for_game();
    CHECK(ui.top() == "Player's Office");
    CHECK(g_Game->buildings().num_buildings() == 2);
    std::remove((ui.saves.dir + "/The Blue Lantern.gam").c_str());
    cfg.set_value("folders.saves", old_saves);
}

TEST_CASE("preparing a game: girls with the name of a famous woman of the game are told once it is there") {
    sMenuUi ui(true, 1366, 768);
    if (!ui.ok) return;
    ui.add_preparing();
    struct sFolders {
        std::string saves = cfg.saves(), arena = cfg.arena();
        std::filesystem::path dir = "star_notice_tmp";
        sFolders() { std::filesystem::remove_all(dir); std::filesystem::create_directories(dir); }
        ~sFolders() {
            cfg.set_value("folders.saves", saves);
            cfg.set_value("folders.arena", arena);
            std::filesystem::remove_all(dir);
        }
    } folders;
    cfg.set_value("folders.saves", ui.saves.dir);
    cfg.set_value("folders.arena", folders.dir.string());
    for (const char* name : {"Xena", "Epona"}) std::ofstream(folders.dir / (std::string(name) + ".girlsx")) << "<Girls/>";
    g_ReturnInt = 1;
    g_ReturnText = "The Red Lamp";
    window_manager().push("Preparing Game");
    window_manager().UpdateCurrent();
    ui.wait_for_game();
    ui.settle();
    // first the notice, and then the story
    std::vector<std::string> told;
    for (int i = 0; i < 40 && window_manager().GetDialog(); ++i) {
        told.push_back(window_manager().GetDialog()->content().text);
        ui.press(SDLK_RETURN);
        ui.settle();
    }
    REQUIRE(told.size() > 2);
    CHECK(told[0].find("Xena (") != std::string::npos);
    CHECK(told[0].find("Epona (") != std::string::npos);
    CHECK(told[1].find("Welcome to Crossgate") == 0);

    g_Game.reset();
    window_manager().PopAll();
    window_manager().push("Main Menu");
    g_ReturnInt = 0;
    g_ReturnText = ui.saves.dir + "/The Red Lamp.gam";
    window_manager().push("Preparing Game");
    window_manager().UpdateCurrent();
    ui.wait_for_game();
    ui.settle();
    CHECK(ui.top() == "ModalWindow");
    ui.save("notice_load");
    ui.press(SDLK_RETURN);
    ui.settle();
    CHECK(ui.top() == "Player's Office");
    std::remove((ui.saves.dir + "/The Red Lamp.gam").c_str());
}

TEST_CASE("preparing a game: a broken save says so and leads back to the menu") {
    sMenuUi ui;
    if (!ui.ok) return;
    ui.add_preparing();
    std::string file = "Old.gam";
    SUBCASE("not a save at all") {}
    SUBCASE("a save without any building") {
        // the game used to open the office of a building that is not there
        file = "Empty.gam";
        g_Game = IGame::CreateGame();
        REQUIRE(SaveGameXML(ui.saves.dir + "/" + file));
        g_Game.reset();
    }
    g_ReturnInt = 0;
    g_ReturnText = ui.saves.dir + "/" + file;
    window_manager().push("Preparing Game");
    window_manager().UpdateCurrent();
    ui.wait_for_game();
    CHECK(ui.top() == "Preparing Game");
    auto page = ui.probe(*ui.preparing);
    REQUIRE(page.shown("#failed"));
    CHECK_FALSE(page.text("#reason").empty());
    if (file == "Old.gam") ui.save("preparing_failed");
    page.click("#back");
    CHECK(ui.top() == "Main Menu");
    std::remove((ui.saves.dir + "/Empty.gam").c_str());
}
