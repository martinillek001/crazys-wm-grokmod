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

#include <algorithm>
#include <array>
#include <tinyxml2.h>
#include "theatre/cTheatre.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "jobs/IBuildingShift.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "images/ids.h"
#include "images/sImageSpec.h"
#include "HeroPlay.h"
#include "IGame.h"
#include "CLog.h"
#include "xml/util.h"

using theatre::EGenre;
using theatre::sPlay;

namespace {
    sTheatre* theatre_of(const sGirl& girl) {
        return dynamic_cast<sTheatre*>(girl.m_Building);
    }

    /**
     * A job of the theatre. They are all full time, but some have nothing to do in one of the shifts (the lighting
     * by day, the herald at night, everyone when nothing is played or rehearsed). That shift she rests a little,
     * gets no pay and the player gets no warning.
     */
    class cTheatreJob : public cBasicJob {
    public:
        cTheatreJob(JOBS job, const char* xml) : cBasicJob(job, xml) {
            m_OffId = RegisterVariable("off", 0);
        }

    protected:
        /// Whether she has something to do in this shift.
        virtual bool has_work(cGirlShift& shift, sTheatre& theatre) const = 0;

        static sTheatre& theatre(cGirlShift& shift) {
            return dynamic_cast<sTheatre&>(shift.building());
        }

        bool CheckCanWork(cGirlShift& shift) const override {
            shift.set_variable(m_OffId, 0);
            auto* theatre = dynamic_cast<sTheatre*>(&shift.building());
            if (!theatre) {
                shift.add_literal("${name} can only work as a ${job-title} in a theatre.");
                return false;
            }
            if (!has_work(shift, *theatre)) {
                shift.set_variable(m_OffId, 1);
                return false;
            }
            return true;
        }

        void on_post_shift(cGirlShift& shift) const override {
            if (is_off(shift)) return;
            cBasicJob::on_post_shift(shift);
        }

    private:
        bool is_off(const cGirlShift& shift) const {
            const auto value = shift.get_variable(m_OffId);
            return std::holds_alternative<int>(value) && std::get<int>(value) == 1;
        }

        void HandleWorkImpossible(cGirlShift& shift) const override {
            if (is_off(shift)) {
                shift.girl().tiredness(-shift.uniform(3, 8));
                return;
            }
            shift.data().EventImage = EImageBaseType::PROFILE;
            shift.data().EventType = EVENT_WARNING;
            shift.generate_event();
        }

        int m_OffId;
    };

    /// The director: she rehearses the next play by day and leads the performances at night. One per theatre.
    class DirectorJob : public cTheatreJob {
    public:
        DirectorJob() : cTheatreJob(JOB_DIRECTOR, "Director.xml") {
            m_Info.Singleton = true;
        }

        bool has_work(cGirlShift& shift, sTheatre& theatre) const override {
            return shift.is_night_shift() ? theatre.playing() != nullptr : theatre.next() != nullptr;
        }

        void DoWork(cGirlShift& shift) const override {
            auto& theatre = cTheatreJob::theatre(shift);
            const sPlay& play = shift.is_night_shift() ? *theatre.playing() : *theatre.next();
            theatre.record_director(shift.girl(), shift.performance());
            shift.add_text(shift.is_night_shift() ? "show" : "rehearsal", {{"play", play.Title}});
            shift.add_literal(" ");
            add_performance_text(shift);
            shift.data().EventImage = EImageBaseType::DIRECTOR;
        }
    };

    /// The herald cries the running play in the streets by day: more of the town hears of it. One per theatre.
    class HeraldJob : public cTheatreJob {
    public:
        HeraldJob() : cTheatreJob(JOB_HERALD, "Herald.xml") {
            m_Info.Singleton = true;
        }

        bool has_work(cGirlShift& shift, sTheatre& theatre) const override {
            return !shift.is_night_shift() && theatre.playing() != nullptr;
        }

        void DoWork(cGirlShift& shift) const override {
            auto& theatre = cTheatreJob::theatre(shift);
            theatre.record_herald(shift.performance());
            shift.add_text("work", {{"play", theatre.playing()->Title}});
            shift.add_literal(" ");
            add_performance_text(shift);
            shift.data().EventImage = EImageBaseType::ADVERTISE;
        }
    };

