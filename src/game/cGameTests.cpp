/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "interface/fwd.hpp"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "buildings/cDungeon.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "character/cGirlPool.h"
#include "character/pregnancy.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "cEvents.h"
#include "jobs/cJobManager.h"
#include "character/sanity.h"
#include "traits/ids.h"
#include "jobs/IGenericJob.h"
#include "character/obedience.h"
#include "cRival.h"
#include "cRng.h"
#include "cGirlTorture.h"
#include "HeadlessTestGame.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitSpec.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// Records everything the game wants to show to the player.
    struct CapturingSink : public IMessageSink {
        std::vector<std::pair<std::string, int>> messages;
        std::vector<std::string> errors;

        void message(const std::string& text, int color) override { messages.emplace_back(text, color); }
        void error(const std::string& text) override { errors.push_back(text); }

        bool has_message(const std::string& text) const {
            return std::any_of(messages.begin(), messages.end(), [&](auto& m) { return m.first == text; });
        }

        bool has_message_containing(const std::string& text) const {
            return std::any_of(messages.begin(), messages.end(),
                               [&](auto& m) { return m.first.find(text) != std::string::npos; });
        }
    };

    /// Provides a fresh, headless game with a capturing message sink; restores the previous global game afterwards.
    struct HeadlessGame {
        HeadlessGame() : sink(std::make_shared<CapturingSink>()) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});

            // Like cScreenPreparingGame::NewGame, a started game always owns a brothel and a house.
            auto& brothel = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel.m_NumRooms = 20;
            brothel.set_name("Test Brothel");
            auto& house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house.m_NumRooms = 20;
        }

        ~HeadlessGame() {
            g_Game = std::move(previous);
        }

        std::shared_ptr<CapturingSink> sink;
        std::unique_ptr<IGame> previous;
    };
}

TEST_CASE("headless game has no window manager") {
    CHECK(!has_window_manager());
}

TEST_CASE("headless game messaging") {
    HeadlessGame game;

    SUBCASE("push_message goes to the sink") {
        g_Game->push_message("hello", 3);
        REQUIRE(game.sink->messages.size() == 1);
        CHECK(game.sink->messages[0].first == "hello");
        CHECK(game.sink->messages[0].second == 3);
        CHECK(game.sink->errors.empty());
    }

    SUBCASE("error goes to the sink") {
        g_Game->error("something broke");
        REQUIRE(game.sink->errors.size() == 1);
        CHECK(game.sink->errors[0] == "something broke");
        CHECK(game.sink->messages.empty());
    }

    SUBCASE("error context is prepended") {
        {
            auto outer = g_Game->push_error_context("outer");
            auto inner = g_Game->push_error_context("inner");
            g_Game->error("failed");
        }
        g_Game->error("after");
        REQUIRE(game.sink->errors.size() == 2);
        CHECK(game.sink->errors[0] == "inner >> outer >> failed");
        CHECK(game.sink->errors[1] == "after");
    }

    SUBCASE("without a sink and without a window manager nothing crashes") {
        g_Game->set_message_sink(nullptr);
        g_Game->push_message("lost message", 0);
        g_Game->error("lost error");
        CHECK(game.sink->messages.empty());
        CHECK(game.sink->errors.empty());
    }
}

