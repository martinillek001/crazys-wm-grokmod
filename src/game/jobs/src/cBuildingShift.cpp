/*
 * Copyright 2022, The Pink Petal Development Team.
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

#include <sstream>
#include "cBuildingShift.h"
#include "buildings/cBuilding.h"
#include "character/cCustomers.h"
#include "IGame.h"
#include "Stamina.h"
#include "CLog.h"
#include "jobs/cJobManager.h"
#include "cGirls.h"

namespace settings{
    extern const char* PREG_COOL_DOWN;
}

cBuildingShift::cBuildingShift(cBuilding* building) : m_Building(building) {
    assert(m_Building);
}

void cBuildingShift::declare_resource(const std::string& name) {
    auto result = m_ShiftResources.insert(std::make_pair(name, 0));
    assert(result.second);
}

void cBuildingShift::setup_resources() {
    g_LogFile.info("shift", "Set up resources");
    for(auto& res : m_ShiftResources) {
        res.second = 0;
    }

    for(auto& ia : m_ShiftInteractions) {
        ia.second.TotalConsumed = 0;
        ia.second.TotalProvided = 0;
        ia.second.Workers.clear();
    }
}

int cBuildingShift::GetResourceAmount(const std::string& name) const {
    return m_ShiftResources.at(name);
}

int cBuildingShift::ConsumeResource(const std::string& name, int amount) {
    int has = m_ShiftResources.at(name);
    if(has >= amount) {
        m_ShiftResources[name] -= amount;
        return amount;
    } else {
        m_ShiftResources[name] = 0;
        return has;
    }
}

bool cBuildingShift::TryConsumeResource(const std::string& name, int amount) {
    int has = m_ShiftResources.at(name);
    if(has >= amount) {
        m_ShiftResources[name] -= amount;
        return true;
    }
    return false;
}

void cBuildingShift::ProvideResource(const std::string& name, int amount) {
    m_ShiftResources.at(name) += amount;
}

void cBuildingShift::declare_interaction(const std::string& name) {
    auto result = m_ShiftInteractions.insert(std::make_pair(name, sInteractionData{}));
    assert(result.second);
}

void cBuildingShift::ProvideInteraction(const std::string& name, sGirl* source, int amount) {
    sInteractionData& data = m_ShiftInteractions.at(name);
    data.TotalProvided += amount;
    data.Workers.push_back(sInteractionWorker{source, amount});
}

sGirl* cBuildingShift::RequestInteraction(const std::string& name) {
    sInteractionData& data = m_ShiftInteractions.at(name);
    auto& candidates = data.Workers;
    data.TotalConsumed += 1;
    auto res = std::max_element(begin(candidates), end(candidates),
                                [](auto&& a, auto&& b){ return a.Amount < b.Amount; });
    if(res == end(candidates))  return nullptr;
    if(res->Amount == 0) return nullptr;
    res->Amount -= 1;
    return res->Worker;
}

bool cBuildingShift::HasInteraction(const std::string& name) const {
    const sInteractionData& data = m_ShiftInteractions.at(name);
    auto& candidates = data.Workers;
    return std::any_of(begin(candidates), end(candidates),[](auto&& a){ return a.Amount > 0; });
}

int cBuildingShift::NumInteractors(const std::string& name) const {
    const sInteractionData& data = m_ShiftInteractions.at(name);
    return data.Workers.size();
}

int cBuildingShift::GetInteractionProvided(const std::string& name) const {
    return m_ShiftInteractions.at(name).TotalProvided;
}

int cBuildingShift::GetInteractionConsumed(const std::string& name) const {
    return m_ShiftInteractions.at(name).TotalConsumed;
}

cGold& cBuildingShift::Finance() {
    return m_Building->m_Finance;
}

bool cBuildingShift::IsNightShift() const {
    return m_IsNightShift;
}

void cBuildingShift::AddMessage(std::string message, EEventType event) {
    m_Building->AddMessage(std::move(message), event);
}

void cBuildingShift::begin_shift(bool is_night) {
    m_IsNightShift = is_night;

    setup_resources();
    setup_girls();
    set_active_matron(m_Building->SetupMatron(m_IsNightShift));

    g_LogFile.info("shift", "Running pre-shift handlers");
    apply_to_girls([&](const sGirl& girl){
        g_Game->job_manager().handle_pre_shift(get_girl_data(girl));
    });
};

void cBuildingShift::setup_girls() {
    m_GirlShiftData.clear();
    g_LogFile.info("shift", "Set up girls");
    apply_to_girls([&](sGirl& girl){
        if(!girl.is_dead()) {
            auto entry = m_GirlShiftData.emplace(girl.GetID(),
                                                 sGirlShiftData{&girl, this, girl.get_job(m_IsNightShift)});
            entry.first->second.TirednessBefore = girl.tiredness();
        }
    });
}

void cBuildingShift::end_shift() {
    // the post shift of the job pays the girl, writes the summary and applies what she learned from the work
    // an error in one girl's texts must not cost the others their pay
    apply_to_girls([&](const sGirl& current)
    {
        try {
            stamina::record(get_girl_data(current), m_IsNightShift);
            g_Game->job_manager().handle_post_shift(get_girl_data(current));
        } catch (std::exception& exception) {
            g_LogFile.error("shift", "Error in the post shift of ", current.FullName(), ": ", exception.what());
            g_Game->error("Error in the post shift of " + current.FullName() + ": " + exception.what());
        }
    });
}

void cBuildingShift::apply_to_girls(const std::function<void(sGirl&)>& handler) {
    m_Building->girls().apply([&](sGirl& current)
    {
      if (current.is_dead())
          return;
      handler(current);
    });
}

sGirlShiftData& cBuildingShift::get_girl_data(const sGirl& girl) {
    auto found = m_GirlShiftData.find(girl.GetID());
    if(found != m_GirlShiftData.end()) {
        return found->second;
    } else {
        BOOST_THROW_EXCEPTION(std::runtime_error("Error trying to get data for girl " + girl.FullName()));
    }
}

bool cBuildingShift::works(const sGirl& girl, JOBS job) const {
    const auto found = m_GirlShiftData.find(girl.GetID());
    return found != m_GirlShiftData.end() && found->second.Job == job && found->second.Refused == ECheckWorkResult::ACCEPTS;
}

cBuilding* cBuildingShift::Building() {
    return m_Building;
}

void cBuildingShift::debug_resources() {
    g_LogFile.info("shift", "Resources overview: ");
    for(auto& res : m_ShiftResources) {
        g_LogFile.info("shift", res.first, ": ", res.second);
    }
}

void cBuildingShift::update_girls(EJobPhase phase) {
    apply_to_girls([&](const auto& current) {
        auto& shift = get_girl_data(current);
        if(shift.Refused == ECheckWorkResult::ACCEPTS) {
            auto* job = g_Game->job_manager().get_job(shift.Job);
            if (job->phases() & phase) {
                g_Game->job_manager().handle_main_shift(shift);
            }
        }
    });
}

void cBuildingShift::TriggerInteraction(sGirl& interactor, sGirl& target) {
    auto& iad = get_girl_data(interactor);
    auto& iat = get_girl_data(target);
    g_Game->job_manager().get_job(iad.Job)->HandleInteraction(iad, iat);
}

std::unique_ptr<IBuildingShift> IBuildingShift::create(cBuilding* building) {
    return std::make_unique<cBuildingShift>(building);
}
