#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "cGold.h"
#include "cInventory.h"
#include "cItemTransfer.h"
#include "TownDemand.h"
#include "cShop.h"
#include "cGirls.h"
#include "Inventory.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "traits/ITraitsCollection.h"

extern std::unique_ptr<IGame> g_Game;

namespace settings {
    extern const char* MONEY_SELL_ITEM;
}

using namespace item_transfer;

namespace {
    struct CapturingSink : public IMessageSink {
        std::vector<std::string> messages;
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string& text) override { messages.push_back(text); }
    };

    struct ShopGame {
        ShopGame() : sink(std::make_shared<CapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            ring = g_Game->inventory_manager().GetItem("Nose Ring");
            potion = g_Game->inventory_manager().GetItem("AIDS Cure");
            REQUIRE(ring != nullptr);
            REQUIRE(potion != nullptr);
            REQUIRE(ring->m_Cost > 0);
            REQUIRE(potion->m_Cost > 0);
            // The game starts with some gold and a few items, and the shop with whatever it has stocked. Start empty.
            g_Game->gold().misc_debit(g_Game->gold().ival());
            g_Game->player().remove_item(ring, 10000);
            g_Game->player().remove_item(potion, 10000);
            g_Game->shop().BuyItem(ring, 10000);
            g_Game->shop().BuyItem(potion, 10000);
        }

        ~ShopGame() {
            g_Game = std::move(previous);
        }

        void set_gold(long amount) {
            g_Game->gold().misc_debit(g_Game->gold().ival());
            g_Game->gold().misc_credit(amount);
            REQUIRE(g_Game->gold().ival() == amount);
        }

        double sell_factor() const {
            return g_Game->settings().get_percent(settings::MONEY_SELL_ITEM).as_ratio();
        }

        int player_has(const sInventoryItem* item) const { return g_Game->player().inventory().get_num_items(item); }
        int shop_has(const sInventoryItem* item) const { return g_Game->shop().GetInventory().get_num_items(item); }

        std::shared_ptr<sGirl> make_girl() {
            auto girl = g_Game->CreateRandomGirl(SpawnReason::RECRUITED, 20);
            return girl;
        }

        std::shared_ptr<CapturingSink> sink;
        std::unique_ptr<IGame> previous;
        const sInventoryItem* ring = nullptr;
        const sInventoryItem* potion = nullptr;
        cPlayerItems player;
        cShopItems shop;
    };
}

TEST_CASE("inventories have a limited capacity per item") {
    Inventory inventory;
    auto item = reinterpret_cast<const sInventoryItem*>(0x1000);

    CHECK(inventory.free_space(item) == Inventory::MAX_ITEM_COUNT);
    CHECK(inventory.add_item(item, 990) == 990);
    CHECK(inventory.free_space(item) == 9);
    // only what fits is added, and it says so
    CHECK(inventory.add_item(item, 20) == 9);
    CHECK(inventory.get_num_items(item) == Inventory::MAX_ITEM_COUNT);
    CHECK(inventory.free_space(item) == 0);
    CHECK(inventory.add_item(item, 1) == 0);
    CHECK(inventory.get_num_items(item) == Inventory::MAX_ITEM_COUNT);
    CHECK(inventory.remove_item(item, 4) == 4);
    CHECK(inventory.free_space(item) == 4);
}

