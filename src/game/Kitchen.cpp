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
#include "Household.h"
#include "IGame.h"
#include "Produce.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

namespace kitchen {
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
    return eaters() * RATION;
}

int saves(int food) {
    return food * PRICE / RATION;
}

void week() {
    const int all = eaters();
    if (all == 0) return;
    const int eaten = std::clamp(g_Game->storage().food(), 0, all * RATION);
    g_Game->storage().add_to_food(-eaten);

    // the fresh food goes first, so what was in the store before stays there; it counts as the work of who made it
    int fresh = eaten;
    cBuilding* farm = nullptr;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() == BuildingType::FARM) farm = building.get();
        const int from_here = std::min(fresh, building->m_Produce[produce::FOOD]);
        produce::sold(*building, produce::FOOD, from_here);
        building->m_FoodEaten = from_here;
        fresh -= from_here;
    }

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
}
}
