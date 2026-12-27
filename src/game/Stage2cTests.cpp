/*
 * Tests for stage 2c of the rebuild: the law, debts and slavery (see CHANGES.md and the study of enslavement, law and
 * debts).
 */

#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Audience.h"
#include "Law.h"
#include "Factions.h"
#include "Moneylender.h"
#include "scripting.h"
#include "SaveFormat.h"
#include "cRival.h"
#include "character/cCustomers.h"
#include "buildings/cBuildingManager.h"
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

TEST_CASE("slavery: freeing a slave never hurts you, even one without papers who hates you (stage 3b)") {
    test_game::sHeadlessGame game;
    g_Game->player().suspicion(-g_Game->player().suspicion());
    auto hates = std::make_shared<sGirl>(false);
    auto likes = std::make_shared<sGirl>(false);
    for (auto& girl : {hates, likes}) {
        girl->set_slave();
        girl->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
        game.brothel->add_girl(girl);
    }
    hates->set_stat(STAT_PCLOVE, -80);
    likes->set_stat(STAT_PCLOVE, 20);
    cGirls::FreeGirls({hates.get(), likes.get()}, false);
    for (auto& girl : {hates, likes}) {
        CHECK_FALSE(girl->is_slave());
        CHECK(girl->m_Building == game.brothel);
    }
    CHECK(g_Game->player().suspicion() == 0);
    CHECK_FALSE(game.sink->has_message_containing("goes straight to the guard"));
    // the church is pleased: +3 for each
    CHECK(g_Game->factions().standing(factions::EFaction::CHURCH) == 2 * factions::FREEING_CHURCH);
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
    /// second gang kidnaps and every girl it brings is tortured once, branded and put to work, also one who came of
    /// her own will and has a room in the house.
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
                auto& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
                while (house.num_girls() > 0) {
                    dungeon.AddGirl(house.remove_girl(house.girls().get_girl(0)), DUNGEON_NEWGIRL);
                }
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
    // 6 runs: with 3, the average of the dark games fell below 4 about once in ten
    constexpr int RUNS = 6;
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
    // a gang on kidnapping waits for a good girl now, so there are fewer crimes in a year than there were
    CHECK(dark >= extortion + 1.5);
    CHECK(dark >= 2);
    CHECK(confiscations > 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the moneylender
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    void set_gold(long amount) {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit(amount);
    }
    // the moneylender's part of the week's end, as in cGame::NextWeek
    void lender_week(long income = 0) {
        auto& lender = g_Game->moneylender();
        lender.week_end(income);
        lender.cover_shortfall();
        lender.check_limit();
    }
}

TEST_CASE("moneylender: a debt has no term, he is content with 4% interest a week") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    // at the start, without income, the player may borrow 2 000
    CHECK(lender.limit() == moneylender::MIN_LIMIT);
    for (int i = 0; i < 4; ++i) lender.week_end(1000);
    CHECK(lender.limit() == 4000);
    CHECK_FALSE(lender.borrow(4001));

    set_gold(0);
    REQUIRE(lender.borrow(4000));
    CHECK(g_Game->gold().ival() == 4000);
    CHECK(lender.limit() == 0);         // one loan at a time
    CHECK_FALSE(lender.borrow(100));
    CHECK(lender.interest() == 160);

    set_gold(100000);
    for (int week = 0; week < 60; ++week) lender_week(1000);
    CHECK(lender.Debt == 4000);
    CHECK(lender.Step == moneylender::CONTENT);
    CHECK(g_Game->gold().ival() == 100000 - 60 * 160);
    CHECK_FALSE(lender.Dead);
}

TEST_CASE("moneylender: he lends at most as much as he allows anyone to owe") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    for (int i = 0; i < 4; ++i) lender.week_end(20000);
    CHECK(lender.limit() == moneylender::DEBT_LIMIT);
}

