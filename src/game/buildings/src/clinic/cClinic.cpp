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
#include "cClinic.h"
#include "Treatments.h"
#include "cGangs.h"
#include "IGame.h"
#include "jobs/cJobManager.h"
#include "utils/algorithms.hpp"
#include "character/predicates.h"
#include "events.h"
#include "cGirls.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "jobs/IBuildingShift.h"
#include "character/sGirl.h"
#include <algorithm>
#include <map>
#include <string>


extern cRng    g_Dice;

namespace settings {
    extern const char* WORLD_ENCOUNTER_UNIQUE_CLINIC;
}

extern const char* const CarePointsBasicId = "CarePointsBasic";
extern const char* const CarePointsGoodId = "CarePointsGood";
extern const char* const DoctorInteractionId = "DoctorInteraction";
extern const char* const CounselingInteractionId = "CounselingInteraction";

// // ----- Strut sClinic Create / destroy
sClinic::sClinic() : cBuilding(BuildingType::CLINIC, "Clinic")
{
    m_FirstJob = JOB_COUNSELOR;     // stage 2a: the counselor and the therapies moved here from the centre
    m_LastJob = JOB_JANITOR;
    m_MatronJob = JOB_CHAIRMAN;
    m_MeetGirlData.Spawn = SpawnReason::CLINIC;
    m_MeetGirlData.Event = events::GIRL_MEET_CLINIC;
    m_MeetGirlData.UniqueChanceSetting = settings::WORLD_ENCOUNTER_UNIQUE_CLINIC;

    declare_resource(CarePointsBasicId);
    declare_resource(CarePointsGoodId);
    declare_interaction(DoctorInteractionId);
    declare_interaction(CounselingInteractionId);
}

sClinic::~sClinic()    = default;

    //  Finally, treat external patients. This depends on how many treatment points and free doctors we still have
    /*
    while(sGirl* doc = RequestInteraction(DoctorInteractionId)) {
        auto perf = doc->job_performance(JOB_DOCTOR, false);
        std::stringstream message;
        int earnings = 0;
        if(perf < 150) {
            // only let her work on simple surgeries
            int difficulty = g_Dice.in_range(25, 50 + perf / 2);
            // botched surgery
            if(difficulty > perf && g_Dice.percent(25)) {
                message << "${name} tried to perform a simple surgery, but she botched the job. ";
                if(TryConsumeResource(CarePointsGoodId, 4)) {
                    message << "Thankfully, your highly qualified nurses could prevent the worst.";
                } else {
                    message << "Her patient is now permanently crippled, and you had to pay them 500 gold as compensation.";
                    earnings = -500;
                }
            } else {
                earnings = 50 + perf/2 + ConsumeResource(CarePointsBasicId, 3) * 10;
                message << "${name} performed a simple surgery on an external patient, earning you " << earnings << " gold";
            }
        } else {
            // OK, high possibly high quality surgery
            if(!TryConsumeResource(CarePointsBasicId, 3)) {
                // Not enough nurses, we can only do the simple stuff
                earnings = 125 + ConsumeResource(CarePointsBasicId, 3) * 10;
                message << "${name} performed a simple surgery on an external patient, earning you " << earnings << " gold";
            } else {
                if (g_Dice.percent(25) && g_Dice.in_range(0, perf) < 100) {
                    message << "${name} performed a highly complicated surgery, which unfortunately wasn't successful.";
                } else {
                    earnings = 75 + perf / 2 + ConsumeResource(CarePointsBasicId, 4) * 12;
                    message << "${name} successfully performed a highly complicated surgery. The grateful family pays you "
                            << earnings << " gold";
                }
            }
        }
        doc->AddMessage(message.str(), EBaseImage::NURSE, is_night ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);
        doc->m_Pay += earnings;
    }

    IterateGirls(is_night, {JOB_DOCTOR},
     [&](sGirl& girl) {
         bool refused = is_night ? girl.m_Refused_To_Work_Night : girl.m_Refused_To_Work_Day;

         CalculatePay(girl, girl.get_job(is_night));
         int totalPay  = girl.m_Pay;
         int totalTips = girl.m_Tips;

         // Summary Messages
         if (refused)
         {
             girl.AddMessage("${name} refused to work so she made no money.", EBaseImage::PROFILE, EVENT_SUMMARY);
         }
         else
         {
             girl.AddMessage(g_Game->job_manager().GirlPaymentText(this, girl, totalTips, totalPay, totalTips + totalPay, is_night),
                             EBaseImage::PROFILE, EVENT_SUMMARY);
         }
     });
*/

