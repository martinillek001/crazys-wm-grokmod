/*
 * Tests for the look of lists and tables: the space for the state icons at the left of the rows, the headers above
 * their cells, hovering, sorting by a click on a header and the scrollbar. Drawing uses SDL's "dummy" video driver, so it
 * needs neither a display nor a graphics card. If the video cannot be initialized, the tests do nothing. If the
 * environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <cstdlib>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindowXML.h"
#include "interface/constants.h"
#include "widgets/cListBox.h"
#include "widgets/cScrollBar.h"

namespace {
    /// A screen with one table: eleven columns, sorting by a click on a header.
    class cTableScreen : public cInterfaceWindow {
    public:
        cTableScreen() : cInterfaceWindow("Table") {}
        void process() override {}
        void load(cWindowManager* root) override {
            cInterfaceWindow::load(root);
            list = AddListBox(32, 69, 1434, 889, 1, true, true, true, true, true, 17, 30);
            list->DefineColumns({"Name", "Health", "Happiness", "Obedience", "LegalStatus", "is_addict", "has_disease", "Duration", "Regime", "Tortured", "Reason"},
                                {"Girl Name", "Health", "Happy", "Obey", "Status", "Addict", "Disease", "Weeks In", "Regime", "Tortured", "Reason for Imprisonment"},
                                {0, 281, 351, 421, 491, 596, 701, 806, 911, 1016, 1121}, std::vector<bool>(11, false));
        }
        cListBox* list = nullptr;
    };

    struct sListUi {
        sListUi() {
            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", 1920, 1080, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            screen = std::make_shared<cTableScreen>();
            window_manager().add_window(screen);
            window_manager().PopAll();
            window_manager().push(screen->name());
            list = screen->list;
            ok = list != nullptr;
        }
        ~sListUi() {
            screen.reset();
            if (ok || list == nullptr) ShutdownInterface();
        }

        void fill(int rows) {
            list->Clear();
            const char* states[] = {"Order", "Chaos"};
            for (int i = 0; i < rows; ++i) {
                int color = i == 1 ? COLOR_WARNING : i == 2 ? COLOR_POSITIVE : i == 3 ? COLOR_ATTENTION
                          : i == 4 ? COLOR_EMPHASIS : COLOR_NEUTRAL;
                list->AddRow(i, [&](const std::string& column) -> FormattedCellData {
                    if (column == "Name") return mk_text("Prisoner " + std::to_string(i));
                    if (column == "Health") return mk_num(100 - i);
                    if (column == "Regime") return mk_text(states[i % 2]);
                    return mk_text("");
                }, color);
            }
        }
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(int x, int y) {
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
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
        std::shared_ptr<cTableScreen> screen;
        cListBox* list = nullptr;
    };
}

TEST_CASE("lists leave room for the state icons and keep the headers above their cells") {
    sListUi ui;
    if (!ui.ok) return;
    ui.fill(40);
    cListBox& list = *ui.list;
    CHECK(list.StateGutter() > 0);

    // the cells start after the space for the icons, and so do the headers
    SDL_Rect name = list.GetCellRect(0, "Name");
    REQUIRE(name.w > 0);
    CHECK(name.x + 3 >= list.GetXPos() + list.StateGutter());
    const sColumnData* column = list.ColumnAt(name.x + 4);
    REQUIRE(column);
    CHECK(column->name == "Name");
    SDL_Rect health = list.GetCellRect(0, "Health");
    REQUIRE(health.w > 0);
    const sColumnData* at_health = list.ColumnAt(health.x + 4);
    REQUIRE(at_health);
    CHECK(at_health->name == "Health");

    // a click on a row selects it; the mouse over another one marks it
    ui.click(name.x + 10, name.y + name.h / 2);
    CHECK(list.GetSelectedID() == 0);
    SDL_Rect other = list.GetCellRect(5, "Name");
    ui.move(other.x + 10, other.y + other.h / 2);
    CHECK(list.HoveredRow() == 5);
    ui.save("list_states");

    // a click on the Health header sorts by it, from the least
    const int header_y = list.GetYPos() + name.y - list.GetYPos() - name.h / 2;
    ui.click(health.x + 6, header_y);
    CHECK(list.m_SortedColumn == "Health");
    CHECK(list.GetCellRect(39, "Name").y < list.GetCellRect(0, "Name").y);

    // forty rows do not fit: the scrollbar is there
    CHECK_FALSE(list.m_ScrollBar->IsDisabled());
    ui.save("list_sorted_scroll");

    // three do: no scrollbar, and the rows take its place up to the right edge of the list
    ui.fill(3);
    window_manager().Draw();
    CHECK(list.m_ScrollBar->IsDisabled());
    SDL_Rect last = list.GetCellRect(2, "Name");
    ui.click(list.GetXPos() + list.GetWidth() - 6, last.y + last.h / 2);
    CHECK(list.GetSelectedID() == 2);
}
