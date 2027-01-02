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

// The list of all traits: what each does, what it excludes, and who has it.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <set>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenInfoTraits.h"
#include "cGirls.h"
#include <filesystem>
#include <tinyxml2.h>
#include "traits/ITraitSpec.h"
#include "traits/ITraitsManager.h"

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// A brothel with Ivy, an optimist, and Mela, a cat girl. Nobody is chosen.
    struct sTraitsUi : test_game::sScreens {
        explicit sTraitsUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Girl Details"));
            screen = std::make_shared<cScreenInfoTraits>();
            add("Ivy", "Optimist");
            add("Mela", "Cat Girl");
        }
        void add(const char* first, const char* trait) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", "Vane");
            girl->set_stat(STAT_HEALTH, 100);
            girl->gain_trait(trait);
            game.brothel->add_girl(girl);
        }
        test_game::cPageProbe see() {
            open(screen, *game.brothel);
            return test_game::cPageProbe(screen->page());
        }
        void search(test_game::cPageProbe& page, const char* text) {
            page.click("#search");
            window_manager().OnTextInput(text);
            window_manager().UpdateCurrent();
        }
        std::shared_ptr<cScreenInfoTraits> screen;
    };
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
}

TEST_CASE("traits screen: the list, the trait and the rest fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sTraitsUi ui(width, height);
        if (!ui.ok) return;
        auto page = ui.see();
        ui.search(page, "cat girl");
        const SDL_Rect list = page.area("#list"), trait = page.area("#trait"), more = page.area("#more");
        CHECK(list.x + list.w <= trait.x);
        CHECK(trait.x + trait.w <= more.x);
        CHECK(more.x + more.w <= width);
        for (const char* part : {"#search", "#kind", "#rows", "#list .foot .hint"}) CHECK(inside(page.area(part), list));
        for (const char* part : {"#name", "#about", "#effects"}) CHECK(inside(page.area(part), trait));
        for (const char* part : {"#owner-0", "#help", "#back"}) CHECK(inside(page.area(part), more));
        ui.save("traits");
        page.click("#kind");
        ui.save("traits_kinds");
        page.click("#kind-0");
        page.click("#help");
        CHECK(page.shown("#words"));
        CHECK_FALSE(page.shown("#effects"));
        ui.save("traits_help");
        page.click("#help");
        page.click("#other-0");
        ui.save("traits_all");
    }
}

TEST_CASE("traits screen: every trait has a kind, and the list has each once") {
    sTraitsUi ui;
    if (!ui.ok) return;
    std::set<std::string> names;
    int other = 0;
    g_Game->traits().iterate([&](const traits::ITraitSpec& trait) {
        CHECK(names.insert(trait.name()).second);
        other += trait.category() == "Other";
    });
    CHECK(names.size() > 200);
    CHECK(other > 0);
    CHECK(other < 30);
    CHECK(g_Game->traits().lookup("Cat Girl")->category() == "Species");
    auto page = ui.see();
    CHECK(has(page.text("#top"), std::to_string(names.size()) + " of " + std::to_string(names.size())));
}

TEST_CASE("traits screen: the search finds names and effects, the kinds filter") {
    sTraitsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    ui.search(page, "pessim");
    CHECK(page.text("#name") == "Pessimist");
    CHECK(has(page.text("#top"), "1 of "));
    CHECK(page.text("#other-0") == "Optimist");
    page.click("#other-0");                 // the search does not find it, so it is cleared
    CHECK(page.text("#name") == "Optimist");
    CHECK(page.text("#owner-0") == "Ivy Vane");
    CHECK_FALSE(has(page.text("#top"), "1 of "));

    ui.search(page, "fear of you");
    CHECK_FALSE(page.shown("#none"));
    CHECK(has(page.text("#effects"), "Fear of you"));
    ui.press(SDLK_RETURN);
    ui.search(page, " and nothing more");
    CHECK(page.shown("#none"));
    CHECK_FALSE(page.shown("#name"));

    ui.see();
    page.click("#kind");
    page.click("#kind-3");
    const std::string kind = page.text("#kind .name");
    CHECK(kind != "All kinds");
    CHECK(page.text("#of-kind") == kind);
    ui.press(SDLK_DOWN);
    CHECK(page.text("#of-kind") == kind);
}

