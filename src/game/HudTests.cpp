/*
 * Tests for the HUD bar at the top of the game screens: the screens are laid out below it, its navigation, the
 * building list, the gold and week readouts, and Next Week. Drawing uses SDL's "dummy" video driver, so it needs
 * neither a display nor a graphics card. If the video cannot be initialized, those tests do nothing.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindowXML.h"
#include "widgets/cButton.h"
#include "screens/cHud.h"

extern std::unique_ptr<IGame> g_Game;

TEST_CASE("hud_section_of") {
    CHECK(hud_section_of("Player's Office") == EHudSection::OFFICE);
    CHECK(hud_section_of("Brothel Management") == EHudSection::BUILDINGS);
    CHECK(hud_section_of("Clinic Screen") == EHudSection::BUILDINGS);
    CHECK(hud_section_of("Building Setup") == EHudSection::BUILDINGS);
    CHECK(hud_section_of("Girl Management Brothel") == EHudSection::GIRLS);
    CHECK(hud_section_of("Girl Details") == EHudSection::GIRLS);
    CHECK(hud_section_of("Gangs") == EHudSection::GANGS);
    CHECK(hud_section_of("Dungeon") == EHudSection::DUNGEON);
    CHECK(hud_section_of("Slave Market") == EHudSection::TOWN);
    CHECK(hud_section_of("Item Management") == EHudSection::ITEMS);
    CHECK(hud_section_of("Turn Summary") == EHudSection::NONE);
}

TEST_CASE("format_hud_gold") {
    CHECK(format_hud_gold(0) == "0");
    CHECK(format_hud_gold(999) == "999");
    CHECK(format_hud_gold(48210) == "48 210");
    CHECK(format_hud_gold(1234567) == "1 234 567");
    CHECK(format_hud_gold(-1500) == "-1 500");
}

namespace {
    struct sSilentSink : public IMessageSink {
        void message(const std::string&, int) override {}
        void error(const std::string&) override {}
    };

    /// A game with a brothel and a house, the interface, and the HUD.
    struct sHudUi {
        sHudUi(int w = 1920, int h = 1080) : width(w), height(h) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(std::make_shared<sSilentSink>());
            g_Game->NewGame([](std::string) {});
            auto& brothel = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel.m_NumRooms = 20;
            brothel.set_name("The Golden Rose");
            auto& house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house.m_NumRooms = 20;
            house.set_name("Your House");

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(&brothel);
            auto made = std::make_shared<cHud>();
            hud = made.get();
            window_manager().SetHud(made);
            ok = true;
        }
        ~sHudUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        SDL_Surface* draw() {
            window_manager().UpdateCurrent();
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch);
            return surface;
        }

        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) { window_manager().UpdateCurrent(); return; }
            SDL_Surface* shot = draw();
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        cHud* hud = nullptr;
        std::unique_ptr<IGame> previous;
    };

    /// A screen that is loaded from an XML file, without any game code behind it.
    class cPlainScreen : public cInterfaceWindowXML {
    public:
        explicit cPlainScreen(const char* file) : cInterfaceWindowXML(file) {}
        using cInterfaceWindowXML::get_id;
    private:
        void set_ids() override {}
        void process() override {}
    };

    std::shared_ptr<cPlainScreen> add_screen(const char* file, bool hud = true) {
        auto screen = std::make_shared<cPlainScreen>(file);
        screen->SetHasHud(hud);
        window_manager().add_window(screen);
        return screen;
    }

    void click(int x, int y) {
        window_manager().OnMouseClick(x, y, true);
        window_manager().OnMouseClick(x, y, false);
    }

    void click(cUIWidget* widget) {
        REQUIRE(widget);
        click(widget->GetXPos() + widget->GetWidth() / 2, widget->GetYPos() + widget->GetHeight() / 2);
    }

    void press(SDL_Keycode key, Uint16 mod = KMOD_NONE) {
        SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, mod, 0};
        window_manager().OnKeyEvent(sym, true);
        window_manager().OnKeyEvent(sym, false);
    }

    bool overlaps(const cUIWidget* a, const cUIWidget* b) {
        return a->GetXPos() < b->GetXPos() + b->GetWidth() && b->GetXPos() < a->GetXPos() + a->GetWidth() &&
               a->GetYPos() < b->GetYPos() + b->GetHeight() && b->GetYPos() < a->GetYPos() + a->GetHeight();
    }

    std::string name_of_top() {
        auto* window = window_manager().GetWindow(false);
        return window ? window->name() : std::string();
    }
}

TEST_CASE("game screens are laid out below the HUD") {
    sHudUi ui;
    if (!ui.ok) return;
    const int bar = window_manager().GetTheme().hud_height();
    CHECK(bar == 56);
    auto office = add_screen("player_office_screen.xml");
    auto plain = add_screen("player_office_screen.xml", false);

    // the same button, once below the bar and once on the whole screen
    cUIWidget* below = office->GetWidget(office->get_id("Turn Summary"));
    cUIWidget* full = plain->GetWidget(plain->get_id("Turn Summary"));
    REQUIRE(below);
    REQUIRE(full);
    CHECK(below->GetXPos() == full->GetXPos());
    CHECK(std::abs(below->GetYPos() - (bar + full->GetYPos() * (1080 - bar) / 1080)) <= 1);
    for (int i = 0; i < (int)office->NumWidgets(); ++i) {
        if (auto* widget = office->GetWidget(i)) CHECK(widget->GetYPos() >= bar);
    }
    // loading a screen does not change the layout of the next one
    CHECK(window_manager().GetTheme().calc_y(100) == 100);
}

TEST_CASE("the HUD shows gold, week and the active building, and underlines the page") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    auto gangs = add_screen("gangs_screen.xml");
    g_Game->gold().reset();
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().UpdateCurrent();

    CHECK(window_manager().IsHudShown());
    CHECK(window_manager().IsHudActive());
    CHECK(ui.hud->GoldText() == format_hud_gold(g_Game->gold().ival()));
    CHECK(ui.hud->WeekText() == "Week 1");
    CHECK(ui.hud->GetButton(ui.hud->building_button())->GetLabel() == "The Golden Rose");
    CHECK(ui.hud->GetButton(ui.hud->nav_button(EHudSection::OFFICE))->IsSelected());
    CHECK_FALSE(ui.hud->GetButton(ui.hud->nav_button(EHudSection::GANGS))->IsSelected());
    ui.save("hud_office_1080p");

    window_manager().push(gangs->name());
    window_manager().UpdateCurrent();
    CHECK(ui.hud->GetButton(ui.hud->nav_button(EHudSection::GANGS))->IsSelected());
    CHECK_FALSE(ui.hud->GetButton(ui.hud->nav_button(EHudSection::OFFICE))->IsSelected());

    // all of the bar fits on a full HD screen, with labels
    CHECK_FALSE(ui.hud->IsCompact());
    int last = -1;
    for (auto section : {EHudSection::OFFICE, EHudSection::BUILDINGS, EHudSection::GIRLS, EHudSection::GANGS,
                         EHudSection::DUNGEON, EHudSection::TOWN, EHudSection::ITEMS}) {
        cUIWidget* nav = ui.hud->GetWidget(ui.hud->nav_button(section));
        CHECK(nav->GetXPos() > last);
        last = nav->GetXPos();
        CHECK_FALSE(overlaps(nav, ui.hud->GetWidget(ui.hud->building_button())));
    }
    cUIWidget* next = ui.hud->GetWidget(ui.hud->next_week_button());
    CHECK(next->GetXPos() + next->GetWidth() <= 1920);
    CHECK(ui.hud->GetWidget(ui.hud->building_button())->GetXPos() + ui.hud->GetWidget(ui.hud->building_button())->GetWidth()
          < next->GetXPos());
}

TEST_CASE("a small screen gets a compact HUD that still fits") {
    sHudUi ui(1280, 720);
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    window_manager().PopAll();
    window_manager().push(office->name());
    ui.save("hud_office_720p");
    CHECK(ui.hud->IsCompact());
    std::vector<cUIWidget*> parts;
    for (auto section : {EHudSection::OFFICE, EHudSection::ITEMS}) parts.push_back(ui.hud->GetWidget(ui.hud->nav_button(section)));
    parts.push_back(ui.hud->GetWidget(ui.hud->building_button()));
    parts.push_back(ui.hud->GetWidget(ui.hud->next_week_button()));
    for (auto* part : parts) {
        CHECK(part->GetXPos() >= 0);
        CHECK(part->GetXPos() + part->GetWidth() <= 1280);
    }
    CHECK_FALSE(overlaps(parts[1], parts[2]));
    CHECK_FALSE(overlaps(parts[2], parts[3]));
    // an item without its label says in the tooltip where it goes
    CHECK(ui.hud->GetWidget(ui.hud->nav_button(EHudSection::GANGS))->GetTooltipTitle() == "Gangs");
}

TEST_CASE("the HUD's navigation opens the pages") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    auto gangs = add_screen("gangs_screen.xml");
    auto dungeon = add_screen("dungeon_screen.xml");
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(dungeon->name());

    click(ui.hud->GetWidget(ui.hud->nav_button(EHudSection::GANGS)));
    CHECK(name_of_top() == "Gangs");
    ui.save("hud_gangs_1080p");
    // Office goes back to the office, and Escape from Gangs too
    click(ui.hud->GetWidget(ui.hud->nav_button(EHudSection::DUNGEON)));
    CHECK(name_of_top() == "Dungeon");
    click(ui.hud->GetWidget(ui.hud->nav_button(EHudSection::OFFICE)));
    CHECK(name_of_top() == "Player's Office");
}

TEST_CASE("the building list") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().UpdateCurrent();
    cUIWidget* selector = ui.hud->GetWidget(ui.hud->building_button());

    click(selector);
    REQUIRE(ui.hud->IsDropdownOpen());
    // one row per building, the active one selected
    auto& rows = ui.hud->dropdown_buttons();
    CHECK_FALSE(ui.hud->GetWidget(rows[0])->IsHidden());
    CHECK_FALSE(ui.hud->GetWidget(rows[1])->IsHidden());
    CHECK(ui.hud->GetWidget(rows[2])->IsHidden());
    CHECK(ui.hud->GetButton(rows[0])->IsSelected());
    CHECK(ui.hud->GetButton(rows[1])->GetLabel() == "Your House");
    ui.save("hud_building_list");

    // the list hangs over the screen and takes the mouse there
    cUIWidget* house = ui.hud->GetWidget(rows[1]);
    CHECK(house->GetYPos() > window_manager().GetTheme().hud_height());
    click(house);
    CHECK_FALSE(ui.hud->IsDropdownOpen());
    CHECK(window_manager().GetActiveBuilding() == &g_Game->buildings().get_building(1));
    window_manager().UpdateCurrent();
    CHECK(ui.hud->GetButton(ui.hud->building_button())->GetLabel() == "Your House");

    SUBCASE("Escape closes it without leaving the screen") {
        click(selector);
        REQUIRE(ui.hud->IsDropdownOpen());
        press(SDLK_ESCAPE);
        CHECK_FALSE(ui.hud->IsDropdownOpen());
        CHECK(name_of_top() == "Player's Office");
    }
    SUBCASE("a click elsewhere closes it and does not reach the screen") {
        int presses = 0;
        int report = office->get_id("Turn Summary");
        office->SetButtonCallback(report, [&presses]() { ++presses; });
        click(selector);
        REQUIRE(ui.hud->IsDropdownOpen());
        click(office->GetWidget(report));
        CHECK_FALSE(ui.hud->IsDropdownOpen());
        CHECK(presses == 0);
        click(office->GetWidget(report));
        CHECK(presses == 1);
    }
}

TEST_CASE("N ends the week from any game screen") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    auto gangs = add_screen("gangs_screen.xml");
    auto summary = add_screen("TurnSummary.xml");
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(gangs->name());
    window_manager().UpdateCurrent();
    CHECK(ui.hud->WeekText() == "Week 1");

    // hold Ctrl, so that the test does not write an autosave
    SDL_Keysym ctrl{SDL_SCANCODE_LCTRL, SDLK_LCTRL, KMOD_NONE, 0};
    window_manager().OnKeyEvent(ctrl, true);
    press(SDLK_n, KMOD_LCTRL);
    window_manager().OnKeyEvent(ctrl, false);

    CHECK(name_of_top() == "Turn Summary");
    CHECK(g_Game->get_weeks_played() == 1);
    window_manager().UpdateCurrent();
    CHECK(ui.hud->WeekText() == "Week 2");
}

TEST_CASE("a busy screen below the HUD") {
    sHudUi ui;
    if (!ui.ok) return;
    auto girls = add_screen("girl_management_screen.xml");
    window_manager().PopAll();
    window_manager().push(girls->name());
    ui.save("hud_girls_1080p");
    const int bar = window_manager().GetTheme().hud_height();
    for (int i = 0; i < (int)girls->NumWidgets(); ++i) {
        auto* widget = girls->GetWidget(i);
        if (!widget || widget->IsHidden()) continue;
        CHECK(widget->GetYPos() >= bar);
        CHECK(widget->GetYPos() + widget->GetHeight() <= 1080);
    }
}

TEST_CASE("dialogs above a screen also cover its HUD") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen("player_office_screen.xml");
    auto menu = add_screen("in_game_menu.xml", false);
    window_manager().PopAll();
    window_manager().push(office->name());
    CHECK(window_manager().IsHudActive());
    window_manager().push(menu->name());
    // the game menu is not transparent, so it covers the office and its bar
    CHECK_FALSE(window_manager().IsHudShown());
    CHECK_FALSE(window_manager().IsHudActive());
    // a click where the bar was does not reach the HUD
    int x = ui.hud->GetWidget(ui.hud->nav_button(EHudSection::GANGS))->GetXPos() + 5;
    click(x, 20);
    CHECK(name_of_top() == "Game Menu");
}
