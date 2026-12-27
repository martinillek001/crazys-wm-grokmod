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
    m_LastJob = JOB_HOUSEPET;
    m_MatronJob = JOB_HEADGIRL;
    declare_interaction(TrainingInteractionId);
}

sHouse::~sHouse() = default;

void sHouse::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    std::stringstream& ss = message;
    // if they have no job at all, assign them a job
    ss << "The Head Girl assigns " << target.FullName() << " to ";

    // 1 cleaner per 20 girls, a slave if there is one
    const bool needs_cleaner = num_girls_on_job(JOB_CLEANHOUSE, is_night) < std::max(1, num_girls() / 20);
    if (target.is_slave() && needs_cleaner)
    {
        target.m_DayJob = target.m_NightJob = JOB_CLEANHOUSE;
        ss << "work cleaning the house.";
    }
        // set at least 1 bed warmer; she works at night only, by day she is free
    else if (num_girls_on_job(JOB_PERSONALBEDWARMER, SHIFT_NIGHT) < 1
             && !is_virgin(target))    // Crazy added this so that it wont set virgins to this
    {
        target.m_DayJob = JOB_RESTING;
        target.m_NightJob = JOB_PERSONALBEDWARMER;
        ss << "work warming your bed.";
    }
    else if (needs_cleaner)
    {
        target.m_DayJob = target.m_NightJob = JOB_CLEANHOUSE;
        ss << "work cleaning the house.";
    }
        // Put every one else who is not a virgin and needs some training
    else if (!is_virgin(target) && cGirls::GetAverageOfSexSkills(target) < 99)
    {
        target.m_DayJob = target.m_NightJob = JOB_PERSONALTRAINING;
        ss << "get personal training from you.";
    }
        // where the player gives feasts, up to three hostesses; the first one is the player's decision, because a feast
        // costs gold
    else if (num_girls_on_job(JOB_HOSTESS, is_night) > 0 && num_girls_on_job(JOB_HOSTESS, is_night) < feasts::HOSTESSES)
    {
        target.m_DayJob = target.m_NightJob = JOB_HOSTESS;
        ss << "prepare the next feast for the nobility.";
    }
    else
    {
        target.m_DayJob = target.m_NightJob = JOB_CLEANHOUSE;
        ss << "work cleaning the house.";
    }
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