    /// The lighting: magic crystals that light the stage at night.
    class LightingJob : public cTheatreJob {
    public:
        LightingJob() : cTheatreJob(JOB_LIGHTING, "Lighting.xml") {}

        /// The mages of the arena know how to make light.
        double GetPerformance(const sGirl& girl, bool estimate) const override {
            const double performance = cTheatreJob::GetPerformance(girl, estimate);
            return performance > 0 ? performance * heroplay::lights(girl) : performance;
        }

        bool has_work(cGirlShift& shift, sTheatre& theatre) const override {
            return shift.is_night_shift() && theatre.playing() != nullptr;
        }

        void DoWork(cGirlShift& shift) const override {
            auto& theatre = cTheatreJob::theatre(shift);
            theatre.record_light(shift.girl(), std::max(0, shift.performance()) / 100.0);
            shift.add_text("work", {{"play", theatre.playing()->Title}});
            shift.add_literal(" ");
            add_performance_text(shift);
            shift.data().EventImage = EImageBaseType::MAGIC;
        }
    };

    /// The stagehand moves the sets at night and keeps the theatre clean by day.
    class StagehandJob : public cTheatreJob {
    public:
        StagehandJob() : cTheatreJob(JOB_STAGEHAND, "StageHand.xml") {}

        bool has_work(cGirlShift& shift, sTheatre& theatre) const override {
            return !shift.is_night_shift() || theatre.playing() != nullptr;
        }

        void DoWork(cGirlShift& shift) const override {
            auto& theatre = cTheatreJob::theatre(shift);
            if (shift.is_night_shift()) {
                theatre.record_sets(std::max(0, shift.performance()) / 100.0);
                shift.add_text("sets", {{"play", theatre.playing()->Title}});
                shift.add_literal(" ");
                add_performance_text(shift);
                shift.data().EventImage = EImageBaseType::STAGEHAND;
                return;
            }

            // by day she cleans: about 25 to 75 filth as her service, and the traits
            auto& girl = shift.girl();
            double amount = (girl.service() / 10.0 + 5) * 5;
            amount += girl.get_trait_modifier(traits::modifiers::WORK_STAGEHAND_CLEAN_AMOUNT);
            if (girl.is_unpaid()) amount *= 0.9;
            const int cleaned = std::min(theatre.m_Filthiness, std::max(0, static_cast<int>(amount)));
            theatre.m_Filthiness -= cleaned;
            if (cleaned > 0) {
                shift.add_text("clean", {{"amount", std::to_string(cleaned)}});
            } else {
                shift.add_text("clean.nothing");
            }
            shift.data().EventImage = EImageBaseType::MAID;
        }
    };

    EImageBaseType image_of(EGenre genre) {
        switch (genre) {
            case EGenre::FARCE:         return EImageBaseType::DANCE;
            case EGenre::ROMANCE:       return EImageBaseType::FORMAL;
            case EGenre::BURLESQUE:     return EImageBaseType::STRIP;
            case EGenre::TABLEAUX:      return EImageBaseType::NUDE;
            case EGenre::BACCHANALIA:   return EImageBaseType::VAGINAL;
            case EGenre::BOUDOIR:       return EImageBaseType::VAGINAL;
        }
        return EImageBaseType::PROFILE;
    }

    /**
     * The actress rehearses the next play by day and plays the current one at night, if she is cast in them (or
     * stands by as the understudy). How well she plays depends on the genre: Actress.xml has a `Role` element with
     * the performance of each genre. She is asked for the intensity of the genre she plays.
     */
    class ActressJob : public cTheatreJob {
    public:
        ActressJob() : cTheatreJob(JOB_ACTRESS, "Actress.xml") {}

        double role_performance(const sGirl& girl, EGenre genre, bool estimate) const {
            const auto index = static_cast<std::size_t>(genre);
            const cJobPerformance& data = m_HasRole[index] ? m_Roles[index] : m_PerformanceData;
            return data.eval(girl, estimate);
        }

        double GetPerformance(const sGirl& girl, bool estimate) const override {
            if (const sPlay* play = play_of(girl)) return role_performance(girl, play->Genre, estimate);
            return cBasicJob::GetPerformance(girl, estimate);
        }

