/*
 * Tests for the gangs screen: the mission of a gang is picked in its row from a list with costs and descriptions,
 * for one gang or all the selected ones, by mouse or by keys; the old keys still work, and nothing on the screen
 * overlaps. Drawing uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video
 * cannot be initialized, the tests do nothing. If the environment variable WM_UI_SHOTS is set to a folder,
 * screenshots are written there.
 */
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cTariff.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cHud.h"
#include "screens/cMissionPicker.h"
#include "screens/cScreenGangs.h"
#include "widgets/cButton.h"
#include "widgets/cCheckBox.h"
#include "widgets/cListBox.h"
#include "widgets/cSlider.h"
#include "widgets/cTextItem.h"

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

    /// A game with a brothel and three of your own gangs, with the gangs screen on top.
    struct sGangsUi {
        explicit sGangsUi(int width = 1920, int height = 1080, const char* theme_name = "Default") : width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->set_name("The Golden Rose");
            auto& gangs = g_Game->gang_manager();
            while (gangs.GetNumHireableGangs() < 6) gangs.AddNewGang();
            gangs.HireGangs({0, 1, 2});
            for (auto& gang : gangs.GetPlayerGangs()) gang->m_MissionID = MISS_GUARDING;
            gangs.GetGang(1)->m_MissionID = MISS_PETYTHEFT;
            g_Game->gold().cheat();
            gangs.BuyHealingPotions(12, false);
            gangs.BuyNets(8, false);

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load(theme_name);
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Player's Office"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenGangs>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Gangs");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sGangsUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        std::string top() { return window_manager().GetWindow()->name(); }
        cMissionPicker& picker() { return screen->mission_picker(); }
        cListBox& table() { return *dynamic_cast<cListBox*>(screen->GetWidget(screen->gang_list_id())); }
        int mission(int gang) { return g_Game->gang_manager().GetGang(gang)->m_MissionID; }
        std::vector<int> selected() {
            std::vector<int> rows;
            screen->ForAllSelectedItems(screen->gang_list_id(), [&](int row) { rows.push_back(row); });
            std::sort(rows.begin(), rows.end());
            return rows;
        }
        int find_row(int mission) {
            const auto& rows = picker().Rows();
            for (int i = 0; i < (int)rows.size(); ++i) {
                if (!rows[i].heading && rows[i].mission == mission) return i;
            }
            return -1;
        }
        void click_mission_cell(int gang) {
            SDL_Rect cell = table().GetCellRect(gang, "Mission");
            REQUIRE(cell.w > 0);
            click(cell.x + cell.w / 2, cell.y + cell.h / 2);
        }
        void click_row(int row) {
            SDL_Rect r = picker().RowRect(row);
            REQUIRE(r.w > 0);
            click(r.x + r.w / 2, r.y + r.h / 2);
        }
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(int x, int y, Uint16 mod = KMOD_NONE) {
            move(x, y);
            if (mod & KMOD_CTRL) hold(SDLK_LCTRL, true);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            if (mod & KMOD_CTRL) hold(SDLK_LCTRL, false);
            window_manager().UpdateCurrent();
        }
        void hold(SDL_Keycode key, bool down) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, KMOD_NONE, 0};
            window_manager().OnKeyEvent(sym, down);
        }
        void press(SDL_Keycode key, Uint16 mod = KMOD_NONE) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, mod, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        void draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
        }
        void save(const std::string& name) {
            draw();
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(gfx.GetRenderer(), nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }
        /// The visible widgets the player reads or uses, as shown.
        std::vector<std::pair<std::string, SDL_Rect>> widgets() {
            std::vector<std::pair<std::string, SDL_Rect>> found;
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                cUIWidget* w = screen->GetWidget(i);
                if (!w || w->IsHidden()) continue;
                std::string kind;
                if (dynamic_cast<cButton*>(w)) kind = "button";
                else if (dynamic_cast<cSlider*>(w)) kind = "slider";
                else if (dynamic_cast<cCheckBox*>(w)) kind = "checkbox";
                else if (dynamic_cast<cListBox*>(w)) kind = "list";
                else if (dynamic_cast<cTextItem*>(w)) kind = "text";
                else continue;
                found.emplace_back(kind + " " + std::to_string(i),
                                   SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()});
            }
            return found;
        }

        int width;
        int height;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        CGraphics gfx;
        bool ok = false;
        cScreenGangs* screen = nullptr;
    };

    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
    bool inside(const SDL_Rect& outer, const SDL_Rect& r) {
        return r.x >= outer.x && r.y >= outer.y && r.x + r.w <= outer.x + outer.w && r.y + r.h <= outer.y + outer.h;
    }
}

