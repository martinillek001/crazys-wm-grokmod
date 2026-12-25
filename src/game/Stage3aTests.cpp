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

// Stage 3a of the rebuild: rivals with brothels on the map, war with a rival, and taking a rival's brothel over.

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <set>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cRival.h"
#include "cRng.h"
#include "cGold.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "gang_missions.h"
#include "Takeover.h"
#include "RivalGirls.h"
#include "TownLots.h"
#include "Establishment.h"
#include "SaveFormat.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "scripting.h"

extern cRng g_Dice;

using establishment::EClass;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    /// A gang that wins nearly every fight.
    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.m_Stats[STAT_HEALTH] = 100;
        gang.give_potions(10);
        return gang;
    }

    /// A rival with this class on this lot, with nothing to defend it.
    cRival& defenceless_rival(EClass c, const char* lot, int girls = 12) {
        cRival& rival = rivals().CreateRival(c, lot, 6000, 0, girls, 10);
        return rival;
    }

    /// Runs a sabotage of a strong gang until the rival's brothel falls (a fight can go wrong); false if it never did.
    bool storm(const std::string& lot) {
        cMissionSabotage sabotage;
        for (int i = 0; i < 30; ++i) {
            if (!rivals().rival_on(lot)) return true;
            sGang gang = strong_gang();
            sabotage.run(gang);
        }
        return !rivals().rival_on(lot);
    }

    int girls_in_dungeon() { return (int)g_Game->dungeon().GetNumGirls(); }
}

TEST_CASE("stage 3a: a new game has four rivals on the free lots of the brothel street, one of each class and a dive") {
    g_Dice.seed(31u);
    test_game::sHeadlessGame game;
    CHECK(game.brothel->lot() == "golden_rose");
    rivals().CreateStartingRivals();
    REQUIRE(rivals().GetNumRivals() == 4);
    std::set<std::string> lots;
    int classes[3] = {0, 0, 0};
    std::set<std::string> names;
    for (auto& rival : rivals().GetRivals()) {
        lots.insert(rival->m_Lot);
        ++classes[static_cast<int>(rival->m_Class)];
        names.insert(rival->m_BrothelName);
        CHECK(rival->m_Rooms == town_lots::brothel_lot(rival->m_Lot).Rooms);
        CHECK(rival->num_girls() <= rival->max_girls());
        CHECK(rival->m_NumGangs > 0);
    }
    CHECK(lots == std::set<std::string>{"brothel_2", "brothel_3", "brothel_4", "brothel_5"});
    CHECK(classes[0] == 2);
    CHECK(classes[1] == 1);
    CHECK(classes[2] == 1);
    CHECK(names.size() == 4);
    // the better prize is harder to take
    for (auto& rival : rivals().GetRivals()) {
        if (rival->m_Class == EClass::SALON) CHECK(rival->m_NumGangs == 6);
        if (rival->m_Class == EClass::DIVE) CHECK(rival->m_NumGangs == 3);
    }
    // no lot is left for another rival
    CHECK(rivals().free_lots().empty());
    CHECK_FALSE(rivals().CreateRandomRival());
    CHECK(rivals().GetNumRivals() == 4);
}

TEST_CASE("stage 3a: a rival keeps one brothel: its girls fit the rooms and it never buys another") {
    g_Dice.seed(77u);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(100000);
    rivals().CreateStartingRivals();
    for (int week = 0; week < 52; ++week) {
        g_Game->NextWeek();
        scripting::answer_headless_dialogs();
        for (auto& rival : rivals().GetRivals()) {
            CHECK(rival->num_girls() <= rival->max_girls());
            CHECK(rival->m_NumGangs <= 8);
            CHECK_FALSE(rival->m_Lot.empty());
        }
    }
    // nobody took the brothels: they are all still there
    CHECK(rivals().GetNumRivals() == 4);
}

