/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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
#include "cJobListScreen.h"
#include <utility>
#include "IGame.h"
#include "cJobPicker.h"
#include "buildings/cBuilding.h"
#include "buildings/queries.h"
#include "jobs/cJobManager.h"

namespace {
    std::string group_note(EJobFilter group, cBuilding& building) {
        std::string text = g_Game->job_manager().get_filter(group).Description;
        if(building.type() != BuildingType::CLINIC) return text;
        if(DoctorNeeded(building)) text += "\n*** A Doctor is required to perform any surgeries. ";
        for(bool night : {false, true}) {
            if(building.num_girls_on_job(JOB_COUNSELOR, night) < 1 && Num_Patients(building, night) > 0) {
                text += "\n*** A Counselor is required to guide Rehab and Therapy patients. ";
                break;
            }
        }
        return text;
    }
}

std::vector<EJobFilter> job_groups(BuildingType type) {
    switch(type) {
        case BuildingType::ARENA:    return {JOBFILTER_ARENASTAFF, JOBFILTER_ARENA};
        case BuildingType::CASINO:   return {JOBFILTER_CASINO};
        case BuildingType::CLINIC:   return {JOBFILTER_CLINICSTAFF};
        case BuildingType::FARM:     return {JOBFILTER_FARMSTAFF, JOBFILTER_LABORERS};
        case BuildingType::HOUSE:    return {JOBFILTER_HOUSE, JOBFILTER_HOUSETTRAINING};
        case BuildingType::SCHOOL:   return {JOBFILTER_SCHOOL};
        case BuildingType::THEATRE:  return {JOBFILTER_THEATRE};
        case BuildingType::WORKSHOP: return {JOBFILTER_WORKSHOP};
        case BuildingType::BROTHEL:  break;
    }
    std::vector<EJobFilter> brothel;
    for(int i = 0; i <= JOBFILTER_BROTHEL; ++i) brothel.push_back(EJobFilter(i));
    return brothel;
}

bool has_shifts(BuildingType type) { return type != BuildingType::THEATRE; }

cJobListScreen::cJobListScreen(const char* name, std::string file)
    : cRmlScreen(name, std::move(file)), m_JobPicker(std::make_unique<cJobPicker>()) {}
cJobListScreen::~cJobListScreen() = default;

void cJobListScreen::open_job_list(std::vector<sGirl*> girls, cBuilding& building, bool night, const SDL_Rect& place,
                                   std::function<void(JOBS, bool)> on_pick) {
    m_JobPicker->Open(std::move(girls), building, night, job_groups(building.type()), place, std::move(on_pick),
                      [&building](EJobFilter group) { return group_note(group, building); });
}

void cJobListScreen::Draw(const CGraphics& gfx)
{
    cRmlScreen::Draw(gfx);
    m_JobPicker->Draw();
}

void cJobListScreen::MouseClick(int x, int y, bool down)
{
    if(m_JobPicker->IsOpen() && m_JobPicker->HandleClick(x, y, down)) return;
    cRmlScreen::MouseClick(x, y, down);
}

void cJobListScreen::MouseWheel(int x, int y, bool down)
{
    if(m_JobPicker->IsOpen()) m_JobPicker->HandleWheel(x, y, down);
    else cRmlScreen::MouseWheel(x, y, down);
}

void cJobListScreen::UpdateWindow(int x, int y)
{
    if(m_JobPicker->IsOpen()) m_JobPicker->HandleMouseMove(x, y);
    else cRmlScreen::UpdateWindow(x, y);
}

void cJobListScreen::OnKeyPress(sKeyPress key)
{
    if(!m_JobPicker->IsOpen()) {
        cRmlScreen::OnKeyPress(key);
        return;
    }
    // it takes all keys, so that typing filters it
    m_JobPicker->HandleKey(key);
    MarkKeyHandled();
}

void cJobListScreen::TextInput(const char* text) { if(!m_JobPicker->IsOpen()) cRmlScreen::TextInput(text); }

bool cJobListScreen::OnTabKey(bool backwards) { return m_JobPicker->IsOpen() || cRmlScreen::OnTabKey(backwards); }

bool cJobListScreen::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return !m_JobPicker->IsOpen() && cRmlScreen::GetCustomTooltip(x, y, key, content);
}
