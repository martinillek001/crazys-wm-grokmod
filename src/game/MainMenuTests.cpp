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
#include "screens/cScreenLoadGame.hpp"
#include "screens/cScreenMainMenu.h"
#include "screens/cScreenSettings.h"
#include "screens/cScreenNewGame.h"
#include "widgets/cButton.h"
#include "widgets/cTextItem.h"
#include "cRival.h"
#include "widgets/IListBox.h"
#include "interface/cInterfaceObject.h"

extern std::unique_ptr<IGame> g_Game;
extern std::string g_ReturnText;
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
            for (const char* name : {"Preparing Game", "New Game", "Settings"}) {
                window_manager().add_window(std::make_shared<cEmptyScreen>(name));
            }
            auto main = std::make_shared<cScreenMainMenu>(saves.dir + "/");
            main->set_name("Main Menu");
            menu = main.get();
            window_manager().add_window(main);
            auto load = std::make_shared<cScreenLoadGame>(saves.dir + "/");
            load->set_name("Load Game");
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
    };
}

TEST_CASE("main menu: Continue shows the game it continues") {
    sMenuUi ui;
    if (!ui.ok) return;
    auto card = ui.menu->continue_card();
    CHECK(card.title == "The Golden Rose");
    CHECK(card.facts == "Week 34 \xC2\xB7 12,500 gold \xC2\xB7 3 buildings \xC2\xB7 18 girls");
    CHECK(card.saved == "Autosaved 2 minutes ago");
    CHECK(ui.menu->continue_file() == "autosave.gam");
    CHECK_FALSE(ui.menu->GetWidget(ui.menu->continue_button())->IsDisabled());
    CHECK_FALSE(ui.menu->GetWidget(ui.menu->load_button())->IsDisabled());
    CHECK(ui.menu->GetWidget(ui.menu->load_button())->GetTooltipBody() == "Load one of your 3 saved games.");
    ui.save("main_menu");
}

TEST_CASE("main menu: Continue loads the newest save, also one of the player") {
    sMenuUi ui(false);
    if (!ui.ok) return;
    auto card = ui.menu->continue_card();
    CHECK(card.title == "The Golden Rose");
    CHECK(card.saved.rfind("Saved by you ", 0) == 0);
    CHECK(ui.menu->continue_file() == "The Golden Rose.gam");
    CHECK_FALSE(ui.menu->GetWidget(ui.menu->continue_button())->IsDisabled());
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
    CHECK(ui.menu->GetWidget(ui.menu->continue_button())->IsDisabled());
    CHECK(ui.menu->GetWidget(ui.menu->load_button())->IsDisabled());
}