TEST_CASE("stage 3a: war with a rival") {
    g_Dice.seed(5u);
    test_game::sHeadlessGame game;
    cRival& small = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 3, 5, 10);
    cRival& big = rivals().CreateRival(EClass::DIVE, "brothel_3", 6000, 3, 20, 10);

    SUBCASE("the sabotage goes after the enemy, not the biggest rival") {
        CHECK(rivals().GetRandomRivalToSabotage() == &big);
        rivals().declare_war(small);
        CHECK(rivals().GetRandomRivalToSabotage() == &small);
    }
    SUBCASE("extortion takes the enemy's businesses first, even while free ones are left") {
        rivals().declare_war(small);
        // stage 3c: in the district where the gangs extort
        small.m_Businesses = districts::Counts{0, 10, 0, 0};
        big.m_Businesses = districts::Counts{0, 10, 0, 0};
        g_Game->gang_manager().extortion_target(districts::EDistrict::MARKET);
        REQUIRE(districts::free_businesses(districts::EDistrict::MARKET) > 0);
        cMissionExtortion extortion;
        for (int i = 0; i < 20 && small.businesses() > 0; ++i) {
            sGang gang = strong_gang();
            extortion.run(gang);
        }
        CHECK(small.businesses() == 0);
        CHECK(big.businesses() == 10);
        CHECK(g_Game->gang_manager().businesses(districts::EDistrict::MARKET) >= 10);
    }
    SUBCASE("war ends the protection of the first weeks") {
        CHECK(rivals().player_safe());
        rivals().declare_war(big);
        CHECK_FALSE(rivals().player_safe());
        rivals().make_peace();
        CHECK(rivals().player_safe());
    }
    SUBCASE("the relation is saved") {
        rivals().declare_war(big);
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        rivals().SaveRivalsXML(*root);
        cRivalManager loaded;
        REQUIRE(loaded.LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
        REQUIRE(loaded.GetNumRivals() == 2);
        CHECK_FALSE(loaded.GetRival(0)->at_war());
        CHECK(loaded.GetRival(1)->at_war());
        CHECK(loaded.GetRival(1)->m_Lot == "brothel_3");
        CHECK(loaded.GetRival(1)->m_BrothelName == big.m_BrothelName);
    }
}

TEST_CASE("stage 3a: the player's sabotage no longer burns the rival's brothel, it scares off girls") {
    g_Dice.seed(11u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 8, 20, 10);
    cMissionSabotage sabotage;
    int girls = rival.num_girls();
    bool scared = false;
    for (int i = 0; i < 10 && rival.m_NumGangs > 1; ++i) {
        sGang gang = strong_gang();
        sabotage.run(gang);
        scared = scared || rival.num_girls() < girls;
        REQUIRE(rivals().rival_on("brothel_2") == &rival);
    }
    CHECK(scared);
}

TEST_CASE("stage 3a: storming the house of a rival without gangs") {
    g_Dice.seed(23u);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(1000);
    cRival& rival = defenceless_rival(EClass::TOWNHOUSE, "brothel_4", 18);
    const std::string brothel_name = rival.m_BrothelName;
    const int rival_gold = rival.m_Gold;
    const int businesses = rivals().GetNumBusinesses();
    REQUIRE(businesses == 10);
    const int suspicion = g_Game->player().suspicion();
    const int dungeon = girls_in_dungeon();
    const long gold = g_Game->gold().ival();
    const int slaves = (int)rival.m_Girls.count([](const sGirl& girl) { return girl.is_slave(); });
    REQUIRE(slaves > 0);
    REQUIRE(slaves < rival.num_girls());

    REQUIRE(storm("brothel_4"));
    cBuilding* taken = g_Game->buildings().building_on("brothel_4");
    REQUIRE(taken);
    CHECK(taken->type() == BuildingType::BROTHEL);
    CHECK(taken->name() == brothel_name);
    CHECK(taken->brothel_class() == EClass::TOWNHOUSE);
    CHECK(taken->has_equipment(establishment::BATHS));
    CHECK_FALSE(taken->has_equipment(establishment::PARLOURS));
    CHECK(taken->num_rooms() == town_lots::brothel_lot("brothel_4").Rooms);
    // stage 5b: the slaves (those not scared off by the fights before) are the gang's loot, the free girls scatter
    CHECK(taken->num_girls() == 0);
    CHECK(girls_in_dungeon() > dungeon);
    CHECK(girls_in_dungeon() <= dungeon + slaves);
    for (auto& girl : g_Game->dungeon().girls()) CHECK(girl.m_Girl->is_slave());
    CHECK(game.sink->has_message_containing("slaves to your dungeon"));
    CHECK(game.sink->has_message_containing("free girls have scattered"));
    // a quarter of the gold (it comes in with the week's income, like all plunder), the guard's attention, and the
    // rival is gone with its businesses
    const int loot = rival_gold * takeover::STORM_LOOT_PERCENT / 100;
    CHECK(game.sink->has_message_containing("carried off " + std::to_string(loot) + " gold"));
    CHECK(g_Game->gold().ival() == gold);
    CHECK(g_Game->player().suspicion() >= suspicion + takeover::STORM_SUSPICION);
    CHECK(rivals().GetNumRivals() == 0);
    CHECK(rivals().GetNumBusinesses() == 0);
    CHECK(g_Game->buildings().num_buildings(BuildingType::BROTHEL) == 2);
}

