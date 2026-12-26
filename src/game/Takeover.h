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

#ifndef WM_TAKEOVER_H
#define WM_TAKEOVER_H

#include <string>

class cRival;
class cBuilding;
struct sGang;
class sGirl;

/*!
 * Stage 3a: taking over the brothel of a rival, the only way to get more brothels.
 *
 * Two ways, with the same result (the brothel is the player's, on the rival's lot, with its class and equipment, and
 * the rival leaves the city):
 *  - by force: once the rival has no gangs left in the streets, a gang on sabotage storms the house and beats its
 *    guard. The gang takes a quarter of the rival's gold, and the guard notices (suspicion). Stage 5b: the gang takes
 *    the rival's slaves to the player's dungeon as loot; its free girls scatter. Stage 6c: at war, the rival keeps its
 *    last gangs at home (the garrison), and the storm must beat them and the guard together.
 *  - by buying it: a rival in trouble (less gold than a month of its upkeep) sells it for half its value. Stage 5b:
 *    its slaves belong to the house and stay, and so do the free girls who are content there; they work for the player.
 *    The study of 25 December (decision 6): the girls who stay are part of what he buys, at half their market price.
 */
namespace takeover {
    /// the suspicion of storming a house in the middle of the city
    constexpr int STORM_SUSPICION = 15;
    /// the share of the rival's gold that the gang carries away
    constexpr int STORM_LOOT_PERCENT = 25;
    /// stage 5b: a free girl of the house stays with the buyer if her happiness is at least this
    constexpr int STAY_HAPPINESS = 50;
    /// The study of 25 December (decision 6): what the rival asks for a girl who stays, in % of her market price.
    /// Before, the girls came with the house for nothing, which made a house the cheapest way to its best girls.
    constexpr int GIRLS_PRICE_PERCENT = 50;
    /// Stage 6c: at war, a rival keeps this many of its gangs at home. They go on no mission, and they defend the house
    /// together with its guard, so that a storm must beat them all in one fight. Measured with the war budget of cRival
    /// (16 runs): with 3 the weakest rival falls in week 37 and the salon in week 51 (the study wants 30 to 40 and 50 to
    /// 65); with 2 the weakest fell in week 26.
    constexpr int GARRISON = 3;

    /// Stage 6c: the gangs that defend the rival's house now: at war up to its garrison, in peace none.
    int garrison(const cRival& rival);
    /// Stage 6c: the rival's gangs out in the streets: they go on its missions and meet the player's men there.
    int field_gangs(const cRival& rival);

    /// What the brothel of a rival is worth: its rooms at the price of a room, the licences of its class and the
    /// equipment they need.
    long brothel_value(const cRival& rival);
    /// What a rival in trouble asks for the house itself: half its value.
    long house_price(const cRival& rival);
    /// What it asks for the girls who stay with the house (`stays`): GIRLS_PRICE_PERCENT of their market price.
    long girls_price(const cRival& rival);
    /// What a rival in trouble sells the brothel for: the house and the girls who stay. It changes with its girls.
    long buyout_price(const cRival& rival);
    /// How the price comes about: "21000 for the house and 12250 for its 29 girls who stay, half their market price".
    std::string price_parts(const cRival& rival);
    /// Stage 5b: whether a girl of the rival stays with the house when the player buys it: a slave belongs to the
    /// house, a free girl stays if she is content there (happiness STAY_HAPPINESS or more).
    bool stays(const sGirl& girl);
    /// How many of the rival's girls stay when the player buys the brothel.
    int girls_bought(const cRival& rival);
    /// Why the player cannot buy the rival's brothel now; empty if the player can.
    std::string why_not_buy(const cRival& rival);

    /// The player's gang beat the guard of the rival's house: the brothel is the player's and the rival is gone.
    /// Writes what happened for the gang's report.
    cBuilding& take_by_force(cRival& rival, sGang& gang, std::string& report);
    /// Buys the brothel of a rival in trouble (`why_not_buy` must be empty) and tells the player.
    cBuilding& buy(cRival& rival);

    /// A girl of the rival's brothel that stays: as good as its class asks for (grade E in a dive, D in a townhouse,
    /// C in a salon).
    void train_for_class(sGirl& girl, int min_grade);
}

#endif //WM_TAKEOVER_H