TEST_CASE("buying items from the shop") {
    ShopGame game;
    auto item = game.potion;
    long cost = item->m_Cost;

    SUBCASE("everything is paid and moved") {
        game.set_gold(cost * 100);
        game.shop_has(item);
        g_Game->shop().AddItem(item, 20);
        auto result = transfer_items(game.shop, game.player, item, 10);
        CHECK(result.Moved == 10);
        CHECK(result.Limit == eLimit::None);
        CHECK(game.player_has(item) == 10);
        CHECK(game.shop_has(item) == 10);
        CHECK(g_Game->gold().ival() == cost * 90);
    }

    SUBCASE("not more than the shop has") {
        game.set_gold(cost * 100);
        g_Game->shop().AddItem(item, 3);
        auto result = transfer_items(game.shop, game.player, item, 10);
        CHECK(result.Moved == 3);
        CHECK(result.Limit == eLimit::Stock);
        CHECK(game.player_has(item) == 3);
        CHECK(game.shop_has(item) == 0);
        CHECK(g_Game->gold().ival() == cost * 97);
    }

    SUBCASE("not more than the player can pay") {
        game.set_gold(cost * 4 + cost / 2);
        g_Game->shop().AddItem(item, 20);
        auto result = transfer_items(game.shop, game.player, item, 10);
        CHECK(result.Moved == 4);
        CHECK(result.Limit == eLimit::Money);
        CHECK(game.player_has(item) == 4);
        CHECK(game.shop_has(item) == 16);
        CHECK(g_Game->gold().ival() == cost / 2);
    }

    SUBCASE("exactly enough gold buys exactly that many") {
        // checks the edges of the search for the affordable number of items
        for(int n = 0; n <= 12; ++n) {
            CAPTURE(n);
            game.set_gold(cost * n);
            g_Game->shop().AddItem(item, 20);
            g_Game->player().inventory().remove_item(item, game.player_has(item));
            auto result = transfer_items(game.shop, game.player, item, 10);
            CHECK(result.Moved == std::min(n, 10));
            CHECK(game.player_has(item) == std::min(n, 10));
            CHECK(result.Limit == (n < 10 ? eLimit::Money : eLimit::None));
        }
    }

    SUBCASE("nothing happens if the player is broke") {
        game.set_gold(0);
        g_Game->shop().AddItem(item, 20);
        auto result = transfer_items(game.shop, game.player, item, 1);
        CHECK(result.Moved == 0);
        CHECK(result.Limit == eLimit::Money);
        CHECK(game.shop_has(item) == 20);
        CHECK(game.player_has(item) == 0);
    }
}

TEST_CASE("buying items with a full inventory") {
    ShopGame game;
    auto item = game.potion;
    long cost = item->m_Cost;
    game.set_gold(cost * 1000);

    SUBCASE("a full inventory buys nothing") {
        // this is the "Your inventory is full, but I seem to have bought it anyway" bug: The items were taken from the
        // shop and paid for before the inventory was checked. What did not fit was 'sold' back at the sell factor,
        // and never returned to the shelf.
        g_Game->player().add_item(item, Inventory::MAX_ITEM_COUNT);
        g_Game->shop().AddItem(item, 5);
        auto result = transfer_items(game.shop, game.player, item, 5);
        CHECK(result.Moved == 0);
        CHECK(result.Limit == eLimit::Space);
        CHECK(game.player_has(item) == Inventory::MAX_ITEM_COUNT);
        CHECK(game.shop_has(item) == 5);
        CHECK(g_Game->gold().ival() == cost * 1000);
    }

    SUBCASE("only what fits is bought and paid") {
        g_Game->player().add_item(item, Inventory::MAX_ITEM_COUNT - 2);
        g_Game->shop().AddItem(item, 5);
        auto result = transfer_items(game.shop, game.player, item, 5);
        CHECK(result.Moved == 2);
        CHECK(result.Limit == eLimit::Space);
        CHECK(game.player_has(item) == Inventory::MAX_ITEM_COUNT);
        CHECK(game.shop_has(item) == 3);
        CHECK(g_Game->gold().ival() == cost * 998);
    }

    SUBCASE("a full inventory is only a problem for the same item") {
        g_Game->player().add_item(game.ring, Inventory::MAX_ITEM_COUNT);
        g_Game->shop().AddItem(item, 1);
        auto result = transfer_items(game.shop, game.player, item, 1);
        CHECK(result.Moved == 1);
        CHECK(result.Limit == eLimit::None);
    }
}

