/*
 * Tests for the dialog windows (cDialog): messages, choices, and questions with a text field. They are laid out by
 * RmlUi and drawn on a real (software) renderer, and mouse and keyboard are simulated. SDL's "dummy" video driver is
 * used, so this needs neither a display nor a graphics card. If the video cannot be initialized, the tests do nothing.
 * If the environment variable WM_CHOICE_SHOTS is set to a folder, screenshots are written there.
 */

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "CLog.h"
#include "interface/CGraphics.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cRmlUi.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/sColor.h"
#include "widgets/cDialog.h"

namespace {
    /// All tests draw a dialog only once, when one that slides in could not be seen yet.
    const bool g_Still = (cRmlUi::set_animated(false), true);

    /// Counts how often it is opened and comes back.
    class cBehind : public cInterfaceWindow {
    public:
        cBehind() : cInterfaceWindow("Behind") {}
        void process() override {}
        void init(bool back) override { ++(back ? returns : opens); }
        int opens = 0, returns = 0;
    };

    /// A graphics system and a window manager with one screen, for the duration of a test.
    struct sGui {
        explicit sGui(int width = 1280, int height = 720) {
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            behind = std::make_shared<cBehind>();
            window_manager().add_window(behind);
            window_manager().push("Behind");
            ok = true;
        }
        ~sGui() {
            if (ok) ShutdownInterface();
        }

        cDialog* dialog() { return window_manager().GetDialog(); }
        std::string text() { return dialog() ? dialog()->content().text : std::string{}; }
        void press(SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE) {
            sKeyPress key{};
            key.sym = code;
            key.mod = mod;
            window_manager().OnKeyEvent(key, true);
            window_manager().OnKeyEvent(key, false);
            window_manager().UpdateCurrent();
        }
        void click(int x, int y) {
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        void click(const SDL_Rect& r) { click(r.x + r.w / 2, r.y + r.h / 2); }
        SDL_Rect find(const std::string& selector, std::size_t index = 0) {
            const auto found = dialog()->Find(selector);
            REQUIRE(found.size() > index);
            return found[index];
        }

        /// Draws everything on a black screen and returns a copy of it.
        SDL_Surface* draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 60, 70, 60, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            return read_screen(renderer);
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_CHOICE_SHOTS");
            SDL_Surface* shot = draw();
            if (folder) SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        CGraphics gfx;
        bool ok = false;
        std::shared_ptr<cBehind> behind;
        std::vector<int> chosen;
        std::function<void(int)> choose = [this](int c) { chosen.push_back(c); };
    };

    bool inside(const SDL_Rect& inner, const SDL_Rect& outer) {
        return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w
               && inner.y + inner.h <= outer.y + outer.h;
    }

    /// As `inside`, with a pixel for rounding.
    bool nearly_inside(const SDL_Rect& inner, const SDL_Rect& outer) {
        return inside(inner, {outer.x - 1, outer.y - 1, outer.w + 2, outer.h + 2});
    }

    std::vector<std::string> numbered(int count, const std::string& text = "Option") {
        std::vector<std::string> result;
        for (int i = 0; i < count; ++i) result.push_back(text + " " + std::to_string(i + 1));
        return result;
    }

    const std::string LONG_TEXT = [] {
        std::string text;
        for (int i = 1; i < 60; ++i) text += "This is the sentence number " + std::to_string(i) + " of a very long story about the town.\n";
        return text;
    }();
}

TEST_CASE("a message is closed by any key and by a click anywhere") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    int read = 0;
    auto show = [&](int color = 0) { window_manager().PushMessage("Guard: \"Halt! Who goes there?\"", color, [&] { ++read; }); };

    show();
    REQUIRE(gui.dialog());
    gui.save("dialog_message");
    // keys that only go with others do not
    gui.press(SDLK_LSHIFT, SDL_KMOD_LSHIFT);
    gui.press(SDLK_PRINTSCREEN);
    CHECK(read == 0);
    gui.press(SDLK_SPACE);
    CHECK(read == 1);
    gui.press(SDLK_UNKNOWN);
    CHECK(window_manager().GetWindow() == gui.behind.get());
    CHECK(gui.behind->returns == 1);

    show(COLOR_WARNING);
    gui.save("dialog_message_warning");
    gui.click(5, 5);
    CHECK(read == 2);
    show();
    gui.click(gui.find("#next"));
    CHECK(read == 3);
    show();
    window_manager().OnMouseWheel(5, 5, true);
    CHECK(read == 4);

    // the button that opened it is released only now: that is no answer
    window_manager().UpdateCurrent();
    window_manager().UpdateCurrent();
    window_manager().OnMouseClick(5, 5, true);
    show();
    window_manager().OnMouseClick(5, 5, false);
    CHECK(read == 4);
}

