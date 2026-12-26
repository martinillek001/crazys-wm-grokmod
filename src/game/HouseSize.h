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

#ifndef WM_HOUSE_SIZE_H
#define WM_HOUSE_SIZE_H

class cBuilding;

/*!
 * What it costs to be big. A small house notices nothing of it. A rich one pays the city a tax on its profit, on top
 * of the usual taxes, and a building with many girls and nobody to run it loses gold. The rivals steal more from a rich
 * house, too (law::theft_cap), and the city hall comes with an offer (ETownEvent::WORKS).
 */
namespace house_size {
    /// The profit tax of a week, by the average weekly profit: nothing on the first 3 000 gold, 10% of what is above,
    /// 20% above 10 000 and 30% above 30 000.
    constexpr long TAX_FREE_PROFIT = 3000;
    constexpr long TAX_SECOND_STEP = 10000;
    constexpr long TAX_THIRD_STEP = 30000;
    long profit_tax(long profit);
    /// What the city hall takes of it, in percent, by its standing: 100 - standing / 2.
    int tax_percent(int city_hall);
    /// The profit tax of this week: of the average profit of the last weeks, but never of more than this week's. Nothing
    /// while the player's public works count for it.
    long tax_now(long profit_this_week);

    /// The city hall asks a house with at least this weekly profit to pay for a public building. That costs as much as
    /// `WORKS_PRICE_WEEKS` weeks of the profit tax and frees the player from it for `WORKS_FREE_WEEKS`.
    constexpr long WORKS_MIN_PROFIT = 8000;
    constexpr int WORKS_PRICE_WEEKS = 10;
    constexpr int WORKS_FREE_WEEKS = 13;
    long works_price();

    /// A building with more girls than this needs a manager (a matron, a chairman, ...): for each shift without one,
    /// this many percent of its income disappear.
    constexpr int UNMANAGED_GIRLS = 10;
    constexpr int LEAK_PERCENT_PER_SHIFT = 5;
    int leak_percent(int girls, int shifts_with_manager);
}

#endif //WM_HOUSE_SIZE_H
