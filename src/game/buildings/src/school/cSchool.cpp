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

#include <sstream>
#include "cSchool.h"
#include "character/sGirl.h"

extern const char* const TeachingInteractionId = "TeachingInteraction";

sSchool::sSchool() : cBuilding(BuildingType::SCHOOL, "Courtesan School")
{
    m_FirstJob = JOB_HEADMISTRESS;
    m_LastJob = JOB_FITNESS;
    m_MatronJob = JOB_HEADMISTRESS;
    m_MeetGirlData.Spawn = SpawnReason::RECRUITED;
    declare_interaction(TeachingInteractionId);
}

void sSchool::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    message << "The Headmistress assigns " << target.FullName() << " to ";
    // a teacher for every four students
    int students = 0;
    for (auto course : {JOB_ETIQUETTE, JOB_RHETORIC, JOB_DANCE, JOB_FITNESS}) {
        students += num_girls_on_job(course, is_night);
    }
    if (num_girls_on_job(JOB_TEACHER, is_night) * school::STUDENTS_PER_TEACHER < students &&
        target.intelligence() >= 60 && target.refinement() >= 40) {
        target.m_DayJob = target.m_NightJob = JOB_TEACHER;
        message << "teach the other girls.";
        return;
    }
    // the course of her weakest pair of attributes
    struct sCourse { JOBS Job; STATS A; STATS B; const char* Text; };
    const sCourse courses[] = {
            {JOB_ETIQUETTE, STAT_REFINEMENT, STAT_CHARISMA, "learn etiquette."},
            {JOB_RHETORIC, STAT_INTELLIGENCE, STAT_CONFIDENCE, "learn rhetoric."},
            {JOB_DANCE, STAT_AGILITY, STAT_BEAUTY, "learn to dance."},
            {JOB_FITNESS, STAT_CONSTITUTION, STAT_STRENGTH, "get fit."},
    };
    const sCourse* best = &courses[0];
    for (auto& course : courses) {
        if (target.get_stat(course.A) + target.get_stat(course.B) < target.get_stat(best->A) + target.get_stat(best->B))
            best = &course;
    }
    target.m_DayJob = target.m_NightJob = best->Job;
    message << best->Text;
}
