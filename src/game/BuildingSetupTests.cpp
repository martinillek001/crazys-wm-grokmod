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

// The settings of a building: what is bought for it, how much it advertises, when its girls rest and what they offer.

#include "doctest.h"
#include <memory>
#include <string>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "Establishment.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenBuildingSetup.h"

namespace {
    struct sSetupUi : test_game::sScreens {
        explicit sSetupUi(int width = 1920, int height = 1080) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            g_Game->gold().reset();
            g_Game->gold().misc_credit(200000);
            setup = std::make_shared<cScreenBuildingSetup>();
        }
        cBuilding& add(BuildingType type, const char* name) {
            auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{20, "", type});
            building.set_name(name);
            return building;
        }
        test_game::cPageProbe see(cBuilding& building) {
            open(setup, building);
            return test_game::cPageProbe(setup->page());
        }
        /// Clicks on a slider at this part of its length.
        void slide(test_game::cPageProbe& page, const std::string& what, double part) {
            setup->page().ScrollTo(what);
            const SDL_Rect at = page.area(what);
            REQUIRE(at.w > 0);
            const int x = at.x + int(at.w * part), y = at.y + at.h / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        std::shared_ptr<cScreenBuildingSetup> setup;
    };
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("building setup: every kind of building fits the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sSetupUi ui(width, height);
        if (!ui.ok) return;
        ui.game.brothel->m_AdvertisingBudget = 450;
        ui.game.brothel->set_auto_rest_girls(true);
        ui.game.brothel->m_RejectCustomersRestrict = 7;
        ui.game.brothel->set_sex_type_allowed(SKILL_ANAL, false);
        struct sKind { BuildingType type; const char* name; };
        std::vector<std::pair<cBuilding*, std::string>> all{{ui.game.brothel, "brothel"}, {&g_Game->buildings().get_building(1), "house"}};
        for (auto kind : {sKind{BuildingType::ARENA, "arena"}, {BuildingType::CASINO, "casino"}, {BuildingType::CLINIC, "clinic"}, {BuildingType::SCHOOL, "school"},
                          {BuildingType::FARM, "farm"}, {BuildingType::THEATRE, "theatre"}, {BuildingType::WORKSHOP, "workshop"}}) {
            all.emplace_back(&ui.add(kind.type, kind.name), kind.name);
        }
        for (auto& [building, name] : all) {
            CAPTURE(name);
            auto page = ui.see(*building);
            const SDL_Rect list = page.area("#list"), middle = page.area("#setup"), offers = page.area("#offers-panel");
            CHECK(list.x + list.w <= middle.x);
            CHECK(middle.x + middle.w <= offers.x);
            CHECK(offers.x + offers.w <= width);
            for (const char* part : {"#card-rooms", "#card-potions", "#card-rest", "#potions-20"}) {
                CAPTURE(part);
                const SDL_Rect at = page.area(part);
                CHECK(at.w > 0);
                CHECK(at.x >= middle.x);
                CHECK(at.x + at.w <= middle.x + middle.w);
            }
            const SDL_Rect back = page.area("#back"), last = page.area("#offer-0");
            CHECK(back.y + back.h <= offers.y + offers.h);
            CHECK(last.y + last.h <= back.y);
            ui.save("setup_" + name);
        }
    }
}

TEST_CASE("building setup: rooms, class and equipment of a brothel are bought") {
    sSetupUi ui;
    if (!ui.ok) return;
    auto& brothel = *ui.game.brothel;
    brothel.m_NumRooms = 5;
    auto page = ui.see(brothel);
    const auto before = g_Game->gold().ival();
    const int cost = establishment::new_rooms_cost(brothel), more = establishment::rooms_to_build(brothel);
    page.click("#build");
    CHECK(brothel.num_rooms() == 5 + more);
    CHECK(g_Game->gold().ival() == before - cost);
    page.click("#refit");
    ui.read_message();
    CHECK(brothel.rooms_standard() == establishment::ERooms::COSY);

    page.click("#baths");
    ui.read_message();
    CHECK(brothel.has_equipment(establishment::BATHS));
    CHECK_FALSE(page.shown("#baths"));
    CHECK(page.shown("#baths-here"));
    for (int i = 0; i < 3 && page.shown("#upgrade") && !page.disabled("#upgrade"); ++i) {
        page.click("#upgrade");
        ui.read_message();
    }
    const auto risen = brothel.brothel_class();
    CHECK(risen != establishment::EClass::DIVE);
    page.click("#step-down");
    ui.choose(1);           // keep it
    CHECK(brothel.brothel_class() == risen);
    page.click("#step-down");
    ui.choose(0);
    CHECK(brothel.brothel_class() == establishment::previous_class(risen));

    // without gold each line says what it costs, and nothing can be bought
    g_Game->gold().reset();
    g_Game->gold().misc_debit(g_Game->gold().ival());
    ui.see(brothel);
    CHECK(page.disabled("#refit"));
    CHECK(page.disabled("#parlours"));
    page.click("#parlours");
    CHECK_FALSE(brothel.has_equipment(establishment::PARLOURS));
}

