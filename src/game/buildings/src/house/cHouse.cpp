/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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

#include <sstream>

#include "house/cHouse.h"
#include "cGangs.h"
#include "Audience.h"
#include "Household.h"
#include "IGame.h"
#include "jobs/cJobManager.h"
#include "character/predicates.h"
#include "cGirls.h"
#include "xml/util.h"
extern cRng             g_Dice;

extern const char* const TrainingInteractionId = "TrainingInteraction";

// // ----- Strut sHouse Create / destroy
sHouse::sHouse() : cBuilding(BuildingType::HOUSE, "House")
{
    m_FirstJob = JOB_HEADGIRL;
    m_LastJob = JOB_SO_LESBIAN;
    m_MatronJob = JOB_HEADGIRL;
    declare_interaction(TrainingInteractionId);
}

sHouse::~sHouse() = default;

void sHouse::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    std::stringstream& ss = message;
    const std::string assigns = "The Head Girl assigns " + target.FullName() + " to ";
    const int hostesses = num_girls_on_job(JOB_HOSTESS, is_night);

    // a new girl learns first
    if (household::needs_onboarding(target))
    {
        target.m_DayJob = target.m_NightJob = JOB_TRAINING;
        ss << assigns << "the onboarding.";
    }
    // the Head Girl keeps a small house clean herself, a big one needs a cleaner for every 20 girls
    else if (num_girls() > household::KEEPS_CLEAN && num_girls_on_job(JOB_CLEANHOUSE, is_night) < std::max(1, num_girls() / 20))
    {
        target.m_DayJob = target.m_NightJob = JOB_CLEANHOUSE;
        ss << assigns << "work cleaning the house.";
    }
    // one bed warmer; she works at night only, by day she is free
    else if (num_girls_on_job(JOB_PERSONALBEDWARMER, SHIFT_NIGHT) < 1 && !is_virgin(target) && !is_your_daughter(target) &&
             !audience::is_ward(target))
    {
        target.m_DayJob = JOB_RESTING;
        target.m_NightJob = JOB_PERSONALBEDWARMER;
        ss << assigns << "work warming your bed.";
    }
    // where the player gives feasts, up to three hostesses; the first one is the player's decision, because a feast
    // costs gold
    else if (hostesses > 0 && hostesses < feasts::HOSTESSES)
    {
        target.m_DayJob = target.m_NightJob = JOB_HOSTESS;
        ss << assigns << "prepare the next feast.";
    }
    // the others rest: who has a position in the house is the player's decision
}

bool sHouse::handle_back_to_work(sGirl& girl, std::stringstream& ss, bool is_night)
{
    for (JOBS job : {girl.m_PrevDayJob, girl.m_PrevNightJob}) {
        if (job >= NUM_JOBS) continue;
        const std::string reason = household::why_not(girl, job);
        if (reason.empty()) continue;
        ss << "${name} cannot go back to work as " << get_job_name(job) << ". " << reason << "\n";
        return true;
    }
    return false;
}

void sHouse::save_xml(tinyxml2::XMLElement& root) const
{
    cBuilding::save_xml(root);
    m_Feasts.save(PushNewElement(root, "Feasts"));
}

void sHouse::load_xml(const tinyxml2::XMLElement& root)
{
    cBuilding::load_xml(root);
    m_Feasts.load(root.FirstChildElement("Feasts"));
}
