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
#include <set>
#include <sstream>
#include <vector>
#include "character/cGirlPool.h"
#include "DungeonActions.h"
#include "cGirls.h"
#include "cGold.h"
#include "cTariff.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"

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

namespace {
    /// A free girl in the dungeon, too tired to fight back when branded.
    sGirl& prisoner(int reason) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 100);
        girl->set_stat(STAT_FAME, 40);
        sGirl& ref = *girl;
        g_Game->dungeon().AddGirl(girl, reason);
        return ref;
    }
}

TEST_CASE("slavery: branding a free girl is illegal, costs the tattoo mage and raises the suspicion") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(1000 - g_Game->gold().ival());
    g_Game->player().suspicion(-g_Game->player().suspicion());

    sGirl& kidnapped = prisoner(DUNGEON_GIRLKIDNAPPED);
    sGirl& customer = prisoner(DUNGEON_CUSTBEATGIRL);
    dungeon::sSelection selection;
    selection.Girls = {&kidnapped, &customer};
    dungeon::enslave(g_Game->dungeon(), selection);

    REQUIRE(kidnapped.is_slave());
    CHECK(kidnapped.is_illegal_slave());
    REQUIRE(customer.is_slave());
    CHECK(customer.m_SlaveOrigin == ESlaveOrigin::PENAL);
    CHECK_FALSE(customer.is_illegal_slave());
    // only the free girl costs the black-market mage
    CHECK(g_Game->gold().ival() == 1000 - law::BRAND_COST);
    // 3 and a tenth of her fame
    CHECK(g_Game->player().suspicion() == law::BRAND_SUSPICION + 4);
    CHECK(game.sink->has_message_containing("tattoo mage"));

    // without the gold, she stays free
    g_Game->gold().misc_debit(g_Game->gold().ival());
    sGirl& poor = prisoner(DUNGEON_GIRLKIDNAPPED);
    selection.Girls = {&poor};
    dungeon::enslave(g_Game->dungeon(), selection);
    CHECK_FALSE(poor.is_slave());
}

TEST_CASE("slavery: a torturer with magic brands for free") {
    test_game::sHeadlessGame game;
    auto mage = std::make_shared<sGirl>(false);
    game.brothel->add_girl(mage);
    mage->set_stat(STAT_HEALTH, 100);
    mage->m_DayJob = mage->m_NightJob = JOB_TORTURER;
    mage->set_skill_direct(SKILL_MAGIC, 80);
    REQUIRE(law::has_own_tattoo_mage());

    g_Game->gold().misc_credit(500 - g_Game->gold().ival());
    sGirl& kidnapped = prisoner(DUNGEON_GIRLKIDNAPPED);
    dungeon::sSelection selection;
    selection.Girls = {&kidnapped};
    dungeon::enslave(g_Game->dungeon(), selection);
    CHECK(kidnapped.is_illegal_slave());
    CHECK(g_Game->gold().ival() == 500);
}

TEST_CASE("slavery: a slave without papers sells for half, and papers cost that much") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    game.brothel->add_girl(girl);
    girl->set_slave();
    const int legal = g_Game->tariff().slave_sell_price(*girl);
    girl->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    const int illegal = g_Game->tariff().slave_sell_price(*girl);
    CHECK(illegal <= legal / 2 + 1);
    CHECK(illegal >= legal / 2 - 1);
    CHECK(law::papers_cost(*girl) == illegal);

    g_Game->gold().misc_credit(illegal - g_Game->gold().ival());
    REQUIRE(law::buy_papers(*girl));
    CHECK_FALSE(girl->is_illegal_slave());
    CHECK(girl->is_slave());
    CHECK(g_Game->gold().ival() == 0);
    CHECK_FALSE(law::buy_papers(*girl));
}

