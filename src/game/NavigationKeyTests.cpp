/*
 * Tests for the keys that work on every screen: Escape goes back one screen, N ends the week. Buttons get these keys
 * from the screen XML (the `HotKey` attribute, or Escape for buttons that lead back), and their tooltips show them.
 * Drawing uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be
 * initialized, the tests do nothing.
 */

#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "doctest.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindowXML.h"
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

    /// A screen that is loaded from an XML file, without any game behind it.
    class cPlainScreen : public cInterfaceWindowXML {
    public:
        explicit cPlainScreen(const char* file) : cInterfaceWindowXML(file) {}
        using cInterfaceWindowXML::get_id;
        cButton* button(const std::string& name) { return GetButton(get_id(name)); }
    private:
        void set_ids() override {}
        void process() override {}
    };

    std::shared_ptr<cPlainScreen> add_screen(const char* file) {
        auto screen = std::make_shared<cPlainScreen>(file);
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
    auto office = add_screen("player_office_screen.xml");
    auto gangs = add_screen("gangs_screen.xml");
    auto setup = add_screen("building_setup_screen.xml");
    window_manager().PopAll();
    window_manager().push(office->name());
    window_manager().push(gangs->name());
    window_manager().push(setup->name());
    REQUIRE(window_manager().GetWindow() == setup.get());

    press(SDLK_ESCAPE);
    CHECK(window_manager().GetWindow() == gangs.get());
    press(SDLK_ESCAPE);
    CHECK(window_manager().GetWindow() == office.get());
}

TEST_CASE("buttons that lead back get Escape, and their tooltip says so") {
    sUi ui;
    if (!ui.ok) return;
    for (const char* file : {"gangs_screen.xml", "building_setup_screen.xml", "TurnSummary.xml", "LoadMenu.xml",
                             "settings.xml", "dungeon_screen.xml", "girl_management_screen.xml"}) {
        CAPTURE(file);
        auto screen = add_screen(file);
        cButton* back = screen->button("BackButton");
        REQUIRE(back);
        CHECK(back->GetShortcutName() == "Esc");
        CHECK(back->GetTooltipTitle() == "Back");
        CHECK(back->HasTooltip());
    }
}

TEST_CASE("HotKey names the key of a button") {
    sUi ui;
    if (!ui.ok) return;
    SUBCASE("Next Week is N on the building and girl screens") {
        for (const char* file : {"building_base.xml", "girl_management_screen.xml", "town_screen.xml"}) {
            CAPTURE(file);
            auto screen = add_screen(file);
            cButton* next = screen->button("Next Week");
            REQUIRE(next);
            CHECK(next->GetShortcutName() == "N");
            // the tooltip text from the XML stays
            CHECK(next->GetTooltipTitle() == "End the week");
        }
    }
    SUBCASE("Escape where a screen has no back button") {
        CHECK(add_screen("building_base.xml")->button("YourOffice")->GetShortcutName() == "Esc");
        CHECK(add_screen("in_game_menu.xml")->button("ContinueBtn")->GetShortcutName() == "Esc");
        CHECK(add_screen("NewGame.xml")->button("Cancel")->GetShortcutName() == "Esc");
    }
    SUBCASE("pressing the key presses the button") {
        auto screen = add_screen("building_base.xml");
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
