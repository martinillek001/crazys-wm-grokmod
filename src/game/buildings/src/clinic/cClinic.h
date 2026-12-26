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
    void OnEndShift(bool is_night) override;

    /// How many townsfolk come to the nurses in a shift: a third of the guests of its district, more for each doctor on
    /// duty (up to MAX_DOCTORS) and for the fame of the doctors and nurses.
    int patients_per_shift(bool is_night) const;
    /// A nurse asks for patients: she gets as many of those who are left in this shift.
    int take_patients(int wanted, bool is_night);

    static constexpr int PATIENTS_PER_DOCTOR = 15;
    static constexpr int MAX_DOCTORS = 4;
private:
    int m_PatientsLeft = -1;        ///< of the running shift; -1 before the first nurse asks
    int m_PatientsMissing = 0;      ///< how many more the nurses had time for
};

#endif  /* __CCLINIC_H */
