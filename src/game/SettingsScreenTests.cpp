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

// The settings in the main menu and the rules of the game: groups, search, what is changed and saved, and ready-made rules.

#include "doctest.h"
#include <algorithm>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include <tinyxml2.h>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "cGameSettings.h"
#include "sConfig.h"
#include "screens/cScreenGameConfig.h"
#include "screens/cScreenSettings.h"

extern cConfig cfg;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    struct sSettingsUi : test_game::sScreens {
        explicit sSettingsUi(int w = 1920, int h = 1080) : sScreens(w, h) {
            window_manager().add_window(std::make_shared<cEmptyScreen>("Before"));
        }
        void show(const std::shared_ptr<cSettingsPage>& page, bool hud) {
            page->SetHasHud(hud);
            if (known.insert(page->name()).second) window_manager().add_window(page);
            shown = page.get();
            again();
        }
        void again() {
            window_manager().PopAll();
            window_manager().push("Before");
            window_manager().push(shown->name());
            window_manager().UpdateCurrent();
        }
        bool open() { return window_manager().GetWindow() == shown; }
        test_game::cPageProbe probe() { return test_game::cPageProbe(shown->page()); }
        /// The row of a setting of the group that is shown.
        std::string row(const std::string& key) {
            const auto& all = shown->settings();
            const auto at = std::find_if(all.begin(), all.end(), [&](const auto& s) { return s.key == key; });
            REQUIRE(at != all.end());
            const auto result = "#set-" + std::to_string(at - all.begin());
            shown->page().ScrollTo(result);
            return result;
        }
        void write(const std::string& where, const std::string& text) {
            probe().click(where);
            SDL_Keymod old = SDL_GetModState();
            for (int i = 0; i < 12; ++i) { press(SDLK_END); press(SDLK_BACKSPACE); }
            SDL_SetModState(old);
            shown->TextInput(text.c_str());
            window_manager().UpdateCurrent();
        }
        void hit(SDL_Keycode code) { press(code); window_manager().UpdateCurrent(); }

        cSettingsPage* shown = nullptr;
    };

    cGameSettings& rules() { return dynamic_cast<cGameSettings&>(g_Game->settings()); }
    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    /// The settings of this computer as they were before the test.
    struct sKeepConfig {
        ~sKeepConfig() {
            cfg.set_value("interface.fullscreen", fullscreen);
            cfg.set_value("interface.living-town", living);
            cfg.set_value("interface.width", width);
            cfg.set_value("interface.height", height);
            cfg.set_value("interface.image-styles", styles);
            cfg.save();
        }
        bool fullscreen = cfg.fullscreen(), living = cfg.living_town();
        int width = cfg.width(), height = cfg.height(), styles = int(cfg.image_style());
    };
}

TEST_CASE("settings: everything fits the screen") {
    for (auto [w, h] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(w);
        sSettingsUi ui(w, h);
        if (!ui.ok) return;
        for (int kind = 0; kind < 3; ++kind) {
            CAPTURE(kind);
            if (kind == 0) ui.show(std::make_shared<cScreenSettings>(sWindowSize{2560, 1440}), false);
            else ui.show(std::make_shared<cScreenGameConfig>(kind == 2), kind == 2);
            auto page = ui.probe();
            const SDL_Rect screen{0, 0, w, h};
            for (const char* part : {"#groups", "#page", "#find", "#back", "#save", "#undo"}) {
                CAPTURE(part);
                CHECK(inside(page.area(part), screen));
            }
            CHECK(page.shown("#load") == (kind != 0));
            for (int group = 0; page.shown("#group-" + std::to_string(group)); ++group) {
                page.click("#group-" + std::to_string(group));
                const auto& all = ui.shown->settings();
                for (std::size_t i = 0; i < all.size(); ++i) {
                    const auto row = "#set-" + std::to_string(i);
                    if (!page.shown(row)) continue;
                    CAPTURE(all[i].key);
                    const SDL_Rect whole = page.area(row);
                    for (const char* part : {" .words", " .control", " .normal", " .field", " .tabs", " .sizes", " .path"}) {
                        if (page.shown(row + part)) CHECK(page.area(row + part).x + page.area(row + part).w <= whole.x + whole.w + 1);   // rounding
                    }
                    if (page.shown(row + " .tabs")) CHECK(page.area(row + " .tabs").x >= page.area(row + " .words").x + page.area(row + " .words").w);
                    CHECK(page.area(row + " .words").w > 150 * w / 1920);
                }
                if (group < 3) ui.save("settings_" + std::to_string(kind) + "_" + std::to_string(group));
            }
        }
    }
}

