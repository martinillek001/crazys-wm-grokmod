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

#pragma once

#ifndef __CCLINIC_H
#define __CCLINIC_H

#include <memory>
#include <vector>
#include "ArenaPatients.h"
#include "buildings/cBuilding.h"

// defines a single clinic
struct sClinic : public cBuilding
{
    sClinic();
    ~sClinic() override;

    std::string meet_no_luck() const override;

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    bool handle_back_to_work(sGirl& girl, std::stringstream& ss, bool is_night) override;
    bool handle_resting_girl(sGirl& girl, bool is_night, bool has_matron, std::stringstream& ss) override;
    void OnShiftPrepared(bool is_night) override;
    void OnEndShift(bool is_night) override;

    void OnEndWeek() override;

    void save_xml(tinyxml2::XMLElement& root) const override;
    void load_xml(const tinyxml2::XMLElement& root) override;

    /// The wounded fighters of the arena (ArenaPatients.h).
    patients::sWard& ward() { return m_Ward; }

    /// How many townsfolk come to the nurses in a shift. The clinic is there for the player's girls, so only a few
    /// come: TOWN_PATIENTS, and up to 5 more for the fame of the doctors and nurses.
    int patients_per_shift(bool is_night) const;
    /// A nurse asks for patients: she gets as many of those who are left in this shift.
    int take_patients(int wanted, bool is_night);

    static constexpr int TOWN_PATIENTS = 5;

    /// The rounds: what the nurses have left of their care after the treatments of a shift goes to the player's girls in
    /// all buildings at the end of the week, the worst off first. A visit costs CARE_PER_VISIT points of basic care.
    static constexpr int CARE_PER_VISIT = 2;
    static constexpr int MAX_VISITS = 2;            ///< a week, for each girl
    static constexpr int VISIT_HEALTH = 10;
    static constexpr int VISIT_TIREDNESS = 10;
    /// Each shift of a doctor is one visit to a sick girl, who may be cured of all but AIDS. The medicine costs half of
    /// what the treatment in the clinic does, and only if it helps.
    static constexpr int MEDICINE_PRICE = 75;
    static int cure_chance(double performance);

    /// The doctor of the town, for a clinic whose girls cannot be doctors yet: one patient a shift and, each
    /// week, a visit to a sick girl and TOWN_DOCTOR_VISITS to the worst off, as a nurse makes them. A girl of yours costs
    /// no fee, takes PATIENTS_PER_DOCTOR and visits a sick girl each shift.
    static constexpr int TOWN_DOCTOR_FEE = 200;
    static constexpr int TOWN_DOCTOR_PERFORMANCE = 120;
    static constexpr int TOWN_DOCTOR_VISITS = 8;
    static constexpr int PATIENTS_PER_DOCTOR = 2;
private:
    std::shared_ptr<sGirl> m_Hired;     ///< the doctor of the town while she works here; not one of the player's girls
    bool m_HiredCame = false;           ///< this week
    bool m_HiredUnpaid = false;         ///< this week: the player could not pay her
    int m_CareLeft = 0;             ///< of the week, for the rounds
    patients::sWard m_Ward;
    std::vector<int> m_DoctorRounds;    ///< of the week: the chance to cure of each visit
    int m_PatientsLeft = -1;        ///< of the running shift; -1 before the first nurse asks
    int m_PatientsMissing = 0;      ///< how many more the nurses had time for
};

#endif  /* __CCLINIC_H */