TEST_CASE("cGame::NextWeek runs end-to-end without a window manager") {
    HeadlessGame game;
    REQUIRE(!has_window_manager());
    // the empty rooms cost 2 gold each a week, and the player pays them now
    g_Game->buildings().get_building(0).m_NumRooms = 0;

    const auto before = g_Game->date();

    CHECK_NOTHROW(g_Game->NextWeek());

    SUBCASE("date advances by one week") {
        const auto& after = g_Game->date();
        CHECK(after.year == before.year);
        CHECK(after.month == before.month);
        CHECK(after.day == before.day + 7);
    }

    SUBCASE("no errors were reported") {
        CHECK(game.sink->errors.empty());
    }

    SUBCASE("zero earnings tax notice and break-even summary are captured") {
        CHECK(game.sink->has_message("You didn't earn any money so didn't get taxed."));
        CHECK(game.sink->has_message_containing("You are breaking even"));
    }

    SUBCASE("many weeks in a row, across month and year boundaries") {
        // the game uses 12 months with 30 days each
        auto days = [](const Date& d) { return (d.year * 12 + (d.month - 1)) * 30 + (d.day - 1); };
        const int weeks = 60;
        for(int i = 0; i < weeks - 1; ++i) {
            CHECK_NOTHROW(g_Game->NextWeek());
        }
        CHECK(days(g_Game->date()) == days(before) + 7 * weeks);
        CHECK(g_Game->date().year > before.year);
        CHECK(game.sink->errors.empty());
        CHECK(!game.sink->messages.empty());
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Pregnancies of girls that are not in a player building (runaways, prisoners, girls in the girl pool)
// ---------------------------------------------------------------------------------------------------------------

namespace settings {
    extern const char* PREG_DURATION_HUMAN;
    extern const char* PREG_COOL_DOWN;
    extern const char* PREG_WEEKS_GROW;
}

namespace {
    int preg_duration() { return g_Game->settings().get_integer(settings::PREG_DURATION_HUMAN); }
    int preg_cooldown() { return g_Game->settings().get_integer(settings::PREG_COOL_DOWN); }

    int num_pool_girls() {
        int count = 0;
        while (g_Game->girl_pool().GetGirl(count)) ++count;
        return count;
    }

    /// Creates a healthy, free(!) girl that is carrying a customer's child and is currently not part of any building.
    std::shared_ptr<sGirl> make_pregnant_girl(int weeks_pregnant, int type = STATUS_PREGNANT) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_Building = nullptr;
        girl->m_PregCooldown = 0;
        create_pregnancy(*girl, 1, type, g_Game->player());
        // broodmothers would get multiple births, keep it a single child for predictable assertions
        girl->m_Children.back()->m_MultiBirth = 1;
        girl->m_WeeksPreg = weeks_pregnant;
        return girl;
    }
}

TEST_CASE("pregnancy of girls outside of buildings advances") {
    HeadlessGame game;

    SUBCASE("a single step advances the pregnancy and the cooldown") {
        auto girl = make_pregnant_girl(5);
        girl->m_PregCooldown = 3;
        cGirls::HandleUncontrolledPregnancy(*girl);
        CHECK(girl->is_pregnant());
        CHECK(girl->m_WeeksPreg == 6);
        CHECK(girl->m_PregCooldown == 2);
        CHECK(girl->m_Children.size() == 1);
        CHECK(girl->m_Children[0]->m_Unborn);
        // nothing is shown to the player
        CHECK(game.sink->messages.empty());
        CHECK(girl->GetEvents().IsEmpty());
    }

    SUBCASE("runaway girl") {
        auto girl = make_pregnant_girl(7);
        g_Game->AddGirlToRunaways(girl);
        girl->m_RunAway = 20;
        REQUIRE(g_Game->GetNumRunaways() == 1);

        g_Game->NextWeek();
        // a slave could be recaptured by the authorities, which puts her into the dungeon. In both cases she was
        // updated exactly once.
        CHECK(girl->m_WeeksPreg == 8);
        CHECK(girl->is_pregnant());

        g_Game->NextWeek();
        CHECK(girl->m_WeeksPreg == 9);
    }

    SUBCASE("prison girl") {
        auto girl = make_pregnant_girl(7);
        g_Game->GetPrison().AddGirl(girl);

        g_Game->NextWeek();
        // she might have been released into the girl pool during that week, but she is updated only once
        CHECK(girl->m_WeeksPreg == 8);
        CHECK(girl->is_pregnant());
    }

    SUBCASE("girl in the girl pool") {
        auto girl = make_pregnant_girl(7);
        g_Game->girl_pool().AddGirl(girl);

        g_Game->NextWeek();
        CHECK(girl->m_WeeksPreg == 8);
    }

    SUBCASE("the cooldown of runaways and prisoners counts down") {
        auto runaway = make_pregnant_girl(0);
        runaway->clear_pregnancy();
        runaway->m_PregCooldown = 4;
        runaway->m_RunAway = 20;
        g_Game->AddGirlToRunaways(runaway);

        auto prisoner = make_pregnant_girl(0);
        prisoner->clear_pregnancy();
        prisoner->m_PregCooldown = 4;
        g_Game->GetPrison().AddGirl(prisoner);

        g_Game->NextWeek();
        CHECK(runaway->m_PregCooldown == 3);
        CHECK(prisoner->m_PregCooldown == 3);
    }
}

TEST_CASE("birth of girls outside of buildings") {
    HeadlessGame game;

    auto check_birth = [&](sGirl& girl) {
        CHECK(!girl.is_pregnant());
        CHECK(!girl.carrying_human());
        CHECK(girl.m_WeeksPreg == 0);
        CHECK(girl.m_PregCooldown == preg_cooldown());
        CHECK(girl.m_JustGaveBirth);
        CHECK(girl.m_Building == nullptr);
        CHECK(!girl.is_dead());
        // the player is not notified about the births of girls that are not under his control
        CHECK(game.sink->messages.empty());
        CHECK(girl.GetEvents().IsEmpty());
    };

    SUBCASE("human birth with a runaway") {
        auto girl = make_pregnant_girl(preg_duration() - 1);
        g_Game->AddGirlToRunaways(girl);
        cGirls::HandleUncontrolledPregnancy(*girl);
        check_birth(*girl);
        // the baby either survived (and grows up) or did not
        bool survived = girl->m_ChildrenCount[CHILD00_TOTAL_BIRTHS] == 1;
        bool died = girl->m_ChildrenCount[CHILD08_MISCARRIAGES] == 1;
        CHECK(survived != died);
        REQUIRE(girl->m_Children.size() == (survived ? 1u : 0u));
        if (survived) {
            CHECK(!girl->m_Children[0]->m_Unborn);
        }
    }

    SUBCASE("human birth with a prisoner") {
        auto girl = make_pregnant_girl(preg_duration() - 1, STATUS_PREGNANT_BY_PLAYER);
        g_Game->GetPrison().AddGirl(girl);
        cGirls::HandleUncontrolledPregnancy(*girl);
        check_birth(*girl);
        for (auto& child : girl->m_Children) {
            CHECK(child->m_IsPlayers);
            CHECK(!child->m_Unborn);
        }
    }

    SUBCASE("giving birth during the weekly update") {
        auto runaway = make_pregnant_girl(preg_duration() - 1);
        runaway->m_RunAway = 20;
        g_Game->AddGirlToRunaways(runaway);
        auto prisoner = make_pregnant_girl(preg_duration() - 1);
        g_Game->GetPrison().AddGirl(prisoner);

        g_Game->NextWeek();
        for (auto* girl : {runaway.get(), prisoner.get()}) {
            CHECK(!girl->is_pregnant());
            CHECK(girl->m_WeeksPreg == 0);
            CHECK(girl->m_PregCooldown == preg_cooldown());
            CHECK(girl->m_JustGaveBirth);
        }
    }
}

TEST_CASE("daughters of girls outside of buildings") {
    HeadlessGame game;

    auto girl = make_pregnant_girl(0);
    girl->clear_pregnancy();
    auto child = std::make_unique<sChild>(false, sChild::Girl, 1);
    child->m_Unborn = 0;
    // the constructor randomly rolls for multiple births, but we want exactly one daughter
    child->m_MultiBirth = 1;
    child->m_Age = g_Game->settings().get_integer(settings::PREG_WEEKS_GROW) - 1;
    girl->m_Children.push_back(std::move(child));
    g_Game->AddGirlToRunaways(girl);

    int pool_before = num_pool_girls();
    int dungeon_before = g_Game->dungeon().GetNumGirls();

    cGirls::HandleUncontrolledPregnancy(*girl);

    // the daughter grew up, but she is not thrown into the player's dungeon
    CHECK(girl->m_Children.empty());
    CHECK(g_Game->dungeon().GetNumGirls() == dungeon_before);
    CHECK(num_pool_girls() == pool_before + 1);
    CHECK(girl->GetEvents().IsEmpty());
}

TEST_CASE("dead girls outside of buildings are removed") {
    HeadlessGame game;

    auto runaway = make_pregnant_girl(0);
    runaway->m_RunAway = 20;
    g_Game->AddGirlToRunaways(runaway);
    auto prisoner = make_pregnant_girl(0);
    g_Game->GetPrison().AddGirl(prisoner);
    auto pooled = make_pregnant_girl(0);
    g_Game->girl_pool().AddGirl(pooled);

    // e.g. girls that died in childbirth
    runaway->set_stat(STAT_HEALTH, 0);
    prisoner->set_stat(STAT_HEALTH, 0);
    pooled->set_stat(STAT_HEALTH, 0);
    g_Game->NextWeek();

    // (the prisoner might have been released into the pool and the runaway recaptured, so check everywhere)
    CHECK(g_Game->GetNumRunaways() == 0);
    CHECK(g_Game->GetPrison().get_index(prisoner.get()) < 0);    // the town brings new ones
    for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) {
        CHECK(girl != prisoner.get());
        CHECK(girl != pooled.get());
        CHECK(girl != runaway.get());
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Girls keep earning money after a saved game is loaded
// ---------------------------------------------------------------------------------------------------------------

namespace {
    /// A free girl that works as a cleaner in the test brothel. Cleaners get a fixed wage, so every girl that
    /// works earns money.
    /// random girls come with random traits, which can make obedience tests flaky
    void clear_traits(sGirl& girl) {
        for (const auto& info : girl.get_trait_info()) {
            girl.lose_trait(info.trait->name().c_str());
        }
    }

    sGirl& add_cleaner(cBuilding& brothel) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->remove_status(STATUS_SLAVE);
        // random traits (e.g. Iron Will, Rebellious) can make even an obedient girl refuse to work now and then,
        // which made the tests that expect every cleaner to be paid fail in about 3% of the runs
        clear_traits(*girl);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 100);
        girl->m_Money = 0;
        brothel.add_girl(girl);
        girl->m_DayJob = JOB_CLEANING;
        girl->m_NightJob = JOB_CLEANING;
        return *girl;
    }

    std::vector<tinyxml2::XMLElement*> saved_brothel_girls(tinyxml2::XMLElement& root) {
        std::vector<tinyxml2::XMLElement*> result;
        auto* girls = root.FirstChildElement("Buildings")->FirstChildElement("Brothel")->FirstChildElement("Girls");
        for (auto* el = girls->FirstChildElement("Girl"); el; el = el->NextSiblingElement("Girl")) {
            result.push_back(el);
        }
        return result;
    }

    /// Replaces the current game by a game loaded from `root`, like the load game screen does.
    void load_game(HeadlessGame& game, const tinyxml2::XMLElement& root) {
        g_Game = IGame::CreateGame();
        g_Game->set_message_sink(game.sink);
        g_Game->LoadGame(root, [](std::string) {});
    }

    std::vector<std::uint64_t> ids_of_all_girls() {
        std::vector<std::uint64_t> ids;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { ids.push_back(girl.GetID()); });
        }
        for (auto& girl : g_Game->dungeon().girls()) ids.push_back(girl.m_Girl->GetID());
        for (auto& girl : g_Game->GetRunaways()) ids.push_back(girl->GetID());
        g_Game->GetPrison().apply([&](sGirl& girl) { ids.push_back(girl.GetID()); });
        for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) ids.push_back(girl->GetID());
        g_Game->GetSlaveMarket().apply([&](sGirl& girl) { ids.push_back(girl.GetID()); });
        return ids;
    }
}

