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
    m_LastJob = JOB_COURSE_MAGIC;
    m_MatronJob = JOB_HEADMISTRESS;
    m_MeetGirlData.Spawn = SpawnReason::RECRUITED;
    declare_interaction(TeachingInteractionId);
}

void sSchool::OnEndWeek() { scholarship::week(*this); }

void sSchool::save_xml(tinyxml2::XMLElement& root) const {
    cBuilding::save_xml(root);
    m_Grant.save(root);
}

void sSchool::load_xml(const tinyxml2::XMLElement& root) {
    cBuilding::load_xml(root);
    m_Grant.load(root);
}

void sSchool::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    message << "The Headmistress assigns " << target.FullName() << " to ";
    // a teacher for every four students
    int students = 0;
    for (auto course : {JOB_COURSE_SERVICE, JOB_COURSE_MEDICINE, JOB_COURSE_STAGE, JOB_COURSE_CRAFTS, JOB_COURSE_MAGIC}) {
        students += num_girls_on_job(course, is_night);
    }
    if (num_girls_on_job(JOB_TEACHER, is_night) * school::STUDENTS_PER_TEACHER < students &&
        target.intelligence() >= 60 && target.refinement() >= 40) {
        target.m_DayJob = target.m_NightJob = JOB_TEACHER;
        message << "teach the other girls.";
        return;
    }
    // the course she knows the least of
    struct sCourse { JOBS Job; SKILLS Trade; STATS A; STATS B; const char* Text; };
    const sCourse courses[] = {
            {JOB_COURSE_SERVICE, SKILL_SERVICE, STAT_REFINEMENT, STAT_CHARISMA, "learn to serve, with good manners."},
            {JOB_COURSE_MEDICINE, SKILL_MEDICINE, STAT_INTELLIGENCE, STAT_CONFIDENCE, "learn medicine."},
            {JOB_COURSE_STAGE, SKILL_PERFORMANCE, STAT_AGILITY, STAT_BEAUTY, "learn to dance and to perform."},
            {JOB_COURSE_CRAFTS, SKILL_CRAFTING, STAT_CONSTITUTION, STAT_STRENGTH, "learn a craft."},
            {JOB_COURSE_MAGIC, SKILL_MAGIC, STAT_INTELLIGENCE, STAT_CONFIDENCE, "learn magic."},
    };
    auto knows = [&](const sCourse& course) {
        return target.get_skill(course.Trade) + target.get_stat(course.A) + target.get_stat(course.B);
    };
    const sCourse* best = &courses[0];
    // a mage from the town is dear: the Headmistress only sends her to the magic course if a teacher has time for her
    const bool teacher_free = num_girls_on_job(JOB_TEACHER, is_night) * school::STUDENTS_PER_TEACHER > students;
    for (auto& course : courses) {
        if (course.Job == JOB_COURSE_MAGIC && !teacher_free) continue;
        if (knows(course) < knows(*best)) best = &course;
    }
    target.m_DayJob = target.m_NightJob = best->Job;
    message << best->Text;
}