TEST_CASE("traits screen: a click on a girl opens her") {
    sTraitsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    CHECK_FALSE(page.shown("#tabs"));
    ui.search(page, "cat girl");
    page.click("#owner-0");
    CHECK(window_manager().GetWindow()->name() == "Girl Details");
    REQUIRE(window_manager().GetActiveGirl());
    CHECK(window_manager().GetActiveGirl()->FirstName() == "Mela");

    // and with a girl the page begins with her traits
    ui.see();
    CHECK(page.has_class("#tab-1", "on"));
    CHECK(has(page.text("#rows"), "Cat Girl"));
    CHECK_FALSE(has(page.text("#rows"), "Optimist"));
    page.click("#tab-0");
    CHECK(has(page.text("#rows"), "Optimist"));
}

TEST_CASE("traits screen: it opens and steps fast enough") {
    sTraitsUi ui;
    if (!ui.ok) return;
    const auto ms = [](auto what) {
        const auto start = std::chrono::steady_clock::now();
        what();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    const double opened = ms([&] { ui.see(); });
    const double steps = ms([&] { for (int i = 0; i < 20; ++i) { ui.press(SDLK_DOWN); window_manager().UpdateCurrent(); } }) / 20;
    MESSAGE("open: " << opened << " ms, one step: " << steps << " ms");
    CHECK(steps < 200);
}

TEST_CASE("trait modifiers: each names a trait that exists, and only once") {
    test_game::sScreens ui(1920, 1080);
    REQUIRE(ui.ok);
    std::set<std::string> names;
    for (const auto& name : g_Game->traits().get_all_traits()) names.insert(name);
    int checked = 0;
    for (const auto& file : std::filesystem::directory_iterator("Resources/Data/Traits")) {
        if (file.path().extension() != ".xml") continue;
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile(file.path().string().c_str()) == tinyxml2::XML_SUCCESS);
        if (std::string(doc.RootElement()->Value()) != "TraitMods") continue;
        for (auto* mod = doc.RootElement()->FirstChildElement("Modifier"); mod; mod = mod->NextSiblingElement("Modifier")) {
            std::set<std::string> once;
            for (auto* el = mod->FirstChildElement("Trait"); el; el = el->NextSiblingElement("Trait")) {
                CAPTURE(mod->Attribute("Name"));
                CAPTURE(el->Attribute("Name"));
                CHECK(names.count(el->Attribute("Name")) == 1);
                CHECK(once.insert(el->Attribute("Name")).second);
                ++checked;
            }
        }
    }
    CHECK(checked > 500);
}

TEST_CASE("trait modifiers: halves count for the room a girl prefers") {
    test_game::sScreens ui(1920, 1080);
    REQUIRE(ui.ok);
    sGirl girl(false);
    girl.set_stat(STAT_LEVEL, 0);
    const int before = cGirls::PreferredAccom(girl);    // 2.5
    CHECK(before == 2);
    girl.gain_trait("Elegant");                         // +0.5
    CHECK(girl.get_exact_trait_modifier("pref-accommodation") == doctest::Approx(0.5));
    CHECK(girl.get_trait_modifier("pref-accommodation") == 0);
    CHECK(cGirls::PreferredAccom(girl) == 3);
}

TEST_CASE("trait modifiers: the page does not show jobs that do not use them") {
    sTraitsUi ui;
    REQUIRE(ui.ok);
    auto page = ui.see();
    ui.search(page, "waitress");
    page.click("#rows .row");
    REQUIRE(page.text("#name") == "Waitress");
    CHECK(has(page.text("#effects"), "Cleaning+5"));
    CHECK_FALSE(has(page.text("#effects"), "+25"));
}
