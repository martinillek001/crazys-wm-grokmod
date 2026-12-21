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

#include "AutoRest.h"
#include <algorithm>
#include "character/sGirl.h"
#include "IGame.h"
#include "jobs/cJobManager.h"
#include "jobs/cGenericJob.h"

namespace {
    JOBS& stored_job(sGirl& girl, bool night_shift) {
        return night_shift ? girl.m_AutoRestNightJob : girl.m_AutoRestDayJob;
    }

    /// Gives back the remembered job of each shift that is still on free time.
    void restore(sGirl& girl) {
        for (bool night : {false, true}) {
            JOBS& stored = stored_job(girl, night);
            if (stored != JOB_UNSET && girl.get_job(night) == JOB_RESTING) {
                girl.set_job(stored, night);
            }
            stored = JOB_UNSET;
        }
    }
}

bool auto_rest::is_resting(const sGirl& girl) {
    return girl.m_AutoRestDayJob != JOB_UNSET || girl.m_AutoRestNightJob != JOB_UNSET;
}

JOBS auto_rest::original_job(const sGirl& girl, bool night_shift) {
    return night_shift ? girl.m_AutoRestNightJob : girl.m_AutoRestDayJob;
}

void auto_rest::clear(sGirl& girl) {
    girl.m_AutoRestDayJob = girl.m_AutoRestNightJob = JOB_UNSET;
}

void auto_rest::normalize_thresholds(int& start, int& end, bool keep_end) {
    start = std::clamp(start, MIN_START_TIREDNESS, MAX_START_TIREDNESS);
    end = std::clamp(end, 0, MAX_START_TIREDNESS - THRESHOLD_STEP);
    if (end > start - THRESHOLD_STEP) {
        if (keep_end) start = end + THRESHOLD_STEP;
        else          end = start - THRESHOLD_STEP;
    }
}

auto_rest::EResult auto_rest::update_girl(sGirl& girl, bool enabled, const std::function<bool(JOBS)>& may_interrupt,
                                          int start, int end) {
    normalize_thresholds(start, end);
    // 1) a shift the player has given a new job by hand is no longer ours
    bool was_resting = is_resting(girl);
    for (bool night : {false, true}) {
        JOBS& stored = stored_job(girl, night);
        if (stored != JOB_UNSET && girl.get_job(night) != JOB_RESTING) {
            stored = JOB_UNSET;
        }
    }
    if (was_resting && !is_resting(girl)) {
        return EResult::CANCELLED;
    }

    // 2) resting girls go back to work when rested, or when the switch was turned off
    if (is_resting(girl)) {
        if (!enabled || girl.tiredness() <= end) {
            restore(girl);
            return EResult::BACK_TO_WORK;
        }
        return EResult::NONE;
    }

    // 3) tired girls are sent to rest
    if (!enabled || girl.tiredness() < start) {
        return EResult::NONE;
    }

    for (bool night : {false, true}) {
        JOBS job = girl.get_job(night);
        if (job == JOB_RESTING || job >= NUM_JOBS)
            continue;
        if (may_interrupt && !may_interrupt(job))
            continue;
        stored_job(girl, night) = job;
        girl.set_job(JOB_RESTING, night);
    }

    return is_resting(girl) ? EResult::SENT_TO_REST : EResult::NONE;
}

bool auto_rest::may_interrupt_job(JOBS job) {
    // a patron's girl rests when her patron lets her; the matron taking her away would end the arrangement
    if (job == JOB_PATRONMISTRESS)
        return false;
    if (!g_Game)
        return true;
    auto* generic = dynamic_cast<const cGenericJob*>(g_Game->job_manager().get_job(job));
    return !(generic && generic->is_treatment());
}
