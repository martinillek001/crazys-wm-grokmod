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
#ifndef WM_TOURNAMENTWEEK_H
#define WM_TOURNAMENTWEEK_H

#include <string>
#include <vector>

/*!
 * The week of the big tournament in the town (stage 8 of the changes to the arena, December 2026): the guard of the town
 * watches the arena, and everything else is watched less.
 *
 *  - The target of a planned heist has a gang of guards less (Heist.h).
 *  - Thieves may come to the player. A gang on guard meets them first, then his bodyguard stands in their way. Otherwise they
 *    take gold as the men of a rival do, or a trophy of the arena if there is one in his house (not the cup that was won only
 *    now). The guard of the town looks after a man whom it likes, so they come less often to him.
 *  - A stolen trophy can be bought back, or a gang fetches it. The player is asked once, at the end of the week.
 *
 * So the gangs can strike or stay at home. A gang that is always on guard protects the player without a click.
 */
namespace tournament {
    constexpr int GUARDS_LESS = 1;

    constexpr int THIEVES = 60;             ///< percent, that they come to the player
    constexpr int THIEVES_LIKED = 30;       ///< if the guard likes him
    constexpr int THIEVES_SKILL = 0;        ///< see cGangManager::GetTempGang
    constexpr int WORTH_FROM = 500;         ///< less gold in the chest is not worth their trouble
    constexpr int TROPHY = 50;              ///< percent, that they take a trophy and not the gold
    constexpr int GUARD_THANKS = 2;         ///< the standing with the guard for thieves who were beaten
    constexpr int RANSOM = 1500;            ///< for a trophy
    constexpr int FEAR = 2;                 ///< around his house, if his men fetch it

    /// The week that ends now was the one of the tournament: true from cLeague::week_end() on.
    bool just_held();
    /// The weeks until it, 0 in the week itself.
    int weeks_until();
    std::string when_text(int weeks);       ///< "this week", "next week", "in 5 weeks"

    /// The end of the week, after the league and before the gangs: tells the player about the coming tournament, or the
    /// thieves come.
    void week();

    /// The question about the stolen trophy, for StolenTrophy.lua. Empty if there is none.
    std::string text();
    /// He can buy it back if he has the gold, and send a gang if he has one.
    std::vector<std::string> options();
    /// The answer chosen. Returns what happens.
    std::string answer(int option);
}

#endif //WM_TOURNAMENTWEEK_H
