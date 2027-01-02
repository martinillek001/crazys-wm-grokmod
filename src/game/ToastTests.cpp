/*
 * Tests for toasts: short messages in the bottom right corner that do not block the game.
 * The rules (queue, timing, layout) are tested directly. Drawing and clicking use SDL's "dummy" video driver, so they
 * need neither a display nor a graphics card. If the video cannot be initialized, those tests do nothing.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <memory>
#include <string>
#include <vector>
#include <thread>
#include <SDL3/SDL.h>
#include "PlainOffice.h"
#include "ReadScreen.h"
#include <tinyxml2.h>
#include "doctest.h"
#include "sConfig.h"
#include "InterfaceProcesses.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cInterfaceWindowXML.h"
#include "interface/cToast.h"
#include "interface/cNineSlice.h"
#include "interface/constants.h"

extern cConfig cfg;

TEST_CASE("message colours become toast kinds") {
    CHECK(toast_kind_from_color(COLOR_WARNING) == EToastKind::WARNING);
    CHECK(toast_kind_from_color(COLOR_POSITIVE) == EToastKind::SUCCESS);
    CHECK(toast_kind_from_color(COLOR_NEUTRAL) == EToastKind::INFO);
    CHECK(toast_kind_from_color(COLOR_ATTENTION) == EToastKind::INFO);
}

TEST_CASE("make_toast uses the first line as the title") {
    auto single = make_toast(EToastKind::INFO, "Game saved");
    CHECK(single.title == "Game saved");
    CHECK(single.text.empty());

    auto two = make_toast(EToastKind::WARNING, "  Not enough gold\nHer release costs 500 gold. \n");
    CHECK(two.kind == EToastKind::WARNING);
    CHECK(two.title == "Not enough gold");
    CHECK(two.text == "Her release costs 500 gold.");

    auto three = make_toast(EToastKind::INFO, "Title\nfirst line\nsecond line");
    CHECK(three.text == "first line\nsecond line");
}

TEST_CASE("cToastQueue") {
    cToastQueue queue;
    auto toast = [](const char* title, EToastKind kind = EToastKind::INFO) { return sToast{kind, title, {}}; };

    SUBCASE("info and success go away after 4 seconds, warnings after 6, errors stay") {
        queue.Push(toast("info"), 1000);
        queue.Push(toast("success", EToastKind::SUCCESS), 1000);
        queue.Push(toast("warning", EToastKind::WARNING), 1000);
        queue.Push(toast("error", EToastKind::DANGER), 1000);
        queue.Update(4999);
        CHECK(queue.num_visible() == 4);
        queue.Update(5000);
        CHECK(queue.num_visible() == 2);
        queue.Update(7000);
        REQUIRE(queue.num_visible() == 1);
        CHECK(queue.visible()[0].title == "error");
        queue.Update(1000000);
        CHECK(queue.num_visible() == 1);
        queue.Close(0, 1000001);
        CHECK(queue.num_visible() == 0);
    }

    SUBCASE("at most four show, the rest wait their turn") {
        for (const char* title : {"1", "2", "3", "4", "5", "6"}) queue.Push(toast(title), 0);
        CHECK(queue.num_visible() == 4);
        CHECK(queue.num_waiting() == 2);
        CHECK(queue.visible().front().title == "1");
        queue.Close(0, 100);
        CHECK(queue.num_visible() == 4);
        CHECK(queue.visible().back().title == "5");
        // the toast that moved up gets its full time
        queue.Update(4050);
        REQUIRE(queue.num_visible() == 2);
        CHECK(queue.visible()[0].title == "5");
        CHECK(queue.visible()[1].title == "6");
    }

    SUBCASE("the same toast twice only restarts its time") {
        queue.Push(toast("Not enough gold", EToastKind::WARNING), 0);
        queue.Push(toast("Not enough gold", EToastKind::WARNING), 5000);
        CHECK(queue.num_visible() == 1);
        queue.Update(6500);
        CHECK(queue.num_visible() == 1);
        queue.Update(11000);
        CHECK(queue.num_visible() == 0);
    }

    SUBCASE("a toast under the mouse does not run out") {
        queue.Push(toast("a"), 0);
        queue.Push(toast("b"), 0);
        queue.Update(10000, 1);
        REQUIRE(queue.num_visible() == 1);
        CHECK(queue.visible()[0].title == "b");
        // the time starts again when the mouse leaves
        queue.Update(13000);
        CHECK(queue.num_visible() == 1);
        queue.Update(14000);
        CHECK(queue.num_visible() == 0);
    }

    SUBCASE("closing an index that is not there does nothing") {
        queue.Push(toast("a"), 0);
        queue.Close(3, 10);
        CHECK(queue.num_visible() == 1);
        queue.Clear();
        CHECK(queue.num_visible() == 0);
    }
}

TEST_CASE("cToastLog keeps the latest toasts for later") {
    cToastLog log;
    auto toast = [](const char* title) { return sToast{EToastKind::INFO, title, {}}; };
    CHECK(log.entries().empty());
    CHECK(log.unread() == 0);

    std::size_t version = log.version();
    log.Add(toast("a"), "Week 1");
    log.Add(toast("b"), "Week 1");
    CHECK(log.version() != version);
    REQUIRE(log.entries().size() == 2);
    // newest first
    CHECK(log.entries()[0].toast.title == "b");
    CHECK(log.entries()[1].toast.title == "a");
    CHECK(log.entries()[0].stamp == "Week 1");
    CHECK(log.unread() == 2);

    SUBCASE("reading") {
        log.MarkRead();
        CHECK(log.unread() == 0);
        log.Add(toast("c"));
        CHECK(log.unread() == 1);
        CHECK(log.entries().size() == 3);
    }
    SUBCASE("the same toast twice in a row is kept once, with a count") {
        log.MarkRead();
        log.Add(toast("b"), "Week 1");
        REQUIRE(log.entries().size() == 2);
        CHECK(log.entries()[0].count == 2);
        // it came again, so there is something new
        CHECK(log.unread() == 1);
        log.Add(toast("b"), "Week 1");
        CHECK(log.entries()[0].count == 3);
        CHECK(log.unread() == 1);
        // in another week, it is a new entry
        log.Add(toast("b"), "Week 2");
        CHECK(log.entries().size() == 3);
        CHECK(log.entries()[0].count == 1);
        CHECK(log.unread() == 2);
    }
    SUBCASE("the oldest go when the log is full") {
        for (int i = 0; i < 60; ++i) log.Add(toast(std::to_string(i).c_str()));
        CHECK(log.entries().size() == cToastLog::MAX_ENTRIES);
        CHECK(log.entries().front().toast.title == "59");
        CHECK(log.entries().back().toast.title == "10");
        CHECK(log.unread() == cToastLog::MAX_ENTRIES);
    }
    SUBCASE("clearing") {
        log.Clear();
        CHECK(log.entries().empty());
        CHECK(log.unread() == 0);
    }
}

TEST_CASE("layout_toasts stacks toasts in the bottom right corner") {
    auto rects = layout_toasts({52, 64, 52}, 380, 10, 24, 1920, 1080);
    REQUIRE(rects.size() == 3);
    // the newest is at the bottom
    CHECK(rects[2].x == 1920 - 24 - 380);
    CHECK(rects[2].y == 1080 - 24 - 52);
    CHECK(rects[1].y == rects[2].y - 10 - 64);
    CHECK(rects[0].y == rects[1].y - 10 - 52);
    for (auto& r : rects) CHECK(r.w == 380);
    CHECK(layout_toasts({}, 380, 10, 24, 1920, 1080).empty());
}

namespace {
    constexpr int SCREEN_W = 1280;
    constexpr int SCREEN_H = 720;

    struct sUi {
        explicit sUi(int w = SCREEN_W, int h = SCREEN_H) : width(w), height(h) {
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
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
            SDL_Surface* surface = read_screen(renderer);
            return surface;
        }

        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = draw();
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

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
    private:
        void set_ids() override {}
        void process() override {}
    };

    SDL_Color pixel(SDL_Surface* s, int x, int y) {
        uint32_t value = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(s->pixels) + y * s->pitch)[x];
        return SDL_Color{uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), 255};
    }
}

TEST_CASE("toasts on the screen") {
    sUi ui;
    if (!ui.ok) return;
    const cTheme& theme = window_manager().GetTheme();

    window_manager().PushNotice("Not enough gold\nHer release costs 500 gold.", COLOR_WARNING);
    window_manager().PushNotice("Game saved", COLOR_POSITIVE);
    auto toasts = window_manager().GetVisibleToasts();
    REQUIRE(toasts.size() == 2);
    CHECK(toasts[0].kind == EToastKind::WARNING);
    CHECK(toasts[0].title == "Not enough gold");
    CHECK(toasts[1].kind == EToastKind::SUCCESS);

    SDL_Surface* shot = ui.draw();
    // the newest toast sits in the bottom right corner
    int right = SCREEN_W - theme.ui_px(24);
    int bottom = SCREEN_H - theme.ui_px(24);
    SDL_Color inside = pixel(shot, right - 60, bottom - 10);
    CHECK((inside.r + inside.g + inside.b) / 3 < 80);
    // the success colour shows in the stripe on the left of that toast
    SDL_Color stripe = pixel(shot, right - theme.ui_px(380) + theme.ui_px(3), bottom - 20);
    CHECK(stripe.g > stripe.r);
    CHECK(stripe.g > 120);
    SDL_DestroySurface(shot);
    ui.save("toasts");

    SUBCASE("a click on a toast closes it and does not reach the window") {
        bool clicked = false;
        int button = ui.window->AddButton("", "", "",
                                          right - 200, bottom - 40, 200, 40);
        ui.window->SetButtonCallback(button, [&]() { clicked = true; });
        window_manager().OnMouseClick(right - 100, bottom - 20, true);
        window_manager().OnMouseClick(right - 100, bottom - 20, false);
        CHECK_FALSE(clicked);
        auto left = window_manager().GetVisibleToasts();
        REQUIRE(left.size() == 1);
        CHECK(left[0].title == "Not enough gold");

        // the warning moved down; the next click closes it too, then the button can be clicked
        window_manager().OnMouseClick(right - 100, bottom - 20, true);
        window_manager().OnMouseClick(right - 100, bottom - 20, false);
        CHECK(window_manager().GetVisibleToasts().empty());
        window_manager().OnMouseClick(right - 100, bottom - 20, true);
        window_manager().OnMouseClick(right - 100, bottom - 20, false);
        CHECK(clicked);
    }

    SUBCASE("widgets under a toast show no tooltip") {
        window_manager().SetTooltipDelay(0);
        int button = ui.window->AddButton("", "", "",
                                          right - 200, bottom - 40, 200, 40);
        ui.window->SetWidgetTooltip(button, "Back");
        window_manager().UpdateMouseMovement(right - 100, bottom - 20);
        CHECK(window_manager().GetVisibleTooltip().empty());
        window_manager().UpdateMouseMovement(right - 100, bottom - 2 * theme.ui_px(70));
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("a message without text makes no toast") {
        window_manager().PushNotice("  \n ", COLOR_NEUTRAL);
        CHECK(window_manager().GetVisibleToasts().size() == 2);
    }
}

TEST_CASE("every screen that a button opens is loaded with the game") {
    sUi ui;
    if (!ui.ok) return;
    LoadInterface(cfg);
    for (const char* folder : {"Screens-16-9", "Screens-4-3"}) {
        for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path("Resources") / "Interface" / folder)) {
            if (entry.path().extension() != ".xml") continue;
            tinyxml2::XMLDocument doc;
            REQUIRE(doc.LoadFile(entry.path().string().c_str()) == tinyxml2::XML_SUCCESS);
            for (auto* el = doc.RootElement()->FirstChildElement(); el; el = el->NextSiblingElement()) {
                const char* target = el->Attribute("PushWindow");
                if (!target || std::string(target) == "<back>") continue;
                CAPTURE(entry.path().string());
                CAPTURE(std::string(target));
                CHECK(window_manager().HasWindow(target));
            }
        }
    }
    // most screens are pages now, and open the others in their code
    int opened = 0;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path("src") / "game" / "screens")) {
        if (entry.path().extension() != ".cpp") continue;
        std::ifstream file(entry.path());
        for (std::string line; std::getline(file, line);) {
            static const std::regex call(R"(push_window\(([^;]*)\);)"), name("\"([^\"]+)\"");
            std::smatch found;
            if (!std::regex_search(line, found, call)) continue;
            const std::string inside = found[1];
            for (std::sregex_iterator it(inside.begin(), inside.end(), name), end; it != end; ++it) {
                CAPTURE(entry.path().string());
                CAPTURE((*it)[1].str());
                CHECK(window_manager().HasWindow((*it)[1].str()));
                ++opened;
            }
        }
    }
    CHECK(opened > 10);
}

TEST_CASE("messages from another thread wait for the main thread") {
    sUi ui;
    if (!ui.ok) return;
    window_manager().PopAll();
    REQUIRE(window_manager().GetWindow() == nullptr);

    // an old save tells what has changed while it is loaded in the background
    std::thread loading([] {
        window_manager().PushMessage("Brothels now have a class", COLOR_WARNING);
        window_manager().PushNotice("Game loaded", COLOR_POSITIVE);
    });
    loading.join();
    // the windows are as they were, whatever the main thread is doing with them
    CHECK(window_manager().GetWindow() == nullptr);
    CHECK(window_manager().GetVisibleToasts().empty());

    window_manager().UpdateCurrent();
    CHECK(window_manager().GetWindow() != nullptr);
    CHECK(window_manager().GetVisibleToasts().size() == 1);
}

TEST_CASE("a long toast wraps and grows") {
    sUi ui;
    if (!ui.ok) return;
    window_manager().PushToast(EToastKind::DANGER, "Could not delete the save",
                               "The file is open in another program, or the folder cannot be written to. "
                               "Close the other program and try again.");
    window_manager().PushToast(EToastKind::INFO, "Short");
    SDL_Surface* shot = ui.draw();
    SDL_DestroySurface(shot);
    ui.save("toast_long");
    // the long toast is taller than a toast with one line of text
    cToastView view(ui.gfx, window_manager().GetTheme(), window_manager().GetUIKit());
    auto rects = view.Layout(window_manager().GetVisibleToasts());
    REQUIRE(rects.size() == 2);
    CHECK(rects[0].h > window_manager().GetTheme().ui_px(64));
    CHECK(rects[1].h == window_manager().GetTheme().ui_px(52));
    CHECK(rects[0].y + rects[0].h < rects[1].y);
}

TEST_CASE("the icons of toasts exist") {
    sUi ui;
    if (!ui.ok) return;
    for (const char* name : {"info", "check", "warning", "close"}) {
        CAPTURE(name);
        CHECK(static_cast<bool>(window_manager().GetUIKit().icon(name)));
    }
    CHECK_FALSE(static_cast<bool>(window_manager().GetUIKit().icon("no-such-icon")));
}

TEST_CASE("toasts over a real screen") {
    sUi ui(1920, 1080);
    if (!ui.ok) return;
    auto screen = std::make_shared<cPlainScreen>(test_game::PLAIN_OFFICE);
    window_manager().add_window(screen);
    window_manager().PopAll();
    window_manager().push(screen->name());

    window_manager().PushNotice("Game saved", COLOR_POSITIVE);
    window_manager().PushNotice("Not enough gold\nHer release costs 500 gold.", COLOR_WARNING);
    window_manager().PushToast(EToastKind::INFO, "Only once a week", "You can do this again next week.");
    // at 1920x1080 the kit is drawn at its designed size
    CHECK(window_manager().GetTheme().ui_scale() == doctest::Approx(1.0));
    cToastView view(ui.gfx, window_manager().GetTheme(), window_manager().GetUIKit());
    auto rects = view.Layout(window_manager().GetVisibleToasts());
    REQUIRE(rects.size() == 3);
    for (auto& r : rects) {
        CHECK(r.w == 380);
        CHECK(r.x + r.w == 1920 - 24);
    }
    ui.save("toasts_office");
}