TEST_CASE("the screen behind a dialog can still be seen, whatever was drawn before") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    window_manager().PushMessage("Look around you.", 0);
    for (SDL_BlendMode mode : {SDL_BLENDMODE_NONE, SDL_BLENDMODE_BLEND}) {
        SDL_SetRenderDrawBlendMode(gui.gfx.GetRenderer(), mode);
        SDL_Surface* shot = gui.draw();
        Uint8 r = 0, g = 0, b = 0;
        SDL_ReadSurfacePixel(shot, 640, 100, &r, &g, &b, nullptr);
        SDL_DestroySurface(shot);
        // the green of the test screen, only a little darker
        CHECK(g > r);
        CHECK(g > 40);
        CHECK(g < 70);
        SDL_BlendMode after = SDL_BLENDMODE_INVALID;
        SDL_GetRenderDrawBlendMode(gui.gfx.GetRenderer(), &after);
        CHECK(after == mode);
    }
}

TEST_CASE("a long message is read page by page") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    int read = 0;
    window_manager().PushMessage(LONG_TEXT, COLOR_NEUTRAL, [&] { ++read; });
    const SDL_Rect box = gui.find("#box");
    CHECK(inside(box, {0, 0, 1280, 720}));
    CHECK(inside(gui.find("#next"), box));
    gui.save("dialog_message_long");
    int pages = 0;
    while (read == 0 && pages < 30) {
        gui.press(SDLK_RETURN);
        ++pages;
    }
    CHECK(read == 1);
    CHECK(pages > 2);
    CHECK(pages < 15);
}

TEST_CASE("H hides a dialog to show the picture behind it, any key brings it back") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    int read = 0;
    window_manager().PushMessage("Look at her", 0, [&] { ++read; });
    gui.press(SDLK_H);
    CHECK(gui.dialog()->IsHidden());
    gui.press(SDLK_RETURN);
    CHECK_FALSE(gui.dialog()->IsHidden());
    gui.press(SDLK_H);
    gui.click(20, 20);
    CHECK_FALSE(gui.dialog()->IsHidden());
    CHECK(read == 0);
    gui.press(SDLK_RETURN);
    CHECK(read == 1);
}

TEST_CASE("a choice is taken with the mouse, with the arrows and Enter, or with its number") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    const std::vector<std::string> options = {"Pay the guard. (500 gold)", "Pay only for the champagne. (300 gold)",
                                              "Excuse yourself (for now)"};
    auto ask = [&] { window_manager().InputChoice("How do you respond?", options, gui.choose); };

    ask();
    REQUIRE(gui.dialog());
    CHECK(gui.dialog()->Find(".option").size() == 3);
    // only a price is taken out of the text
    CHECK(gui.dialog()->Find(".price").size() == 2);
    // the mouse marks, and the click takes
    const SDL_Rect second = gui.find(".option", 1);
    window_manager().UpdateMouseMovement(second.x + 50, second.y + 10);
    CHECK(gui.dialog()->marked() == 1);
    gui.save("dialog_choice");
    // next to the options, nothing happens
    gui.click(5, 5);
    CHECK(gui.chosen.empty());
    gui.click(second);
    CHECK(gui.chosen == std::vector<int>{1});

    // the first Enter only marks the first one
    ask();
    gui.press(SDLK_RETURN);
    CHECK(gui.chosen.size() == 1);
    CHECK(gui.dialog()->marked() == 0);
    gui.press(SDLK_UP);
    CHECK(gui.dialog()->marked() == 2);
    gui.press(SDLK_DOWN);
    gui.press(SDLK_TAB);
    CHECK(gui.dialog()->marked() == 1);
    gui.press(SDLK_DOWN);
    gui.press(SDLK_RETURN);
    CHECK(gui.chosen == std::vector<int>{1, 2});

    ask();
    gui.press(SDLK_4);
    CHECK(gui.chosen.size() == 2);
    gui.press(SDLK_KP_1);
    CHECK(gui.chosen == std::vector<int>{1, 2, 0});
}

TEST_CASE("Esc takes the way back of a choice, if it has one") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    window_manager().InputChoice("What would you like to do?", {"Talk", "Cancel"}, gui.choose);
    gui.press(SDLK_ESCAPE);
    CHECK(gui.dialog());
    CHECK(gui.chosen.empty());
    gui.press(SDLK_1);
    window_manager().InputChoice("What would you like to do?", {"Talk", "Cancel"}, gui.choose, {}, 1);
    gui.press(SDLK_ESCAPE);
    CHECK_FALSE(gui.dialog());
    CHECK(gui.chosen == std::vector<int>{0, 1});
}

