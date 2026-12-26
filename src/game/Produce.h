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

#ifndef WM_PRODUCE_H
#define WM_PRODUCE_H

#include <string>

class cBuilding;

/*!
 * What the workshop and the farm make for the player's store. The accounts of a building hold gold only, so a farm that
 * filled the store looked like a loss. Its goods are counted at what they sell for, and the materials, which are paid
 * from the player's purse, are counted as a cost.
 */
namespace produce {
    /// What goes into the storage of the player; the things a craftswoman makes are items and go to his items.
    enum EProduce { FOOD, DRINKS, TOYS, ALCHEMY, BEASTS, NUM_PRODUCE };

    /// What a piece sells for without a marketer. She sells for half to twice of it, by her performance.
    double price(EProduce what);
    /// The gold for `amount` pieces.
    int worth(EProduce what, int amount);
    /// e.g. "120 food"
    std::string text(EProduce what, int amount);
    /// Whether the automatic sale sells it. The beasts stay: the arena and the brothels need them.
    bool sold_automatically(EProduce what);

    /// Puts what a girl of this building made into the player's storage and notes it for the building's accounts.
    void store(cBuilding& building, EProduce what, int amount);
    /// A marketer sold this much from the storage: what this building made this week is not in the store any more.
    void sold(cBuilding& building, EProduce what, int amount);
    /// The end of the week, before the accounts are closed: the automatic sale of what is left of the week's produce.
    void end_week(cBuilding& building);
}

/// What a building lacks to earn with its girls, in one sentence; empty if nothing. By what happened last week.
std::string building_need(const cBuilding& building);

#endif //WM_PRODUCE_H
