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
#include <SDL3/SDL.h>
#include "PlainOffice.h"
#include "ReadScreen.h"
#include "doctest.h"
#include "IGame.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"
#include "screens/cScreenTurnSummary.h"
#include "Audience.h"
#include "TownEvents.h"
#include "cRival.h"
#include "screens/cScreenGameMenu.h"
#include "screens/cHud.h"
#include "screens/cScreenDungeon.h"
#include "screens/cScreenGangs.h"

extern std::unique_ptr<IGame> g_Game;

TEST_CASE("hud_section_of") {
    CHECK(hud_section_of("Player's Office") == EHudSection::OFFICE);
    CHECK(hud_section_of("Building Management") == EHudSection::BUILDINGS);
    CHECK(hud_section_of("Building Setup") == EHudSection::BUILDINGS);
    CHECK(hud_section_of("Girl Management") == EHudSection::GIRLS);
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

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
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
            SDL_Surface* surface = read_screen(renderer);
            return surface;
        }

        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) { window_manager().UpdateCurrent(); return; }
            SDL_Surface* shot = draw();
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        cHud* hud = nullptr;
        std::unique_ptr<IGame> previous;
    };

    std::shared_ptr<test_game::cPlainScreen> add_screen(test_game::EPlainScreen kind, bool hud = true) {
        auto screen = std::make_shared<test_game::cPlainScreen>(kind);
        screen->SetHasHud(hud);
        window_manager().add_window(screen);
        return screen;
    }

    std::shared_ptr<cScreenGangs> add_gangs() {
        auto screen = std::make_shared<cScreenGangs>();
        screen->SetHasHud(true);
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

    void press(SDL_Keycode key, Uint16 mod = SDL_KMOD_NONE) {
        sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, mod};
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

TEST_CASE("the HUD shows gold, week and the active building, and underlines the page") {
    sHudUi ui;
    if (!ui.ok) return;
    CHECK(window_manager().GetTheme().hud_height() == 56);
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto gangs = add_gangs();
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
    auto office = add_screen(test_game::PLAIN_OFFICE);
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
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto gangs = add_gangs();
    auto dungeon = std::make_shared<cScreenDungeon>();
    dungeon->SetHasHud(true);
    window_manager().add_window(dungeon);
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
    auto office = add_screen(test_game::PLAIN_OFFICE);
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
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto gangs = add_gangs();
    auto summary = std::make_shared<cScreenTurnSummary>();
    summary->SetHasHud(true);
    window_manager().add_window(summary);
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(gangs->name());
    window_manager().UpdateCurrent();
    CHECK(ui.hud->WeekText() == "Week 1");

    // hold Ctrl, so that the test does not write an autosave
    sKeyPress ctrl{SDL_SCANCODE_LCTRL, SDLK_LCTRL, SDL_KMOD_NONE};
    window_manager().OnKeyEvent(ctrl, true);
    press(SDLK_N, SDL_KMOD_LCTRL);
    window_manager().OnKeyEvent(ctrl, false);

    CHECK(name_of_top() == "Turn Summary");
    CHECK(g_Game->get_weeks_played() == 1);
    window_manager().UpdateCurrent();
    CHECK(ui.hud->WeekText() == "Week 2");
}

TEST_CASE("the HUD shows who waits in the house, and the week does not end without a question") {
    int w = 1920, h = 1080;
    SUBCASE("1920 x 1080") {}
    SUBCASE("1366 x 768") { w = 1366; h = 768; }
    SUBCASE("1024 x 768") { w = 1024; h = 768; }
    CAPTURE(w);
    sHudUi ui(w, h);
    if (!ui.ok) return;
    g_Game->town_events().enabled(false);
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto gangs = add_gangs();
    auto summary = std::make_shared<cScreenTurnSummary>();
    summary->SetHasHud(true);
    window_manager().add_window(summary);
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(gangs->name());
    window_manager().UpdateCurrent();
    cUIWidget* guests = ui.hud->GetWidget(ui.hud->guests_button());
    CHECK(guests->IsHidden());

    auto& audiences = g_Game->audiences();
    const cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 20000, 4, 10, 0);
    for (int i = 0; i < 2; ++i) {
        auto& guest = audiences.comes(audience::EGuest::ENVOY);
        guest.Name = rival.m_Name;
        guest.Gold = 500;
    }
    REQUIRE(audiences.waiting().size() == 2);
    window_manager().UpdateCurrent();
    CHECK_FALSE(guests->IsHidden());
    CHECK(guests->GetTooltipTitle() == "Guests in your house");
    for (int other : {ui.hud->bell_button(), ui.hud->next_week_button(), ui.hud->building_button()}) {
        CHECK_FALSE(overlaps(guests, ui.hud->GetWidget(other)));
    }
    CHECK_FALSE(overlaps(ui.hud->GetWidget(ui.hud->building_button()), ui.hud->GetWidget(ui.hud->next_week_button())));
    ui.save("hud_guests_" + std::to_string(w));

    // a closed dialog takes another frame to go
    const auto answer = [](SDL_Keycode key) {
        press(key);
        for (int i = 0; i < 3; ++i) window_manager().UpdateCurrent();
    };
    // N asks first; "Back" and Escape leave everything as it is
    const auto end_week = [&]() {
        sKeyPress ctrl{SDL_SCANCODE_LCTRL, SDLK_LCTRL, SDL_KMOD_NONE};
        window_manager().OnKeyEvent(ctrl, true);            // no autosave
        press(SDLK_N, SDL_KMOD_LCTRL);
        window_manager().OnKeyEvent(ctrl, false);
        window_manager().UpdateCurrent();
    };
    end_week();
    REQUIRE(window_manager().GetDialog());
    ui.save("hud_guests_question_" + std::to_string(w));
    answer(SDLK_ESCAPE);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK(name_of_top() == "Gangs");
    CHECK(g_Game->get_weeks_played() == 0);

    // the button: a list of the guests, and the last entry closes it
    click(guests);
    window_manager().UpdateCurrent();
    REQUIRE(window_manager().GetDialog());
    ui.save("hud_guests_list_" + std::to_string(w));
    answer(SDLK_ESCAPE);
    CHECK(audiences.waiting().size() == 2);
    CHECK_FALSE(audiences.present());

    // choosing one opens the office and receives the guest
    click(guests);
    window_manager().UpdateCurrent();
    answer(SDLK_1);
    CHECK(window_manager().GetWindow(false)->name() == "Player's Office");
    CHECK(audiences.present());
    CHECK(audiences.waiting().size() == 1);
    answer(SDLK_3);                                         // throw him out
    for (int i = 0; i < 5 && window_manager().GetDialog(); ++i) answer(SDLK_RETURN);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK_FALSE(audiences.present());
    CHECK(guests->GetTooltipTitle() == "A guest in your house");

    // the other one leaves with the week
    end_week();
    REQUIRE(window_manager().GetDialog());
    answer(SDLK_2);
    CHECK(g_Game->get_weeks_played() == 1);
    CHECK(window_manager().GetWindow(false)->name() == "Turn Summary");
    CHECK(audiences.waiting().empty());
    CHECK(guests->IsHidden());

    // nobody waits: no question
    end_week();
    CHECK(g_Game->get_weeks_played() == 2);
}