TEST_CASE("girls created after loading a game do not reuse the ids of loaded girls") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    add_cleaner(brothel);
    add_cleaner(brothel);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);

    // A game that was played for a long time has girls with large ids. When the program is started again, it
    // counts new ids from the beginning, so they have to skip the ids of the loaded girls.
    const std::uint64_t large_id = 1'000'000'000'000ull;
    auto saved = saved_brothel_girls(*root);
    REQUIRE(saved.size() == 2);
    saved[0]->SetAttribute("ID", large_id);
    saved[1]->SetAttribute("ID", large_id + 1);

    load_game(game, *root);
    auto& loaded = g_Game->buildings().get_building(0);
    REQUIRE(loaded.num_girls() == 2);
    CHECK(loaded.get_girl(0)->GetID() == large_id);
    CHECK(loaded.get_girl(1)->GetID() == large_id + 1);

    for (int i = 0; i < 5; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        CHECK(girl->GetID() > large_id + 1);
    }
}

TEST_CASE("girls earn money after a game with duplicate girl ids is loaded") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    add_cleaner(brothel);
    add_cleaner(brothel);
    add_cleaner(brothel);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);

    // Saves from earlier versions can contain several girls with the same id: a girl bought after loading a game
    // could get the id of a girl that was already in the brothel.
    auto saved = saved_brothel_girls(*root);
    REQUIRE(saved.size() == 3);
    saved[1]->SetAttribute("ID", saved[0]->Unsigned64Attribute("ID"));
    saved[2]->SetAttribute("ID", saved[0]->Unsigned64Attribute("ID"));

    load_game(game, *root);
    auto& loaded = g_Game->buildings().get_building(0);
    REQUIRE(loaded.num_girls() == 3);

    SUBCASE("every girl has her own id") {
        auto ids = ids_of_all_girls();
        std::sort(ids.begin(), ids.end());
        CHECK(std::adjacent_find(ids.begin(), ids.end()) == ids.end());
    }

    SUBCASE("every working girl is paid") {
        g_Game->NextWeek();
        CHECK(game.sink->errors.empty());
        for (int i = 0; i < loaded.num_girls(); ++i) {
            auto* girl = loaded.get_girl(i);
            CAPTURE(i);
            CHECK(girl->m_Money > 0);
        }
    }
}

TEST_CASE("girls earn money after saving and loading a game") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    for (int i = 0; i < 4; ++i) add_cleaner(brothel);
    g_Game->NextWeek();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    load_game(game, *root);

    auto& loaded = g_Game->buildings().get_building(0);
    REQUIRE(loaded.num_girls() == 4);
    std::vector<int> money_before;
    for (int i = 0; i < loaded.num_girls(); ++i) money_before.push_back(loaded.get_girl(i)->m_Money);
    long gold_before = g_Game->gold().ival();

    g_Game->NextWeek();
    // (a new girl may have joined during the week)
    REQUIRE(loaded.num_girls() >= (int)money_before.size());
    for (int i = 0; i < (int)money_before.size(); ++i) {
        CAPTURE(i);
        CHECK(loaded.get_girl(i)->m_Money > money_before[i]);
    }
    // the wages were paid from the player's gold
    CHECK(g_Game->gold().ival() != gold_before);
}