int sClinic::patients_per_shift(bool is_night) const {
    int staff = 0, fame = 0;
    girls().visit([&](const sGirl& girl) {
        const JOBS job = girl.get_job(is_night);
        if (job != JOB_DOCTOR && job != JOB_NURSE) return;
        ++staff;
        fame += girl.fame();
    });
    if (staff > 0) fame /= staff;
    return TOWN_PATIENTS + fame / 20;
}

int sClinic::cure_chance(double performance) {
    return std::max(20, std::min(90, (int)performance / 3));
}

void sClinic::save_xml(tinyxml2::XMLElement& root) const {
    cBuilding::save_xml(root);
    m_Ward.save(root);
}

void sClinic::load_xml(const tinyxml2::XMLElement& root) {
    cBuilding::load_xml(root);
    m_Ward.load(root);
}

void sClinic::OnEndWeek() {
    // the wounded of the arena before the rounds
    m_CareLeft = patients::week(*this, m_CareLeft);
    std::vector<sGirl*> patients;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) { if (!girl.is_dead()) patients.push_back(&girl); });
    }

    // the doctors
    int cured = 0, failed = 0;
    for (const int chance : m_DoctorRounds) {
        const auto sick = std::find_if(patients.begin(), patients.end(), [](const sGirl* girl) {
            return has_disease(*girl) && !girl->has_active_trait(traits::AIDS);
        });
        if (sick == patients.end() || !g_Game->gold().afford(MEDICINE_PRICE)) break;
        if (!g_Dice.percent(chance)) {
            ++failed;
            continue;
        }
        g_Game->gold().consumable_cost(MEDICINE_PRICE);
        for (const char* disease : {traits::HERPES, traits::CHLAMYDIA, traits::SYPHILIS}) (*sick)->lose_trait(disease);
        (*sick)->AddMessage("A doctor of your clinic visited ${name} and cured her. The medicine cost " +
                            std::to_string(MEDICINE_PRICE) + " gold.", EImageBaseType::NURSE, EVENT_GOODNEWS);
        ++cured;
        // a disease the medicine does not reach is for the treatment in the clinic
        if (has_disease(**sick)) patients.erase(sick);
    }

    // the nurses: the worst off first, each at most MAX_VISITS times
    int visits = m_CareLeft / CARE_PER_VISIT, helped = 0;
    const auto need = [](const sGirl* girl) { return 100 - girl->health() + girl->tiredness(); };
    std::stable_sort(patients.begin(), patients.end(), [&](const sGirl* a, const sGirl* b) { return need(a) > need(b); });
    for (sGirl* girl : patients) {
        // she would recover on her own
        if (visits <= 0 || need(girl) < VISIT_HEALTH + VISIT_TIREDNESS) break;
        const int times = std::min({visits, MAX_VISITS, need(girl) / (VISIT_HEALTH + VISIT_TIREDNESS)});
        visits -= times;
        girl->upd_base_stat(STAT_HEALTH, times * VISIT_HEALTH, false);
        const int tired = girl->tiredness();
        girl->upd_base_stat(STAT_TIREDNESS, -times * VISIT_TIREDNESS, false);
        m_Given.Tiredness += tired - girl->tiredness();
        ++helped;
    }

    m_Given.Girls = helped;
    m_Given.Cured = cured;

    if (m_HiredCame) {
        AddMessage("The doctor of the town worked in your clinic for " + std::to_string(TOWN_DOCTOR_FEE) + " gold this week.",
                   EEventType::EVENT_BUILDING);
    } else if (m_HiredUnpaid) {
        AddMessage("The doctor of the town did not come: you could not pay her " + std::to_string(TOWN_DOCTOR_FEE) +
                   " gold.", EEventType::EVENT_WARNING);
    }
    m_HiredCame = m_HiredUnpaid = false;

    if (m_CareLeft > 0 || !m_DoctorRounds.empty()) {
        std::string text = "The rounds of your clinic: ";
        text += helped == 0 ? "none of your girls needed care" : "it cared for " + std::to_string(helped) +
                (helped == 1 ? " girl" : " girls") + " in your buildings (up to +" +
                std::to_string(MAX_VISITS * VISIT_HEALTH) + " health and -" +
                std::to_string(MAX_VISITS * VISIT_TIREDNESS) + " tiredness each)";
        if (cured > 0) text += ", and the doctors cured " + std::to_string(cured) + (cured == 1 ? " disease" : " diseases");
        else if (failed > 0) text += ", and the doctors have not cured a sick girl yet";
        text += ".";
        AddMessage(text, EEventType::EVENT_BUILDING);
    }
    m_CareLeft = 0;
    m_DoctorRounds.clear();
}

