/*
 * Tests for the town map: its layout file, hit testing, the camera, and the real town screen (who owns what, the card
 * of a building, its buttons and keys, dragging and zooming). Drawing uses SDL's "dummy" video driver, so it needs
 * neither a display nor a graphics card. If the video cannot be initialized, those tests do nothing. If the
 * environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */

#include "ReadScreen.h"
#include "Districts.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include "doctest.h"
#include "IGame.h"
#include "Factions.h"
#include "Moneylender.h"
#include "cGangManager.hpp"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "PageProbe.h"
#include "screens/cScreenTown.h"
#include "screens/cScreenRivalGirls.h"
#include "screens/cTownMap.h"
#include "screens/cTownLife.h"
#include "screens/cHud.h"
#include "widgets/cDialog.h"
#include "cGold.h"
#include "cRival.h"
#include "Establishment.h"
#include "Takeover.h"
#include "RivalGirls.h"
#include "character/sGirl.h"
#include "TownLots.h"
#include "ArenaBets.h"
#include "ArenaPatients.h"
#include "Scholarship.h"
#include "buildings/theatre/cTheatre.h"
#include "BuildingLinks.h"
#include "Recruiting.h"
#include "Parade.h"
#include "TownFeasts.h"
#include "HeadlessTestGame.h"
#include "Residence.h"
#include "ShowFight.h"
#include "League.h"
#include <tinyxml2.h>
#include "Feasts.h"
#include "Outfits.h"
#include "Produce.h"
#include "cShop.h"
#include "sStorage.h"
#include <algorithm>
#include <map>
#include "sConfig.h"

extern std::unique_ptr<IGame> g_Game;
extern cConfig cfg;

namespace {
    const char* LAYOUT = "Resources/Themes/Default/TownMap/town_map.xml";

    bool file_exists(const std::string& path) {
        std::ifstream file(path);
        return file.good();
    }
}

TEST_CASE("the town map layout") {
    sTownMapLayout layout = load_town_map_layout(LAYOUT);
    // stage 6b: the town of five districts (the temporary map of stage 6a)
    CHECK(layout.width == 8000);
    CHECK(layout.height == 4240);
    CHECK(layout.rows * layout.tile_size >= layout.height);
    CHECK(layout.cols * layout.tile_size >= layout.width);
    CHECK(layout.half_rows * layout.tile_size * 2 >= layout.height);
    CHECK(layout.half_cols * layout.tile_size * 2 >= layout.width);
    // 20 buildings and the 5 districts; the two further brothel lots of Rose Street are gone
    REQUIRE(layout.lots.size() == 25);
    CHECK(layout.index_of("brothel_6") < 0);
    CHECK(layout.index_of("brothel_7") < 0);

    // every place of the town has its building
    for (const char* name : {"golden_rose", "brothel_2", "brothel_3", "brothel_4", "brothel_5", "centre", "farm",
                             "arena", "studio", "clinic", "player_house", "shop", "slave_market", "town_hall", "bank",
                             "prison", "city_gate", "temple", "workshop", "school"}) {
        CAPTURE(name);
        int index = layout.index_of(name);
        REQUIRE(index >= 0);
        const sTownLot& lot = layout.lots[index];
        CHECK(lot.height > 100);
        // a brothel has one look per class
        CHECK(lot.looks.size() == (lot.kind == ETownLotKind::BROTHEL ? establishment::NUM_CLASSES : 0));
        std::vector<std::string> images{name};
        if (!lot.looks.empty()) images.clear();
        for (std::size_t look = 0; look < lot.looks.size(); ++look) {
            CHECK(lot.looks[look].height > 100);
            images.push_back(name + ("_" + std::to_string(look)));
        }
        for (const auto& image : images) {
            CAPTURE(image);
            CHECK(file_exists("Resources/Themes/Default/TownMap/sprite_" + image + ".png"));
            if (lot.aura) {
                CHECK(file_exists("Resources/Themes/Default/TownMap/aura_owned_" + image + ".png"));
                CHECK(file_exists("Resources/Themes/Default/TownMap/aura_free_" + image + ".png"));
            }
        }
        // the plot is around the point where the building stands
        CHECK(point_in_polygon(lot.polygon, lot.x, lot.y + 20));
    }
    // stage 6b: the districts are areas without a building; the name stands inside, and every building is in the
    // district that the rules give it (districts::of_lot), the farm outside the walls in none
    for (const char* name : {"district_rose", "district_market", "district_upper", "district_lower",
                             "district_harbour"}) {
        CAPTURE(name);
        const int index = layout.index_of(name);
        REQUIRE(index >= 0);
        const sTownLot& area = layout.lots[index];
        CHECK(area.kind == ETownLotKind::DISTRICT);
        CHECK(area.polygon.size() >= 3);
        CHECK(point_in_polygon(area.polygon, area.x, area.y));
        districts::EDistrict district;
        CHECK(districts::of_label(name, district));
    }
    for (const auto& lot : layout.lots) {
        if (lot.kind == ETownLotKind::DISTRICT) continue;
        CAPTURE(lot.name);
        districts::EDistrict district;
        const bool in_one = districts::of_lot(lot.name, district);
        CHECK(in_one == (lot.name != "farm"));
        if (!in_one) continue;
        const int index = layout.index_of(std::string("district_") + districts::data(district).Key);
        REQUIRE(index >= 0);
        CHECK(point_in_polygon(layout.lots[index].polygon, lot.x, lot.y));
    }
    // stage 6b: the decor: houses and trees in front of the lots, in drawing order, each with its picture
    REQUIRE_FALSE(layout.decor.empty());
    for (std::size_t i = 0; i < layout.decor.size(); ++i) {
        const sTownDecor& decor = layout.decor[i];
        CAPTURE(decor.sprite);
        CHECK(file_exists("Resources/Themes/Default/TownMap/decor_" + decor.sprite + ".png"));
        CHECK(decor.scale > 0.5f);
        CHECK(decor.x > 0);
        CHECK(decor.x < layout.width);
        if (i > 0) CHECK(layout.decor[i - 1].sort_y <= decor.sort_y);
    }
    CHECK(layout.lots[layout.index_of("bank")].kind == ETownLotKind::SERVICE);
    CHECK(layout.lots[layout.index_of("brothel_2")].kind == ETownLotKind::BROTHEL);
    CHECK(layout.lots[layout.index_of("arena")].kind == ETownLotKind::OWNABLE);
    CHECK(layout.lots[layout.index_of("player_house")].kind == ETownLotKind::HOME);
    CHECK_FALSE(layout.lots[layout.index_of("bank")].aura);
    CHECK(layout.lots[layout.index_of("arena")].aura);

    // drawn from the back to the front
    for (std::size_t i = 1; i < layout.lots.size(); ++i) CHECK(layout.lots[i - 1].sort_y <= layout.lots[i].sort_y);

    SDL_FRect box = layout.town_box();
    CHECK(box.x > 0);
    CHECK(box.y > 0);
    CHECK(box.x + box.w < layout.width);
    CHECK(box.y + box.h < layout.height);

    CHECK_THROWS(load_town_map_layout("Resources/Themes/Default/TownMap/no_such_file.xml"));
}

TEST_CASE("hit testing a lot") {
    sTownLot lot;
    lot.x = 100;
    lot.y = 100;
    lot.height = 80;
    lot.polygon = {SDL_FPoint{40, 100}, SDL_FPoint{100, 130}, SDL_FPoint{160, 100}, SDL_FPoint{100, 70}};
    CHECK(point_in_polygon(lot.polygon, 100, 100));
    CHECK(point_in_polygon(lot.polygon, 60, 100));
    CHECK_FALSE(point_in_polygon(lot.polygon, 45, 80));
    CHECK_FALSE(point_in_polygon(lot.polygon, 100, 140));
    // the building above the plot belongs to it, up to its roof
    CHECK(lot_contains(lot, 100, 40));
    CHECK(lot_contains(lot, 60, 30));
    CHECK_FALSE(lot_contains(lot, 100, 10));
    CHECK_FALSE(lot_contains(lot, 100, 135));
    CHECK_FALSE(lot_contains(lot, 170, 60));
}

TEST_CASE("the town map camera") {
    cTownCamera camera;
    camera.SetWorld(4960, 2720);
    camera.SetZoomLimits(0.3f, 1.0f);
    camera.SetViewport(SDL_Rect{0, 56, 1920, 1024});

    // the smallest zoom shows the whole map (stage 6b), and no zoom shows more than it needs to
    CHECK(camera.min_zoom() == doctest::Approx(1024.f / 2720.f));
    camera.ZoomAt(0.1f, 960, 500, 0);
    CHECK(camera.zoom() == doctest::Approx(camera.min_zoom()));
    camera.ZoomAt(5.f, 960, 500, 0);
    CHECK(camera.zoom() == doctest::Approx(1.f));
    camera.PanBy(100000, 100000);
    CHECK(camera.left() == doctest::Approx(0));
    CHECK(camera.top() == doctest::Approx(0));
    camera.PanBy(-100000, -100000);
    CHECK(camera.left() == doctest::Approx(4960 - 1920));
    CHECK(camera.top() == doctest::Approx(2720 - 1024));

    // map and screen points convert both ways
    camera.ZoomAt(0.75f, 960, 500, 0);
    SDL_FPoint map = camera.ToMap(700, 400);
    SDL_FPoint screen = camera.ToScreen(map.x, map.y);
    CHECK(screen.x == doctest::Approx(700));
    CHECK(screen.y == doctest::Approx(400));

    SUBCASE("a zoom keeps the point under the mouse in place") {
        camera.CenterOn(2480, 1360);
        SDL_FPoint before = camera.ToMap(800, 600);
        camera.Step(1, 800, 600, 1000);
        CHECK(camera.animating());
        CHECK(camera.target_zoom() == doctest::Approx(0.9375f));
        camera.Update(1090);
        CHECK(camera.zoom() > 0.75f);
        CHECK(camera.zoom() < 0.9375f);
        camera.Update(2000);
        CHECK_FALSE(camera.animating());
        CHECK(camera.zoom() == doctest::Approx(0.9375f));
        SDL_FPoint after = camera.ToMap(800, 600);
        CHECK(after.x == doctest::Approx(before.x).epsilon(0.001));
        CHECK(after.y == doctest::Approx(before.y).epsilon(0.001));
        // the next step lands on 1:1
        camera.Step(1, 800, 600, 3000, 0);
        CHECK(camera.zoom() == doctest::Approx(1.f));
    }
    SUBCASE("fitting a box shows all of it") {
        SDL_FRect box{500, 300, 3600, 1800};
        camera.Fit(box);
        SDL_FPoint a = camera.ToScreen(box.x, box.y);
        SDL_FPoint b = camera.ToScreen(box.x + box.w, box.y + box.h);
        CHECK(a.x >= -0.5f);
        CHECK(a.y >= 55.5f);
        CHECK(b.x <= 1920.5f);
        CHECK(b.y <= 1080.5f);
    }
    SUBCASE("a smaller window keeps the middle of the map") {
        camera.CenterOn(2000, 1200);
        camera.SetViewport(SDL_Rect{0, 40, 1366, 728});
        SDL_FPoint middle = camera.ToMap(683, 40 + 364);
        CHECK(middle.x == doctest::Approx(2000).epsilon(0.01));
        CHECK(middle.y == doctest::Approx(1200).epsilon(0.01));
    }
}

namespace {
    struct sSilentSink : public IMessageSink {
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override {}
        std::vector<std::string> messages;
    };

    /// A screen that the town opens, without anything on it.
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    /// A game with a brothel and the house, the interface, the HUD and the real town screen.
    struct sTownUi {
        explicit sTownUi(int width = 1920, int height = 1080) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
            house = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house->m_NumRooms = 20;
            house->set_name("Your House");

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Player's Office", "Building Management", "Girl Management", "Building Setup",
                                     "Item Management", "Slave Market", "Prison",
                                     "Turn Summary", "Main Menu"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            // stage 5b: the girls of a rival, opened from its card
            auto rival_girls = std::make_shared<cScreenRivalGirls>();
            rival_girls->SetHasHud(true);
            rival_girls_screen = rival_girls.get();
            window_manager().add_window(rival_girls);
            auto made = std::make_shared<cScreenTown>();
            made->set_name("Town");
            made->SetHasHud(true);
            town = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Main Menu");
            window_manager().push("Player's Office");
            window_manager().push("Town");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sTownUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        /// The dialog that asks for an amount is open.
        bool asks_amount() const {
            const auto dialog = window_manager().GetDialog();
            return dialog && dialog->content().kind == sDialog::NUMBER;
        }
        void give_amount(int amount) {
            window_manager().GetDialog()->SetValue(std::to_string(amount));
            window_manager().GetDialog()->Answer();
        }

        cTownMap& map() { return town->town_map(); }
        test_game::cPageProbe page() { return test_game::cPageProbe(town->page()); }
        SDL_Rect card() { return page().area("#card"); }
        /// A button of the card.
        SDL_Rect act(int i) { return page().area("#act-" + std::to_string(i)); }
        int lot(const char* name) { return map().layout().index_of(name); }
        std::string top() { return window_manager().GetWindow()->name(); }

