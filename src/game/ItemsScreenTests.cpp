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

// The items screen: the card of the chosen item compares her values now and after, and says what giving or taking it
// does to her; buying, selling, giving, putting on and taking off, by buttons, keys and by dragging.

#include "doctest.h"
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include "PageProbe.h"
#include "ScreenTestGame.h"
#include "IGame.h"
#include "Inventory.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "cInventory.h"
#include "cShop.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "interface/cRmlUi.h"
#include "screens/cScreenItemManagement.h"

extern bool g_AllTogle;

namespace {
    class Screen : public cScreenItemManagement {
    public:
        void look_at(const std::shared_ptr<sGirl>& girl) { set_active_girl(girl); }
    };

    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) { SetHasHud(true); }
        void process() override {}
    };

    /// Two girls; you have three pieces of underwear, Ivy wears a nose ring.
    struct sItemsUi : test_game::sScreens {
        explicit sItemsUi(int width = 1920, int height = 1080, bool with_girls = true) : sScreens(width, height) {
            if (!ok) return;
            cRmlUi::set_animated(false);
            g_Game->gold().misc_credit(50000);
            underwear = g_Game->inventory_manager().GetItem("Adorable Underwear");
            ring = g_Game->inventory_manager().GetItem("Nose Ring");
            REQUIRE(underwear);
            REQUIRE(ring);
            std::vector<const sInventoryItem*> own;
            for (const auto& entry : g_Game->player().inventory().all_items()) own.push_back(entry.first);
            for (const auto* item : own) g_Game->player().remove_item(item, 10000);
            g_Game->player().add_item(underwear, 3);
            if (with_girls) {
                ivy = add("Ivy", "Thorne");
                ivy->set_stat(STAT_CHARISMA, 40);
                ivy->set_stat(STAT_BEAUTY, 98);
                ivy->add_item(ring);
                ivy->equip(ring, true);
                mela = add("Mela", "Ross");
            }
            window_manager().SetActiveBuilding(game.brothel);
            window_manager().add_window(std::make_shared<cEmptyScreen>("Player's Office"));
            screen = std::make_shared<Screen>();
            screen->SetHasHud(true);
            window_manager().add_window(screen);
        }
        std::shared_ptr<sGirl> add(const char* first, const char* last) {
            auto girl = std::make_shared<sGirl>(false);
            girl->SetName(first, "", last);
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_HAPPINESS, 50);
            girl->set_stat(STAT_TIREDNESS, 0);
            game.brothel->add_girl(girl);
            return girl;
        }
        test_game::cPageProbe see() {
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Item Management");
            window_manager().UpdateCurrent();
            return test_game::cPageProbe(screen->page());
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        /// What she says about a gift.
        void read() { for (int i = 0; i < 5 && top() != "Item Management"; ++i) read_message(); }
        int yours(const sInventoryItem* item) { return g_Game->player().inventory().get_num_items(item); }
        static std::string deed(int number) { return "#deed-" + std::to_string(number); }

        std::shared_ptr<sGirl> ivy, mela;
        const sInventoryItem* underwear = nullptr;
        const sInventoryItem* ring = nullptr;
        std::shared_ptr<Screen> screen;
    };
    enum { WEAR, TAKE_OFF, GIVE, BUY, BUY_10, TAKE_BACK, SELL, SELL_10, SELL_ALL };

    bool inside(const SDL_Rect& a, const SDL_Rect& b) {
        return a.w > 0 && a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
    }
    bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