TEST_CASE("moneylender: interest that is not paid is added to the debt, without a penalty") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    set_gold(0);
    REQUIRE(lender.borrow(2000));
    set_gold(30);
    lender.week_end(0);
    CHECK(g_Game->gold().ival() == 0);
    CHECK(lender.Debt == 2050);
    CHECK(game.sink->has_message_containing("cannot pay the moneylender 50 gold of his interest"));
    // no step, however long it takes to reach the limit
    int weeks = 0;
    while (lender.Debt * 104 / 100 <= moneylender::DEBT_LIMIT) {
        lender_week();
        CHECK(lender.Step == moneylender::CONTENT);
        ++weeks;
    }
    CHECK(weeks > 30);
    CHECK(game.sink->has_message_containing("He is content with the interest while you owe him at most 10000"));
}

TEST_CASE("moneylender: the warning near the limit comes once, and again after the debt was lower") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    auto warnings = [&](long debt) {
        game.sink->messages.clear();
        lender.Debt = debt;
        lender.check_limit();
        return game.sink->has_message_containing("He is content with the interest while");
    };
    CHECK_FALSE(warnings(7499));
    CHECK(warnings(7500));
    CHECK_FALSE(warnings(8000));
    CHECK_FALSE(warnings(5000));
    CHECK(warnings(10000));
    CHECK(lender.Step == moneylender::CONTENT);
}

TEST_CASE("moneylender: an early repayment costs nothing") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    set_gold(0);
    REQUIRE(lender.borrow(2000));
    CHECK(lender.repay(500) == 500);
    CHECK(lender.Debt == 1500);
    CHECK(lender.repay(5000) == 1500);
    CHECK_FALSE(lender.owes());
    CHECK(g_Game->gold().ival() == 0);
}

TEST_CASE("moneylender: a debt above the limit goes from reminders through the collector and a last chance to the assassin") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    auto& gangs = g_Game->gang_manager();
    while (gangs.GetNumHireableGangs() < 1) gangs.AddNewGang();
    gangs.HireGangs({0});
    sGang* gang = gangs.GetPlayerGangs().front().get();
    gang->m_MissionID = MISS_TRAINING;
    gang->m_Num = 12;

    set_gold(0);
    lender.Debt = 12000;
    g_Game->NextWeek();
    CHECK(lender.Step == moneylender::REMINDER);
    CHECK(game.sink->has_message_containing("The moneylender reminds you: you owe him"));
    CHECK(game.sink->has_message_containing("after that an assassin"));

    set_gold(0);
    g_Game->NextWeek();
    CHECK(lender.Step == moneylender::SECOND_REMINDER);
    CHECK(game.sink->has_message_containing("for the second time"));
    CHECK(gangs.GetPlayerGangs().front()->m_Num == 12);

    set_gold(0);
    g_Game->NextWeek();
    CHECK(lender.Step == moneylender::COLLECTOR);
    CHECK(game.sink->has_message_containing("collector comes"));
    REQUIRE_FALSE(gangs.GetPlayerGangs().empty());
    CHECK(gangs.GetPlayerGangs().front()->m_Num < 12);

    set_gold(0);
    game.sink->messages.clear();
    g_Game->NextWeek();
    CHECK(lender.Step == moneylender::LAST_CHANCE);
    CHECK(game.sink->has_message_containing("LAST CHANCE"));
    // the dialog of the moneylender's man
    CHECK(game.sink->has_message_containing("sends his regards"));
    CHECK(game.sink->has_message_containing("owe him more than 10000"));
    CHECK_FALSE(lender.Dead);

    // the man may have taken what gold there was; the debt is still above the limit
    set_gold(0);
    REQUIRE(lender.above_limit());
    game.sink->messages.clear();
    g_Game->NextWeek();
    CHECK(lender.Dead);
    CHECK(game.sink->has_message_containing("You never see the knife"));
    CHECK(game.sink->has_message_containing("GAME OVER"));
}

