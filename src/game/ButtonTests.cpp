/*
 * Tests for the buttons of the new interface: a box from the UI kit with an icon and a label in the UI font, in four
 * styles and three sizes. Drawing uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card.
 * If the video cannot be initialized, those tests do nothing.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */

#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cFont.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cInterfaceWindowXML.h"
#include "interface/cNineSlice.h"
#include "widgets/cButton.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include "xml/util.h"
#include <tinyxml2.h>

TEST_CASE("button styles and sizes") {
    CHECK(button_style_from_string("primary") == EButtonStyle::PRIMARY);
    CHECK(button_style_from_string("Danger") == EButtonStyle::DANGER);
    CHECK(button_style_from_string("GHOST") == EButtonStyle::GHOST);
    CHECK(button_style_from_string("secondary") == EButtonStyle::SECONDARY);
    CHECK(button_style_from_string("") == EButtonStyle::SECONDARY);
    CHECK(button_style_from_string("shiny") == EButtonStyle::SECONDARY);
    for (auto style : {EButtonStyle::PRIMARY, EButtonStyle::SECONDARY, EButtonStyle::DANGER, EButtonStyle::GHOST}) {
        CHECK(button_style_from_string(button_style_name(style)) == style);
    }

    CHECK(button_height(EButtonSize::S) == 32);
    CHECK(button_height(EButtonSize::M) == 40);
    CHECK(button_height(EButtonSize::L) == 48);
    // the largest size that fits into the widget
    CHECK(button_size_for(48, 1.0f) == EButtonSize::L);
    CHECK(button_size_for(64, 1.0f) == EButtonSize::L);
    CHECK(button_size_for(45, 1.0f) == EButtonSize::M);
    CHECK(button_size_for(34, 1.0f) == EButtonSize::S);
    CHECK(button_size_for(20, 1.0f) == EButtonSize::S);
    // at 1366x768 the kit is drawn at 0.875: a 45 px widget there is 32 px high and gets an S box (28 px)
    CHECK(button_size_for(32, 0.875f) == EButtonSize::S);
    CHECK(button_size_for(42, 0.875f) == EButtonSize::L);
}

namespace {
    struct sUi {
        explicit sUi(int w = 1920, int h = 1080) : width(w), height(h) {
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
        using cInterfaceWindowXML::get_id;
    private:
        void set_ids() override {}
        void process() override {}
    };

    /// A window that draws all its widgets (a cModalWindow only draws its first one).
    class cTestWindow : public cInterfaceWindow {
    public:
        cTestWindow() : cInterfaceWindow("ButtonTestWindow") {}
        void process() override {}
    };

    SDL_Color pixel(SDL_Surface* s, int x, int y) {
        uint32_t value = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(s->pixels) + y * s->pitch)[x];
        return SDL_Color{uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), 255};
    }

    int brightness(SDL_Color c) { return (c.r + c.g + c.b) / 3; }

    /// Average colour of a rectangle.
    SDL_Color average(SDL_Surface* s, SDL_Rect r) {
        long sum[3] = {0, 0, 0};
        for (int y = r.y; y < r.y + r.h; ++y) {
            for (int x = r.x; x < r.x + r.w; ++x) {
                SDL_Color c = pixel(s, x, y);
                sum[0] += c.r; sum[1] += c.g; sum[2] += c.b;
            }
        }
        long n = long(r.w) * r.h;
        return SDL_Color{uint8_t(sum[0] / n), uint8_t(sum[1] / n), uint8_t(sum[2] / n), 255};
    }

    /// Pixels in the colour of a label (#F2ECE4), lighter than the grey background of the tests.
    bool is_label(SDL_Color c) { return brightness(c) > 215; }

    /// Number of label pixels in a rectangle.
    int light_pixels(SDL_Surface* s, SDL_Rect r) {
        int count = 0;
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                if (is_label(pixel(s, x, y))) ++count;
        return count;
    }

    /// Top row of label pixels in a rectangle, or -1.
    int first_light_row(SDL_Surface* s, SDL_Rect r) {
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                if (is_label(pixel(s, x, y))) return y;
        return -1;
    }
}

