/*
 * Tests that every column of the tables of girls has something to show: the screens' XML names the columns, and the
 * girl (or the dungeon's record of her) has to know each name. A name it does not know shows an empty column, as the
 * dungeon's Obey column did after the obedience rework.
 */
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/brothel/cBrothel.h"
#include "character/sGirl.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    struct sSilentSink : public IMessageSink {
        void message(const std::string&, int) override {}
        void error(const std::string&) override {}
    };

    /// The names of the columns of a list in a screen file of a theme.
    std::vector<std::string> columns(const std::string& theme, const std::string& file, const std::string& list) {
        std::vector<std::string> names;
        tinyxml2::XMLDocument doc;
        const std::string path = "./Resources/Interface/" + theme + "/" + file;
        if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return names;
        const tinyxml2::XMLElement* screen = doc.RootElement();
        for (auto* box = screen ? screen->FirstChildElement("ListBox") : nullptr; box;
             box = box->NextSiblingElement("ListBox")) {
            const char* name = box->Attribute("Name");
            if (!name || list != name) continue;
            for (auto* column = box->FirstChildElement("Column"); column;
                 column = column->NextSiblingElement("Column")) {
                if (const char* id = column->Attribute("Name")) names.emplace_back(id);
            }
        }
        return names;
    }

    bool is_error(const FormattedCellData& cell) { return std::holds_alternative<Error>(cell.val_); }
}

TEST_CASE("every column of the girl tables has a value") {
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(std::make_shared<sSilentSink>());
    g_Game->NewGame([](std::string) {});
    cBuilding& brothel = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    brothel.m_NumRooms = 20;
    auto girl = std::make_shared<sGirl>(false);
    girl->SetName("Ivy", "", "Thorne");
    girl->set_stat(STAT_OBEDIENCE, 37);
    brothel.add_girl(girl);

    struct sTable { const char* file; const char* list; };
    const sTable tables[] = {
        {"girl_management_screen.xml", "GirlList"}, {"TransferGirls.xml", "ListLeft"},
        {"TransferGirls.xml", "ListRight"}, {"arena_management_screen.xml", "GirlList"},
        {"casino_management_screen.xml", "GirlList"}, {"clinic_management_screen.xml", "GirlList"},
        {"farm_management_screen.xml", "GirlList"}, {"house_management_screen.xml", "GirlList"},
        {"studio_management_screen.xml", "GirlList"}, {"school_management_screen.xml", "GirlList"},
        {"workshop_management_screen.xml", "GirlList"}};
    for (const char* theme : {"Screens-16-9", "Screens-4-3"}) {
        int checked = 0;
        for (const auto& table : tables) {
            for (const auto& column : columns(theme, table.file, table.list)) {
                INFO(theme << "/" << table.file << ": " << column);
                CHECK_FALSE(is_error(girl->GetDetail(column)));
                ++checked;
            }
        }
        CHECK(checked > 40);

        // the dungeon's table, with what the dungeon knows about her
        auto dungeon_columns = columns(theme, "dungeon_screen.xml", "GirlList");
        CHECK(dungeon_columns.size() >= 10);
        sDungeonGirl prisoner(girl);
        prisoner.m_Reason = DUNGEON_GIRLWHIM;
        for (const auto& column : dungeon_columns) {
            INFO(theme << "/dungeon_screen.xml: " << column);
            CHECK_FALSE(is_error(prisoner.GetDetail(column)));
        }
        CHECK(prisoner.GetDetail("Obedience").fmt_ == "37");
    }
    g_Game = std::move(previous);
}