TEST_CASE("gangs: the mission list offers every mission once, grouped, with its cost") {
    sGangsUi ui;
    if (!ui.ok) return;
    std::vector<const sGang*> chosen{g_Game->gang_manager().GetGang(1)};
    auto rows = make_mission_picker_rows(chosen);
    std::vector<int> missions;
    int headings = 0;
    for (const auto& row : rows) {
        if (row.heading) { ++headings; continue; }
        missions.push_back(row.mission);
        CHECK(row.cost == g_Game->tariff().goon_mission_cost(row.mission));
        CHECK_FALSE(row.icon.empty());
        CHECK(row.current == (row.mission == MISS_PETYTHEFT));
        if (row.mission == MISS_GUARDING) CHECK(row.gangs == 2);
        if (row.mission == MISS_PETYTHEFT) CHECK(row.gangs == 1);
    }
    CHECK(headings == 3);
    std::sort(missions.begin(), missions.end());
    std::vector<int> expected(GANG_MISSION_CHOICES);
    for (int i = 0; i < GANG_MISSION_CHOICES; ++i) expected[i] = i;
    expected.push_back(MISS_HEIST);     // not among the missions of the W and S keys
    CHECK(missions == expected);
    CHECK(gang_mission_choice_name(MISS_EXTORTION) == "Acquire territory");
    CHECK(gang_mission_notes(MISS_EXTORTION).find("pays you every week") != std::string::npos);
    // stage 3c: and where the gangs extort
    CHECK(gang_mission_notes(MISS_EXTORTION).find("Your gangs extort in the Market (0 of 70 are yours)") !=
          std::string::npos);
    CHECK(gang_mission_notes(MISS_SABOTAGE).find("Declare war") != std::string::npos);
    CHECK(gang_mission_notes(MISS_KIDNAPP).find("nets") != std::string::npos);
    CHECK(gang_mission_notes(MISS_GUARDING).empty());
}

TEST_CASE("gangs: with an arena the list has two orders more and still fits on a small screen") {
    for (const auto& [width, height] : {std::pair{1024, 768}, std::pair{1366, 768}, std::pair{1920, 1080}}) {
        CAPTURE(width);
        sGangsUi ui(width, height);
        if (!ui.ok) return;
        g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        ui.click_mission_cell(0);
        REQUIRE(ui.picker().IsOpen());
        const SDL_Rect list = ui.picker().Rect();
        CHECK(inside(SDL_Rect{0, 0, width, height}, list));
        for (int row = 0; row < static_cast<int>(ui.picker().Rows().size()); ++row) CHECK(inside(list, ui.picker().RowRect(row)));
        const int scouts = ui.find_row(MISS_SCOUT);
        REQUIRE(scouts > 0);
        REQUIRE(ui.find_row(MISS_ESCORT) == scouts - 1);
        const SDL_Rect row = ui.picker().RowRect(scouts);
        ui.move(row.x + row.w / 2, row.y + row.h / 2);
        ui.save("gangs_arena_" + std::to_string(width));
        ui.click_row(scouts);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mission(0) == MISS_SCOUT);
    }
}

TEST_CASE("gangs: a click on a gang's mission opens the list, and a click in it sets the mission") {
    sGangsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.top() == "Gangs");
    REQUIRE(ui.table().NumItems() == 3);
    CHECK(ui.screen->mission_picker().IsOpen() == false);

    ui.click_mission_cell(1);
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.selected() == std::vector<int>{1});
    // it starts on her current mission, and fits on the screen below the HUD
    int current = ui.find_row(MISS_PETYTHEFT);
    CHECK(ui.picker().Highlighted() == current);
    CHECK(ui.picker().Rows()[current].current);
    SDL_Rect rect = ui.picker().Rect();
    CHECK(inside(SDL_Rect{0, kit_theme().hud_height(), ui.width, ui.height - kit_theme().hud_height()}, rect));
    ui.save("gangs_picker");

    ui.click_row(ui.find_row(MISS_CATACOMBS));
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(1) == MISS_CATACOMBS);
    CHECK(ui.mission(0) == MISS_GUARDING);
    CHECK(ui.mission(2) == MISS_GUARDING);
    CHECK(ui.selected() == std::vector<int>{1});

    // a click outside closes it and changes nothing
    ui.click_mission_cell(0);
    REQUIRE(ui.picker().IsOpen());
    ui.click(ui.width - 20, ui.height - 20);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(0) == MISS_GUARDING);
}