TEST_CASE("slavery: a raid sets slaves without papers free and fines you for each") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 40; ++i) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_slave();
        girl->m_SlaveOrigin = i % 2 == 0 ? ESlaveOrigin::ILLEGAL : ESlaveOrigin::DEBT;
        game.brothel->add_girl(girl);
        girls.push_back(girl);
    }
    REQUIRE(law::illegal_slaves().size() == 20);
    const long gold = g_Game->gold().ival();
    std::stringstream ss;
    const int taken = law::search(ss);
    CHECK(taken > 0);
    CHECK(taken < 20);
    CHECK((int)law::illegal_slaves().size() == 20 - taken);
    CHECK(g_Game->gold().ival() == gold - taken * law::CONFISCATION_FINE);
    CHECK(ss.str().find("without papers") != std::string::npos);
    // the debt slaves are all still there, and the girls taken away are free
    int debt = 0;
    for (auto& girl : girls) {
        if (girl->m_SlaveOrigin == ESlaveOrigin::DEBT && girl->m_Building == game.brothel) ++debt;
        if (girl->m_Building == nullptr) CHECK_FALSE(girl->is_slave());
    }
    CHECK(debt == 20);
}

TEST_CASE("slavery: freeing a slave without papers who hates you sends her to the guard") {
    test_game::sHeadlessGame game;
    g_Game->player().suspicion(-g_Game->player().suspicion());
    auto hates = std::make_shared<sGirl>(false);
    auto likes = std::make_shared<sGirl>(false);
    for (auto& girl : {hates, likes}) {
        girl->set_slave();
        girl->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
        game.brothel->add_girl(girl);
    }
    hates->set_stat(STAT_PCLOVE, -60);
    likes->set_stat(STAT_PCLOVE, 20);
    cGirls::FreeGirls({hates.get(), likes.get()}, false);
    CHECK_FALSE(hates->is_slave());
    CHECK(hates->m_Building == nullptr);
    CHECK(likes->m_Building == game.brothel);
    CHECK_FALSE(likes->is_slave());
    CHECK(g_Game->player().suspicion() == law::INFORMER_SUSPICION);
    CHECK(game.sink->has_message_containing("goes straight to the guard"));
}

TEST_CASE("torture: lasting harm from the third time, a broken will for good from the sixth") {
    test_game::sHeadlessGame game;
    g_Game->player().suspicion(-g_Game->player().suspicion());
    auto girl = std::make_shared<sGirl>(false);
    game.brothel->add_girl(girl);
    girl->set_stat(STAT_HEALTH, 100);
    girl->lose_trait(traits::MASOCHIST);
    girl->gain_trait(traits::IRON_WILL);

    // twice: no lasting harm, but a free girl's torture is talked about
    law::after_torture(*girl, false);
    law::after_torture(*girl, false);
    CHECK(girl->m_TimesTortured == 2);
    CHECK(girl->has_active_trait(traits::IRON_WILL));
    CHECK(g_Game->player().suspicion() == 2 * law::TORTURE_SUSPICION);

    // a legal slave may be punished by her master
    girl->set_slave();
    for (int i = 0; i < 40 && girl->has_active_trait(traits::IRON_WILL); ++i) law::after_torture(*girl, false);
    CHECK_FALSE(girl->has_active_trait(traits::IRON_WILL));
    CHECK(g_Game->player().suspicion() == 2 * law::TORTURE_SUSPICION);
    while (girl->m_TimesTortured < law::BROKEN_FOR_GOOD_FROM) law::after_torture(*girl, false);
    CHECK(girl->raw_traits().has_permanent_trait(traits::BROKEN_WILL) == ITraitsCollection::TRAIT_ACTIVE);

    // a masochist takes no lasting harm
    auto masochist = std::make_shared<sGirl>(false);
    game.brothel->add_girl(masochist);
    masochist->gain_trait(traits::MASOCHIST);
    masochist->m_TimesTortured = 10;
    law::after_torture(*masochist, false);
    CHECK_FALSE(masochist->raw_traits().has_permanent_trait(traits::BROKEN_WILL) == ITraitsCollection::TRAIT_ACTIVE);
}