TEST_CASE("building setup: potions, advertising and rest") {
    sSetupUi ui;
    if (!ui.ok) return;
    auto& brothel = *ui.game.brothel;
    auto page = ui.see(brothel);
    const int potions = brothel.m_AntiPreg.Potions;
    page.click("#potions-10");
    page.click("#potions-20");
    CHECK(brothel.m_AntiPreg.Potions == potions + 30);
    CHECK(has(page.text("#card-potions .about"), std::to_string(potions + 30) + " in stock"));
    const bool automatic = brothel.m_AntiPreg.AutoBuy;
    page.click("#auto-potions");
    CHECK(brothel.m_AntiPreg.AutoBuy != automatic);

    // opening the page changes nothing, a click on the slider does
    brothel.m_AdvertisingBudget = 450;
    ui.see(brothel);
    CHECK(brothel.m_AdvertisingBudget == 450);
    ui.slide(page, "#advert", 0.75);
    CHECK(brothel.m_AdvertisingBudget > 1200);
    CHECK(brothel.m_AdvertisingBudget < 1800);
    CHECK(brothel.m_AdvertisingBudget % 50 == 0);
    CHECK(has(page.text("#advert-text"), "rich guests"));

    brothel.set_auto_rest_girls(false);
    ui.see(brothel);
    CHECK_FALSE(page.shown("#rest-from"));
    page.click("#rests");
    CHECK(brothel.auto_rest_girls());
    // the one that is moved pushes the other
    ui.slide(page, "#rest-from", 0.3);
    CHECK(brothel.auto_rest_start() < 50);
    CHECK(brothel.auto_rest_end() < brothel.auto_rest_start());
    ui.slide(page, "#rest-to", 0.8);
    CHECK(brothel.auto_rest_end() > 60);
    CHECK(brothel.auto_rest_start() > brothel.auto_rest_end());
}

TEST_CASE("building setup: what the girls offer is ticked") {
    sSetupUi ui;
    if (!ui.ok) return;
    auto& brothel = *ui.game.brothel;
    for (const auto& offer : cScreenBuildingSetup::offers()) brothel.set_sex_type_allowed(offer.Skill, true);
    auto page = ui.see(brothel);
    CHECK(page.disabled("#offer-all"));
    for (std::size_t i = 0; i < cScreenBuildingSetup::offers().size(); ++i) {
        const auto& offer = cScreenBuildingSetup::offers()[i];
        const std::string line = "#offer-" + std::to_string(i);
        CAPTURE(offer.Name);
        CHECK(page.has_class(line + " .check", "on"));
        CHECK(page.shown(line + " .icon") == offer.Pregnancy);
        page.click(line);
        CHECK_FALSE(brothel.is_sex_type_allowed(offer.Skill));
        CHECK_FALSE(page.has_class(line + " .check", "on"));
    }
    page.click("#offer-all");
    for (const auto& offer : cScreenBuildingSetup::offers()) CHECK(brothel.is_sex_type_allowed(offer.Skill));
}

TEST_CASE("building setup: the list, the keys and the way back") {
    sSetupUi ui;
    if (!ui.ok) return;
    auto& farm = ui.add(BuildingType::FARM, "Green Hill");
    auto page = ui.see(*ui.game.brothel);
    page.click("#row-2");
    CHECK(window_manager().GetActiveBuilding() == &farm);
    CHECK(page.text("#name h1") == "Green Hill");
    CHECK_FALSE(page.shown("#card-class"));
    ui.press(SDLK_A);
    ui.press(SDLK_A);
    window_manager().UpdateCurrent();
    CHECK(window_manager().GetActiveBuilding() == ui.game.brothel);
    CHECK(page.shown("#card-class"));
}