void sClinic::OnShiftPrepared(bool is_night) {
    if (!town_doctor() || num_girls_on_job(JOB_DOCTOR, is_night) > 0) return;
    if (!m_HiredCame) {
        if (!g_Game->gold().afford(TOWN_DOCTOR_FEE)) {
            m_HiredUnpaid = true;
            return;
        }
        m_HiredCame = true;
        m_Finance.clinic_costs(TOWN_DOCTOR_FEE);
        m_DoctorRounds.push_back(cure_chance(TOWN_DOCTOR_PERFORMANCE));
        m_CareLeft += TOWN_DOCTOR_VISITS * CARE_PER_VISIT;
    }
    if (!m_Hired) {
        m_Hired = std::make_shared<sGirl>(false);
        m_Hired->SetName("Agnes", "", "Thornbury");
    }
    running_shift().ProvideInteraction(DoctorInteractionId, m_Hired.get(), 1);
}

int sClinic::take_patients(int wanted, bool is_night) {
    if (m_PatientsLeft < 0) m_PatientsLeft = patients_per_shift(is_night);
    const int taken = std::max(0, std::min(wanted, m_PatientsLeft));
    m_PatientsLeft -= taken;
    m_PatientsMissing += std::max(0, wanted) - taken;
    return taken;
}

void sClinic::OnEndShift(bool is_night) {
    if (m_PatientsLeft >= 0) {
        const int came = patients_per_shift(is_night);
        std::string text = std::to_string(came) + " townsfolk came to your nurses";
        if (m_PatientsMissing > 0) {
            text += "; that is all who come. The rest of their time is for your own girls.";
        } else if (m_PatientsLeft > 0) {
            text += "; " + std::to_string(m_PatientsLeft) + " of them left untreated, because the nurses had no time.";
        } else {
            text += ".";
        }
        AddMessage(text, EEventType::EVENT_BUILDING);
    }
    m_PatientsLeft = -1;
    m_PatientsMissing = 0;

    int total_doctor_actions = shift().GetInteractionConsumed(DoctorInteractionId);
    int possible_doctor_actions = shift().GetInteractionProvided(DoctorInteractionId);

    if(total_doctor_actions > possible_doctor_actions) {
        std::stringstream msg;
        msg << "You tried to get " << total_doctor_actions << " girls treated, but doctors could only take care of " << possible_doctor_actions << ".\n";
        AddMessage(msg.str(), EEventType::EVENT_WARNING);
    } else if(possible_doctor_actions > 0) {
        std::stringstream msg;
        msg << "Your clinic has enough doctors for " << possible_doctor_actions << " patients. This week you requested treatment for " << total_doctor_actions << " girls.\n";
        AddMessage(msg.str(), EEventType::EVENT_BUILDING);
    }

    // the rounds of the week, see OnEndWeek: the other buildings run at the same time as this one
    m_CareLeft += running_shift().ConsumeResource(CarePointsBasicId, running_shift().GetResourceAmount(CarePointsBasicId));
    IterateGirls(is_night, {JOB_DOCTOR}, [&](sGirl& doctor) {
        const bool refused = is_night ? doctor.m_Refused_To_Work_Night : doctor.m_Refused_To_Work_Day;
        if (!refused) m_DoctorRounds.push_back(cure_chance(doctor.job_performance(JOB_DOCTOR, false)));
    });

    // stage 2a: a doctor with no patient of yours treats the townsfolk, for 20 to 40 gold a patient, more the better
    // she is, so that the clinic is not only a cost
    int townsfolk = 0, fees = 0;
    std::map<sGirl*, std::pair<int, int>> by_doctor;    // her townsfolk and fees
    while (sGirl* doctor = running_shift().RequestInteraction(DoctorInteractionId)) {
        if (doctor == m_Hired.get()) continue;          // she is paid for your girls only
        int performance = doctor->job_performance(JOB_DOCTOR, false);
        int fee = std::max(20, std::min(40, 20 + performance / 10 + g_Dice % 6));
        ++by_doctor[doctor].first;
        by_doctor[doctor].second += fee;
        ++townsfolk;
        fees += fee;
    }
    for (const auto& [doctor, work] : by_doctor) {
        doctor->AddMessage("${name} had time left after your girls this shift, so she treated " +
                           std::to_string(work.first) + " of the townsfolk and earned the clinic " +
                           std::to_string(work.second) + " gold.", EImageBaseType::PROFILE,
                           is_night ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);
    }
    if (townsfolk > 0) {
        m_Finance.clinic_income(fees);
        AddMessage("Your doctors treated " + std::to_string(townsfolk) + " townsfolk for " + std::to_string(fees) +
                   " gold.", EEventType::EVENT_BUILDING);
    }
}

