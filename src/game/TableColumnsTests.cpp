/*
 * Tests that every column of the tables of girls has something to show: the screens name the columns, and the
 * girl (or the dungeon's record of her) has to know each name. A name it does not know shows an empty column, as the
 * dungeon's Obey column did after the obedience rework.
 */
#include <memory>
#include <string>
#include <variant>
#include <vector>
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

    // what the tables of girls show: the list of girls, and the transfer
    for (const char* column : {"Name", "DayJob", "NightJob", "Health", "Happiness", "Tiredness", "RefuseChance", "is_slave", "is_pregnant",
                               "Age", "Looks", "SexAverage", "SO", "STAT_Charisma", "STAT_Constitution", "STAT_Intelligence", "STAT_Refinement",
                               "STAT_Beauty", "STAT_Fame", "STAT_Level", "STAT_PCLove", "SKILL_Service", "SKILL_Magic", "SKILL_Combat",
                               "SKILL_Medicine", "SKILL_Farming", "SKILL_Crafting", "SKILL_AnimalHandling", "SKILL_Performance"}) {
        INFO(column);
        CHECK_FALSE(is_error(girl->GetDetail(column)));
    }

    // the dungeon's table, with what the dungeon knows about her
    sDungeonGirl prisoner(girl);
    prisoner.m_Reason = DUNGEON_GIRLWHIM;
    for (const char* column : {"LegalStatus", "Regime", "Reason", "Obedience"}) {
        INFO(column);
        CHECK_FALSE(is_error(prisoner.GetDetail(column)));
    }
    CHECK(prisoner.GetDetail("Obedience").fmt_ == "37");
    g_Game = std::move(previous);
}