TEST_CASE("a picture, a long text and many answers fit on the screen together") {
    for (const auto& size : {std::make_pair(1920, 1080), std::make_pair(1024, 768), std::make_pair(1366, 768)}) {
        sGui gui(size.first, size.second);
        if (!gui.ok) { MESSAGE("no video: skipped"); return; }
        const sDialogPicture picture{"Resources/Themes/Default/Backdrops/main_menu.jpg", "Elsa", "a new girl"};
        window_manager().PushMessage("Before", 0, [&] {
            window_manager().PushMessage(LONG_TEXT, 0, [&] {
                window_manager().InputChoice("What now?", numbered(12, "An answer, number"), gui.choose, picture);
            }, picture);
        }, picture);
        while (gui.dialog()->content().kind != sDialog::CHOICE) gui.press(SDLK_RETURN);
        CHECK(inside(gui.find("#box"), {0, 0, size.first, size.second}));
        CHECK(nearly_inside(gui.find("#options"), gui.find("#box")));
        for (int i = 0; i < 12; ++i) gui.press(SDLK_DOWN);
        CHECK(nearly_inside(gui.find(".option.marked"), gui.find("#options")));
        gui.save("dialog_full_" + std::to_string(size.first));
    }
}

TEST_CASE("a long list of choices stays on the screen and scrolls to what is marked") {
    for (const auto& size : {std::make_pair(1920, 1080), std::make_pair(1024, 768), std::make_pair(1280, 720)}) {
        sGui gui(size.first, size.second);
        if (!gui.ok) { MESSAGE("no video: skipped"); return; }
        const std::string question = "A rather long question that will need to be wrapped to fit. It is long, very long indeed.";
        window_manager().InputChoice(question + "\n" + question, numbered(100, "A really quite long option text that takes up a lot of room in the window, number"), gui.choose);
        const SDL_Rect box = gui.find("#box"), list = gui.find("#options");
        CHECK(inside(box, {0, 0, size.first, size.second}));
        CHECK(inside(list, box));
        gui.save("dialog_choice_long_" + std::to_string(size.first));
        for (int i = 0; i < 61; ++i) gui.press(SDLK_DOWN);
        CHECK(gui.dialog()->marked() == 60);
        CHECK(nearly_inside(gui.find(".option.marked"), list));
        gui.press(SDLK_HOME);
        for (int i = 0; i < 70; ++i) gui.press(SDLK_UP);
        CHECK(gui.dialog()->marked() == 90);
        CHECK(nearly_inside(gui.find(".option.marked"), list));
        gui.save("dialog_choice_end_" + std::to_string(size.first));

        // the wheel scrolls the list, but not past its ends
        const int top = gui.find(".option", 0).y;
        window_manager().UpdateMouseMovement(list.x + 30, list.y + 30);
        window_manager().OnMouseWheel(list.x + 30, list.y + 30, false);
        CHECK(gui.find(".option", 0).y > top);
        for (int i = 0; i < 200; ++i) window_manager().OnMouseWheel(list.x + 30, list.y + 30, false);
        CHECK(std::abs(gui.find(".option", 0).y - list.y) <= 1);
        // what is clicked is what is shown there
        gui.click(gui.find(".option", 1));
        CHECK(gui.chosen == std::vector<int>{1});
    }
}

TEST_CASE("only the dialog on top gets the keys and the mouse; those behind it wait for their turn") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    int read = 0;
    window_manager().InputChoice("A question", {"yes", "no"}, gui.choose);
    window_manager().PushMessage("Behind the question", 0, [&] { ++read; });
    gui.press(SDLK_DOWN);
    gui.click(2, 2);
    window_manager().OnMouseWheel(2, 2, true);
    CHECK(read == 0);
    CHECK(gui.chosen.empty());
    // the answer does not close the message either
    gui.press(SDLK_RETURN);
    CHECK(gui.chosen == std::vector<int>{0});
    CHECK(read == 0);
    CHECK(gui.text() == "Behind the question");
    gui.press(SDLK_RETURN);
    CHECK(read == 1);
}

TEST_CASE("a story goes on in the same window, and the last message can still be read") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    window_manager().PushMessage("You meet a guard.", 0, [&] {
        window_manager().PushMessage("Guard: \"For a tip, I see nothing.\"", 0, [&] {
            window_manager().InputChoice("How do you respond?", {"Pay (20 gold)", "Leave"}, [&](int c) {
                gui.chosen.push_back(c);
                window_manager().PushMessage("You leave.", 0);
            });
        });
    });
    gui.press(SDLK_RETURN);
    CHECK(gui.text() == "Guard: \"For a tip, I see nothing.\"");
    CHECK(gui.dialog()->content().before == "You meet a guard.");
    gui.save("dialog_story_2");
    gui.press(SDLK_RETURN);
    // the question is asked below what the guard said
    CHECK(gui.text() == "Guard: \"For a tip, I see nothing.\"");
    CHECK(gui.dialog()->content().question == "How do you respond?");
    gui.save("dialog_story_3");
    gui.press(SDLK_2);
    CHECK(gui.text() == "You leave.");
    CHECK(gui.dialog()->content().before.empty());
    CHECK(gui.behind->returns == 0);
    gui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    // the screen is told once, when the story is over
    CHECK(gui.behind->returns == 1);
    // and a later question has nothing to do with it
    window_manager().InputChoice("", {"yes", "no"}, gui.choose);
    CHECK(gui.text() == "What do you do?");
    CHECK(gui.dialog()->content().question.empty());
}

