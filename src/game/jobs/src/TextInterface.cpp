/*
 * Copyright 2022-2023, The Pink Petal Development Team.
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

#include "TextInterface.h"
#include "IGenericJob.h"
#include "character/sGirl.h"
#include "CLog.h"
#include "utils/lookup.h"
#include "jobs/cGenericJob.h"
#include "jobs/cBasicJob.h"
#include "jobs/cGirlShift.h"
#include "jobs/EventActs.h"
#include "buildings/cBuilding.h"
#include "character/willingness.h"
#include <algorithm>

bool cJobTextInterface::LookupBoolean(const std::string& name) const {
    return m_Shift->girl().has_active_trait(name.c_str());
}

int cJobTextInterface::LookupNumber(const std::string& name) const {
    auto split_point = name.find(':');
    auto type = name.substr(0, split_point);
    if(type == "stat") {
        return m_Shift->girl().get_stat(get_stat_id(name.substr(split_point+1)));
    } else if(type == "skill") {
        return m_Shift->girl().get_skill(get_skill_id(name.substr(split_point+1)));
    } else if (type.size() == name.size()) {
        if(name == "Performance") {
            return m_Shift->performance();
        } else if(name == "Wages") {
            return m_Shift->data().Wages;
        } else if(name == "Tips") {
            return m_Shift->data().Tips;
        } else if(name == "Earnings") {
            return m_Shift->data().Earnings;
        } else if(name == "Filth") {
            return m_Shift->building().m_Filthiness;
        }
        auto cjob = dynamic_cast<const cGenericJob*>(m_Job);
        if(int var = cjob->FindVariable(name); var != -1) {
            return std::get<int>(m_Shift->get_variable(var));
        }
        g_LogFile.error("job", "Unknown variable ", name);
        BOOST_THROW_EXCEPTION(std::runtime_error("Unknown variable: " + name));
    } else {
        g_LogFile.error("job", "Unknown value category ", type, " of variable ", name);
        BOOST_THROW_EXCEPTION(std::runtime_error("Unknown value category: " + type));
    }
}

void cJobTextInterface::SetVariable(const std::string& name, int value) const {
    if(name == "Performance") {
        m_Shift->data().Performance = value;
    } else if(name == "Wages") {
        m_Shift->data().Wages = value;
    } else if(name == "Tips") {
        m_Shift->data().Tips = value;
    } else if(name == "Earnings") {
        // the money she makes for you directly; texts of the bar, hall and strip jobs change it (Updates="Earnings-=15")
        m_Shift->data().Earnings = value;
    } else if(name.rfind("stat:", 0) == 0) {
        // an event changes one of her stats, e.g. Updates="stat:Fame+=2"
        STATS stat = get_stat_id(name.substr(5));
        m_Shift->girl().upd_base_stat(stat, value - m_Shift->girl().get_stat(stat), false);
    } else if(name == "Filth") {
        // an event makes a mess of the building, e.g. Updates="Filth+=10"
        m_Shift->building().m_Filthiness = std::max(0, value);
    } else {
        auto cjob = dynamic_cast<const cGenericJob*>(m_Job);
        if(int var = cjob->FindVariable(name); var != -1) {
            m_Shift->get_variable(var) = value;
        } else {
            BOOST_THROW_EXCEPTION(std::runtime_error("Unknown variable: " + name));
        }
    }
}

void cJobTextInterface::SetVariable(const std::string& name, std::string value) const {
    //m_MappedStringValues.at(name)(value);
}

void cJobTextInterface::TriggerEvent(const std::string& name) const {
    throw std::logic_error("Event triggers are not implemented yet");
}

bool cJobTextInterface::AllowsLevel(int level) const {
    return level <= m_Shift->building().event_level_cap();
}

bool cJobTextInterface::AllowsAct(const std::string& act) const {
    const auto* found = event_acts::find(act);
    if(!found) {
        g_LogFile.error("job", "Unknown act '", act, "' in a text of ", m_Job->get_info().Name);
        return false;
    }
    return event_acts::possible(m_Shift->girl(), *found);
}

bool cJobTextInterface::Consents(int level, const std::string& act_name) const {
    // she agreed to what the job itself asks when she took the shift; only an event beyond it asks her again
    auto basic = dynamic_cast<const cBasicJob*>(m_Job);
    willingness::sDemand demand = basic ? basic->demand_for(m_Shift->girl()) : willingness::sDemand{};
    const auto* act = act_name.empty() ? nullptr : event_acts::find(act_name);
    const bool extreme = act && act->Extreme && !demand.Extreme;
    if(level <= demand.Level && !extreme) return true;

    demand.Level = std::max(level, demand.Level);
    demand.Extreme = demand.Extreme || (act && act->Extreme);
    if(act) {
        demand.Primary = act->Activity;
        demand.Secondary = EActivity::GENERIC;
    }
    sGirl& girl = m_Shift->girl();
    auto result = willingness::evaluate(girl, demand);
    if(willingness::is_forced(girl)) {
        // a slave the player makes work against her will does this too, at the usual cost
        willingness::apply_forced_cost(girl, result);
        return true;
    }
    if(m_Shift->chance(result.WillChance)) {
        m_Shift->data().DebugMessage << "Refused an event of level " << level << ": " << willingness::describe(result)
                                     << "\n";
        return false;
    }
    return true;
}

void cJobTextInterface::PerformAct(const std::string& act) const {
    if(const auto* found = event_acts::find(act)) {
        event_acts::perform(*m_Shift, *found);
    }
}