        /// A point on the building itself.
        SDL_Point on(const char* name) {
            int index = lot(name);
            REQUIRE(index >= 0);
            const sTownLot& l = map().layout().lots[index];
            SDL_FPoint p = map().camera().ToScreen(l.x, l.y - l.height * 0.4f);
            return SDL_Point{(int)p.x, (int)p.y};
        }
        /// A point on the map where there is no building, button or card.
        SDL_Point empty_point() {
            for (int y = 120; y < 980; y += 37) {
                for (int x = 10; x < 1900; x += 41) {
                    if (ui_free(x, y)) return SDL_Point{x, y};
                }
            }
            FAIL("no empty point on the map");
            return SDL_Point{0, 0};
        }
        bool ui_free(int x, int y) {
            return map().LotAt(x, y) < 0 && !town->page().Covers(x, y) && !town->GetCustomTooltip(x, y, dummy_key, dummy);
        }
        const void* dummy_key = nullptr;
        sTooltipContent dummy;
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void down(int x, int y) { move(x, y); window_manager().OnMouseClick(x, y, true); }
        void up(int x, int y) { move(x, y); window_manager().OnMouseClick(x, y, false); }
        void click(int x, int y) { down(x, y); up(x, y); }
        void click(SDL_Point p) { click(p.x, p.y); }
        void click(const SDL_Rect& r) { click(r.x + r.w / 2, r.y + r.h / 2); }
        void press(SDL_Keycode key, Uint16 mod = SDL_KMOD_NONE) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, mod};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
        }
        void finish_zoom() { map().camera().Update(SDL_GetTicks() + 10000); }
        /// Draws a frame: the map lays out its name plates (and the district labels) only when it draws.
        void draw() {
            window_manager().UpdateCurrent();
            SDL_RenderClear(gfx.GetRenderer());
            window_manager().Draw();
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = read_screen(renderer);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        CGraphics gfx;
        bool ok = false;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        cBuilding* house = nullptr;
        cScreenTown* town = nullptr;
        cScreenRivalGirls* rival_girls_screen = nullptr;
    };
}

TEST_CASE("the town map shows who owns what") {
    sTownUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.map().IsLoaded());
    REQUIRE(ui.map().layout().lots.size() == 25);

    // the map fills the screen below the HUD and starts with the whole town
    const SDL_Rect& vp = ui.map().camera().viewport();
    CHECK(vp.x == 0);
    CHECK(vp.y == window_manager().GetTheme().hud_height());
    CHECK(vp.w == 1920);
    CHECK(vp.y + vp.h == 1080);
    for (const auto& l : ui.map().layout().lots) {
        SDL_FPoint p = ui.map().camera().ToScreen(l.x, l.y);
        CHECK(p.x > 0);
        CHECK(p.x < 1920);
        CHECK(p.y > vp.y);
        CHECK(p.y < 1080);
    }

    auto info = [&](const char* name) -> const sTownLotInfo& { return ui.map().info(ui.lot(name)); };
    CHECK(info("golden_rose").state == ETownLotState::OWNED);
    CHECK(info("golden_rose").active);
    CHECK(info("golden_rose").title == "The Golden Rose");
    CHECK(info("player_house").state == ETownLotState::OWNED);
    CHECK_FALSE(info("player_house").active);
    // stage 2a: the town sells no more brothels
    CHECK(info("brothel_2").state == ETownLotState::HIDDEN);
    CHECK(info("brothel_3").state == ETownLotState::HIDDEN);
    // stage 6b: the workshop and the school on lots of their own
    CHECK(info("brothel_5").state == ETownLotState::HIDDEN);
    CHECK(info("workshop").title == "Workshop");
    CHECK(info("school").title == "Courtesan School");
    CHECK(info("workshop").state != ETownLotState::HIDDEN);
    CHECK(info("school").state != ETownLotState::HIDDEN);
    CHECK(info("bank").state == ETownLotState::SERVICE);
    CHECK(info("city_gate").state == ETownLotState::SERVICE);
    CHECK(info("city_gate").badges.size() == 1);
    ui.save("town_map_overview");

    SUBCASE("with the gold, a building is for sale: no building needs extorted businesses any more") {
        g_Game->gold().misc_credit(20000);
        g_Game->gang_manager().set_businesses(districts::Counts{});
        ui.town->init(false);
        CHECK(info("centre").state == ETownLotState::FOR_SALE);     // the casino, 15,000
        CHECK(info("centre").title == "Casino");
        CHECK(info("centre").price == "15,000");
        CHECK(info("clinic").price == "15,000");
        CHECK(info("farm").state == ETownLotState::FOR_SALE);
        CHECK(info("arena").state == ETownLotState::FOR_SALE);
        CHECK(info("studio").state == ETownLotState::FOR_SALE);
        CHECK(info("clinic").state == ETownLotState::FOR_SALE);
        CHECK(info("brothel_2").state == ETownLotState::HIDDEN);
        CHECK(info("workshop").state == ETownLotState::FOR_SALE);   // 10,000
        CHECK(info("school").state == ETownLotState::FOR_SALE);     // 10,000
        CHECK(info("school").price == "10,000");
        CHECK(info("centre").actions.front().enabled);
    }
    SUBCASE("without the gold, a building is locked and says how much is missing") {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        ui.town->init(false);
        CHECK(info("studio").state == ETownLotState::LOCKED);
        CHECK(info("studio").lock_text == "Needs 20,000 more gold");
    }
    SUBCASE("badges show what needs attention") {
        ui.brothel->m_Filthiness = 80;
        ui.brothel->m_Finance.building_upkeep(500);
        ui.town->init(false);
        const auto& badges = info("golden_rose").badges;
        CHECK(std::find(badges.begin(), badges.end(), ETownBadge::FILTH) != badges.end());
        CHECK(std::find(badges.begin(), badges.end(), ETownBadge::LOSS) != badges.end());
        ui.save("town_map_badges");
    }
}

TEST_CASE("a click on a building opens its card") {
    sTownUi ui;
    if (!ui.ok) return;
    // closer, at 1:1
    ui.map().camera().ZoomAt(1.f, 960, 560, 0);
    ui.map().CenterOnLot(ui.lot("golden_rose"));
    ui.save("town_map_zoomed");

    ui.click(ui.on("golden_rose"));
    REQUIRE(ui.map().IsCardOpen());
    CHECK(ui.map().Selected() == ui.lot("golden_rose"));
    SDL_Rect card = ui.card();
    CHECK(card.w > 0);
    CHECK(card.y >= ui.map().camera().viewport().y);
    CHECK(card.y + card.h <= 1080);
    // it does not cover the building
    SDL_Point building = ui.on("golden_rose");
    CHECK_FALSE((building.x >= card.x && building.x < card.x + card.w && building.y >= card.y && building.y < card.y + card.h));
    ui.move(ui.act(0).x + 20, ui.act(0).y + 10);
    ui.save("town_map_card_owned");

    SUBCASE("Escape closes the card, then goes back") {
        ui.press(SDLK_ESCAPE);
        CHECK_FALSE(ui.map().IsCardOpen());
        CHECK(ui.top() == "Town");
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Player's Office");
    }
    SUBCASE("a click on empty ground closes it") {
        SDL_Point empty = ui.empty_point();
        ui.click(empty);
        CHECK_FALSE(ui.map().IsCardOpen());
        CHECK(ui.top() == "Town");
    }
    SUBCASE("the close button closes it") {
        ui.click(ui.page().area("#close"));
        CHECK_FALSE(ui.map().IsCardOpen());
    }
    SUBCASE("Manage opens the building") {
        ui.click(ui.act(0));
        CHECK(ui.top() == "Building Management");
        CHECK(window_manager().GetActiveBuilding() == ui.brothel);
    }
    SUBCASE("Enter does the first action, the numbers the others") {
        ui.press(SDLK_2);
        CHECK(ui.top() == "Girl Management");
    }
    SUBCASE("a card of another building can make it the active one") {
        ui.press(SDLK_ESCAPE);
        ui.map().CenterOnLot(ui.lot("player_house"));
        ui.click(ui.on("player_house"));
        REQUIRE(ui.map().Selected() == ui.lot("player_house"));
        const auto& actions = ui.map().info(ui.lot("player_house")).actions;
        REQUIRE(actions.size() == 4);
        CHECK(actions[2].label == "Setup");
        CHECK(actions[3].label == "Set active");
        ui.press(SDLK_4);
        CHECK(window_manager().GetActiveBuilding() == ui.house);
        CHECK(ui.top() == "Town");
        CHECK(ui.map().info(ui.lot("player_house")).active);
        CHECK_FALSE(ui.map().info(ui.lot("golden_rose")).active);
    }
}

TEST_CASE("Back from what a building card opens") {
    sTownUi ui;
    if (!ui.ok) return;
    window_manager().SetActiveBuilding(ui.house);
    auto open_card = [&](const char* lot) {
        // as the Town page of the HUD
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Town");
        window_manager().UpdateCurrent();
        ui.map().camera().ZoomAt(1.f, 960, 560, 0);
        ui.map().CenterOnLot(ui.lot(lot));
        ui.click(ui.on(lot));
        REQUIRE(ui.map().Selected() == ui.lot(lot));
    };
    // what a screen's Back (or Escape) does: the screen under it comes back
    auto back = [&]() {
        window_manager().Pop();
        REQUIRE(window_manager().GetWindow());
        return ui.top();
    };

    SUBCASE("Girls, then Back: the town again") {
        open_card("golden_rose");
        ui.press(SDLK_2);
        CHECK(ui.top() == "Girl Management");
        CHECK(window_manager().GetActiveBuilding() == ui.brothel);
        CHECK(back() == "Town");
        CHECK_FALSE(ui.map().IsCardOpen());
        CHECK(back() == "Player's Office");
    }
    SUBCASE("Manage: the building over the office, as the Buildings page") {
        open_card("golden_rose");
        ui.press(SDLK_1);
        CHECK(ui.top() == "Building Management");
        CHECK(back() == "Player's Office");
        CHECK(back() == "Main Menu");
    }
    SUBCASE("Manage on the house") {
        open_card("player_house");
        ui.press(SDLK_1);
        CHECK(ui.top() == "Building Management");
        CHECK(back() == "Player's Office");
    }
    SUBCASE("Setup, then Back: the town again") {
        open_card("golden_rose");
        ui.press(SDLK_3);
        CHECK(ui.top() == "Building Setup");
        CHECK(back() == "Town");
    }
    SUBCASE("the shops, then Back: the town again") {
        for (const char* lot : {"slave_market", "shop", "bank", "town_hall", "prison"}) {
            CAPTURE(lot);
            open_card(lot);
            ui.press(SDLK_RETURN);
            CHECK(ui.top() != "Town");
            CHECK(back() == "Town");
            // the bank and the mayor only ask for an amount: their card stays, with fresh numbers
            const bool asks = std::string(lot) == "bank" || std::string(lot) == "town_hall";
            CHECK(ui.map().IsCardOpen() == asks);
        }
    }
    SUBCASE("a new visit to the town starts on the map") {
        open_card("bank");
        window_manager().PopToWindow("Player's Office");
        window_manager().push("Town");
        CHECK_FALSE(ui.map().IsCardOpen());
    }
}

TEST_CASE("buying and visiting from the town map") {
    sTownUi ui;
    if (!ui.ok) return;
    ui.map().camera().ZoomAt(0.75f, 960, 560, 0);

    SUBCASE("a locked building cannot be bought, the card says why") {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        ui.town->init(false);
        ui.map().CenterOnLot(ui.lot("studio"));
        ui.click(ui.on("studio"));
        REQUIRE(ui.map().Selected() == ui.lot("studio"));
        ui.save("town_map_card_locked");
        ui.press(SDLK_RETURN);
        CHECK(g_Game->buildings().num_buildings(BuildingType::THEATRE) == 0);
        CHECK(ui.top() == "Town");
    }
    SUBCASE("the card's button buys a building at once") {
        g_Game->gold().misc_credit(20000);
        ui.town->init(false);
        ui.map().CenterOnLot(ui.lot("arena"));
        // a double click on a building for sale only opens its card
        SDL_Point arena = ui.on("arena");
        ui.click(arena);
        ui.click(arena);
        REQUIRE(ui.map().Selected() == ui.lot("arena"));
        CHECK(g_Game->buildings().num_buildings(BuildingType::ARENA) == 0);
        ui.move(ui.act(0).x + 30, ui.act(0).y + 10);
        ui.save("town_map_card_for_sale");
        int gold = g_Game->gold().ival();
        ui.click(ui.act(0));
        CHECK(g_Game->buildings().num_buildings(BuildingType::ARENA) == 1);
        CHECK(g_Game->gold().ival() == gold - 15000);
        // the card now shows it as the player's
        CHECK(ui.map().IsCardOpen());
        CHECK(ui.map().info(ui.lot("arena")).state == ETownLotState::OWNED);
        CHECK(ui.map().info(ui.lot("arena")).actions.front().label == "Manage");
        CHECK(ui.top() == "Town");
        ui.save("town_map_card_bought");
    }
    SUBCASE("the school and the workshop are bought on their lots, and managed there") {
        g_Game->gold().misc_credit(20000);
        ui.town->init(false);
        const int gold = g_Game->gold().ival();
        for (const char* lot : {"school", "workshop"}) {
            ui.map().CenterOnLot(ui.lot(lot));
            ui.click(ui.on(lot));
            REQUIRE(ui.map().Selected() == ui.lot(lot));
            ui.click(ui.act(0));
        }
        CHECK(g_Game->buildings().num_buildings(BuildingType::SCHOOL) == 1);
        CHECK(g_Game->buildings().num_buildings(BuildingType::WORKSHOP) == 1);
        CHECK(g_Game->gold().ival() == gold - 20000);
        CHECK(ui.map().info(ui.lot("school")).state == ETownLotState::OWNED);
        CHECK(ui.map().info(ui.lot("school")).title == "Courtesan School");
        CHECK(ui.map().info(ui.lot("workshop")).state == ETownLotState::OWNED);
        CHECK(ui.map().info(ui.lot("workshop")).actions.front().label == "Manage");
    }
    SUBCASE("a double click on the bank asks how much to deposit") {
        ui.map().CenterOnLot(ui.lot("bank"));
        SDL_Point bank = ui.on("bank");
        ui.click(bank);
        CHECK(ui.map().Selected() == ui.lot("bank"));
        ui.click(bank);
        CHECK(ui.asks_amount());
        CHECK(g_Game->GetBankMoney() == 0);     // nothing moves before the amount is given
    }
    SUBCASE("the card of a place opens it with Enter") {
        ui.map().CenterOnLot(ui.lot("slave_market"));
        ui.click(ui.on("slave_market"));
        REQUIRE(ui.map().Selected() == ui.lot("slave_market"));
        ui.save("town_map_card_service");
        ui.press(SDLK_RETURN);
        CHECK(ui.top() == "Slave Market");
    }
    SUBCASE("the tooltip of a building") {
        SDL_Point bank = ui.on("bank");
        const void* key = nullptr;
        sTooltipContent content;
        REQUIRE(ui.town->GetCustomTooltip(bank.x, bank.y, key, content));
        CHECK(content.title == "Moneylender");
        CHECK(content.body.find("double-click to deposit") != std::string::npos);
        CHECK(key != nullptr);
    }
}

