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

#ifndef WM_RIVALGIRLS_H
#define WM_RIVALGIRLS_H

#include <memory>
#include <vector>
#include "Establishment.h"

class sGirl;
class cGirlPool;

/*!
 * Stage 5b: the girls of a rival are real girls, made from the same files as the player's.
 *
 * They live in the rival's pool (`cRival::m_Girls`) and do no jobs: each earns the rival a week what a whore of her
 * performance earns in a brothel of its class, by the curve of the job analysis (`income::multiplier`) and the price
 * the guests of the class pay (`establishment::price_factor`), times WORK_PERCENT. Her room costs the rival what it
 * costs the player (`cGirls::AccommodationCost`), at the accommodation of the class. The rival minds its economy: it
 * buys the girls who leave the slave market at the market price if they pay for themselves soon enough, lets go of a
 * girl who does not earn her room, and takes a better class only if its girls earn more there (see cRivalManager).
 */
namespace rival_girls {
    /// What a whore earns a week at grade C (the `Income Base` of Whore.xml).
    constexpr int WHORE_BASE = 170;
    /// The share of that a rival's girl earns: she tires, falls ill and the customers are not always there.
    constexpr int WORK_PERCENT = 30;
    /// A rival buys a girl only if she pays her price back in this many weeks.
    constexpr int PAYBACK_WEEKS = 26;
    /// A full house buys a girl only if she earns at least this many percent of its weakest slave, whom it sells.
    constexpr int BETTER_PERCENT = 125;
    /// The share of slaves among the girls a rival starts with; the others are free.
    constexpr int SLAVE_PERCENT = 50;
    /// A new girl whose body keeps her below the grade of the house (the caps of her skills) makes way for another one,
    /// up to this many times.
    constexpr int NEW_GIRL_TRIES = 10;

    /// Her performance as a whore, rested and healthy.
    double performance(const sGirl& girl);
    /// Her grade as a whore: 0 below E, 1 E, ... (see `establishment::grade_of`).
    int grade(const sGirl& girl);
    /// The most the guests of a class pay for a girl, as the multiplier M of the curve: a dive pays at most for grade C
    /// (M 1), a townhouse for grade A (M 2), the nobility any price.
    double max_multiplier(establishment::EClass c);
    /// What she earns a rival with a brothel of this class a week.
    int weekly_income(const sGirl& girl, establishment::EClass c);
    /// What all the girls of the pool earn a week.
    int weekly_income(const cGirlPool& girls, establishment::EClass c);
    /// The accommodation of the girls in a house of this class: very poor in a dive, comfortable in a townhouse, nice
    /// in a salon.
    int accommodation(establishment::EClass c);
    /// What her room costs the rival a week, as it costs the player (`cGirls::AccommodationCost`): 10 a level of her
    /// accommodation and 10, a free girl 15 more.
    int upkeep(const sGirl& girl, establishment::EClass c);
    /// What the rooms of all the girls of the pool cost a week.
    int upkeep(const cGirlPool& girls, establishment::EClass c);
    /// What she earns the rival a week above her room.
    int net_income(const sGirl& girl, establishment::EClass c);
    /// What all the girls of the pool earn above their rooms.
    int net_income(const cGirlPool& girls, establishment::EClass c);
    /// The girl who earns the least above her room (nullptr for an empty pool); `slaves_only` for the one the rival
    /// can sell.
    sGirl* weakest(cGirlPool& girls, establishment::EClass c, bool slaves_only = false);
    /// The `count` girls who earn the most, the best first.
    std::vector<const sGirl*> best(const cGirlPool& girls, establishment::EClass c, int count);
    /// A random girl for the house of a rival of this class, as good as the class asks for (grade E in a dive, D in a
    /// townhouse, C in a salon: `takeover::train_for_class`); a slave or free. Without a game, nullptr.
    std::shared_ptr<sGirl> new_girl(establishment::EClass c, bool slave);
    /// Whether a rival buys a girl who earns this much above her room at this price: she pays it back in
    /// PAYBACK_WEEKS.
    bool pays_back(int net_income, int price);
}

#endif //WM_RIVALGIRLS_H