TEST_CASE("an image stays visible when it was drawn in its own size, scaled and cut off") {
    sUi ui;
    if (!ui.ok) return;
    SDL_Renderer* renderer = ui.gfx.GetRenderer();
    SDL_Rect clip{0, 56, 400, 244};
    SDL_SetRenderClipRect(renderer, &clip);
    sLoadImageParams params;
    params.Transparency = true;
    cSurface tag = ui.gfx.LoadImage(window_manager().GetTheme().get_image("Kit", "lock_tag.png"), params);
    REQUIRE(tag.GetHeight() == 30);
    auto draw = [&](int y, int height) {
        SDL_SetRenderDrawColor(renderer, 200, 0, 0, 255);
        SDL_RenderClear(renderer);
        tag.DrawScaled(10, y, tag.GetWidth(), height, nullptr);
        SDL_FlushRenderer(renderer);
    };
    draw(80, 30);
    draw(50, 24);
    draw(20, 30);
    draw(80, 30);
    SDL_SetRenderClipRect(renderer, nullptr);
    SDL_Surface* shot = read_screen(renderer);
    Uint8 r = 0, g = 0, b = 0;
    SDL_ReadSurfacePixel(shot, 10 + tag.GetWidth() / 2, 80 + 12, &r, &g, &b, nullptr);
    SDL_DestroySurface(shot);
    CHECK(r < 100);
}

TEST_CASE("a button with an icon and a label") {
    sUi ui;
    if (!ui.ok) return;
    auto window = std::make_shared<cTestWindow>();
    window_manager().add_window(window);
    window_manager().PopAll();
    window_manager().push(window->name());

    int presses = 0;
    int id = window->AddButton("", "", "", 100, 100, 240, 48);
    cButton* button = window->GetButton(id);
    button->SetLabel("Visit Town", "town");
    window->SetButtonCallback(id, [&]() { ++presses; });
    CHECK(button->IsKitButton());
    CHECK(button->GetLabel() == "Visit Town");
    CHECK(button->GetIcon() == "town");
    CHECK(button->GetStyle() == EButtonStyle::SECONDARY);

    SDL_Rect inside{110, 104, 220, 40};
    // a strip of the box left of the content, away from the rounded corners
    SDL_Rect box_strip{112, 110, 10, 28};
    SDL_Surface* normal = ui.draw();
    // a dark box with a light label
    CHECK(brightness(average(normal, box_strip)) < 120);
    CHECK(light_pixels(normal, inside) > 150);
    int top_normal = first_light_row(normal, inside);
    ui.save("button_normal");

    SUBCASE("hover changes the box") {
        window_manager().UpdateMouseMovement(220, 124);
        CHECK(button->IsHovered());
        SDL_Surface* hover = ui.draw();
        // the normal box lets some of the screen through; the hover box is solid
        CHECK(brightness(average(hover, box_strip)) != brightness(average(normal, box_strip)));
        SDL_DestroySurface(hover);

        SUBCASE("a pressed button moves its label down, and the release presses it") {
            window_manager().OnMouseClick(220, 124, true);
            CHECK(button->IsPressed());
            CHECK(presses == 0);
            SDL_Surface* pressed = ui.draw();
            CHECK(first_light_row(pressed, inside) > top_normal);
            SDL_DestroySurface(pressed);
            window_manager().OnMouseClick(220, 124, false);
            CHECK_FALSE(button->IsPressed());
            CHECK(presses == 1);
        }

        SUBCASE("leaving the button while it is pressed releases it without pressing") {
            window_manager().OnMouseClick(220, 124, true);
            window_manager().UpdateMouseMovement(5, 5);
            CHECK_FALSE(button->IsPressed());
            CHECK_FALSE(button->IsHovered());
            window_manager().OnMouseClick(5, 5, false);
            CHECK(presses == 0);
        }
    }

    SUBCASE("a disabled button has a grey label") {
        window->DisableWidget(id);
        SDL_Surface* disabled = ui.draw();
        CHECK(light_pixels(disabled, inside) < light_pixels(normal, inside) / 4);
        SDL_DestroySurface(disabled);
    }

    SUBCASE("a primary button is brass with a dark label") {
        button->SetLabel("Next Week", "next-week", EButtonStyle::PRIMARY);
        SDL_Surface* primary = ui.draw();
        SDL_Color box = average(primary, box_strip);
        CHECK(box.r > 150);
        CHECK(box.b < 100);
        SDL_DestroySurface(primary);
        ui.save("button_primary");
    }

    SUBCASE("a ghost button has no box until the mouse is over it") {
        button->SetLabel("More", "more", EButtonStyle::GHOST);
        SDL_Surface* ghost = ui.draw();
        SDL_Color bg = average(ghost, box_strip);
        CHECK(bg.r == 200);
        CHECK(bg.g == 200);
        SDL_DestroySurface(ghost);
    }

    SDL_DestroySurface(normal);
}

