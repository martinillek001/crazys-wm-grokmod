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
#include "cSchool.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "character/sGirl.h"
#include "IGame.h"
#include "cGold.h"

extern const char* const TeachingInteractionId;

namespace {
    /// The teacher: she takes up to four students a shift and teaches them up to her own value.
    class TeacherJob : public cBasicJob {
    public:
        TeacherJob() : cBasicJob(JOB_TEACHER, "Teacher.xml") {
            m_Info.FreeOnly = true;
            m_Info.Provides.emplace_back(TeachingInteractionId);
        }

        void DoWork(cGirlShift& shift) const override {
            shift.provide_interaction(TeachingInteractionId, school::STUDENTS_PER_TEACHER);
            shift.add_text(shift.performance() > 150 ? "work.good" : "work.normal");
            shift.data().EventImage = EImageBaseType::TEACHER;
            shift.generate_event();
        }
    };

    /// A course: two attributes the student learns, up to the value of her teacher (or the tutor's 60).
    class CourseJob : public cBasicJob {
    public:
        CourseJob(JOBS job, const char* xml, STATS first, STATS second) :
                cBasicJob(job, xml), m_First(first), m_Second(second) {
            m_Info.Consumes.emplace_back(TeachingInteractionId);
            m_TeacherId = RegisterVariable("teacher", "the tutor");
            m_StatId = RegisterVariable("stat", "");
        }

        void DoWork(cGirlShift& shift) const override {
            auto& girl = shift.girl();
            girl.exp(5);
            shift.data().EventImage = EImageBaseType::TEACHER;

            sGirl* teacher = shift.request_interaction(TeachingInteractionId);
            int limit = school::TUTOR_LIMIT;
            if (teacher) {
                shift.data().set_var(m_TeacherId, teacher->FullName());
            } else {
                // a hired tutor, if the player can pay her
                if (!g_Game->gold().consumable_cost(school::TUTOR_FEE)) {
                    shift.add_text("no-money");
                    shift.generate_event();
                    return;
                }
                shift.data().Cost += school::TUTOR_FEE;
                shift.add_text("tutor");
                shift.add_literal(" ");
            }

            auto limit_of = [&](STATS stat) { return teacher ? std::min(100, teacher->get_stat(stat)) : limit; };
            const int room_first = limit_of(m_First) - girl.get_stat(m_First);
            const int room_second = limit_of(m_Second) - girl.get_stat(m_Second);
            if (room_first <= 0 && room_second <= 0) {
                shift.add_text(teacher ? "nothing-to-learn" : "nothing-from-tutor");
                shift.generate_event();
                return;
            }
            STATS target = room_first > room_second ? m_First : (room_second > room_first ? m_Second
                                                                     : (shift.chance(50) ? m_First : m_Second));
            shift.data().set_var(m_StatId, get_stat_name(target));

            int gain = school::lesson_gain(shift, girl.get_stat(target));
            if (shift.chance(10)) {
                shift.add_text("distracted");
                gain = 0;
            } else if (shift.chance(5)) {
                shift.add_text("excels");
                gain += 1;
            } else {
                shift.add_text("lesson");
            }
            gain = std::min(gain, limit_of(target) - girl.get_stat(target));
            if (gain > 0) {
                girl.upd_base_stat(target, gain, false);
                shift.data().EventMessage << "\n" << get_stat_name(target) << " +" << gain;
            }

            if (teacher && shift.chance(3)) {
                shift.add_literal("\n");
                shift.add_text("friends");
                girl.happiness(5);
                teacher->happiness(5);
            }

            // she has learned all her teacher knows: the school's closing ball
            if (gain > 0 && girl.get_stat(m_First) >= limit_of(m_First) && girl.get_stat(m_Second) >= limit_of(m_Second)) {
                shift.add_literal("\n");
                shift.add_text("ball");
                girl.fame(3);
            }
            shift.generate_event();
        }

    private:
        STATS m_First;
        STATS m_Second;
        int m_TeacherId;
        int m_StatId;
    };
}

int school::lesson_gain(cGirlShift& shift, int value) {
    int gain = shift.uniform(1, 2);
    if (shift.girl().has_active_trait(traits::QUICK_LEARNER) && shift.chance(50)) gain += 1;
    else if (shift.girl().has_active_trait(traits::SLOW_LEARNER) && shift.chance(50)) gain -= 1;
    if (value >= SLOW_ABOVE) gain = (gain + (shift.chance(50) ? 1 : 0)) / 2;
    return std::max(0, gain);
}

void RegisterSchoolJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<TeacherJob>());
    mgr.register_job(std::make_unique<CourseJob>(JOB_ETIQUETTE, "Etiquette.xml", STAT_REFINEMENT, STAT_CHARISMA));
    mgr.register_job(std::make_unique<CourseJob>(JOB_RHETORIC, "Rhetoric.xml", STAT_INTELLIGENCE, STAT_CONFIDENCE));
    mgr.register_job(std::make_unique<CourseJob>(JOB_DANCE, "Dance.xml", STAT_AGILITY, STAT_BEAUTY));
    mgr.register_job(std::make_unique<CourseJob>(JOB_FITNESS, "Fitness.xml", STAT_CONSTITUTION, STAT_STRENGTH));
}
