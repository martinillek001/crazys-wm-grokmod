/*
 * The meetings with unique girls: there is one of each, so one whom the player does not hire must stay in the game.
 */

#include "doctest.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "HeadlessTestGame.h"
#include "cGameSettings.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "cRng.h"
#include "Constants.h"
#include "gang_missions.h"
#include "Meeting.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace settings {
    extern const char* WORLD_CATACOMB_UNIQUE;
    extern const char* WORLD_ENCOUNTER_CHANCE;
    extern const char* WORLD_ENCOUNTER_UNIQUE_CLINIC;
}

namespace {
    /// A unique girl of the town with the skills of a beginner.
    std::shared_ptr<sGirl> famous(const char* name) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::MEETING, 25);
        girl->SetUnique(true);
        girl->SetName(name, "", "of Crossgate");
        girl->remove_status(STATUS_SLAVE);
        girl->set_stat(STAT_HEALTH, 100);
        for (SKILLS skill : {SKILL_COMBAT, SKILL_MAGIC}) girl->set_skill_direct(skill, 20);
        return girl;
    }

    std::vector<sGirl*> in_pool(const std::string& name) {
        std::vector<sGirl*> found;
        for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) if (girl->FirstName() == name) found.push_back(girl);
        return found;
    }

    int in_dungeon(const std::string& name) {
        int found = 0;
        for (auto& cell : g_Game->dungeon().girls()) found += cell.m_Girl->FirstName() == name;
        return found;
    }

    int in_buildings(const std::string& name) {
        int found = 0;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](const sGirl& girl) { found += girl.FirstName() == name; });
        }
        return found;
    }

    /// Where she is: in the pool, in a building, in the dungeon or in prison. There must be one of her, or none if she died.
    int everywhere(const std::string& name) {
        int found = (int)in_pool(name).size() + in_dungeon(name) + in_buildings(name);
        g_Game->GetPrison().apply([&](const sGirl& girl) { found += girl.FirstName() == name; });
        return found;
    }

    void empty_pool() { while (auto* girl = g_Game->girl_pool().GetGirl(0)) g_Game->girl_pool().TakeGirl(girl); }
}

TEST_CASE("meeting: a unique girl who does not join stays in town as she was, and remembers the player") {
    test_game::sHeadlessGame game;
    empty_pool();
    auto girl = famous("Vesna");
    const meeting::cStranger met(girl);
    girl->combat(50);
    girl->health(-60);
    girl->gain_trait("Bruises");
    girl->pclove(30);
    girl->pcfear(12);
    const int love = girl->get_base_stat(STAT_PCLOVE), fear = girl->get_base_stat(STAT_PCFEAR);
    met.goes_away();

    const auto found = in_pool("Vesna");
    REQUIRE(found.size() == 1);
    const sGirl& same = *found.front();
    CHECK(same.IsUnique());
    CHECK(same.FullName() == girl->FullName());
    CHECK(same.get_base_skill(SKILL_COMBAT) == 20);
    CHECK(same.health() == 100);
    CHECK_FALSE(same.has_active_trait("Bruises"));
    CHECK(same.get_base_stat(STAT_PCLOVE) == love);
    CHECK(same.get_base_stat(STAT_PCFEAR) == fear);

    // of the others there are as many as one likes
    auto other = g_Game->CreateRandomGirl(SpawnReason::MEETING, 25);
    meeting::cStranger(other).goes_away();
    CHECK(g_Game->girl_pool().GetGirl(1) == nullptr);
}

TEST_CASE("meeting: a unique girl is never lost and never there twice, whatever happens on a walk") {
    // the walk in town and the visits of the buildings, with random answers
    for (const char* event : {"girl:meet:town", "girl:meet:arena", "girl:meet:studio", "girl:meet:clinic"}) {
        CAPTURE(event);
        g_Dice.seed(5);
        test_game::sHeadlessGame game;
        auto previous = scripting::set_headless_chooser([](const std::string&, const std::vector<std::string>& options) {
            return g_Dice % (int)options.size();
        });
        int stayed = 0, joined = 0, died = 0;
        for (int i = 0; i < 250; ++i) {
            CAPTURE(i);
            empty_pool();
            const std::string name = "Vesna" + std::to_string(i);
            meeting::run(famous(name.c_str()), event);
            scripting::answer_headless_dialogs();
            const auto pool = in_pool(name);
            const int all = everywhere(name);
            CHECK(all <= 1);
            stayed += (int)pool.size();
            joined += all - (int)pool.size();
            died += all == 0;
            if (!pool.empty()) {
                CHECK(pool.front()->get_base_skill(SKILL_COMBAT) == 20);
                CHECK(pool.front()->get_base_skill(SKILL_MAGIC) == 20);
                CHECK(pool.front()->m_Building == nullptr);
            }
            // nobody else is left behind
            CHECK(g_Game->girl_pool().GetGirl((int)pool.size()) == nullptr);
        }
        scripting::set_headless_chooser(previous);
        MESSAGE(event, ": ", stayed, " stayed in town, ", joined, " joined, ", died, " died");
        CHECK(stayed > 10);
        CHECK(joined > 10);
        if (std::string(event) != "girl:meet:town") CHECK(died == 0);
        CHECK(game.sink->errors.empty());
    }
}