TEST_CASE("estimated refusal chance shown in the job lists") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    // Not a random girl: traits like Meek, Dependent or Mind Fucked raise her effective obedience, so lowering the
    // base value would not always lower the obedience the estimate sees (that made this test fail now and then).
    auto plain = std::make_shared<sGirl>(false);
    plain->set_stat(STAT_HEALTH, 100);
    plain->set_stat(STAT_TIREDNESS, 0);
    plain->set_stat(STAT_OBEDIENCE, 100);
    plain->set_stat(STAT_PCLOVE, 100);
    brothel.add_girl(plain);
    plain->m_DayJob = JOB_CLEANING;
    plain->m_NightJob = JOB_CLEANING;
    auto& girl = *plain;
    REQUIRE(girl.get_mod_stat(STAT_OBEDIENCE) == 0);
    auto& jobs = g_Game->job_manager();
    const auto* cleaning = jobs.get_job(JOB_CLEANING);
    REQUIRE(cleaning != nullptr);

    SUBCASE("an obedient girl who loves you does not refuse") {
        girl.set_stat(STAT_HAPPINESS, 100);
        CHECK(cleaning->EstimateRefuseChance(girl) == 0);
    }

    SUBCASE("lower obedience means a higher chance to refuse") {
        // cleaning asks little (level 0 of the willingness), so only an unhappy, disobedient girl refuses it
        girl.set_stat(STAT_PCLOVE, 0);
        girl.set_stat(STAT_SPIRIT, 50);
        girl.set_stat(STAT_HAPPINESS, 20);
        girl.set_stat(STAT_OBEDIENCE, 80);
        int obedient = cleaning->EstimateRefuseChance(girl);
        girl.set_stat(STAT_OBEDIENCE, 10);
        int disobedient = cleaning->EstimateRefuseChance(girl);
        CHECK(obedient >= 0);
        CHECK(disobedient <= 100);
        CHECK(disobedient > obedient);
    }

    SUBCASE("the estimate does not use random numbers") {
        girl.set_stat(STAT_OBEDIENCE, 30);
        girl.set_stat(STAT_PCLOVE, 0);
        int first = cleaning->EstimateRefuseChance(girl);
        for (int i = 0; i < 20; ++i) {
            CHECK(cleaning->EstimateRefuseChance(girl) == first);
        }
    }

    SUBCASE("jobs without a refusal check show no chance") {
        CHECK(jobs.get_job(JOB_MATRON)->EstimateRefuseChance(girl) == -1);
        CHECK(jobs.get_job(JOB_RESTING)->EstimateRefuseChance(girl) == -1);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Obedience rework: work habit, refusals and the weekly summary
// ---------------------------------------------------------------------------------------------------------------

TEST_CASE("work habit gain depends on obedience") {
    cRng rng;
    CHECK(obedience::work_habit_gain(0, rng) == 2);
    CHECK(obedience::work_habit_gain(24, rng) == 2);
    CHECK(obedience::work_habit_gain(25, rng) == 1);
    CHECK(obedience::work_habit_gain(49, rng) == 1);
    CHECK(obedience::work_habit_gain(90, rng) == 0);
    CHECK(obedience::work_habit_gain(100, rng) == 0);

    // between 50 and 75 she gains with 50% chance, between 75 and 90 with 20% chance
    int mid = 0, high = 0;
    for (int i = 0; i < 2000; ++i) {
        mid += obedience::work_habit_gain(60, rng);
        high += obedience::work_habit_gain(80, rng);
    }
    CHECK(mid > 850);
    CHECK(mid < 1150);
    CHECK(high > 300);
    CHECK(high < 500);
}

TEST_CASE("weekly obedience update") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& girl = add_cleaner(brothel);
    girl.set_stat(STAT_OBEDIENCE, 20);
    auto& tracker = girl.m_ObedienceTracker;
    cRng rng;

    SUBCASE("a week of work builds up her habit") {
        obedience::record_shift(girl, false, true);
        obedience::record_shift(girl, true, true);
        obedience::update_weekly(girl, rng);
        CHECK(girl.get_base_stat(STAT_OBEDIENCE) == 22);
        CHECK(tracker.WorkedLastWeek == 1);
        CHECK(tracker.AssignedLastWeek == 2);
        CHECK(tracker.RefusedLastWeek == 1);
        CHECK_FALSE(tracker.worked_all_shifts_last_week());
        CHECK(tracker.Log.empty());
    }

    SUBCASE("refusing every shift neither builds the habit nor lowers obedience") {
        obedience::record_shift(girl, true, true);
        obedience::record_shift(girl, true, true);
        obedience::update_weekly(girl, rng);
        CHECK(girl.get_base_stat(STAT_OBEDIENCE) == 20);
        CHECK(tracker.recent_refusals() == 2);
    }

    SUBCASE("free time and treatments are not work") {
        obedience::record_shift(girl, false, false);
        obedience::update_weekly(girl, rng);
        CHECK(girl.get_base_stat(STAT_OBEDIENCE) == 20);
        CHECK(tracker.AssignedLastWeek == 0);
    }

    SUBCASE("refusals are remembered for two weeks") {
        obedience::record_shift(girl, true, true);
        obedience::update_weekly(girl, rng);
        CHECK(tracker.recent_refusals() == 1);
        obedience::update_weekly(girl, rng);
        CHECK(tracker.recent_refusals() == 1);
        obedience::update_weekly(girl, rng);
        CHECK(tracker.recent_refusals() == 0);
    }

    SUBCASE("summary lists the reasons") {
        obedience::change(girl, 2, "work habit");
        obedience::change(girl, -1, "exhausted");
        obedience::change(girl, 1, "work habit");
        CHECK(obedience::summary(tracker) == "Obedience +2 this week (work habit +3, exhausted -1).");
    }
}

