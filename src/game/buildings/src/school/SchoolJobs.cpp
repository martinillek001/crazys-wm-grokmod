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
#include <vector>
#include "cSchool.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "character/sGirl.h"
#include "IGame.h"
#include "cGirls.h"
#include "cGold.h"
#include "Gladiators.h"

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

    /// A course: a trade and the two attributes that go with it. In a lesson the student learns all three, each up to
    /// the value of her teacher (or the tutor's 60).
    class CourseJob : public cBasicJob {
    public:
        CourseJob(JOBS job, const char* xml, SKILLS trade, STATS first, STATS second, std::vector<const char*> traits = {},
                  int fee = school::TUTOR_FEE) :
                cBasicJob(job, xml), m_Trade(trade), m_First(first), m_Second(second), m_Traits(std::move(traits)), m_Fee(fee) {
            m_Info.Consumes.emplace_back(TeachingInteractionId);
            m_TeacherId = RegisterVariable("teacher", "the tutor");
        }

        void DoWork(cGirlShift& shift) const override {
            auto& girl = shift.girl();
            girl.exp(5);
            shift.data().EventImage = EImageBaseType::TEACHER;

            sGirl* teacher = shift.request_interaction(TeachingInteractionId);
            if (teacher) {
                shift.data().set_var(m_TeacherId, teacher->FullName());
            } else {
                // a hired tutor, if the player can pay her
                if (!g_Game->gold().consumable_cost(m_Fee)) {
                    shift.add_text("no-money");
                    shift.generate_event();
                    return;
                }
                shift.data().Cost += m_Fee;
                shift.add_text("tutor");
                shift.add_literal(" ");
            }

            // how much she can still learn of each from this teacher
            auto stat_room = [&](STATS stat) {
                return (teacher ? std::min(100, teacher->get_stat(stat)) : school::TUTOR_LIMIT) - girl.get_stat(stat);
            };
            auto trade_room = [&]() {
                return (teacher ? std::min(100, teacher->get_skill(m_Trade)) : school::TUTOR_LIMIT) - girl.get_skill(m_Trade);
            };
            auto finished = [&]() { return trade_room() <= 0 && stat_room(m_First) <= 0 && stat_room(m_Second) <= 0; };
            if (finished()) {
                shift.add_text(teacher ? "nothing-to-learn" : "nothing-from-tutor");
                shift.generate_event();
                return;
            }
            int trade = school::trade_gain(shift, girl.get_skill(m_Trade));
            int gains[] = {school::lesson_gain(shift, girl.get_stat(m_First)),
                           school::lesson_gain(shift, girl.get_stat(m_Second))};
            if (shift.chance(10)) {
                shift.add_text("distracted");
                trade = gains[0] = gains[1] = 0;
            } else if (shift.chance(5)) {
                shift.add_text("excels");
                ++trade;
                ++gains[0];
                ++gains[1];
            } else {
                shift.add_text("lesson");
            }
            std::string learned;
            auto note = [&](const char* what, int points) {
                learned += (learned.empty() ? "" : ", ") + std::string(what) + " +" + std::to_string(points);
            };
            trade = std::min(trade, trade_room());
            if (trade > 0) {
                // she learns it here, whatever her level: the school is no work she has to grow into
                girl.set_skill_direct(m_Trade, girl.get_base_skill(m_Trade) + trade);
                note(get_skill_name(m_Trade), trade);
            }
            for (int i = 0; i < 2; ++i) {
                const STATS stat = i == 0 ? m_First : m_Second;
                const int gain = std::min(gains[i], stat_room(stat));
                if (gain <= 0) continue;
                girl.upd_base_stat(stat, gain, false);
                note(get_stat_name(stat), gain);
            }
            if (!learned.empty()) shift.data().EventMessage << "\n" << learned;
            if (m_Trade == SKILL_MAGIC) {
                if (const auto ring = gladiators::magic_lesson(girl); !ring.empty()) shift.data().EventMessage << "\n" << ring;
            }
            if (!learned.empty()) learn_trait(shift);

            if (teacher && shift.chance(3)) {
                shift.add_literal("\n");
                shift.add_text("friends");
                girl.happiness(5);
                teacher->happiness(5);
            }

            // she has learned all her teacher knows: the school's closing ball
            if (!learned.empty() && finished()) {
                shift.add_literal("\n");
                shift.add_text("ball");
                girl.fame(3);
            }
            shift.generate_event();
        }

    private:
        /// Every lesson brings her closer to one of the traits of the course she does not have yet.
        void learn_trait(cGirlShift& shift) const {
            auto& girl = shift.girl();
            std::vector<const char*> open;
            for (const char* trait : m_Traits) {
                if (!girl.has_active_trait(trait)) open.push_back(trait);
            }
            if (open.empty()) return;
            const std::string trait = open[shift.uniform(0, (int)open.size() - 1)];
            cGirls::PossiblyGainNewTrait(girl, trait, school::TRAIT_STEP, "The lessons have changed ${name}: she has gained the trait " + trait + ".",
                                         EImageBaseType::PROFILE, EVENT_GOODNEWS);
        }

        SKILLS m_Trade;
        STATS m_First;
        STATS m_Second;
        std::vector<const char*> m_Traits;
        int m_Fee;
        int m_TeacherId;
    };

    /// `gain` for this girl at this value: a Quick Learner gets one more half of the time, a Slow Learner one less, and
    /// above SLOW_ABOVE everybody learns half as fast.
    int learn(cGirlShift& shift, int gain, int value) {
        if (shift.girl().has_active_trait(traits::QUICK_LEARNER) && shift.chance(50)) gain += 1;
        else if (shift.girl().has_active_trait(traits::SLOW_LEARNER) && shift.chance(50)) gain -= 1;
        if (value >= school::SLOW_ABOVE) gain = (gain + (shift.chance(50) ? 1 : 0)) / 2;
        return std::max(0, gain);
    }
}

int school::lesson_gain(cGirlShift& shift, int value) {
    return learn(shift, shift.uniform(2, 3), value);
}

int school::trade_gain(cGirlShift& shift, int value) {
    return learn(shift, shift.uniform(4, 5), value);
}

void RegisterSchoolJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<TeacherJob>());
    mgr.register_job(std::make_unique<CourseJob>(JOB_COURSE_SERVICE, "CourseService.xml", SKILL_SERVICE, STAT_REFINEMENT, STAT_CHARISMA));
    mgr.register_job(std::make_unique<CourseJob>(JOB_COURSE_MEDICINE, "CourseMedicine.xml", SKILL_MEDICINE, STAT_INTELLIGENCE, STAT_CONFIDENCE));
    mgr.register_job(std::make_unique<CourseJob>(JOB_COURSE_STAGE, "CourseStage.xml", SKILL_PERFORMANCE, STAT_AGILITY, STAT_BEAUTY,
                                                 std::vector<const char*>{traits::AGILE, traits::SINGER, traits::CHARISMATIC}));
    mgr.register_job(std::make_unique<CourseJob>(JOB_COURSE_CRAFTS, "CourseCrafts.xml", SKILL_CRAFTING, STAT_CONSTITUTION, STAT_STRENGTH,
                                                 std::vector<const char*>{traits::TOUGH}));
    mgr.register_job(std::make_unique<CourseJob>(JOB_COURSE_MAGIC, "CourseMagic.xml", SKILL_MAGIC, STAT_INTELLIGENCE, STAT_CONFIDENCE,
                                                 std::vector<const char*>{}, school::MAGE_FEE));
}
