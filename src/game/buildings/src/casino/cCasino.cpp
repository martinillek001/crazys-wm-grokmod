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
#include "cCasino.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "IGame.h"

sCasino::sCasino() : sBrothel(BuildingType::CASINO, "Casino")
{
    m_FirstJob = JOB_CASINOMANAGER;
    m_LastJob = JOB_CASINOSTRIPPER;
    m_MatronJob = JOB_CASINOMANAGER;
}

bool sCasino::offers_job(JOBS job) const {
    // the casino has its own staff, and shares the cleaners, guards, advertisers and hosts with the brothel
    switch (job) {
        case JOB_RESTING:
        case JOB_CLEANING:
        case JOB_SECURITY:
        case JOB_ADVERTISING:
        case JOB_CUSTOMERSERVICE:
            return true;
        default:
            return job >= m_FirstJob && job <= m_LastJob;
    }
}

void sCasino::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    // the manager first fills the tables, then the bar, then the stage
    message << "The Casino Manager assigns " << target.FullName() << " to ";
    struct sStep { JOBS Job; int PerGirls; const char* Text; };
    static const sStep steps[] = {
            {JOB_CLEANING, 20, "clean the casino."},
            {JOB_DEALER, 4, "deal at the tables."},
            {JOB_BARMAID, 8, "work at the bar."},
            {JOB_WAITRESS, 8, "wait on the tables."},
            {JOB_ENTERTAINMENT, 10, "entertain the guests."},
    };
    for (const auto& step : steps) {
        if (num_girls_on_job(step.Job, is_night) < std::max(1, num_girls() / step.PerGirls)) {
            target.m_DayJob = target.m_NightJob = step.Job;
            message << step.Text;
            return;
        }
    }
    target.m_DayJob = target.m_NightJob = JOB_DEALER;
    message << "deal at the tables.";
}

cBuilding::sCustomerDraw sCasino::customer_draw(JOBS job) const {
    switch (job) {
        case JOB_DEALER:
            // stage 2c: playing on credit brings a fifth more players
            return {play_on_credit() ? 3.6 : 3.0, false};
        case JOB_BARMAID:
        case JOB_WAITRESS:
        case JOB_SINGER:
        case JOB_PIANO:
        case JOB_BARCOOK:
        case JOB_ENTERTAINMENT:
        case JOB_XXXENTERTAINMENT:
        case JOB_CASINOSTRIPPER:
            return {2.0, true};
        default:
            // the escort keeps one guest company, the manager and the support jobs bring none
            return {};
    }
}

namespace casino {
    double mood(const cBuilding& building, bool is_night) {
        if (building.type() != BuildingType::CASINO) return 1.0;
        int kinds = 0;
        for (JOBS job : {JOB_SINGER, JOB_PIANO, JOB_ENTERTAINMENT, JOB_XXXENTERTAINMENT}) {
            if (building.num_girls_on_job(job, is_night) > 0) ++kinds;
        }
        return 1.0 + 0.1 * std::min(3, kinds);
    }

    double bar_spending(const cBuilding& building, bool is_night) {
        if (building.type() != BuildingType::CASINO) return 1.0;
        int kinds = 0;
        for (JOBS job : {JOB_WAITRESS, JOB_BARCOOK}) {
            if (building.num_girls_on_job(job, is_night) > 0) ++kinds;
        }
        return mood(building, is_night) + 0.1 * kinds;
    }
}
