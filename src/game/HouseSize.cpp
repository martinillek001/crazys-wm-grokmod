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

#include "HouseSize.h"
#include <algorithm>
#include "Factions.h"
#include "IGame.h"
#include "Moneylender.h"
#include "TownEvents.h"

namespace house_size {

long profit_tax(long profit) {
    const auto part = [profit](long from, long to) { return std::max(0L, std::min(profit, to) - from); };
    return part(TAX_FREE_PROFIT, TAX_SECOND_STEP) / 10 + part(TAX_SECOND_STEP, TAX_THIRD_STEP) / 5 +
           std::max(0L, profit - TAX_THIRD_STEP) * 3 / 10;
}

int tax_percent(int city_hall) { return 100 - city_hall / 2; }

long tax_now(long profit_this_week) {
    if (g_Game->town_events().tax_free_weeks() > 0) return 0;
    const long profit = std::min(profit_this_week, g_Game->moneylender().average_profit());
    return profit_tax(profit) * tax_percent(g_Game->factions().standing(factions::EFaction::CITY_HALL)) / 100;
}

long works_price() {
    const long price = profit_tax(g_Game->moneylender().average_profit()) * WORKS_PRICE_WEEKS;
    return (price + 50) / 100 * 100;
}

int leak_percent(int girls, int shifts_with_manager) {
    if (girls <= UNMANAGED_GIRLS) return 0;
    return LEAK_PERCENT_PER_SHIFT * std::max(0, 2 - shifts_with_manager);
}

}
