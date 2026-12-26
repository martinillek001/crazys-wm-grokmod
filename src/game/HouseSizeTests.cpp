/*
 * What it costs to be big: the profit tax, the public works that free the player from it, and the gold that disappears
 * in a big building without a manager.
 */

#include "doctest.h"
#include <deque>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "HeadlessTestGame.h"
#include "ScriptedUI.h"
#include "Factions.h"
#include "HouseSize.h"
#include "Heist.h"
#include "Moneylender.h"
#include "TownEvents.h"
#include "cGold.h"
#include "cRng.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cJobManager.h"

using factions::EFaction;
using factions::ETownEvent;

namespace {
    void profit(long gold) { g_Game->moneylender().Profit.assign(4, gold); }
}

TEST_CASE("house size: a small house pays no profit tax, a rich one more and more") {
    CHECK(house_size::profit_tax(-500) == 0);
    CHECK(house_size::profit_tax(3000) == 0);
    CHECK(house_size::profit_tax(5000) == 200);
    CHECK(house_size::profit_tax(10000) == 700);
    CHECK(house_size::profit_tax(20000) == 2700);
    CHECK(house_size::profit_tax(30000) == 4700);
    CHECK(house_size::profit_tax(50000) == 10700);

    test_game::sHeadlessGame game;
    auto& town = g_Game->factions();
    town.change_tenths(EFaction::CITY_HALL, -town.tenths(EFaction::CITY_HALL), "test");
    profit(20000);
    CHECK(house_size::tax_now(20000) == 2700);
    // a week that went badly is not taxed as a good one, a very good one not at once
    CHECK(house_size::tax_now(2000) == 0);
    CHECK(house_size::tax_now(90000) == 2700);
    town.change(EFaction::CITY_HALL, 60, "test");
    CHECK(house_size::tax_now(20000) == 2700 * 70 / 100);
    town.change(EFaction::CITY_HALL, -120, "test");
    CHECK(house_size::tax_now(20000) == 2700 * 130 / 100);
}

TEST_CASE("house size: the public works free the player from the profit tax for a while") {
    for (int choice : {0, 1}) {
        test_game::sHeadlessGame game;
        auto& town = g_Game->factions();
        auto& events = g_Game->town_events();
        town.change_tenths(EFaction::CITY_HALL, -town.tenths(EFaction::CITY_HALL), "test");
        CHECK_FALSE(events.fits(ETownEvent::WORKS));
        profit(20000);
        REQUIRE(events.fits(ETownEvent::WORKS));
        g_Game->gold().misc_credit(100000);
        const long before = g_Game->gold().ival();
        test_game::cScriptedUI ui(std::deque<int>{choice});
        {
            test_game::sScopedUI scoped(ui);
            REQUIRE(events.start(ETownEvent::WORKS));
            ui.answer_all();
        }
        CHECK(before - g_Game->gold().ival() == (choice == 0 ? 27000 : 0));
        CHECK(town.standing(EFaction::CITY_HALL) == (choice == 0 ? 15 : -5));
        CHECK(events.tax_free_weeks() == (choice == 0 ? house_size::WORKS_FREE_WEEKS : 0));
        CHECK(events.fits(ETownEvent::WORKS) == (choice == 1));
        CHECK((house_size::tax_now(20000) == 0) == (choice == 0));

        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("TownEvents");
        doc.InsertFirstChild(el);
        events.save(*el);
        factions::cTownEvents loaded;
        loaded.load(el);
        CHECK(loaded.tax_free_weeks() == events.tax_free_weeks());

        for (int i = 0; i < house_size::WORKS_FREE_WEEKS; ++i) g_Game->advance_date();
        CHECK(house_size::tax_now(20000) > 0);
    }
}

TEST_CASE("house size: gold disappears in a big building without a manager") {
    CHECK(house_size::leak_percent(10, 0) == 0);
    CHECK(house_size::leak_percent(11, 0) == 10);
    CHECK(house_size::leak_percent(11, 1) == 5);
    CHECK(house_size::leak_percent(11, 2) == 0);

    for (int count : {5, 12}) {
        test_game::sHeadlessGame game;
        for (int i = 0; i < count; ++i) {
            auto girl = std::make_shared<sGirl>(false);
            game.brothel->add_girl(girl);
            girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
        }
        game.brothel->m_Finance.brothel_work(1000);
        game.brothel->EndWeek();
        bool told = false;
        for (int i = 0; i < game.brothel->m_Events.GetNumEvents(); ++i) {
            told |= game.brothel->m_Events.GetMessage(i).GetMessage().find("100 gold disappeared") != std::string::npos;
        }
        CHECK(told == (count == 12));
    }
}

TEST_CASE("heist: the fence pays a newcomer half") {
    CHECK(heist::loot_percent(0) == 50);
    CHECK(heist::loot_percent(9) == 50);
    CHECK(heist::loot_percent(10) == 100);
    test_game::sHeadlessGame game;
    CHECK(heist::target_text(0).find(" 750 to 1500 gold") != std::string::npos);
    CHECK(heist::target_text(0).find("pays half") != std::string::npos);
    for (int i = 0; i < 9; ++i) g_Game->advance_date();
    CHECK(heist::target_text(0).find(" 1500 to 3000 gold") != std::string::npos);
    CHECK(heist::target_text(0).find("pays half") == std::string::npos);
}

