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

#ifndef WM_ADMIRERS_H
#define WM_ADMIRERS_H

#include <string>
#include <vector>
#include "Gladiators.h"

class cBuilding;
struct sGirl;
namespace arena { struct sBusiness; }

/*!
 * The admirers of the best fighters, a link of the arena with the other buildings (stage 7 of the changes to the arena,
 * December 2026).
 *
 * A fighter of the silver or the gold league has admirers in the town. If the player wants it, she meets them after her
 * fight, and they go on to one of his places. Who likes her, and so where they go, depends on her style (ArenaBusiness.h):
 *  - the rich like swordswomen and illusionists: they are guests of his largest brothel in the night of the next week. They
 *    have only seen her fight; what they pay for there is the wine and the work of the girls of the house. The admirers of a daughter of
 *    the player never go to a brothel: they speak well of her family, and the nobility likes that;
 *  - the middle class likes ironclads, netfighters, ice and ward mages: they play in his casino in the night of the next week;
 *  - the poor like berserkers and fire mages: some join his gangs, and nobody has seen anything when the guard asks.
 *
 * The evening costs her TIRED points of strength in the next fight. So the player decides once for each arena whether
 * nobody goes, all go, or all but the strongest one. The arena does the rest: who is wounded, wants only to fight, has not
 * fought, is invited to the tournament of the next week or could bring him nothing stays at home.
 */
namespace admirers {
    enum EWho : int { NOBODY, ALL_BUT_BEST, ALL, NUM_WHO };
    constexpr int GOLD = 8, SILVER = 4;         ///< her admirers in a week, by her league,
    constexpr int FAME_PART = 25;               ///< and one more for each 25 points of her fame
    constexpr int TIRED = 4;                    ///< points of her strength in the next fight
    // for how many admirers there is
    constexpr int RICH_PART = 2;                ///< a rich guest,
    constexpr int MIDDLE_PART = 1;              ///< a player in the casino,
    constexpr int POOR_PART = 3;                ///< a man for the gangs
    constexpr int NOBLE_PART = 2;               ///< a tenth of a point with the nobility, for a daughter of the player
    constexpr int CALM = 1;                     ///< points of suspicion that a fighter whom the poor like takes away
    constexpr int RICH_SPENDS = 30;             ///< gold for wine and good company, before a rich guest sees a girl of the house
    constexpr int MIDDLE_SPENDS = 25;           ///< gold that a player leaves at the tables and at the bar

    enum EPlace { NOWHERE, BROTHEL, CASINO, GANGS, FAMILY };
    /// Who admires her: 8 in the gold league, and more for her fame. 0 below the silver league.
    int count(const sGirl& girl);
    /// Where they can go today, and what comes of it: guests, players, men or tenths of a point.
    EPlace place(const sGirl& girl);
    int brings(const sGirl& girl);
    /// "5 rich guests for The Golden Rose"; empty if she has none or they have nowhere to go.
    std::string text(const sGirl& girl);
    /// Why she would not meet them at the end of this week, though the player wants it; empty if she would.
    std::string why_not(const sGirl& girl);

    /// The end of the week, after the league: the fighters of all arenas meet their admirers.
    void week();
    /// Whether she has met them, so that she is weaker in this week's fight.
    bool tired(const sGirl& girl);
    /// What it takes from her: TIRED, or less if a gang of the player has escorted her (ArenaWatch.h).
    int tired_points(const sGirl& girl);
    /// Those who come to this brothel or casino in this shift. Counts them for the card of the building.
    int guests(cBuilding& building, bool night);

    // ----- the texts of the setup of the arena
    const char* name(EWho who);                 ///< "all but the strongest"
    std::string question(const cBuilding& arena);
}

#endif //WM_ADMIRERS_H