TEST_CASE("gangs: the mission of all the selected gangs at once") {
    sGangsUi ui;
    if (!ui.ok) return;
    ui.click_mission_cell(0);
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.top() == "Gangs");     // Escape closed the list, not the screen

    // Ctrl+click adds gang 2 to the selection; its mission cell then opens the list for both
    SDL_Rect name = ui.table().GetCellRect(2, "GangName");
    ui.click(name.x + 10, name.y + name.h / 2, KMOD_CTRL);
    REQUIRE(ui.selected() == (std::vector<int>{0, 2}));
    ui.click_mission_cell(2);
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.picker().Rows()[ui.find_row(MISS_GUARDING)].current);
    ui.click_row(ui.find_row(MISS_TRAINING));
    CHECK(ui.mission(0) == MISS_TRAINING);
    CHECK(ui.mission(1) == MISS_PETYTHEFT);
    CHECK(ui.mission(2) == MISS_TRAINING);
    CHECK(ui.selected() == (std::vector<int>{0, 2}));     // the selection stays
}

TEST_CASE("gangs: keys open the list, move in it and choose; W and S still step the mission") {
    sGangsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.selected() == std::vector<int>{0});
    ui.press(SDLK_RETURN);
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.picker().Highlighted() == ui.find_row(MISS_GUARDING));
    ui.press(SDLK_DOWN);        // Spy on girls follows Guarding
    CHECK(ui.picker().Highlighted() == ui.find_row(MISS_SPYGIRLS));
    ui.press(SDLK_RETURN);
    CHECK_FALSE(ui.picker().IsOpen());
    CHECK(ui.mission(0) == MISS_SPYGIRLS);

    // the old mission list is hidden, but its keys work as before: the next mission by number
    ui.press(SDLK_s);
    CHECK(ui.mission(0) == MISS_SPYGIRLS + 1);
    ui.press(SDLK_w);
    CHECK(ui.mission(0) == MISS_SPYGIRLS);
}

TEST_CASE("gangs: the tables, actions and the right column do not overlap") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1920, 1080, "Default"}, sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"},
                               sSize{1024, 768, "Default"}}) {
        sGangsUi ui(w, h, theme);
        if (!ui.ok) return;
        INFO(w << "x" << h << " " << theme);
        auto found = ui.widgets();
        CHECK(found.size() > 20);
        for (size_t a = 0; a < found.size(); ++a) {
            for (size_t b = a + 1; b < found.size(); ++b) {
                INFO(found[a].first << " and " << found[b].first);
                CHECK_FALSE(overlap(found[a].second, found[b].second));
            }
            INFO(found[a].first);
            CHECK(inside(SDL_Rect{0, kit_theme().hud_height(), w, h - kit_theme().hud_height()}, found[a].second));
        }
        // firing needs a selected gang, and the first one is selected
        auto* fire = ui.screen->GetWidget(ui.screen->fire_button_id());
        CHECK_FALSE(fire->IsDisabled());
        ui.save(std::string("gangs_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}

TEST_CASE("gangs: opening the screen leaves the catacomb loot shares as they are") {
    sGangsUi ui;
    if (!ui.ok) return;
    auto& gangs = g_Game->gang_manager();
    // a new game starts with a third of each
    CHECK(gangs.Gang_Gets_Girls() == 33);
    CHECK(gangs.Gang_Gets_Items() == 34);
    CHECK(gangs.Gang_Gets_Beast() == 33);
    gangs.SetLootShares(30, 50);
    ui.screen->init(false);
    ui.screen->init(false);
    CHECK(gangs.Gang_Gets_Girls() == 30);
    CHECK(gangs.Gang_Gets_Items() == 50);
    CHECK(gangs.Gang_Gets_Beast() == 20);
    ui.save("gangs_loot");
}

TEST_CASE("gangs: the plan of a heist: the target and the order to strike") {
    sGangsUi ui(1024, 768, "Default");
    if (!ui.ok) return;
    auto& plan = g_Game->gang_manager().heist();
    g_Game->gang_manager().GetGang(0)->m_MissionID = MISS_HEIST;
    ui.screen->init(false);
    CHECK(gang_mission_notes(MISS_HEIST).find("merchant") != std::string::npos);
    ui.save("gangs_heist");
    auto pick = [&](int option) {
        auto* button = ui.screen->GetWidget(ui.screen->heist_button_id());
        ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
        REQUIRE(ui.top() != "Gangs");
        if (option == 0) ui.save("gangs_heist_plan");
        for (int i = 0; i <= option; ++i) ui.press(SDLK_DOWN);     // nothing is chosen at first
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        CHECK(ui.top() == "Gangs");
    };
    pick(0);
    CHECK(plan.strike_when_ready());
    // the first two are the orders they do not have, then the targets
    pick(4);
    CHECK(plan.target() == 2);
    pick(6);
    CHECK(plan.target() == 2);
    CHECK(plan.strike_when_ready());
    pick(0);
    CHECK(plan.when() == heist::EWhen::TOURNAMENT);
    ui.save("gangs_heist_tournament");
    CHECK(gang_mission_notes(MISS_HEIST).find("They strike at the tournament in 12 weeks.") != std::string::npos);
    pick(1);
    CHECK(plan.when() == heist::EWhen::HOLD);
}
