/*
 * Copyright 2026, The Pink Petal Development Team.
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

#ifndef WM_OBEDIENCE_H
#define WM_OBEDIENCE_H

#include <string>
#include <utility>
#include <vector>

namespace tinyxml2 {
    class XMLElement;
}

class sGirl;
class cRng;

/*!
 * \brief Week-to-week bookkeeping for the obedience system.
 * \details Obedience mostly changes once per week, in `obedience::update_weekly`. This struct remembers what the girl
 * did during the last weeks (worked shifts, refused shifts, whether the player already praised her, ...), and
 * collects the reasons for the obedience changes of the current week, so that they can be shown in one summary line.
 */
struct sObedienceTracker {
    int RefusedThisWeek    = 0;     ///< shifts refused in the week that is currently processed
    int RefusedLastWeek    = 0;     ///< shifts refused in the last finished week
    int RefusedTwoWeeksAgo = 0;     ///< shifts refused in the week before that
    int WorkedThisWeek     = 0;     ///< shifts actually worked (accepted) in the current week
    int WorkedLastWeek     = 0;
    int AssignedThisWeek   = 0;     ///< shifts with a real job (worked or refused) in the current week
    int AssignedLastWeek   = 0;

    bool Praised  = false;          ///< player praised her this week
    bool Rewarded = false;          ///< player gave her a gift this week that counted as a reward
    bool Talked   = false;          ///< player talked to her in the dungeon this week
    int MatronChance = 0;           ///< best chance (percent) of a lasting +1 from a matron on her shifts this week

    /// Obedience changes of the current week, with their reason. Not saved.
    std::vector<std::pair<std::string, int>> Log;

    /// Number of refused shifts in the last two weeks (plus the current one, while it is processed).
    int recent_refusals() const { return RefusedThisWeek + RefusedLastWeek + RefusedTwoWeeksAgo; }
    /// Forget the refusals, e.g. because the player already reacted to them.
    void clear_refusals() { RefusedThisWeek = RefusedLastWeek = RefusedTwoWeeksAgo = 0; }
    /// She had a job in the last week and did not refuse a single shift.
    bool worked_all_shifts_last_week() const { return AssignedLastWeek > 0 && WorkedLastWeek == AssignedLastWeek; }

    void save(tinyxml2::XMLElement& parent) const;
    void load(const tinyxml2::XMLElement& parent);
};

namespace obedience {
    // Work habit: obedience gained per week in which she worked at least one shift.
    constexpr int HABIT_FULL_BELOW  = 25;   ///< below this: +2
    constexpr int HABIT_ONE_BELOW   = 50;   ///< below this: +1
    constexpr int HABIT_HALF_BELOW  = 75;   ///< below this: +1 with 50% chance
    constexpr int HABIT_FIFTH_BELOW = 90;   ///< below this: +1 with 20% chance; from here on only relationships help

    /// The obedience a girl with the given obedience gains in a week in which she worked.
    int work_habit_gain(int obedience, cRng& rng);

    /// Changes the obedience of `girl` by `amount` and remembers `reason` for the weekly summary.
    void change(sGirl& girl, int amount, const std::string& reason);

    /// Records the outcome of a shift. `counts_as_work` is false for free time, treatments, ...
    void record_shift(sGirl& girl, bool refused, bool counts_as_work);

    /// The weekly obedience update for girls in buildings: applies the work habit, writes the summary
    /// message and starts a new week.
    void update_weekly(sGirl& girl, cRng& rng);

    /// Starts a new week for the tracker without any obedience changes, e.g. for girls in the dungeon.
    void start_new_week(sGirl& girl);

    /// Text of the weekly summary, e.g. "Obedience +2 (work habit +2)". Empty if nothing changed.
    std::string summary(const sObedienceTracker& tracker);
}

#endif //WM_OBEDIENCE_H
