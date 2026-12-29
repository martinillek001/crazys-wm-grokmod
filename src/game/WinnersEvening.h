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

#ifndef WM_WINNERS_EVENING_H
#define WM_WINNERS_EVENING_H

#include <string>
#include <vector>

class cBuilding;
class sGirl;

/*!
 * The evening of the winner, a link of the arena with the brothels (stage 7 of the changes to the arena, December 2026).
 *
 * When a fighter of the player has won the big tournament, the whole town wants to see her. The player decides once: she
 * gives an evening in one of his brothels, or she rests. For her evening rich guests come to the brothel in the night of
 * the next week. She sits with them and tells of her fights; what the guests pay for is the work of the girls there. She
 * becomes more famous, but does not fight that week, and who wants only to fight does not like it. A daughter of the
 * player never gives such an evening. The event is Resources/Scripts/WinnersEvening.lua.
 */
namespace evening {
    constexpr int GUESTS = 10;                  ///< so many rich guests come,
    constexpr int FAME_PART = 10;               ///< and one more for each 10 points of her fame
    constexpr int SEAT = 100;                   ///< gold, what each pays for a seat at her table
    constexpr int TIREDNESS = 15;
    constexpr int FAME = 3;                     ///< hers
    constexpr int BROTHEL_FAME = 5;
    constexpr int NOBILITY = 1;
    constexpr int HAPPINESS_ONLY_FIGHTS = -20;  ///< she wants only to fight
    constexpr int REST_TIREDNESS = -30;
    constexpr int REST_HAPPINESS = 10;
    constexpr int BROTHELS = 3;                 ///< the player chooses among the largest ones

    /// The end of the week, after the league: asks the player about the winner of the tournament, if she is his.
    void ask();
    /// The words of the question; empty if nobody waits for an answer.
    std::string text();
    /// "An evening in The Golden Rose", ..., "Let her rest".
    std::vector<std::string> options();
    /// Returns what happens, for the player.
    std::string answer(int option);

    /// Whether this is the week of her evening.
    bool tonight(const sGirl& girl);
    int guests_for(const sGirl& girl);
    /// The rich guests who come to this brothel in this shift to see her. Counts them for the card of the building.
    int guests(cBuilding& brothel, bool night);
    /// The end of the week, after the last shift: what the evening did for her and for the brothel.
    void week();
}

#endif //WM_WINNERS_EVENING_H