TEST_CASE("stage 3 of the buildings: a card says what a building gives the others, and fits on the screen") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sTownUi ui(size.first, size.second);
        if (!ui.ok) return;
        const std::string suffix = "_" + std::to_string(size.first);
        g_Game->gold().misc_credit(500000);
        ui.town->init(false);
        ui.map().camera().ZoomAt(0.75f, size.first / 2, size.second / 2, 0);
        const SDL_Rect vp = ui.map().camera().viewport();
        auto open = [&](const char* lot) -> const sTownLotInfo& {
            ui.map().CenterOnLot(ui.lot(lot));
            ui.map().Select(ui.lot(lot));
            const SDL_Rect card = ui.card();
            CAPTURE(lot);
            CAPTURE(size.first);
            CHECK(card.w > 0);
            CHECK(card.y >= vp.y);
            CHECK(card.y + card.h <= vp.y + vp.h);
            return ui.map().info(ui.lot(lot));
        };
        auto fact = [](const sTownLotInfo& info, const std::string& label) -> std::string {
            for (const auto& f : info.facts) if (f.label == label) return f.value;
            return "";
        };

        struct sLot { const char* Name; BuildingType Type; const char* Earns; };
        const sLot lots[] = {{"centre", BuildingType::CASINO, "900 to 2,300"}, {"farm", BuildingType::FARM, "1,300 to 3,200"},
                             {"arena", BuildingType::ARENA, "2,200 to 6,400"}, {"studio", BuildingType::THEATRE, "200 to 900"},
                             {"clinic", BuildingType::CLINIC, ""}, {"school", BuildingType::SCHOOL, ""},
                             {"workshop", BuildingType::WORKSHOP, "2,200 to 4,400"}};
        for (const auto& lot : lots) {
            const auto& info = open(lot.Name);
            REQUIRE(info.state == ETownLotState::FOR_SALE);
            REQUIRE(info.notes.size() == 2);
            CHECK(info.notes[0].text == links::outline(lot.Type).Gives);
            CHECK(info.notes[1].text == links::outline(lot.Type).Needs);
            CHECK(fact(info, "8 girls earn a week") == lot.Earns);
            CHECK(fact(info, "A week").empty() == (lot.Earns[0] != 0));
            // the district is nothing to weigh for these three
            CHECK((fact(info, "Guests") == "From all the town") == links::town_guests(lot.Type));
            ui.save("card_sale_" + std::string(lot.Name) + suffix);
        }

        // owned, after a busy week, with everything that can be wrong
        for (const auto& lot : lots) {
            auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The House of Many Names", lot.Type});
            building.set_lot(lot.Name);
            building.m_Filthiness = 90;
            building.m_Finance.building_upkeep(100);
            for (int i = 0; i < 3; ++i) {
                auto girl = std::make_shared<sGirl>(false);
                girl->SetName("Mira", "", "Hale");
                girl->set_stat(STAT_HEALTH, 100);
                building.add_girl(girl);
                const JOBS job = lot.Type == BuildingType::ARENA ? JOB_CITYGUARD : lot.Type == BuildingType::SCHOOL ? JOB_COURSE_STAGE
                               : lot.Type == BuildingType::CLINIC ? JOB_NURSE : JOB_RESTING;
                girl->m_DayJob = girl->m_NightJob = job;
            }
            building.m_Given.Guests = 4;
            building.m_Given.Girls = 9;
            building.m_Given.Tiredness = 130;
            building.m_Given.Cured = 1;
            building.m_FoodEaten = 1600;
            building.m_Produce[produce::BEASTS] = 2;
            building.m_OutfitsMade[outfits::COSTUME] = 3;
            building.m_OutfitsMade[outfits::ARMOR] = 1;
            // and what the casino, the clinic and the arena have with each other
            if (lot.Type == BuildingType::ARENA) {
                building.m_Given.Bettors = 1300;
                building.m_Given.Men = 3;
            }
            if (lot.Type == BuildingType::ARENA || lot.Type == BuildingType::CASINO) building.m_Given.Fans = 18;
            if (auto* book = bets::of(building)) {
                book->Stakes = 5400;
                book->Paid = 5010;
                book->Fights = 62;
            }
            if (auto* ward = patients::of(building)) {
                ward->LastOwn = 1;
                ward->Strangers = {"Freya of the gold league", "Runa of the silver league"};
                ward->Fees = 400;
            }
            if (auto* grant = scholarship::of(building)) {
                grant->Pupil = {"Wilhelmina Ashcombe-Montclair", 0, 21, 55};
                grant->WeeksLeft = 11;
            }
            if (auto* theatre = dynamic_cast<sTheatre*>(&building)) {
                // a play about one of the women of the arena
                const auto& all = g_Game->buildings().buildings();
                const auto arena = std::find_if(all.begin(), all.end(), [](const auto& other) { return other->type() == BuildingType::ARENA; });
                REQUIRE(arena != all.end());
                REQUIRE(theatre->choose_offer(0));
                theatre->next()->About = "Mira Hale";
                theatre->next()->AboutGirl = (*arena)->girls().get_first_girl([](const sGirl&) { return true; })->GetID();
                theatre->premiere();
                theatre->current()->Costumes = theatre->current()->Roles;       // the workshop has nothing to do for it
            }
        }
        ui.town->init(false);
        const std::map<std::string, std::string> gave{
                {"centre", "Last week 4 rich guests went on from its tables to your brothels. 18 admirers of your "
                           "fighters came to play last week. Last week the town put 5400 gold on 62 "
                           "fights of the arena, and 390 gold stayed in its book."},
                {"farm", "It fed 20 girls last week and saved you 200 gold. It bred 2 beasts."},
                {"arena", "3 girls on patrol with the city guard: +3 points a week with the captain. 18 admirers come "
                          "to your other buildings this week, and 3 poor men joined your gangs. The play about Mira Hale draws 10 % "
                          "more people to her fights. Bettors of your casino paid it 1,300 gold more last week."},
                {"clinic", "Last week it cared for 9 of your girls and saved them 6 shifts of rest. It cured 1 disease. "
                           "Last week it took in 1 wounded fighter of yours and 2 of others, for 400 gold."},
                {"school", "3 girls in its courses. Wilhelmina Ashcombe-Montclair learns on your scholarship and fights in your arena in 11 weeks."},
                {"workshop", "It made 3 costumes, 1 suit of armor for your other buildings last week."},
                {"studio", links::outline(BuildingType::THEATRE).Gives}};
        for (const auto& lot : lots) {
            const auto& info = open(lot.Name);
            REQUIRE(info.state == ETownLotState::OWNED);
            REQUIRE(info.notes.size() == 1);
            CHECK(info.notes[0].text == gave.at(lot.Name));
            ui.save("card_own_" + std::string(lot.Name) + suffix);
        }
        ui.brothel->m_Given.Guests = 4;
        ui.brothel->m_Given.Fans = 5;
        ui.brothel->add_girl(std::make_shared<sGirl>(false));
        ui.town->init(false);
        CHECK(open("golden_rose").notes.at(0).text == "Your casino sent it 4 rich guests last week. 5 rich admirers of your fighters came last week.");
        ui.save("card_own_brothel" + suffix);
    }
}

TEST_CASE("stage 3 of the buildings: the shop sells beasts on its card") {
    sTownUi ui;
    if (!ui.ok) return;
    g_Game->gold().misc_debit(g_Game->gold().ival());
    g_Game->gold().misc_credit(10 * cShop::BEAST_PRICE);
    ui.town->init(false);
    ui.map().CenterOnLot(ui.lot("shop"));
    ui.map().Select(ui.lot("shop"));
    auto info = [&]() -> const sTownLotInfo& { return ui.map().info(ui.lot("shop")); };
    REQUIRE(info().actions.size() == 3);
    ui.save("card_shop");
    const int gold = g_Game->gold().ival();
    const int beasts = g_Game->storage().beasts();

    ui.press(SDLK_2);
    CHECK(g_Game->storage().beasts() == beasts + 1);
    CHECK(g_Game->gold().ival() == gold - cShop::BEAST_PRICE);
    CHECK(info().actions[2].label == "Buy 4 for 480");
    ui.press(SDLK_3);
    CHECK(g_Game->storage().beasts() == beasts + cShop::BEASTS_PER_WEEK);
    CHECK(g_Game->gold().ival() == gold - cShop::BEASTS_PER_WEEK * cShop::BEAST_PRICE);
    // no more this week
    CHECK(info().actions.size() == 1);
    ui.press(SDLK_2);
    CHECK(g_Game->storage().beasts() == beasts + cShop::BEASTS_PER_WEEK);
    CHECK(ui.map().IsCardOpen());
    ui.save("card_shop_sold_out");
    g_Game->shop().RestockShop();
    CHECK(g_Game->shop().beasts() == cShop::BEASTS_PER_WEEK);
}

