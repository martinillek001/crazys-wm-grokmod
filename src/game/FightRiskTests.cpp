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


// Stage B6 of the proposal of 26 December: the city guard ends with a wound, the arena shows its risk before.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <memory>
#include "FightRisk.h"
#include "cGirlGangFight.h"
#include "cGold.h"
#include "cInventory.h"
#include "cNameList.h"
#include "Inventory.h"
#include "cRng.h"
#include "IGame.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "combat/combat.h"
#include "combat/combatant.h"
#include "jobs/cJobManager.h"

extern cRng g_Dice;

namespace {
    std::shared_ptr<sGirl> fighter(int level, int health) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HAPPINESS, STAT_OBEDIENCE, STAT_SPIRIT, STAT_CONFIDENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HEALTH, health);
        return girl;
    }
}

TEST_CASE("Arena: the risk of death grows as her health falls") {
    g_Dice.seed(11);        // the girls she fights are random
    test_game::sHeadlessGame game;
    for (JOBS job : {JOB_FIGHTARENAGIRLS, JOB_FIGHTBEASTS}) {
        CAPTURE(job);
        CHECK(fight_risk::deadly(job));
        const auto fresh = fight_risk::estimate(*fighter(80, 100), job);
        const auto hurt = fight_risk::estimate(*fighter(80, 15), job);
        CHECK(fresh.Dies < fight_risk::WARN_FROM);
        CHECK(hurt.Dies >= fight_risk::WARN_FROM);
        CHECK(fresh.Wins > hurt.Wins);
    }
    CHECK_FALSE(fight_risk::deadly(JOB_CITYGUARD));
    CHECK_FALSE(fight_risk::deadly(JOB_FIGHTTRAIN));
    CHECK(fight_risk::percent_text(0) == "under 1 %");
    CHECK(fight_risk::percent_text(7.4) == "about 7 %");
}

TEST_CASE("Arena: the estimate changes neither the girl nor the dice") {
    test_game::sHeadlessGame game;
    auto girl = fighter(40, 50);
    auto* salve = g_Game->inventory_manager().GetItem("Healing Salve (S)");
    if (salve) girl->add_item(salve, 3);
    const int health = girl->health(), mana = girl->mana(), tiredness = girl->tiredness();
    g_Dice.seed(77);
    const int expected = g_Dice.random(1000000);
    g_Dice.seed(77);
    const auto first = fight_risk::estimate(*girl, JOB_FIGHTBEASTS);
    CHECK(g_Dice.random(1000000) == expected);
    CHECK(fight_risk::estimate(*girl, JOB_FIGHTBEASTS).Dies == first.Dies);
    CHECK(girl->health() == health);
    CHECK(girl->mana() == mana);
    CHECK(girl->tiredness() == tiredness);
    if (salve) CHECK(girl->inventory().get_num_items(salve) == 3);
}

TEST_CASE("Arena: the estimate agrees with real fights") {
    test_game::sHeadlessGame game;
    const auto risk = fight_risk::estimate(*fighter(30, 20), JOB_FIGHTBEASTS);
    int died = 0;
    constexpr int FIGHTS = 1000;
    for (int i = 0; i < FIGHTS; ++i) {
        auto girl = fighter(30, 20);
        Combat combat(ECombatObjective::KILL, ECombatObjective::KILL);
        combat.add_combatant(ECombatSide::ATTACKER, *girl);
        combat.add_combatant(ECombatSide::DEFENDER, fight_risk::random_beast());
        combat.run(fight_risk::BEAST_FIGHT_ROUNDS);
        died += girl->is_dead();
    }
    CHECK(100.0 * died / FIGHTS == doctest::Approx(risk.Dies).epsilon(0.3));
}

TEST_CASE("City guard: a lost fight ends with a wound, and she goes home until she heals") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(50000);
    auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::ARENA});

    auto dead = fighter(20, 0);
    CHECK(first_aid(*dead));
    CHECK(dead->health() == WOUNDED_HEALTH);
    auto healthy = fighter(20, 50);
    CHECK_FALSE(first_aid(*healthy));
    CHECK(healthy->health() == 50);

    // weak and hurt girls, who would often die in a fight
    std::vector<std::shared_ptr<sGirl>> guards;
    for (int i = 0; i < 15; ++i) {
        guards.push_back(fighter(10, 35));
        arena.add_girl(guards.back());
    }
    int wounded = 0;
    for (int week = 0; week < 12; ++week) {
        for (auto& girl : guards) {
            girl->set_stat(STAT_HEALTH, 35);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_HAPPINESS, 100);
            girl->m_DayJob = girl->m_NightJob = JOB_CITYGUARD;
        }
        g_Game->NextWeek();
        for (auto& girl : guards) {
            REQUIRE_FALSE(girl->is_dead());
            for (int i = 0; i < girl->GetEvents().GetNumEvents(); ++i) {
                if (girl->GetEvents().GetMessage(i).GetMessage().find("badly wounded") != std::string::npos) ++wounded;
            }
        }
    }
    CHECK(wounded > 0);
}