TEST_CASE("items: the table and the card fit the screen") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1366, 768}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sItemsUi ui(width, height);
        if (!ui.ok) return;
        int number = 0;
        for (const char* name : {"Long Sword", "Apple Tart", "Ring of the MILF", "Cat", "Silken Dress", "Dancer Slippers"}) {
            if (const auto* item = g_Game->inventory_manager().GetItem(name)) g_Game->player().add_item(item, ++number * 3);
        }
        auto page = ui.see();
        CHECK(page.text("#source-0").rfind("Your items", 0) == 0);
        CHECK(page.text("#source-2") == "Ivy's items1");
        CHECK(page.text("#row-0 .name") == "Adorable Underwear");
        CHECK(page.text("#what .title") == "Adorable Underwear");
        ui.save("items");
        const SDL_Rect card = page.area("#card"), list = page.area("#list");
        CHECK(list.x + list.w <= card.x);
        CHECK(card.x + card.w <= width);
        for (const char* part : {"#girl", "#next", "#worn", "#what", "#deed-0", "#deed-2", "#deed-6", "#deed-8"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), card));
        }
        CHECK(page.area("#what").h > height / 4);
        CHECK(page.area("#what").y + page.area("#what").h <= page.area("#deed-0").y);
        for (const char* part : {"#back", "#sources", "#search", "#groups", "#group-6", "#row-0", "#row-0 .c-price", "#foot"}) {
            CAPTURE(part);
            CHECK(inside(page.area(part), list));
        }
        CHECK(page.area("#search").w > width / 15);
        for (const char* cell : {".c-effects", ".c-count", ".c-price"}) {
            CHECK(std::abs(page.area(std::string(".heads ") + cell).x - page.area(std::string("#row-0 ") + cell).x) <= 2);
        }
        page.click("#source-1");
        ui.save("items_shop");
        CHECK(ui.screen->source() == Screen::SHOP);
        CHECK(inside(page.area("#deed-3"), card));
        page.click("#source-2");
        ui.save("items_her");
        CHECK(page.text("#row-0 .type") == "Ring \xC2\xB7 Worn");
        for (int button : {TAKE_OFF, TAKE_BACK, SELL}) CHECK(inside(page.area(ui.deed(button)), card));
    }
}

TEST_CASE("items: the card compares her values now and after, and what the gift does") {
    sItemsUi ui;
    if (!ui.ok) return;
    REQUIRE_FALSE(ui.ivy->has_active_trait("Cute"));
    auto page = ui.see();
    std::string facts = page.text("#part-0");
    CHECK(has(facts, "Price800 gold"));
    CHECK(has(facts, "You have3"));
    CHECK(has(page.text("#part-1"), "If Ivy puts it on"));
    // +4 from the item and +10 from the trait Cute that it gives her; 98 + 3 + 5 is 100
    CHECK(has(page.text("#part-1"), "Charisma40 \xE2\x86\x92 54"));
    CHECK(has(page.text("#part-1"), "Beauty98 \xE2\x86\x92 100"));
    CHECK(has(page.text("#part-1"), "Gains traitCute"));
    CHECK(has(page.text("#part-2"), "Giving it to Ivy"));
    CHECK(has(page.text("#part-2"), "Love+2"));
    CHECK(has(page.text("#part-2"), "Obedience+2"));
    // it only shows it
    CHECK(ui.ivy->get_stat(STAT_CHARISMA) == 40);

    // for the next girl
    ui.press(SDLK_D);
    CHECK(ui.screen->girl() == ui.mela);
    CHECK(has(page.text("#part-1"), "If Mela puts it on"));
    ui.press(SDLK_A);
    page.click("#girl");
    CHECK(page.shown("#girl-1"));
    ui.save("items_girls");
    page.click("#girl-1");
    CHECK(ui.screen->girl() == ui.mela);
    CHECK_FALSE(page.shown("#girl-1"));
    page.click("#previous");

    // what she wears; a click shows it
    page.click("#worn-0");
    CHECK(ui.screen->source() == Screen::HER);
    CHECK(page.text("#what .title") == "Nose Ring");
    CHECK(has(page.text("#part-1"), "Ivy wears it"));
    CHECK(has(page.text("#part-2"), "Taking it from Ivy"));
    CHECK(has(page.text("#part-2"), "Happiness+5"));
}

