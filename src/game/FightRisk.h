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


#ifndef WM_FIGHTRISK_H
#define WM_FIGHTRISK_H

#include <memory>
#include <string>
#include "Constants.h"

struct Combatant;
struct sGirl;

/*!
 * \brief What a girl risks in a fight of the arena, shown before the player sends her there.
 * \details The fight is rehearsed many times with her health, tiredness, skills and best weapon of today, against the
 * opponents that the arena has. The rehearsal uses dice of its own and changes neither her nor the game.
 */
namespace fight_risk {
    /// How many fights one estimate rehearses: a tenth of a second.
    constexpr int FIGHTS = 400;
    /// From these risks of dying, in fights of 100, the number is shown as a warning, and as a danger.
    constexpr double WARN_FROM = 1.0;
    constexpr double DANGER_FROM = 5.0;

    struct sRisk {
        double Wins = 0;    ///< of 100 fights
        double Dies = 0;    ///< of 100 fights
    };

    /// Whether girls die in the fights of this job.
    bool deadly(JOBS job);

    /// The risk in the next fight, for a job that is deadly(). The same girl in the same state has the same numbers.
    sRisk estimate(sGirl& girl, JOBS job);

    /// A beast of the arena and how long the girls fight it.
    std::unique_ptr<Combatant> random_beast();
    constexpr int BEAST_FIGHT_ROUNDS = 15;

    /// "under 1 %" or "about 7 %".
    std::string percent_text(double percent);
}

#endif  // WM_FIGHTRISK_H
