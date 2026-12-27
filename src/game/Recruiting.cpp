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

#include "Recruiting.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include "IGame.h"
#include "Stamina.h"
#include "Treatments.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"

namespace recruiting {
namespace {
    double performance(const sGirl& girl) {
        return g_Game->job_manager().get_job(JOB_RECRUITER)->GetPerformance(girl, true);
    }

    bool at_the_gate(const sGirl& girl) {
        return stamina::planned(girl, false) == JOB_RECRUITER || stamina::planned(girl, true) == JOB_RECRUITER;
    }

    std::shared_ptr<sGirl> find_girl(const std::function<bool(const sGirl&)>& wanted) {
        std::uint64_t id = 0;
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().visit([&](const sGirl& girl) {
                if (id == 0 && !girl.is_dead() && wanted(girl)) id = girl.GetID();
            });
        }
        return id == 0 ? nullptr : g_Game->FindGirlByID(id);
    }

    int disposition_points() {
        const int disposition = g_Game->player().disposition();
        if (disposition >= 100) return 3;
        if (disposition >= 80) return 2;
        if (disposition >= 50) return 1;
        if (disposition >= -10) return 0;
        if (disposition >= -50) return -1;
        if (disposition >= -80) return -2;
        return -3;
    }
}

std::shared_ptr<sGirl> recruiter() {
    return find_girl(at_the_gate);
}

std::vector<std::shared_ptr<sGirl>> candidates() {
    std::vector<std::shared_ptr<sGirl>> result;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& girl) {
            if (girl.is_dead() || !girl.is_free() || at_the_gate(girl)) return;
            for (JOBS job : {static_cast<JOBS>(girl.m_DayJob), static_cast<JOBS>(girl.m_NightJob)}) {
                if (treatments::is_treatment(job) || job == JOB_PATRONMISTRESS) return;
            }
            if (!g_Game->job_manager().get_job(JOB_RECRUITER)->IsJobValid(girl, false)) return;
            if (auto found = g_Game->FindGirlByID(girl.GetID())) result.push_back(found);
        });
    }
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return performance(*a) > performance(*b);
    });
    return result;
}

std::string send(sGirl& girl) {
    const auto before = recruiter();
    if (before.get() == &girl) return "";
    const std::string error = g_Game->job_manager().assign_job(girl, JOB_RECRUITER, EJobShift::FULL);
    if (!error.empty()) return error;
    auto_rest::clear(girl);
    if (before) {
        auto_rest::clear(*before);
        before->m_DayJob = before->m_NightJob = JOB_RESTING;
    }
    return "";
}

void call_back() {
    const auto girl = recruiter();
    if (!girl) return;
    auto_rest::clear(*girl);
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
}

int chance(double performance) {
    // from the worst to the best class of performance
    static constexpr int CHANCES[] = {4, 8, 10, 12, 15, 20};
    return std::max(1, CHANCES[std::clamp(cBasicJob::get_performance_class(static_cast<int>(performance)), 0, 5)] - 1 +
                       disposition_points());
}

int week_chance(const sGirl& girl) {
    const double shift = chance(performance(girl)) / 100.0;
    return static_cast<int>(std::lround(100 * (1 - (1 - shift) * (1 - shift))));
}
}