TEST_CASE("working girls are counted by the obedience system") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& worker = add_cleaner(brothel);
    auto& resting = add_cleaner(brothel);
    resting.m_DayJob = JOB_RESTING;
    resting.m_NightJob = JOB_RESTING;
    clear_traits(worker);
    // With obedience 30, cleaning still has a refuse chance of about 25% per shift (15% even at 45), so the worker
    // sometimes refused and the test failed now and then. At 80 the chance is 0, so she works both shifts for sure.
    // (The work habit only adds a point by chance at this level; its amounts are tested in "work habit gain depends on obedience".)
    worker.set_stat(STAT_OBEDIENCE, 80);
    worker.set_stat(STAT_HAPPINESS, 80);
    worker.set_stat(STAT_LUST, 0);
    REQUIRE(g_Game->job_manager().get_job(JOB_CLEANING)->EstimateRefuseChance(worker) == 0);

    g_Game->NextWeek();
    CHECK(game.sink->errors.empty());
    // an obedient cleaner who loves you does not refuse
    CHECK(worker.m_ObedienceTracker.WorkedLastWeek == 2);
    CHECK(worker.m_ObedienceTracker.worked_all_shifts_last_week());
    CHECK(worker.get_base_stat(STAT_OBEDIENCE) >= 80);
    CHECK(resting.m_ObedienceTracker.AssignedLastWeek == 0);
}

TEST_CASE("obedience tracker is saved, and removed traits of old saves are ignored") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& girl = add_cleaner(brothel);
    girl.m_ObedienceTracker.RefusedLastWeek = 2;
    girl.m_ObedienceTracker.WorkedLastWeek = 1;
    girl.m_ObedienceTracker.AssignedLastWeek = 3;
    girl.m_ObedienceTracker.Praised = true;

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);

    // a save from before the rework contains the "Refused Job" traits
    auto saved = saved_brothel_girls(*root);
    REQUIRE(saved.size() == 1);
    auto* traits = saved[0]->FirstChildElement("Traits");
    REQUIRE(traits != nullptr);
    auto* old_trait = doc.NewElement("Trait");
    traits->InsertEndChild(old_trait);
    old_trait->SetAttribute("Name", "Refused Job II");
    old_trait->SetAttribute("Type", "Dynamic");
    old_trait->SetAttribute("Remaining", 2);
    old_trait->SetAttribute("Block", false);

    load_game(game, *root);
    auto& loaded = *g_Game->buildings().get_building(0).get_girl(0);
    CHECK(loaded.m_ObedienceTracker.RefusedLastWeek == 2);
    CHECK(loaded.m_ObedienceTracker.WorkedLastWeek == 1);
    CHECK(loaded.m_ObedienceTracker.AssignedLastWeek == 3);
    CHECK(loaded.m_ObedienceTracker.Praised);
    CHECK(game.sink->errors.empty());
}

TEST_CASE("positive ways to raise obedience") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& girl = add_cleaner(brothel);
    clear_traits(girl);
    girl.set_stat(STAT_OBEDIENCE, 60);
    cRng rng;

    SUBCASE("a matron gives a lasting +1 with the recorded chance") {
        int gained = 0;
        for (int i = 0; i < 400; ++i) {
            girl.set_stat(STAT_OBEDIENCE, 60);
            girl.m_ObedienceTracker.MatronChance = 50;
            obedience::update_weekly(girl, rng);
            gained += girl.get_base_stat(STAT_OBEDIENCE) - 60;
            CHECK(girl.m_ObedienceTracker.MatronChance == 0);
        }
        CHECK(gained > 150);
        CHECK(gained < 250);
    }

    SUBCASE("content girls who love you grow more obedient") {
        int gained = 0;
        for (int i = 0; i < 200; ++i) {
            girl.set_stat(STAT_OBEDIENCE, 60);
            girl.set_stat(STAT_HAPPINESS, 90);
            girl.set_stat(STAT_PCLOVE, 100);
            girl.set_stat(STAT_TIREDNESS, 0);
            cGirls::updateGirlTurnStats(girl);
            gained += girl.get_base_stat(STAT_OBEDIENCE) - 60;
        }
        // 50% for being content and 50% for trusting you: about one point per week
        CHECK(gained > 150);
        CHECK(gained < 250);
    }

    SUBCASE("drug withdrawal lowers obedience only temporarily") {
        // Not a random girl: a random girl may have traits that keep her from becoming an alcoholic (and they cannot
        // all be removed), or alcohol in her inventory, which she would drink instead of going through withdrawal.
        // Both made this test fail now and then.
        sGirl plain(false);
        plain.set_stat(STAT_OBEDIENCE, 60);
        plain.gain_trait(traits::ALCOHOLIC);
        REQUIRE(plain.has_active_trait(traits::ALCOHOLIC));
        plain.m_Withdrawals = 5;
        cGirls::UseItems(plain);
        CHECK(plain.get_base_stat(STAT_OBEDIENCE) == 60);
        CHECK(plain.obedience() < 60);
    }
}

TEST_CASE("obedience in the dungeon") {
    HeadlessGame game;
    auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
    auto* raw = girl.get();
    clear_traits(*raw);
    raw->set_slave();
    raw->set_stat(STAT_OBEDIENCE, 20);
    raw->set_stat(STAT_HAPPINESS, 50);
    raw->set_stat(STAT_PCLOVE, 10);
    raw->set_stat(STAT_HEALTH, 80);
    raw->set_stat(STAT_TIREDNESS, 0);
    g_Game->dungeon().AddGirl(std::move(girl), DUNGEON_GIRLWHIM);
    auto* dgirl = g_Game->dungeon().GetGirl(g_Game->dungeon().GetGirlPos(raw));
    REQUIRE(dgirl != nullptr);

    SUBCASE("order is the gentle default") {
        CHECK(dgirl->m_Regime == EDungeonRegime::ORDER);
        g_Game->dungeon().Update();
        CHECK(raw->get_base_stat(STAT_OBEDIENCE) == 23);
        CHECK(raw->health() >= 80);
    }

    SUBCASE("isolation is faster") {
        dgirl->m_Regime = EDungeonRegime::ISOLATION;
        g_Game->dungeon().Update();
        CHECK(raw->get_base_stat(STAT_OBEDIENCE) == 24);
    }

    SUBCASE("a girl that was not tortured is grateful when released") {
        auto& brothel = g_Game->buildings().get_building(0);
        int before = raw->obedience();
        g_Game->dungeon().ReleaseGirl(g_Game->dungeon().GetGirlPos(raw), brothel);
        CHECK(raw->obedience() == before + 5);
    }

    SUBCASE("a tortured girl is not") {
        auto& brothel = g_Game->buildings().get_building(0);
        dgirl->m_EverTortured = true;
        int before = raw->obedience();
        g_Game->dungeon().ReleaseGirl(g_Game->dungeon().GetGirlPos(raw), brothel);
        CHECK(raw->obedience() == before);
    }
}