TEST_CASE("moneylender: a debt down to the limit ends the steps, and guards drive the collector away") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    lender.Debt = 11000;
    for (int week = 0; week < 4; ++week) {
        set_gold(0);
        lender_week();
        scripting::answer_headless_dialogs();
    }
    REQUIRE(lender.Step == moneylender::LAST_CHANCE);
    // less than what is missing changes nothing, down to the limit is enough
    const long wanted = lender.Debt - moneylender::DEBT_LIMIT;
    set_gold(wanted);
    lender.repay(wanted - 1);
    CHECK(lender.Step == moneylender::LAST_CHANCE);
    lender.repay(1);
    CHECK(lender.Debt == moneylender::DEBT_LIMIT);
    CHECK(lender.Step == moneylender::CONTENT);
    set_gold(10000);
    lender_week();
    CHECK(lender.Step == moneylender::CONTENT);
    CHECK_FALSE(lender.Dead);

    // the collector takes only what is above the limit
    lender.Debt = 10500;
    lender.Step = moneylender::SECOND_REMINDER;
    set_gold(3000);
    lender.check_limit();
    CHECK(g_Game->gold().ival() == 2500);
    CHECK(lender.Debt == moneylender::DEBT_LIMIT);
    CHECK(lender.Step == moneylender::CONTENT);

    // a gang on guard throws the collector out, but the debt stays
    auto& gangs = g_Game->gang_manager();
    while (gangs.GetNumHireableGangs() < 1) gangs.AddNewGang();
    gangs.HireGangs({0});
    sGang* guards = gangs.GetPlayerGangs().front().get();
    guards->m_MissionID = MISS_GUARDING;
    guards->m_Num = 10;
    lender.Debt = 10500;
    lender.Step = moneylender::SECOND_REMINDER;
    set_gold(100);
    lender.check_limit();
    CHECK(lender.Step == moneylender::COLLECTOR);
    CHECK(guards->m_Num == 10);
    CHECK(g_Game->gold().ival() == 100);
    CHECK(game.sink->has_message_containing("throws him out"));
}

TEST_CASE("moneylender: he takes slaves for 70% of their price and empty buildings for half, not the last brothel") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    auto slave = std::make_shared<sGirl>(false);
    slave->set_stat(STAT_HEALTH, 100);
    slave->set_slave();
    game.brothel->add_girl(slave);
    auto free_girl = std::make_shared<sGirl>(false);
    free_girl->set_stat(STAT_HEALTH, 100);
    game.brothel->add_girl(free_girl);

    set_gold(0);
    REQUIRE(lender.borrow(2000));
    const long value = lender.slave_value(*slave);
    CHECK(value == g_Game->tariff().slave_sell_price(*slave) * 70 / 100);
    CHECK_FALSE(lender.settle_with_slave(*free_girl));
    REQUIRE(lender.settle_with_slave(*slave));
    CHECK(slave->m_Building == nullptr);
    CHECK(lender.Debt == std::max(0L, 2000 - value));

    // the brothel is the last one and has girls; the empty casino he takes
    CHECK_FALSE(lender.can_take(*game.brothel));
    cBuilding& casino = game.casino();
    REQUIRE(lender.can_take(casino));
    CHECK(lender.building_value(casino) == 7500);
    const int buildings = g_Game->buildings().num_buildings();
    REQUIRE(lender.settle_with_building(casino));
    CHECK(g_Game->buildings().num_buildings() == buildings - 1);
    CHECK_FALSE(lender.owes());
}

TEST_CASE("moneylender: the savings earn 1.5% a week, but now and then a debtor defaults and offers a debt slave") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    int gains = 0, losses = 0;
    for (int week = 0; week < 400; ++week) {
        g_Game->WithdrawFromBank(g_Game->GetBankMoney());
        g_Game->DepositInBank(100000);
        lender.week_end(0);
        scripting::answer_headless_dialogs();
        const long now = g_Game->GetBankMoney();
        if (now == 101500) {
            ++gains;
        } else {
            CHECK(now <= 90000);
            CHECK(now >= 70000);
            ++losses;
        }
    }
    MESSAGE("defaults in 400 weeks: ", losses);
    CHECK(losses >= 2);
    CHECK(losses <= 30);
    // the headless player takes the debtors' daughters: debt slaves, with papers
    int debt_slaves = 0;
    auto count = [&](sGirl& girl) {
        if (girl.is_slave() && girl.m_SlaveOrigin == ESlaveOrigin::DEBT) ++debt_slaves;
    };
    for (auto& building : g_Game->buildings().buildings()) building->girls().apply(count);
    for (auto& prisoner : g_Game->dungeon().girls()) if (prisoner.m_Girl) count(*prisoner.m_Girl);
    CHECK(debt_slaves == losses);
    CHECK(game.sink->has_message_containing("cannot pay them back"));
}

