// The items that are not in the game any more (Resources/Data/OldItems.xml): an old save or girl file that still has
// them gets the item that is there instead, or the gold that the shop paid for them.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "cInventory.h"
#include "cGameSettings.h"
#include "cGold.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Inventory.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cBuilding.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "xml/util.h"

extern std::unique_ptr<IGame> g_Game;

namespace settings {
    extern const char* MONEY_SELL_ITEM;
}

namespace {
    const char* const NEWER = "Ring of Strength";                       // has another name now
    const char* const OLDER = "Ring of the Schwarzenegger";
    const char* const GONE = "Computer";                                // has nothing instead
    const char* const RIFLE = "Assault Rifle";

    void put(tinyxml2::XMLElement& who, const char* name, int amount, int worn) {
        auto* things = who.FirstChildElement("Inventory");
        REQUIRE(things);
        auto& el = PushNewElement(*things, "Item");
        el.SetAttribute("Name", name);
        el.SetAttribute("Amount", amount);
        el.SetAttribute("Equip", worn);
    }

    tinyxml2::XMLElement* find_girl(tinyxml2::XMLElement& root, const std::string& id) {
        if (std::string(root.Name()) == "Girl" && root.Attribute("ID") && id == root.Attribute("ID")) return &root;
        for (auto* el = root.FirstChildElement(); el; el = el->NextSiblingElement())
            if (auto* found = find_girl(*el, id)) return found;
        return nullptr;
    }

    int paid(const char* name, int amount) {
        const auto* old = g_Game->inventory_manager().old_item(name);
        REQUIRE(old);
        return int(double(old->price) * amount * g_Game->settings().get_percent(settings::MONEY_SELL_ITEM).as_ratio());
    }
}

TEST_CASE("Old items: each has an item or a price instead") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    REQUIRE(items.old_items().size() > 300);
    for (const auto& [name, old] : items.old_items()) {
        CAPTURE(name);
        const auto* now = items.GetItem(name);
        if (old.becomes.empty()) {
            CHECK(old.price > 0);
            CHECK_FALSE(now);
        } else {
            REQUIRE(now);
            CHECK(now->m_Name == old.becomes);      // and not another old item
        }
    }
    CHECK(items.GetItem(OLDER) == items.GetItem(NEWER));
    CHECK(items.GetItem("Ring  of the Schwarzenegger. ") == items.GetItem(NEWER));
    CHECK_FALSE(items.old_item(NEWER));
    CHECK_FALSE(items.old_item("Something nobody ever made"));
}

TEST_CASE("Old items: no script and no girl of the game asks for one") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    const std::regex named(R"re((?:<Item\s+Name=|_item\(\s*|_all_items\(\s*|item\(\s*)"([^"]+)")re");
    int seen = 0;
    for (const char* folder : {"Resources/Characters", "Resources/Scripts", "Resources/Data"}) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
            const auto ending = entry.path().extension();
            if (ending != ".lua" && ending != ".rgirlsx" && ending != ".girlsx" && ending != ".xml") continue;
            if (entry.path().filename() == "OldItems.xml") continue;
            std::ifstream file(entry.path());
            std::stringstream text;
            text << file.rdbuf();
            const std::string all = text.str();
            for (std::sregex_iterator it(all.begin(), all.end(), named), end; it != end; ++it) {
                CAPTURE(entry.path().string());
                CAPTURE((*it)[1].str());
                CHECK_FALSE(items.old_item((*it)[1].str()));
                ++seen;
            }
        }
    }
    CHECK(seen > 5);
}

TEST_CASE("Old items: an old save gets the new item, or the gold of the shop") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    girl->SetName("Old", "", "Saver");
    girl->set_stat(STAT_HEALTH, 100);
    girl->m_Money = 100;
    game.brothel->add_girl(girl);
    const auto id = std::to_string(girl->GetID());
    const int gold = g_Game->gold().ival();
    const int strength = girl->strength();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    auto* player = root->FirstChildElement("Player");
    REQUIRE(player);
    put(*player, GONE, 3, 0);
    put(*player, RIFLE, 1, 0);
    put(*player, OLDER, 2, 0);
    put(*player, "Something nobody ever made", 5, 0);
    auto* her = find_girl(*root, id);
    REQUIRE(her);
    put(*her, OLDER, 1, 1);
    put(*her, RIFLE, 2, 0);

    auto before = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    CHECK(g_Game->player().inventory().get_num_items(std::string(NEWER)) == 2);
    CHECK(g_Game->player().gone_items().items == 4);
    CHECK(paid(RIFLE, 1) > 0);
    CHECK(g_Game->gold().ival() == doctest::Approx(gold + paid(GONE, 3) + paid(RIFLE, 1)).epsilon(0.0001));
    REQUIRE_FALSE(g_Game->week_news().empty());
    CHECK(g_Game->week_news().back().text.find("The shop took back 4 things") == 0);

    const sGirl* loaded = nullptr;
    g_Game->buildings().get_building(0).girls().visit([&](const sGirl& other) { if (std::to_string(other.GetID()) == id) loaded = &other; });
    REQUIRE(loaded);
    const auto* ring = g_Game->inventory_manager().GetItem(NEWER);
    CHECK(loaded->inventory().num_equipped(ring) == 1);
    CHECK(loaded->strength() == std::min(100, strength + 50));
    CHECK(loaded->m_Money == 100 + paid(RIFLE, 2));

    // it happens once: the next save has nothing of it
    tinyxml2::XMLDocument again;
    auto* second = again.NewElement("Root");
    again.InsertEndChild(second);
    g_Game->SaveGame(*second);
    const int now = g_Game->gold().ival();
    const auto news = g_Game->week_news().size();
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*second, [](std::string) {});
    CHECK(g_Game->gold().ival() == now);
    CHECK(g_Game->week_news().size() == news);
    CHECK(g_Game->player().gone_items().items == 0);
    g_Game = std::move(before);
}
