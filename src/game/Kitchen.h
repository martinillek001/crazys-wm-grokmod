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

#ifndef WM_KITCHEN_H
#define WM_KITCHEN_H

class cBuilding;
class sGirl;

/*!
 * The girls eat (stage 3 of the changes to the buildings, December 2026). At the end of the week each girl in your
 * buildings eats a ration from the player's store, which the farm fills. What the store lacks is bought in the town for
 * a little more than the farm's food sells for, so a farm makes the whole business cheaper.
 *
 * The undead, the ghosts and the machines eat nothing, and a patron feeds his mistress. The dungeon feeds its own.
 *
 * Stage 7 of the arena: the farm can give the fighters hearty food, meat and beans, after everybody else has eaten. It only
 * comes from the store. A fighter who had it is a little stronger and hurt less in the next week, and the big tournament
 * tires her less.
 */
namespace kitchen {
    constexpr int RATION = 80;      ///< units of food a week for a girl
    constexpr int PRICE = 10;       ///< gold a week for a girl whose food is bought

    constexpr int HEARTY = 240;     ///< units of food a week more for a fighter
    constexpr int STRENGTH = 2;     ///< points of her strength in the arena
    constexpr double LESS_HURT = 0.8;       ///< of the wounds and the bruises
    constexpr double LESS_TIRED = 1;        ///< of the strength that a fight of the tournament costs (league::CUP_TIRED)

    bool eats(const sGirl& girl);
    int eaters(const cBuilding& building);
    /// All girls in the buildings who eat, and the food they need for a week: the marketer leaves that in the store,
    /// with the hearty food for the fighters.
    int eaters();
    int need();
    /// Whether a farm of the player feeds the fighters, how many there are, and whether this one had it for this week.
    bool feeds_fighters();
    int fighters();
    bool hearty(const sGirl& girl);
    /// What the market pays for this food.
    int worth(int food);
    /// What food of the farm saves when it feeds the girls, in gold.
    int saves(int food);

    /// The end of the week, after the last shift and before the farm sells the rest of its food.
    void week();
}

#endif //WM_KITCHEN_H