TEST_CASE("meeting: the mage who is struck dead does not come back") {
    g_Dice.seed(7);
    test_game::sHeadlessGame game;
    empty_pool();
    test_game::cAnswers answers({"End this quickly"});
    int dead = 0, got_away = 0;
    for (int i = 0; i < 40; ++i) {
        const std::string name = "Vesna" + std::to_string(i);
        auto girl = famous(name.c_str());
        // the way to church is closed in the script at the moment, so she is met directly
        girl->m_EventMapping->SetEventHandler("girl:meet:town", "MeetTownDefault.lua", "DefendBrothel");
        meeting::run(girl, "girl:meet:town");
        scripting::answer_headless_dialogs();
        (everywhere(name) == 0 ? dead : got_away)++;
    }
    CHECK(answers.offers("End this quickly"));
    CHECK(dead > 0);
    CHECK(got_away > 0);
}

TEST_CASE("meeting: the visits of a building give back the unique girl they took") {
    g_Dice.seed(3);
    test_game::sHeadlessGame game;
    g_Game->settings().set_value(settings::WORLD_ENCOUNTER_CHANCE, sPercent(1.f));
    g_Game->settings().set_value(settings::WORLD_ENCOUNTER_UNIQUE_CLINIC, sPercent(1.f));
    empty_pool();
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Clinic.jpg", BuildingType::CLINIC});
    g_Game->girl_pool().AddGirl(famous("Vesna"));
    test_game::cAnswers answers({"\"I've changed my mind\""});
    for (int week = 0; week < 3; ++week) {
        auto girl = clinic.TryEncounter();
        scripting::answer_headless_dialogs();
        REQUIRE(girl);
        CHECK(girl->FirstName() == "Vesna");
        CHECK(in_pool("Vesna").size() == 1);
        g_Game->NextWeek();
    }
}

TEST_CASE("meeting: a unique girl of the catacombs who beats a gang or gets away can be met again") {
    g_Dice.seed(8);
    test_game::sHeadlessGame game;
    g_Game->settings().set_value(settings::WORLD_CATACOMB_UNIQUE, sPercent(1.f));
    auto& gangs = g_Game->gang_manager();
    gangs.Gang_Gets_Girls(100);
    gangs.Gang_Gets_Items(0);
    gangs.Gang_Gets_Beast(0);
    int captured = 0, away = 0, wiped_out = 0;
    for (int i = 0; i < 300; ++i) {     // three in a hundred gangs are wiped out
        CAPTURE(i);
        empty_pool();
        // two beginners and three masters: some gangs catch one of the first and are killed by one of the others
        std::vector<std::string> names;
        for (int k = 0; k < 5; ++k) {
            names.push_back("Vesna" + std::to_string(i) + "." + std::to_string(k));
            auto girl = famous(names.back().c_str());
            girl->set_status(STATUS_CATACOMBS);
            if (k >= 2) for (SKILLS s : {SKILL_COMBAT, SKILL_MAGIC}) girl->set_skill_direct(s, 100);
            if (k >= 2) for (STATS s : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH}) girl->set_stat(s, 100);
            g_Game->girl_pool().AddGirl(girl);
        }

        gangs.AddNewGang(false);
        gangs.HireGang(0);
        sGang& gang = *gangs.GetPlayerGangs().back();
        // few men who go on looking for a long time
        gang.m_Num = 2;
        gang.m_Stats[STAT_STRENGTH] = 400;
        gang.m_Stats[STAT_CONSTITUTION] = 10;
        gangs.SetMission(gang, MISS_CATACOMBS);
        gangs.UpdateGangs();

        for (const auto& name : names) {
            const int caught = in_dungeon(name);
            const auto pool = in_pool(name);
            CHECK(caught + (int)pool.size() == 1);
            captured += caught;
            away += (int)pool.size();
            if (!pool.empty()) {
                CHECK(pool.front()->health() == 100);
                CHECK(pool.front()->is_monster());
            }
        }
        wiped_out += gangs.GetPlayerGangs().empty();
        while (!gangs.GetPlayerGangs().empty()) gangs.RemoveGang(gangs.GetPlayerGangs().back().get());
    }
    MESSAGE("captured ", captured, ", stayed ", away, ", gangs wiped out ", wiped_out);
    CHECK(captured > 5);
    CHECK(away > 5);
    CHECK(wiped_out > 2);
}
