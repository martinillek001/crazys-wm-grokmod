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

#pragma once

#ifndef CRAZYS_WM_MOD_AUTOREST_H
#define CRAZYS_WM_MOD_AUTOREST_H

#include <functional>
#include "Constants.h"

class sGirl;

/// "Auto Rest Girls": a per-building switch. When it is on, a girl whose tiredness reaches
/// `START_TIREDNESS` is put on free time (JOB_RESTING) for the day and the night shift. Her original
/// jobs are remembered in the girl (`sGirl::m_AutoRestDayJob` / `m_AutoRestNightJob`) and given back
/// once her tiredness has dropped to `END_TIREDNESS`.
///
/// Rules:
///  * The check runs at the start of every shift, before the jobs of that shift are set up, and again at the
///    end of every shift and of the week, so the jobs shown between turns match the tiredness shown.
///  * The thresholds can be set per building (`START_TIREDNESS` / `END_TIREDNESS` are the defaults).
///  * A shift whose job is already free time is left alone, and so are shifts with a job for which
///    `may_interrupt` returns false (treatments such as surgery or therapy, which would lose progress).
///  * If the player gives a resting girl another job for a shift, that is the player's decision: the
///    remembered job of that shift is dropped, and that shift is no longer touched. The other shift
///    still gets its job back when she has rested.
///  * Turning the switch off gives the remembered jobs back at the start of the next shift.
namespace auto_rest {
    constexpr int START_TIREDNESS = 75;     //!< default: tiredness at which she gets free time
    constexpr int END_TIREDNESS = 50;       //!< default: tiredness at which she goes back to work
    constexpr int THRESHOLD_STEP = 5;       //!< step of the sliders, and smallest gap between the two thresholds
    constexpr int MIN_START_TIREDNESS = THRESHOLD_STEP;
    constexpr int MAX_START_TIREDNESS = 100;

    /// Brings the thresholds into their valid ranges: start in [MIN_START_TIREDNESS, MAX_START_TIREDNESS],
    /// end in [0, start - THRESHOLD_STEP]. If `keep_end` is true and they collide, start is moved instead of end.
    void normalize_thresholds(int& start, int& end, bool keep_end = false);

    enum class EResult {
        NONE,           //!< nothing changed
        SENT_TO_REST,   //!< she was put on free time
        BACK_TO_WORK,   //!< her remembered jobs were given back
        CANCELLED       //!< the player changed all of her rest shifts by hand, so auto rest ended
    };

    /// Returns true if the girl is resting because of auto rest (for at least one shift).
    bool is_resting(const sGirl& girl);

    /// The remembered job for the given shift, or JOB_UNSET if that shift is not auto resting.
    JOBS original_job(const sGirl& girl, bool night_shift);

    /// Forgets the remembered jobs without changing the current jobs.
    void clear(sGirl& girl);

    /// Applies the auto rest rules to one girl. `enabled` is the building switch. `may_interrupt`
    /// tells whether a job may be replaced by free time; if empty, every job may. She is sent to rest at
    /// tiredness >= `start` and goes back at tiredness <= `end`.
    EResult update_girl(sGirl& girl, bool enabled, const std::function<bool(JOBS)>& may_interrupt = {},
                        int start = START_TIREDNESS, int end = END_TIREDNESS);

    /// The default `may_interrupt` used by buildings: every job except treatments.
    bool may_interrupt_job(JOBS job);
}

#endif //CRAZYS_WM_MOD_AUTOREST_H