TEST_CASE("slavery: the origin and the tortures are saved") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    girl->set_slave();
    girl->m_SlaveOrigin = ESlaveOrigin::DEBT;
    girl->m_TimesTortured = 4;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    auto& el = girl->SaveGirlXML(*root);
    auto loaded = std::make_shared<sGirl>(false);
    REQUIRE(loaded->LoadGirlXML(&el));
    CHECK(loaded->m_SlaveOrigin == ESlaveOrigin::DEBT);
    CHECK(loaded->m_TimesTortured == 4);
    // an old save has neither: a legal slave, never tortured
    el.DeleteAttribute("SlaveOrigin");
    el.DeleteAttribute("TimesTortured");
    auto old = std::make_shared<sGirl>(false);
    REQUIRE(old->LoadGirlXML(&el));
    CHECK(old->m_SlaveOrigin == ESlaveOrigin::MARKET);
    CHECK(old->m_TimesTortured == 0);
}

namespace {
    struct sLawYear {
        int raids = 0;
        int confiscated = 0;
    };

    /// A year of a brothel with 8 slave whores and 3 gangs: two guard, one extorts if `extort`; if `dark`, the
    /// second gang kidnaps and every kidnapped girl is tortured once, branded and put to work.
    sLawYear law_year(bool extort, bool dark) {
        test_game::sHeadlessGame game;
        cBuilding& brothel = *game.brothel;
        brothel.m_NumRooms = 60;
        for (int i = 0; i < 8; ++i) {
            auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
            girl->set_slave();
            brothel.add_girl(girl);
            girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
        }
        auto& gangs = g_Game->gang_manager();
        while (gangs.GetNumHireableGangs() < 3) gangs.AddNewGang();
        gangs.HireGangs({0, 1, 2});
        g_Game->gold().misc_credit(30000);
        sLawYear year;
        std::set<std::uint64_t> tortured;
        for (int week = 0; week < 52; ++week) {
            auto& list = gangs.GetPlayerGangs();
            for (std::size_t i = 0; i < list.size(); ++i) {
                int mission = MISS_GUARDING;
                if (extort && i == 0) mission = MISS_EXTORTION;
                if (dark && i == 1) mission = MISS_KIDNAPP;
                if (list[i]->m_MissionID != MISS_RECRUIT) list[i]->m_MissionID = mission;
            }
            if (dark) {
                auto& dungeon = g_Game->dungeon();
                dungeon::sSelection fresh, free, slaves;
                for (auto& prisoner : dungeon.girls()) {
                    sGirl* girl = prisoner.m_Girl.get();
                    if (!girl || girl->is_dead()) continue;
                    if (girl->is_slave()) slaves.Girls.push_back(girl);
                    else if (tortured.insert(girl->GetID()).second) fresh.Girls.push_back(girl);
                    else free.Girls.push_back(girl);
                }
                if (!fresh.empty()) dungeon::torture(dungeon, fresh);
                if (!free.empty()) dungeon::enslave(dungeon, free);
                if (!slaves.empty()) {
                    std::vector<sGirl*> moved = slaves.Girls;
                    dungeon::release(dungeon, slaves, brothel);
                    for (sGirl* girl : moved) {
                        if (girl->m_Building == &brothel) girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
                    }
                }
            }
            game.sink->messages.clear();
            g_Game->NextWeek();
            for (auto& message : game.sink->messages) {
                if (message.first.find("perform a bust") == std::string::npos) continue;
                ++year.raids;
                if (message.first.find("without papers and sets") != std::string::npos) ++year.confiscated;
            }
        }
        return year;
    }
}

TEST_CASE("law measurement: raids come with crime, more with kidnapping and torture, and none without") {
    constexpr int RUNS = 3;
    double clean = 0, extortion = 0, dark = 0, confiscations = 0;
    for (int run = 0; run < RUNS; ++run) {
        clean += law_year(false, false).raids;
        extortion += law_year(true, false).raids;
        auto year = law_year(true, true);
        dark += year.raids;
        confiscations += year.confiscated;
    }
    clean /= RUNS; extortion /= RUNS; dark /= RUNS;
    MESSAGE("raids a year: clean ", clean, ", extortion ", extortion, ", with kidnapping and torture ", dark,
            "; raids that took slaves without papers: ", confiscations / RUNS);
    CHECK(clean == 0);
    CHECK(dark >= extortion + 3);
    CHECK(dark >= 4);
    CHECK(confiscations > 0);
}