TEST_CASE("stage 3a: rivals run brothels on the brothel street") {
    sTownUi ui;
    if (!ui.ok) return;
    ui.map().camera().ZoomAt(0.75f, 960, 560, 0);
    cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_3", 20000, 3, 15, 5);
    ui.town->init(false);
    auto info = [&](const char* name) -> const sTownLotInfo& { return ui.map().info(ui.lot(name)); };
    auto open = [&](const char* lot) {
        ui.map().CenterOnLot(ui.lot(lot));
        ui.click(ui.on(lot));
        REQUIRE(ui.map().Selected() == ui.lot(lot));
    };

    // the rival's brothel stands on its lot, under its own name; the empty lots stay empty
    CHECK(info("brothel_3").state == ETownLotState::RIVAL);
    CHECK(info("brothel_3").title == rival.m_BrothelName);
    CHECK(info("brothel_3").type == "Townhouse");
    CHECK(info("brothel_3").status == "Rival: " + rival.m_Name);
    CHECK(info("brothel_2").state == ETownLotState::HIDDEN);
    ui.save("town_map_rival");

    SUBCASE("the card says what the rival has and offers a war or a gift") {
        open("brothel_3");
        const auto& card = info("brothel_3");
        REQUIRE(card.actions.size() == 3);
        CHECK(card.actions[0].label == "Declare war");
        CHECK(card.actions[1].label == "Send a gift (500 gold)");
        // stage 5b: and a look at its girls
        CHECK(card.actions[2].label == "Its girls");
        auto fact = [&](const std::string& label) {
            for (const auto& f : card.facts) if (f.label == label) return f.value;
            return std::string("<none>");
        };
        CHECK(fact("Owner") == rival.m_Name);
        CHECK(fact("Rooms") == std::to_string(town_lots::brothel_lot("brothel_3").Rooms));
        CHECK(fact("Gangs") == "3");
        CHECK(fact("Price") == "<none>");
        // stage 3c: its character and what it thinks of the player
        CHECK(fact("Character") == diplomacy::name(rival.m_Character));
        CHECK(fact("Attitude") == "Neutral 0");
        // stage 5a: and what it does this week
        CHECK(fact("Stance") == "Expansion");
        // stage 5b: how many girls it has, exactly, and the three that earn it the most
        CHECK(fact("Girls") == std::to_string(rival.num_girls()));
        CHECK(card.list_title == "Its best girls");
        const auto best = rival_girls::best(rival.m_Girls, rival.m_Class, 3);
        REQUIRE(card.list.size() == 3);
        REQUIRE(best.size() == 3);
        for (int i = 0; i < 3; ++i) {
            CHECK(card.list[i].label == best[i]->FullName());
            const std::string earns = std::to_string(rival_girls::weekly_income(*best[i], rival.m_Class)) + " a week";
            CHECK(card.list[i].value.find(best[i]->is_slave() ? "slave" : "free") != std::string::npos);
            CHECK(card.list[i].value.size() > earns.size());
            CHECK(card.list[i].value.compare(card.list[i].value.size() - earns.size(), earns.size(), earns) == 0);
        }
        CHECK(rival_girls::weekly_income(*best[0], rival.m_Class) >=
              rival_girls::weekly_income(*best[2], rival.m_Class));
        ui.move(ui.act(0).x + 30, ui.act(0).y + 10);
        ui.save("town_map_card_rival");
    }
    SUBCASE("stage 5b: Its girls opens a list of all of them, with the sheet of each, and Back goes back") {
        open("brothel_3");
        ui.click(ui.act(2));
        REQUIRE(ui.top() == "Rival Girls");
        cScreenRivalGirls& screen = *ui.rival_girls_screen;
        test_game::cPageProbe page(screen.page());
        for (int i = 0; i < rival.num_girls(); ++i) CHECK(page.shown("#row-" + std::to_string(i)));
        // the first one is chosen, and her sheet shows
        CHECK(screen.girl() == rival.m_Girls.get_girl(0));
        CHECK(page.shown("#part-0"));
        page.click("#row-2");
        CHECK(screen.girl() == rival.m_Girls.get_girl(2));
        ui.save("rival_girls_screen");
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Town");
    }
    SUBCASE("stage 5b: a rival without girls has no list and no button for them") {
        g_Game->rivals().lose_girls(rival, rival.num_girls());
        REQUIRE(rival.num_girls() == 0);
        ui.town->init(false);
        open("brothel_3");
        const auto& card = info("brothel_3");
        CHECK(card.list_title.empty());
        CHECK(card.list.empty());
        REQUIRE(card.actions.size() == 2);
        CHECK(card.actions[1].label == "Send a gift (500 gold)");
    }
    SUBCASE("stage 5a: a rival out for revenge says so on its card") {
        rival.m_Character = diplomacy::ECharacter::VENGEFUL;
        g_Game->rivals().player_sabotaged(rival, true);
        rival.m_Stance = cRivalManager::choose_stance(rival, (int)g_Game->get_weeks_played());
        REQUIRE(rival.m_Stance == diplomacy::EStance::REVENGE);
        ui.town->init(false);
        open("brothel_3");
        const auto& card = info("brothel_3");
        auto fact = [&](const std::string& label) {
            for (const auto& f : card.facts) if (f.label == label) return f.value;
            return std::string("<none>");
        };
        CHECK(fact("Stance") == "Revenge");
        CHECK(card.description.find("Wants revenge for your sabotage in the Harbour: a gang comes for you each week "
                                    "until you leave " + rival.m_Name + " alone for 8 weeks.") == 0);
        ui.save("town_map_card_rival_revenge");
    }
    SUBCASE("stage 6c: at war the card says how many of its gangs guard the house") {
        rival.m_NumGangs = 5;
        g_Game->rivals().declare_war(rival);
        ui.town->init(false);
        open("brothel_3");
        const auto& card = info("brothel_3");
        auto fact = [&](const std::string& label) {
            for (const auto& f : card.facts) if (f.label == label) return f.value;
            return std::string("<none>");
        };
        CHECK(fact("Gangs") == "5 \u00B7 3 guard the house");
        CHECK(card.description.find("storms the house once only its garrison is left") != std::string::npos);
    }
    SUBCASE("1 declares the war, Enter alone does not, and a truce for a ransom ends it") {
        open("brothel_3");
        CHECK(info("brothel_3").actions[0].key == "1");
        ui.press(SDLK_RETURN);
        CHECK_FALSE(rival.at_war());
        ui.press(SDLK_1);
        CHECK(rival.at_war());
        CHECK(g_Game->rivals().enemy() == &rival);
        CHECK(info("brothel_3").status == "At war with you: " + rival.m_Name);
        REQUIRE(info("brothel_3").actions.size() == 2);
        CHECK(info("brothel_3").actions[1].label == "Its girls");
        const int ransom = g_Game->rivals().ransom(rival);
        CHECK(info("brothel_3").actions[0].label.find("Offer a truce for ") == 0);
        CHECK(ui.top() == "Town");
        ui.save("town_map_card_rival_war");
        g_Game->gold().misc_credit((double)ransom);
        const int gold = g_Game->gold().ival();
        ui.press(SDLK_RETURN);
        CHECK_FALSE(rival.at_war());
        CHECK(rival.m_Relation == ERivalRelation::TRUCE);
        CHECK(g_Game->rivals().enemy() == nullptr);
        CHECK(g_Game->gold().ival() == gold - ransom);
        CHECK(info("brothel_3").status == "Truce: " + rival.m_Name);
        REQUIRE(info("brothel_3").actions.size() == 2);
        CHECK(info("brothel_3").actions[0].label == "Break the truce");
        ui.save("town_map_card_rival_truce");
    }
    SUBCASE("at war with another rival, a favourable one joins the player for a war chest") {
        cRival& foe = g_Game->rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 20000, 4, 10, 5);
        g_Game->rivals().declare_war(foe);
        ui.town->init(false);
        open("brothel_3");
        REQUIRE(info("brothel_3").actions.size() == 3);
        const int chest = g_Game->rivals().war_chest(rival);
        CHECK(info("brothel_3").actions[0].label == "Ask for help (" + std::to_string(chest) + " gold)");
        CHECK_FALSE(info("brothel_3").actions[0].enabled);
        CHECK(info("brothel_3").requirement.find("only when Favourable") != std::string::npos);
        CHECK(info("brothel_3").actions[1].label == "Send a gift (500 gold)");

        rival.m_Attitude.change(diplomacy::ALLIANCE_FROM, "your gifts");
        g_Game->gold().misc_credit((double)chest);
        ui.town->init(false);
        open("brothel_3");
        CHECK(info("brothel_3").actions[0].enabled);
        ui.move(ui.act(0).x + 30, ui.act(0).y + 10);
        ui.save("town_map_card_rival_alliance");
        ui.press(SDLK_RETURN);
        CHECK(rival.m_Relation == ERivalRelation::ALLIED);
        CHECK(rival.m_AllyAgainst == foe.m_Name);
        CHECK(info("brothel_3").status == "Your ally: " + rival.m_Name);
        REQUIRE(info("brothel_3").actions.size() == 2);
        CHECK(info("brothel_3").actions[0].label == "Send a gift (500 gold)");
        ui.save("town_map_card_rival_ally");
    }
    SUBCASE("a rival in trouble sells the brothel, and the card's button buys it") {
        rival.m_InTrouble = true;
        const long price = takeover::buyout_price(rival);
        g_Game->gold().misc_debit(g_Game->gold().ival());
        ui.town->init(false);
        CHECK(info("brothel_3").state == ETownLotState::LOCKED);
        std::string digits = std::to_string(price);
        for (int i = (int)digits.size() - 3; i > 0; i -= 3) digits.insert((std::size_t)i, ",");
        CHECK(info("brothel_3").price == digits);
        CHECK(info("brothel_3").lock_text == "Needs " + digits + " more gold");
        open("brothel_3");
        ui.press(SDLK_RETURN);
        CHECK(g_Game->rivals().rival_on("brothel_3") == &rival);

        g_Game->gold().misc_credit((double)price);
        ui.town->init(false);
        CHECK(info("brothel_3").state == ETownLotState::FOR_SALE);
        open("brothel_3");
        REQUIRE(info("brothel_3").actions.size() == 4);
        CHECK(info("brothel_3").actions[1].label == "Take as tributary");
        CHECK(info("brothel_3").actions[2].label == "Declare war");
        CHECK(info("brothel_3").actions[3].label == "Its girls");
        ui.move(ui.act(0).x + 30, ui.act(0).y + 10);
        ui.save("town_map_card_rival_for_sale");
        const std::string name = rival.m_BrothelName;
        const int staying = takeover::girls_bought(rival);
        REQUIRE(staying > 0);
        ui.click(ui.act(0));
        CHECK(g_Game->rivals().rival_on("brothel_3") == nullptr);
        CHECK(g_Game->gold().ival() == 0);
        cBuilding* bought = g_Game->buildings().building_on("brothel_3");
        REQUIRE(bought);
        CHECK(bought->name() == name);
        CHECK(bought->brothel_class() == establishment::EClass::TOWNHOUSE);
        CHECK(bought->num_girls() == staying);
        CHECK(info("brothel_3").state == ETownLotState::OWNED);
        CHECK(info("brothel_3").actions.front().label == "Manage");
        CHECK(ui.top() == "Town");
    }
}

TEST_CASE("a brothel looks like its class") {
    sTownUi ui;
    if (!ui.ok) return;
    const int index = ui.lot("golden_rose");
    REQUIRE(index >= 0);
    const sTownLot& lot = ui.map().layout().lots[index];
    REQUIRE(lot.looks.size() == establishment::NUM_CLASSES);
    ui.map().camera().ZoomAt(1.f, 960, 560, 0);
    ui.map().CenterOnLot(index);
    for (int c = 0; c < establishment::NUM_CLASSES; ++c) {
        CAPTURE(c);
        ui.brothel->set_brothel_class((establishment::EClass)c);
        ui.town->init(false);
        CHECK(ui.map().info(index).look == c);
        CHECK(lot.height == doctest::Approx(lot.looks[c].height));
        CHECK(lot.anchor_x == doctest::Approx(lot.looks[c].anchor_x));
        // the building is drawn, and a click on it still hits it
        CHECK(ui.map().LotScreenRect(index).w > 100);
        SDL_Point at = ui.on("golden_rose");
        CHECK(ui.map().LotAt(at.x, at.y) == index);
        ui.save("town_map_class_" + std::to_string(c));
    }
    // back to a lower class, e.g. after an older save is loaded
    ui.brothel->set_brothel_class(establishment::EClass::DIVE);
    ui.town->init(false);
    CHECK(lot.height == doctest::Approx(lot.looks[0].height));
    // a lot that no one holds shows nothing, whatever its look
    CHECK(ui.map().info(ui.lot("brothel_2")).state == ETownLotState::HIDDEN);
    CHECK(ui.map().LotScreenRect(ui.lot("brothel_2")).w == 0);
}

TEST_CASE("moving around the town map") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownCamera& camera = ui.map().camera();
    camera.ZoomAt(0.75f, 960, 560, 0);
    ui.map().CenterOnLot(ui.lot("bank"));

    SUBCASE("dragging moves the map and opens no card") {
        float left = camera.left();
        float top = camera.top();
        ui.down(900, 600);
        ui.move(910, 605);
        ui.move(1100, 700);
        ui.up(1100, 700);
        CHECK(camera.left() == doctest::Approx(left - 200 / 0.75f));
        CHECK(camera.top() == doctest::Approx(top - 100 / 0.75f));
        CHECK_FALSE(ui.map().IsCardOpen());
        CHECK_FALSE(ui.map().IsDragging());
    }
    SUBCASE("a small wobble is still a click") {
        SDL_Point bank = ui.on("bank");
        ui.down(bank.x, bank.y);
        ui.up(bank.x + 3, bank.y + 2);
        CHECK(ui.map().Selected() == ui.lot("bank"));
    }
    SUBCASE("the wheel zooms where the mouse is") {
        SDL_FPoint before = camera.ToMap(600, 400);
        window_manager().OnMouseWheel(600, 400, false);
        ui.finish_zoom();
        CHECK(camera.zoom() == doctest::Approx(0.9375f));
        SDL_FPoint after = camera.ToMap(600, 400);
        CHECK(after.x == doctest::Approx(before.x).epsilon(0.001));
        window_manager().OnMouseWheel(600, 400, true);
        window_manager().OnMouseWheel(600, 400, true);
        ui.finish_zoom();
        CHECK(camera.zoom() == doctest::Approx(0.6f));
    }
    SUBCASE("the zoom buttons and keys") {
        ui.press(SDLK_EQUALS);
        ui.finish_zoom();
        CHECK(camera.zoom() == doctest::Approx(0.9375f));
        ui.press(SDLK_MINUS);
        ui.press(SDLK_MINUS);
        ui.finish_zoom();
        CHECK(camera.zoom() == doctest::Approx(0.6f));
        // N still ends the week from the HUD: the map does not use it
        CHECK_FALSE(ui.map().Key(sKeyPress{SDL_SCANCODE_N, SDLK_N, SDL_KMOD_NONE}, 0));
    }
    SUBCASE("held arrow keys pan") {
        float left = camera.left();
        float top = camera.top();
        ui.map().PanHeld(1, 0, 0.05f, false);
        CHECK(camera.left() == doctest::Approx(left + 900 * 0.05f / 0.75f));
        // Shift: twice as fast
        ui.map().PanHeld(0, -1, 0.05f, true);
        CHECK(camera.top() == doctest::Approx(top - 2 * 900 * 0.05f / 0.75f));
    }
    SUBCASE("zoomed out, the buildings get medallions") {
        camera.ZoomAt(0.1f, 960, 560, 0);
        CHECK(camera.zoom() < cTownMap::MEDALLION_ZOOM);
        ui.save("town_map_medallions");
    }
    SUBCASE("Home shows the active building") {
        camera.CenterOn(500, 2500);
        ui.press(SDLK_HOME);
        const sTownLot& rose = ui.map().layout().lots[ui.lot("golden_rose")];
        SDL_FPoint p = camera.ToScreen(rose.x, rose.y - rose.height / 2);
        CHECK(std::abs(p.x - 960) < 2);
    }
}