TEST_CASE("torture has diminishing returns") {
    CHECK(torture_obedience_gain(10, 0) == 10);
    CHECK(torture_obedience_gain(10, 40) == 10);
    CHECK(torture_obedience_gain(10, 70) == 5);
    CHECK(torture_obedience_gain(10, 94) == 1);
    CHECK(torture_obedience_gain(10, 100) == 0);
    CHECK(torture_obedience_gain(4, 70) == 2);
}

TEST_CASE("one refuse chance replaces rebelliousness") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& girl = add_cleaner(brothel);
    clear_traits(girl);
    girl.set_stat(STAT_PCLOVE, 0);
    girl.set_stat(STAT_PCFEAR, 0);
    // unhappy, so that a disobedient girl refuses even simple orders (level 0 of the willingness)
    girl.set_stat(STAT_HAPPINESS, 20);
    girl.set_stat(STAT_SPIRIT, 50);

    SUBCASE("obedience drives the chance") {
        girl.set_stat(STAT_OBEDIENCE, 0);
        int low = girl.refuse_chance(EActivity::GENERIC);
        girl.set_stat(STAT_OBEDIENCE, 50);
        int mid = girl.refuse_chance(EActivity::GENERIC);
        girl.set_stat(STAT_OBEDIENCE, 90);
        int high = girl.refuse_chance(EActivity::GENERIC);
        CHECK(low > mid);
        CHECK(mid >= high);
        CHECK(high == 0);
        CHECK(low < 100);
    }

    SUBCASE("love and spirit shift the chance") {
        girl.set_stat(STAT_OBEDIENCE, 0);
        int neutral = girl.refuse_chance(EActivity::GENERIC);
        girl.set_stat(STAT_PCLOVE, 100);
        CHECK(girl.refuse_chance(EActivity::GENERIC) < neutral);
        girl.set_stat(STAT_PCLOVE, 0);
        girl.set_stat(STAT_SPIRIT, 100);
        CHECK(girl.refuse_chance(EActivity::GENERIC) > neutral);
    }

    SUBCASE("a broken will always obeys") {
        girl.set_stat(STAT_OBEDIENCE, 0);
        girl.gain_trait(traits::BROKEN_WILL);
        CHECK(girl.refuse_chance(EActivity::GENERIC) == 0);
        for (int i = 0; i < 50; ++i) {
            CHECK_FALSE(girl.disobey_check(EActivity::GENERIC));
        }
    }

    SUBCASE("the roll matches the chance") {
        girl.set_stat(STAT_OBEDIENCE, 0);
        int chance = girl.refuse_chance(EActivity::GENERIC);
        REQUIRE(chance > 10);
        REQUIRE(chance < 90);
        int refused = 0;
        for (int i = 0; i < 2000; ++i) {
            girl.set_stat(STAT_PCLOVE, 0);
            girl.set_stat(STAT_PCFEAR, 0);
            if (girl.disobey_check(EActivity::GENERIC)) ++refused;
        }
        CHECK(refused > 20 * (chance - 5));
        CHECK(refused < 20 * (chance + 5));
    }

    SUBCASE("the girl lists show the refuse chance of her jobs") {
        girl.set_stat(STAT_OBEDIENCE, 20);
        int expected = g_Game->job_manager().get_job(JOB_CLEANING)->EstimateRefuseChance(girl);
        CHECK(girl.job_refuse_chance() == expected);
        auto detail = girl.GetDetail("RefuseChance");
        CHECK(detail.fmt_ == std::to_string(expected) + "%");
    }
}

TEST_CASE("very horny girls") {
    HeadlessGame game;
    auto& brothel = g_Game->buildings().get_building(0);
    auto& girl = add_cleaner(brothel);
    clear_traits(girl);
    girl.set_stat(STAT_LIBIDO, 50);

    SUBCASE("release lowers lust") {
        girl.set_stat(STAT_LUST, 100);
        girl.lust_release_regular();
        CHECK(girl.lust() < 100);
        int after_one = girl.lust();
        girl.lust_release_spent();
        CHECK(girl.lust() < after_one);
    }

    SUBCASE("the shown refuse chance includes masturbating instead of working") {
        const auto* cleaning = g_Game->job_manager().get_job(JOB_CLEANING);
        girl.set_stat(STAT_LUST, 50);
        int calm = cleaning->EstimateRefuseChance(girl);
        girl.set_stat(STAT_LUST, 100);
        int horny = cleaning->EstimateRefuseChance(girl);
        CHECK(horny >= calm + 25);
    }
}


// ---------------------------------------------------------------------------------------------------------------
// Sanity
// ---------------------------------------------------------------------------------------------------------------

