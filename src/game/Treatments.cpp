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

#include "Treatments.h"
#include <algorithm>
#include "IGame.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/Treatment.h"
#include "jobs/cJobManager.h"

namespace {
    cBuilding* clinic() { return g_Game->buildings().building_with_type(BuildingType::CLINIC); }

    bool is_therapy(JOBS job) {
        return job == JOB_REHAB || job == JOB_THERAPY || job == JOB_EXTHERAPY || job == JOB_ANGER;
    }

    /// Who has to work in the clinic for this treatment, if nobody does.
    std::string staff_missing(const cBuilding& clinic, JOBS job) {
        if (job == JOB_GETHEALING) return "";
        if (is_therapy(job)) {
            return clinic.num_girls_on_job(JOB_COUNSELOR, SHIFT_DAY) > 0 ? "" : "The clinic has no counselor.";
        }
        return clinic.has_doctor(SHIFT_DAY) ? "" : "The clinic has no doctor. Its setup lets you hire one of the town.";
    }

    /// Her job, if it is still there for her.
    JOBS job_at_home(const cBuilding& home, JOBS job, bool night) {
        if (!home.offers_job(job)) return JOB_RESTING;
        // only one girl can have it, and somebody else may have got it meanwhile
        const bool single = job == home.matron_job() || g_Game->job_manager().get_job_info(job).Singleton;
        if (single && home.num_girls_on_job(job, night) > 0) return JOB_RESTING;
        return job;
    }

    /// Back to her building and her jobs. Without a free room she stays in the clinic.
    void go_home(sGirl& girl) {
        const auto stay = girl.m_Stay;
        girl.m_Stay = {};
        cBuilding* at = girl.m_Building;
        const auto& buildings = g_Game->buildings().buildings();
        const auto home = std::find_if(buildings.begin(), buildings.end(),
                                       [&](const auto& building) { return building.get() == stay.Home; });
        if (home == buildings.end() || (home->get() != at && (*home)->free_rooms() <= 0)) {
            girl.FullJobReset(JOB_RESTING);
            girl.AddMessage(home == buildings.end()
                                ? "${name} is out of treatment, but the building she came from is no longer yours. She waits in the clinic."
                                : "${name} is out of treatment, but " + (*home)->name() + " has no free room for her. She waits in the clinic.",
                            EImageBaseType::PROFILE, EVENT_WARNING);
            return;
        }
        if (home->get() != at) (*home)->add_girl(at->remove_girl(&girl), false);
        girl.FullJobReset(JOB_RESTING);
        const JOBS day = job_at_home(**home, stay.DayJob, false);
        const JOBS night = job_at_home(**home, stay.NightJob, true);
        girl.m_DayJob = day;
        girl.m_NightJob = night;
        const bool lost = day != stay.DayJob || night != stay.NightJob;
        girl.AddMessage("${name} came back from the clinic to " + (*home)->name() +
                            (lost ? ". Somebody else has her job now, so she rests." : " and to her work."),
                        EImageBaseType::PROFILE, lost ? EVENT_WARNING : EVENT_GOODNEWS);
    }
}

const std::vector<JOBS>& treatments::all() {
    static const std::vector<JOBS> jobs = {
        JOB_GETHEALING, JOB_CUREDISEASES, JOB_GETABORT, JOB_REHAB, JOB_THERAPY, JOB_EXTHERAPY, JOB_ANGER,
        JOB_COSMETICSURGERY, JOB_FACELIFT, JOB_LIPO, JOB_BOOBJOB, JOB_BREASTREDUCTION, JOB_ASSJOB, JOB_VAGINAREJUV,
        JOB_FERTILITY, JOB_TUBESTIED};
    return jobs;
}

bool treatments::is_treatment(JOBS job) {
    return std::find(all().begin(), all().end(), job) != all().end();
}

std::string treatments::sOffer::text() const {
    std::string text = Name + ": " + (Price > 0 ? std::to_string(Price) + " gold" : std::string("no charge"));
    if (Weeks <= 0) return text + ", until she is well";
    return text + ", about " + std::to_string(Weeks) + (Weeks == 1 ? " week" : " weeks");
}