TEST_CASE("the names of the buildings can be hidden") {
    // the choice goes to the config file, so the test has one of its own
    const std::string path = "townmaptest_config.xml";
    std::remove(path.c_str());
    cConfig before = std::move(cfg);
    cfg = cConfig::load(path);
    for (auto [w, h] : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1366, 768}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(w);
        sTownUi ui(w, h);
        if (!ui.ok) break;
        cTownMap& map = ui.map();
        const std::string size = "_" + std::to_string(w);
        ui.draw();
        CHECK(map.ShowNames());
        // the bar fits between the buttons beside it, with the checkbox in it
        const SDL_Rect bar = ui.page().area("#legend");
        const SDL_Rect box = ui.page().area("#names");
        CHECK(bar.x > 0);
        CHECK(bar.x + bar.w < w);
        REQUIRE(box.w > 0);
        CHECK(box.x >= bar.x);
        CHECK(box.x + box.w <= bar.x + bar.w);
        ui.save("town_names_on" + size);

        map.Select(ui.lot("bank"));
        ui.click(box);
        CHECK_FALSE(map.ShowNames());
        // it is saved at once, and is no click on the ground: the card stays
        CHECK_FALSE(cConfig::load(path).town_names());
        CHECK(map.Selected() == ui.lot("bank"));
        map.CloseCard();
        ui.save("town_names_off" + size);
        // the building and its icon are still there
        ui.draw();
        SDL_Point bank = ui.on("bank");
        CHECK(map.LotAt(bank.x, bank.y) == ui.lot("bank"));
        map.camera().ZoomAt(0.75f, w / 2.f, h / 2.f, 0);
        map.CenterOnLot(ui.lot("bank"));
        ui.save("town_names_off_near" + size);

        const void* key = nullptr;
        sTooltipContent content;
        const SDL_Rect r = ui.page().area("#names");
        REQUIRE(ui.town->GetCustomTooltip(r.x + r.w / 2, r.y + r.h / 2, key, content));
        CHECK(content.title == "Building names");

        // a press that leaves the checkbox changes nothing
        ui.down(r.x + r.w / 2, r.y + r.h / 2);
        ui.up(r.x + r.w / 2, r.y - 100);
        CHECK_FALSE(map.ShowNames());
        ui.click(r);
        CHECK(map.ShowNames());
        CHECK(cConfig::load(path).town_names());
    }
    cfg = std::move(before);
    std::remove(path.c_str());
}

TEST_CASE("overlays show the numbers of your buildings") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    ui.brothel->m_Filthiness = 64;
    ui.brothel->m_SecurityLevel = 3;
    ui.brothel->m_Finance.brothel_work(1250);
    ui.house->m_Finance.building_upkeep(300);
    ui.town->init(false);
    window_manager().Draw();

    const sTownLotStats& rose = map.info(ui.lot("golden_rose")).stats;
    CHECK(rose.known);
    CHECK(rose.profit == 1250);
    CHECK(rose.filth == 64);
    CHECK(rose.filth_high);
    CHECK(rose.security == 3);
    CHECK(rose.rooms == 20);
    CHECK(map.info(ui.lot("player_house")).stats.profit == -300);
    // only your own buildings have numbers
    CHECK_FALSE(map.info(ui.lot("bank")).stats.known);
    CHECK_FALSE(map.info(ui.lot("brothel_2")).stats.known);

    CHECK(map.Overlay() == ETownOverlay::NAMES);
    REQUIRE(ui.page().area("#overlays .tabs").w > 0);
    // the bar is at the top of the map, below the HUD
    CHECK(ui.page().area("#overlays .tabs").y >= map.camera().viewport().y);

    SUBCASE("V goes through them, Shift+V back to the names") {
        ui.press(SDLK_V);
        CHECK(map.Overlay() == ETownOverlay::PROFIT);
        ui.press(SDLK_V);
        CHECK(map.Overlay() == ETownOverlay::FILTH);
        ui.press(SDLK_V);
        ui.press(SDLK_V);
        CHECK(map.Overlay() == ETownOverlay::GIRLS);
        ui.press(SDLK_V);
        CHECK(map.Overlay() == ETownOverlay::DISTRICTS);
        ui.press(SDLK_V);
        CHECK(map.Overlay() == ETownOverlay::NAMES);
        ui.press(SDLK_V);
        ui.press(SDLK_V, SDL_KMOD_LSHIFT);
        CHECK(map.Overlay() == ETownOverlay::NAMES);
    }
    SUBCASE("a click on the bar chooses one and opens no card") {
        map.Select(ui.lot("bank"));
        ui.click(ui.page().area("#overlay-3"));
        CHECK(map.Overlay() == ETownOverlay::SECURITY);
        // the card stays: the bar is not the ground
        CHECK(map.Selected() == ui.lot("bank"));
        ui.click(ui.page().area("#overlay-0"));
        CHECK(map.Overlay() == ETownOverlay::NAMES);
    }
    SUBCASE("the bar explains each choice") {
        SDL_Rect r = ui.page().area("#overlay-2");
        const void* key = nullptr;
        sTooltipContent content;
        REQUIRE(ui.town->GetCustomTooltip(r.x + r.w / 2, r.y + r.h / 2, key, content));
        CHECK(content.title == "Filth");
        CHECK(content.body.find("Shift+V") != std::string::npos);
    }
    SUBCASE("the numbers under the names") {
        map.camera().ZoomAt(0.75f, 960, 560, 0);
        map.CenterOnLot(ui.lot("golden_rose"));
        map.SetOverlay(ETownOverlay::PROFIT);
        window_manager().Draw();
        // the building can still be clicked
        SDL_Point on = ui.on("golden_rose");
        CHECK(map.LotAt(on.x, on.y) == ui.lot("golden_rose"));
        ui.save("town_overlay_profit");
        map.SetOverlay(ETownOverlay::GIRLS);
        ui.save("town_overlay_girls");
        map.SetOverlay(ETownOverlay::FILTH);
        map.camera().ZoomAt(0.1f, 960, 560, 0);
        ui.save("town_overlay_filth_medallions");
    }
}

TEST_CASE("Tab goes through your buildings") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    map.camera().ZoomAt(0.75f, 960, 560, 0);
    map.camera().CenterOn(500, 2500);
    const int rose = ui.lot("golden_rose");
    const int house = ui.lot("player_house");

    // the first Tab shows the active building with its card
    ui.press(SDLK_TAB);
    CHECK(map.Selected() == rose);
    const sTownLot& l = map.layout().lots[rose];
    SDL_FPoint p = map.camera().ToScreen(l.x, l.y - l.height / 2);
    CHECK(std::abs(p.x - 960) < 2);
    // then the next one, the house last, and round again
    ui.press(SDLK_TAB);
    CHECK(map.Selected() == house);
    ui.press(SDLK_TAB);
    CHECK(map.Selected() == rose);
    ui.press(SDLK_TAB, SDL_KMOD_LSHIFT);
    CHECK(map.Selected() == house);
    // the card's keys work on the building that Tab chose
    CHECK(map.info(house).actions.front().label == "Manage");
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(map.IsCardOpen());
    CHECK(ui.top() == "Town");
}

namespace {
    std::string fact(const sTownLotInfo& info, const std::string& label) {
        for (const auto& f : info.facts) {
            if (f.label == label) return f.value;
        }
        return "<none>";
    }
    bool enabled(const sTownLotInfo& info, const std::string& label) {
        for (const auto& a : info.actions) {
            if (a.label == label) return a.enabled;
        }
        FAIL("no action " << label);
        return false;
    }
}

TEST_CASE("the moneylender is a card on the map: savings and loans without leaving it") {
    sTownUi ui;
    if (!ui.ok) return;
    g_Game->gold().misc_debit(g_Game->gold().ival());
    g_Game->gold().misc_credit(5000);
    ui.town->open_place("bank");
    REQUIRE(ui.map().Selected() == ui.lot("bank"));
    REQUIRE(ui.top() == "Town");
    const sTownLotInfo* info = &ui.map().info(ui.lot("bank"));
    CHECK(info->title == "Moneylender");
    CHECK(fact(*info, "Savings") == "0 gold");
    CHECK(fact(*info, "On hand") == "5,000 gold");
    CHECK(fact(*info, "You may borrow") == "2,000 gold");
    CHECK(enabled(*info, "Deposit\u2026"));
    CHECK_FALSE(enabled(*info, "Withdraw\u2026"));
    CHECK(enabled(*info, "Borrow\u2026"));
    CHECK_FALSE(enabled(*info, "Repay\u2026"));
    CHECK_FALSE(enabled(*info, "Give slaves\u2026"));
    CHECK_FALSE(enabled(*info, "Give a building\u2026"));

    // Enter: deposit, the amount starts at all of it
    ui.press(SDLK_RETURN);
    REQUIRE(ui.asks_amount());
    ui.give_amount(5000);
    CHECK(g_Game->GetBankMoney() == 5000);
    CHECK(g_Game->gold().ival() == 0);
    info = &ui.map().info(ui.lot("bank"));
    CHECK(fact(*info, "Savings") == "5,000 gold");
    CHECK(fact(*info, "Interest") == "+75 a week");
    CHECK(info->status == "5,000 gold saved");
    CHECK(ui.map().IsCardOpen());
    // the buttons fit: as many in a row under the first one as there is room for
    for (int i = 1; i < (int)info->actions.size(); ++i) {
        SDL_Rect b = ui.act(i);
        CHECK(b.w > 0);
        CHECK(b.x + b.w <= ui.card().x + ui.card().w);
    }
    CHECK(ui.act(1).y == ui.act(2).y);
    CHECK(ui.act(5).y > ui.act(1).y);
    ui.save("town_bank_card");

    // 2: withdraw an amount
    ui.press(SDLK_2);
    REQUIRE(ui.asks_amount());
    ui.give_amount(1200);
    CHECK(ui.top() == "Town");
    CHECK(g_Game->GetBankMoney() == 3800);
    CHECK(g_Game->gold().ival() == 1200);
    CHECK(fact(ui.map().info(ui.lot("bank")), "On hand") == "1,200 gold");
    // more than there is: nothing moves
    ui.press(SDLK_2);
    REQUIRE(ui.asks_amount());
    ui.give_amount(999999);
    CHECK(g_Game->GetBankMoney() == 3800);

    // 3: borrow; more than the limit lends nothing
    ui.press(SDLK_3);
    REQUIRE(ui.asks_amount());
    ui.give_amount(2001);
    CHECK_FALSE(g_Game->moneylender().owes());
    ui.press(SDLK_3);
    REQUIRE(ui.asks_amount());
    ui.give_amount(2000);
    CHECK(g_Game->moneylender().Debt == 2000);
    CHECK(g_Game->gold().ival() == 3200);
    info = &ui.map().info(ui.lot("bank"));
    CHECK(fact(*info, "You owe") == "2,000 / 10,000");
    CHECK(fact(*info, "Interest due") == "80 this week");
    CHECK(fact(*info, "Moneylender") == "He is content");
    CHECK(info->status == "You owe 2,000 gold");
    CHECK_FALSE(enabled(*info, "Borrow\u2026"));
    CHECK(enabled(*info, "Repay\u2026"));

    // 4: repay all of it, early repayment costs nothing
    ui.press(SDLK_4);
    REQUIRE(ui.asks_amount());
    ui.give_amount(2000);
    CHECK_FALSE(g_Game->moneylender().owes());
    CHECK(g_Game->gold().ival() == 1200);
}