void sClinic::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    std::stringstream& ss = message;
    // if they have no job at all, assign them a job
    ss << "The Chairman assigns " << target.FullName() << " to ";
    if (target.has_active_trait(traits::AIDS))                                        // anyone with AIDS
    {
        target.m_DayJob = target.m_NightJob = JOB_CUREDISEASES;        //  needs to get it treated right away
        ss << "get her AIDS treated right away.";
    }
    else if ((target.is_free() &&                                        // assign any free girl
             (target.intelligence() > 70 && target.medicine() > 70))    // who is well qualified
             || (num_girls_on_job(JOB_DOCTOR, is_night) < 1 &&            // or if there are no doctors yet
                 target.intelligence() >= 50 && target.medicine() >= 50))    // assign anyone who qualifies
    {
        target.m_DayJob = target.m_NightJob = JOB_DOCTOR;            // as a Doctor
        ss << "work as a Doctor.";
    }
    else if (num_girls_on_job(JOB_NURSE, is_night) < 1 &&          // make sure there is at least 1 Nurse
             g_Game->job_manager().get_job(JOB_NURSE)->IsJobValid(target, is_night))    // who knows enough medicine
    {
        target.m_DayJob = target.m_NightJob = JOB_NURSE;
        ss << "work as a Nurse.";
    }
    else if (has_disease(target))                                    // treat anyone with a disease
    {
        target.m_DayJob = target.m_NightJob = JOB_CUREDISEASES;
        std::vector<const char*> diseases;
        if (target.has_active_trait(traits::HERPES))          diseases.emplace_back(traits::HERPES);
        if (target.has_active_trait(traits::CHLAMYDIA))       diseases.emplace_back(traits::CHLAMYDIA);
        if (target.has_active_trait(traits::SYPHILIS))        diseases.emplace_back(traits::SYPHILIS);
        if (target.has_active_trait(traits::AIDS))            diseases.emplace_back(traits::AIDS);
        int numdiseases = diseases.size();
        ss << "get her " << (numdiseases > 1 ? "diseases" : diseases[0]) << " treated.";
    }
        // then make sure there is at least 1 Janitor and 1 Mechanic
    else if (num_girls_on_job(JOB_JANITOR, is_night) < 1)
    {
        target.m_DayJob = target.m_NightJob = JOB_JANITOR;
        ss << "work as a Janitor.";
    }
        // then add more of each job as numbers permit
    else if (target.medicine() > 30 && num_girls_on_job(JOB_NURSE, is_night) < num_girls() / 10)
    {
        target.m_DayJob = target.m_NightJob = JOB_NURSE;
        ss << "work as a Nurse.";
    }
    else if (num_girls_on_job(JOB_JANITOR, is_night) < num_girls() / 20)
    {
        target.m_DayJob = target.m_NightJob = JOB_JANITOR;
        ss << "work as a Janitor.";
    }
    else    // assign anyone else to Internship
    {
        target.m_DayJob = target.m_NightJob = JOB_INTERN;
        ss << "work as an Intern.";
    }
}