TEST_CASE("a narrow button drops its icon, then makes its label smaller") {
    sUi ui;
    if (!ui.ok) return;
    auto window = std::make_shared<cTestWindow>();
    window_manager().add_window(window);
    window_manager().PopAll();
    window_manager().push(window->name());
    // the size of the old item screen buttons
    int narrow = window->AddButton("", "", "", 100, 100, 67, 31);
    window->GetButton(narrow)->SetLabel("Buy 10", "buy");
    int icon_only = window->AddButton("", "", "", 200, 100, 34, 34);
    window->GetButton(icon_only)->SetLabel("", "plus");
    SDL_Surface* shot = ui.draw();
    // the label is drawn inside the button and nothing spills out on either side
    CHECK(light_pixels(shot, {100, 100, 67, 31}) > 40);
    CHECK(light_pixels(shot, {90, 100, 10, 31}) == 0);
    CHECK(light_pixels(shot, {167, 100, 10, 31}) == 0);
    // the icon of a button without a label is larger, and lighter than its box
    int icon_pixels = 0;
    for (int y = 100; y < 134; ++y)
        for (int x = 200; x < 234; ++x)
            if (brightness(pixel(shot, x, y)) > 170) ++icon_pixels;
    CHECK(icon_pixels > 20);
    SDL_DestroySurface(shot);
    ui.save("button_narrow");
}

TEST_CASE("buttons of the new interface in the XML screens") {
    sUi ui;
    if (!ui.ok) return;
    auto screen = std::make_shared<cPlainScreen>("player_office_screen.xml");
    window_manager().add_window(screen);
    window_manager().PopAll();
    window_manager().push(screen->name());

    cButton* next_week = screen->GetButton(screen->get_id("Next Week"));
    REQUIRE(next_week);
    CHECK(next_week->IsKitButton());
    CHECK(next_week->GetLabel() == "Next Week");
    CHECK(next_week->GetIcon() == "next-week");
    CHECK(next_week->GetStyle() == EButtonStyle::PRIMARY);
    ui.save("buttons_office");

    for (const char* file : {"main_menu.xml", "itemmanagement_screen.xml",
                             "girl_details_screen.xml", "gangs_screen.xml", "dungeon_screen.xml"}) {
        auto other = std::make_shared<cPlainScreen>(file);
        window_manager().add_window(other);
        window_manager().PopAll();
        window_manager().push(other->name());
        std::string name = file;
        ui.save("buttons_" + name.substr(0, name.find('.')));
    }
}

TEST_CASE("button labels and icons in all screens") {
    sUi ui;
    if (!ui.ok) return;
    cUIKit& kit = window_manager().GetUIKit();
    const cTheme& theme = window_manager().GetTheme();
    cFont font = ui.gfx.LoadFont(theme.ui_font(EFontWeight::SEMIBOLD), 11);

    int kit_buttons = 0;
    std::set<std::string> images;
    for (const char* theme_folder : {"Screens-16-9", "Screens-4-3"}) {
        DirPath folder;
        folder << "Resources" << "Interface" << theme_folder;
        FileList files(folder, "*.xml");
        for (int i = 0; i < files.size(); ++i) {
            auto doc = LoadXMLDocument(files[i].full());
            for (auto& el : IterateChildElements(*doc->RootElement(), "Button")) {
                CAPTURE(files[i].full());
                CAPTURE(el.Attribute("Name"));
                const char* label = el.Attribute("Label");
                const char* icon = el.Attribute("Icon");
                if (!label && !icon) {
                    // only the pictures of buildings are still images, until their screens are redesigned
                    if (const char* image = el.Attribute("Image")) images.insert(image);
                    continue;
                }
                ++kit_buttons;
                CHECK_FALSE(el.Attribute("Image"));
                if (icon) CHECK(static_cast<bool>(kit.icon(icon)));
                if (const char* style = el.Attribute("Style")) {
                    CHECK(button_style_name(button_style_from_string(style)) == std::string(style));
                }
                if (label && std::string(theme_folder) == "Screens-16-9") {
                    // at full HD, the label fits at the smallest font size
                    int w = 0, h = 0;
                    font.GetSize(label, w, h);
                    CHECK(w <= el.IntAttribute("Width") - 4);
                }
            }
        }
    }
    CHECK(kit_buttons > 290);
    for (const auto& image : images) {
        CAPTURE(image);
        bool building = image.find("Brothel") == 0 || image == "Arena" || image == "Bank" || image == "Centre" ||
                        image == "Clinic" || image == "Farm" || image == "House" || image == "MayorsOffice" ||
                        image == "Prison" || image == "Shop" || image == "SlaveMarket" || image == "Studio";
        CHECK(building);
    }
}

TEST_CASE("buttons at the default window size") {
    // 1366x768: the screens are scaled to 71 %, the kit to 87.5 % so that text stays readable
    sUi ui(1366, 768);
    if (!ui.ok) return;
    for (const char* file : {"player_office_screen.xml", "itemmanagement_screen.xml", "girl_details_screen.xml"}) {
        auto screen = std::make_shared<cPlainScreen>(file);
        window_manager().add_window(screen);
        window_manager().PopAll();
        window_manager().push(screen->name());
        std::string name = file;
        ui.save("buttons768_" + name.substr(0, name.find('.')));
    }
}
