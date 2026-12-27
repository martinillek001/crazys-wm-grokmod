/*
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

// Stage 5b of the rebuild: the rivals' girls are real girls. They earn the rival what a whore of their performance
// earns in a house of its class, their rooms cost what they cost the player, and the rival minds its economy: it buys
// the girls who leave the slave market if they pay for themselves, lets go of a girl who does not earn her room, takes
// a better class only if its girls earn their rooms there, and its owner lives off the gold the house does not need.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Establishment.h"
#include "RivalGirls.h"
#include "SaveFormat.h"
#include "Takeover.h"
#include "cGangManager.hpp"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/JobData.h"
#include "scripting.h"

extern cRng g_Dice;

using establishment::EClass;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        g_Game->gang_manager().set_businesses(districts::Counts{});
    }

    void rivals_week() {
        rivals().Update(g_Game->gang_manager().businesses());
    }

    int messages_with(const std::string& text) {
        int count = 0;
        const auto& events = rivals().GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) ++count;
        }
        return count;
    }

    /// A random girl, made better (or worse) until her performance as a whore is at least (at most) `performance`.
    /// Her traits can keep her from it (a nymphomaniac is never poor), so then the next girl is tried.
    std::shared_ptr<sGirl> girl_of(double performance, bool slave = true) {
        for (int tries = 0; tries < 30; ++tries) {
            auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            REQUIRE(girl);
            const int step = rival_girls::performance(*girl) < performance ? 5 : -5;
            const auto reached = [&]() {
                const double p = rival_girls::performance(*girl);
                return step > 0 ? p >= performance : p <= performance;
            };
            for (int i = 0; i < 25 && !reached(); ++i) {
                for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX}) {
                    girl->set_skill(skill, std::max(0, std::min(100, girl->get_skill(skill) + step)));
                }
                for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) {
                    girl->set_stat(stat, std::max(0, std::min(100, girl->get_stat(stat) + step)));
                }
            }
            if (!reached()) continue;
            if (slave) girl->set_slave();
            else girl->remove_status(STATUS_SLAVE);
            return girl;
        }
        FAIL("no girl reaches a performance of " << performance);
        return nullptr;
    }

    /// A girl of about `performance` for whom `wanted` holds: her price and her traits are her own, so it takes a try
    /// or two.
    template<class F>
    std::shared_ptr<sGirl> girl_where(double performance, F wanted) {
        for (int tries = 0; tries < 30; ++tries) {
            auto girl = girl_of(performance);
            if (wanted(*girl)) return girl;
        }
        FAIL("no girl of a performance of " << performance << " as wanted");
        return nullptr;
    }

    /// A girl the salon buys at the market: she pays back her price there and earns more than in a dive.
    std::shared_ptr<sGirl> salon_buys() {
        return girl_where(115.0, [](sGirl& girl) {
            return rival_girls::net_income(girl, EClass::SALON) > rival_girls::net_income(girl, EClass::DIVE) &&
                   rival_girls::pays_back(rival_girls::net_income(girl, EClass::SALON),
                                          g_Game->tariff().slave_buy_price(girl));
        });
    }

    /// A rival with no girls, in a quiet week: no gangs, so that nothing but its economy happens.
    cRival& bare_rival(EClass c, int gold, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, gold, 0, 0, 0);
        return rival;
    }
}

TEST_CASE("rival girls: what a girl earns a rival and what her room costs") {
    g_Dice.seed(61u);
    test_game::sHeadlessGame game;
    auto good = girl_of(120.0);
    const double p = rival_girls::performance(*good);
    REQUIRE(p >= 110.0);
    // the curve of the job analysis, the price of the class, the share of the work
    const auto expected = [&](EClass c) {
        const double m = std::min(rival_girls::max_multiplier(c), income::multiplier(p));
        return static_cast<int>(rival_girls::WHORE_BASE * m * establishment::price_factor(c, p) *
                                rival_girls::WORK_PERCENT / 100.0 + 0.5);
    };
    CHECK(rival_girls::weekly_income(*good, EClass::DIVE) == expected(EClass::DIVE));
    CHECK(rival_girls::weekly_income(*good, EClass::SALON) == expected(EClass::SALON));
    // a dive's guests pay for her no more than for a girl of grade C, the nobility pays her full price
    CHECK(rival_girls::weekly_income(*good, EClass::DIVE) ==
          static_cast<int>(rival_girls::WHORE_BASE * 1.0 * rival_girls::WORK_PERCENT / 100.0 + 0.5));
    CHECK(rival_girls::weekly_income(*good, EClass::SALON) > rival_girls::weekly_income(*good, EClass::TOWNHOUSE));
    CHECK(rival_girls::weekly_income(*good, EClass::TOWNHOUSE) > rival_girls::weekly_income(*good, EClass::DIVE));

    // her room costs what it costs the player: 10 a level of accommodation and 10, a free girl 15 more
    CHECK(rival_girls::upkeep(*good, EClass::DIVE) == 10 * (rival_girls::accommodation(EClass::DIVE) + 1));
    CHECK(rival_girls::upkeep(*good, EClass::SALON) == 10 * (rival_girls::accommodation(EClass::SALON) + 1));
    auto free_girl = girl_of(120.0, false);
    CHECK(rival_girls::upkeep(*free_girl, EClass::DIVE) == rival_girls::upkeep(*good, EClass::DIVE) + 15);
    CHECK(rival_girls::net_income(*good, EClass::SALON) ==
          rival_girls::weekly_income(*good, EClass::SALON) - rival_girls::upkeep(*good, EClass::SALON));

    // a poor girl does not earn the room of a salon
    auto poor = girl_of(45.0);
    CHECK(rival_girls::net_income(*poor, EClass::SALON) < 0);
    CHECK(rival_girls::net_income(*good, EClass::SALON) > 0);
    // she pays back her price in half a year, or the rival does not buy her
    CHECK(rival_girls::pays_back(40, 40 * rival_girls::PAYBACK_WEEKS));
    CHECK_FALSE(rival_girls::pays_back(40, 40 * rival_girls::PAYBACK_WEEKS + 1));
    CHECK_FALSE(rival_girls::pays_back(-5, 10));
}

TEST_CASE("rival girls: the rivals of a new game have real girls, as good as their class asks for") {
    g_Dice.seed(62u);
    test_game::sHeadlessGame game;
    rivals().CreateStartingRivals();
    REQUIRE(rivals().GetNumRivals() == 4);
    int slaves = 0, girls = 0;
    for (auto& rival : rivals().GetRivals()) {
        // the study of 25 December: half the girls it had (25, 18 and 12)
        const int expected = rival->m_Class == EClass::SALON ? 12 : rival->m_Class == EClass::TOWNHOUSE ? 9 : 6;
        CHECK(rival->num_girls() == expected);
        CHECK(rival->m_GirlsToCreate == 0);
        rival->m_Girls.visit([&](const sGirl& girl) {
            CHECK(rival_girls::grade(girl) >= static_cast<int>(rival->m_Class) + 1);
            CHECK(girl.m_Building == nullptr);
            if (girl.is_slave()) ++slaves;
            ++girls;
        });
        // the rooms of its girls are part of its upkeep and of its line of trouble
        CHECK(rival->weekly_upkeep() >= rival_girls::upkeep(rival->m_Girls, rival->m_Class));
        CHECK(rival->trouble_line() >= cRival::TROUBLE_WEEKS * rival_girls::upkeep(rival->m_Girls, rival->m_Class));
    }
    // about half of them are slaves
    CHECK(slaves > girls / 4);
    CHECK(slaves < girls * 3 / 4);
}

TEST_CASE("rival girls: a girl who leaves the slave market unsold goes to the rival who earns the most with her") {
    g_Dice.seed(63u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& dive = bare_rival(EClass::DIVE, 30000, "brothel_2");
    cRival& salon = bare_rival(EClass::SALON, 30000, "brothel_3");
    std::vector<std::shared_ptr<sGirl>> sold;

    SUBCASE("a good girl: the salon buys her at the market price") {
        auto girl = salon_buys();
        const int price = g_Game->tariff().slave_buy_price(*girl);
        REQUIRE(rival_girls::pays_back(rival_girls::net_income(*girl, EClass::SALON), price));
        const sGirl* her = girl.get();
        CHECK(rivals().buy_from_market(girl, sold) == &salon);
        CHECK_FALSE(girl);
        CHECK(salon.num_girls() == 1);
        CHECK(salon.m_Girls.get_girl(0) == her);
        CHECK(salon.m_Gold == 30000 - price);
        CHECK(dive.m_Gold == 30000);
        CHECK(sold.empty());
        // the player sees where she went, in the rivals' news of the week
        rivals_week();
        CHECK(messages_with(salon.m_Name + " bought " + her->FullName() + " at the slave market for " +
                            std::to_string(price) + " gold.") == 1);
    }
    SUBCASE("a girl who would not pay for her room and her price stays on the market's way out") {
        auto girl = girl_of(30.0);
        CHECK(rivals().buy_from_market(girl, sold) == nullptr);
        CHECK(girl);
        CHECK(dive.num_girls() == 0);
        CHECK(salon.num_girls() == 0);
    }
    SUBCASE("a rival keeps its reserve, and one in trouble or in retreat buys nothing") {
        auto girl = salon_buys();
        dive.m_Gold = salon.m_Gold = 600;
        CHECK(rivals().buy_from_market(girl, sold) == nullptr);
        dive.m_Gold = salon.m_Gold = 30000;
        salon.m_InTrouble = true;
        dive.m_Stance = diplomacy::EStance::RETREAT;
        CHECK(rivals().buy_from_market(girl, sold) == nullptr);
        salon.m_InTrouble = false;
        CHECK(rivals().buy_from_market(girl, sold) == &salon);
    }
    SUBCASE("a full house buys only a girl who earns a quarter more than its weakest slave, and sells that one") {
        salon.m_Rooms = 2;
        const auto earns = [](sGirl& girl) { return rival_girls::net_income(girl, EClass::SALON) > 0; };
        auto a = girl_where(100.0, earns), b = girl_where(100.0, earns);
        const sGirl* weak = rival_girls::net_income(*a, EClass::SALON) <= rival_girls::net_income(*b, EClass::SALON)
                            ? a.get() : b.get();
        const int weak_net = rival_girls::net_income(*weak, EClass::SALON);
        REQUIRE(weak_net > 0);
        rivals().give_girl(salon, a);
        rivals().give_girl(salon, b);
        auto same = girl_where(100.0, [&](sGirl& girl) {
            return rival_girls::net_income(girl, EClass::SALON) * 100 < weak_net * rival_girls::BETTER_PERCENT;
        });
        CHECK(rivals().buy_from_market(same, sold) != &salon);
        CHECK(sold.empty());
        auto better = girl_where(120.0, [&](sGirl& girl) {
            const int net = rival_girls::net_income(girl, EClass::SALON);
            return net * 100 >= weak_net * rival_girls::BETTER_PERCENT &&
                   rival_girls::pays_back(net, g_Game->tariff().slave_buy_price(girl));
        });
        const sGirl* her = better.get();
        const int price = g_Game->tariff().slave_buy_price(*better);
        const int gold = salon.m_Gold;
        REQUIRE(rivals().buy_from_market(better, sold) == &salon);
        CHECK(salon.num_girls() == 2);
        CHECK(salon.m_Girls.find_by_id(her->GetID()) == her);
        REQUIRE(sold.size() == 1);
        CHECK(sold.front().get() == weak);
        CHECK(salon.m_Gold == gold - price + g_Game->tariff().slave_sell_price(*sold.front()));
    }
}

TEST_CASE("rival girls: the rival earns by its girls and lets go of one who does not earn her room") {
    g_Dice.seed(64u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& salon = bare_rival(EClass::SALON, 20000);
    for (int i = 0; i < 4; ++i) rivals().give_girl(salon, girl_of(120.0));
    auto poor = girl_of(45.0);
    const sGirl* her = poor.get();
    rivals().give_girl(salon, poor);
    REQUIRE(rival_girls::net_income(*her, EClass::SALON) < 0);
    const int market = (int)g_Game->GetSlaveMarket().num();

    rivals_week();
    // the poor girl was sold at the market, where the player can buy her
    CHECK(salon.num_girls() == 4);
    CHECK(salon.m_Girls.find_by_id(her->GetID()) == nullptr);
    CHECK((int)g_Game->GetSlaveMarket().num() == market + 1);
    CHECK(g_Game->GetSlaveMarket().find_by_id(her->GetID()) != nullptr);
    CHECK(messages_with(" sold " + her->FullName() + " at the slave market for ") == 1);
    // its income is what its girls earn (and the businesses, of which it has none)
    CHECK(salon.m_LastIncome >= rival_girls::weekly_income(salon.m_Girls, EClass::SALON));
}

TEST_CASE("rival girls: more girls than rooms, the weakest go; in retreat and short of gold it sells a slave") {
    g_Dice.seed(65u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& dive = bare_rival(EClass::DIVE, 20000);
    dive.m_Rooms = 3;
    for (int i = 0; i < 5; ++i) rivals().give_girl(dive, girl_of(90.0));
    rivals_week();
    CHECK(dive.num_girls() == 3);

    dive.m_Stance = diplomacy::EStance::RETREAT;
    dive.m_Gold = 20000;
    rivals_week();
    // with gold to spare it keeps its girls
    CHECK(dive.num_girls() == 3);
    dive.m_NumGangs = 2;
    dive.m_GangsBeforeHits = 8;
    dive.m_LastHitWeek = static_cast<int>(g_Game->get_weeks_played());
    dive.m_Gold = dive.trouble_line() + 100;
    rivals_week();
    REQUIRE(dive.m_Stance == diplomacy::EStance::RETREAT);
    CHECK(dive.num_girls() == 2);
}

TEST_CASE("rival girls: a rival takes a better class only when its girls earn their rooms there") {
    g_Dice.seed(66u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = bare_rival(EClass::TOWNHOUSE, 80000);
    rival.m_Rooms = 4;
    SUBCASE("poor girls: it stays a townhouse") {
        for (int i = 0; i < 4; ++i) rivals().give_girl(rival, girl_of(60.0));
        REQUIRE(rival_girls::net_income(rival.m_Girls, EClass::SALON) <= 0);
        rivals_week();
        CHECK(rival.m_Class == EClass::TOWNHOUSE);
    }
    SUBCASE("good girls: it becomes a salon") {
        for (int i = 0; i < 4; ++i) rivals().give_girl(rival, girl_of(120.0));
        REQUIRE(rival_girls::net_income(rival.m_Girls, EClass::SALON) > 0);
        rivals_week();
        CHECK(rival.m_Class == EClass::SALON);
    }
}

TEST_CASE("rival girls: the owner lives off the gold that the house does not need, but not at war") {
    g_Dice.seed(67u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& salon = bare_rival(EClass::SALON, 60000);
    rivals_week();
    // a tenth of what is above the reserve (10 000 for a house without girls and gangs) is gone
    CHECK(salon.m_Gold < 60000 - 4000);
    CHECK(salon.m_Gold > 60000 - 6000);
    // a townhouse saves for the salon first
    cRival& townhouse = bare_rival(EClass::TOWNHOUSE, 40000, "brothel_3");
    rivals_week();
    CHECK(townhouse.m_Gold >= 40000 - 500);
    // at war the owner leaves the gold to the house: it pays the war wages
    salon.m_Gold = 60000;
    rivals().declare_war(salon);
    REQUIRE(salon.at_war());
    rivals_week();
    CHECK(salon.m_Gold >= 60000 - 500);
}

TEST_CASE("rival girls: kept in the save; an older save gives each rival as many girls as it had") {
    g_Dice.seed(68u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rivals().CreateRival(EClass::TOWNHOUSE, "brothel_2", 10000, 2, 6, 0);
    REQUIRE(rival.num_girls() == 6);
    std::vector<std::string> names;
    int slaves = 0;
    rival.m_Girls.visit([&](const sGirl& girl) {
        names.push_back(girl.FullName());
        if (girl.is_slave()) ++slaves;
    });

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    cRivalManager loaded;
    REQUIRE(loaded.LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    const cRival& back = *loaded.GetRival(0);
    REQUIRE(back.num_girls() == 6);
    std::vector<std::string> loaded_names;
    int loaded_slaves = 0;
    back.m_Girls.visit([&](const sGirl& girl) {
        loaded_names.push_back(girl.FullName());
        if (girl.is_slave()) ++loaded_slaves;
    });
    CHECK(loaded_names == names);
    CHECK(loaded_slaves == slaves);
    CHECK(back.m_GirlsToCreate == 0);

    // a save of format 10 had only the number
    tinyxml2::XMLDocument old;
    old.Parse(R"(<Root SaveFormat="10"><Rival_Manager><Rivals>
                   <Rival Name="Old Hands" BrothelName="The Old Mill" Lot="brothel_4" Class="1" Rooms="30" Gold="9000"
                          NumGirls="7" NumGangs="2"/>
                 </Rivals></Rival_Manager></Root>)");
    auto* old_root = old.FirstChildElement("Root");
    const auto report = save_format::upgrade(*old_root);
    CHECK(report.From == 10);
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes.front().find("real girls") != std::string::npos);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(old_root->FirstChildElement("Rival_Manager")));
    cRival& converted = *rivals().GetRival(0);
    CHECK(converted.num_girls() == 0);
    CHECK(converted.m_GirlsToCreate == 7);
    rivals().after_load();
    CHECK(converted.num_girls() == 7);
    CHECK(converted.m_GirlsToCreate == 0);
    converted.m_Girls.visit([](const sGirl& girl) { CHECK(rival_girls::grade(girl) >= 2); });
}

TEST_CASE("rival girls: the player's sabotage scares off real girls, and a unique one goes back to the town") {
    g_Dice.seed(69u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = bare_rival(EClass::DIVE, 10000);
    auto unique = g_Game->GetRandomUniqueGirl(false, false, false, false, false);
    if (!unique) return;    // the test data has no unique girl to spare
    const auto id = unique->GetID();
    rivals().give_girl(rival, unique);
    CHECK(rivals().lose_girls(rival, 5) == 1);
    CHECK(rival.num_girls() == 0);
    bool back = false;
    for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) back = back || girl->GetID() == id;
    CHECK(back);
}

// Stage 5b measurement: the rivals of a new game over a year, by the class of their house at the end: gold, girls,
// what they earn and pay for their rooms, bribes and businesses. RUNS (8), WEEKS (52). Run with --no-skip.
TEST_CASE("stage 5b measurement: the rivals' economy by class" * doctest::skip()) {
    const char* runs_env = std::getenv("RUNS");
    const char* weeks_env = std::getenv("WEEKS");
    const int RUNS = runs_env ? std::atoi(runs_env) : 8, WEEKS = weeks_env ? std::atoi(weeks_env) : 52;
    double gold[3] = {}, girls[3] = {}, income[3] = {}, upkeep[3] = {}, bribes[3] = {}, count[3] = {}, biz[3] = {};
    double save_bytes = 0, save_ms = 0, load_ms = 0, game_bytes = 0;
    for (int run = 0; run < RUNS; ++run) {
        g_Dice.seed(7919u * (run + 1));
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(200000);
        rivals().CreateStartingRivals();
        for (int week = 1; week <= WEEKS; ++week) {
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
        }
        for (auto& r : rivals().GetRivals()) {
            const int c = static_cast<int>(r->m_Class);
            gold[c] += r->m_Gold;
            girls[c] += r->num_girls();
            income[c] += rival_girls::weekly_income(r->m_Girls, r->m_Class);
            upkeep[c] += rival_girls::upkeep(r->m_Girls, r->m_Class);
            bribes[c] += r->m_BribeRate;
            biz[c] += r->businesses();
            count[c] += 1;
        }
        // what the rivals' girls add to a save
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        const auto t0 = std::chrono::steady_clock::now();
        rivals().SaveRivalsXML(*root);
        tinyxml2::XMLPrinter printer;
        doc.Print(&printer);
        const auto t1 = std::chrono::steady_clock::now();
        cRivalManager loaded;
        loaded.LoadRivalsXML(root->FirstChildElement("Rival_Manager"));
        const auto t2 = std::chrono::steady_clock::now();
        save_bytes += printer.CStrSize();
        // and the whole game, for comparison
        tinyxml2::XMLDocument whole;
        auto* game_root = whole.NewElement("Root");
        whole.InsertEndChild(game_root);
        g_Game->SaveGame(*game_root);
        tinyxml2::XMLPrinter game_printer;
        whole.Print(&game_printer);
        game_bytes += game_printer.CStrSize();
        save_ms += std::chrono::duration<double, std::milli>(t1 - t0).count();
        load_ms += std::chrono::duration<double, std::milli>(t2 - t1).count();
    }
    for (int c = 0; c < establishment::NUM_CLASSES; ++c) {
        if (count[c] <= 0) continue;
        const double n = count[c];
        MESSAGE(std::string(establishment::class_data(static_cast<EClass>(c)).Name), " (", n / RUNS, " a run): gold ",
                static_cast<long>(gold[c] / n), ", girls ", girls[c] / n, ", their income ",
                static_cast<long>(income[c] / n), " and rooms ", static_cast<long>(upkeep[c] / n), " a week, bribes ",
                static_cast<long>(bribes[c] / n), ", businesses ", biz[c] / n);
    }
    MESSAGE("the rivals in a save: ", static_cast<long>(save_bytes / RUNS / 1024), " KB of ",
            static_cast<long>(game_bytes / RUNS / 1024), " KB, saved in ", save_ms / RUNS, " ms, loaded in ",
            load_ms / RUNS, " ms");
}
