/*
 * Copyright 2019-2023, The Pink Petal Development Team.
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


#include "cSimpleJob.h"
#include "JobData.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "xml/util.h"
#include "buildings/cBuilding.h"
#include <algorithm>
#include <sstream>

void cSimpleJob::DoWork(cGirlShift& shift) const
{
    if(has_text("work")) {
        shift.add_text("work");
        shift.add_literal("\n\n");
    }

    JobProcessing(shift.girl(), shift);
    // stage 2a: say when there were too few customers for the girls on this job
    if (m_Capacity > 0 && m_IncomeBase > 0) {
        double share = capacity_share(shift);
        if (share < 0.95) {
            int girls = std::max(1, shift.building().num_girls_on_job(job(), shift.is_night_shift()));
            std::stringstream note;
            note << "\nOnly " << shift.building().shift_customers() << " customers came this shift";
            if (girls > 1) note << ", to be shared by " << girls << " girls on this job";
            note << ": " << (m_Regulars > 0 ? "with her regulars, she" : "she") << " had work for " << int(share * 100 + 0.5)
                 << "% of what she can handle ("
                 << m_Capacity << " customers), and earned that much less.\n";
            shift.add_literal(note.str());
        }
    }
    if(!shift.data().EventMessage.str().empty()) {
        shift.generate_event();
    }
}

cSimpleJob::cSimpleJob(JOBS job, const char* xml) : cBasicJob(job, xml) {
}

void cSimpleJob::gain_fame(cGirlShift& shift, int fame) const {
    if (shift.girl().fame() < 10 && shift.performance() >= 70)     { fame += 1; }
    if (shift.girl().fame() < 20 && shift.performance() >= 100)    { fame += 1; }
    if (shift.girl().fame() < 40 && shift.performance() >= 145)    { fame += 1; }
    if (shift.girl().fame() < 60 && shift.performance() >= 185)    { fame += 1; }
    shift.girl().fame(fame);
}

void cSimpleJob::load_from_xml_callback(const tinyxml2::XMLElement& job_element) {
    auto wages = job_element.FirstChildElement("WageFunction");
    if(wages) {
        m_PerformanceToEarnings = LoadLinearFunction(*wages, "Performance", "Wages");
    }
    if(auto* income_el = job_element.FirstChildElement("Income")) {
        m_IncomeBase = income_el->IntAttribute("Base", 0);
        m_Capacity = income_el->IntAttribute("Capacity", 0);
        m_Regulars = income_el->IntAttribute("Regulars", 0);
    }
}

double cSimpleJob::capacity_share(const cGirlShift& shift) const {
    if (m_Capacity <= 0) return 1.0;
    int customers = shift.building().shift_customers();
    if (customers < 0) return 1.0;
    int girls = std::max(1, shift.building().num_girls_on_job(job(), shift.is_night_shift()));
    const double share = std::min(1.0, double(customers) / double(m_Capacity * girls));
    return std::max(share, m_Regulars / 100.0);
}

int cSimpleJob::performance_income(const cGirlShift& shift) const {
    return static_cast<int>(income::shift_income(m_IncomeBase, shift.performance()) * capacity_share(shift));
}
