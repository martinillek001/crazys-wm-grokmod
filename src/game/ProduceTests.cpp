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

#include "doctest.h"
#include "Constants.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <tinyxml2.h>
#include "Produce.h"
#include "cGold.h"
#include "cRng.h"
#include "cInventory.h"
#include "Inventory.h"
#include "sStorage.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"

extern cRng g_Dice;

namespace {
    cBuilding& add_building(BuildingType type) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", type});
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), 80);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_INTELLIGENCE, STAT_CONSTITUTION,
                           STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    void rested_week(std::initializer_list<std::shared_ptr<sGirl>> girls) {
        for (auto& girl : girls) {
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_HEALTH, 100);
            girl->set_stat(STAT_HAPPINESS, 90);
            girl->set_stat(STAT_OBEDIENCE, 100);
        }
        g_Game->NextWeek();
    }

    int items() {
        int count = 0;
        for (auto& entry : g_Game->player().inventory().all_items()) count += entry.second.count;
        return count;
    }

    bool says(const cBuilding& building, const std::string& text) {
        for (int i = 0; i < building.m_Events.GetNumEvents(); ++i) {
            if (building.m_Events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }
}

TEST_CASE("produce: the week of a workshop counts its goods and its materials") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto& shop = add_building(BuildingType::WORKSHOP);
    auto smith = add_worker(shop, JOB_BLACKSMITH);
    for (int week = 0; week < 6 && shop.m_CraftKept == 0; ++week) rested_week({smith});
    REQUIRE(shop.m_CraftKept > 0);
    CHECK(shop.goods_worth() == shop.m_CraftWorth);
    CHECK(shop.cash_profit() == shop.m_Finance.total_profit() - shop.m_CraftCost);
    CHECK(shop.week_profit() == shop.cash_profit() + shop.goods_worth());
    CHECK(shop.week_profit() > shop.cash_profit());
    CHECK(building_need(shop).find("no seller and no automatic sale") != std::string::npos);
}

TEST_CASE("produce: the automatic sale of a workshop sells everything at the usual price") {
    test_game::sHeadlessGame game;
    auto& shop = add_building(BuildingType::WORKSHOP);
    auto smith = add_worker(shop, JOB_BLACKSMITH);
    // the same dice: the same things are made, once kept and once sold
    long kept = 0, sold = 0;
    g_Dice.seed(5);
    rested_week({smith});
    kept = shop.m_CraftWorth;
    REQUIRE(kept > 0);
    CHECK(items() > 0);
    const int before = items();
    shop.set_auto_sell(true);
    for (int week = 0; week < 6 && sold == 0; ++week) {
        rested_week({smith});
        sold = shop.m_Finance.total_earned();
    }
    CHECK(sold > 0);
    CHECK(items() == before);
    CHECK(shop.m_CraftKept == 0);
    CHECK(shop.goods_worth() == 0);
    CHECK(shop.m_CraftCost > 0);            // the materials still count
    CHECK(building_need(shop).empty());
}

TEST_CASE("produce: a farm sells its week's produce, but not the beasts and not what was in the store before") {
    g_Dice.seed(7);
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    g_Game->storage().add_to_food(500);
    produce::store(farm, produce::FOOD, 1000);
    produce::store(farm, produce::ALCHEMY, 2);
    produce::store(farm, produce::BEASTS, 3);
    const int beasts = g_Game->storage().beasts();
    CHECK(farm.goods_worth() == 100 + 160 + 240);

    SUBCASE("off: it stays in the store") {
        produce::end_week(farm);
        CHECK(g_Game->storage().food() == 1500);
        CHECK(farm.m_Finance.total_earned() == 0);
    }
    SUBCASE("on") {
        farm.set_auto_sell(true);
        produce::end_week(farm);
        CHECK(g_Game->storage().food() == 500);
        CHECK(g_Game->storage().alchemy() == 0);
        CHECK(g_Game->storage().beasts() == beasts);
        CHECK(farm.m_Finance.total_earned() == 260);
        CHECK(farm.goods_worth() == 240);
        CHECK(says(farm, "Sold automatically at the end of the week: 1000 food, 2 alchemy items, for 260 gold."));
    }
    SUBCASE("what the kitchens used is not sold") {
        farm.set_auto_sell(true);
        g_Game->storage().add_to_food(-1400);
        produce::end_week(farm);
        CHECK(g_Game->storage().food() == 0);
        CHECK(farm.m_Finance.total_earned() == 10 + 160);
    }
    SUBCASE("what a marketer sold is not counted as goods too") {
        produce::sold(farm, produce::FOOD, 1200);
        CHECK(farm.goods_worth() == 160 + 240);
    }
}

