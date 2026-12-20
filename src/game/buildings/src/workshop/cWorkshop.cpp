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

#include <algorithm>
#include <sstream>
#include "cWorkshop.h"
#include "character/sGirl.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"

extern const char* const SalesInteractionId = "SalesInteraction";

sWorkshop::sWorkshop() : cBuilding(BuildingType::WORKSHOP, "Workshop")
{
    m_FirstJob = JOB_WORKSHOPMASTER;
    m_LastJob = JOB_SELLER;
    m_MatronJob = JOB_WORKSHOPMASTER;
    m_MeetGirlData.Spawn = SpawnReason::RECRUITED;
    declare_interaction(SalesInteractionId);
}

void sWorkshop::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    message << "The Workshop Master assigns " << target.FullName() << " to ";
    const JOBS crafts[] = {JOB_BLACKSMITH, JOB_COBBLER, JOB_JEWELER, JOB_TAILOR, JOB_MAKEITEM};
    int crafters = 0;
    for (auto job : crafts) crafters += num_girls_on_job(job, is_night);
    // a seller for every four craftswomen
    if (crafters > 0 && num_girls_on_job(JOB_SELLER, is_night) * workshop::CRAFTERS_PER_SELLER < crafters) {
        target.m_DayJob = target.m_NightJob = JOB_SELLER;
        message << "sell what the workshop makes.";
        return;
    }
    // otherwise the craft with the fewest girls
    JOBS best = crafts[0];
    for (auto job : crafts) {
        if (num_girls_on_job(job, is_night) < num_girls_on_job(best, is_night)) best = job;
    }
    target.m_DayJob = target.m_NightJob = best;
    message << "work as a " << get_job_name(best) << ".";
}

int workshop::seller_bonus(int performance) {
    return std::clamp(performance / 10, 0, 20);
}

namespace {
    /// The seller: she sells what up to four craftswomen make in her shift (see GenericCraftingJob::DoCrafting).
    class SellerJob : public cBasicJob {
    public:
        SellerJob() : cBasicJob(JOB_SELLER, "Seller.xml") {
            m_Info.Provides.emplace_back(SalesInteractionId);
        }

        void DoWork(cGirlShift& shift) const override {
            shift.provide_interaction(SalesInteractionId, workshop::CRAFTERS_PER_SELLER);
            shift.add_text(shift.performance() > 150 ? "work.good" : "work.normal");
            shift.generate_event();
        }
    };
}

void RegisterWorkshopJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<SellerJob>());
}
