/*
 * Tests for stage 2c of the rebuild: the law, debts and slavery (see CHANGES.md and the study of enslavement, law and
 * debts).
 */

#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Law.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "character/cPlayer.h"
#include "Constants.h"

TEST_CASE("law: suspicion falls by a tenth each week, at least 2, and raids start above 20") {
    CHECK(law::weekly_decay(0) == 0);
    CHECK(law::weekly_decay(1) == 1);
    CHECK(law::weekly_decay(15) == 2);
    CHECK(law::weekly_decay(50) == 5);
    CHECK(law::weekly_decay(100) == 10);

    CHECK(law::raid_chance(20, 0, 0) == 0);
    CHECK(law::raid_chance(21, 0, 0) == 1);
    CHECK(law::raid_chance(60, 0, 0) == 40);
    // 100 gold a week halve the raids, 300 leave a quarter
    CHECK(law::raid_chance(60, 100, 0) == 20);
    CHECK(law::raid_chance(60, 300, 0) == 10);
    // a rival with influence can stitch you up, but not below the threshold
    CHECK(law::raid_chance(60, 0, 40) == 50);
    CHECK(law::raid_chance(10, 0, 40) == 0);

    CHECK(law::racket_suspicion(24) == 0);
    CHECK(law::racket_suspicion(120) == 4);

    CHECK(law::warning_text(29, 0, 0).empty());
    CHECK(law::warning_text(40, 0, 0).find("20% chance") != std::string::npos);
}

TEST_CASE("law: suspicion stays within 0 and 100, without damping, and notes what raised it") {
    test_game::sHeadlessGame game;
    cPlayer& player = g_Game->player();
    player.suspicion(-player.suspicion());
    CHECK(player.suspicion() == 0);
    player.suspicion(-10);
    CHECK(player.suspicion() == 0);
    player.suspicion(30, "extortion");
    CHECK(player.suspicion() == 30);
    player.suspicion(80, "kidnapping");
    CHECK(player.suspicion() == 100);

    player.new_suspicion_week();
    player.suspicion(5, "extortion");
    auto sources = player.suspicion_sources(3);
    REQUIRE(sources.size() == 2);
    CHECK(sources[0].first == "kidnapping");
    CHECK(sources[0].second == 80);
    CHECK(sources[1].first == "extortion");
    CHECK(sources[1].second == 35);
    // the notes keep the last 4 weeks
    for (int i = 0; i < cPlayer::SUSPICION_WEEKS; ++i) player.new_suspicion_week();
    CHECK(player.suspicion_sources(3).empty());
}

TEST_CASE("law: a save with negative suspicion loads with none") {
    test_game::sHeadlessGame game;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    auto& el = g_Game->player().SavePlayerXML(*root);
    el.SetAttribute("Suspicion", -40);
    REQUIRE(g_Game->player().LoadPlayerXML(&el));
    CHECK(g_Game->player().suspicion() == 0);
}

TEST_CASE("law: the suspicion falls each week and a raid at high suspicion catches a gang on a criminal mission") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    auto& gangs = g_Game->gang_manager();
    while (gangs.GetNumHireableGangs() < 1) gangs.AddNewGang();
    gangs.HireGangs({0});
    REQUIRE(gangs.GetPlayerGangs().size() == 1);
    sGang* gang = gangs.GetPlayerGangs().front().get();

    // the weekly fall
    cPlayer& player = g_Game->player();
    player.suspicion(15 - player.suspicion());
    gang->m_MissionID = MISS_TRAINING;
    g_Game->NextWeek();
    CHECK(player.suspicion() == 13);

    // a raid: the guard is very suspicious, so a raid comes within a few weeks
    bool raided = false;
    for (int week = 0; week < 30 && !raided; ++week) {
        player.suspicion(100 - player.suspicion());
        if (gangs.GetPlayerGangs().empty()) {
            while (gangs.GetNumHireableGangs() < 1) gangs.AddNewGang();
            gangs.HireGangs({0});
        }
        gangs.GetPlayerGangs().front()->m_MissionID = MISS_PETYTHEFT;
        gangs.GetPlayerGangs().front()->m_Num = 15;
        game.sink->messages.clear();
        g_Game->NextWeek();
        raided = game.sink->has_message_containing("perform a bust");
    }
    REQUIRE(raided);
    CHECK(game.sink->has_message_containing("in the act"));
    // the raid calms the guard down a bit
    CHECK(player.suspicion() < 100);
}
