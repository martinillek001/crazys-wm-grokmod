/*
 * Tests for keyboard focus: Tab and Shift+Tab move a focus ring over the widgets of a window in reading order, and
 * Enter or Space press the focused button. Drawing uses SDL's "dummy" video driver, so it needs neither a display nor
 * a graphics card. If the video cannot be initialized, those tests do nothing.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cInterfaceWindowXML.h"

TEST_CASE("reading_order") {
    SUBCASE("rows from top to bottom, left to right within a row") {
        std::vector<SDL_Rect> rects = {
                {100, 10, 50, 40},    // 0: first row, middle
                {10, 60, 50, 40},     // 1: second row
                {10, 12, 50, 40},     // 2: first row, left, a little lower
                {200, 25, 50, 40},    // 3: first row, right: its top is less than half a widget below the row
        };
        CHECK(reading_order(rects) == std::vector<std::size_t>{2, 0, 3, 1});
    }
    SUBCASE("a column of buttons is read from the top") {
        std::vector<SDL_Rect> rects = {{0, 120, 200, 48}, {0, 0, 200, 48}, {0, 60, 200, 48}};
        CHECK(reading_order(rects) == std::vector<std::size_t>{1, 2, 0});
    }
    SUBCASE("widgets without a height still get an order") {
        std::vector<SDL_Rect> rects = {{50, 5, 10, 0}, {10, 5, 10, 0}, {10, 6, 10, 0}};
        CHECK(reading_order(rects) == std::vector<std::size_t>{1, 0, 2});
    }
    CHECK(reading_order({}).empty());
}

namespace {
    struct sUi {
        explicit sUi(int w = 1920, int h = 1080) : width(w), height(h) {
            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Light-16-9");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window = window_manager().GetModalWindow();
            ok = true;
        }
        ~sUi() {
            window.reset();
            if (ok) ShutdownInterface();
        }

        SDL_Surface* draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch);
            return surface;
        }

        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = draw();
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        int add_button(int x, int y, int& presses) {
            int id = window->AddButton("BackOff.png", "BackDisabled.png", "BackOn.png", x, y, 200, 40);
            window->SetButtonCallback(id, [&presses]() { ++presses; });
            return id;
        }

        cUIWidget* focus() const { return window_manager().GetWindow()->GetFocusedWidget(); }

        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        std::shared_ptr<cModalWindow> window;
    };

    /// A screen that is loaded from an XML file, without any game behind it.
    class cPlainScreen : public cInterfaceWindowXML {
    public:
        explicit cPlainScreen(const char* file) : cInterfaceWindowXML(file) {}
        using cInterfaceWindowXML::get_id;
    private:
        void set_ids() override {}
        void process() override {}
    };

    void press(SDL_Keycode key, Uint16 mod = KMOD_NONE) {
        SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, mod, 0};
        window_manager().OnKeyEvent(sym, true);
        window_manager().OnKeyEvent(sym, false);
    }

    void click(int x, int y) {
        window_manager().OnMouseClick(x, y, true);
        window_manager().OnMouseClick(x, y, false);
    }

    SDL_Color pixel(SDL_Surface* s, int x, int y) {
        uint32_t value = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(s->pixels) + y * s->pitch)[x];
        return SDL_Color{uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), 255};
    }

    bool is_brass(SDL_Color c) {
        // #D9A441
        return c.r > 170 && c.g > 120 && c.g < 200 && c.b < 110;
    }
}

TEST_CASE("Tab moves the focus over the buttons of a window") {
    sUi ui;
    if (!ui.ok) return;
    int first = 0, right = 0, second = 0, hidden = 0, disabled = 0;
    int first_id = ui.add_button(100, 100, first);
    int right_id = ui.add_button(400, 100, right);
    int second_id = ui.add_button(100, 160, second);
    int hidden_id = ui.add_button(100, 220, hidden);
    int disabled_id = ui.add_button(100, 280, disabled);
    ui.window->HideWidget(hidden_id, true);
    ui.window->DisableWidget(disabled_id);
    auto widget = [&](int id) { return ui.window->GetWidget(id); };

    CHECK(ui.focus() == nullptr);
    CHECK_FALSE(window_manager().IsFocusRingVisible());

    press(SDLK_TAB);
    CHECK(ui.focus() == widget(first_id));
    CHECK(window_manager().IsFocusRingVisible());
    press(SDLK_TAB);
    CHECK(ui.focus() == widget(right_id));
    // hidden and disabled buttons are skipped, and the focus wraps around
    press(SDLK_TAB);
    CHECK(ui.focus() == widget(second_id));
    press(SDLK_TAB);
    CHECK(ui.focus() == widget(first_id));
    // Shift+Tab goes back
    press(SDLK_TAB, KMOD_LSHIFT);
    CHECK(ui.focus() == widget(second_id));

    SUBCASE("Enter and Space press the focused button") {
        press(SDLK_RETURN);
        press(SDLK_SPACE);
        press(SDLK_KP_ENTER);
        CHECK(second == 3);
        CHECK(first + right + hidden + disabled == 0);
    }

    SUBCASE("the focused button gets Enter before the window") {
        int window_enter = 0;
        ui.window->AddKeyCallback(SDLK_RETURN, [&]() { ++window_enter; });
        press(SDLK_RETURN);
        CHECK(second == 1);
        CHECK(window_enter == 0);

        // after a click, the ring is gone and Enter does what the window does, not what the button did
        click(5, 5);
        CHECK_FALSE(window_manager().IsFocusRingVisible());
        CHECK(ui.focus() == nullptr);
        press(SDLK_RETURN);
        CHECK(second == 1);
        CHECK(window_enter == 1);
    }

    SUBCASE("a button that is disabled after the focus moved there is not pressed") {
        ui.window->DisableWidget(second_id);
        press(SDLK_RETURN);
        CHECK(second == 0);
        // Tab moves on from it
        press(SDLK_TAB);
        CHECK(ui.focus() == widget(first_id));
    }

    SUBCASE("the ring is drawn around the focused button") {
        auto* focused = ui.focus();
        SDL_Surface* shot = ui.draw();
        int x = focused->GetXPos();
        int y = focused->GetYPos() + focused->GetHeight() / 2;
        // the ring is 2 px of brass, 2 px away from the button
        CHECK((is_brass(pixel(shot, x - 4, y)) || is_brass(pixel(shot, x - 3, y))));
        CHECK_FALSE(is_brass(pixel(shot, x - 8, y)));
        SDL_FreeSurface(shot);
        ui.save("focus_button");

        click(5, 5);
        shot = ui.draw();
        CHECK_FALSE(is_brass(pixel(shot, x - 4, y)));
        CHECK_FALSE(is_brass(pixel(shot, x - 3, y)));
        SDL_FreeSurface(shot);
    }

    SUBCASE("opening another window hides the ring") {
        auto screen = std::make_shared<cPlainScreen>("gangs_screen.xml");
        window_manager().add_window(screen);
        window_manager().push(screen->name());
        CHECK_FALSE(window_manager().IsFocusRingVisible());
    }
}

TEST_CASE("Space ticks a focused check box") {
    sUi ui;
    if (!ui.ok) return;
    int id = -1;
    ui.window->AddCheckbox(id, 100, 100, 20, 20, "Auto", 16);
    bool state = false;
    int calls = 0;
    ui.window->SetCheckBoxCallback(id, [&](bool on) { state = on; ++calls; });
    press(SDLK_TAB);
    REQUIRE(ui.focus() == ui.window->GetWidget(id));
    press(SDLK_SPACE);
    CHECK(state);
    CHECK(ui.window->IsCheckboxOn(id));
    press(SDLK_SPACE);
    CHECK_FALSE(state);
    CHECK(calls == 2);
}

TEST_CASE("opening a window focuses its list, not a button") {
    sUi ui;
    if (!ui.ok) return;
    int presses = 0;
    int button_id = ui.add_button(100, 50, presses);
    REQUIRE(ui.window->AddListBox(100, 120, 400, 300, 1, true));
    ui.window->Focused();
    // the list is the widget that is not the button
    cUIWidget* list = ui.focus();
    REQUIRE(list);
    CHECK(list != ui.window->GetWidget(button_id));
    CHECK_FALSE(list->IsKeyboardOnlyFocus());
    CHECK(list->GetYPos() == 120);
    CHECK_FALSE(window_manager().IsFocusRingVisible());

    // the first Tab shows where the focus is, the next one moves it
    press(SDLK_TAB);
    CHECK(window_manager().IsFocusRingVisible());
    CHECK(ui.focus() == list);
    press(SDLK_TAB);
    CHECK(ui.focus() == ui.window->GetWidget(button_id));

    // a click keeps the focus of a list, since it takes the arrow keys
    press(SDLK_TAB);
    REQUIRE(ui.focus() == list);
    click(5, 5);
    CHECK_FALSE(window_manager().IsFocusRingVisible());
}

TEST_CASE("Tab over a real screen") {
    sUi ui;
    if (!ui.ok) return;
    auto screen = std::make_shared<cPlainScreen>("player_office_screen.xml");
    window_manager().add_window(screen);
    window_manager().PopAll();
    window_manager().push(screen->name());

    // the office's own Next Week is hidden, since the HUD bar has it, so Tab skips it
    cUIWidget* next_week = screen->GetWidget(screen->get_id("Next Week"));
    REQUIRE(next_week);
    CHECK(next_week->IsHidden());
    press(SDLK_TAB);
    CHECK(screen->GetFocusedWidget() == screen->GetWidget(screen->get_id("Turn Summary")));
    press(SDLK_TAB);
    CHECK(screen->GetFocusedWidget() != screen->GetWidget(screen->get_id("Turn Summary")));
    CHECK(screen->GetFocusedWidget() != next_week);
    ui.save("focus_office");
    // Shift+Tab from the first widget goes to the last one
    press(SDLK_TAB, KMOD_LSHIFT);
    press(SDLK_TAB, KMOD_LSHIFT);
    CHECK(screen->GetFocusedWidget() != screen->GetWidget(screen->get_id("Next Week")));
    CHECK(screen->GetFocusedWidget() != nullptr);
}