TEST_CASE("items: give, put on, take off, take back and sell") {
    sItemsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    page.click(ui.deed(GIVE));
    ui.read();
    CHECK(ui.yours(ui.underwear) == 2);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
    CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 0);

    ui.press(SDLK_3);
    REQUIRE(ui.screen->source() == Screen::HER);
    page.click("#row-0 .name");
    CHECK(page.text("#what .title") == "Adorable Underwear");
    CHECK_FALSE(page.shown(ui.deed(TAKE_OFF)));
    page.click(ui.deed(WEAR));
    CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 1);
    CHECK(ui.ivy->get_stat(STAT_CHARISMA) == 54);       // as the card said
    CHECK_FALSE(page.shown(ui.deed(WEAR)));
    ui.press(SDLK_E);
    CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 0);
    ui.press(SDLK_B);
    CHECK(ui.yours(ui.underwear) == 3);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 0);
    // the next item is chosen
    CHECK(page.text("#what .title") == "Nose Ring");

    // at once: she gets it and puts it on
    ui.press(SDLK_1);
    ui.press(SDLK_RETURN);
    ui.read();
    CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 1);

    // what she wears of this kind makes room
    const sInventoryItem* other = nullptr;
    for (const auto& entry : g_Game->shop().GetInventory().all_items()) if (entry.first->m_Type == sInventoryItem::Underwear && entry.first != ui.underwear) other = entry.first;
    if (!other) other = g_Game->inventory_manager().GetItem("Plain Underwear");
    if (other) {
        g_Game->player().add_item(other, 1);
        ui.screen->init(true);
        page.click("#row-" + std::string(other->m_Name < ui.underwear->m_Name ? "0" : "1") + " .name");
        CHECK(has(page.text("#part-1"), "She takes off Adorable Underwear for it"));
        page.click(ui.deed(WEAR));
        ui.read();
        CHECK(ui.ivy->inventory().num_equipped(other) == 1);
        CHECK(ui.ivy->inventory().num_equipped(ui.underwear) == 0);
        CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
    }

    const int gold = g_Game->gold().ival();
    REQUIRE(ui.yours(ui.underwear) == 2);
    ui.press(SDLK_DELETE);
    CHECK(ui.yours(ui.underwear) == 1);
    CHECK(g_Game->gold().ival() > gold);
    g_Game->player().add_item(ui.underwear, 30);
    ui.screen->init(true);
    page.click(ui.deed(SELL_10));
    CHECK(ui.yours(ui.underwear) == 21);
    page.click(ui.deed(SELL_ALL));
    CHECK(ui.yours(ui.underwear) == 0);
    CHECK(page.shown("#nobody"));
    CHECK(page.shown("#empty"));
    for (auto key : {SDLK_UP, SDLK_DOWN, SDLK_RETURN, SDLK_E, SDLK_G, SDLK_B, SDLK_DELETE}) ui.press(key);
    CHECK(ui.top() == "Item Management");
}

TEST_CASE("items: the shop") {
    sItemsUi ui;
    if (!ui.ok) return;
    g_Game->shop().AddItem(ui.underwear, 12);
    Screen::show_shop_next();
    auto page = ui.see();
    REQUIRE(ui.screen->source() == Screen::SHOP);
    page.click("#search");
    window_manager().OnTextInput("adorable under");
    window_manager().UpdateCurrent();
    ui.press(SDLK_RETURN);
    REQUIRE(page.text("#what .title") == "Adorable Underwear");
    const int gold = g_Game->gold().ival();
    page.click(ui.deed(BUY));
    CHECK(ui.yours(ui.underwear) == 4);
    CHECK(gold - g_Game->gold().ival() == ui.underwear->m_Cost);
    page.click(ui.deed(BUY_10));
    CHECK(ui.yours(ui.underwear) == 14);
    page.click(ui.deed(GIVE));
    ui.read();
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);

    g_Game->shop().AddItem(ui.underwear, 12);
    g_Game->gold().reset();
    g_Game->gold().misc_credit(ui.underwear->m_Cost - g_Game->gold().ival() - 1);
    ui.screen->init(true);
    CHECK(page.disabled(ui.deed(BUY)));
    ui.press(SDLK_B);
    CHECK(ui.yours(ui.underwear) == 14);
}