TEST_CASE("an amount is typed in") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    std::vector<int> amounts;
    std::vector<cInterfaceWindow*> tops;
    auto ask = [&](int value) {
        window_manager().InputInteger([&](int amount) {
            amounts.push_back(amount);
            tops.push_back(window_manager().GetWindow());
        }, value, "How much gold do you take to the bank?");
    };
    ask(1500);
    gui.save("dialog_amount");
    gui.press(SDLK_RETURN);
    CHECK(amounts == std::vector<int>{1500});
    // the window is gone before the amount arrives, and the screen has been told
    CHECK(tops.back() == gui.behind.get());
    CHECK(gui.behind->returns == 1);

    // what is typed replaces the suggestion; only digits count
    ask(1500);
    window_manager().OnTextInput("2");
    window_manager().OnTextInput("x");
    window_manager().OnTextInput("5");
    gui.press(SDLK_RETURN);
    CHECK(amounts.back() == 25);
    ask(1500);
    gui.press(SDLK_END);
    gui.press(SDLK_BACKSPACE);
    gui.press(SDLK_RETURN);
    CHECK(amounts.back() == 150);
    ask(0);
    window_manager().OnTextInput("99999999999999");
    gui.press(SDLK_RETURN);
    CHECK(amounts.back() == 2147483647);

    // without an answer, there is no call
    const auto count = amounts.size();
    ask(7);
    gui.press(SDLK_ESCAPE);
    CHECK_FALSE(gui.dialog());
    ask(7);
    gui.click(gui.find("#cancel"));
    CHECK_FALSE(gui.dialog());
    ask(7);
    gui.press(SDLK_TAB);
    gui.press(SDLK_RETURN);
    CHECK_FALSE(gui.dialog());
    CHECK(amounts.size() == count);
    ask(7);
    gui.click(gui.find("#ok"));
    CHECK(amounts.back() == 7);
}

TEST_CASE("a text is typed in, and the next question comes after it") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    std::string name;
    window_manager().InputString([&](const std::string& text) {
        name = text;
        window_manager().InputChoice("Replace it?", {"No", "Yes"}, gui.choose);
    }, "The Golden Rose", "Under which name do you save the game?");
    gui.save("dialog_text");
    gui.press(SDLK_END);
    window_manager().OnTextInput(" 2 \xC5\xBE");
    // the keys of the game are letters here
    gui.press(SDLK_H);
    CHECK_FALSE(gui.dialog()->IsHidden());
    gui.press(SDLK_RETURN);
    CHECK(name == "The Golden Rose 2 \xC5\xBE");
    CHECK(gui.text() == "Replace it?");
    gui.press(SDLK_2);
    CHECK(gui.chosen == std::vector<int>{1});
}

TEST_CASE("a confirmation is only given on purpose") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    int confirmed = 0;
    auto ask = [&] { window_manager().InputConfirm([&] { ++confirmed; }, "Leave this game?", "Leave", true); };
    ask();
    gui.save("dialog_confirm");
    gui.press(SDLK_RETURN);
    CHECK_FALSE(gui.dialog());
    CHECK(confirmed == 0);
    ask();
    gui.press(SDLK_RIGHT);
    gui.press(SDLK_RETURN);
    CHECK(confirmed == 1);
    ask();
    gui.click(gui.find("#ok"));
    CHECK(confirmed == 2);
}

TEST_CASE("a dialog has the picture of who it is about") {
    sGui gui;
    if (!gui.ok) { MESSAGE("no video: skipped"); return; }
    const sDialogPicture picture{"Resources/Themes/Default/Backdrops/main_menu.jpg", "Elsa", "a new girl"};
    window_manager().PushMessage("Elsa: \"I am looking for work.\"", 0, {}, picture);
    REQUIRE(gui.dialog()->Find("#picture").size() == 1);
    CHECK(inside(gui.find("#picture"), gui.find("#box")));
    gui.save("dialog_picture");
    gui.press(SDLK_RETURN);
    // a picture that cannot be shown is left out
    window_manager().PushMessage("Elsa: \"Good bye.\"", 0, {}, {"Resources/no such picture.jpg", "Elsa", ""});
    CHECK(gui.dialog()->Find("#picture").empty());
    CHECK(gui.dialog()->Find("#next").size() == 1);
}