        willingness::sDemand demand_for(const sGirl& girl) const override {
            auto demand = m_Demand;
            if (const sPlay* play = play_of(girl)) {
                const auto role = theatre::role_demand(play->Genre);
                demand.Level = std::max(demand.Level, role.Level);
                demand.Primary = role.Primary;
                demand.Secondary = role.Secondary;
            }
            return demand;
        }

        bool has_work(cGirlShift& shift, sTheatre& theatre) const override {
            const sPlay* play = shift.is_night_shift() ? theatre.playing() : theatre.next();
            return play && play->in_cast(shift.girl().GetID());
        }

        void DoWork(cGirlShift& shift) const override {
            auto& theatre = cTheatreJob::theatre(shift);
            auto& girl = shift.girl();
            const bool night = shift.is_night_shift();
            const sPlay& play = night ? *theatre.playing() : *theatre.next();
            const int role = play.role_of(girl.GetID());
            const std::string part = role == 0 ? "the lead" : (role > 0 ? "a role" : "the understudy");

            if (!night) {
                theatre.record_rehearsal(girl);
                shift.add_text("rehearsal", {{"play", play.Title}, {"part", part}});
                shift.data().EventImage = EImageBaseType::PROFILE;
                return;
            }

            theatre.record_role(girl, std::max(0, shift.performance()));
            if (role < 0) {
                shift.add_text("understudy", {{"play", play.Title}});
                shift.data().EventImage = EImageBaseType::PROFILE;
                return;
            }
            if (heroplay::conjures(girl)) theatre.record_light(girl, heroplay::CONJURED);
            shift.add_text(std::string("show.") + play.info().Key, {{"play", play.Title}, {"part", part}});
            shift.add_literal(" ");
            add_performance_text(shift);
            shift.data().EventImage = image_of(play.Genre);
        }

    protected:
        /// She learns what the genre of her play asks (stage 4d): the skill that counts most for its roles quickly,
        /// the others slowly, by day at the rehearsals and at night on the stage.
        std::vector<sPractice> shift_practice(cGirlShift& shift) const override {
            const sPlay* play = play_of(shift.girl());
            return play ? m_Practice[static_cast<std::size_t>(play->Genre)] : std::vector<sPractice>{};
        }

        void load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) override {
            cBasicJob::load_from_xml_internal(source, file_name);
            for (const auto& el : IterateChildElements(source, "Role")) {
                const char* key = el.Attribute("Genre");
                const theatre::sGenre* genre = key ? theatre::genre_by_key(key) : nullptr;
                if (!genre) {
                    g_LogFile.error("theatre", "Unknown genre '", key ? key : "", "' of a role in ", file_name);
                    continue;
                }
                const auto index = static_cast<std::size_t>(genre->Genre);
                m_Roles[index].load(el, "job." + file_name + "." + key);
                m_Practice[index] = practice::load(el);
                m_HasRole[index] = true;
            }
        }

    private:
        /// The play she works in this shift of her theatre (by day the next, at night the current one), else the
        /// other play she is cast in.
        static const sPlay* play_of(const sGirl& girl) {
            sTheatre* theatre = theatre_of(girl);
            if (!theatre) return nullptr;
            const bool night = theatre->night_shift();
            const sPlay* first = night ? theatre->current() : theatre->next();
            const sPlay* second = night ? theatre->next() : theatre->current();
            if (first && first->in_cast(girl.GetID())) return first;
            if (second && second->in_cast(girl.GetID())) return second;
            return nullptr;
        }

        std::array<cJobPerformance, theatre::NUM_GENRES> m_Roles;
        std::array<std::vector<sPractice>, theatre::NUM_GENRES> m_Practice;   ///< what a role of the genre teaches
        std::array<bool, theatre::NUM_GENRES> m_HasRole = {};
    };
}

double theatre_role_performance(const sGirl& girl, theatre::EGenre genre, bool estimate) {
    const auto* job = dynamic_cast<const ActressJob*>(g_Game->job_manager().get_job(JOB_ACTRESS));
    return job ? job->role_performance(girl, genre, estimate) : 0;
}

void RegisterTheatreJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<DirectorJob>());
    mgr.register_job(std::make_unique<HeraldJob>());
    mgr.register_job(std::make_unique<LightingJob>());
    mgr.register_job(std::make_unique<StagehandJob>());
    mgr.register_job(std::make_unique<ActressJob>());
}
