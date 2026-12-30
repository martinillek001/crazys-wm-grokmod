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
#ifndef WM_ARENAWATCH_H
#define WM_ARENAWATCH_H

#include <string>
#include <vector>

class cBuilding;
struct sGirl;

/*!
 * What the gangs and the guard of the town do for the arena (the last part of stage 8 of the changes to the arena, December
 * 2026). All of it are standing orders: the player gives them once.
 *
 *  - A gang that escorts the fighters (MISS_ESCORT) looks after the best of them, one for each MEN_FOR_ONE men. Whoever comes
 *    for one of them has to beat her escort, too, the envoys of the rivals do not get near her, and after an evening with her
 *    admirers she is home in time.
 *  - A gang that scouts the league (MISS_SCOUT) watches the next opponents of the best fighters, more of them the cleverer it
 *    is. Who knows her opponent is KNOWN points stronger. The scouts also find out what the stars want, and which free woman
 *    would come to the player.
 *  - The women in the guard of the town are stewards in the week of the big tournament. The guard pays for it and thinks
 *    better of the player, and it has more men left for the town, so fewer thieves come (TournamentWeek.h). A woman who has
 *    ended her career in the arena counts as two.
 */
namespace arena_watch {
    // ----- the gangs
    constexpr int MEN_FOR_ONE = 5;          ///< so many men look after one fighter
    constexpr int CLEVER_FOR_ONE = 40;      ///< a gang watches one opponent, and one more for so much intelligence
    constexpr int KNOWN = 6;                ///< points of strength against an opponent whom the scouts have watched
    constexpr int HOME_IN_TIME = 2;         ///< what an evening with her admirers takes from her with an escort
    constexpr int WOULD_COME = 40;          ///< percent, for the free woman of whom the scouts tell

    /// How many fighters all gangs with this order look after, and those whom they do: the best league first.
    int places(int mission);
    std::vector<sGirl*> escorted();
    std::vector<sGirl*> scouted();
    bool is_escorted(const sGirl& girl);
    bool is_scouted(const sGirl& girl);
    /// The player has an arena, so the two orders mean something.
    bool useful();
    /// For the choice of the orders: whom the gangs look after now.
    std::string notes(int mission);
    /// For the card of the arena: "Your gangs escort 3 of your fighters and watch the next opponents of 2."; or nothing.
    std::string status();

    /// The week of the scouts: they find out all about one of the stars. Returns what they tell.
    std::string scouts_tell();

    // ----- the guard of the town
    constexpr int VETERAN = 2;              ///< a woman who has ended her career in the arena counts as so many
    constexpr int STEWARDS_MOST = 3;        ///< so many count in the week of the tournament
    constexpr int STEWARD_PAY = 150;        ///< gold for each
    constexpr int STEWARD_FAVOUR = 1;       ///< the standing with the guard for each
    constexpr int STEWARD_THIEVES = 10;     ///< percent for each, that no thieves come
    constexpr int THIEVES_LEAST = 5;

    /// The women in the guard of the town, of one building or of all: veterans count as VETERAN.
    int guards(const cBuilding& building);
    int guards();
    int stewards();                         ///< at most STEWARDS_MOST
    /// The week of the tournament is over: the guard pays for the stewards.
    void thank_stewards();
}

#endif //WM_ARENAWATCH_H