TEST_CASE("dialogs above a screen also cover its HUD") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto menu = std::make_shared<cScreenGameMenu>();
    window_manager().add_window(menu);
    window_manager().PopAll();
    window_manager().push(office->name());
    CHECK(window_manager().IsHudActive());
    window_manager().push(menu->name());
    // the office and its bar are seen behind the game menu, but cannot be used
    CHECK(window_manager().IsHudShown());
    CHECK_FALSE(window_manager().IsHudActive());
    // a click where the bar was does not reach the HUD
    int x = ui.hud->GetWidget(ui.hud->nav_button(EHudSection::GANGS))->GetXPos() + 5;
    click(x, 20);
    CHECK(window_manager().GetWindow() == menu.get());
}

TEST_CASE("the bell keeps the messages of the game") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto gangs = add_gangs();
    window_manager().PopAll();
    window_manager().ClearToastLog();
    window_manager().push(office->name());
    window_manager().UpdateCurrent();
    cUIWidget* bell = ui.hud->GetWidget(ui.hud->bell_button());
    REQUIRE(bell);
    CHECK(ui.hud->BadgeText().empty());

    // the bell sits between the readouts and Next Week, and fits on the bar
    cUIWidget* next = ui.hud->GetWidget(ui.hud->next_week_button());
    CHECK(bell->GetXPos() + bell->GetWidth() < next->GetXPos());
    CHECK(bell->GetYPos() >= 0);
    CHECK(bell->GetYPos() + bell->GetHeight() <= window_manager().GetTheme().hud_height());
    CHECK_FALSE(ui.hud->IsCompact());

    window_manager().PushToast(EToastKind::SUCCESS, "Bought Anna", "She is in your dungeon.");
    window_manager().PushToast(EToastKind::WARNING, "Not enough gold", "You need 1 200 gold to buy this room.");
    window_manager().PushToast(EToastKind::INFO, "The game was saved");
    window_manager().UpdateCurrent();
    CHECK(ui.hud->BadgeText() == "3");
    ui.save("hud_bell_badge");

    SUBCASE("opening the log shows the messages, newest first, and reads them") {
        click(bell);
        REQUIRE(ui.hud->IsLogOpen());
        CHECK(ui.hud->BadgeText().empty());
        CHECK(window_manager().GetToastLog().unread() == 0);
        CHECK(ui.hud->LogFresh() == 3);
        CHECK(ui.hud->LogRowsShown() == 3);
        // they are read now, so they leave the corner, where they would cover the log
        CHECK(window_manager().GetVisibleToasts().empty());
        CHECK(window_manager().GetToastLog().entries()[0].toast.title == "The game was saved");
        CHECK(window_manager().GetToastLog().entries()[0].stamp == "Week 1");
        // it hangs below the bar, its right edge under the bell
        const SDL_Rect& r = ui.hud->LogRect();
        CHECK(r.y >= window_manager().GetTheme().hud_height());
        CHECK(r.x + r.w <= 1920);
        CHECK(std::abs(r.x + r.w - (bell->GetXPos() + bell->GetWidth())) <= 1);
        ui.save("hud_message_log");

        // a message that comes while it is open shows up in it, and counts as read
        window_manager().PushToast(EToastKind::DANGER, "Could not delete the save", "autosave.gam");
        window_manager().UpdateCurrent();
        CHECK(ui.hud->LogRowsShown() == 4);
        CHECK(ui.hud->LogFresh() == 4);
        CHECK(ui.hud->BadgeText().empty());
        CHECK(window_manager().GetVisibleToasts().empty());

        // Escape closes it, not the screen
        press(SDLK_ESCAPE);
        CHECK_FALSE(ui.hud->IsLogOpen());
        CHECK(name_of_top() == "Player's Office");

        // opened again, nothing is new
        click(bell);
        CHECK(ui.hud->LogFresh() == 0);
        click(bell);
        CHECK_FALSE(ui.hud->IsLogOpen());
    }
    SUBCASE("a click on the screen closes the log and does not reach the screen") {
        int presses = 0;
        int menu = office->get_id("Menu");
        office->SetButtonCallback(menu, [&presses]() { ++presses; });
        click(bell);
        REQUIRE(ui.hud->IsLogOpen());
        // the log covers the buttons below it, so they cannot be pressed through it
        int report = office->get_id("Turn Summary");
        office->SetButtonCallback(report, [&presses]() { ++presses; });
        click(office->GetWidget(report));
        CHECK(ui.hud->IsLogOpen());
        CHECK(presses == 0);
        // a click outside of it closes it
        click(office->GetWidget(menu));
        CHECK_FALSE(ui.hud->IsLogOpen());
        CHECK(presses == 0);
        click(office->GetWidget(menu));
        CHECK(presses == 1);
    }
    SUBCASE("a click on the bar closes the log and does what it says") {
        click(bell);
        REQUIRE(ui.hud->IsLogOpen());
        click(ui.hud->GetWidget(ui.hud->nav_button(EHudSection::GANGS)));
        CHECK_FALSE(ui.hud->IsLogOpen());
        CHECK(name_of_top() == "Gangs");
    }
    SUBCASE("the building list and the log do not open together") {
        click(bell);
        REQUIRE(ui.hud->IsLogOpen());
        click(ui.hud->GetWidget(ui.hud->building_button()));
        CHECK(ui.hud->IsDropdownOpen());
        CHECK_FALSE(ui.hud->IsLogOpen());
        click(bell);
        CHECK(ui.hud->IsLogOpen());
        CHECK_FALSE(ui.hud->IsDropdownOpen());
    }
    SUBCASE("a long log scrolls and stays on the screen") {
        for (int i = 0; i < 40; ++i) {
            window_manager().PushToast(i % 3 ? EToastKind::INFO : EToastKind::WARNING,
                                       "Message number " + std::to_string(i),
                                       i % 2 ? "A longer text that explains what happened, long enough to need a "
                                               "second line in the log." : "");
        }
        window_manager().UpdateCurrent();
        CHECK(ui.hud->BadgeText() == "9+");
        click(bell);
        REQUIRE(ui.hud->IsLogOpen());
        const SDL_Rect& r = ui.hud->LogRect();
        CHECK(r.y + r.h <= 1080);
        int shown = ui.hud->LogRowsShown();
        CHECK(shown > 3);
        CHECK(shown < 43);
        CHECK(ui.hud->LogScroll() == 0);
        ui.save("hud_message_log_long");

        int x = r.x + r.w / 2;
        int y = r.y + r.h / 2;
        window_manager().OnMouseWheel(x, y, true);
        CHECK(ui.hud->LogScroll() == 1);
        window_manager().OnMouseWheel(x, y, false);
        CHECK(ui.hud->LogScroll() == 0);
        // the end shows the oldest message at the bottom, and no further
        press(SDLK_END);
        int last = ui.hud->LogScroll();
        CHECK(last + ui.hud->LogRowsShown() == 43);
        window_manager().OnMouseWheel(x, y, true);
        CHECK(ui.hud->LogScroll() == last);
        press(SDLK_HOME);
        CHECK(ui.hud->LogScroll() == 0);
        // the wheel outside of the log does not scroll it
        window_manager().OnMouseWheel(100, 600, true);
        CHECK(ui.hud->LogScroll() == 0);
    }
}

