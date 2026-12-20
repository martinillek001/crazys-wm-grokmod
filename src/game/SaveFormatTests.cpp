/*
 * Tests for the format of save games and the converter of older saves (save_format, SaveFormat.h).
 */

#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <tinyxml2.h>
#include "doctest.h"
#include "SaveFormat.h"
#include "SavesList.h"
#include "InterfaceProcesses.h"
#include "IGame.h"
#include "Revision.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/IBuilding.h"
#include "character/cPlayer.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// The save that Martin made with Velvet Crown 1.0 alpha before saves had a format number: one brothel ("Dira")
    /// and the house, 22 girls in the brothel, 2 in the dungeon. New converter steps are checked against it.
    const char* REFERENCE_SAVE = "src/game/test_data/saves/Dira.gam";

    tinyxml2::XMLElement& make_root(tinyxml2::XMLDocument& doc) {
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        return *root;
    }

    /// What the tests compare of a loaded game.
    struct sSnapshot {
        int buildings = 0;
        std::string first_building;
        int girls = 0;
        int gold = 0;
        Date date{0, 0, 0};
        int disposition = 0;
    };

    sSnapshot snapshot(IGame& game) {
        sSnapshot s;
        s.buildings = game.buildings().num_buildings();
        s.first_building = game.buildings().get_building(0).name();
        s.girls = game.buildings().total_girls();
        s.gold = game.gold().ival();
        s.date = game.date();
        s.disposition = game.player().disposition();
        return s;
    }
}

TEST_CASE("the format of a save is its SaveFormat number; saves without one from 7.2.2 are format 0") {
    tinyxml2::XMLDocument doc;
    auto& root = make_root(doc);
    root.SetAttribute("MajorVersion", 7);
    CHECK(save_format::format_of(root) == 0);

    root.SetAttribute("SaveFormat", 1);
    CHECK(save_format::format_of(root) == 1);

    tinyxml2::XMLDocument other;
    auto& unknown = make_root(other);
    unknown.SetAttribute("MajorVersion", 6);
    CHECK(save_format::format_of(unknown) == -1);

    tinyxml2::XMLDocument wrong;
    auto* list = wrong.NewElement("SavesList");
    wrong.InsertEndChild(list);
    list->SetAttribute("SaveFormat", 1);
    CHECK(save_format::format_of(*list) == -1);
}

TEST_CASE("the converter brings an old save to the current format and refuses newer or foreign saves") {
    SUBCASE("an old save is converted") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("MajorVersion", 7);
        auto report = save_format::upgrade(root);
        CHECK(report.From == 0);
        CHECK(report.converted());
        CHECK(save_format::format_of(root) == save_format::CURRENT);
    }
    SUBCASE("a current save stays as it is") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        save_format::stamp(root);
        auto report = save_format::upgrade(root);
        CHECK_FALSE(report.converted());
        CHECK(report.Notes.empty());
    }
    SUBCASE("a save of a newer version is refused") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("SaveFormat", save_format::CURRENT + 1);
        CHECK_THROWS_AS(save_format::upgrade(root), std::runtime_error);
    }
    SUBCASE("something else is refused") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("MajorVersion", 3);
        CHECK_THROWS_AS(save_format::upgrade(root), std::runtime_error);
    }
}

TEST_CASE("a save carries the version of Velvet Crown and the current format") {
    tinyxml2::XMLDocument doc;
    auto& root = make_root(doc);
    save_format::stamp(root);
    CHECK(root.IntAttribute("SaveFormat") == save_format::CURRENT);
    CHECK(root.IntAttribute("MajorVersion") == g_MajorVersion);
    CHECK(root.IntAttribute("MinorVersion") == g_MinorVersion);
    CHECK(std::string(root.Attribute("ApproxRevision")) == VERSION_STRING);
    // the version is Velvet Crown's own, not the 7.2.2 of the WhoreMaster engine it is based on
    CHECK(g_MajorVersion == 1);
}

TEST_CASE("the reference save loads, and saved again it loads the same in the current format") {
    auto previous = std::move(g_Game);

    std::vector<std::string> log;
    auto first = IGame::CreateGame();
    REQUIRE(SavesList::LoadGame(REFERENCE_SAVE, [&](std::string m) { log.push_back(std::move(m)); }, *first));
    CHECK(std::find(log.begin(), log.end(), "Converted a save of an older version") != log.end());

    auto before = snapshot(*first);
    CHECK(before.buildings == 2);
    CHECK(before.first_building == "Dira");
    CHECK(before.girls == 22);
    CHECK(before.gold == 5057);
    CHECK(before.date.year == 1209);
    CHECK(before.date.month == 8);
    CHECK(before.date.day == 29);
    CHECK(before.disposition == -27);

    // save it again: the save now has the current format
    const std::string resaved = "saveformat_test_tmp.gam";
    g_Game = std::move(first);
    SaveGameXML(resaved);
    {
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile(resaved.c_str()) == tinyxml2::XML_SUCCESS);
        CHECK(save_format::format_of(*doc.FirstChildElement("Root")) == save_format::CURRENT);
    }

    log.clear();
    auto second = IGame::CreateGame();
    REQUIRE(SavesList::LoadGame(resaved, [&](std::string m) { log.push_back(std::move(m)); }, *second));
    CHECK(std::find(log.begin(), log.end(), "Converted a save of an older version") == log.end());
    auto after = snapshot(*second);
    CHECK(after.buildings == before.buildings);
    CHECK(after.first_building == before.first_building);
    CHECK(after.girls == before.girls);
    CHECK(after.gold == before.gold);
    CHECK(after.date.year == before.date.year);
    CHECK(after.date.month == before.date.month);
    CHECK(after.date.day == before.date.day);
    CHECK(after.disposition == before.disposition);

    std::remove(resaved.c_str());
    g_Game = std::move(previous);
}
