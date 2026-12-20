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

#ifndef WM_LAW_H
#define WM_LAW_H

#include <string>
#include <utility>
#include <vector>

/*!
 * Stage 2c: the law. Suspicion is the guard's short-term attention (0 to 100): it rises with crimes, falls by a tenth
 * each week and starts raids above `RAID_THRESHOLD`. The long-term relation with the guard comes with the factions.
 */
namespace law {
    /// no raids at or below this suspicion
    constexpr int RAID_THRESHOLD = 20;
    /// the weekly report warns from this suspicion on
    constexpr int WARNING_LEVEL = 30;
    /// above this suspicion, a raid also arrests a gang on a criminal mission
    constexpr int GANG_ARREST_LEVEL = 60;
    /// a raid lowers the suspicion by this much, so that raids do not come every week
    constexpr int RAID_RELIEF = 15;
    /// the weekly suspicion of a racket: one point for every this many extorted businesses
    constexpr int BUSINESSES_PER_POINT = 25;

    /// How much the suspicion falls this week: a tenth of it, at least 2 (but never below 0).
    int weekly_decay(int suspicion);

    /// The bribe's effect on the raid chance, in percent of the chance without bribes: 100 * 100 / (100 + bribe).
    /// A bribe of 100 gold a week halves the raids, 300 leave a quarter of them.
    int bribe_factor(int bribe);

    /*!
     * The chance of a raid this week, in percent: (suspicion - 20) scaled by the bribe, plus a quarter of the
     * influence of a rival who wants to stitch you up. No raid at or below `RAID_THRESHOLD`.
     */
    int raid_chance(int suspicion, int bribe, int rival_influence);

    /// The weekly suspicion of the extorted businesses.
    int racket_suspicion(int businesses);

    /// Text for the weekly report and the office: suspicion, raid chance and how bribes help. Empty below the warning.
    std::string warning_text(int suspicion, int bribe, int rival_influence);

    /// Explains the suspicion for the office: the raid chance, what raised the suspicion lately and what bribes do.
    std::string explain(int suspicion, int bribe, int rival_influence,
                        const std::vector<std::pair<std::string, int>>& sources);
}

#endif //WM_LAW_H