TEST_CASE("stage 4 of the buildings: the recruiter is sent from the city gate, and the house tells of its feasts") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sTownUi ui(size.first, size.second);
        if (!ui.ok) return;
        const std::string suffix = "_" + std::to_string(size.first);
        CAPTURE(size.first);
        const SDL_Rect vp = ui.map().camera().viewport();
        auto on_screen = [&]() {
            const SDL_Rect card = ui.card();
            CHECK(card.y >= vp.y);
            CHECK(card.y + card.h <= vp.y + vp.h);
            const auto& info = ui.map().info(ui.map().Selected());
            for (int i = 0; i < (int)info.actions.size(); ++i) CHECK(ui.act(i).w > 0);
        };
        ui.town->open_place("city_gate");
        REQUIRE(ui.map().Selected() == ui.lot("city_gate"));
        CHECK(fact(ui.map().info(ui.lot("city_gate")), "Recruiter") == "None");
        CHECK_FALSE(enabled(ui.map().info(ui.lot("city_gate")), "Send a recruiter\u2026"));

        auto girl = [&](cBuilding& building, const char* name, int charisma, JOBS job) {
            auto made = std::make_shared<sGirl>(false);
            made->SetName(name, "", "Hale");
            made->set_stat(STAT_HEALTH, 100);
            made->set_stat(STAT_CHARISMA, charisma);
            made->set_stat(STAT_REFINEMENT, 80);
            made->set_stat(STAT_BEAUTY, 80);
            made->set_stat(STAT_CONFIDENCE, 80);
            made->set_skill_direct(SKILL_SERVICE, 80);
            building.add_girl(made);
            made->m_DayJob = made->m_NightJob = job;
            return made;
        };
        auto mira = girl(*ui.brothel, "Mira", 40, JOB_RESTING);
        auto vera = girl(*ui.brothel, "Vera", 95, JOB_WHOREBROTHEL);
        girl(*ui.house, "Nela", 80, JOB_HOSTESS);
        girl(*ui.house, "Iris", 70, JOB_HOSTESS);
        ui.town->init(true);
        on_screen();
        ui.save("card_gate" + suffix);

        // 2: the best one is the first in the list
        ui.press(SDLK_2);
        ui.save("gate_recruiters" + suffix);
        REQUIRE(ui.top() != "Town");
        ui.press(SDLK_DOWN);        // the first Enter would only mark the first one
        ui.press(SDLK_RETURN);
        for (int frame = 0; frame < 2; ++frame) window_manager().UpdateCurrent();     // the answered question closes
        CHECK(ui.top() == "Town");
        REQUIRE(recruiting::recruiter());
        CHECK(recruiting::recruiter() == vera);
        CHECK(mira->m_DayJob == JOB_RESTING);
        const auto& info = ui.map().info(ui.lot("city_gate"));
        CHECK(fact(info, "Recruiter") == recruiting::recruiter()->FullName());
        CHECK(fact(info, "Brings you a girl").find("% a week") != std::string::npos);
        on_screen();
        ui.save("card_gate_recruiter" + suffix);
        // 3: she comes back
        ui.press(SDLK_3);
        CHECK_FALSE(recruiting::recruiter());

        // the house says when the next feast is
        auto& feasts = *feasts::of(*ui.house);
        for (int week = 0; week < 2; ++week) {
            for (bool night : {false, true}) for (int i = 0; i < 3; ++i) feasts.hostess(190, night);
            feasts.week(*ui.house);
        }
        ui.town->init(false);
        ui.town->open_place("player_house");
        REQUIRE(ui.map().Selected() == ui.lot("player_house"));
        const auto& home = ui.map().info(ui.lot("player_house"));
        CHECK(home.notes.at(0).text.find("The next feast, for the nobility, is in 2 weeks and promises to be of grade ") == 0);
        on_screen();
        ui.save("card_house" + suffix);

        // and, in a busy house with a trophy hall, of its bodyguard, the trophies and the fight for the guests
        g_Game->gold().misc_credit(200000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Pit", BuildingType::ARENA});
        for (const char* name : {"Wilhelmina", "Hippolyta"}) girl(arena, name, 60, JOB_FIGHTARENAGIRLS);
        girl(*ui.house, "Vera", 70, JOB_BODYGUARD);
        girl(*ui.house, "Ottilie", 70, JOB_HEADGIRL);
        REQUIRE(residence::rebuild(*ui.house));
        for (auto wing : residence::ALL_WINGS) REQUIRE(residence::build(*ui.house, wing));
        auto& league = g_Game->league();
        league.fighters();
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        league.save(*el);
        for (int season = 1; season <= 3; ++season) {
            auto* cup = doc.NewElement("Legend");
            cup->SetAttribute("Kind", "champion");
            cup->SetAttribute("Season", season);
            cup->SetAttribute("Name", "Wilhelmina Hale");
            cup->SetAttribute("Own", true);
            el->InsertEndChild(cup);
        }
        league.load(el);
        feasts.show(show::BEST);
        for (int week = 0; week < 2 && feasts.last_grade() < 0; ++week) {
            for (bool night : {false, true}) for (int i = 0; i < 3; ++i) feasts.hostess(190, night);
            feasts.week(*ui.house);
        }
        REQUIRE(feasts.last_show());
        ui.town->init(false);
        ui.town->open_place("player_house");
        const std::string note = ui.map().info(ui.lot("player_house")).notes.at(0).text;
        CHECK(note.find("Ottilie Hale runs your house, Vera Hale guards you. 3 trophies of the arena (+9 for a feast). Your feast last week, "
                        "of grade ") == 0);
        CHECK(note.find(" and with a show fight, won you ") != std::string::npos);
        on_screen();
        ui.save("card_house_busy" + suffix);

        // the brothel tells of the evening of the winner
        ui.brothel->m_Given.Guests = 4;
        ui.brothel->m_Given.Admirers = 16;
        ui.brothel->m_Given.Winner = "Wilhelmina Hale";
        ui.town->init(false);
        ui.map().Select(ui.lot("golden_rose"));
        CHECK(ui.map().info(ui.lot("golden_rose")).notes.at(0).text == "Your casino sent it 4 rich guests last week. 16 rich guests came last "
              "week to see Wilhelmina Hale, who won the big tournament, for 1,600 gold.");
        on_screen();
        ui.save("card_brothel_evening" + suffix);
    }
}

TEST_CASE("the mayor is a card on the map: influence, taxes and bribes") {
    sTownUi ui;
    if (!ui.ok) return;
    ui.town->open_place("town_hall");
    REQUIRE(ui.map().Selected() == ui.lot("town_hall"));
    const sTownLotInfo* info = &ui.map().info(ui.lot("town_hall"));
    CHECK(fact(*info, "Your influence") == std::to_string(g_Game->GetInfluence()) + "%");
    CHECK(fact(*info, "Bribes") == "None");
    CHECK(fact(*info, "Taxes").find("% of income") != std::string::npos);
    CHECK_FALSE(enabled(*info, "Stop bribes"));

    // Enter: set the bribes
    ui.press(SDLK_RETURN);
    REQUIRE(ui.asks_amount());
    ui.give_amount(300);
    CHECK(g_Game->GetBribeRate() == 300);
    info = &ui.map().info(ui.lot("town_hall"));
    CHECK(fact(*info, "Bribes") == "300 gold a week");
    CHECK(enabled(*info, "Stop bribes"));
    // stage 3b: a city hall on your side buries the complaints
    CHECK(fact(*info, "Suspicion falls") == "10% a week");
    g_Game->factions().change(factions::EFaction::CITY_HALL, factions::ALLY_FROM, "testing");
    ui.map().Refresh();
    ui.town->town_map().Select(ui.lot("town_hall"));
    info = &ui.map().info(ui.lot("town_hall"));
    CHECK(fact(*info, "Suspicion falls") == "17% a week");
    ui.save("town_mayor_card");

    // 2: stop them
    ui.press(SDLK_2);
    CHECK(g_Game->GetBribeRate() == 0);
    CHECK(fact(ui.map().info(ui.lot("town_hall")), "Bribes") == "None");
}

TEST_CASE("stage 3b: the prison is the guard's: its standing, the captain's bribe and the raids") {
    sTownUi ui;
    if (!ui.ok) return;
    ui.town->open_place("prison");
    REQUIRE(ui.map().Selected() == ui.lot("prison"));
    const sTownLotInfo* info = &ui.map().info(ui.lot("prison"));
    CHECK(fact(*info, "Guard") == "Neutral 0");
    CHECK(fact(*info, "Captain's bribe") == "None");
    CHECK(fact(*info, "Raids") == "None now");
    CHECK_FALSE(enabled(*info, "Stop his bribe"));

    // 2: bribe the captain
    ui.press(SDLK_2);
    REQUIRE(ui.asks_amount());
    ui.give_amount(150);
    CHECK(g_Game->factions().guard_bribe() == 150);
    CHECK(g_Game->GetBribeRate() == 0);
    info = &ui.map().info(ui.lot("prison"));
    CHECK(fact(*info, "Captain's bribe") == "150 gold a week");
    CHECK(enabled(*info, "Stop his bribe"));
    ui.town->town_map().Select(ui.lot("prison"));
    ui.save("town_prison_card");

    // 3: stop it
    ui.press(SDLK_3);
    CHECK(g_Game->factions().guard_bribe() == 0);

    // the mayor's card shows the city hall; stage 6b: the church is the temple's
    ui.town->open_place("town_hall");
    CHECK(fact(ui.map().info(ui.lot("town_hall")), "City hall") == "Neutral 0");
    CHECK(fact(ui.map().info(ui.lot("town_hall")), "Church") == "<none>");
    CHECK(fact(ui.map().info(ui.lot("temple")), "Church") == "Neutral 0");
}

TEST_CASE("F8 and F9 open the town with the card of the mayor or the bank") {
    sTownUi ui;
    if (!ui.ok) return;
    window_manager().PopToWindow("Player's Office");
    REQUIRE(ui.top() == "Player's Office");
    open_town_place("bank");
    CHECK(ui.top() == "Town");
    CHECK(ui.map().Selected() == ui.lot("bank"));
    open_town_place("town_hall");
    CHECK(ui.top() == "Town");
    CHECK(ui.map().Selected() == ui.lot("town_hall"));
    // Back goes to the office
    window_manager().Pop();
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("stage 3c: the districts on the map: their labels, their cards, and where the gangs extort") {
    sTownUi ui;
    if (!ui.ok) return;
    g_Game->gang_manager().set_businesses(districts::Counts{0, 12, 0, 0, 0});
    ui.town->init(false);
    auto info = [&](const char* name) -> const sTownLotInfo& { return ui.map().info(ui.lot(name)); };

    // a label for each district, with who holds it; the gangs start in the Market
    CHECK(info("district_upper").state == ETownLotState::SERVICE);
    CHECK(info("district_upper").title == "Upper Town");
    CHECK(info("district_upper").lock_text == "Yours 0 of 50");
    CHECK(info("district_market").lock_text == "Yours 12 of 70");
    CHECK(info("district_harbour").title == "Harbour");
    CHECK(info("district_harbour").lock_text == "Yours 0 of 40");
    CHECK(info("district_market").marked);
    CHECK(info("district_market").status == "Your gangs extort here");
    REQUIRE(info("district_market").actions.size() == 1);
    CHECK_FALSE(info("district_market").actions[0].enabled);
    CHECK_FALSE(info("district_upper").marked);
    REQUIRE(info("district_upper").actions.size() == 1);
    CHECK(info("district_upper").actions[0].label == "Extort here");
    CHECK(fact(info("district_upper"), "A business pays") == "20 gold a week");
    CHECK(fact(info("district_upper"), "The guard notices") == "Twice as much");
    CHECK(fact(info("district_lower"), "Majority") == "26 businesses");
    // stage 6b: the guests of the brothels in Upper and Lower Town
    CHECK(fact(info("district_upper"), "Brothel guests") == "More rich (+10)");
    CHECK(fact(info("district_lower"), "Brothel guests") == "More poor (+10)");
    CHECK(fact(info("district_market"), "Brothel guests") == "<none>");
    // and the cards of the buildings say their district
    CHECK(fact(info("town_hall"), "District") == "Upper Town");
    CHECK(fact(info("bank"), "District") == "Market");
    CHECK(fact(info("golden_rose"), "District") == "Rose Street");
    ui.save("town_map_districts");

    // a click on the label opens its card, and Enter sends the gangs there
    ui.click(ui.on("district_upper"));
    REQUIRE(ui.map().Selected() == ui.lot("district_upper"));
    ui.save("town_map_card_district");
    ui.press(SDLK_RETURN);
    CHECK(g_Game->gang_manager().extortion_target() == districts::EDistrict::UPPER_TOWN);
    CHECK(info("district_upper").marked);
    CHECK_FALSE(info("district_market").marked);
    CHECK(ui.top() == "Town");
    // the card of Rose Street, with the longest description; a click hits a label once the map has drawn it (and the
    // card of Upper Town may cover it)
    ui.map().CloseCard();
    ui.draw();
    ui.click(ui.on("district_rose"));
    REQUIRE(ui.map().Selected() == ui.lot("district_rose"));
    ui.save("town_map_card_rose");
}

// ---------------------------------------------------------------------------------------------------------------------
//  Stage 6b: the big map: the districts as areas, the Districts overlay, the decor and the tiles loaded on demand
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("stage 6b: a district is an area: a click in it opens its card, a click on a building still wins") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownCamera& camera = ui.map().camera();
    camera.ZoomAt(0.75f, 960, 560, 0);
    const int market = ui.lot("district_market");
    const int bank = ui.lot("bank");
    REQUIRE(market >= 0);
    ui.map().CenterOnLot(bank);
    ui.draw();
    // a point of the Market on the screen that no building and no name plate covers
    SDL_Point ground{-1, -1};
    const sTownLot& area = ui.map().layout().lots[market];
    for (int y = 140; y < 1000 && ground.x < 0; y += 23) {
        for (int x = 20; x < 1900; x += 29) {
            SDL_FPoint p = camera.ToMap((float)x, (float)y);
            if (point_in_polygon(area.polygon, p.x, p.y) && ui.map().LotAt(x, y) == market &&
                !ui.town->page().Covers(x, y)) {
                ground = SDL_Point{x, y};
                break;
            }
        }
    }
    REQUIRE(ground.x >= 0);
    ui.move(ground.x, ground.y);
    CHECK(ui.map().Hovered() == market);
    ui.click(ground);
    CHECK(ui.map().Selected() == market);
    CHECK(ui.map().info(market).title == "Market");
    ui.draw();
    ui.save("town_map_district_area");
    // the bank stands in the Market, and a click on it opens the bank
    ui.map().CloseCard();
    ui.click(ui.on("bank"));
    CHECK(ui.map().Selected() == bank);
}