TEST_CASE("stage 3a: buying the brothel of a rival in trouble") {
    g_Dice.seed(41u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::SALON, "brothel_5", 100, 2, 25, 10);

    SUBCASE("only a rival in trouble sells") {
        g_Game->gold().misc_credit(100000);
        rival.m_InTrouble = false;
        CHECK_FALSE(takeover::why_not_buy(rival).empty());
    }
    SUBCASE("and only for the gold") {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        rival.m_InTrouble = true;
        CHECK(takeover::why_not_buy(rival).find("more gold") != std::string::npos);
    }
    SUBCASE("half the worth of the house, and its slaves and the content free girls stay") {
        g_Game->gold().misc_credit(100000);
        rival.m_InTrouble = true;
        // 40 rooms at 1000, the townhouse (8000 and baths 4000) and the salon (25000 and parlours 6000)
        CHECK(takeover::brothel_value(rival) == 40000 + 12000 + 31000);
        CHECK(takeover::house_price(rival) == 41500);
        // the study of 25 December: and half the market price of the girls who stay (RivalHouseTests.cpp)
        const long price = takeover::buyout_price(rival);
        CHECK(price == 41500 + takeover::girls_price(rival));
        CHECK(takeover::girls_price(rival) > 0);
        // stage 5b: its own girls: the slaves, and the free girls who are content
        int staying = 0, unhappy_free = 0;
        rival.m_Girls.visit([&](const sGirl& girl) {
            if (girl.is_slave() || girl.happiness() >= takeover::STAY_HAPPINESS) ++staying;
            else ++unhappy_free;
        });
        CHECK(takeover::girls_bought(rival) == staying);
        CHECK(staying + unhappy_free == 25);
        REQUIRE(takeover::why_not_buy(rival).empty());
        const long gold = g_Game->gold().ival();
        const int suspicion = g_Game->player().suspicion();

        cBuilding& bought = takeover::buy(rival);
        CHECK(g_Game->gold().ival() == gold - price);
        CHECK(g_Game->player().suspicion() == suspicion);
        CHECK(bought.lot() == "brothel_5");
        CHECK(bought.brothel_class() == EClass::SALON);
        CHECK(bought.has_equipment(establishment::BATHS));
        CHECK(bought.has_equipment(establishment::PARLOURS));
        CHECK(rivals().GetNumRivals() == 0);
        REQUIRE(bought.num_girls() == staying);
        bought.girls().apply([](sGirl& girl) {
            CHECK(takeover::stays(girl));
            CHECK(girl.m_DayJob == JOB_WHOREBROTHEL);
            CHECK(girl.m_NightJob == JOB_WHOREBROTHEL);
        });
    }
    SUBCASE("a slave stays however she feels, a free girl only if she is content") {
        rival.m_Girls.apply([](sGirl& girl) { girl.set_stat(STAT_HAPPINESS, 20); });
        const int slaves = (int)rival.m_Girls.count([](const sGirl& girl) { return girl.is_slave(); });
        REQUIRE(slaves > 0);
        CHECK(takeover::girls_bought(rival) == slaves);
        rival.m_Girls.apply([](sGirl& girl) { girl.set_stat(STAT_HAPPINESS, takeover::STAY_HAPPINESS); });
        CHECK(takeover::girls_bought(rival) == 25);
    }
}

