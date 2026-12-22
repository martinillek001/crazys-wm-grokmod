/*
 * Tests for the items screen: the card of the selected item compares the girl's values now and after, says what
 * giving or taking it does to her, the filter shows how many kinds of items each owner has, items can be dragged
 * from one side to the other, and nothing on the screen overlaps. Drawing uses SDL's "dummy" video driver, so it
 * needs neither a display nor a graphics card. If the video cannot be initialized, the tests do nothing. If the
 * environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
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
#include "cGold.h"
#include "cInventory.h"
#include "cShop.h"
#include "Inventory.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cGirlSheet.h"
#include "screens/cHud.h"
#include "screens/cItemCard.h"
#include "screens/cKitPainter.h"
#include "screens/cScreenItemManagement.h"
#include "widgets/cButton.h"
#include "widgets/cCheckBox.h"
#include "widgets/cListBox.h"
#include "widgets/cTextItem.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    using Side = cScreenItemManagement::Side;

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
        girl->set_stat(STAT_HAPPINESS, 50);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    /// A game with a brothel and two girls; you have three pieces of underwear, Ivy wears a nose ring.
    struct sItemsUi {
        explicit sItemsUi(int width = 1920, int height = 1080, const char* theme_name = "Default") :
            width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
            ivy = make_girl("Ivy", "Thorne");
            ivy->set_stat(STAT_CHARISMA, 40);
            ivy->set_stat(STAT_BEAUTY, 98);
            brothel->add_girl(ivy);
            mela = make_girl("Mela", "Ross");
            brothel->add_girl(mela);

            underwear = g_Game->inventory_manager().GetItem("Adorable Underwear");
            ring = g_Game->inventory_manager().GetItem("Nose Ring");
            REQUIRE(underwear);
            REQUIRE(ring);
            // you start with some items; start with only the underwear
            std::vector<const sInventoryItem*> own;
            for (const auto& entry : g_Game->player().inventory().all_items()) own.push_back(entry.first);
            for (const auto* item : own) g_Game->player().remove_item(item, 10000);
            g_Game->player().add_item(underwear, 3);
            ivy->add_item(ring);
            ivy->equip(ring, true);
            g_Game->gold().cheat();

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
            auto made = std::make_shared<cScreenItemManagement>();
            made->set_name("Item Management");
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Item Management");
            window_manager().UpdateCurrent();
            // the filter is remembered between visits (and so between tests): show everything
            screen->SetSelectedItemInList(screen->filter_list_id(), 0, true, true);
            ok = true;
        }
        ~sItemsUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        const sItemTransferSide& side(Side which) { return screen->side(which); }
        IListBox& items(Side which) { return *screen->GetListBox(side(which).items_id); }
        void select_owner(Side which, int owner) {
            side(which).owners_list->SetSelectedID(owner, true, true);
            window_manager().UpdateCurrent();
        }
        int item_id(Side which, const sInventoryItem* item) {
            const auto& list = side(which).items;
            for (int i = 0; i < (int)list.size(); ++i) {
                if (list[i] == item) return i;
            }
            return -1;
        }
        void select_item(Side which, const sInventoryItem* item) {
            int id = item_id(which, item);
            REQUIRE(id >= 0);
            screen->SetSelectedItemInList(side(which).items_id, id, true, true);
            window_manager().UpdateCurrent();
        }

        const sSheetPage& card() {
            REQUIRE(screen->card().Sheet().pages.size() == 1);
            return screen->card().Sheet().pages[0];
        }
        const sSheetSection* section(const std::string& title) {
            for (const auto& s : card().sections) {
                if (s.title == title) return &s;
            }
            return nullptr;
        }
        static const sSheetRow* row(const sSheetSection* s, const std::string& label) {
            if (!s) return nullptr;
            for (const auto& r : s->rows) {
                if (r.label == label) return &r;
            }
            return nullptr;
        }
        static std::string value(const sSheetSection* s, const std::string& label) {
            const sSheetRow* r = row(s, label);
            return r ? r->value : "<none>";
        }
        bool has_chip(const std::string& text) {
            for (const auto& chip : card().sections.at(0).chips) {
                if (chip.label == text) return true;
            }
            return false;
        }

        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(int x, int y) {
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        void click_widget(int id) {
            cUIWidget* w = screen->GetWidget(id);
            REQUIRE(w);
            REQUIRE_FALSE(w->IsHidden());
            REQUIRE_FALSE(w->IsDisabled());
            click(w->GetXPos() + w->GetWidth() / 2, w->GetYPos() + w->GetHeight() / 2);
        }
        SDL_Point item_point(Side which, const sInventoryItem* item) {
            SDL_Rect cell = items(which).GetCellRect(item_id(which, item), "Name");
            REQUIRE(cell.w > 0);
            return SDL_Point{cell.x + cell.w / 3, cell.y + cell.h / 2};
        }
        /// Presses the mouse at `from`, moves it to `to` in a few steps, and, if `release`, lets go there.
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
        /// The visible widgets the player reads or uses, as shown.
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

        int width;
        int height;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        std::shared_ptr<sGirl> ivy;
        std::shared_ptr<sGirl> mela;
        const sInventoryItem* underwear = nullptr;
        const sInventoryItem* ring = nullptr;
        CGraphics gfx;
        bool ok = false;
        cScreenItemManagement* screen = nullptr;
    };

    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
    bool inside(const SDL_Rect& outer, const SDL_Rect& r) {
        return r.x >= outer.x && r.y >= outer.y && r.x + r.w <= outer.x + outer.w && r.y + r.h <= outer.y + outer.h;
    }
}

TEST_CASE("items: the card compares her values now and after she puts it on, and what the gift does") {
    sItemsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.side(Side::Left).selected_owner == 0);      // you
    REQUIRE(ui.side(Side::Right).selected_owner == 1);     // the shop
    ui.select_owner(Side::Right, ui.screen->owner_index(ui.ivy));
    ui.select_item(Side::Left, ui.underwear);
    CHECK(ui.card().name == "Adorable Underwear");
    CHECK(ui.has_chip("Underwear"));
    CHECK(ui.has_chip("Shop, rare"));
    const sSheetSection* facts = &ui.card().sections.at(0);
    CHECK(sItemsUi::value(facts, "Price") == "800 gold");
    CHECK(sItemsUi::value(facts, "You have") == "3");

    const sSheetSection* effects = ui.section("If Ivy puts it on");
    REQUIRE(effects);
    // +4 from the item and +10 from the trait Cute that it gives her
    REQUIRE_FALSE(ui.ivy->has_active_trait("Cute"));
    CHECK(sItemsUi::value(effects, "Charisma") == "40 \xE2\x86\x92 54");
    CHECK(sItemsUi::row(effects, "Charisma")->tooltip == "Charisma: +4 from the item, +10 from Cute.");
    // as far as it goes: 98 + 3 + 5 is 100
    CHECK(sItemsUi::value(effects, "Beauty") == "98 \xE2\x86\x92 100");
    CHECK(sItemsUi::row(effects, "Charisma")->tone == ESheetTone::GOOD);
    CHECK(sItemsUi::row(effects, "Age") == nullptr);       // the underwear does not touch her age
    CHECK(sItemsUi::value(effects, "Gains trait") == "Cute");
    CHECK_FALSE(sItemsUi::row(effects, "Gains trait")->tooltip.empty());

    // older is neither good nor bad
    const sInventoryItem* ring = g_Game->inventory_manager().GetItem("Ring of the MILF");
    REQUIRE(ring);
    g_Game->player().add_item(ring, 1);
    ui.screen->init(true);
    ui.select_item(Side::Left, ring);
    const sSheetSection* older = ui.section("If Ivy puts it on");
    REQUIRE(older);
    REQUIRE(sItemsUi::row(older, "Age"));
    CHECK(sItemsUi::row(older, "Age")->tone == ESheetTone::NEUTRAL);
    ui.select_item(Side::Left, ui.underwear);

    // 800 gold with badness 18: 80 gold of value, 1 happiness
    const sSheetSection* gift = ui.section("Giving it to Ivy");
    REQUIRE(gift);
    CHECK(sItemsUi::value(gift, "Happiness") == "+1");
    CHECK(sItemsUi::value(gift, "Love") == "+2");
    CHECK(sItemsUi::value(gift, "Obedience") == "+2");
    CHECK(ui.section("Description"));
    CHECK(ui.section("Taking it from Ivy") == nullptr);
    ui.save("items_card_preview");

    // the card shows the right values without changing her
    CHECK(ui.ivy->get_stat(STAT_CHARISMA) == 40);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 0);

    // after a good gift this week, there is no obedience for the next one
    ui.ivy->m_ObedienceTracker.Rewarded = true;
    ui.select_item(Side::Left, ui.underwear);
    ui.screen->on_select_item(Side::Left, ui.item_id(Side::Left, ui.underwear));
    CHECK(sItemsUi::row(ui.section("Giving it to Ivy"), "Obedience") == nullptr);
}

TEST_CASE("items: a worn item shows what it adds now, and what taking it away does to her") {
    sItemsUi ui;
    if (!ui.ok) return;
    ui.select_owner(Side::Right, ui.screen->owner_index(ui.ivy));
    ui.select_item(Side::Right, ui.ring);
    CHECK(ui.card().name == "Nose Ring");
    CHECK(ui.has_chip("Worn"));
    CHECK(sItemsUi::value(&ui.card().sections.at(0), "She has") == "1");
    const sSheetSection* effects = ui.section("Ivy wears it");
    REQUIRE(effects);
    const sSheetRow* bdsm = sItemsUi::row(effects, "BDSM");
    REQUIRE(bdsm);
    CHECK(bdsm->value.find("+2") == 0);
    CHECK(bdsm->value.find("now " + std::to_string(ui.ivy->get_skill(SKILL_BDSM))) != std::string::npos);
    CHECK(bdsm->tooltip.find("The item adds +2 BDSM.") == 0);
    // she dislikes the ring (badness 21): taking it makes her happier
    const sSheetSection* take = ui.section("Taking it from Ivy");
    REQUIRE(take);
    CHECK(sItemsUi::value(take, "Happiness") == "+5");
    CHECK(ui.section("Giving it to Ivy") == nullptr);
    ui.save("items_card_worn");

    // the table says what she wears
    auto& list = ui.items(Side::Right);
    CHECK(list.NumItems() == 1);
}

TEST_CASE("items: moving an item to her and putting it on; the card follows") {
    sItemsUi ui;
    if (!ui.ok) return;
    ui.select_owner(Side::Right, ui.screen->owner_index(ui.ivy));
    ui.select_item(Side::Left, ui.underwear);
    ui.click_widget(ui.side(Side::Right).shift_id);     // "Move right"
    CHECK(g_Game->player().inventory().get_num_items(ui.underwear) == 2);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);

    ui.select_item(Side::Right, ui.underwear);
    REQUIRE(ui.section("If Ivy puts it on"));
    CHECK(sItemsUi::value(ui.section("If Ivy puts it on"), "Charisma") == "40 \xE2\x86\x92 54");
    CHECK(sItemsUi::value(ui.section("Taking it from Ivy"), "Happiness") == "\xE2\x88\x92" "1");
    ui.click_widget(ui.side(Side::Right).equip_id);      // "Put on / Use"
    CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 1);
    REQUIRE(ui.section("Ivy wears it"));
    // the preview was right
    CHECK(ui.ivy->get_stat(STAT_CHARISMA) == 54);
    CHECK(sItemsUi::value(ui.section("Ivy wears it"), "Charisma") == "+4  \xC2\xB7  now 54");
    CHECK(ui.has_chip("Worn"));
    // what is worn can be taken off, and nothing more can be put on
    CHECK_FALSE(ui.screen->GetWidget(ui.side(Side::Right).unequip_id)->IsHidden());
    CHECK(ui.screen->GetWidget(ui.side(Side::Right).equip_id)->IsHidden());
}

TEST_CASE("items: an item dragged to the other side moves there, to the owner it is dropped on") {
    sItemsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.side(Side::Right).selected_owner == 1);     // the shop
    // a click is not a drag: it selects and moves nothing
    SDL_Point from = ui.item_point(Side::Left, ui.underwear);
    ui.click(from.x, from.y);
    CHECK(g_Game->player().inventory().get_num_items(ui.underwear) == 3);
    CHECK(ui.card().name == "Adorable Underwear");

    // dragged on the shop's items: sold, like with the Move button
    long gold = g_Game->gold().ival();
    cUIWidget* shop_items = ui.screen->GetWidget(ui.side(Side::Right).items_id);
    SDL_Point to{shop_items->GetXPos() + shop_items->GetWidth() / 2, shop_items->GetYPos() + shop_items->GetHeight() - 20};
    ui.drag(from, to, false);
    CHECK(ui.screen->dragging());
    ui.save("items_drag");
    window_manager().OnMouseClick(to.x, to.y, false);
    window_manager().UpdateCurrent();
    CHECK_FALSE(ui.screen->dragging());
    CHECK(g_Game->player().inventory().get_num_items(ui.underwear) == 2);
    CHECK(g_Game->gold().ival() > gold);

    // dropped on Ivy in the owners on the right: she gets it
    from = ui.item_point(Side::Left, ui.underwear);
    SDL_Rect ivy_row = ui.side(Side::Right).owners_list->GetCellRect(ui.screen->owner_index(ui.ivy), "Name");
    REQUIRE(ivy_row.w > 0);
    ui.drag(from, SDL_Point{ivy_row.x + 30, ivy_row.y + ivy_row.h / 2});
    CHECK(ui.side(Side::Right).selected_owner == ui.screen->owner_index(ui.ivy));
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
    CHECK(g_Game->player().inventory().get_num_items(ui.underwear) == 1);

    // dropped back on its own side: nothing moves
    from = ui.item_point(Side::Left, ui.underwear);
    cUIWidget* own_items = ui.screen->GetWidget(ui.side(Side::Left).items_id);
    ui.drag(from, SDL_Point{own_items->GetXPos() + 40, own_items->GetYPos() + own_items->GetHeight() - 10});
    CHECK(g_Game->player().inventory().get_num_items(ui.underwear) == 1);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
}

TEST_CASE("items: the filter shows one kind of item, and how many of that kind each owner has") {
    sItemsUi ui;
    if (!ui.ok) return;
    ui.select_owner(Side::Right, ui.screen->owner_index(ui.ivy));
    CHECK(ui.side(Side::Left).items.size() == 1);
    CHECK(ui.side(Side::Right).items.size() == 1);
    ui.screen->SetSelectedItemInList(ui.screen->filter_list_id(), sInventoryItem::Ring, true, true);
    CHECK(ui.side(Side::Left).items.empty());
    REQUIRE(ui.side(Side::Right).items.size() == 1);
    CHECK(ui.side(Side::Right).items[0] == ui.ring);
    ui.save("items_filter");
    ui.screen->SetSelectedItemInList(ui.screen->filter_list_id(), 0, true, true);
    CHECK(ui.side(Side::Left).items.size() == 1);
}

TEST_CASE("items: the lists, buttons and the card do not overlap") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1920, 1080, "Default"}, sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"},
                               sSize{1024, 768, "Default"}}) {
        sItemsUi ui(w, h, theme);
        if (!ui.ok) return;
        INFO(w << "x" << h << " " << theme);
        ui.select_owner(Side::Right, ui.screen->owner_index(ui.ivy));
        ui.select_item(Side::Right, ui.ring);
        ui.draw();      // the card takes the place of the description text, which it hides
        auto found = ui.widgets();
        CHECK(found.size() > 12);
        for (size_t a = 0; a < found.size(); ++a) {
            for (size_t b = a + 1; b < found.size(); ++b) {
                INFO(found[a].first << " and " << found[b].first);
                CHECK_FALSE(overlap(found[a].second, found[b].second));
            }
            INFO(found[a].first);
            CHECK(inside(SDL_Rect{0, kit_theme().hud_height(), w, h - kit_theme().hud_height()}, found[a].second));
        }
        CHECK(ui.screen->card().Area().w > 0);
        for (const auto& widget : found) {
            const SDL_Rect& r = widget.second;
            const SDL_Rect& card = ui.screen->card().Area();
            INFO(widget.first << " at " << r.x << "," << r.y << " " << r.w << "x" << r.h << "; the card at " << card.x
                 << "," << card.y << " " << card.w << "x" << card.h);
            CHECK_FALSE(overlap(ui.screen->card().Area(), widget.second));
        }
        ui.save(std::string("items_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}