TEST_CASE("settings of the computer: the size, fullscreen and the pictures") {
    sKeepConfig keep;
    sSettingsUi ui;
    if (!ui.ok) return;
    cfg.set_value("interface.fullscreen", false);
    cfg.set_value("interface.width", 1366);
    cfg.set_value("interface.height", 768);
    cfg.set_value("interface.image-styles", 7);
    ui.show(std::make_shared<cScreenSettings>(sWindowSize{2560, 1440}), false);
    auto page = ui.probe();
    CHECK(page.text(ui.row("size") + " .size.on .name") == "1366 × 768");
    CHECK(page.disabled("#undo"));

    // a size of the list fills in the numbers, and the numbers find the size in the list
    page.click(ui.row("size") + " .size");
    CHECK(ui.shown->setting("width").value == "1024");
    CHECK(ui.shown->setting("height").value == "768");
    ui.write(ui.row("width") + " .field", "1280");
    ui.hit(SDLK_RETURN);
    ui.write(ui.row("height") + " .field", "720");
    ui.hit(SDLK_RETURN);
    CHECK(page.text(ui.row("size") + " .size.on .name") == "1280 × 720");
    // too small for the game: brought into the range when the field is left
    ui.write(ui.row("width") + " .field", "20");
    CHECK(ui.shown->setting("width").value == "1280");
    ui.hit(SDLK_RETURN);
    CHECK(ui.shown->setting("width").value == "320");
    CHECK(ui.shown->page().query(ui.row("width") + " .field")->GetAttribute<Rml::String>("value", "") == "320");
    // a click elsewhere leaves the field too
    ui.write(ui.row("width") + " .field", "1280");
    page.click(ui.row("height") + " .more");
    CHECK(ui.shown->setting("width").value == "1280");
    CHECK(ui.shown->setting("height").value == "730");
    page.click(ui.row("height") + " .less");

    // in fullscreen the size does not matter
    page.click(ui.row("fullscreen") + " .switch");
    CHECK(page.has_class(ui.row("size"), "off"));
    page.click(ui.row("size") + " .size");
    CHECK(ui.shown->setting("width").value == "1280");

    page.click("#group-1");
    page.click(ui.row("photos") + " .switch");
    page.click("#save");
    CHECK_FALSE(ui.open());
    CHECK(cfg.fullscreen());
    CHECK(cfg.width() == 1280);
    CHECK(cfg.height() == 720);
    CHECK(int(cfg.image_style()) == 3);
}

TEST_CASE("game rules: changed, reset, undone and saved") {
    sSettingsUi ui;
    if (!ui.ok) return;
    ui.show(std::make_shared<cScreenGameConfig>(false), false);
    auto page = ui.probe();
    // every rule is there, as it is
    CHECK(ui.shown->settings().size() == rules().list_all_settings().size());
    const auto share = ui.shown->setting("user.house_percent.free").value;
    const bool tips = rules().get_bool("user.keep_tips.free");

    ui.write(ui.row("user.house_percent.free") + " .field", "35");
    ui.hit(SDLK_RETURN);
    page.click(ui.row("user.keep_tips.free") + " .switch");
    CHECK(ui.shown->num_unsaved() == 2);
    CHECK(page.text("#foot .note") == "2 changes, not saved yet");
    CHECK(page.text("#group-0 .info") == "2 changed");
    CHECK(rules().get_bool("user.keep_tips.free") == tips);        // nothing before Save
    page.click(ui.row("user.house_percent.free") + " .reset");
    CHECK(ui.shown->setting("user.house_percent.free").value == share);
    CHECK_FALSE(page.shown(ui.row("user.house_percent.free") + " .reset"));
    page.click("#undo");
    CHECK(ui.shown->num_unsaved() == 0);
    CHECK(page.text("#foot .note").empty());

    page.click(ui.row("user.keep_tips.free") + " .switch");
    page.click(ui.row("user.accommodation.free") + " .more");
    // the other horoscope was not allowed by the limits of the rule
    page.click("#pick-" + ui.row("user.horoscopetype").substr(5) + "-1");
    ui.save("settings_changed");
    page.click("#save");
    CHECK(rules().get_integer("user.horoscopetype") == 2);
    CHECK_FALSE(ui.open());
    CHECK(rules().get_bool("user.keep_tips.free") != tips);
    CHECK(rules().get_integer("user.accommodation.free") == cGameSettings().get_integer("user.accommodation.free") + 1);
}