TEST_CASE("stage 3a: a rival without gold gets into trouble, loses its gangs and girls, and then sells cheap") {
    g_Dice.seed(3u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", -500, 4, 10, 0);
    int gangs = rival.m_NumGangs;
    g_Game->NextWeek();
    scripting::answer_headless_dialogs();
    REQUIRE(rivals().rival_on("brothel_2") == &rival);
    if (rival.m_Gold < 0) {
        CHECK(rival.m_NumGangs < gangs);
    }
    CHECK(rival.m_InTrouble == (rival.m_Gold < rival.trouble_line()));
    if (rival.m_InTrouble) {
        bool told = false;
        const auto& events = rivals().GetEvents();
        for (int e = 0; e < events.GetNumEvents(); ++e) {
            told = told || events.GetMessage(e).GetMessage().find("cannot pay the gangs and the girls, and sells") != std::string::npos;
        }
        CHECK(told);
    }
}

TEST_CASE("stage 3a: war wages make the rival's week dearer, but not its line of trouble") {
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 5000, 4, 10, 0);
    rival.m_BribeRate = 100;
    // stage 5b: the rooms of its girls cost what they cost the player
    const int peace = 100 + rival_girls::upkeep(rival.m_Girls, rival.m_Class) + 4 * cRival::GANG_WAGE;
    CHECK(rival.weekly_upkeep() == peace);
    CHECK(rival.trouble_line() == cRival::TROUBLE_WEEKS * peace);
    rivals().declare_war(rival);
    CHECK(rival.weekly_upkeep() == peace + 4 * (cRival::WAR_WAGE - cRival::GANG_WAGE));
    CHECK(rival.trouble_line() == cRival::TROUBLE_WEEKS * peace);
    rivals().make_peace();
    CHECK(rival.weekly_upkeep() == peace);
}

TEST_CASE("stage 3a: a building keeps its lot, also through a save") {
    test_game::sHeadlessGame game;
    auto& building = g_Game->buildings().AddBuilding(
            BrothelCreationData{30, "Brothel2.jpg", BuildingType::BROTHEL});
    // without a lot, a building gets the first free one of its type
    CHECK(building.lot() == "brothel_2");
    building.set_lot("brothel_4");
    tinyxml2::XMLDocument doc;
    auto* element = doc.NewElement("Brothel");
    doc.InsertEndChild(element);
    building.save_xml(*element);
    CHECK(std::string(element->Attribute("Lot")) == "brothel_4");
    CHECK(g_Game->buildings().building_on("brothel_4") == &building);
    CHECK(g_Game->buildings().building_on("brothel_2") == nullptr);
    // the next brothel without a lot takes brothel_2, which is free again
    auto& next = g_Game->buildings().AddBuilding(BrothelCreationData{25, "Brothel1.jpg", BuildingType::BROTHEL});
    CHECK(next.lot() == "brothel_2");
    // a rival cannot move into a lot the player has
    auto free = rivals().free_lots();
    CHECK(std::find(free.begin(), free.end(), "brothel_4") == free.end());
    CHECK(std::find(free.begin(), free.end(), "brothel_2") == free.end());
    CHECK(free.size() == 2);
}

TEST_CASE("stage 3a: save format 6: the buildings get their lots, the old rivals go and new ones come on load") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="5"><Buildings>
        <Workshop Name="Workshop"/>
        <Brothel Name="The Rose"/>
        <House Name="House"/>
        <Brothel Name="The Lily"/>
        <MovieStudio Name="Studio"/>
    </Buildings><Rival_Manager FirstGangWeek="3"><Rivals>
        <Rival Name="Old One" NumBrothels="4" Gold="90000"/>
        <Rival Name="Old Two" NumBrothels="2" Gold="40000"/>
    </Rivals></Rival_Manager></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(report.From == 5);
    auto* buildings = root.FirstChildElement("Buildings");
    auto lot_of = [&](const char* name) {
        for (auto* b = buildings->FirstChildElement(); b; b = b->NextSiblingElement()) {
            if (std::string(b->Attribute("Name")) == name) {
                const char* lot = b->Attribute("Lot");
                return std::string(lot ? lot : "");
            }
        }
        return std::string("<none>");
    };
    // brothels first, in order, then the others on their own lots; format 12 gives the workshop a lot of its own
    CHECK(lot_of("The Rose") == "golden_rose");
    CHECK(lot_of("The Lily") == "brothel_2");
    CHECK(lot_of("Workshop") == "workshop");
    CHECK(lot_of("House") == "player_house");
    CHECK(lot_of("Studio") == "studio");
    auto* manager = root.FirstChildElement("Rival_Manager");
    CHECK_FALSE(manager->FirstChildElement("Rivals")->FirstChildElement("Rival"));
    CHECK(manager->BoolAttribute("NewRivals"));
    CHECK(manager->IntAttribute("FirstGangWeek") == 3);
    // the rivals, then (format 10) the studio that became a theatre, (format 12) the five districts
    REQUIRE(report.Notes.size() == 3);
    CHECK(report.Notes[0].find("old rivals have left") != std::string::npos);
    CHECK(report.Notes[0].find("3 of them") != std::string::npos);
    CHECK(report.Notes[1].find("film studio became a theatre") != std::string::npos);
    CHECK(report.Notes[2].find("Workshop stands on a new lot") != std::string::npos);

    // on load, the new rivals take the free lots of a game with one brothel
    g_Dice.seed(8u);
    test_game::sHeadlessGame game;
    REQUIRE(rivals().LoadRivalsXML(manager));
    CHECK(rivals().GetNumRivals() == 0);
    rivals().after_load();
    CHECK(rivals().GetNumRivals() == 4);
    // only once
    rivals().after_load();
    CHECK(rivals().GetNumRivals() == 4);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       measurement
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    int env_int(const char* name, int fallback) {
        const char* value = std::getenv(name);
        return value ? std::atoi(value) : fallback;
    }
    void hire(int mission) {
        auto& gm = g_Game->gang_manager();
        if (gm.GetHireableGangs().empty()) gm.AddNewGang(false);
        gm.HireGang(0);
        gm.SetMission(*gm.GetPlayerGangs().back(), mission);
    }
    void keep_gangs(int mission, int count) {
        int have = 0;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->m_MissionID == mission) ++have;
        }
        for (; have < count; ++have) hire(mission);
    }
}

