/*
 * Copyright 2009-2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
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

#ifndef WM_DUNGEONACTIONS_H
#define WM_DUNGEONACTIONS_H

#include <vector>

class sGirl;
class cDungeon;
class cBuilding;
struct sDungeonCust;

/// Game logic of the dungeon screen: what the player can do with the girls and customers in the dungeon.
/// This used to live in cScreenDungeon; it does not depend on the user interface, so it can be unit tested.
/// All messages for the player are shown with `g_Game->push_message`.
namespace dungeon {
    /// The prisoners the player selected. The girls and customers are referenced directly instead of by their position
    /// in the dungeon, so that removing one of them from the dungeon does not change which ones the others are.
    struct sSelection {
        std::vector<sGirl*> Girls;
        std::vector<sDungeonCust*> Customers;

        bool empty() const { return Girls.empty() && Customers.empty(); }
    };

    /*!
     * Turns rows of the dungeon list into prisoners. The list shows all girls first and then all customers, so rows
     * `0 .. GetNumGirls() - 1` are girls and the following rows are customers. Invalid rows are ignored. The result
     * is in ascending order of the rows, independent of the order of `rows`.
     */
    sSelection select(cDungeon& dungeon, const std::vector<int>& rows);

    /// Whether at least one of the selected prisoners can be tortured now: they have not been tortured this week yet,
    /// or cheats are enabled.
    bool can_torture(const sSelection& selection);

    /*!
     * Brands the selected girls as slaves and sells the selected customers into slavery. Girls that already are
     * slaves or that are dead are skipped. Girls may fight back; if one escapes, she runs away.
     * Customers are sold for 63-262 gold each and removed from the dungeon.
     */
    void enslave(cDungeon& dungeon, const sSelection& selection);

    /// Sells the selected living slave girls and gives them back to the girl pool. Free girls and customers are skipped.
    /// Returns the total amount of gold.
    int sell_slaves(cDungeon& dungeon, const sSelection& selection);

    /// Starts or stops feeding the selected prisoners.
    void set_feeding(cDungeon& dungeon, const sSelection& selection, bool feed);

    /// Tortures the selected prisoners. Everyone can only be tortured once per week, unless cheats are enabled.
    void torture(cDungeon& dungeon, const sSelection& selection);

    /// Tortures one customer: costs them 6 health and may kill them. Returns false (and tells the player) if the
    /// customer was already tortured this week.
    bool torture_customer(sDungeonCust& customer);

    /*!
     * Releases the selected prisoners. Customers are let go, which lowers the player's suspicion and evil.
     * Girls are moved to `target` as long as it has free rooms; if it runs out of room, the player is told and the
     * remaining girls stay in the dungeon. Returns the number of girls that were released.
     */
    int release(cDungeon& dungeon, const sSelection& selection, cBuilding& target);

    /// Whether the guard takes this customer: he beat the girls, did not pay or spied, and was not tortured here.
    bool guard_takes(const sDungeonCust& customer);
    /// Hands the selected customers whom the guard takes over to it: a reward for each, and the guard thinks better of
    /// the player (prison::THANKS, at most THANKS_MAX a week). Neither evil nor suspicion. Returns how many went.
    int hand_over(cDungeon& dungeon, const sSelection& selection);
}

#endif //WM_DUNGEONACTIONS_H
