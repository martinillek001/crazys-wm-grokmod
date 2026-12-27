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

#include "Stamina.h"
#include <algorithm>
#include <cmath>
#include "IGame.h"
#include "Establishment.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/sGirlShiftData.h"

namespace settings {
    extern const char* BALANCING_FATIGUE_REGAIN;
}

namespace stamina {
namespace {
    bool never_tires(const sGirl& girl) {
        return girl.any_active_trait({traits::INCORPOREAL, traits::SKELETON, traits::ZOMBIE, traits::BATTERY_OPERATED});
    }

    /// sGirl::add_tiredness, once a week
    double a_week_of_life(const sGirl& girl) {
        return std::max(0, 10 - std::max(0, girl.constitution()) / 10);
    }

    double by_skill(const sGirl& girl, JOBS job, double divisor) {
        const double performance = g_Game->job_manager().get_job(job)->GetPerformance(girl, true);
        return std::max(0.0, (300 - performance) / divisor);
    }
}

JOBS planned(const sGirl& girl, bool night) {
    const JOBS resting_from = auto_rest::original_job(girl, night);
    return resting_from != JOB_UNSET ? resting_from : girl.get_job(night);
}

double estimate(const sGirl& girl, JOBS job) {
    if (never_tires(girl)) return 0;
    switch (job) {
        case JOB_RESTING:        return FREE_SHIFT;
        // a strong girl takes more customers, so it comes to the same
        case JOB_WHOREBROTHEL:   return 18;
        case JOB_WHORESTREETS:   return 10;
        case JOB_FIGHTARENAGIRLS:
        case JOB_FIGHTBEASTS:
        case JOB_FARMER:         return by_skill(girl, job, 10);
        case JOB_MAKEITEM:       return by_skill(girl, job, 17);
        case JOB_BEASTCAPTURE:
        case JOB_EXPLORECATACOMBS: return 25;
        case JOB_SECURITY:       return 3;
        default:                 return 0;
    }
}

double cost(const sGirl& girl, JOBS job, bool night) {
    const auto& known = girl.m_Tiring[night];
    return known.Job == job && job != JOB_RESTING ? known.Change : estimate(girl, job);
}

double week(const sGirl& girl, JOBS day, JOBS night) {
    if (never_tires(girl)) return 0;
    double change = a_week_of_life(girl) - g_Game->settings().get_integer(settings::BALANCING_FATIGUE_REGAIN);
    if (girl.m_Building && girl.m_Building->has_equipment(establishment::BATHS)) change -= establishment::BATH_TIREDNESS;
    return change + cost(girl, day, false) + cost(girl, night, true);
}

sOutlook outlook(const sGirl& girl, JOBS day, JOBS night) {
    sOutlook result;
    result.Week = week(girl, day, night);
    if (result.Week <= 0.5) return result;
    const int start = girl.m_Building ? girl.m_Building->auto_rest_start() : auto_rest::START_TIREDNESS;
    const int end = girl.m_Building ? girl.m_Building->auto_rest_end() : auto_rest::END_TIREDNESS;
    // she rests whole shifts, so she comes back fresher than she has to
    const double rested = std::ceil((start - end) / -FREE_SHIFT) * -FREE_SHIFT;
    result.Weeks = std::max(1, static_cast<int>(std::lround(rested / result.Week)));
    result.Verdict = result.Weeks >= STANDS_WEEKS ? EVerdict::STANDS
                   : result.Weeks >= TIRES_WEEKS ? EVerdict::TIRES : EVerdict::TOO_MUCH;
    return result;
}

sOutlook outlook(const sGirl& girl) {
    return outlook(girl, planned(girl, false), planned(girl, true));
}

std::string text(const sOutlook& outlook) {
    if (outlook.Weeks == 0) return "never tired out";
    return "a week off after about " + std::to_string(outlook.Weeks) + (outlook.Weeks == 1 ? " week" : " weeks");
}

sAdvice advice(const sGirl& girl) {
    const JOBS day = planned(girl, false), night = planned(girl, true);
    const sOutlook now = outlook(girl, day, night);
    sAdvice result;
    result.Verdict = now.Verdict;
    const std::string rests = " With the jobs she has now, she needs " + text(now) + ".";
    if (day != JOB_RESTING && night != JOB_RESTING) {
        if (now.Verdict == EVerdict::STANDS) {
            result.Short = "Stands both";
            result.Long = now.Weeks == 0 ? "She can work both shifts: with the jobs she has now, she does not tire."
                                         : "She can work both shifts." + rests;
            return result;
        }
        // which shift costs her more, and what is left if she does something easy or nothing in the other
        const bool night_harder = cost(girl, night, true) > cost(girl, day, false);
        const JOBS hard = night_harder ? night : day;
        const sOutlook easy = night_harder ? outlook(girl, JOB_UNSET, night) : outlook(girl, day, JOB_UNSET);
        result.Short = "Rests 1 week in " + std::to_string(now.Weeks + 1);
        result.Long = (now.Verdict == EVerdict::TIRES ? "Both shifts tire her." : "Both shifts are too much for her.") + rests;
        const std::string name = g_Game->job_manager().get_job_name(hard);
        if (now.Verdict == EVerdict::TOO_MUCH) {
            result.Long += easy.Verdict != EVerdict::TOO_MUCH
                           ? " " + name + " in one shift and an easier job in the other would suit her better."
                           : " " + name + " in one shift and the other one free would suit her better.";
        }
        return result;
    }
    if (day == JOB_RESTING && night == JOB_RESTING) {
        result.Short = "Rests";
        result.Long = "She has no job, so nothing tires her.";
        result.Verdict = EVerdict::STANDS;
        return result;
    }
    const sOutlook both = day == JOB_RESTING ? outlook(girl, JOB_UNSET, night) : outlook(girl, day, JOB_UNSET);
    if (both.Verdict == EVerdict::TOO_MUCH) {
        result.Short = "One is enough";
        result.Long = "She needs the free shift: with even an easy second job she would need " + text(both) + ".";
    } else {
        result.Short = "Could work both";
        result.Long = "She has a free shift, and she could stand an easy job in it: " +
                      (both.Weeks == 0 ? std::string("she would not tire.") : "she would need " + text(both) + ".");
    }
    return result;
}

void record(const sGirlShiftData& shift, bool night) {
    const sGirl& girl = shift.girl();
    if (shift.Refused != ECheckWorkResult::ACCEPTS || shift.Job == JOB_RESTING || girl.is_dead()) return;
    const int now = girl.tiredness();
    double change = now - shift.TirednessBefore;
    auto& known = const_cast<sGirl&>(girl).m_Tiring[night];
    const bool same = known.Job == shift.Job;
    // at the ends of the scale only a part of it shows
    if (now >= 100) change = std::max(change, same ? double(known.Change) : estimate(girl, shift.Job));
    if (now <= 0) change = std::min(change, same ? double(known.Change) : 0.0);
    known.Change = same ? known.Change * 0.7f + float(change) * 0.3f : float(change);
    known.Job = shift.Job;
}
}