TEST_CASE("stage 3a measurement: rivals over two years, and how long a takeover takes" * doctest::skip()) {
    // RUNS, WEEKS; the player's gangs: ATTACK (sabotage), EXTORT, GUARD; WAR=1 declares war, on TARGET=weakest (the
    // fewest gangs) or TARGET=salon (the best class); BUY=1 buys a rival's brothel as soon as it is for sale
    const int RUNS = env_int("RUNS", 8), WEEKS = env_int("WEEKS", 104);
    const int ATTACK = env_int("ATTACK", 0), EXTORT = env_int("EXTORT", 0), GUARD = env_int("GUARD", 1);
    const bool WAR = env_int("WAR", 0) != 0, BUY = env_int("BUY", 0) != 0;
    const std::string TARGET = std::getenv("TARGET") ? std::getenv("TARGET") : "weakest";
    double gold_1y = 0, gold_2y = 0, gangs = 0, bribes = 0, attacks_1y = 0, stolen_1y = 0, businesses_1y = 0;
    // stage 5b: the rivals' girls after a year, what one earns a week, and what they bought and sold at the market
    double girls_1y = 0, rooms_1y = 0, girl_income_1y = 0, bought_1y = 0, sold_1y = 0;
    int samples = 0, troubled_1y = 0, troubled_runs = 0;
    std::vector<int> first_take, salon_take, first_buy, first_trouble;
    for (int run = 0; run < RUNS; ++run) {
        g_Dice.seed(7919u * (run + 1));
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(200000);
        rivals().CreateStartingRivals();
        int first = 0, salon = 0, bought = 0, trouble = 0;
        for (int week = 1; week <= WEEKS; ++week) {
            keep_gangs(MISS_GUARDING, GUARD);
            keep_gangs(MISS_SABOTAGE, ATTACK);
            keep_gangs(MISS_EXTORTION, EXTORT);
            if (WAR && !rivals().enemy()) {
                cRival* target = nullptr;
                for (auto& rival : rivals().GetRivals()) {
                    if (!target) target = rival.get();
                    else if (TARGET == "salon" ? rival->m_Class > target->m_Class
                                               : rival->m_NumGangs < target->m_NumGangs) target = rival.get();
                }
                if (target) rivals().declare_war(*target);
            }
            if (BUY) {
                for (auto& rival : rivals().GetRivals()) {
                    if (rival->m_InTrouble && takeover::why_not_buy(*rival).empty()) {
                        takeover::buy(*rival);
                        if (!bought) bought = week;
                        break;
                    }
                }
            }
            const int brothels = g_Game->buildings().num_buildings(BuildingType::BROTHEL);
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
            if (g_Game->gold().ival() < 50000) g_Game->gold().misc_credit(100000);
            if (!first && g_Game->buildings().num_buildings(BuildingType::BROTHEL) > brothels) first = week;
            if (!salon) {
                for (auto& building : g_Game->buildings().buildings()) {
                    if (building->lot() != "golden_rose" && building->brothel_class() == EClass::SALON) salon = week;
                }
            }
            for (auto& rival : rivals().GetRivals()) {
                if (rival->m_InTrouble && !trouble) trouble = week;
            }
            // TRACE=n prints the rival at war, week by week, in run n
            if (env_int("TRACE", 0) == run + 1) {
                if (const cRival* e = rivals().enemy()) {
                    std::printf("w%3d %-22s %-9s gold %6d line %5d girls %2d/%2d gangs %d biz %2d bribe %4d%s\n", week,
                                e->m_Name.c_str(), establishment::class_data(e->m_Class).Name, e->m_Gold,
                                e->trouble_line(), e->num_girls(), e->m_Rooms, e->m_NumGangs,
                                e->businesses(), e->m_BribeRate, e->m_InTrouble ? "  TROUBLE" : "");
                }
            }
            if (week <= 52) {
                const auto& events = rivals().GetEvents();
                for (int e = 0; e < events.GetNumEvents(); ++e) {
                    const auto& event = events.GetMessage(e);
                    if (event.GetMessage().find(" at the slave market for ") != std::string::npos) {
                        if (event.GetMessage().find(" bought ") != std::string::npos) bought_1y += 1;
                        if (event.GetMessage().find(" sold ") != std::string::npos) sold_1y += 1;
                    }
                    if (!event.IsDanger()) continue;
                    attacks_1y += 1;
                    const std::string& text = event.GetMessage();
                    auto at = text.find("get away with ");
                    if (at != std::string::npos) stolen_1y += std::atoi(text.c_str() + at + 14);
                }
            }
            if (week == 52) businesses_1y += districts::total(g_Game->gang_manager().businesses());
            if (week == 52 && rivals().GetNumRivals() > 0) {
                double girls = 0, rooms = 0, income = 0;
                for (auto& rival : rivals().GetRivals()) {
                    girls += rival->num_girls();
                    rooms += rival->max_girls();
                    income += rival_girls::weekly_income(rival->m_Girls, rival->m_Class);
                }
                girls_1y += girls / rivals().GetNumRivals();
                rooms_1y += rooms / rivals().GetNumRivals();
                girl_income_1y += girls > 0 ? income / girls : 0;
            }
            if (week == 52 || week == WEEKS) {
                double total = 0;
                for (auto& rival : rivals().GetRivals()) total += rival->m_Gold;
                const double per = rivals().GetNumRivals() ? total / rivals().GetNumRivals() : 0;
                (week == 52 ? gold_1y : gold_2y) += per;
            }
        }
        for (auto& rival : rivals().GetRivals()) { gangs += rival->m_NumGangs; bribes += rival->m_BribeRate; ++samples; }
        if (first) first_take.push_back(first);
        if (salon) salon_take.push_back(salon);
        if (bought) first_buy.push_back(bought);
        if (trouble) { first_trouble.push_back(trouble); ++troubled_runs; }
        if (trouble && trouble <= 52) ++troubled_1y;
    }
    auto median = [](std::vector<int> v) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    MESSAGE("attack " << ATTACK << ", extort " << EXTORT << ", guard " << GUARD
            << std::string(WAR ? ", war on the " + TARGET : "") << std::string(BUY ? ", buying" : "")
            << ":\n  rival gold after a year " << (long)(gold_1y / RUNS) << ", after " << WEEKS << " weeks "
            << (long)(gold_2y / RUNS) << "; rival gangs at the end " << (samples ? gangs / samples : 0) << ", bribes "
            << (long)(samples ? bribes / samples : 0)
            << "\n  stormed: " << first_take.size() << " of " << RUNS << " runs, "
            << std::count_if(first_take.begin(), first_take.end(), [](int w) { return w <= 52; })
            << " within a year (median week " << median(first_take)
            << "), a salon in " << salon_take.size() << " (median week " << median(salon_take) << ")"
            << "\n  a rival in trouble: " << troubled_1y << " runs within a year, " << troubled_runs
            << " in all (median week " << median(first_trouble) << "); bought in " << first_buy.size()
            << " (median week " << median(first_buy) << ")"
            << "\n  rival attacks on the player in the first year: " << attacks_1y / RUNS << ", gold stolen "
            << (long)(stolen_1y / RUNS) << "; the player's businesses after a year " << businesses_1y / RUNS
            << "\n  a rival's girls after a year " << girls_1y / RUNS << " of " << rooms_1y / RUNS << " rooms, "
            << (long)(girl_income_1y / RUNS) << " gold a girl a week; at the slave market in the first year "
            << bought_1y / RUNS << " bought, " << sold_1y / RUNS << " sold");
}