TEST_CASE("items: kinds, search, order and several at once") {
    sItemsUi ui;
    if (!ui.ok) return;
    g_Game->player().add_item(ui.ring, 7);
    auto page = ui.see();
    CHECK(page.text("#group-0") == "All2");
    CHECK(page.text("#group-2") == "Jewelry1");
    page.click("#group-2");
    CHECK_FALSE(page.shown("#row-0"));
    CHECK(page.text("#what .title") == "Nose Ring");
    ui.press(SDLK_R);
    CHECK(page.text("#what .title") == "Adorable Underwear");
    ui.press(SDLK_R);
    page.click(".heads .c-count");
    CHECK(page.area("#row-1").y < page.area("#row-0").y);
    page.click(".heads .by-name");
    CHECK(page.area("#row-0").y < page.area("#row-1").y);

    page.click("#all");
    CHECK(ui.screen->chosen().size() == 2);
    CHECK(page.text("#what .title") == "2 items");
    ui.save("items_many");
    page.click(ui.deed(GIVE));
    ui.read();
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
    CHECK(ui.ivy->inventory().get_num_items(ui.ring) == 2);
    CHECK(ui.screen->chosen().size() == 2);
}

TEST_CASE("items: an item is dragged to the girl or to a tab") {
    sItemsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    auto drag = [&](const std::string& from, const std::string& to, const char* shot = nullptr) {
        const SDL_Rect a = page.area(from), b = page.area(to);
        REQUIRE(a.w > 0);
        REQUIRE(b.w > 0);
        const int x = a.x + 15, y = a.y + a.h / 2, dx = b.x + b.w / 2 - x, dy = b.y + b.h / 2 - y;
        window_manager().UpdateMouseMovement(x, y);
        window_manager().OnMouseClick(x, y, true);
        for (int i = 1; i <= 4; ++i) window_manager().UpdateMouseMovement(x + dx * i / 4, y + dy * i / 4);
        CHECK(page.has_class(".screen", "dragging"));
        if (shot) ui.save(shot);
        window_manager().OnMouseClick(x + dx, y + dy, false);
        window_manager().UpdateCurrent();
        ui.read();
        CHECK_FALSE(page.has_class(".screen", "dragging"));
    };
    drag("#row-0 .c-item", "#card", "items_drag");
    CHECK(ui.yours(ui.underwear) == 2);
    CHECK(ui.ivy->inventory().get_num_items(ui.underwear) == 1);
    const int gold = g_Game->gold().ival();
    drag("#row-0 .c-item", "#source-1");
    CHECK(ui.yours(ui.underwear) == 1);
    CHECK(g_Game->gold().ival() > gold);
    // back on the table: nothing
    drag("#row-0 .c-item", "#foot");
    CHECK(ui.yours(ui.underwear) == 1);
    page.click("#source-2");
    drag("#row-0 .c-item", "#source-0");
    CHECK(ui.yours(ui.underwear) + ui.yours(ui.ring) == 2);
}

TEST_CASE("items: without girls, and from the details of a girl") {
    {
        sItemsUi ui(1920, 1080, false);
        if (!ui.ok) return;
        auto page = ui.see();
        CHECK(page.shown("#nogirl"));
        CHECK_FALSE(page.shown("#source-2"));
        CHECK_FALSE(page.shown(ui.deed(GIVE)));
        for (auto key : {SDLK_3, SDLK_A, SDLK_D, SDLK_RETURN, SDLK_E, SDLK_G}) ui.press(key);
        CHECK(ui.screen->source() == Screen::YOU);
        ui.save("items_nogirl");
        CHECK(ui.yours(ui.underwear) == 3);
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Player's Office");
    }
    sItemsUi ui;
    ui.screen->look_at(ui.mela);
    g_AllTogle = true;
    ui.see();
    CHECK(ui.screen->girl() == ui.mela);
    CHECK_FALSE(g_AllTogle);
}

TEST_CASE("items: a full store is quick") {
    sItemsUi ui;
    if (!ui.ok) return;
    std::vector<const sInventoryItem*> items;
    for (int i = 0; i < 2000 && items.size() < 300; ++i) {
        if (const auto* item = g_Game->inventory_manager().GetRandomItem()) {
            if (!ui.yours(item)) items.push_back(item);
            g_Game->player().add_item(item, 1);
        }
    }
    auto page = ui.see();
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    for (int i = 0; i < 5; ++i) {
        ui.press(SDLK_DOWN);
        window_manager().UpdateCurrent();
        window_manager().Draw();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start).count() / 5;
    MESSAGE("ms for a step in a list of " << items.size() << ": " << ms);
    CHECK(ms < 400);
}