bool sClinic::handle_back_to_work(sGirl& girl, std::stringstream& ss, bool is_night)
{
    JOBS firstjob = JOB_GETHEALING;
    JOBS lastjob = JOB_JANITOR;

    JOBS psw = (is_night ? girl.m_PrevNightJob : girl.m_PrevDayJob);
    bool backtowork = false;
    if (psw == JOB_DOCTOR || psw == JOB_NURSE || psw == JOB_INTERN)
    {
        if (girl.has_active_trait(traits::AIDS))
        {
            girl.m_DayJob = girl.m_NightJob = JOB_RESTING;
            ss << girl.FullName() << " could not go back to work as a";
            if (psw == JOB_DOCTOR)    ss << " Doctor";
            if (psw == JOB_NURSE)    ss << " Nurse";
            if (psw == JOB_INTERN)    ss << "n Intern";
            ss << " because she has AIDS. Instead ";
        }
        else if (psw == JOB_DOCTOR && girl.is_slave())
        {
            girl.m_DayJob = girl.m_NightJob = JOB_RESTING;
            ss << girl.FullName() << " could not go back to work as a Doctor because she is a slave. Instead ";
        }
        else if (psw == JOB_INTERN)        // intern is a part time job
        {
            girl.m_DayJob = girl.m_PrevDayJob;
            girl.m_NightJob = girl.m_PrevNightJob;
            backtowork = true;
        }
        else                            // the others are fulltime
        {
            girl.m_DayJob = girl.m_NightJob = psw;
            backtowork = true;
        }
    }
    else if (psw != JOB_RESTING && psw >= firstjob && psw<=lastjob && !treatments::is_treatment(psw))
    {    // if she had a previous job that shift, put her back to work.
        if (g_Game->job_manager().is_full_time(psw))
        {
            girl.m_DayJob = girl.m_NightJob = psw;
        }
        else if (is_night)    // checking night job
        {
            if (girl.m_DayJob == JOB_RESTING && girl.m_PrevDayJob != JOB_RESTING && girl.m_PrevDayJob != 255)
                girl.m_DayJob = girl.m_PrevDayJob;
            girl.m_NightJob = psw;
        }
        else                    // checking day job
        {
            girl.m_DayJob = psw;
            if (girl.m_NightJob == JOB_RESTING && girl.m_PrevNightJob != JOB_RESTING && girl.m_PrevNightJob != 255)
                girl.m_NightJob = girl.m_PrevNightJob;
        }
        backtowork = true;
    }
    if (backtowork)    ss << "The Chairman puts " << girl.FullName() << " back to work.\n";
    return true;
}

bool sClinic::handle_resting_girl(sGirl& girl, bool is_night, bool has_matron, std::stringstream& ss)
{
    if (has_matron && (girl.health() < 80 || girl.tiredness() > 20))    // if she is not healthy enough to go back to work
    {
        ss << "The Chairman admits " << girl.FullName() << " to get healed.\n";
        girl.m_DayJob = girl.m_NightJob = JOB_GETHEALING;
        return true;
    }
    else if ((girl.health() < 40 || girl.tiredness() > 60) && g_Dice.percent(girl.intelligence()))
    {
        ss << girl.FullName() << " checks herself in to get healed.\n";
        girl.m_DayJob = girl.m_NightJob = JOB_GETHEALING;
        return true;
    }
    return false;
}

std::string sClinic::meet_no_luck() const {
    return g_Dice.select_text(
            {
                "Your father once called this 'talent spotting' - "
                "and looking these girls over you see no talent for "
                "anything.",
                "The Clinic is quite not much going on here.",
                "Married. Married. Bodyguard. Already works for you. Married. "
                "Hideous. Not a woman. Married. Escorted. Married... "
                "Might as well go home, there's nothing happening here.",
                "It's not a bad life, if you can get paid for hanging in the "
                "clinic eyeing up the pretty girls that might be brought in."
                "Not a single decent prospect in the bunch of them. ",
                "You've walked and walked and walked, and the prettiest "
                "thing you've seen all day turned out not to be female. "
                "It's time to go home...",
                "When the weather is bad, the hunting is good. The cold brings "
                "in the sick. But nothing of note today. ",
                "There's a bit of skirt over there with a lovely "
                "figure, and had a face that was pretty, ninety "
                "years ago. Over yonder, a sweet young thing but she's "
                "got daddy's gold.  Looks like nothing to gain here today. "
            }
    );
}