TEST_CASE("sanity affects work and can break a girl") {
    HeadlessGame game;
    sGirl girl(false);
    girl.set_stat(STAT_HEALTH, 100);

    SUBCASE("performance penalty starts below -25") {
        girl.set_stat(STAT_SANITY, 0);
        CHECK(sanity::performance_penalty(girl) == 0);
        girl.set_stat(STAT_SANITY, -25);
        CHECK(sanity::performance_penalty(girl) == 0);
        girl.set_stat(STAT_SANITY, -45);
        CHECK(sanity::performance_penalty(girl) == 10);
        girl.set_stat(STAT_SANITY, -100);
        CHECK(sanity::performance_penalty(girl) == 37);
    }

    SUBCASE("breakdowns only happen below -50") {
        girl.set_stat(STAT_SANITY, -49);
        CHECK(sanity::breakdown_chance(girl) == 0);
        girl.set_stat(STAT_SANITY, -50);
        CHECK(sanity::breakdown_chance(girl) == 5);
        girl.set_stat(STAT_SANITY, -100);
        CHECK(sanity::breakdown_chance(girl) == 30);
    }

    SUBCASE("a happy girl recovers, a miserable one declines") {
        girl.set_stat(STAT_SANITY, -10);
        girl.set_stat(STAT_HAPPINESS, 90);
        sanity::handle_weekly(girl);
        CHECK(girl.sanity() == -9);
        girl.set_stat(STAT_HAPPINESS, 5);
        sanity::handle_weekly(girl);
        CHECK(girl.sanity() == -10);
    }

    SUBCASE("sanity can be negative") {
        girl.set_stat(STAT_SANITY, -80);
        CHECK(girl.sanity() == -80);
    }
}

TEST_CASE("therapy treatments can be assigned for the problems they treat") {
    HeadlessGame game;
    auto& jobs = g_Game->job_manager();
    sGirl girl(false);
    girl.set_stat(STAT_HEALTH, 100);
    girl.set_stat(STAT_SANITY, 0);
    const auto* therapy = jobs.get_job(JOB_THERAPY);
    const auto* extreme = jobs.get_job(JOB_EXTHERAPY);
    const auto* rehab = jobs.get_job(JOB_REHAB);
    REQUIRE(therapy);
    REQUIRE(extreme);
    REQUIRE(rehab);

    // nothing to treat
    CHECK_FALSE(therapy->IsJobValid(girl, false).IsValid);
    CHECK_FALSE(extreme->IsJobValid(girl, false).IsValid);
    CHECK_FALSE(rehab->IsJobValid(girl, false).IsValid);

    SUBCASE("traits") {
        // These used to be listed in a part of the file that was never read, so the treatments could never be given.
        girl.gain_trait(traits::NERVOUS);
        CHECK(therapy->IsJobValid(girl, false).IsValid);
        girl.gain_trait(traits::ALCOHOLIC);
        CHECK(rehab->IsJobValid(girl, false).IsValid);
        girl.gain_trait(traits::MIND_FUCKED);
        CHECK(extreme->IsJobValid(girl, false).IsValid);
    }

    SUBCASE("sanity") {
        girl.set_stat(STAT_SANITY, -10);
        CHECK(therapy->IsJobValid(girl, false).IsValid);
        CHECK_FALSE(extreme->IsJobValid(girl, false).IsValid);
        girl.set_stat(STAT_SANITY, -60);
        CHECK(extreme->IsJobValid(girl, false).IsValid);
    }
}

TEST_CASE("jobs that a girl's body makes impossible cannot be assigned") {
    HeadlessGame game;
    auto& jobs = g_Game->job_manager();
    sGirl girl(false);
    girl.set_stat(STAT_HEALTH, 100);
    const auto* singer = jobs.get_job(JOB_SINGER);
    const auto* piano = jobs.get_job(JOB_PIANO);
    REQUIRE(singer);
    REQUIRE(piano);
    CHECK(singer->IsJobValid(girl, false).IsValid);
    CHECK(piano->IsJobValid(girl, false).IsValid);

    girl.gain_trait(traits::MUTE);
    CHECK_FALSE(singer->IsJobValid(girl, false).IsValid);
    girl.gain_trait(traits::NO_HANDS);
    CHECK_FALSE(piano->IsJobValid(girl, false).IsValid);
}

TEST_CASE("items cannot change AskPrice") {
    HeadlessGame game;
    REQUIRE(g_Game->inventory_manager().GetRandomItem());
    CHECK_FALSE(g_Game->inventory_manager().GetRandomItem([](const sInventoryItem& item) {
        return std::any_of(item.m_Effects.begin(), item.m_Effects.end(), [](const auto& effect) {
            return effect.m_Affects == sEffect::Stat && effect.m_EffectID == STAT_ASKPRICE;
        });
    }));
}

TEST_CASE("refinement matters for rich clients and elegant jobs") {
    HeadlessGame game;

    SUBCASE("rich clients like manners, poor ones dislike airs") {
        CHECK(cGirls::refinement_happiness_mod(0, 1) == 0);
        CHECK(cGirls::refinement_happiness_mod(90, 1) == 5);
        CHECK(cGirls::refinement_happiness_mod(-100, 1) == -5);
        CHECK(cGirls::refinement_happiness_mod(90, 2) == 0);
        CHECK(cGirls::refinement_happiness_mod(40, 3) == 0);
        CHECK(cGirls::refinement_happiness_mod(100, 3) == -3);
    }

    SUBCASE("only rich clients pay extra") {
        CHECK(cGirls::refinement_price_bonus(100, 100, 1) == 25);
        CHECK(cGirls::refinement_price_bonus(100, 40, 1) == 10);
        CHECK(cGirls::refinement_price_bonus(100, -50, 1) == 0);
        CHECK(cGirls::refinement_price_bonus(100, 100, 3) == 0);
    }

    SUBCASE("a refined girl is a better escort and dealer") {
        sGirl girl(false);
        girl.set_stat(STAT_HEALTH, 100);
        for (auto job : {JOB_ESCORT, JOB_DEALER}) {
            const auto* data = g_Game->job_manager().get_job(job);
            REQUIRE(data);
            girl.set_stat(STAT_REFINEMENT, -60);
            double crude = data->GetPerformance(girl, true);
            girl.set_stat(STAT_REFINEMENT, 80);
            double refined = data->GetPerformance(girl, true);
            CHECK(refined > crude);
        }
    }

    SUBCASE("a very refined girl counts as elegant for customers") {
        sGirl girl(false);
        girl.set_stat(STAT_REFINEMENT, 0);
        cGirls::CalculateGirlType(girl);
        CHECK_FALSE(cGirls::CheckGirlType(girl, FETISH_ELEGANT));
        girl.set_stat(STAT_REFINEMENT, 100);
        cGirls::CalculateGirlType(girl);
        CHECK(cGirls::CheckGirlType(girl, FETISH_ELEGANT));
    }
}

