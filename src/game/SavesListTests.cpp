/*
 * Tests for deleting saved games (SavesList::DeleteSave), which is used by the Delete button of the load game screen.
 */

#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include "doctest.h"
#include "SavesList.h"
#include "utils/DirPath.h"

namespace {
    struct TempSaves {
        TempSaves() {
            static int counter = 0;
            dir = "savestest_tmp_" + std::to_string(counter++);
            mkdir(dir.c_str(), 0755);
        }
        ~TempSaves() {
            for (auto& f : {"a.gam", "b.gam", ".saves.xml"}) std::remove((dir + "/" + f).c_str());
            rmdir(dir.c_str());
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