TEST_CASE("jobs: the bar and the shows earn more than a girl costs, even when few guests come") {
    struct sCase { JOBS Job; bool Casino; };
    for (const auto& c : {sCase{JOB_BROTHELBARMAID, false}, sCase{JOB_BROTHELSTRIPPER, false}, sCase{JOB_SINGER, true},
                          sCase{JOB_PIANO, true}, sCase{JOB_BARCOOK, true}, sCase{JOB_WAITRESS, true},
                          sCase{JOB_ENTERTAINMENT, true}, sCase{JOB_XXXENTERTAINMENT, true},
                          sCase{JOB_CASINOSTRIPPER, true}}) {
        g_Dice.seed(31);
        test_game::sHeadlessGame game;
        cBuilding& building = c.Casino ? g_Game->buildings().AddBuilding(BrothelCreationData{20, "Centre.jpg", BuildingType::CASINO})
                                       : *game.brothel;
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Test", "", "Girl");
        girl->set_slave();
        for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY,
                           STAT_CONSTITUTION, STAT_STRENGTH, STAT_REFINEMENT}) {
            girl->set_stat(stat, 60);
        }
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 60);
        building.add_girl(girl);
        girl->house(100);       // a slave: all of it is the house's
        building.m_NumRooms = 1;
        long profit = 0;
        constexpr int WEEKS = 20;
        for (int week = 0; week < WEEKS; ++week) {
            girl->m_DayJob = girl->m_NightJob = c.Job;
            girl->set_stat(STAT_OBEDIENCE, 100);
            girl->set_stat(STAT_HAPPINESS, 90);
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
            g_Game->NextWeek();
            profit += building.week_profit();
        }
        CAPTURE(std::string(get_job_name(c.Job)));
        CHECK(profit / WEEKS > 0);
    }
}

TEST_CASE("jobs: the beasts are looked after on the farm, not in the brothel") {
    test_game::sHeadlessGame game;
    CHECK_FALSE(game.brothel->offers_job(JOB_BEASTCARER));
    CHECK(game.brothel->offers_job(JOB_EXPLORECATACOMBS));
    CHECK(game.brothel->offers_job(JOB_MASSEUSE));
}

TEST_CASE("casino: a full crew earns more than six escorts") {
    const std::vector<JOBS> crew = {JOB_CASINOMANAGER, JOB_DEALER, JOB_DEALER, JOB_DEALER, JOB_BARMAID, JOB_WAITRESS,
                                    JOB_BARCOOK, JOB_SINGER, JOB_PIANO, JOB_ENTERTAINMENT, JOB_XXXENTERTAINMENT};
    const std::vector<JOBS> escorts(6, JOB_ESCORT);
    constexpr int GAMES = 6, WEEKS = 16;
    for (int skill : {60, 90}) {
        long earned[2] = {0, 0};
        for (int which : {0, 1}) {
            for (int seed = 1; seed <= GAMES; ++seed) {
                g_Dice.seed(seed * 41);
                test_game::sHeadlessGame game;
                g_Game->town_events().enabled(false);
                cBuilding& casino = game.casino();
                std::vector<std::shared_ptr<sGirl>> girls;
                const auto& jobs = which == 0 ? crew : escorts;
                for (JOBS job : jobs) {
                    auto girl = std::make_shared<sGirl>(false);
                    girl->SetName("Test", "", "Girl");
                    for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY,
                                       STAT_CONSTITUTION, STAT_STRENGTH, STAT_REFINEMENT}) {
                        girl->set_stat(stat, skill);
                    }
                    for (SKILLS s : SkillsRange) girl->set_skill_direct(s, skill);
                    // the manager must be free, and is paid
                    if (job == JOB_CASINOMANAGER) girl->set_default_house_percent();
                    else {
                        girl->set_slave();
                        girl->house(100);
                    }
                    casino.add_girl(girl);
                    girls.push_back(girl);
                }
                for (int week = 0; week < WEEKS; ++week) {
                    for (std::size_t i = 0; i < girls.size(); ++i) {
                        girls[i]->m_DayJob = girls[i]->m_NightJob = jobs[i];
                        girls[i]->set_stat(STAT_OBEDIENCE, 100);
                        girls[i]->set_stat(STAT_HAPPINESS, 90);
                        girls[i]->set_stat(STAT_HEALTH, 100);
                        girls[i]->set_stat(STAT_TIREDNESS, 0);
                    }
                    g_Game->NextWeek();
                    earned[which] += casino.week_profit();
                }
            }
        }
        MESSAGE("skill ", skill, ": full crew ", earned[0] / (GAMES * WEEKS), " a week, six escorts ",
                earned[1] / (GAMES * WEEKS));
        CHECK(earned[0] > earned[1]);
    }
}
