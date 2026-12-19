/*
 * Tests for the "send to" row of the slave market and the dungeon: a button per building the player owns, with its
 * name, the dungeon on the slave market, the chosen one highlighted, and the girls going there. Drawing uses SDL's
 * "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be initialized, the tests
 * do nothing. If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <cstdlib>
#include <memory>
#include <string>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenDungeon.h"
#include "screens/cScreenSlaveMarket.h"
#include "screens/cHud.h"
#include "widgets/cButton.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    struct sSilentSink : public IMessageSink {
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override {}
        std::vector<std::string> messages;
    };

    /// A game with a brothel, a clinic and the house, girls at the slave market, and the real slave market and dungeon.
    struct sMarketUi {
        sMarketUi() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
            clinic = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
            clinic->m_NumRooms = 10;
            clinic->set_name("Mercy Clinic");
            house = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house->m_NumRooms = 20;
            house->set_name("Your House");
            while (g_Game->GetSlaveMarket().num() < 4) {
                g_Game->GetSlaveMarket().AddGirl(g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20));
            }
            g_Game->gold().misc_credit(1000000);

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", 1920, 1080, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Player's Office", "Town", "Girl Details"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made_market = std::make_shared<cScreenSlaveMarket>();
            made_market->set_name("Slave Market");
            made_market->SetHasHud(true);
            market = made_market.get();
            window_manager().add_window(made_market);
            auto made_dungeon = std::make_shared<cScreenDungeon>();
            made_dungeon->set_name("Dungeon");
            made_dungeon->SetHasHud(true);
            dungeon = made_dungeon.get();
            window_manager().add_window(made_dungeon);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            ok = true;
        }
        ~sMarketUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        cButton* button(cInterfaceWindow* screen, int id) { return screen->GetButton(id); }
        /// The button of a building in a row, or nullptr.
        cButton* button_of(cInterfaceWindow* screen, const cDestinationRow& row, const cBuilding* building) {
            for (const auto& entry : row.entries()) {
                if (cDestinationRow::building(entry) == building) return screen->GetButton(entry.id);
            }
            return nullptr;
        }
        int shown(cInterfaceWindow* screen, const cDestinationRow& row) {
            int count = 0;
            for (const auto& entry : row.entries()) count += screen->GetWidget(entry.id)->IsHidden() ? 0 : 1;
            return count;
        }
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(cUIWidget* w) {
            REQUIRE(w);
            REQUIRE_FALSE(w->IsHidden());
            int x = w->GetXPos() + w->GetWidth() / 2;
            int y = w->GetYPos() + w->GetHeight() / 2;
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        CGraphics gfx;
        bool ok = false;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        cBuilding* clinic = nullptr;
        cBuilding* house = nullptr;
        cScreenSlaveMarket* market = nullptr;
        cScreenDungeon* dungeon = nullptr;
    };

    bool overlaps(const cUIWidget* a, const cUIWidget* b) {
        return a->GetXPos() < b->GetXPos() + b->GetWidth() && b->GetXPos() < a->GetXPos() + a->GetWidth() &&
               a->GetYPos() < b->GetYPos() + b->GetHeight() && b->GetYPos() < a->GetYPos() + a->GetHeight();
    }
}

TEST_CASE("the slave market says where bought girls go, and can send them to the dungeon") {
    sMarketUi ui;
    if (!ui.ok) return;
    window_manager().push("Slave Market");
    window_manager().UpdateCurrent();
    cScreenSlaveMarket* market = ui.market;
    const cDestinationRow& row = market->destinations();

    // a button for each building the player owns, with its name; the active one is chosen
    CHECK(ui.shown(market, row) == 3);
    cButton* rose = ui.button_of(market, row, ui.brothel);
    cButton* clinic = ui.button_of(market, row, ui.clinic);
    cButton* dungeon = ui.button(market, market->dungeon_button());
    REQUIRE(rose);
    REQUIRE(clinic);
    REQUIRE(dungeon);
    CHECK(rose->GetLabel() == "The Golden Rose");
    CHECK(clinic->GetLabel() == "Mercy Clinic");
    CHECK(dungeon->GetLabel() == "Dungeon");
    CHECK(rose->IsSelected());
    CHECK_FALSE(dungeon->IsSelected());
    CHECK(market->target() == ui.brothel);
    CHECK(ui.button(market, market->buy_button())->GetLabel() == "Buy \xE2\x86\x92 The Golden Rose");
    CHECK(cDestinationRow::rooms_text(ui.brothel) == "The Golden Rose: 20 free rooms");

    // in a row under the picture, next to each other, the dungeon last
    std::vector<cUIWidget*> shown;
    for (const auto& entry : row.entries()) {
        if (!market->GetWidget(entry.id)->IsHidden()) shown.push_back(market->GetWidget(entry.id));
    }
    shown.push_back(dungeon);
    for (std::size_t i = 0; i < shown.size(); ++i) {
        for (std::size_t j = i + 1; j < shown.size(); ++j) CHECK_FALSE(overlaps(shown[i], shown[j]));
        CHECK(shown[i]->GetYPos() + shown[i]->GetHeight() <= 1080);
    }
    CHECK(dungeon->GetXPos() > rose->GetXPos());
    ui.save("slave_market_destinations");

    // the dungeon: no room limit, and the buy button says so
    ui.click(dungeon);
    CHECK(market->target() == nullptr);
    CHECK(dungeon->IsSelected());
    CHECK_FALSE(rose->IsSelected());
    CHECK(ui.button(market, market->buy_button())->GetLabel() == "Buy \xE2\x86\x92 Dungeon");
    CHECK(cDestinationRow::rooms_text(nullptr) == "The dungeon has no room limit");
    ui.save("slave_market_to_dungeon");

    // buying sends her there, and the dungeon stays chosen for the next one
    const std::size_t on_sale = g_Game->GetSlaveMarket().num();
    sGirl* girl = g_Game->GetSlaveMarket().get_girl(0);
    REQUIRE(girl);
    market->SetSelectedItemInList(market->list_id(), 0, true);
    ui.click(ui.button(market, market->buy_button()));
    CHECK(g_Game->GetSlaveMarket().num() == on_sale - 1);
    REQUIRE(g_Game->dungeon().GetNumGirls() == 1);
    CHECK(g_Game->dungeon().GetGirl(0)->m_Girl.get() == girl);
    CHECK(ui.brothel->num_girls() == 0);
    CHECK(market->target() == nullptr);
    CHECK(dungeon->IsSelected());

    // and another building
    ui.click(clinic);
    CHECK(market->target() == ui.clinic);
    CHECK(clinic->IsSelected());
    CHECK_FALSE(dungeon->IsSelected());
    market->SetSelectedItemInList(market->list_id(), 0, true);
    ui.click(ui.button(market, market->buy_button()));
    CHECK(ui.clinic->num_girls() == 1);

    // opened again, the active building is chosen
    window_manager().Pop();
    window_manager().push("Slave Market");
    CHECK(market->target() == ui.brothel);
    CHECK(rose->IsSelected());
}

TEST_CASE("the dungeon releases girls to the building chosen in its row") {
    sMarketUi ui;
    if (!ui.ok) return;
    auto prisoner = std::make_shared<sGirl>(false);
    prisoner->SetName("Sable", "", "Night");
    g_Game->dungeon().AddGirl(prisoner, DUNGEON_NEWSLAVE);
    window_manager().push("Dungeon");
    window_manager().UpdateCurrent();
    cScreenDungeon* dungeon = ui.dungeon;
    const cDestinationRow& row = dungeon->destinations();

    CHECK(row.dungeon_button() < 0);
    CHECK(ui.shown(dungeon, row) == 3);
    cButton* rose = ui.button_of(dungeon, row, ui.brothel);
    cButton* clinic = ui.button_of(dungeon, row, ui.clinic);
    REQUIRE(rose);
    REQUIRE(clinic);
    CHECK(rose->GetLabel() == "The Golden Rose");
    CHECK(rose->IsSelected());
    CHECK_FALSE(overlaps(rose, clinic));
    ui.save("dungeon_destinations");

    ui.click(clinic);
    CHECK(dungeon->release_target() == ui.clinic);
    CHECK(clinic->IsSelected());
    CHECK_FALSE(rose->IsSelected());

    dungeon->SetSelectedItemInList(dungeon->list_id(), 0, true);
    ui.click(ui.button(dungeon, dungeon->release_button()));
    CHECK(g_Game->dungeon().GetNumGirls() == 0);
    CHECK(ui.clinic->num_girls() == 1);
    // the clinic stays chosen
    CHECK(dungeon->release_target() == ui.clinic);
}
