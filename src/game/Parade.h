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
#ifndef WM_PARADE_H
#define WM_PARADE_H

#include <cstdint>
#include <string>
#include <vector>
#include "Districts.h"

class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * The parade of the winner, a link of the arena with the districts (stage 8 of the changes to the arena, December 2026).
 *
 * When a fighter of the player has won the big tournament, the town carries her through the streets. The player chooses the
 * district, once. There
 *  - GUESTS percent more guests come to his brothels for WEEKS weeks, on top of what the district has for him, and each of
 *    them drinks to her for WINE gold before he sees a girl of the house,
 *  - the people see him smile, and fear him FEAR points less (Fear.h), and
 *  - the district thanks him in its own way: the inns and shops of Rose Street and the Market pay GOLD, Upper Town speaks
 *    well of him with the nobility, and men of Lower Town and the Harbour join his gangs.
 *
 * A daughter of the player brings no guests to a brothel. The district thanks him twice for her.
 *
 * It costs nothing, and she fights in the league all the same. Whether she gives an evening, too, is another question
 * (WinnersEvening.h). The state belongs to the league (cLeague::parade).
 */
namespace parade {
    constexpr int WEEKS = 4;
    constexpr int GUESTS = 25;                  ///< percent
    constexpr int WINE = 30;                    ///< gold, from each of these guests
    constexpr int FEAR = 25;
    constexpr int GOLD = 1000;
    constexpr int NOBILITY = 5;
    constexpr int MEN = 6;
    constexpr int FOR_A_DAUGHTER = 2;           ///< the thanks of the district, so many times

    struct sParade {
        std::uint64_t Girl = 0;                 ///< she has won, and the player has not said yet where she goes; 0 for nobody
        int District = -1;                      ///< of the last parade that brings guests
        int Week = -1;                          ///< the first week in which they come
        std::string Name;                       ///< of the winner

        void save(tinyxml2::XMLElement& league) const;
        void load(const tinyxml2::XMLElement& league);
    };

    /// The end of the week, after the league: asks the player where the winner of the tournament goes, if she is his.
    void ask();
    /// The words of the question; empty if nobody waits for an answer.
    std::string text();
    /// What each district gets: "Market: 1000 gold from the inns and shops, fear 40 to 15"
    std::vector<std::string> options();
    /// Returns what happens, for the player.
    std::string answer(int option);

    /// For how many weeks the parade still brings guests to the district; 0 for none.
    int weeks_left(districts::EDistrict district);
    /// How many guests come to this brothel besides these because of it. Books what they drink, and tells it the brothel.
    int more_guests(cBuilding& brothel, int guests, bool night);
}

#endif //WM_PARADE_H
