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

#include "Kitchen.h"
#include <algorithm>
#include <string>
#include <vector>
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "Produce.h"
#include "Stamina.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

namespace kitchen {
namespace {
    /// The fighters of the player's arenas, the strongest first.
    std::vector<sGirl*> all_fighters() {
        std::vector<sGirl*> all;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() != BuildingType::ARENA) continue;
            building->girls().apply([&](sGirl& girl) {
                if (eats(girl) && !girl.m_Gladiator.Retired &&
                    (gladiators::is_fight(stamina::planned(girl, false)) || gladiators::is_fight(stamina::planned(girl, true)))) all.push_back(&girl);
            });
        }
        std::stable_sort(all.begin(), all.end(), [](sGirl* a, sGirl* b) { return gladiators::strength(*a).total() > gladiators::strength(*b).total(); });
        return all;
    }

    /// So much food goes out of the store. The fresh food goes first, so what was in the store before stays there; it counts
    /// as the work of who made it.
    template<class F> void take(int food, F&& from) {
        g_Game->storage().add_to_food(-food);
        for (const auto& building : g_Game->buildings().buildings()) {
            const int from_here = std::min(food, building->m_Produce[produce::FOOD]);
            produce::sold(*building, produce::FOOD, from_here);
            from(*building, from_here);
            food -= from_here;
        }
    }

    /// After everybody else has eaten. Only what is in the store, nobody buys it.
    void feed_fighters() {
        if (!feeds_fighters()) return;
        const auto all = all_fighters();
        const int fed = std::min(static_cast<int>(all.size()), std::max(0, g_Game->storage().food()) / HEARTY);
        for (int i = 0; i < fed; ++i) all[i]->m_Gladiator.FedWeek = static_cast<int>(g_Game->get_weeks_played());
        take(fed * HEARTY, [](cBuilding& building, int food) { building.m_Given.Hearty = food; });
        for (const auto& building : g_Game->buildings().buildings()) {
            if (!building->feeds_fighters()) continue;
            building->m_Given.Fighters = fed;
            const int hungry = static_cast<int>(all.size()) - fed;
            if (all.empty()) continue;
            building->AddMessage((fed == 0 ? std::string("There was no hearty food for the fighters of your arena: ")
                                  : std::to_string(fed) + (fed == 1 ? " fighter" : " fighters") + " of your arena had hearty food, " + std::to_string(fed * HEARTY) + " units of it" + (hungry ? ", but " : ".")) +
                                 (hungry ? "your store did not have enough for " + std::to_string(hungry) + (fed ? " more." : ".") : ""));
            break;
        }
    }
}

bool eats(const sGirl& girl) {
    if (girl.is_dead()) return false;
    if (girl.any_active_trait({traits::INCORPOREAL, traits::SKELETON, traits::ZOMBIE, traits::BATTERY_OPERATED})) {
        return false;
    }
    return girl.m_DayJob != JOB_PATRONMISTRESS && girl.m_NightJob != JOB_PATRONMISTRESS;
}

int eaters(const cBuilding& building) {
    int count = 0;
    building.girls().visit([&](const sGirl& girl) { count += eats(girl); });
    return count;
}

int eaters() {
    int count = 0;
    for (const auto& building : g_Game->buildings().buildings()) count += eaters(*building);
    return count;
}

int need() {
    return eaters() * RATION + (feeds_fighters() ? fighters() * HEARTY : 0);
}

bool feeds_fighters() {
    const auto& all = g_Game->buildings().buildings();
    return std::any_of(all.begin(), all.end(), [](const auto& building) { return building->feeds_fighters(); });
}

int fighters() { return static_cast<int>(all_fighters().size()); }

bool hearty(const sGirl& girl) {
    const int week = girl.m_Gladiator.FedWeek;
    return week >= 0 && week >= static_cast<int>(g_Game->get_weeks_played()) - 1;
}

int worth(int food) { return static_cast<int>(food * produce::price(produce::FOOD)); }

int saves(int food) {
    return food * PRICE / RATION;
}

void week() {
    const int all = eaters();
    if (all == 0) return;
    const int eaten = std::clamp(g_Game->storage().food(), 0, all * RATION);
    cBuilding* farm = nullptr;
    take(eaten, [&](cBuilding& building, int food) {
        if (building.type() == BuildingType::FARM) farm = &building;
        building.m_FoodEaten = food;
    });

    // the rest is bought, and every building pays for its own girls
    int bill = saves(all * RATION - eaten);
    bill -= static_cast<int>(g_Game->household().save_on(bill));
    int left = all;
    for (const auto& building : g_Game->buildings().buildings()) {
        const int here = eaters(*building);
        if (here == 0) continue;
        building->m_FoodCost = bill * here / left;
        bill -= building->m_FoodCost;
        left -= here;
        building->m_Finance.girl_support(building->m_FoodCost);
    }

    if (farm && eaten > 0) {
        farm->AddMessage("Your " + std::to_string(all) + (all == 1 ? " girl" : " girls") + " ate " +
                         std::to_string(eaten) + " food from your store this week" +
                         (eaten < all * RATION ? ", and the rest was bought in the town" : "") + ". That saved you " +
                         std::to_string(saves(eaten)) + " gold.");
    }
    feed_fighters();
}
}
