/*
 * Tests for deleting saved games (SavesList::DeleteSave), which is used by the Delete button of the load game screen.
 */

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include "doctest.h"
#include "SavesList.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "character/sGirl.h"
#include "utils/DirPath.h"

namespace {
    struct TempSaves {
        TempSaves() {
            static int counter = 0;
            dir = "savestest_tmp_" + std::to_string(counter++);
            std::filesystem::create_directory(dir);
        }
        ~TempSaves() {
            for (auto& f : {"a.gam", "b.gam", ".saves.xml"}) std::remove((dir + "/" + f).c_str());
            std::filesystem::remove(dir);
        }
        void write(const std::string& name, const std::string& content) {
            std::ofstream out(dir + "/" + name);
            out << content;
        }
        bool exists(const std::string& name) const {
            std::ifstream in(dir + "/" + name);
            return in.good();
        }
        std::string dir;
    };

    const char* SAVES_XML = R"(<?xml version="1.0" ?>
<SavesList>
    <SaveGame File="a.gam" Money="10" WeeksPlayed="1" LastSaveTime="100"/>
    <SaveGame File="b.gam" Money="20" WeeksPlayed="2" LastSaveTime="200"/>
</SavesList>
)";
}

TEST_CASE("a saved game can be deleted") {
    TempSaves saves;
    saves.write("a.gam", "x");
    saves.write("b.gam", "x");
    saves.write(".saves.xml", SAVES_XML);
    DirPath folder(saves.dir.c_str());

    SavesList list;
    list.BuildSaveGameList(saves.dir);
    REQUIRE(list.get_saves(folder).size() == 2);

    CHECK(list.DeleteSave(folder, "a.gam"));
    CHECK_FALSE(saves.exists("a.gam"));
    CHECK(saves.exists("b.gam"));

    auto left = list.get_saves(folder);
    REQUIRE(left.size() == 1);
    CHECK(left[0].File == "b.gam");

    // deleting it again fails, and does not touch anything else
    CHECK_FALSE(list.DeleteSave(folder, "a.gam"));
    CHECK(saves.exists("b.gam"));
}

TEST_CASE("only plain file names in the saves folder can be deleted") {
    TempSaves saves;
    saves.write("a.gam", "x");
    DirPath folder(saves.dir.c_str());
    SavesList list;

    CHECK_FALSE(list.DeleteSave(folder, ""));
    CHECK_FALSE(list.DeleteSave(folder, "."));
    CHECK_FALSE(list.DeleteSave(folder, ".."));
    CHECK_FALSE(list.DeleteSave(folder, "../" + saves.dir + "/a.gam"));
    CHECK_FALSE(list.DeleteSave(folder, saves.dir + "\\a.gam"));
    CHECK_FALSE(list.DeleteSave(folder, "missing.gam"));
    CHECK(saves.exists("a.gam"));
}

TEST_CASE("the saves list keeps what the load screens show, and reads lists of older versions") {
    TempSaves saves;
    saves.write("a.gam", "x");
    saves.write(".saves.xml", R"(<?xml version="1.0" ?>
<SavesList>
    <SaveGame File="a.gam" Money="10" WeeksPlayed="1" LastSaveTime="100"/>
    <SaveGame File="b.gam" Money="20" WeeksPlayed="2" LastSaveTime="200" Buildings="3" Girls="12" Name="The Golden Rose"/>
</SavesList>
)");
    saves.write("b.gam", "x");
    SavesList list;
    list.LoadXML(saves.dir + "/.saves.xml");
    auto found = list.get_saves(DirPath(saves.dir.c_str()));
    REQUIRE(found.size() == 2);
    // the newest first
    CHECK(found[0].File == "b.gam");
    CHECK(found[0].Data.Buildings == 3);
    CHECK(found[0].Data.Girls == 12);
    CHECK(found[0].Data.Name == "The Golden Rose");
    // written by an older version: not known
    CHECK(found[1].Data.Buildings == -1);
    CHECK(found[1].Data.Girls == -1);
    CHECK(found[1].Data.Name.empty());

    // and written back as they were
    list.SaveXML(saves.dir + "/.saves.xml");
    SavesList again;
    again.LoadXML(saves.dir + "/.saves.xml");
    auto reread = again.get_saves(DirPath(saves.dir.c_str()));
    REQUIRE(reread.size() == 2);
    CHECK(reread[0].Data.Name == "The Golden Rose");
    CHECK(reread[0].Data.Girls == 12);
    CHECK(reread[1].Data.Buildings == -1);
}

extern std::unique_ptr<IGame> g_Game;

TEST_CASE("a save notes the week, the gold, the buildings, the girls and the first building's name") {
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->NewGame([](std::string) {});
    auto& rose = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    rose.set_name("The Golden Rose");
    rose.m_NumRooms = 20;
    for (int i = 0; i < 2; ++i) rose.add_girl(std::make_shared<sGirl>(false));
    g_Game->gold().misc_credit(1234 - g_Game->gold().ival());

    TempSaves saves;
    saves.write("a.gam", "x");
    SavesList list;
    list.NotifySaveGame("a.gam", *g_Game);
    auto found = list.get_saves(DirPath(saves.dir.c_str()));
    REQUIRE(found.size() == 1);
    CHECK(found[0].Data.Name == g_Game->buildings().get_building(0).name());
    CHECK(found[0].Data.Buildings == g_Game->buildings().num_buildings());
    CHECK(found[0].Data.Girls == 2);
    CHECK(found[0].Data.Money == 1234);
    CHECK(found[0].Data.WeeksPlayed == (int)g_Game->get_weeks_played());
    g_Game = std::move(previous);
}