TEST_CASE("main menu: an older save that the menu finds is listed without a word, only loading it tells what changed") {
    sMenuUi ui(false);
    if (!ui.ok) return;
    const std::string file = ui.saves.dir + "/Dira.gam";
    std::filesystem::copy_file("src/game/test_data/saves/Dira.gam", file);
    ui.menu->init(true);
    window_manager().UpdateCurrent();
    CHECK(ui.top() == "Main Menu");
    CHECK(ui.menu->GetWidget(ui.menu->load_button())->GetTooltipBody() == "Load one of your 3 saved games.");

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
    IListBox& list = *ui.loader->GetListBox(ui.loader->list_id());
    REQUIRE(list.NumItems() == 3);
    CHECK(ui.loader->selected_file() == "autosave.gam");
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
    SUBCASE("Escape goes back to the menu") {
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Main Menu");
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

TEST_CASE("settings: the window size is picked from a list") {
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

    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sMenuUi ui(true, size.first, size.second);
        if (!ui.ok) return;
        auto settings = std::make_shared<cScreenSettings>();
        window_manager().add_window(settings);      // replaces the empty "Settings" of the menu
        window_manager().push("Settings");
        window_manager().UpdateCurrent();
        // no choice of theme any more, and the size of the window is in the list
        CHECK(settings->get_id_optional("ThemeList") < 0);
        CHECK(settings->get_id_optional("PreferDefault") < 0);
        IListBox& list = *settings->GetListBox(settings->size_list());
        CHECK(list.NumItems() == (int)settings->sizes().size());
        const int current = settings->GetSelectedItemFromList(settings->size_list());
        REQUIRE(current >= 0);
        CHECK(settings->sizes()[current] == sWindowSize{cfg.width(), cfg.height()});
        // picking another size fills in the width and the height
        const int other = current == 0 ? 1 : 0;
        if (other < (int)settings->sizes().size()) {
            settings->SetSelectedItemInList(settings->size_list(), other, true, true);
            CHECK(settings->GetEditBoxText(settings->get_id_optional("WindowWidth")) ==
                  std::to_string(settings->sizes()[other].width));
            CHECK(settings->GetEditBoxText(settings->get_id_optional("WindowHeight")) ==
                  std::to_string(settings->sizes()[other].height));
            settings->SetSelectedItemInList(settings->size_list(), current, true, true);
        }
        // the life of the town map can be turned off
        const int living = settings->get_id_optional("LivingTown");
        REQUIRE(living >= 0);
        CHECK(settings->IsCheckboxOn(living) == cfg.living_town());
        ui.save("settings_" + std::to_string(size.first) + "x" + std::to_string(size.second));
    }
}

TEST_CASE("new game: the form on a panel, the sliders show the birthday") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sMenuUi ui(true, size.first, size.second);
        if (!ui.ok) return;
        auto screen = std::make_shared<cScreenNewGame>();
        window_manager().add_window(screen);   // replaces the empty "New Game"
        window_manager().push("New Game");
        window_manager().UpdateCurrent();
        REQUIRE(g_Game);
        // the month slider used to stay on January while the day slider showed the month
        CHECK(screen->SliderValue(screen->get_id_optional("PlayerBirthMonth")) == g_Game->player().BirthMonth());
        CHECK(screen->SliderValue(screen->get_id_optional("PlayerBirthDay")) == g_Game->player().BirthDay());
        CHECK(screen->get_id_optional("Panel") >= 0);

        // stage 3c: the characters of the four rivals, left to chance at first; stage 6b: each in its district
        auto label = [&](const char* name) { return screen->GetButton(screen->get_id_optional(name))->GetLabel(); };
        auto difficulty = [&]() {
            return screen->GetTextItem(screen->get_id_optional("RivalsDifficulty"))->GetText();
        };
        CHECK(label("Rival1") == "Harbour Dive: Random");
        CHECK(label("Rival2") == "Townhouse: Random");
        CHECK(label("Rival3") == "Noble Salon: Random");
        CHECK(label("Rival4") == "Lower Town Dive: Random");
        CHECK(difficulty() == "Difficulty: Normal");
        // a click goes round: predatory, vengeful, cautious, chance
        cButton* first = screen->GetButton(screen->get_id_optional("Rival1"));
        first->Activate();
        CHECK(label("Rival1") == "Harbour Dive: Predatory");
        CHECK(g_Game->rivals().starting_character(0));
        CHECK(first->GetTooltipBody().find("Click to change it") != std::string::npos);
        first->Activate();
        CHECK(label("Rival1") == "Harbour Dive: Vengeful");
        first->Activate();
        CHECK(label("Rival1") == "Harbour Dive: Cautious");
        first->Activate();
        CHECK(label("Rival1") == "Harbour Dive: Random");
        CHECK_FALSE(g_Game->rivals().starting_character(0));
        // four predatory rivals: hard
        for (const char* name : {"Rival1", "Rival2", "Rival3", "Rival4"}) {
            screen->GetButton(screen->get_id_optional(name))->Activate();
        }
        CHECK(label("Rival3") == "Noble Salon: Predatory");
        CHECK(difficulty() == "Difficulty: Hard");
        ui.save("new_game_" + std::to_string(size.first) + "x" + std::to_string(size.second));
    }
}
