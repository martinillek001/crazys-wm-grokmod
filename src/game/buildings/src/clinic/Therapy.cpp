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

#include "jobs/Treatment.h"
#include "jobs/cJobManager.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include <sstream>
#include <utility>
#include "character/predicates.h"
#include "traits/ITraitsManager.h"
#include "IGame.h"
#include "cGirlGangFight.h"
#include "buildings/cBuildingManager.h"
#include "xml/getattr.h"
#include "xml/util.h"
#include "cClinic.h"
#include "cGold.h"
#include <string>

extern const char* const CounselingInteractionId;


class TherapyJob : public cTreatmentJob {
public:
    explicit TherapyJob(std::string xml_file) : cTreatmentJob(std::move(xml_file)) {
    }

    void DoWork(cGirlShift& shift) const override;
    int price() const override { return Price; }
    int weeks(const sGirl& girl, bool nurses) const override { return Duration; }
protected:
    // common data
    std::string TreatmentName;     //!< Therapy or Rehab
    int         Duration;          //!< How many days until finished.
    int         BasicFightChance;  //!< Chance to fight with the counselor
    int         SuccessBonus;      //!< Bonus for enjoyment and happiness once therapy was a success
    int         Price = 0;         //!< paid once, when the therapy starts (stage 2a, like the operations)

    bool CheckCanWork(cGirlShift& girl) const override;
    bool pay_for_treatment(cGirlShift& shift) const override;
    void HandleWorkImpossible(cGirlShift& shift) const override;

    virtual void FightEvent(cGirlShift& shift, sGirl& counselor) const;
    virtual void OnFinish(sGirl& girl) const {}

    const char* specific_config_element() const override { return "Therapy"; }
    void load_from_xml_callback(const tinyxml2::XMLElement& job_element) override;
    double GetPerformance(const sGirl& girl, bool estimate) const override;
};

struct Rehab : public TherapyJob {
    using TherapyJob::TherapyJob;
    void OnFinish(sGirl& girl) const override;
};

struct AngerManagement : public TherapyJob {
    using TherapyJob::TherapyJob;
    void FightEvent(cGirlShift& shift, sGirl& counselor) const override;
};


void TherapyJob::load_from_xml_callback(const tinyxml2::XMLElement& job_element) {
    Duration = GetIntAttribute(job_element, "Duration");
    BasicFightChance = GetIntAttribute(job_element, "FightChance");
    TreatmentName = GetStringAttribute(job_element, "Title");
    SuccessBonus = GetIntAttribute(job_element, "SuccessBonus");
    Price = job_element.IntAttribute("Price", 0);
}

bool TherapyJob::pay_for_treatment(cGirlShift& shift) const {
    if (Price <= 0) return true;
    if (g_Game->gold().item_cost(Price)) {
        shift.add_literal("You paid " + std::to_string(Price) + " gold for the " + TreatmentName + ".\n");
        return true;
    }
    shift.add_literal("You cannot afford the " + TreatmentName + " (" + std::to_string(Price) + " gold).");
    return false;
}

void TherapyJob::DoWork(cGirlShift& shift) const {
    sGirl* counselor = shift.request_interaction(CounselingInteractionId);
    auto& girl = shift.girl();

    // Each counselor takes two patients per shift. A patient for whom none is left this shift waits
    // (no progress), but stays in therapy.
    if (!counselor) {
        shift.add_text("no-counselor");
        shift.data().EventType = EVENT_WARNING;
        shift.set_image(EImageBaseType::PROFILE);
        shift.generate_event();
        return;
    }

    // TODO disobey check based on happiness, tiredness, and obedience
    const bool fought = shift.chance(BasicFightChance);
    if (fought)
    {
        FightEvent(shift, *counselor);
    }
    shift.add_line("therapy"),
            shift.add_literal("\n");

    int enjoy = 0;
    auto msgtype = shift.is_night_shift() ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT;

    // a fight costs her the day's progress, as its message says
    if (!shift.is_night_shift() && !fought) {
        girl.make_treatment_progress(shift.uniform(90, 110) / Duration);
    }

    girl.happiness(shift.uniform(-20, 10));
    girl.spirit(shift.uniform(-5, 5));

    if (girl.health() < 1)
    {
        shift.add_text("death");
        msgtype = EVENT_DANGER;
    }

    if (girl.get_treatment_progress() >= 100 && shift.is_night_shift())
    {
        enjoy += shift.uniform(0, SuccessBonus);
        girl.enjoyment(EActivity::SOCIAL, shift.uniform(-2, 4));    // `J` She may want to help others with their problems
        girl.happiness(shift.uniform(0, SuccessBonus));

        shift.data().EventMessage << "The " << TreatmentName << " is a success.\n";
        msgtype = EVENT_GOODNEWS;

        on_complete_treatment(shift);

        OnFinish(girl);
        // the next one starts from the beginning, and is paid
        girl.finish_treatment();

        shift.data().EventMessage << "\n";
        shift.add_text("release");
        girl.FullJobReset(JOB_RESTING);
    }
    else
    {
        // add_literal fills in ${progress}; written straight into the message, the pattern was unknown later on
        // and the error stopped the rest of the centre's shift
        shift.add_literal("The " + TreatmentName + " is in progress (${progress}).");
    }

    // Improve girl
    shift.set_image(EImageBaseType::PROFILE);
    shift.data().EventType = msgtype;
    shift.generate_event();
}

