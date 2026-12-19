/*
 * Tests for the screen that moves girls between buildings: a building and its girls on each side with the same
 * columns, the Move buttons move the selected girls (the right ones, also in a sorted list) as far as there are free
 * rooms, girls can be dragged to the other side or onto a building there, and nothing on the screen overlaps. Drawing
 * uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be
 * initialized, the tests do nothing. If the environment variable WM_UI_SHOTS is set to a folder, screenshots are
 * written there.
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
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cHud.h"
#include "screens/cKitPainter.h"
#include "screens/cScreenTransfer.h"
#include "widgets/cButton.h"
#include "widgets/cListBox.h"
#include "widgets/cTextItem.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    using Side = cScreenTransfer::Side;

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

    std::shared_ptr<sGirl> make_girl(const char* first, const char* last) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(first, "", last);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 80);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    /// Three brothels: the Golden Rose with Ivy, Mela and Ada (its matron), the Silver Swan with Bea and two free
    /// rooms, and the Iron Gate, empty. The screen opens from the Golden Rose.
    struct sTransferUi {
        explicit sTransferUi(int width = 1920, int height = 1080, const char* theme_name = "Default") :
            width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            rose = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            rose->m_NumRooms = 20;
            rose->set_name("The Golden Rose");
            swan = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            swan->m_NumRooms = 3;
            swan->set_name("The Silver Swan");
            gate = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            gate->m_NumRooms = 10;
            gate->set_name("The Iron Gate");
            for (const char* name : {"Ivy", "Mela", "Ada"}) {
                auto girl = make_girl(name, "Thorne");
                girls.push_back(girl.get());
                rose->add_girl(girl);
            }
            ivy = girls[0];
            mela = girls[1];
            ada = girls[2];
            ada->m_DayJob = ada->m_NightJob = JOB_MATRON;
            mela->m_DayJob = JOB_WHOREBROTHEL;
            auto b = make_girl("Bea", "Vane");
            bea = b.get();
            swan->add_girl(b);

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load(theme_name);
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(rose);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Player's Office", "Girl Management"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenTransfer>();
            made->set_name("Transfer Screen");
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Transfer Screen");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sTransferUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        IListBox& girls_list(Side side) { return *screen->GetListBox(screen->girl_list_id(side)); }
        IListBox& buildings(Side side) { return *screen->GetListBox(screen->building_list_id(side)); }
        /// The row of a girl in a side's list (its id: her place in the building).
        int row_of(Side side, const sGirl* girl) {
            cBuilding* building = screen->getBuilding(screen->building(side));
            REQUIRE(building);
            int i = 0, found = -1;
            building->girls().visit([&](const sGirl& g) { if (&g == girl) found = i; ++i; });
            return found;
        }
        void select(Side side, std::vector<const sGirl*> chosen) {
            bool first = true;
            for (const sGirl* girl : chosen) {
                int row = row_of(side, girl);
                REQUIRE(row >= 0);
                screen->SetSelectedItemInList(screen->girl_list_id(side), row, true, first);
                first = false;
            }
            window_manager().UpdateCurrent();
        }
        std::vector<int> selected(Side side) {
            std::vector<int> rows;
            screen->ForAllSelectedItems(screen->girl_list_id(side), [&](int row) { rows.push_back(row); });
            std::sort(rows.begin(), rows.end());
            return rows;
        }

        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click_widget(int id) {
            cUIWidget* w = screen->GetWidget(id);
            REQUIRE(w);
            REQUIRE_FALSE(w->IsHidden());
            REQUIRE_FALSE(w->IsDisabled());
            int x = w->GetXPos() + w->GetWidth() / 2;
            int y = w->GetYPos() + w->GetHeight() / 2;
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        SDL_Point row_point(IListBox& list, int row) {
            SDL_Rect cell = list.GetCellRect(row, "Name");
            REQUIRE(cell.w > 0);
            return SDL_Point{cell.x + cell.w / 3, cell.y + cell.h / 2};
        }
        void drag(SDL_Point from, SDL_Point to, bool release = true) {
            move(from.x, from.y);
            window_manager().OnMouseClick(from.x, from.y, true);
            for (int step = 1; step <= 4; ++step) {
                move(from.x + (to.x - from.x) * step / 4, from.y + (to.y - from.y) * step / 4);
            }
            if (release) {
                window_manager().OnMouseClick(to.x, to.y, false);
                window_manager().UpdateCurrent();
            }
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
        std::vector<std::pair<std::string, SDL_Rect>> widgets() {
            std::vector<std::pair<std::string, SDL_Rect>> found;
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                cUIWidget* w = screen->GetWidget(i);
                if (!w || w->IsHidden()) continue;
                std::string kind;
                if (dynamic_cast<cButton*>(w)) kind = "button";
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
        cBuilding* rose = nullptr;
        cBuilding* swan = nullptr;
        cBuilding* gate = nullptr;
        std::vector<sGirl*> girls;
        sGirl* ivy = nullptr;
        sGirl* mela = nullptr;
        sGirl* ada = nullptr;
        sGirl* bea = nullptr;
        CGraphics gfx;
        bool ok = false;
        cScreenTransfer* screen = nullptr;
    };

    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
    bool inside(const SDL_Rect& outer, const SDL_Rect& r) {
        return r.x >= outer.x && r.y >= outer.y && r.x + r.w <= outer.x + outer.w && r.y + r.h <= outer.y + outer.h;
    }
}

TEST_CASE("transfer: the building in use on the left, another on the right, with the same columns") {
    sTransferUi ui;
    if (!ui.ok) return;
    CHECK(ui.screen->getBuilding(ui.screen->building(Side::Left)) == ui.rose);
    CHECK(ui.screen->getBuilding(ui.screen->building(Side::Right)) == ui.swan);
    CHECK(ui.screen->building_index(ui.gate) >= 0);
    CHECK(ui.buildings(Side::Left).NumItems() == 3);
    CHECK(ui.girls_list(Side::Left).NumItems() == 3);
    CHECK(ui.girls_list(Side::Right).NumItems() == 1);
    CHECK(ui.girls_list(Side::Left).GetColumnNames() == ui.girls_list(Side::Right).GetColumnNames());
    CHECK(ui.girls_list(Side::Left).GetColumnNames().size() == 9);
    CHECK(ui.buildings(Side::Left).GetColumnNames() == std::vector<std::string>{"Name", "Girls", "Free"});
    // a girl is selected on each side, so both buttons work
    CHECK_FALSE(ui.screen->GetWidget(ui.screen->move_button(Side::Left))->IsDisabled());
    CHECK_FALSE(ui.screen->GetWidget(ui.screen->move_button(Side::Right))->IsDisabled());
    ui.save("transfer_screen");
}

TEST_CASE("transfer: Move right moves the selected girls, the right ones also in a sorted list") {
    sTransferUi ui;
    if (!ui.ok) return;
    // sorted by name, from Z to A: Mela, Ivy, Ada
    dynamic_cast<cListBox&>(ui.girls_list(Side::Left)).SortByColumn("Name", true);
    ui.select(Side::Left, {ui.ivy, ui.ada});
    REQUIRE(ui.selected(Side::Left).size() == 2);
    ui.click_widget(ui.screen->move_button(Side::Left));
    CHECK(ui.ivy->m_Building == ui.swan);
    CHECK(ui.ada->m_Building == ui.swan);
    CHECK(ui.mela->m_Building == ui.rose);
    CHECK(ui.mela->m_DayJob == JOB_WHOREBROTHEL);
    // who moves starts resting there
    CHECK(ui.ada->m_DayJob == JOB_RESTING);
    CHECK(ui.ada->m_NightJob == JOB_RESTING);
    CHECK(ui.rose->num_girls() == 1);
    CHECK(ui.swan->num_girls() == 3);
    // the girls who moved are selected where they are now
    CHECK(ui.selected(Side::Right) == (std::vector<int>{ui.row_of(Side::Right, ui.ivy), ui.row_of(Side::Right, ui.ada)}));
    // the Silver Swan is full now: the numbers in the building list follow
    ui.save("transfer_moved");
}

TEST_CASE("transfer: a building that is full takes as many girls as fit") {
    sTransferUi ui;
    if (!ui.ok) return;
    ui.select(Side::Left, {ui.ivy, ui.mela, ui.ada});
    ui.click_widget(ui.screen->move_button(Side::Left));
    CHECK(ui.swan->num_girls() == 3);
    CHECK(ui.rose->num_girls() == 1);
    // nothing more fits
    ui.select(Side::Left, {ui.girls[0]->m_Building == ui.rose ? ui.girls[0] :
                           ui.girls[1]->m_Building == ui.rose ? ui.girls[1] : ui.girls[2]});
    ui.click_widget(ui.screen->move_button(Side::Left));
    CHECK(ui.swan->num_girls() == 3);
    CHECK(ui.rose->num_girls() == 1);
}

TEST_CASE("transfer: girls dragged to the other side move there, or to the building they are dropped on") {
    sTransferUi ui;
    if (!ui.ok) return;
    // a click is not a drag
    SDL_Point from = ui.row_point(ui.girls_list(Side::Left), ui.row_of(Side::Left, ui.ivy));
    ui.move(from.x, from.y);
    window_manager().OnMouseClick(from.x, from.y, true);
    window_manager().OnMouseClick(from.x, from.y, false);
    CHECK(ui.ivy->m_Building == ui.rose);
    CHECK(ui.selected(Side::Left) == std::vector<int>{ui.row_of(Side::Left, ui.ivy)});

    // dragged on the girls on the right
    cUIWidget* right = ui.screen->GetWidget(ui.screen->girl_list_id(Side::Right));
    SDL_Point to{right->GetXPos() + right->GetWidth() / 2, right->GetYPos() + right->GetHeight() - 40};
    ui.drag(from, to, false);
    CHECK(ui.screen->dragging());
    ui.save("transfer_drag");
    window_manager().OnMouseClick(to.x, to.y, false);
    window_manager().UpdateCurrent();
    CHECK_FALSE(ui.screen->dragging());
    CHECK(ui.ivy->m_Building == ui.swan);

    // dropped on the Iron Gate in the building list on the right: the right side shows it, and she is there
    from = ui.row_point(ui.girls_list(Side::Left), ui.row_of(Side::Left, ui.mela));
    SDL_Point gate = ui.row_point(ui.buildings(Side::Right), ui.screen->building_index(ui.gate));
    ui.drag(from, gate);
    CHECK(ui.mela->m_Building == ui.gate);
    CHECK(ui.screen->getBuilding(ui.screen->building(Side::Right)) == ui.gate);

    // dropped back on its own side: nothing moves
    from = ui.row_point(ui.girls_list(Side::Left), ui.row_of(Side::Left, ui.ada));
    cUIWidget* left = ui.screen->GetWidget(ui.screen->girl_list_id(Side::Left));
    ui.drag(from, SDL_Point{left->GetXPos() + 40, left->GetYPos() + left->GetHeight() - 20});
    CHECK(ui.ada->m_Building == ui.rose);
}

TEST_CASE("transfer: the lists, buttons and the colour key do not overlap") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1920, 1080, "Default"}, sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"},
                               sSize{1024, 768, "Light-4-3"}}) {
        sTransferUi ui(w, h, theme);
        if (!ui.ok) return;
        INFO(w << "x" << h << " " << theme);
        ui.draw();      // the colour key takes the place of its text, which it hides
        auto found = ui.widgets();
        CHECK(found.size() >= 12);
        for (size_t a = 0; a < found.size(); ++a) {
            for (size_t b = a + 1; b < found.size(); ++b) {
                INFO(found[a].first << " and " << found[b].first);
                CHECK_FALSE(overlap(found[a].second, found[b].second));
            }
            INFO(found[a].first);
            CHECK(inside(SDL_Rect{0, kit_theme().hud_height(), w, h - kit_theme().hud_height()}, found[a].second));
        }
        cUIWidget* legend = ui.screen->GetWidget(ui.screen->legend_id());
        SDL_Rect key{legend->GetXPos(), legend->GetYPos(), legend->GetWidth(), legend->GetHeight()};
        for (const auto& widget : found) {
            INFO(widget.first);
            CHECK_FALSE(overlap(key, widget.second));
        }
        ui.save(std::string("transfer_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}
