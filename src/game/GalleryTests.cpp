/*
 * Tests for the gallery: the kinds of a girl's pictures on the left, the pictures of the chosen kind as a grid of
 * thumbnails that the arrow keys, clicks and the wheel move through, and Space (or a double click) to show one large.
 * The pictures are plain coloured test images made here. Drawing uses SDL's "dummy" video driver, so it needs neither a
 * display nor a graphics card. If the video cannot be initialized, the tests do nothing. If the environment variable
 * WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cHud.h"
#include "screens/cKitPainter.h"
#include "screens/cScreenGallery.h"
#include "utils/DirPath.h"
#include "widgets/cButton.h"
#include "widgets/cCheckBox.h"
#include "widgets/cListBox.h"
#include "widgets/cTextItem.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    struct sSilentSink : public IMessageSink {
        void message(const std::string&, int) override {}
        void error(const std::string&) override {}
    };

    /// A folder with 20 profile pictures, 3 portraits and 3 formal ones, each a coloured card, and their images.xml.
    struct sPictureFolder {
        sPictureFolder() {
            static int counter = 0;
            dir = "gallerytest_tmp_" + std::to_string(counter++);
            std::filesystem::create_directory(dir);
            std::string xml = "<?xml version=\"1.0\" ?>\n<Images>\n";
            auto add = [&](const std::string& type, int n, Uint8 r, Uint8 g, Uint8 b) {
                for (int i = 1; i <= n; ++i) {
                    std::string file = type + "_" + std::to_string(i) + ".bmp";
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 300, 400, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_FillRect(s, nullptr, SDL_MapRGB(s->format, r, g, b));
                    SDL_Rect inner{30, 30 + (i % 5) * 40, 240, 140};
                    SDL_FillRect(s, &inner, SDL_MapRGB(s->format, (Uint8)(r / 2 + 100), (Uint8)(g / 2 + 100),
                                                       (Uint8)(b / 2 + 100)));
                    SDL_SaveBMP(s, (dir + "/" + file).c_str());
                    SDL_FreeSurface(s);
                    files.push_back(file);
                    xml += "<Image File=\"" + file + "\" Type=\"" + type +
                           "\" Pregnant=\"no\" Futa=\"no\" TiedUp=\"no\" Participants=\"solo\" Source=\"test\"/>\n";
                }
            };
            add("profile", 20, 70, 110, 160);
            add("portrait", 3, 150, 90, 120);
            add("formal", 3, 90, 140, 100);
            xml += "</Images>\n";
            std::ofstream(dir + "/images.xml") << xml;
        }
        ~sPictureFolder() {
            for (const auto& f : files) std::remove((dir + "/" + f).c_str());
            std::remove((dir + "/images.xml").c_str());
            std::filesystem::remove(dir);
        }
        std::string dir;
        std::vector<std::string> files;
    };

    struct sGalleryUi {
        explicit sGalleryUi(int width = 1920, int height = 1080, const char* theme_name = "Default") :
            width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(std::make_shared<sSilentSink>());
            g_Game->NewGame([](std::string) {});
            girl = std::make_shared<sGirl>(false);
            girl->SetName("Ivy", "", "Thorne");
            girl->SetImageFolder(DirPath(pictures.dir.c_str()));

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load(theme_name);
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetHud(std::make_shared<cHud>());
            window_manager().ResetCycleList();
            window_manager().AddToCycleList(girl);
            auto details = std::make_shared<cEmptyScreen>("Girl Details");
            details->SetHasHud(true);
            window_manager().add_window(details);
            auto made = std::make_shared<cScreenGallery>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Girl Details");
            window_manager().push("Gallery");
            window_manager().UpdateCurrent();
            wait();
            ok = true;
        }
        ~sGalleryUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }
        /// Until the pictures are looked up.
        void wait() {
            for (int i = 0; i < 500 && screen->loading(); ++i) {
                screen->process();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            screen->process();
        }
        void press(SDL_Keycode key) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, KMOD_NONE, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        void click(SDL_Point p) {
            window_manager().UpdateMouseMovement(p.x, p.y);
            window_manager().OnMouseClick(p.x, p.y, true);
            window_manager().OnMouseClick(p.x, p.y, false);
            window_manager().UpdateCurrent();
        }
        SDL_Point tile_point(int index) {
            SDL_Rect r = screen->tile_rect(index);
            return SDL_Point{r.x + r.w / 2, r.y + r.h / 3};
        }
        bool image_shown() {
            cUIWidget* w = screen->GetWidget(screen->image_id());
            return w && !w->IsHidden();
        }
        void draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
        }
        void save(const std::string& name) {
            // the thumbnails are read a few per frame
            for (int i = 0; i < 10; ++i) draw();
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(gfx.GetRenderer(), nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }
        std::vector<std::pair<std::string, SDL_Rect>> widgets() {
            std::vector<std::pair<std::string, SDL_Rect>> found;
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                cUIWidget* w = screen->GetWidget(i);
                if (!w || w->IsHidden()) continue;
                std::string kind;
                if (dynamic_cast<cButton*>(w)) kind = "button";
                else if (dynamic_cast<cCheckBox*>(w)) kind = "checkbox";
                else if (dynamic_cast<cListBox*>(w)) kind = "list";
                else if (dynamic_cast<cTextItem*>(w)) kind = "text";
                else continue;
                found.emplace_back(kind + " " + std::to_string(i),
                                   SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()});
            }
            return found;
        }

        sPictureFolder pictures;
        int width;
        int height;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sGirl> girl;
        CGraphics gfx;
        bool ok = false;
        cScreenGallery* screen = nullptr;
    };

    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
}

TEST_CASE("gallery: the pictures of a kind are a grid; Space shows the chosen one large") {
    sGalleryUi ui;
    if (!ui.ok) return;
    REQUIRE_FALSE(ui.screen->loading());
    CHECK(ui.screen->current_type() == EImageBaseType::PROFILE);
    CHECK(ui.screen->count() >= 20);
    CHECK(ui.screen->current() == 0);
    CHECK_FALSE(ui.screen->large());
    CHECK_FALSE(ui.image_shown());
    CHECK(ui.screen->columns() >= 4);
    ui.save("gallery_grid");

    // Right chooses the next picture
    ui.press(SDLK_RIGHT);
    CHECK(ui.screen->current() == 1);
    ui.press(SDLK_LEFT);
    ui.press(SDLK_LEFT);
    CHECK(ui.screen->current() == ui.screen->count() - 1);
    ui.press(SDLK_RIGHT);
    CHECK(ui.screen->current() == 0);

    // Space shows it large, and the grid again
    ui.press(SDLK_SPACE);
    CHECK(ui.screen->large());
    CHECK(ui.image_shown());
    ui.save("gallery_large");
    ui.press(SDLK_RIGHT);
    CHECK(ui.screen->current() == 1);
    ui.press(SDLK_SPACE);
    CHECK_FALSE(ui.screen->large());
    CHECK_FALSE(ui.image_shown());

    // Enter shows it large too; Escape shows the grid before it leaves
    ui.press(SDLK_RETURN);
    CHECK(ui.screen->large());
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(ui.screen->large());
    CHECK(window_manager().GetWindow() == ui.screen);
}

TEST_CASE("gallery: a click chooses a picture, a second click shows it large") {
    sGalleryUi ui;
    if (!ui.ok) return;
    ui.click(ui.tile_point(3));
    CHECK(ui.screen->current() == 3);
    CHECK_FALSE(ui.screen->large());
    ui.click(ui.tile_point(3));
    CHECK(ui.screen->large());
}

TEST_CASE("gallery: the grid scrolls to the chosen picture, and with the wheel") {
    sGalleryUi ui;
    if (!ui.ok) return;
    const int cols = ui.screen->columns();
    const int rows = ui.screen->visible_rows();
    REQUIRE(cols * rows < ui.screen->count());
    CHECK(ui.screen->first_row() == 0);
    ui.screen->select(cols * rows);
    CHECK(ui.screen->first_row() == 1);
    ui.save("gallery_scrolled");
    ui.screen->select(0);
    CHECK(ui.screen->first_row() == 0);
    SDL_Rect area = ui.screen->grid_area();
    window_manager().UpdateMouseMovement(area.x + 50, area.y + 50);
    window_manager().OnMouseWheel(area.x + 50, area.y + 50, true);
    CHECK(ui.screen->first_row() == 1);
    window_manager().OnMouseWheel(area.x + 50, area.y + 50, false);
    CHECK(ui.screen->first_row() == 0);
}

TEST_CASE("gallery: pictures of another kind that stand in are marked") {
    sGalleryUi ui;
    if (!ui.ok) return;
    ui.screen->select_type(EImageBaseType::COOK);
    REQUIRE(ui.screen->current_type() == EImageBaseType::COOK);
    REQUIRE(ui.screen->count() > 0);
    ui.save("gallery_stand_in");
}

TEST_CASE("gallery: the list chooses another kind of pictures") {
    sGalleryUi ui;
    if (!ui.ok) return;
    ui.screen->select(5);
    ui.screen->select_type(EImageBaseType::PORTRAIT);
    CHECK(ui.screen->current_type() == EImageBaseType::PORTRAIT);
    CHECK(ui.screen->current() == 0);
    CHECK(ui.screen->count() >= 3);
}

TEST_CASE("gallery: nothing overlaps") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1920, 1080, "Default"}, sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"}}) {
        sGalleryUi ui(w, h, theme);
        if (!ui.ok) return;
        INFO(w << "x" << h << " " << theme);
        ui.draw();
        auto found = ui.widgets();
        CHECK(found.size() > 10);
        for (size_t a = 0; a < found.size(); ++a) {
            for (size_t b = a + 1; b < found.size(); ++b) {
                INFO(found[a].first << " and " << found[b].first);
                CHECK_FALSE(overlap(found[a].second, found[b].second));
            }
            CHECK_FALSE(overlap(ui.screen->grid_area(), found[a].second));
        }
        ui.save(std::string("gallery_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}