TEST_CASE("stage 6b: the Districts overlay tints each district by who holds it, with a key") {
    sTownUi ui;
    if (!ui.ok) return;
    using districts::EDistrict;
    auto& rivals = g_Game->rivals();
    while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
    cRival& lower = rivals.CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
    lower.m_Businesses = districts::Counts{};
    districts::at(lower.m_Businesses, EDistrict::LOWER_TOWN) = districts::majority(EDistrict::LOWER_TOWN);
    districts::Counts player{};
    districts::at(player, EDistrict::MARKET) = districts::majority(EDistrict::MARKET);
    g_Game->gang_manager().set_businesses(player);
    ui.town->init(false);
    auto tint = [&](const char* name) { return ui.map().info(ui.lot(name)).tint; };
    auto same = [](const sColor& a, const sColor& b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    // the player's gold, the rival's own colour, and grey for nobody
    const auto& key = ui.map().DistrictKey();
    REQUIRE(key.size() == 3);
    CHECK(key[0].label == "You");
    CHECK(key[1].label == lower.m_Name);
    CHECK(key[2].label == "Nobody");
    CHECK(same(tint("district_market"), key[0].color));
    CHECK(same(tint("district_lower"), key[1].color));
    CHECK(same(tint("district_harbour"), key[2].color));
    CHECK(same(tint("district_upper"), key[2].color));
    CHECK_FALSE(same(key[0].color, key[1].color));
    // the colour belongs to the lot: another rival on it gets the same
    const sColor colour = key[1].color;
    rivals.RemoveRival(&lower);
    cRival& next = rivals.CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
    ui.town->init(false);
    REQUIRE(ui.map().DistrictKey().size() == 3);
    CHECK(ui.map().DistrictKey()[1].label == next.m_Name);
    CHECK(same(ui.map().DistrictKey()[1].color, colour));
    // drawn with the key in the legend, and no numbers under the buildings
    ui.map().SetOverlay(ETownOverlay::DISTRICTS);
    ui.map().camera().ZoomAt(0.1f, 960, 560, 0);
    ui.draw();
    CHECK(ui.page().area("#legend").w > 0);
    ui.save("town_map_overlay_districts");
}

TEST_CASE("stage 6b: the background tiles load when they come into view, and no more than the cache holds") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    cTownCamera& camera = map.camera();
    const auto& layout = map.layout();
    auto in_view_loaded = [&](bool half) {
        const SDL_Rect& vp = camera.viewport();
        const float size = (float)layout.tile_size * (half ? 2 : 1);
        SDL_FPoint a = camera.ToMap((float)vp.x, (float)vp.y);
        SDL_FPoint b = camera.ToMap((float)(vp.x + vp.w - 1), (float)(vp.y + vp.h - 1));
        const int rows = half ? layout.half_rows : layout.rows;
        const int cols = half ? layout.half_cols : layout.cols;
        for (int r = std::max(0, (int)(a.y / size)); r <= std::min(rows - 1, (int)(b.y / size)); ++r) {
            for (int c = std::max(0, (int)(a.x / size)); c <= std::min(cols - 1, (int)(b.x / size)); ++c) {
                if (!map.TileLoaded(half, r, c)) return false;
            }
        }
        return true;
    };
    // the first frame of the map loads what it shows; the town fits the window, so the half size tiles or less
    ui.draw();
    CHECK(map.LoadedTiles() <= cTownMap::TILE_CACHE);
    // at zoom 1, a frame loads at most one tile; the rest follow, and none is missing once loading settles
    camera.ZoomAt(1.f, 960, 560, 0);
    camera.CenterOn(layout.width / 2.f, layout.height / 2.f);
    const int before = map.LoadedTiles();
    ui.draw();
    CHECK(map.LoadedTiles() - before <= cTownMap::TILE_LOADS_PER_FRAME);
    for (int i = 0; i < 24; ++i) ui.draw();
    CHECK(in_view_loaded(false));
    // a walk over the whole map keeps the cache within its cap
    int most = 0;
    for (float y = 0; y <= layout.height; y += 700) {
        for (float x = 0; x <= layout.width; x += 900) {
            camera.CenterOn(x, y);
            ui.draw();
            most = std::max(most, map.LoadedTiles());
        }
    }
    CHECK(most <= cTownMap::TILE_CACHE);
    for (int i = 0; i < 24; ++i) ui.draw();
    CHECK(in_view_loaded(false));
    // the half size tiles between HALF_ZOOM and TILE_ZOOM
    camera.ZoomAt(0.4f, 960, 560, 0);
    for (int i = 0; i < 24; ++i) ui.draw();
    CHECK(in_view_loaded(true));
    CHECK(map.LoadedTiles() <= cTownMap::TILE_CACHE);
}

TEST_CASE("stage 6b: the smallest zoom shows the whole map") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownCamera& camera = ui.map().camera();
    camera.ZoomAt(0.01f, 960, 560, 0);
    const auto& layout = ui.map().layout();
    SDL_FPoint a = camera.ToScreen(0, 0);
    SDL_FPoint b = camera.ToScreen((float)layout.width, (float)layout.height);
    const SDL_Rect& vp = camera.viewport();
    CHECK(a.x >= vp.x - 0.5f);
    CHECK(a.y >= vp.y - 0.5f);
    CHECK(b.x <= vp.x + vp.w + 0.5f);
    CHECK(b.y <= vp.y + vp.h + 0.5f);
    // and it fills one side of the window
    CHECK(std::max((b.x - a.x) / vp.w, (b.y - a.y) / vp.h) == doctest::Approx(1.f).epsilon(0.01));
    ui.draw();
    ui.save("town_map_whole");
}

TEST_CASE("stage 6b: no picture of the town map is larger than a texture may be") {
    namespace fs = std::filesystem;
    int images = 0;
    for (const auto& entry : fs::directory_iterator("Resources/Themes/Default/TownMap")) {
        const std::string ext = entry.path().extension().string();
        if (ext != ".png" && ext != ".jpg") continue;
        SDL_Surface* image = IMG_Load(entry.path().string().c_str());
        CAPTURE(entry.path().string());
        REQUIRE(image);
        CHECK(image->w <= 2048);
        CHECK(image->h <= 2048);
        SDL_DestroySurface(image);
        ++images;
    }
    CHECK(images > 60);
}

// Not a test: the time of a frame of the big map at zoom 1 and at the smallest zoom, in the default window (1366 x 768)
// of the dummy video driver once the tiles in view are loaded, and the slowest frame while the map pans across the town
// at zoom 1 and loads its tiles on the way (what would stutter).
TEST_CASE("living town: the light goes through the day, and the weather follows the season") {
    sTownWeather light;
    set_town_light(0, light);
    CHECK(light.night == 0);
    CHECK(light.dusk == 0);
    set_town_light(TOWN_DAY * 3 / 5, light);
    CHECK(light.dusk > 0.9f);
    CHECK(light.night < 0.1f);
    set_town_light(TOWN_DAY * 4 / 5, light);
    CHECK(light.night == 1);
    CHECK(light.dusk == 0);
    // no jump anywhere, also not from one day to the next
    sTownWeather before;
    set_town_light(0, before);
    for (std::uint32_t t = 0; t <= TOWN_DAY + 1000; t += 1000) {
        set_town_light(t, light);
        REQUIRE(std::abs(light.night - before.night) < 0.05f);
        REQUIRE(std::abs(light.dusk - before.dusk) < 0.05f);
        before = light;
    }

    int rain = 0, snowfall = 0, dry = 0;
    for (int year = 1209; year < 1219; ++year) {
        for (int month = 1; month <= 12; ++month) {
            for (int day = 1; day <= 28; day += 7) {
                const sTownWeather w = town_weather(year, month, day);
                CHECK(w.rain == town_weather(year, month, day).rain);
                CHECK_FALSE((w.rain > 0 && w.snowfall > 0));
                if (w.snowfall > 0) CHECK(w.snow > 0);
                if (month == 12 || month <= 2) CHECK(w.snow > 0.7f);
                if (month >= 4 && month <= 10) CHECK(w.snow == 0);
                rain += w.rain > 0;
                snowfall += w.snowfall > 0;
                dry += w.rain <= 0 && w.snowfall <= 0;
            }
        }
    }
    CHECK(rain > 50);
    CHECK(snowfall > 30);
    CHECK(dry > rain + snowfall);
}

TEST_CASE("living town: night, rain and snow are drawn on the map, under the labels") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    // off in the tests, which draw without a graphics card
    CHECK_FALSE(map.IsLiving());
    auto shot = [&]() {
        ui.draw();
        SDL_Surface* s = read_screen(ui.gfx.GetRenderer());
        std::vector<std::uint32_t> pixels((std::size_t)s->w * s->h);
        for (int y = 0; y < s->h; ++y) {
            std::copy_n(reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(s->pixels) + (std::size_t)y * s->pitch),
                        s->w, &pixels[(std::size_t)y * s->w]);
        }
        SDL_DestroySurface(s);
        return pixels;
    };
    auto brightness = [](const std::vector<std::uint32_t>& pixels) {
        double sum = 0;
        for (std::uint32_t p : pixels) sum += (double)((p >> 16u & 255u) + (p >> 8u & 255u) + (p & 255u));
        return sum / (3.0 * (double)pixels.size());
    };
    map.camera().ZoomAt(0.62f, 960, 500, SDL_GetTicks());
    ui.finish_zoom();
    for (int i = 0; i < 40; ++i) ui.draw();     // every tile in view is there
    const auto plain = shot();

    map.SetLiving(true);
    REQUIRE(map.IsLiving());
    map.SetFeasts({});          // a new game begins with the New Year
    // the river was found, and nothing else
    REQUIRE(map.Life()->Water().size() > 500);
    for (const SDL_FPoint& p : map.Life()->Water()) {
        const float y = 4240 - p.y;
        REQUIRE(p.x > 2114 + y * 1.955f - 260);
        REQUIRE(p.x < 3990 + y * 1.935f + 260);
    }

    sTownWeather day;
    map.FixWeather(day);
    const double by_day = brightness(shot());
    CHECK(by_day == doctest::Approx(brightness(plain)).epsilon(0.03));
    ui.save("living_day");
    sTownWeather dusk;
    dusk.dusk = 1;
    dusk.clouds = 0.6f;
    map.FixWeather(dusk);
    ui.save("living_dusk");
    sTownWeather night;
    night.night = 1;
    map.FixWeather(night);
    const auto dark = shot();
    CHECK(brightness(dark) < by_day * 0.6);
    // the windows stay lit: many bright and warm points that the night did not darken
    int lit = 0;
    for (std::uint32_t p : dark) lit += (p >> 16u & 255u) > 200 && (p & 255u) < 160;
    CHECK(lit > 2000);
    ui.save("living_night");
    sTownWeather rain;
    rain.rain = 1;
    map.FixWeather(rain);
    ui.save("living_rain");
    sTownWeather snow;
    snow.snow = 1;
    snow.snowfall = 1;
    map.FixWeather(snow);
    CHECK(brightness(shot()) > by_day);
    ui.save("living_snow");
    map.camera().ZoomAt(0.01f, 960, 500, SDL_GetTicks());
    ui.finish_zoom();
    ui.draw();
    for (auto [name, weather] : {std::make_pair("day", day), std::make_pair("dusk", dusk), std::make_pair("night", night), std::make_pair("rain", rain), std::make_pair("snow", snow)}) {
        map.FixWeather(weather);
        ui.save(std::string("living_far_") + name);
    }

    // turned off, the map is as it was before (the frames of light around the buildings pulse a little)
    map.camera().ZoomAt(0.62f, 960, 500, SDL_GetTicks());
    ui.finish_zoom();
    map.FixWeather(night);
    for (int i = 0; i < 40; ++i) ui.draw();
    map.SetLiving(false);
    CHECK_FALSE(map.IsLiving());
    const auto off = shot();
    CHECK(brightness(off) == doctest::Approx(by_day).epsilon(0.03));
    for (int i = 0; i < 40; ++i) ui.draw();
    map.SetLiving(true);
    ui.draw();
    map.SetLiving(false);
    std::size_t differs = 0;
    const auto again = shot();
    for (std::size_t i = 0; i < off.size(); ++i) {
        for (int shift : {0, 8, 16}) {
            if (std::abs((int)(off[i] >> shift & 255u) - (int)(again[i] >> shift & 255u)) > 60) {
                ++differs;
                break;
            }
        }
    }
    CHECK(differs < off.size() / 500);
}