TEST_CASE("produce: the need of a farm") {
    g_Dice.seed(8);
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    CHECK(building_need(farm).empty());         // nobody works there
    auto farmer = add_worker(farm, JOB_FARMER);
    rested_week({farmer});
    REQUIRE(farm.m_Produce[produce::FOOD] > 0);
    // what the farmer baked counts too
    CHECK(building_need(farm) == (farm.m_CraftKept > 0
            ? std::to_string(farm.m_CraftKept) + (farm.m_CraftKept == 1 ? " thing" : " things") + " unsold last week: the automatic sale is off."
            : "Its produce is unsold: it has no marketer and no automatic sale."));
    farm.set_auto_sell(true);
    CHECK(building_need(farm).empty());
    rested_week({farmer});
    CHECK(farm.m_Produce[produce::FOOD] == 0);
    CHECK(farm.m_Finance.total_earned() > 0);

    // the automatic sale leaves the beasts, so without a marketer and an arena nobody wants them
    farmer->m_DayJob = farmer->m_NightJob = JOB_RANCHER;
    CHECK(building_need(farm) == "Nobody buys its beasts: it has no marketer, and you have no arena.");
    add_worker(farm, JOB_MARKETER);
    CHECK(building_need(farm).empty());
}

TEST_CASE("produce: what the other buildings lack") {
    test_game::sHeadlessGame game;
    auto& casino = add_building(BuildingType::CASINO);
    add_worker(casino, JOB_SINGER);
    CHECK(building_need(casino).find("no dealer") != std::string::npos);
    add_worker(casino, JOB_DEALER);
    CHECK(building_need(casino).empty());

    auto& clinic = add_building(BuildingType::CLINIC);
    add_worker(clinic, JOB_NURSE);
    CHECK(building_need(clinic).find("no doctor") != std::string::npos);
    add_worker(clinic, JOB_DOCTOR);
    CHECK(building_need(clinic).empty());

    auto& theatre = add_building(BuildingType::THEATRE);
    add_worker(theatre, JOB_ACTRESS);
    CHECK(building_need(theatre).find("no play") != std::string::npos);

    auto& school = add_building(BuildingType::SCHOOL);
    add_worker(school, JOB_COURSE_STAGE);
    CHECK(building_need(school) == "It has students but no teacher.");
    CHECK(building_need(*game.brothel).empty());
}

TEST_CASE("produce: the automatic sale and the goods of the week are saved, and only two buildings have it") {
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    farm.set_auto_sell(true);
    produce::store(farm, produce::DRINKS, 300);
    farm.m_CraftCost = 40;
    farm.m_CraftWorth = 90;
    farm.m_CraftKept = 4;
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertFirstChild(el);
    farm.save_xml(*el);
    auto& other = add_building(BuildingType::WORKSHOP);
    other.load_xml(*el);
    CHECK(other.auto_sell());
    CHECK(other.goods_worth() == 90 + 30);
    CHECK(other.m_CraftCost == 40);
    CHECK(other.m_CraftKept == 4);

    CHECK_FALSE(game.brothel->can_auto_sell());
    game.brothel->set_auto_sell(true);
    CHECK_FALSE(game.brothel->auto_sell());
}