TEST_CASE("level, fame and constitution are balanced against looks and skill") {
    HeadlessGame game;

    SUBCASE("level helps work up to level 10") {
        CHECK(cGirls::level_performance_bonus(0) == 0);
        CHECK(cGirls::level_performance_bonus(10) == 30);
        CHECK(cGirls::level_performance_bonus(20) == 30);    // only up to level 10 (the job analysis)
        CHECK(cGirls::level_performance_bonus(30) == 30);
    }

    SUBCASE("level alone does not max out the price") {
        sGirl girl(false);
        for (auto stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONFIDENCE, STAT_INTELLIGENCE, STAT_FAME})
            girl.set_stat(stat, 0);
        girl.set_stat(STAT_LEVEL, 10);
        cGirls::UpdateAskPrice(girl, false);
        CHECK(girl.askprice() == 30);
        girl.set_stat(STAT_BEAUTY, 100);
        cGirls::UpdateAskPrice(girl, false);
        CHECK(girl.askprice() == 70);
    }

    SUBCASE("stamina limits how many customers she takes") {
        CHECK(cGirls::customers_per_shift(100, 100, 100, 100) == 8);
        CHECK(cGirls::customers_per_shift(100, 100, 100, 20) == 4);
        CHECK(cGirls::customers_per_shift(50, 50, 0, 100) == 4);
        CHECK(cGirls::customers_per_shift(0, 0, 0, 0) == 2);
    }
}

namespace {
    /// The names of a file in Resources/Data; its first line says how many there are, and none is there twice.
    std::set<std::string> names_in(const std::string& file) {
        std::ifstream in("Resources/Data/" + file);
        REQUIRE(in.good());
        std::string line;
        std::getline(in, line);
        const int announced = std::stoi(line);
        std::set<std::string> names;
        int count = 0;
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.empty()) continue;
            ++count;
            names.insert(line);
        }
        CHECK(count == announced);
        CHECK(names.size() == static_cast<std::size_t>(count));
        return names;
    }

    void check_names(const std::set<std::string>& names, bool there, std::initializer_list<const char*> some) {
        for (const char* name : some) {
            CAPTURE(name);
            CHECK((names.count(name) == 1) == there);
        }
    }
}

TEST_CASE("the list of girls' names has no names of men, and only names") {
    const auto names = names_in("RandomGirlNames.txt");
    check_names(names, false, {"Adam", "Albert", "Andrew", "Anthony", "Antonio", "Arthur", "Brian", "Carl", "Carlos", "Charles",
                               "Christopher", "Daniel", "David", "Dennis", "Donald", "Edward", "Eric", "Eugene", "Francis", "Frank",
                               "Gabriel", "Gary", "George", "Gerald", "Gregory", "Harold", "Henry", "Jack", "James", "Jan", "Jason",
                               "Jeffrey", "Jeremy", "Jesus", "Joe", "John", "Jose", "Joseph", "Joshua", "Juan", "Justin", "Kamil",
                               "Karel", "Keith", "Kenneth", "Kevin", "Larry", "Lawrence", "Louis", "Mario", "Mark", "Martin",
                               "Matthew", "Maxim", "Michael", "Michal", "Norman", "Oscar", "Patrick", "Paul", "Peter", "Raymond",
                               "Richard", "Robert", "Ronald", "Russell", "Ryan", "Samuel", "Scott", "Sean", "Stephen", "Steven",
                               "Thomas", "Timothy", "Victor", "Walter", "William"});
    check_names(names, false, {"Angle", "Ashamed", "Heater", "Hyundai", "Llv", "Many", "Miss", "Numbers", "Pasty"});
    check_names(names, true, {"Anna", "Catherine", "Elizabeth", "Heather", "Maria", "Robin", "Sydney"});
}

TEST_CASE("the list of boys' names has no names of women") {
    const auto names = names_in("RandomBoysNames.txt");
    check_names(names, false, {"Antonia", "Ashley", "Bella", "Carol", "Connie", "Erin", "Frances", "Gail", "Joan", "Jocelyn", "Lauren",
                               "Lindsay", "Lynn", "Maria", "Marie", "Mary", "Mercedes", "Numbers", "Patricia", "Samara", "Shirley",
                               "Stacy", "Vivian", "Whitney"});
    check_names(names, true, {"Adam", "Henry", "John", "Martin", "Robin", "Sydney", "William"});
}

TEST_CASE("the same dice give the same game, whatever was played before it") {
    // the shop and the things of the girls were in the order of their places in memory, and the league went by the IDs
    auto play = [](unsigned dice) {
        g_Dice.seed(dice);
        test_game::sHeadlessGame game;
        g_Game->rivals().CreateStartingRivals();
        g_Game->gold().misc_credit(50000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::ARENA});
        std::string story;
        for (int week = 0; week < 25; ++week) {
            for (cBuilding* building : {game.brothel, &arena}) {
                if (building->num_girls() >= 8) continue;
                auto girl = g_Game->CreateRandomGirl(SpawnReason::RECRUITED);
                for (int i = 0; i < 4; ++i) girl->add_item(g_Game->inventory_manager().GetRandomItem(), 1);
                girl->m_Money = 2000;       // she goes shopping
                building->add_girl(girl);
                girl->m_NightJob = building == &arena ? JOB_FIGHTARENAGIRLS : JOB_WHOREBROTHEL;
            }
            g_Game->NextWeek();
            for (const auto& message : game.sink->messages) story += message.first + "\n";
            game.sink->messages.clear();
            story += std::to_string(g_Game->gold().ival()) + " gold, dice " + std::to_string(g_Dice.random(1000000)) + "\n";
        }
        return story;
    };
    for (unsigned dice : {11u, 12u, 13u}) {
        CAPTURE(dice);
        const std::string first = play(dice);
        play(dice + 100);
        const std::string second = play(dice);
        const auto differs = std::mismatch(first.begin(), first.end(), second.begin(), second.end()).first - first.begin();
        CAPTURE(first.substr(std::max<long>(0, differs - 100), 200));
        CHECK(first == second);
    }
}