void TherapyJob::FightEvent(cGirlShift& shift, sGirl& counselor) const {
    shift.add_literal("${name} fought with her counselor and did not make any progress this week.");
    shift.data().EventImage = EImageBaseType::REFUSE;
    shift.data().EventType = EVENT_NOWORK;
    shift.generate_event();
    if (shift.is_night_shift()) {
        shift.girl().make_treatment_progress(-shift.uniform(10, 20));
    }
}

double TherapyJob::GetPerformance(const sGirl& girl, bool estimate) const {
    if(!has_valid_effect(girl)) return -1000;
    return 1000;
}

bool TherapyJob::CheckCanWork(cGirlShift& shift) const {
    // This runs before the shift, when the counselors have not provided their sessions yet
    // (they do so in the produce phase), so count the counselors assigned to this shift instead.
    if (shift.building().num_girls_on_job(JOB_COUNSELOR, shift.is_night_shift()) == 0)
    {
        shift.add_text("no-counselor");
        shift.data().EventType = EVENT_WARNING;
        shift.data().EventImage = EImageBaseType::PROFILE;
        shift.generate_event();
        return false;
    }

    return true;
}

void TherapyJob::HandleWorkImpossible(cGirlShift& shift) const {
    shift.add_literal(" She was sent to the waiting room.\n");
    shift.data().EventType = EVENT_WARNING;
    shift.data().EventImage = EImageBaseType::PROFILE;
    shift.generate_event();
    shift.girl().FullJobReset(JOB_RESTING);
}

void AngerManagement::FightEvent(cGirlShift& shift, sGirl& counselor) const {
    auto& girl = shift.girl();
    girl.make_treatment_progress(-shift.uniform(10, 20));
    if (shift.chance(10))
    {
        bool runaway = false;
        shift.data().EventMessage << "\n \n${name} fought hard with her counselor " << counselor.FullName();
        /// TODO Gangs and Security
        auto winner = GirlFightsGirl(counselor, girl);
        if (winner != EFightResult::VICTORY)    // the patient won
        {
            shift.data().EventMessage << " and won.\n \n";
            girl.enjoyment(EActivity::FIGHTING, 5);
            counselor.enjoyment(EActivity::SOCIAL, -5);
            counselor.enjoyment(EActivity::FIGHTING, -2);

            if (shift.chance(10))    // and ran away
            {
                std::stringstream smess;
                smess << girl.FullName() << " fought with her counselor and ran away.\nSend your goons after her to attempt recapture.\nShe will escape for good after 6 weeks.\n";
                g_Game->push_message(smess.str(), COLOR_WARNING);
                girl.run_away();
                return;
            }
        }
        else    // the counselor won
        {
            shift.add_literal(" and lost.\n \n");
            girl.enjoyment(EActivity::SOCIAL, -1);
            girl.enjoyment(EActivity::FIGHTING, -5);
            counselor.enjoyment(EActivity::SOCIAL, -2);
            counselor.enjoyment(EActivity::FIGHTING, 2);
        }
        std::stringstream ssc;
        ssc << "${name} had to defend herself from " << girl.FullName() << " who she was counseling.\n";
        counselor.AddMessage(ssc.str(), EImageBaseType::COMBAT, EVENT_WARNING);
    }
    else
    {
        shift.add_literal("${name} fought with her counselor and did not make any progress this week.");
    }
    shift.data().EventType = EVENT_NOWORK;
    shift.data().EventImage = EImageBaseType::PROFILE;
    shift.generate_event();
}

void Rehab::OnFinish(sGirl& girl) const {
    girl.add_temporary_trait(traits::FORMER_ADDICT, 40);
}

void RegisterTherapyJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<AngerManagement>("AngerManagement.xml"));
    mgr.register_job(std::make_unique<TherapyJob>("ExtremeTherapy.xml"));
    mgr.register_job(std::make_unique<TherapyJob>("Therapy.xml"));
    mgr.register_job(std::make_unique<Rehab>("Rehab.xml"));
}