TEST_CASE("living town: the town celebrates with lanterns and fireworks") {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    map.SetLiving(true);
    map.SetFeasts({{"district_market", true}, {"player_house", false}, {"nowhere", true}});
    const auto& feasts = map.Life()->Feasts();
    REQUIRE(feasts.size() == 2);
    CHECK(feasts[0].strings.size() > 8);
    CHECK(feasts[0].rockets.size() == 3);
    CHECK(feasts[1].strings.size() == 4);
    CHECK(feasts[1].rockets.empty());
    // the evening begins with the first look at the feast, and only then
    map.SetDate(1210, 5, 8);
    map.SetFeasts({{"district_market", true}});
    ui.draw();
    CHECK(map.Life()->weather().dusk > 0.9f);

    sTownWeather day, night;
    night.night = 1;
    for (float zoom : {0.01f, 0.55f}) {
        map.camera().ZoomAt(zoom, 960, 500, SDL_GetTicks());
        ui.finish_zoom();
        if (zoom > 0.1f) map.CenterOnLot(map.layout().index_of("district_market"));
        const std::string far = zoom > 0.1f ? "near_" : "far_";
        for (int i = 0; i < 40; ++i) ui.draw();
        map.FixWeather(day);
        ui.save("feast_" + far + "day");
        map.FixWeather(night);
        for (int i = 0; i < 4; ++i) {
            SDL_Delay(700);
            ui.save("feast_" + far + "night" + std::to_string(i));
        }
    }
    // without the feast nothing is left of it, and turning the town off and on keeps it
    map.SetLiving(false);
    map.SetLiving(true);
    CHECK(map.Life()->Feasts().size() == 1);
    map.SetFeasts({});
    CHECK(map.Life()->Feasts().empty());
}

TEST_CASE("living town: day, night or no effects are chosen on the town screen") {
    struct sKeep {
        bool living = cfg.living_town(), anywhere = cScreenTown::LivesAnywhere;
        int light = cfg.town_light();
        ~sKeep() {
            cfg.set_value("interface.living-town", living);
            cfg.set_value("interface.town-light", light);
            cfg.save();
            cScreenTown::LivesAnywhere = anywhere;
        }
    } keep;
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    const auto click = [&](int light) {
        const SDL_Rect r = ui.page().area("#light-" + std::to_string(light));
        ui.town->MouseClick(r.x + r.w / 2, r.y + r.h / 2, true);
        ui.town->MouseClick(r.x + r.w / 2, r.y + r.h / 2, false);
        ui.draw();
    };
    // without a graphics card there is nothing to choose
    click(2);
    CHECK_FALSE(map.IsLiving());
    CHECK(cfg.town_light() == keep.light);

    cScreenTown::LivesAnywhere = true;
    ui.town->init(true);
    click(1);
    REQUIRE(map.IsLiving());
    CHECK(cfg.town_light() == 1);
    SDL_Delay(2100);
    ui.draw();
    CHECK(map.Life()->weather().night == 0);
    CHECK(map.Life()->weather().dusk == 0);
    // the night fades in
    click(2);
    CHECK(map.Life()->weather().night < 0.9f);
    SDL_Delay(2100);
    ui.draw();
    CHECK(map.Life()->weather().night == 1);
    ui.save("town_light_night");
    // off keeps the light for the next time
    click(3);
    CHECK_FALSE(map.IsLiving());
    CHECK_FALSE(cfg.living_town());
    CHECK(cfg.town_light() == 2);
    ui.save("town_light_off");
    click(0);
    CHECK(map.IsLiving());
    CHECK(cfg.living_town());
    CHECK(map.Light() == ETownLight::CHANGES);
}

TEST_CASE("living town: what the town celebrates") {
    test_game::sHeadlessGame game;
    const auto at = [](const std::string& where) {
        for (const auto& feast : town_feasts::this_week()) if (feast.Where == where) return feast.Fireworks ? 2 : 1;
        return 0;
    };
    // the year begins with fireworks everywhere, and after that it is quiet
    while (!(g_Game->date().month == 1 && g_Game->date().day <= 7)) g_Game->NextWeek();
    CHECK(at("district_rose") == 2);
    CHECK(at("district_harbour") == 2);
    g_Game->NextWeek();
    CHECK(at("district_rose") == 0);

    // the parade: fireworks in its first week
    auto& parade = g_Game->league().parade();
    parade.District = static_cast<int>(districts::EDistrict::MARKET);
    parade.Week = static_cast<int>(g_Game->get_weeks_played());
    CHECK(at("district_market") == 2);
    parade.Week -= 1;
    CHECK(at("district_market") == 1);
    parade.Week -= parade::WEEKS;
    CHECK(at("district_market") == 0);

    // the tournament: lanterns in its week, fireworks in the one after it
    auto& league = g_Game->league();
    while (!league.cup_week()) g_Game->NextWeek();
    static const char* places[] = {"town_hall", "district_market", "district_upper", "temple"};
    const std::string place = places[league.organiser()];
    CHECK(at(place) >= 1);
    g_Game->NextWeek();
    CHECK(league.round() == 1);
    CHECK(at(place) == 2);
}

TEST_CASE("stage 6b measurement: a frame of the town map" * doctest::skip()) {
    sTownUi ui(1366, 768);
    if (!ui.ok) return;
    cTownCamera& camera = ui.map().camera();
    using clock = std::chrono::steady_clock;
    auto ms_since = [](clock::time_point start) {
        return std::chrono::duration<double, std::milli>(clock::now() - start).count();
    };
    auto steady = [&](const std::string& what) {
        for (int i = 0; i < 20; ++i) ui.draw();
        const auto start = clock::now();
        const int frames = 30;
        for (int i = 0; i < frames; ++i) ui.draw();
        MESSAGE(what << ": " << ms_since(start) / frames << " ms a frame");
    };
    camera.ZoomAt(1.f, 683, 400, 0);
    camera.CenterOn(4000, 2100);
    steady("zoom 1");
    camera.ZoomAt(0.01f, 683, 400, 0);
    steady("smallest zoom");
    // panning at zoom 1, 15 screen pixels a frame (900 a second at 60 frames), across the whole town
    camera.ZoomAt(1.f, 683, 400, 0);
    camera.CenterOn(800, 1200);
    ui.draw();
    double slowest = 0, total = 0;
    int frames = 0;
    for (int i = 0; i < 400; ++i) {
        camera.PanBy(-15, -7);
        const auto start = clock::now();
        ui.draw();
        const double ms = ms_since(start);
        slowest = std::max(slowest, ms);
        total += ms;
        ++frames;
    }
    MESSAGE("panning at zoom 1: " << total / frames << " ms a frame on average, the slowest " << slowest << " ms, "
                                  << ui.map().LoadedTiles() << " tiles loaded at the end");
}

TEST_CASE("living town measurement: a frame with and without it" * doctest::skip()) {
    sTownUi ui;
    if (!ui.ok) return;
    cTownMap& map = ui.map();
    cTownCamera& camera = map.camera();
    using clock = std::chrono::steady_clock;
    auto ms_since = [](clock::time_point start) {
        return std::chrono::duration<double, std::milli>(clock::now() - start).count();
    };
    auto finish = [&]() { SDL_DestroySurface(read_screen(ui.gfx.GetRenderer())); };      // waits for the graphics card
    auto steady = [&](const std::string& what, bool pan) {
        for (int i = 0; i < 20; ++i) ui.draw();
        finish();
        const int frames = 20;
        const auto start = clock::now();
        for (int i = 0; i < frames; ++i) {
            if (pan) camera.PanBy(i % 2 ? 3 : -3, 0);
            ui.draw();
        }
        const double cpu = ms_since(start) / frames;
        finish();
        MESSAGE(what << ": " << cpu << " ms to send a frame, " << ms_since(start) / frames << " ms until it is drawn");
    };
    sTownWeather day, night, rain, snow;
    day.clouds = 1;
    night.night = 1;
    rain.rain = rain.clouds = 1;
    snow.snow = snow.snowfall = 1;
    MESSAGE("renderer " << SDL_GetRendererName(ui.gfx.GetRenderer()));
    for (float zoom : {0.01f, 0.62f}) {
        camera.ZoomAt(zoom, 960, 500, 0);
        map.SetLiving(false);
        steady("without", false);
        const auto start = clock::now();
        map.SetLiving(true);
        MESSAGE("setting up: " << ms_since(start) << " ms");
        map.FixWeather(night);
        ui.draw();
        MESSAGE("with the first frame at night: " << ms_since(start) << " ms");
        map.FixWeather(snow);
        ui.draw();
        MESSAGE("zoom " << zoom << ", the first frame with snow: " << ms_since(start) << " ms");
        steady("snow", false);
        map.FixWeather(day);
        steady("day", false);
        map.FixWeather(rain);
        steady("rain", false);
        map.FixWeather(night);
        steady("night", false);
        steady("night, moving", true);
    }
}

TEST_CASE("the page over the town map fits, and takes the mouse only where it is") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1366, 768), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        sTownUi ui(size.first, size.second);
        if (!ui.ok) return;
        const std::string suffix = "_" + std::to_string(size.first);
        const SDL_Rect vp = ui.map().camera().viewport();
        auto apart = [](const SDL_Rect& a, const SDL_Rect& b) {
            return a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
        };
        auto in_view = [&](const SDL_Rect& r) {
            return r.w > 0 && r.h > 0 && r.x >= vp.x && r.y >= vp.y && r.x + r.w <= vp.x + vp.w && r.y + r.h <= vp.y + vp.h;
        };
        const int rose = ui.lot("golden_rose");
        ui.map().CenterOnLot(rose);
        for (int i = 0; i < TOWN_OVERLAY_COUNT; ++i) {
            CAPTURE(i);
            ui.map().SetOverlay(ETownOverlay(i));
            for (const char* part : {"#walk", "#life", "#legend", "#active", "#zoom-in", "#zoom-out", "#overlays .tabs"}) {
                CAPTURE(part);
                CHECK(in_view(ui.page().area(part)));
            }
            CHECK(apart(ui.page().area("#walk"), ui.page().area("#life")));
            CHECK(apart(ui.page().area("#life"), ui.page().area("#legend")));
            CHECK(apart(ui.page().area("#legend"), ui.page().area("#active")));
            for (int lot = 0; lot < (int)ui.map().layout().lots.size(); ++lot) {
                if (ui.map().info(lot).state == ETownLotState::HIDDEN) continue;
                CAPTURE(ui.map().info(lot).title);
                ui.map().Select(lot);
                REQUIRE(ui.map().IsCardOpen());
                const SDL_Rect card = ui.card();
                CHECK(in_view(card));
                for (const char* part : {"#walk", "#life", "#legend", "#zoom-in", "#active", "#overlays .tabs"}) CHECK(apart(card, ui.page().area(part)));
                for (int n = 0; n < (int)ui.map().info(lot).actions.size(); ++n) {
                    const SDL_Rect button = ui.act(n);
                    CHECK(button.w > 0);
                    CHECK(button.x > card.x);
                    CHECK(button.x + button.w < card.x + card.w);
                    CHECK(button.y + button.h < card.y + card.h);
                }
            }
            ui.map().CloseCard();
            ui.save("town_overlay_" + std::to_string(i) + suffix);
        }
        ui.map().SetOverlay(ETownOverlay::NAMES);

        // at the right, unless the building is there
        ui.map().CenterOnLot(rose);
        ui.map().Select(rose);
        CHECK(ui.card().x > vp.w / 2);
        ui.save("town_card" + suffix);
        // the map is dragged until the building would be under it
        ui.map().camera().ZoomAt(1.f, size.first / 2, size.second / 2, 0);
        ui.map().CenterOnLot(rose);
        const SDL_Point empty = ui.empty_point();
        ui.town->MouseClick(empty.x, empty.y, true);
        ui.town->UpdateWindow(empty.x + vp.w * 2 / 5, empty.y);
        ui.town->MouseClick(empty.x + vp.w * 2 / 5, empty.y, false);
        ui.draw();
        ui.save("town_card_left" + suffix);
        REQUIRE(ui.map().IsCardOpen());
        CHECK(ui.card().x < vp.w / 2);

        // the wheel over the card does not zoom the map, beside it it does
        ui.map().CenterOnLot(rose);
        ui.map().Select(rose);
        const SDL_Rect card = ui.card();
        CHECK(ui.town->page().Covers(card.x + card.w / 2, card.y + card.h / 2));
        const SDL_Rect before = ui.map().LotScreenRect(rose);
        ui.town->MouseWheel(card.x + card.w / 2, card.y + card.h / 2, true);
        ui.finish_zoom();
        CHECK(ui.map().LotScreenRect(rose).w == before.w);
        CHECK_FALSE(ui.town->page().Covers(empty.x, empty.y));
        ui.town->MouseWheel(empty.x, empty.y, true);
        ui.finish_zoom();
        CHECK(ui.map().LotScreenRect(rose).w != before.w);

        // the picture of a woman a story is about, in place of the card
        struct sPicture : cScreenTown {
            static int id(const cScreenTown& town) { return town.*(&sPicture::m_MainImageId); }
        };
        CHECK(ui.page().area("#girl").w == 0);
        const int picture = sPicture::id(*ui.town);
        ui.town->PrepareImage(picture, "Resources/Themes/Default/Kit/medallion_brothel_owned.png");
        ui.town->HideWidget(picture, false);
        window_manager().PushMessage("She looks at you from the other side of the street.", 0);
        ui.draw();
        ui.save("town_girl" + suffix);
        const SDL_Rect frame = ui.page().area("#girl");
        CHECK(in_view(frame));
        CHECK(apart(frame, ui.page().area("#overlays .tabs")));
        CHECK(ui.card().w == 0);
        // the next frame of the town itself is without her
        ui.press(SDLK_RETURN);
        ui.draw();  // the dialog goes
        ui.draw();
        CHECK(ui.page().area("#girl").w == 0);
        CHECK(ui.card().w > 0);
    }
}
