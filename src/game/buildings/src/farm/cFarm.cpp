/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
* who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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

#include <sstream>

#include "cFarm.h"
#include "cGangs.h"
#include "IGame.h"
#include "jobs/cJobManager.h"

extern cRng             g_Dice;

extern const char* const HerdCareInteractionId = "HerdCareInteraction";

// // ----- Strut sFarm Create / destroy
sFarm::sFarm() : cBuilding(BuildingType::FARM, "Farm")
{
    m_FirstJob = JOB_FARMMANGER;
    m_LastJob = JOB_BREWER;
    m_MatronJob = JOB_FARMMANGER;
    declare_interaction(HerdCareInteractionId);
}

sFarm::~sFarm()    = default;


void sFarm::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    // if they have no job at all, assign them a job
    message << "The Farm Manager assigns " << target.FullName() << " to ";
    // what she makes best, of the things the farm can always sell
    struct sWork { JOBS job; const char* text; };
    static constexpr sWork WORK[] = {{JOB_GARDENER, "tend the garden."}, {JOB_FARMER, "work in the fields."},
                                     {JOB_BREWER, "brew."}, {JOB_SHEPHERD, "look after the animals."}};
    const sWork* best = nullptr;
    double best_performance = 0;
    for (const auto& work : WORK) {
        const double performance = target.job_performance(work.job);
        if (!best || performance > best_performance) {
            best = &work;
            best_performance = performance;
        }
    }
    target.m_DayJob = target.m_NightJob = best->job;
    message << best->text;
}
