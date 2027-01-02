/*
 * Tests for the keys that work on every screen: Escape goes back one screen, N ends the week. Buttons get these keys
 * from the screen XML (the `HotKey` attribute, or Escape for buttons that lead back), and their tooltips show them.
 * Drawing uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be
 * initialized, the tests do nothing.
 */

#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "PlainOffice.h"
#include "doctest.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"

namespace {
    struct sUi {
        sUi() {
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", 1920, 1080, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            ok = true;
        }
        ~sUi() {
            if (ok) ShutdownInterface();
        }

        CGraphics gfx;
        bool ok = false;
    };

    std::shared_ptr<test_game::cPlainScreen> add_screen(test_game::EPlainScreen kind, const char* name = "") {
        auto screen = std::make_shared<test_game::cPlainScreen>(kind);
        if (*name) screen->set_name(name);
        window_manager().add_window(screen);
        return screen;
    }

    void press(SDL_Keycode key, Uint16 mod = SDL_KMOD_NONE) {
        sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, mod};
        window_manager().OnKeyEvent(sym, true);
        window_manager().OnKeyEvent(sym, false);
    }
}

TEST_CASE("Escape goes back one screen") {
    sUi ui;
    if (!ui.ok) return;
    auto office = add_screen(test_game::PLAIN_OFFICE);
    auto girls = add_screen(test_game::PLAIN_TOWN, "Girls");
    auto setup = add_screen(test_game::PLAIN_TOWN);
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(girls->name());
    window_manager().push(setup->name());
    REQUIRE(window_manager().GetWindow() == setup.get());

    press(SDLK_ESCAPE);
    CHECK(window_manager().GetWindow() == girls.get());
    press(SDLK_ESCAPE);
    CHECK(window_manager().GetWindow() == office.get());
}

TEST_CASE("HotKey names the key of a button") {
    sUi ui;
    if (!ui.ok) return;
    SUBCASE("it is the shortcut of the button") {
        auto screen = add_screen(test_game::PLAIN_TOWN);
        cButton* next = screen->button("Next Week");
        REQUIRE(next);
        CHECK(next->GetShortcutName() == "N");
        CHECK(next->GetTooltipTitle() == "End the week");
    }
    SUBCASE("pressing the key presses the button") {
        auto screen = add_screen(test_game::PLAIN_TOWN);
        window_manager().PopAll();
        window_manager().push(screen->name());
        int presses = 0;
        screen->SetButtonCallback(screen->get_id("Next Week"), [&presses]() { ++presses; });
        press(SDLK_N);
        CHECK(presses == 1);
        // Ctrl+N is still Next Week; the button decides about the autosave
        press(SDLK_N, SDL_KMOD_LCTRL);
        CHECK(presses == 2);
    }
}