TEST_CASE("game rules: what is typed stays in the allowed range, and the lowest is not above the highest") {
    sSettingsUi ui;
    if (!ui.ok) return;
    ui.show(std::make_shared<cScreenGameConfig>(false), false);
    auto page = ui.probe();
    page.click("#group-7");
    const std::string chance = "pregnancy.chance.player";
    ui.write(ui.row(chance) + " .field", "12,5");
    ui.hit(SDLK_RETURN);
    CHECK(ui.shown->setting(chance).value == "12.5");
    CHECK(ui.shown->page().query(ui.row(chance) + " .field")->GetAttribute<Rml::String>("value", "") == "12.5");
    ui.write(ui.row(chance) + " .field", "500");
    CHECK(ui.shown->setting(chance).value == "12.5");
    ui.hit(SDLK_RETURN);
    CHECK(ui.shown->setting(chance).value == "100");
    ui.write(ui.row(chance) + " .field", "abc");
    ui.hit(SDLK_ESCAPE);        // leaves the field, not the page
    CHECK(ui.open());
    CHECK(ui.shown->setting(chance).value == "100");

    page.click("#group-5");
    ui.write(ui.row("slave_market.min_weekly_new") + " .field", "18");
    ui.hit(SDLK_RETURN);
    CHECK(ui.shown->setting("slave_market.min_weekly_new").value == "18");
    CHECK(ui.shown->setting("slave_market.max_weekly_new").value == "18");
    // Save takes what is still being typed
    ui.write(ui.row("slave_market.unique_chance") + " .field", "7");
    page.click("#save");
    CHECK(rules().get_percent("slave_market.unique_chance").as_percentage() == doctest::Approx(7));
    CHECK(rules().get_percent("pregnancy.chance.player").as_percentage() == doctest::Approx(100));
    CHECK(rules().get_integer("slave_market.max_weekly_new") == 18);
}

TEST_CASE("game rules: the search looks through all groups") {
    sSettingsUi ui;
    if (!ui.ok) return;
    ui.show(std::make_shared<cScreenGameConfig>(false), false);
    auto page = ui.probe();
    ui.write("#find", "slave");
    CHECK(page.text("#group") == "Found");
    CHECK(page.shown(ui.row("user.pay.slave")));
    CHECK(page.shown(ui.row("money.sell.slave")));
    CHECK_FALSE(page.shown("#group-0.on"));
    ui.save("settings_search");
    ui.write("#find", "zzz");
    CHECK(page.shown("#nothing"));
    ui.hit(SDLK_ESCAPE);        // out of the field
    ui.hit(SDLK_ESCAPE);        // the search ends
    CHECK(ui.open());
    CHECK(page.text("#group") == "House rules");
    ui.hit(SDLK_ESCAPE);        // and now the page, as nothing was changed
    CHECK_FALSE(ui.open());
}

TEST_CASE("game rules: leaving with changes asks first") {
    sSettingsUi ui;
    if (!ui.ok) return;
    ui.show(std::make_shared<cScreenGameConfig>(true), true);
    auto page = ui.probe();
    const bool pay = rules().get_bool("user.pay.slave");
    page.click(ui.row("user.pay.slave") + " .switch");
    page.click("#back");
    window_manager().UpdateCurrent();
    CHECK_FALSE(ui.open());         // the question
    ui.hit(SDLK_ESCAPE);
    window_manager().UpdateCurrent();
    CHECK(ui.open());
    CHECK(ui.shown->num_unsaved() == 1);        // still there
    page.click("#back");
    ui.press(SDLK_TAB);         // the safe answer is marked first
    ui.press(SDLK_RETURN);
    for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
    CHECK_FALSE(ui.open());
    CHECK(rules().get_bool("user.pay.slave") == pay);
    ui.again();
    CHECK(ui.shown->num_unsaved() == 0);
}

TEST_CASE("game rules: ready-made rules") {
    for (bool in_game : {false, true}) {
        CAPTURE(in_game);
        sSettingsUi ui;
        if (!ui.ok) return;
        ui.show(std::make_shared<cScreenGameConfig>(in_game), in_game);
        auto page = ui.probe();
        CHECK(page.shown("#group-2") != in_game);
        const int gold = rules().get_integer("initial.gold");
        page.click("#load");
        ui.choose(2);               // Easy, Medium, Hard
        CHECK(ui.open());
        CHECK(page.text("#foot .note").find("not saved yet") != std::string::npos);
        CHECK(rules().get_integer("initial.gold") == gold);
        cGameSettings hard;
        tinyxml2::XMLDocument file;
        REQUIRE(file.LoadFile("Resources/Presets/Hard.xml") == tinyxml2::XML_SUCCESS);
        hard.load_xml(*file.RootElement());
        page.click("#save");
        CHECK(rules().get_integer("initial.gold") == hard.get_integer("initial.gold"));
        CHECK(rules().get_percent("tax.rate").as_ratio() == doctest::Approx(hard.get_percent("tax.rate").as_ratio()));
    }
}