TEST_CASE("moneylender: the loan is saved") {
    test_game::sHeadlessGame game;
    sMoneylender lender;
    lender.Debt = 1500;
    lender.Step = 2;
    lender.Warned = true;
    lender.Income = {100, -50, 2000};
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Moneylender");
    doc.InsertFirstChild(el);
    lender.save(*el);
    sMoneylender loaded;
    loaded.load(el);
    CHECK(loaded.Debt == 1500);
    CHECK(loaded.Step == 2);
    CHECK(loaded.Warned);
    CHECK(loaded.Income == std::deque<long>{100, -50, 2000});
    // a save from the time of the installments: what was overdue belongs to the debt, and no step is carried over
    auto* old = doc.NewElement("Moneylender");
    old->SetAttribute("Debt", 1500);
    old->SetAttribute("Loan", 2000);
    old->SetAttribute("WeeksLeft", 9);
    old->SetAttribute("Overdue", 300);
    old->SetAttribute("Missed", 3);
    el->InsertEndChild(old);
    loaded.load(old);
    CHECK(loaded.Debt == 1800);
    CHECK(loaded.Step == moneylender::CONTENT);
    // an old save has no loan
    loaded.load(nullptr);
    CHECK_FALSE(loaded.owes());
}

TEST_CASE("debt slaves: a debtor's daughter is a slave by law") {
    test_game::sHeadlessGame game;
    auto girl = moneylender::debt_slave();
    REQUIRE(girl);
    CHECK(girl->is_slave());
    CHECK(girl->m_SlaveOrigin == ESlaveOrigin::DEBT);
    CHECK_FALSE(girl->is_illegal_slave());
}