TEST_CASE("selling items to the shop") {
    ShopGame game;
    auto item = game.potion;
    long cost = item->m_Cost;
    game.set_gold(0);

    SUBCASE("sells at the sell factor") {
        g_Game->player().add_item(item, 5);
        auto result = transfer_items(game.player, game.shop, item, 3);
        CHECK(result.Moved == 3);
        CHECK(result.Limit == eLimit::None);
        CHECK(game.player_has(item) == 2);
        CHECK(g_Game->gold().ival() == long(3 * cost * game.sell_factor()));
    }

    SUBCASE("selling more than there is only sells what there is, and is not about a full inventory") {
        g_Game->player().add_item(item, 4);
        auto result = transfer_items(game.player, game.shop, item, 999);
        CHECK(result.Moved == 4);
        CHECK(result.Limit == eLimit::Stock);
        CHECK(game.player_has(item) == 0);
        // the town pays a bit less for the work above 1,500 gold of a kind (see BalanceTests)
        CHECK(g_Game->gold().ival() == long(town_demand::cTownDemand{}.offer(*item, 4)));
        CHECK(g_Game->gold().ival() < long(4 * cost * game.sell_factor()));
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("selling a full stack") {
        g_Game->player().add_item(item, Inventory::MAX_ITEM_COUNT);
        auto result = transfer_items(game.player, game.shop, item, 999);
        CHECK(result.Moved == Inventory::MAX_ITEM_COUNT);
        CHECK(result.Limit == eLimit::None);
        CHECK(game.player_has(item) == 0);
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("selling something the player does not have") {
        auto result = transfer_items(game.player, game.shop, item, 10);
        CHECK(result.Moved == 0);
        CHECK(g_Game->gold().ival() == 0);
    }

    SUBCASE("the shop never says that it is full") {
        CHECK(game.shop.free_space(item) > Inventory::MAX_ITEM_COUNT);
    }
}

TEST_CASE("buying and selling again loses money only through the sell factor") {
    ShopGame game;
    auto item = game.potion;
    long cost = item->m_Cost;
    game.set_gold(cost * 10);
    g_Game->shop().AddItem(item, 10);

    CHECK(transfer_items(game.shop, game.player, item, 4).Moved == 4);
    CHECK(transfer_items(game.player, game.shop, item, 4).Moved == 4);
    CHECK(g_Game->gold().ival() == long(cost * 6 + town_demand::cTownDemand{}.offer(*item, 4)));
}

TEST_CASE("giving items to girls") {
    ShopGame game;
    auto item = game.ring;
    auto girl = game.make_girl();
    cGirlItems girl_items(girl);
    g_Game->player().add_item(item, 5);

    SUBCASE("gifts arrive and cost nothing else") {
        auto result = transfer_items(game.player, girl_items, item, 2);
        CHECK(result.Moved == 2);
        CHECK(girl->inventory().get_num_items(item) == 2);
        CHECK(game.player_has(item) == 3);
        // she reacts to each gift
        CHECK(game.sink->messages.size() == 2);
    }

    SUBCASE("only the first good gift of the week raises obedience") {
        girl->set_stat(STAT_OBEDIENCE, 20);
        transfer_items(game.player, girl_items, item, 3);
        int expected = item->m_Badness < 20 ? 20 + (item->m_Cost >= 100 ? 2 : 1) : 20;
        CHECK(girl->get_base_stat(STAT_OBEDIENCE) == expected);
        CHECK(girl->m_ObedienceTracker.Rewarded == (item->m_Badness < 20));
    }

    SUBCASE("girls have limited space too, and the player keeps what does not fit") {
        girl->add_item(item, Inventory::MAX_ITEM_COUNT - 1);
        auto result = transfer_items(game.player, girl_items, item, 5);
        CHECK(result.Moved == 1);
        CHECK(result.Limit == eLimit::Space);
        CHECK(girl->inventory().get_num_items(item) == Inventory::MAX_ITEM_COUNT);
        CHECK(game.player_has(item) == 4);
    }

    SUBCASE("taking items from girls") {
        girl->add_item(item, 3);
        auto result = transfer_items(girl_items, game.player, item, 2);
        CHECK(result.Moved == 2);
        CHECK(girl->inventory().get_num_items(item) == 1);
        CHECK(game.player_has(item) == 7);
    }
}

TEST_CASE("equipping and unequipping items") {
    ShopGame game;
    auto girl = game.make_girl();
    auto ring = game.ring;

    SUBCASE("nothing to equip without the item") {
        CHECK(!can_equip_more(*girl, ring));
        CHECK(!can_unequip(*girl, ring));
    }

    SUBCASE("an item that is not worn can be equipped, but not unequipped") {
        girl->add_item(ring);
        CHECK(can_equip_more(*girl, ring));
        CHECK(!can_unequip(*girl, ring));
    }

    SUBCASE("an item that is worn can only be unequipped") {
        girl->add_item(ring);
        girl->equip(ring, false);
        REQUIRE(girl->inventory().num_equipped(ring) == 1);
        // there is still a free ring slot, but no ring left to put on
        CHECK(girl->can_equip(ring));
        CHECK(!can_equip_more(*girl, ring));
        CHECK(can_unequip(*girl, ring));
    }

    SUBCASE("if she has more than she wears, both are possible") {
        girl->add_item(ring, 2);
        girl->equip(ring, false);
        REQUIRE(girl->inventory().num_equipped(ring) == 1);
        CHECK(can_equip_more(*girl, ring));
        CHECK(can_unequip(*girl, ring));
    }

    SUBCASE("misc items cannot be equipped") {
        auto misc = g_Game->inventory_manager().GetItem("150 Piece Drum Kit");
        REQUIRE(misc != nullptr);
        REQUIRE(misc->m_Type == sInventoryItem::Misc);
        girl->add_item(misc);
        CHECK(!can_equip_more(*girl, misc));
        CHECK(!can_unequip(*girl, misc));
    }
}

TEST_CASE("infinite shop items never run out") {
    ShopGame game;
    auto item = g_Game->inventory_manager().GetItem("Bauble Necklace");
    REQUIRE(item != nullptr);
    REQUIRE(item->m_Infinite);
    // (the shop may have stocked it at the start of the game)
    g_Game->shop().RemoveItem(item);
    REQUIRE(game.shop_has(item) == 0);
    long cost = item->m_Cost;
    game.set_gold(cost * 3000);

    // not carried at all: nothing to buy
    CHECK(transfer_items(game.shop, game.player, item, 1).Moved == 0);

    g_Game->shop().AddItem(item, 1);
    // they used to be stocked 1000 times, and were gone after buying them
    CHECK(transfer_items(game.shop, game.player, item, 999).Moved == 999);
    CHECK(transfer_items(game.player, game.shop, item, 999).Moved == 999);
    CHECK(transfer_items(game.shop, game.player, item, 999).Moved == 999);
    CHECK(game.shop_has(item) > 0);
    CHECK(game.player_has(item) == 999);
}

TEST_CASE("items sold to the shop can be bought back") {
    ShopGame game;
    auto item = game.ring;
    REQUIRE(!item->m_Infinite);
    g_Game->player().add_item(item, 3);
    game.set_gold(0);

    CHECK(transfer_items(game.player, game.shop, item, 2).Moved == 2);
    // they used to be destroyed
    CHECK(game.shop_has(item) == 2);

    game.set_gold(item->m_Cost * 10);
    CHECK(transfer_items(game.shop, game.player, item, 5).Moved == 2);
    CHECK(game.player_has(item) == 3);
    CHECK(game.shop_has(item) == 0);
}

TEST_CASE("girls buying things use up the stock of the shop") {
    ShopGame game;
    auto item = game.ring;
    REQUIRE(!item->m_Infinite);
    auto girl = game.make_girl();
    REQUIRE(girl);

    SUBCASE("an item that is not on the shelves cannot be bought") {
        girl->m_Money = item->m_Cost * 10;
        CHECK(!g_Game->shop().GirlBuyItem(*girl, *item));
        CHECK(girl->m_Money == item->m_Cost * 10);
        CHECK(!girl->has_item(item));
    }
    SUBCASE("buying removes the item from the shelves") {
        g_Game->shop().AddItem(item, 2);
        girl->m_Money = item->m_Cost * 10;
        REQUIRE(g_Game->shop().GirlBuyItem(*girl, *item));
        CHECK(girl->m_Money == item->m_Cost * 9);
        CHECK(girl->has_item(item));
        CHECK(game.shop_has(item) == 1);
    }
    SUBCASE("the last one is gone, nobody else gets it") {
        g_Game->shop().AddItem(item, 1);
        auto other = game.make_girl();
        girl->m_Money = item->m_Cost * 10;
        other->m_Money = item->m_Cost * 10;
        CHECK(g_Game->shop().GirlBuyItem(*girl, *item));
        CHECK(game.shop_has(item) == 0);
        CHECK(!g_Game->shop().GirlBuyItem(*other, *item));
        CHECK(other->m_Money == item->m_Cost * 10);
        CHECK(!other->has_item(item));
    }
    SUBCASE("a girl who cannot pay does not take anything") {
        g_Game->shop().AddItem(item, 1);
        girl->m_Money = item->m_Cost - 1;
        CHECK(!g_Game->shop().GirlBuyItem(*girl, *item));
        CHECK(game.shop_has(item) == 1);
    }
}

TEST_CASE("girls selling an item hand it over to the shop") {
    ShopGame game;
    auto item = game.ring;
    auto girl = game.make_girl();
    REQUIRE(girl);
    girl->add_item(item, 2);
    REQUIRE(girl->has_item(item, 2));
    girl->m_Money = 0;
    double factor = game.sell_factor();

    SUBCASE("it leaves her inventory, she is paid, and it is on the shelves") {
        cGirls::SellInvItem(*girl, item);
        CHECK(girl->inventory().get_num_items(item) == 1);
        CHECK(girl->m_Money == static_cast<int>(item->m_Cost * factor));
        CHECK(game.shop_has(item) == 1);
    }
    SUBCASE("worn items are taken off first") {
        girl->equip(item, true);
        REQUIRE(girl->inventory().num_equipped(item) >= 1);
        int count = girl->inventory().get_num_items(item);
        for (int i = 0; i < count; ++i) cGirls::SellInvItem(*girl, item);
        CHECK(!girl->has_item(item));
        CHECK(girl->inventory().num_equipped(item) == 0);
        CHECK(game.shop_has(item) == count);
        CHECK(girl->m_Money == count * static_cast<int>(item->m_Cost * factor));
    }
    SUBCASE("an item that she does not have changes nothing") {
        cGirls::SellInvItem(*girl, game.potion);
        CHECK(girl->m_Money == 0);
        CHECK(game.shop_has(game.potion) == 0);
        cGirls::SellInvItem(*girl, nullptr);
        CHECK(girl->m_Money == 0);
    }
}

TEST_CASE("girls sell the cheaper one of two items that do not fit") {
    ShopGame game;
    // two items of a kind of which she can only wear one
    const sInventoryItem* dear = g_Game->inventory_manager().GetRandomItem([](const sInventoryItem& i) {
        return i.m_Type == sInventoryItem::Dress && i.m_Cost > 0;
    });
    if (!dear) return;
    const sInventoryItem* cheap = g_Game->inventory_manager().GetRandomItem([&](const sInventoryItem& i) {
        return i.m_Type == sInventoryItem::Dress && i.m_Cost > 0 && !i.m_Infinite && i.m_Cost < dear->m_Cost;
    });
    if (!cheap) return;
    g_Game->shop().BuyItem(cheap, 10000);

    auto girl = game.make_girl();
    girl->add_item(dear);
    girl->add_item(cheap);
    girl->m_Money = 0;
    cGirls::UseItems(*girl);

    CHECK(girl->has_item(dear));
    CHECK(!girl->has_item(cheap));
    CHECK(girl->m_Money > 0);
    CHECK(game.shop_has(cheap) == 1);
}

TEST_CASE("a girl who replaces an item sells the old one to the shop") {
    ShopGame game;
    // eight different rings (she can wear 8), and a more expensive ring than all of them
    std::vector<const sInventoryItem*> rings;
    for (int i = 0; i < 8; ++i) {
        auto ring = g_Game->inventory_manager().GetRandomItem([&](const sInventoryItem& candidate) {
            return candidate.m_Type == sInventoryItem::Ring && candidate.m_Cost > 0 && !candidate.m_Infinite &&
                   std::find(rings.begin(), rings.end(), &candidate) == rings.end();
        });
        if (!ring) return;
        rings.push_back(ring);
    }
    const sInventoryItem* dear = g_Game->inventory_manager().GetRandomItem([&](const sInventoryItem& candidate) {
        if (candidate.m_Type != sInventoryItem::Ring || candidate.m_Infinite || std::find(rings.begin(), rings.end(), &candidate) != rings.end())
            return false;
        return std::all_of(rings.begin(), rings.end(), [&](auto* r) { return r->m_Cost < candidate.m_Cost; });
    });
    if (!dear) return;
    for (auto* ring : rings) g_Game->shop().BuyItem(ring, 10000);

    auto girl = game.make_girl();
    for (auto* ring : rings) girl->add_item(ring);
    girl->m_Money = dear->m_Cost * 2;
    g_Game->shop().AddItem(dear, 1);
    REQUIRE(cGirls::GetNumItemType(*girl, sInventoryItem::Ring) == 8);

    REQUIRE(g_Game->shop().GirlBuyItem(*girl, *dear));
    CHECK(girl->has_item(dear));
    // one of the old ones was sold: it is gone from her, and in the shop
    int kept = 0, in_shop = 0;
    for (auto* ring : rings) {
        kept += girl->inventory().get_num_items(ring);
        in_shop += game.shop_has(ring);
    }
    CHECK(kept == 7);
    CHECK(in_shop == 1);
    CHECK(game.shop_has(dear) == 0);
}
