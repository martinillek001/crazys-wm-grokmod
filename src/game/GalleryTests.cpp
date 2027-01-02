/*
 * Copyright 2019-2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// The gallery: the kinds of a girl's pictures, the pictures of a kind as thumbnails or one of them large. The pictures
// are plain coloured cards made here.

#include "doctest.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <SDL3/SDL.h>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenGallery.h"
#include "utils/DirPath.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A folder with 20 or more profile pictures, 3 portraits and 3 formal ones, each a coloured card, and their images.xml.
    struct sPictureFolder {
        explicit sPictureFolder(int profiles = 20, int width = 300) {
            static int counter = 0;
            dir = "gallerytest_tmp_" + std::to_string(counter++);
            std::filesystem::create_directory(dir);
            std::string xml = "<?xml version=\"1.0\" ?>\n<Images>\n";
            auto add = [&](const std::string& type, int n, Uint8 r, Uint8 g, Uint8 b) {
                for (int i = 1; i <= n; ++i) {
                    std::string file = type + "_" + std::to_string(i) + ".bmp";
                    SDL_Surface* s = SDL_CreateSurface(width, width * 4 / 3, SDL_PIXELFORMAT_ARGB8888);
                    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGB(s, r, g, b));
                    SDL_Rect inner{30, 30 + (i % 5) * 40, 240, 140};
                    SDL_FillSurfaceRect(s, &inner, SDL_MapSurfaceRGB(s, (Uint8)(r / 2 + 100), (Uint8)(g / 2 + 100),
                                                       (Uint8)(b / 2 + 100)));
                    SDL_SaveBMP(s, (dir + "/" + file).c_str());
                    SDL_DestroySurface(s);
                    files.push_back(file);
                    xml += "<Image File=\"" + file + "\" Type=\"" + type +
                           "\" Pregnant=\"no\" Futa=\"no\" TiedUp=\"no\" Participants=\"solo\" Source=\"test\"/>\n";
                }
            };
            add("profile", profiles, 70, 110, 160);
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

    /// The gallery of Ivy; Mela, who has no pictures, comes after her.
    struct sGalleryUi : test_game::sScreens {
        explicit sGalleryUi(int width = 1920, int height = 1080, int profiles = 20) :
            sScreens(width, height), pictures(profiles, profiles > 20 ? 30 : 300) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            gallery = std::make_shared<cScreenGallery>();
            gallery->SetHasHud(true);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Girl Details"));
            window_manager().add_window(gallery);
            std::filesystem::create_directory(nothing);
            window_manager().ResetCycleList();
            window_manager().AddToCycleList(ivy = girl("Ivy", pictures.dir));
            window_manager().AddToCycleList(girl("Mela", nothing));
            window_manager().PopAll();
            window_manager().push("Girl Details");
            window_manager().push("Gallery");
            wait();
        }
        ~sGalleryUi() { std::filesystem::remove(nothing); }
        static std::shared_ptr<sGirl> girl(const char* name, const std::string& folder) {
            auto made = std::make_shared<sGirl>(false);
            made->SetName(name, "", "Thorne");
            made->SetImageFolder(DirPath(folder.c_str()));
            return made;
        }
        /// Until the pictures are found and the thumbnails that can be seen are loaded.
        void wait() {
            for (int i = 0; i < 1000 && gallery->loading(); ++i) {
                window_manager().UpdateCurrent();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            REQUIRE_FALSE(gallery->loading());
            for (int i = 0; i < 12; ++i) window_manager().UpdateCurrent();
        }
        void key(SDL_Keycode code) {
            press(code);
            window_manager().UpdateCurrent();
        }
        test_game::cPageProbe probe() { return test_game::cPageProbe(gallery->page()); }

        sPictureFolder pictures;
        std::string nothing = "gallerytest_nothing";
        std::shared_ptr<sGirl> ivy;
        std::shared_ptr<cScreenGallery> gallery;
    };

    std::string kind(EImageBaseType type) { return "#kind-" + std::to_string(int(type)); }
    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
}

TEST_CASE("gallery: everything fits the screen") {
    for (auto [w, h] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(w);
        sGalleryUi ui(w, h);
        REQUIRE(ui.ok);
        auto page = ui.probe();
        const SDL_Rect all{0, 0, w, h};
        for (const char* what : {"#list", "#pictures", "#more"}) CHECK(inside(page.area(what), all));
        for (const char* what : {"#girl-after", "#tab-1", ".foot"}) CHECK(inside(page.area(what), page.area("#list")));
        for (const char* what : {"#about", "#filters", "#who", "#large", "#back"}) CHECK(inside(page.area(what), page.area("#more")));
        CHECK(inside(page.area("#tile-0"), page.area("#grid")));
        CHECK(page.area("#who").y + page.area("#who").h < page.area("#large").y);
        ui.save("gallery_grid");
        page.click("#who");
        CHECK(inside(page.area("#people .choices"), all));
        ui.save("gallery_who");
        page.click("#who-0");
        ui.wait();
        ui.key(SDLK_SPACE);
        CHECK(inside(page.area("#picture"), page.area("#pictures")));
        ui.save("gallery_large");
    }
}

TEST_CASE("gallery: keys choose a picture, and Space shows it large") {
    sGalleryUi ui;
    REQUIRE(ui.ok);
    auto& gallery = *ui.gallery;
    auto page = ui.probe();
    CHECK(gallery.current_type() == EImageBaseType::PROFILE);
    CHECK(gallery.count() >= 20);
    CHECK(gallery.current() == 0);
    CHECK(page.text("#place") == "1 of " + std::to_string(gallery.count()));
    ui.key(SDLK_RIGHT);
    CHECK(gallery.current() == 1);
    CHECK(page.has_class("#tile-1", "chosen"));
    ui.key(SDLK_LEFT);
    ui.key(SDLK_LEFT);
    CHECK(gallery.current() == gallery.count() - 1);
    CHECK(inside(page.area("#tile-" + std::to_string(gallery.current())), page.area("#grid")));
    ui.key(SDLK_RIGHT);
    CHECK(gallery.current() == 0);

    ui.key(SDLK_SPACE);
    CHECK(gallery.large());
    CHECK(page.shown("#picture"));
    CHECK_FALSE(page.shown("#grid"));
    page.click("#after");
    CHECK(gallery.current() == 1);
    ui.key(SDLK_SPACE);
    CHECK_FALSE(gallery.large());
    CHECK(page.shown("#grid"));

    // Escape shows the thumbnails before it leaves
    ui.key(SDLK_RETURN);
    CHECK(gallery.large());
    ui.key(SDLK_ESCAPE);
    CHECK_FALSE(gallery.large());
    CHECK(window_manager().GetWindow() == &gallery);
    ui.key(SDLK_ESCAPE);
    CHECK(window_manager().GetWindow()->name() == "Girl Details");
}

TEST_CASE("gallery: a click chooses a picture, a double click shows it large") {
    sGalleryUi ui;
    REQUIRE(ui.ok);
    auto page = ui.probe();
    page.click("#tile-3");
    CHECK(ui.gallery->current() == 3);
    CHECK_FALSE(ui.gallery->large());
    CHECK(page.text("#about").find("profile_4.bmp") != std::string::npos);
    CHECK(page.text("#about").find("Just her") != std::string::npos);
    page.click("#tile-4", 2);
    CHECK(ui.gallery->current() == 4);
    CHECK(ui.gallery->large());
}

TEST_CASE("gallery: only the thumbnails near what can be seen are loaded") {
    sGalleryUi ui(1366, 768);
    REQUIRE(ui.ok);
    auto page = ui.probe();
    const int loaded = ui.gallery->num_thumbnails();
    CHECK(loaded > 0);
    CHECK(loaded < ui.gallery->count());
    CHECK(page.shown("#tile-0 img"));
    CHECK_FALSE(page.shown("#tile-19 img"));
    page.click("#tile-19");
    ui.wait();
    CHECK(page.shown("#tile-19 img"));
}

TEST_CASE("gallery: the kinds she has pictures for, and those with stand-ins") {
    sGalleryUi ui;
    REQUIRE(ui.ok);
    auto page = ui.probe();
    CHECK(page.shown(kind(EImageBaseType::PORTRAIT)));
    CHECK_FALSE(page.shown(kind(EImageBaseType::COOK)));
    page.click(kind(EImageBaseType::PORTRAIT));
    CHECK(ui.gallery->current_type() == EImageBaseType::PORTRAIT);
    CHECK(page.text(kind(EImageBaseType::PORTRAIT) + " .number") == "3");
    CHECK(page.text("#fit").find("fits all") != std::string::npos);

    page.click("#tab-1");
    page.click(kind(EImageBaseType::COOK));
    CHECK(ui.gallery->current_type() == EImageBaseType::COOK);
    REQUIRE(ui.gallery->count() > 0);
    CHECK(page.shown("#tile-0 .chip"));
    CHECK(page.text("#fit").find("stands in") != std::string::npos);
    ui.wait();
    ui.save("gallery_stand_in");

    // a kind without pictures of her own is not in the first list
    page.click("#tab-0");
    CHECK(ui.gallery->current_type() == EImageBaseType::PROFILE);
    ui.key(SDLK_UP);
    CHECK(ui.gallery->current_type() == EImageBaseType::PORTRAIT);
}

TEST_CASE("gallery: the filters look the pictures up again") {
    sGalleryUi ui;
    REQUIRE(ui.ok);
    auto page = ui.probe();
    CHECK(page.has_class("#fit", "good"));
    page.click("#filter-0");
    ui.wait();
    CHECK(page.has_class("#filter-0 .check", "on"));
    CHECK_FALSE(page.has_class("#fit", "good"));
    page.click("#filter-0");
    page.click("#filter-0");
    page.click("#filter-0");
    ui.wait();
    CHECK(page.has_class("#fit", "good"));
}

TEST_CASE("gallery: another girl, and one without pictures") {
    sGalleryUi ui;
    REQUIRE(ui.ok);
    auto page = ui.probe();
    ui.key(SDLK_D);
    ui.wait();
    CHECK(window_manager().GetActiveGirl() != ui.ivy);
    CHECK(page.text("#girl").find("Mela") != std::string::npos);
    CHECK(ui.gallery->count() == 0);
    CHECK(page.text("#empty").find("no pictures") != std::string::npos);
    CHECK(page.disabled("#large"));
    for (auto key : {SDLK_SPACE, SDLK_LEFT, SDLK_DOWN, SDLK_RETURN}) ui.key(key);
    CHECK_FALSE(ui.gallery->large());
    ui.save("gallery_empty");
    page.click("#girl-before");
    ui.wait();
    CHECK(window_manager().GetActiveGirl() == ui.ivy);
    CHECK(ui.gallery->count() >= 20);
}

TEST_CASE("gallery: many pictures do not make it slow, and not all thumbnails are kept") {
    sGalleryUi ui(1920, 1080, 400);
    REQUIRE(ui.ok);
    REQUIRE(ui.gallery->count() == 400);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) ui.key(SDLK_RIGHT);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 20;
    MESSAGE("one step: " << ms << " ms");
    CHECK(ms < 60);
    auto page = ui.probe();
    int most = 0;
    for (int i = 0; i < 400; i += 10) {
        page.click("#tile-" + std::to_string(i));
        for (int frame = 0; frame < 8; ++frame) window_manager().UpdateCurrent();
        CHECK(page.shown("#tile-" + std::to_string(i) + " img"));
        most = std::max(most, ui.gallery->num_thumbnails());
    }
    CHECK(most <= 125);
}