TEST_CASE("casino: playing on credit brings more players, more women in debt and the guard's attention") {
    test_game::sHeadlessGame game;
    cBuilding& casino = game.casino();
    auto dealer = std::make_shared<sGirl>(false);
    dealer->set_stat(STAT_HEALTH, 100);
    casino.add_girl(dealer);
    dealer->m_DayJob = dealer->m_NightJob = JOB_DEALER;

    const double players = casino.customer_draw(JOB_DEALER).PerGirl;
    casino.set_play_on_credit(true);
    CHECK(casino.customer_draw(JOB_DEALER).PerGirl == doctest::Approx(players * 1.2));

    // the suspicion, once a week
    g_Game->player().suspicion(-g_Game->player().suspicion());
    moneylender::casino_week();
    scripting::answer_headless_dialogs();
    CHECK(g_Game->player().suspicion() == moneylender::CREDIT_SUSPICION);

    // the women in debt: about one in 4 weeks on credit, one in 8 without
    auto offers = [&](bool credit) {
        casino.set_play_on_credit(credit);
        int count = 0;
        for (int week = 0; week < 400; ++week) {
            set_gold(1000000);
            game.sink->messages.clear();
            moneylender::casino_week();
            g_Game->audiences().receive_all();
            if (game.sink->has_message_containing("lost everything at your tables")) ++count;
        }
        return count;
    };
    const int with_credit = offers(true);
    const int without = offers(false);
    MESSAGE("women in debt in 400 weeks: ", with_credit, " on credit, ", without, " without");
    CHECK(with_credit > without + 20);
    CHECK(without > 20);
    CHECK(without < 85);

    // the headless player pays her debt: she is his debt slave
    auto debt_slaves = [&]() {
        int count = 0;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) {
                if (girl.m_SlaveOrigin == ESlaveOrigin::DEBT && girl.is_slave()) ++count;
            });
        }
        for (auto& prisoner : g_Game->dungeon().girls()) {
            if (prisoner.m_Girl && prisoner.m_Girl->m_SlaveOrigin == ESlaveOrigin::DEBT) ++count;
        }
        return count;
    };
    const int before = debt_slaves();
    CHECK(before > 0);
    set_gold(1000000);
    for (int week = 0; week < 200 && debt_slaves() == before; ++week) {
        moneylender::casino_week();
        g_Game->audiences().receive_all();
    }
    CHECK(debt_slaves() == before + 1);
    CHECK(g_Game->gold().ival() < 1000000);

    // the switch is saved with the casino
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertFirstChild(el);
    casino.set_play_on_credit(true);
    casino.save_settings_xml(*el);
    casino.set_play_on_credit(false);
    casino.load_settings_xml(*el);
    CHECK(casino.play_on_credit());
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the court and the rivals
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("court: the fine is ten weeks of profit, at least 2 000, and the suspicion falls to 20 afterwards") {
    test_game::sHeadlessGame game;
    sMoneylender& lender = g_Game->moneylender();
    CHECK(law::court_fine() == law::COURT_MIN_FINE);
    for (int i = 0; i < 4; ++i) lender.week_end(0, 500);
    CHECK(law::court_fine() == 5000);

    cPlayer& player = g_Game->player();
    player.suspicion(90 - player.suspicion());
    set_gold(10000);
    std::string text = law::sentence(law::ACCEPT_SENTENCE);
    CHECK(text.find("5000") != std::string::npos);
    CHECK(g_Game->gold().ival() == 5000);
    CHECK(player.suspicion() == law::AFTER_COURT_SUSPICION);
}

TEST_CASE("court: the court takes a girl on top of the fine: the dearest slave without papers first") {
    test_game::sHeadlessGame game;
    auto legal = std::make_shared<sGirl>(false);
    legal->set_stat(STAT_HEALTH, 100);
    legal->set_stat(STAT_BEAUTY, 100);
    legal->set_slave();
    game.brothel->add_girl(legal);
    CHECK(law::scapegoat() == legal.get());
    auto illegal = std::make_shared<sGirl>(false);
    illegal->set_stat(STAT_HEALTH, 100);
    illegal->set_slave();
    illegal->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    game.brothel->add_girl(illegal);
    REQUIRE(law::scapegoat() == illegal.get());

    set_gold(10000);
    const int prisoners = (int)g_Game->GetPrison().num();
    law::sentence(law::ACCEPT_SENTENCE);
    CHECK(illegal->m_Building == nullptr);
    CHECK((int)g_Game->GetPrison().num() == prisoners + 1);
    CHECK_FALSE(illegal->is_slave());
    CHECK(g_Game->gold().ival() == 10000 - law::COURT_MIN_FINE);
}

TEST_CASE("court: a bribed judge looks away or closes the biggest brothel for two weeks") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    girl->set_stat(STAT_HEALTH, 100);
    game.brothel->add_girl(girl);
    CHECK(law::judge_bribe_chance() >= law::JUDGE_BRIBE_CHANCE);
    int looked_away = 0, closed = 0;
    for (int i = 0; i < 200; ++i) {
        set_gold(100000);
        // stage 3b: each sentence costs standing with the city hall, which makes the next judge dearer: start neutral
        auto& town = g_Game->factions();
        town.change_tenths(factions::EFaction::CITY_HALL, -town.tenths(factions::EFaction::CITY_HALL), "test");
        law::sentence(law::BRIBE_JUDGE);
        if (g_Game->gold().ival() == 100000 - law::COURT_MIN_FINE / 2) {
            ++looked_away;
        } else {
            CHECK(g_Game->gold().ival() == 100000 - law::COURT_MIN_FINE / 2 - law::COURT_MIN_FINE);
            CHECK(game.brothel->closed_weeks() == law::COURT_CLOSED_WEEKS);
            ++closed;
        }
        // the closure ends after two weeks
        game.brothel->EndWeek();
        game.brothel->EndWeek();
        CHECK(game.brothel->closed_weeks() == 0);
    }
    MESSAGE("bribed judges: ", looked_away, " looked away, ", closed, " closed the brothel");
    CHECK(looked_away > 60);
    CHECK(closed > 60);

    // a closed brothel gets no customers
    game.brothel->close_for(2);
    girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
    g_Game->customers().GenerateCustomers(*game.brothel, true);
    CHECK(g_Game->GetNumCustomers() == 0);
}