std::string treatments::blocked(const sGirl& girl) {
    const cBuilding* target = clinic();
    if (!target) return "You have no clinic.";
    if (girl.is_dead() || !girl.m_Building) return "She cannot go to the clinic from where she is.";
    if (girl.m_DayJob == JOB_PATRONMISTRESS || girl.m_NightJob == JOB_PATRONMISTRESS) {
        return "Her patron does not let her go.";
    }
    if (girl.m_Building != target && target->free_rooms() <= 0) return "The clinic has no free room.";
    return "";
}

std::vector<treatments::sOffer> treatments::offers(const sGirl& girl) {
    std::vector<sOffer> result;
    const cBuilding* target = clinic();
    const std::string why = blocked(girl);
    const bool nurses = target && target->num_girls_on_job(JOB_NURSE, SHIFT_NIGHT) > 0;
    for (const JOBS job : all()) {
        const IGenericJob* data = g_Game->job_manager().get_job(job);
        sOffer offer;
        offer.Job = job;
        offer.Name = g_Game->job_manager().get_job_name(job);
        if (const auto* treatment = dynamic_cast<const cTreatmentJob*>(data)) {
            offer.Price = girl.get_active_treatment() == job ? 0 : treatment->price();
            offer.Weeks = treatment->weeks(girl, nurses);
        }
        if (!why.empty()) {
            offer.Reason = why;
        } else if (const auto valid = data->IsJobValid(girl, false); !valid) {
            offer.Reason = const_cast<sGirl&>(girl).Interpolate(valid.Reason);
        } else if (job == JOB_GETHEALING && girl.health() >= 80 && girl.tiredness() <= 50) {
            offer.Reason = "She is well.";
        } else {
            offer.Reason = staff_missing(*target, job);
            offer.StaffMissing = !offer.Reason.empty();
        }
        offer.Possible = offer.Reason.empty();
        result.push_back(std::move(offer));
    }
    return result;
}

bool treatments::sent(const sGirl& girl) {
    return girl.m_Stay.active();
}

bool treatments::send(sGirl& girl, JOBS job) {
    const auto list = offers(girl);
    const auto offer = std::find_if(list.begin(), list.end(), [job](const sOffer& o) { return o.Job == job; });
    if (offer == list.end() || !offer->Possible) return false;

    // a girl in treatment who gets another one still belongs where she came from
    auto stay = girl.m_Stay;
    if (!stay.active()) {
        stay.Home = girl.m_Building;
        for (bool night : {false, true}) {
            // resting only because she was tired: her work is what she comes back to
            JOBS work = auto_rest::original_job(girl, night);
            if (work == JOB_UNSET) work = girl.get_job(night);
            // a patient of an older save: nobody planned a job for her
            if (is_treatment(work) || work >= NUM_JOBS) work = JOB_RESTING;
            (night ? stay.NightJob : stay.DayJob) = work;
        }
    }
    cBuilding* target = clinic();
    if (girl.m_Building != target) target->add_girl(girl.m_Building->remove_girl(&girl), false);
    girl.FullJobReset(JOB_RESTING);
    girl.m_DayJob = girl.m_NightJob = job;
    girl.m_Stay = stay;
    return true;
}

void treatments::take_home(sGirl& girl) {
    if (sent(girl)) {
        go_home(girl);
    } else if (is_treatment(girl.m_DayJob)) {
        girl.FullJobReset(JOB_RESTING);
    }
}

void treatments::week_end() {
    std::vector<std::shared_ptr<sGirl>> done;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (!sent(girl) || girl.is_dead()) return;
            if (is_treatment(girl.m_DayJob)) return;
            // the player gave her work in the clinic: she stays
            if (girl.is_resting()) done.push_back(girl.shared_from_this());
            else girl.m_Stay = {};
        });
    }
    for (auto& girl : done) go_home(*girl);
}
