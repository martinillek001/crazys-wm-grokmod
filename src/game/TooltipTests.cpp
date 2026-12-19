/*
 * Tests for tooltips and the 9-slice images of the UI kit.
 * The parts without graphics (slicing, timing, placement) are tested directly. The rest is drawn on a real (software)
 * renderer with SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be
 * initialized, those tests do nothing.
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
#include "interface/cNineSlice.h"
#include "interface/cTooltip.h"
#include "widgets/cButton.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include "xml/util.h"
#include <tinyxml2.h>

namespace {
    int area(const std::vector<sSlicePiece>& pieces) {
        int total = 0;
        for(auto& piece : pieces) total += piece.dst.w * piece.dst.h;
        return total;
    }

    bool same(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
    }
}

TEST_CASE("nine_slice_pieces keeps the corners and stretches the rest") {
    sInsets slice{10, 10, 10, 10};
    SDL_Rect target{100, 50, 200, 80};
    auto pieces = nine_slice_pieces(32, 32, slice, target, slice);
    REQUIRE(pieces.size() == 9);
    // corners
    CHECK(same(pieces[0].src, {0, 0, 10, 10}));
    CHECK(same(pieces[0].dst, {100, 50, 10, 10}));
    CHECK(same(pieces[8].src, {22, 22, 10, 10}));
    CHECK(same(pieces[8].dst, {290, 120, 10, 10}));
    // centre
    CHECK(same(pieces[4].src, {10, 10, 12, 12}));
    CHECK(same(pieces[4].dst, {110, 60, 180, 60}));
    // nothing is left uncovered
    CHECK(area(pieces) == target.w * target.h);
}

TEST_CASE("nine_slice_pieces scales the corners to the screen") {
    // a @2x image: corners are 20 pixels in the image, 15 on the screen
    auto pieces = nine_slice_pieces(64, 64, {20, 20, 20, 20}, {0, 0, 100, 40}, {15, 15, 15, 15});
    REQUIRE(pieces.size() == 9);
    CHECK(same(pieces[0].src, {0, 0, 20, 20}));
    CHECK(same(pieces[0].dst, {0, 0, 15, 15}));
    CHECK(same(pieces[2].dst, {85, 0, 15, 15}));
    CHECK(area(pieces) == 100 * 40);
}

TEST_CASE("nine_slice_pieces shrinks the corners of a small target") {
    sInsets slice{10, 10, 10, 10};
    auto pieces = nine_slice_pieces(32, 32, slice, {0, 0, 12, 50}, slice);
    // the middle column has no width any more, so only six pieces remain
    CHECK(pieces.size() == 6);
    CHECK(area(pieces) == 12 * 50);
    for(auto& piece : pieces) {
        CHECK(piece.dst.x >= 0);
        CHECK(piece.dst.x + piece.dst.w <= 12);
    }
    CHECK(nine_slice_pieces(32, 32, slice, {0, 0, 0, 0}, slice).empty());
}

TEST_CASE("nine_slice_pieces covers every target size exactly") {
    sInsets slice{16, 52, 16, 16};
    for(int w : {1, 7, 31, 32, 33, 48, 200}) {
        for(int h : {1, 20, 67, 68, 69, 96, 300}) {
            auto pieces = nine_slice_pieces(48, 96, slice, {5, 7, w, h}, slice);
            CHECK(area(pieces) == w * h);
        }
    }
}

TEST_CASE("cTooltipTimer shows the tooltip after the delay") {
    int a = 0, b = 0;
    cTooltipTimer timer(300);
    timer.Hover(&a, 10, 10, 1000);
    CHECK_FALSE(timer.IsVisible(1000));
    timer.Hover(&a, 12, 14, 1200);
    CHECK_FALSE(timer.IsVisible(1299));
    CHECK(timer.IsVisible(1300));
    // until it shows, it follows the mouse; afterwards it stays put
    CHECK(timer.anchor_x() == 12);
    CHECK(timer.anchor_y() == 14);
    timer.Hover(&a, 30, 30, 1400);
    CHECK(timer.anchor_x() == 12);

    SUBCASE("leaving the widget hides it") {
        timer.Hover(nullptr, 300, 300, 1500);
        CHECK_FALSE(timer.IsVisible(1500));
        timer.Hover(&a, 10, 10, 1600);
        CHECK_FALSE(timer.IsVisible(1700));
        CHECK(timer.IsVisible(1900));
    }

    SUBCASE("another widget starts over") {
        timer.Hover(&b, 50, 50, 1500);
        CHECK_FALSE(timer.IsVisible(1500));
        CHECK(timer.IsVisible(1800));
        CHECK(timer.anchor_x() == 50);
    }

    SUBCASE("a click hides it until the mouse goes elsewhere") {
        timer.Dismiss();
        timer.Hover(&a, 12, 14, 5000);
        CHECK_FALSE(timer.IsVisible(5000));
        timer.Hover(nullptr, 0, 0, 5100);
        timer.Hover(&a, 12, 14, 5200);
        CHECK(timer.IsVisible(5500));
    }

    SUBCASE("reset forgets the widget") {
        timer.Reset();
        CHECK_FALSE(timer.IsVisible(9999));
        timer.Hover(&a, 1, 1, 10000);
        CHECK_FALSE(timer.IsVisible(10000));
    }
}

TEST_CASE("cTooltipTimer survives the millisecond counter wrapping around") {
    int a = 0;
    cTooltipTimer timer(300);
    timer.Hover(&a, 0, 0, 0xFFFFFF00u);
    CHECK_FALSE(timer.IsVisible(0xFFFFFFF0u));
    CHECK(timer.IsVisible(0x00000100u));
}

TEST_CASE("place_tooltip keeps the tooltip on the screen") {
    // normally right of and below the cursor
    CHECK(same(place_tooltip(100, 100, 200, 50, 1280, 720, 16, 20), {116, 120, 200, 50}));
    // at the right edge it goes left of the cursor
    CHECK(same(place_tooltip(1200, 100, 200, 50, 1280, 720, 16, 20), {992, 120, 200, 50}));
    // at the bottom it goes above the cursor
    CHECK(same(place_tooltip(100, 700, 200, 50, 1280, 720, 16, 20), {116, 640, 200, 50}));
    // never off the screen, even when it does not fit on either side
    SDL_Rect wide = place_tooltip(640, 360, 1300, 800, 1280, 720, 16, 20);
    CHECK(wide.x == 0);
    CHECK(wide.y == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//  With graphics
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    constexpr int SCREEN_W = 1280;
    constexpr int SCREEN_H = 720;

    struct sUi {
        explicit sUi(int width = SCREEN_W, int height = SCREEN_H) : width(width), height(height) {
            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Light-16-9");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetTooltipDelay(0);
            window = window_manager().GetModalWindow();
            ok = true;
        }
        ~sUi() {
            window.reset();
            if (ok) ShutdownInterface();
        }

        int add_button(int x, int y, int w, int h) {
            return window->AddButton("BackOff.png", "BackDisabled.png", "BackOn.png", x, y, w, h);
        }

        /// Draws everything on a light grey screen and returns a copy of it.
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

        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        std::shared_ptr<cModalWindow> window;
    };

    SDL_Color pixel(SDL_Surface* s, int x, int y) {
        uint32_t value = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(s->pixels) + y * s->pitch)[x];
        return SDL_Color{uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), 255};
    }

    int brightness(SDL_Color c) { return (c.r + c.g + c.b) / 3; }

    /// A screen that is loaded from an XML file, without any game behind it.
    class cPlainScreen : public cInterfaceWindowXML {
    public:
        explicit cPlainScreen(const char* file) : cInterfaceWindowXML(file) {}
        using cInterfaceWindowXML::get_id;
    private:
        void set_ids() override {}
        void process() override {}
    };
}

TEST_CASE("tooltips of widgets") {
    sUi ui;
    if (!ui.ok) return;

    int button = ui.add_button(100, 100, 120, 40);
    ui.window->SetWidgetTooltip(button, "Bank", "Deposit and withdraw gold.");

    SUBCASE("shows the tooltip of the widget under the mouse") {
        window_manager().UpdateMouseMovement(150, 120);
        auto content = window_manager().GetVisibleTooltip();
        CHECK(content.title == "Bank");
        CHECK(content.body == "Deposit and withdraw gold.");
        CHECK(content.shortcut.empty());
    }

    SUBCASE("nothing outside of the widget") {
        window_manager().UpdateMouseMovement(500, 500);
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("hidden widgets have no tooltip, disabled ones do") {
        window_manager().UpdateMouseMovement(150, 120);
        ui.window->DisableWidget(button, true);
        CHECK(window_manager().GetVisibleTooltip().title == "Bank");
        ui.window->HideWidget(button, true);
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("a click hides the tooltip") {
        window_manager().UpdateMouseMovement(150, 120);
        CHECK_FALSE(window_manager().GetVisibleTooltip().empty());
        window_manager().OnMouseClick(150, 120, true);
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("a key hides the tooltip, but Ctrl and Shift do not") {
        window_manager().UpdateMouseMovement(150, 120);
        SDL_Keysym ctrl{SDL_SCANCODE_LCTRL, SDLK_LCTRL, KMOD_NONE, 0};
        window_manager().OnKeyEvent(ctrl, true);
        CHECK_FALSE(window_manager().GetVisibleTooltip().empty());
        window_manager().OnKeyEvent(ctrl, false);
        SDL_Keysym key{SDL_SCANCODE_X, SDLK_x, KMOD_NONE, 0};
        window_manager().OnKeyEvent(key, true);
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("the mouse leaving the game window hides the tooltip") {
        window_manager().UpdateMouseMovement(150, 120);
        window_manager().OnMouseLeave();
        CHECK(window_manager().GetVisibleTooltip().empty());
    }

    SUBCASE("the topmost widget wins") {
        int top = ui.add_button(110, 110, 50, 20);
        ui.window->SetWidgetTooltip(top, "Top");
        window_manager().UpdateMouseMovement(120, 115);
        CHECK(window_manager().GetVisibleTooltip().title == "Top");
    }

    SUBCASE("buttons show their keyboard shortcut") {
        ui.window->SetButtonHotKey(button, SDLK_n);
        window_manager().UpdateMouseMovement(150, 120);
        CHECK(window_manager().GetVisibleTooltip().shortcut == "N");
        ui.window->SetButtonHotKey(button, SDLK_RETURN);
        CHECK(window_manager().GetVisibleTooltip().shortcut == "Enter");
    }

    SUBCASE("a button with only a shortcut still gets a tooltip") {
        int plain = ui.add_button(400, 100, 120, 40);
        ui.window->SetButtonHotKey(plain, SDLK_SPACE);
        window_manager().UpdateMouseMovement(450, 120);
        auto content = window_manager().GetVisibleTooltip();
        CHECK(content.title.empty());
        CHECK(content.shortcut == "Space");
    }
}

TEST_CASE("the delay of tooltips") {
    sUi ui;
    if (!ui.ok) return;
    window_manager().SetTooltipDelay(100000);
    int button = ui.add_button(100, 100, 120, 40);
    ui.window->SetWidgetTooltip(button, "Bank");
    window_manager().UpdateMouseMovement(150, 120);
    CHECK(window_manager().GetVisibleTooltip().empty());
}

TEST_CASE("drawing a tooltip") {
    sUi ui;
    if (!ui.ok) return;
    const cTheme& theme = window_manager().GetTheme();
    // the kit is made for 1080 pixel high screens; on 720 pixels it is drawn at its smallest size
    CHECK(theme.ui_scale() == doctest::Approx(0.875));

    int button = ui.add_button(100, 100, 120, 40);
    ui.window->SetWidgetTooltip(button, "End the week",
                                "Your girls work, gangs do their missions and you get the weekly report.");
    ui.window->SetButtonHotKey(button, SDLK_n);
    window_manager().UpdateMouseMovement(150, 120);

    cTooltipView view(ui.gfx, theme, window_manager().GetUIKit());
    sTooltipContent content = window_manager().GetVisibleTooltip();
    SDL_Rect box = view.Layout(content, 150, 120);
    CHECK(box.x == 150 + theme.ui_px(16));
    CHECK(box.y == 120 + theme.ui_px(20));
    CHECK(box.w <= theme.ui_px(330));
    CHECK(box.w > theme.ui_px(150));
    CHECK(box.h > theme.ui_px(60));

    SDL_Surface* shot = ui.draw();
    // the box is dark, the screen around it light
    SDL_Color inside = pixel(shot, box.x + 4, box.y + box.h / 2);
    CHECK(brightness(inside) < 50);
    CHECK(brightness(pixel(shot, box.x + box.w + 40, box.y + box.h / 2)) > 150);
    // the title is light text on the dark box
    int brightest = 0;
    int title_y = box.y + theme.ui_px(11);
    for (int y = title_y; y < title_y + theme.ui_px(18); ++y) {
        for (int x = box.x + theme.ui_px(14); x < box.x + box.w / 2; ++x) {
            brightest = std::max(brightest, brightness(pixel(shot, x, y)));
        }
    }
    CHECK(brightest > 180);
    SDL_FreeSurface(shot);
    ui.save("tooltip_button");

    SUBCASE("at the bottom right corner it flips to the other side of the cursor") {
        int corner = ui.add_button(1180, 660, 100, 60);
        ui.window->SetWidgetTooltip(corner, "Corner", "A tooltip that would not fit below or right of the cursor.");
        window_manager().UpdateMouseMovement(1270, 710);
        SDL_Rect flipped = view.Layout(window_manager().GetVisibleTooltip(), 1270, 710);
        CHECK(flipped.x + flipped.w <= 1270);
        CHECK(flipped.y + flipped.h <= 710);
        ui.save("tooltip_corner");
    }
}

TEST_CASE("the UI kit") {
    sUi ui;
    if (!ui.ok) return;
    cUIKit& kit = window_manager().GetUIKit();
    for (const char* name : {"tooltip", "panel", "toast_info", "focus_ring_r8", "shadow_e2_r8"}) {
        CAPTURE(name);
        CHECK(kit.has(name));
        CHECK(static_cast<bool>(kit.get(name)));
        // on a small screen the normal (1x) images are used
        CHECK(kit.get(name).pixel_ratio() == 1);
    }
    CHECK(kit.get("focus_ring_r8").outset().left == 4);
    CHECK_FALSE(kit.has("no_such_image"));
    CHECK_FALSE(static_cast<bool>(kit.get("no_such_image")));
}

TEST_CASE("every kit image exists at both sizes") {
    DirPath folder;
    folder << "Resources" << "Themes" << "Default" << "Kit";
    auto doc = LoadXMLDocument((DirPath(folder) << "kit.xml").str());
    int count = 0;
    for (auto& el : IterateChildElements(*doc->RootElement(), "Image")) {
        std::string name = el.Attribute("Name");
        CAPTURE(name);
        CHECK((DirPath(folder) << (name + ".png")).exists());
        CHECK((DirPath(folder) << (name + "@2x.png")).exists());
        ++count;
    }
    CHECK(count > 100);
}

TEST_CASE("every theme finds the fonts and colours of the new interface") {
    for (const char* name : {"Light-16-9", "Light-4-3", "Dark-16-9", "Dark-4-3"}) {
        CAPTURE(name);
        cTheme theme;
        theme.load(name);
        CHECK(theme.ui_font().find("Inter-Regular.ttf") != std::string::npos);
        CHECK(theme.ui_font(EFontWeight::SEMIBOLD).find("Inter-SemiBold.ttf") != std::string::npos);
        CHECK(theme.heading_font().find("Cinzel-Bold.ttf") != std::string::npos);
        CHECK(theme.normal_font() == "segoeui.ttf");
        sColor missing{1, 2, 3};
        for (const char* color : {"TooltipTitle", "TooltipText", "TooltipHint", "TooltipKey"}) {
            CAPTURE(color);
            sColor found = theme.get_color(color, missing);
            CHECK_FALSE((found.r == 1 && found.g == 2 && found.b == 3));
        }
    }
}

TEST_CASE("tooltips in the screen files") {
    sUi ui;
    if (!ui.ok) return;

    SUBCASE("are read from the XML") {
        auto screen = std::make_shared<cPlainScreen>("town_screen.xml");
        screen->load(&window_manager());
        auto walk = screen->GetWidget(screen->get_id("WalkButton"));
        REQUIRE(walk);
        CHECK(walk->GetTooltipTitle() == "Walk around town");
        CHECK(walk->GetTooltipBody() == "Once a week. You may meet a girl who wants to work for you.");
        auto zoom = screen->GetWidget(screen->get_id("ZoomInButton"));
        REQUIRE(zoom);
        CHECK(zoom->GetTooltipTitle() == "Zoom in");
    }

    SUBCASE("a shortcut that the screen handles is read too") {
        auto screen = std::make_shared<cPlainScreen>("gangs_screen.xml");
        screen->load(&window_manager());
        auto hire = screen->GetWidget(screen->get_id("GangHireButton"));
        REQUIRE(hire);
        CHECK(hire->GetShortcutName() == "Space");
    }
}

TEST_CASE("a tooltip over a real screen") {
    sUi ui(1920, 1080);
    if (!ui.ok) return;
    // a full HD screen uses the kit at its designed size
    CHECK(window_manager().GetTheme().ui_scale() == doctest::Approx(1.0));

    auto screen = std::make_shared<cPlainScreen>("player_office_screen.xml");
    window_manager().add_window(screen);
    window_manager().PopAll();
    window_manager().push(screen->name());

    auto report = screen->GetWidget(screen->get_id("Turn Summary"));
    REQUIRE(report);
    int x = report->GetXPos() + report->GetWidth() / 2;
    int y = report->GetYPos() + report->GetHeight() / 2;
    window_manager().UpdateMouseMovement(x, y);
    CHECK(window_manager().GetVisibleTooltip().title == "Weekly report");
    ui.save("tooltip_office");

    // opening another window hides it until the mouse is on a widget there
    window_manager().push(screen->name());
    window_manager().SetTooltipDelay(100000);
    CHECK(window_manager().GetVisibleTooltip().empty());
}

TEST_CASE("tooltip texts are short enough") {
    // a title must fit on one line of a tooltip, the text on about four
    for (const char* theme : {"Light-16-9", "Light-4-3"}) {
        DirPath folder;
        folder << "Resources" << "Interface" << theme;
        FileList files(folder, "*.xml");
        CHECK(files.size() > 30);
        for (int i = 0; i < files.size(); ++i) {
            auto doc = LoadXMLDocument(files[i].full());
            for (auto& el : IterateChildElements(*doc->RootElement())) {
                const char* title = el.Attribute("Tooltip");
                const char* body = el.Attribute("TooltipText");
                CAPTURE(files[i].full());
                if (title) {
                    CHECK(std::string(title).size() <= 34);
                    CHECK_FALSE(std::string(title).empty());
                }
                if (body) {
                    CHECK(std::string(body).size() <= 180);
                }
            }
        }
    }
}