TEST_CASE("court: a raid at high suspicion that finds signs of torture goes to court") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    cPlayer& player = g_Game->player();
    bool court = false;
    for (int week = 0; week < 40 && !court; ++week) {
        player.suspicion(100 - player.suspicion());
        player.suspicion(1, "torture");
        game.sink->messages.clear();
        g_Game->NextWeek();
        court = game.sink->has_message_containing("takes the case to court");
    }
    REQUIRE(court);
    // the headless player pays the fine; the guard calms down
    CHECK(game.sink->has_message_containing("court's fine"));
    CHECK(player.suspicion() <= law::AFTER_COURT_SUSPICION + 1);
}

TEST_CASE("rivals: protection until week 13, and 4 weeks after the first gang, at most until week 26") {
    CHECK(law::rival_protection_end(-1) == 26);
    CHECK(law::rival_protection_end(0) == 13);
    CHECK(law::rival_protection_end(10) == 14);
    CHECK(law::rival_protection_end(20) == 24);
    CHECK(law::rival_protection_end(25) == 26);

    CHECK(law::theft_cap(0) == 45);
    CHECK(law::theft_cap(-500) == 45);
    CHECK(law::theft_cap(700) == 700);
    CHECK(law::theft_cap(7000) == 2000);
    CHECK(law::theft_cap(20000) == 5000);

    CHECK(law::sabotage_cap(0) == 1);
    CHECK(law::sabotage_cap(15) == 1);
    CHECK(law::sabotage_cap(40) == 4);
}

TEST_CASE("rivals: a theft takes at most the average weekly profit") {
    test_game::sHeadlessGame game;
    for (int i = 0; i < 4; ++i) g_Game->moneylender().week_end(0, 300);
    if (g_Game->rivals().GetNumRivals() == 0) g_Game->rivals().CreateRandomRival();
    cRival* rival = g_Game->rivals().GetRival(0);
    REQUIRE(rival);
    for (int i = 0; i < 100; ++i) {
        set_gold(50000);
        g_Game->rivals().rivals_plunder_pc_gold(rival);
        const long taken = 50000 - g_Game->gold().ival();
        CHECK(taken >= 45);
        CHECK(taken <= 300);
    }
}

TEST_CASE("save format 4: the bank deposit becomes gold on hand and the suspicion is not negative") {
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    root->SetAttribute("SaveFormat", 3);
    root->SetAttribute("Bank", 1234);
    auto* gold = doc.NewElement("Gold");
    gold->SetAttribute("value", 100.0);
    root->InsertEndChild(gold);
    auto* player = doc.NewElement("Player");
    player->SetAttribute("Suspicion", -30);
    root->InsertEndChild(player);

    auto report = save_format::upgrade(*root);
    CHECK(report.From == 3);
    CHECK(root->IntAttribute("SaveFormat") == save_format::CURRENT);
    CHECK(gold->DoubleAttribute("value") == doctest::Approx(1334));
    CHECK(root->IntAttribute("Bank") == 0);
    CHECK(player->IntAttribute("Suspicion") == 0);
    // the moneylender, and (stage 3a) the rivals on the map
    REQUIRE(report.Notes.size() == 2);
    CHECK(report.Notes.front().find("moneylender") != std::string::npos);
    CHECK(report.Notes.back().find("brothel street") != std::string::npos);
}
