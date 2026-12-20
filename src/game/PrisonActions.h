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

#ifndef WM_PRISONACTIONS_H
#define WM_PRISONACTIONS_H

class sGirl;
class cBuilding;

/// Game logic of the town prison: buying a prisoner free and prisoners who are let go.
/// This used to live in cScreenPrison; it does not depend on the user interface, so it can be unit tested.
/// All messages for the player are shown with `g_Game->push_message`.
namespace prison {
    /// What it costs to buy this prisoner free.
    int release_cost(sGirl& girl);

    /// Buys this prisoner free, if the player can afford it, and pays her release once. She goes to `destination`, or to
    /// the dungeon if `destination` has no free room. Returns false, and changes nothing, if the player cannot pay.
    bool buy_release(sGirl& girl, cBuilding& destination);

    /// Each week, with a chance of 10%, the town lets the first prisoner go. The player is told, because the girl
    /// disappears from the prison screen.
    void weekly_release();
}

#endif //WM_PRISONACTIONS_H