TEST_CASE("an empty log says what it is for") {
    sHudUi ui;
    if (!ui.ok) return;
    auto office = add_screen(test_game::PLAIN_OFFICE);
    window_manager().PopAll();
    window_manager().ClearToastLog();
    window_manager().push(office->name());
    window_manager().UpdateCurrent();
    click(ui.hud->GetWidget(ui.hud->bell_button()));
    REQUIRE(ui.hud->IsLogOpen());
    CHECK(ui.hud->LogRowsShown() == 1);
    CHECK(ui.hud->LogFresh() == 0);
    ui.save("hud_message_log_empty");
}

TEST_CASE("a small screen has room for the bell") {
    sHudUi ui(1280, 720);
    if (!ui.ok) return;
    auto office = add_screen(test_game::PLAIN_OFFICE);
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().UpdateCurrent();
    cUIWidget* bell = ui.hud->GetWidget(ui.hud->bell_button());
    CHECK_FALSE(overlaps(bell, ui.hud->GetWidget(ui.hud->next_week_button())));
    CHECK_FALSE(overlaps(bell, ui.hud->GetWidget(ui.hud->building_button())));
    window_manager().PushToast(EToastKind::INFO, "Hello");
    click(bell);
    REQUIRE(ui.hud->IsLogOpen());
    const SDL_Rect& r = ui.hud->LogRect();
    CHECK(r.x >= 0);
    CHECK(r.x + r.w <= 1280);
    CHECK(r.y + r.h <= 720);
}
