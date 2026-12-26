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

#pragma once

#ifndef __CBROTHEL_H
#define __CBROTHEL_H

#include "buildings/cBuilding.h"

// ---------------------------------------------------------------------------------------------------------------------

// defines a single brothel
struct sBrothel : public cBuilding
{
    explicit sBrothel();
    ~sBrothel() override;

    // currently unused for brothel
    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override {};

    bool runaway_check(sGirl& girl);

    void OnEndWeek() override;
    void OnShiftPrepared(bool is_night) override;
    void OnEndShift(bool is_night) override;

    /// the whores and the masseuse bring customers, the stripper and the barmaid fewer for each further girl
    sCustomerDraw customer_draw(JOBS job) const override;
    int shift_customers() const override { return m_ShiftCustomers; }
    /// the brothel's jobs, and the girl of a noble patron (only a patron's offer gives that job)
    /// not the beast carer: the farm looks after the beasts (an older save lets her rest)
    bool offers_job(JOBS job) const override {
        return job == JOB_PATRONMISTRESS || (job != JOB_BEASTCARER && cBuilding::offers_job(job));
    }

protected:
    int m_ShiftCustomers = 0;

    /// for the casino, which runs on the brothel's customers, matron, runaways and weekly report
    sBrothel(BuildingType type, std::string name);
};

#endif  /* __CBROTHEL_H */
