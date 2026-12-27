/*
 * Tests for the list of choices that scripts and edit boxes open (cChoice). It is drawn on a real (software)
 * renderer, and mouse and keyboard are simulated. SDL's "dummy" video driver is used, so this needs neither a display
 * nor a graphics card. If the video cannot be initialized, the tests do nothing.
 * If the environment variable WM_CHOICE_SHOTS is set to a folder, screenshots are written there.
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
#include "interface/cChoiceMessage.h"

namespace {
    constexpr int SCREEN_W = 1280;
    constexpr int SCREEN_H = 720;

    /// A graphics system and window manager that exist for the duration of a test.
    struct sGui {
        sGui() {
            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", SCREEN_W, SCREEN_H, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window = std::make_shared<cModalWindow>();
            window->load(&window_manager());
            ok = true;
        }
        ~sGui() {
            window.reset();
            if (ok) ShutdownInterface();
        }

        std::unique_ptr<cChoice> make(std::string question, std::vector<std::string> options) {
            auto choice = std::make_unique<cChoice>(0, 0, 352, 384, 0, std::move(question), std::move(options), 16,
                                                    window.get());
            choice->SetCallback([this](int c) { chosen.push_back(c); });
            return choice;
        }

        /// Draws the widget on a black screen and returns a copy of the screen.
        SDL_Surface* draw(cChoice& choice) {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            choice.Draw(gfx);
            SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch);
            return surface;
        }

        void save(cChoice& choice, const std::string& name) {
            const char* folder = std::getenv("WM_CHOICE_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = draw(choice);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        CGraphics gfx;
        bool ok = false;
        std::shared_ptr<cModalWindow> window;
        std::vector<int> chosen;
    };

    uint32_t pixel(SDL_Surface* s, int x, int y) {
        return reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(s->pixels) + y * s->pitch)[x] & 0xFFFFFF;
    }

    std::vector<std::string> numbered(int count, const std::string& text = "Option") {
        std::vector<std::string> result;
        for (int i = 0; i < count; ++i) result.push_back(text + " " + std::to_string(i + 1));
        return result;
    }

    SDL_Keysym key(SDL_Keycode code) {
        SDL_Keysym k{};
        k.sym = code;
        return k;
    }

    // click on the center of a rectangle
    bool click(cChoice& c, const choice_layout::sRect& r) {
        int x = r.x + r.w / 2, y = r.y + r.h / 2;
        c.OnMouseMove(x, y);
        return c.OnMouseClick(x, y, false);
    }
}

TEST_CASE("a short list of choices has no scroll bar") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose wisely", numbered(5));
    const auto& l = choice->layout();
    gui.save(*choice, "short");
    CHECK_FALSE(l.scrollable());
    CHECK(l.num_visible == 5);
    CHECK_FALSE(choice->OnMouseWheel(true, l.list.x + 5, l.list.y + 5, false));
    CHECK(choice->position() == 0);

    // the right edge of the list is text, not an empty column
    SDL_Surface* shot = gui.draw(*choice);
    CHECK(pixel(shot, l.list.x + l.list.w - 1, l.list.y + 1) == pixel(shot, l.list.x + l.list.w - 1, l.list.y + 5));
    SDL_FreeSurface(shot);
}

TEST_CASE("a long list of choices is drawn completely and does not overlap the scroll buttons") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    // the options and the question fill the whole width, so the text is as close to the buttons as it gets
    auto options = numbered(60, "A really quite long option text that takes up a lot of room");
    std::string question = "A rather long question that will need to be wrapped to fit. It is long, very long indeed.";
    auto choice = gui.make(question, options);
    const auto l = choice->layout();
    gui.save(*choice, "long");
    REQUIRE(l.scrollable());

    SDL_Surface* shot = gui.draw(*choice);
    // the background is the color of the first pixel inside the list, in the scroll column
    uint32_t background = pixel(shot, l.list.x + l.text_width + 1, l.list.y + l.line_height * 3);
    CHECK(background != 0);

    // between the buttons, the scroll column is empty
    int empty_from = l.up_button().y + choice_layout::BUTTON_SIZE;
    int empty_to = l.down_button().y;
    CHECK(empty_from < empty_to);
    for (int y = empty_from; y < empty_to; ++y) {
        for (int x = l.list.x + l.text_width; x < l.list.x + l.list_width; ++x) {
            if (pixel(shot, x, y) != background) {
                FAIL("text or other garbage in the scroll column at " << x << ", " << y);
            }
        }
    }
    // the question, the entries and the buttons are all drawn on the screen
    const uint32_t border = pixel(shot, l.border.x, l.border.y + 3);     // the border, in the theme's colour
    CHECK(border != 0);
    CHECK(border != background);
    CHECK(pixel(shot, l.header.x + 1, l.header.y) != 0);         // the very first row of the header
    CHECK(pixel(shot, l.header.x + l.header.w - 1, l.header.y + l.header.h - 1) != 0);
    CHECK(pixel(shot, l.border.x + l.border.w - 1, l.border.y + 5) == border);    // nothing outside the border
    CHECK(pixel(shot, l.border.x + l.border.w + 1, l.border.y + 5) == 0);
    CHECK(pixel(shot, l.up_button().x + 8, l.up_button().y + 8) != background);
    CHECK(pixel(shot, l.down_button().x + 8, l.down_button().y + 8) != background);
    SDL_FreeSurface(shot);
}

TEST_CASE("the scroll buttons scroll the list") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose", numbered(100));
    const auto l = choice->layout();
    REQUIRE(l.scrollable());
    REQUIRE(l.num_visible < 100);
    REQUIRE(choice->position() == 0);

    // up does nothing at the top
    CHECK(click(*choice, l.up_button()));
    CHECK(choice->position() == 0);

    CHECK(click(*choice, l.down_button()));
    CHECK(choice->position() == 1);
    CHECK(click(*choice, l.down_button()));
    CHECK(choice->position() == 2);
    CHECK(click(*choice, l.up_button()));
    CHECK(choice->position() == 1);

    // clicking a button does not choose anything
    CHECK(gui.chosen.empty());

    // the clicked entry is the one that is shown there
    CHECK(click(*choice, l.entry(3)));
    REQUIRE(gui.chosen.size() == 1);
    CHECK(gui.chosen[0] == 4);
}

TEST_CASE("the scroll buttons work independently of the last mouse movement") {
    // they used to only work if the (separate) hover state had been updated by a mouse move before
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose", numbered(100));
    const auto l = choice->layout();
    REQUIRE(l.scrollable());
    auto down = l.down_button();
    CHECK(choice->OnMouseClick(down.x + 4, down.y + 4, false));
    CHECK(choice->position() == 1);
    // a click next to the button, in the scroll column, is not a click on the button
    CHECK_FALSE(choice->OnMouseClick(l.list.x + l.text_width + 8, l.list.y + 3 * l.line_height, false));
    CHECK(choice->position() == 1);
    CHECK(gui.chosen.empty());
}

TEST_CASE("the scroll position stops at the ends of the list") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose", numbered(40));
    const auto l = choice->layout();
    REQUIRE(l.scrollable());
    for (int i = 0; i < 100; ++i)
        click(*choice, l.down_button());
    CHECK(choice->position() == 40 - l.num_visible);
    gui.save(*choice, "end");

    // the last entry is at the bottom
    CHECK(click(*choice, l.entry(l.num_visible - 1)));
    REQUIRE(gui.chosen.size() == 1);
    CHECK(gui.chosen[0] == 39);
}

TEST_CASE("the mouse wheel scrolls the list") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose", numbered(100));
    const auto l = choice->layout();
    REQUIRE(l.scrollable());
    int x = l.entry(2).x + 5, y = l.entry(2).y + 5;
    choice->OnMouseMove(x, y);
    CHECK(choice->selected() == 2);

    CHECK(choice->OnMouseWheel(true, x, y, false));
    CHECK(choice->position() == 1);
    // the entry below the mouse changes with the scrolling
    CHECK(choice->selected() == 3);
    CHECK(choice->OnMouseWheel(true, x, y, false));
    CHECK(choice->position() == 2);
    CHECK(choice->OnMouseWheel(false, x, y, false));
    CHECK(choice->OnMouseWheel(false, x, y, false));
    CHECK(choice->OnMouseWheel(false, x, y, false));
    CHECK(choice->position() == 0);

    // the wheel is not handled outside of the list, unless forced
    CHECK_FALSE(choice->OnMouseWheel(true, 2, 2, false));
    CHECK(choice->OnMouseWheel(true, 2, 2, true));
    CHECK(choice->position() == 1);
}

TEST_CASE("the keyboard selection of a long list is scrolled into view") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    auto choice = gui.make("Choose", numbered(100));
    const auto l = choice->layout();
    REQUIRE(l.scrollable());
    auto visible = [&] {
        return choice->selected() >= choice->position() && choice->selected() < choice->position() + l.num_visible;
    };

    // nothing selected, the first press of 'down' selects the first entry
    choice->OnKeyPress(key(SDLK_DOWN));
    CHECK(choice->selected() == 0);
    for (int i = 0; i < 60; ++i) {
        choice->OnKeyPress(key(SDLK_DOWN));
        REQUIRE(visible());
    }
    CHECK(choice->selected() == 60);
    CHECK(choice->position() > 0);
    for (int i = 0; i < 70; ++i) {
        choice->OnKeyPress(key(SDLK_UP));
        REQUIRE(visible());
    }
    // wrapped around to the end of the list
    CHECK(choice->selected() == 90);
    for (int i = 0; i < 20; ++i)
        choice->OnKeyPress(key(SDLK_DOWN));
    CHECK(choice->selected() == 10);
    CHECK(visible());
    gui.save(*choice, "keys");

    choice->OnKeyPress(key(SDLK_RETURN));
    REQUIRE(gui.chosen.size() == 1);
    CHECK(gui.chosen[0] == 10);
}

TEST_CASE("Enter without a marked choice marks the first one, a second Enter takes it") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    SDL_Keysym enter{};
    enter.sym = SDLK_RETURN;
    auto choice = gui.make("A question", {"yes", "no"});
    choice->OnKeyPress(enter);
    CHECK(gui.chosen.empty());
    CHECK(choice->selected() == 0);
    choice->OnKeyPress(enter);
    REQUIRE(gui.chosen.size() == 1);
    CHECK(gui.chosen[0] == 0);
}

TEST_CASE("choices opened by the window manager are drawn") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    std::vector<int> chosen;
    window_manager().InputChoice("A question", numbered(80), [&](int c) { chosen.push_back(c); });
    SDL_Renderer* renderer = gui.gfx.GetRenderer();
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    window_manager().Draw();

    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    // somewhere in the middle of the screen, there is something
    CHECK(pixel(shot, SCREEN_W / 2, SCREEN_H / 2) != 0);
    // a click in the middle selects something, and closes the choice
    window_manager().UpdateMouseMovement(SCREEN_W / 2 - 20, SCREEN_H / 2);
    window_manager().OnMouseClick(SCREEN_W / 2 - 20, SCREEN_H / 2, true);
    window_manager().OnMouseClick(SCREEN_W / 2 - 20, SCREEN_H / 2, false);
    CHECK(chosen.size() == 1);
    SDL_FreeSurface(shot);
}

TEST_CASE("only the dialog on top gets the keys and the mouse; those behind it wait for their turn") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }

    std::vector<int> chosen;
    int read = 0;
    window_manager().InputChoice("A question", {"yes", "no"}, [&](int c) { chosen.push_back(c); });
    window_manager().PushMessage("Behind the question", 0, [&] { ++read; });
    // moving the selection, and a click or the wheel beside the box
    window_manager().OnKeyEvent(key(SDLK_DOWN), true);
    window_manager().OnKeyEvent(key(SDLK_DOWN), false);
    window_manager().OnMouseClick(2, 2, true);
    window_manager().OnMouseClick(2, 2, false);
    window_manager().OnMouseWheel(2, 2, true);
    CHECK(read == 0);
    CHECK(chosen.empty());
    // the answer does not close the message either
    window_manager().OnKeyEvent(key(SDLK_RETURN), true);
    window_manager().OnKeyEvent(key(SDLK_RETURN), false);
    REQUIRE(chosen.size() == 1);
    CHECK(chosen.front() == 0);
    CHECK(read == 0);
    window_manager().UpdateCurrent();
    window_manager().OnKeyEvent(key(SDLK_RETURN), true);
    CHECK(read == 1);
}
