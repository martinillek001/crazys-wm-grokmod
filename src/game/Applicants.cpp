/*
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

#include "Applicants.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include "CLog.h"
#include "Establishment.h"
#include "IGame.h"
#include "cGameSettings.h"
#include "cGirls.h"
#include "cRng.h"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

namespace settings {
    extern const char* WORLD_ENCOUNTER_UNIQUE;
}

namespace applicants {

namespace {
    struct sHouse {
        int girls = 0;
        int slaves = 0;
        int content = 0;
        double accommodation = 0;
    };

    sHouse look_at(const cBuilding& building) {
        sHouse house;
        building.girls().visit([&](const sGirl& girl) {
            if (girl.is_dead()) return;
            ++house.girls;
            if (girl.is_slave()) ++house.slaves;
            if (girl.happiness() >= CONTENT_HAPPINESS) ++house.content;
            house.accommodation += girl.m_AccLevel;
        });
        if (house.girls > 0) house.accommodation /= house.girls;
        return house;
    }

    /// Her three best skills, the best first.
    std::vector<SKILLS> best_skills(const sGirl& girl) {
        std::vector<SKILLS> skills;
        for (auto skill : SkillsRange) skills.push_back(skill);
        std::stable_sort(skills.begin(), skills.end(), [&](SKILLS a, SKILLS b) {
            return girl.get_skill(a) > girl.get_skill(b);
        });
        skills.resize(std::min<std::size_t>(3, skills.size()));
        return skills;
    }
}

std::string why_not(const cBuilding& building) {
    const sHouse house = look_at(building);
    if (house.girls < MIN_GIRLS) return "too few girls work here";
    if (house.slaves > 0) return "slaves work here";
    if (house.content * 100 < house.girls * CONTENT_PERCENT) {
        return std::to_string(house.girls - house.content) + " of " + std::to_string(house.girls) + " girls are not content";
    }
    if (house.accommodation < MIN_ACCOMMODATION) {
        return "the girls live poorly (" + cGirls::Accommodation((int)house.accommodation) + ", not " +
               cGirls::Accommodation(MIN_ACCOMMODATION) + ")";
    }
    if (building.free_rooms() <= 0) return "no free room";
    return "";
}

std::string status(const cBuilding& building) {
    if (building.type() == BuildingType::HOUSE) return "";
    const std::string reason = why_not(building);
    return reason.empty() ? "may come" : "no\n  " + reason;
}

// ---------------------------------------------------------------------------------------------------------------------

void cApplicants::reset() {
    m_Girls.clear();
    m_Building = -1;
}

cBuilding* cApplicants::building() const {
    const auto& all = g_Game->buildings().buildings();
    return m_Building >= 0 && m_Building < (int)all.size() ? all[m_Building].get() : nullptr;
}

void cApplicants::week_end() {
    reset();
    if (g_Game->get_weeks_played() % EVERY_WEEKS != 0) return;
    std::vector<cBuilding*> houses;
    for (auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::HOUSE && why_not(*building).empty()) houses.push_back(building.get());
    }
    if (houses.empty() || !g_Dice.percent(CHANCE)) return;
    come_to(*houses[g_Dice % houses.size()]);
}

bool cApplicants::come_to(cBuilding& target) {
    reset();
    if (target.type() == BuildingType::HOUSE || !why_not(target).empty()) return false;
    const auto& all = g_Game->buildings().buildings();
    for (int i = 0; i < (int)all.size(); ++i) if (all[i].get() == &target) m_Building = i;

    const bool arena = target.type() == BuildingType::ARENA;
    for (int i = 0; i < COUNT; ++i) {
        std::shared_ptr<sGirl> girl;
        if (g_Dice.percent(g_Game->settings().get_percent(settings::WORLD_ENCOUNTER_UNIQUE))) {
            girl = g_Game->GetRandomUniqueGirl(false, false, arena, false, false);
        }
        if (!girl) girl = g_Game->CreateRandomGirl(arena ? SpawnReason::ARENA : SpawnReason::RECRUITED);
        if (girl) m_Girls.push_back(std::move(girl));
    }
    // a unique girl stays in the pool of the game, so that she is not lost if she is not taken on
    for (auto& girl : m_Girls) if (girl->IsUnique()) g_Game->girl_pool().AddGirl(girl);
    if (m_Girls.empty()) return false;

    g_LogFile.info("girls", "Women ask for work at ", target.name());
    g_Game->PushEvent(events::APPLICANTS);
    return true;
}

std::string cApplicants::intro() const {
    const cBuilding* house = building();
    if (!house || m_Girls.empty()) return "";
    std::string count = m_Girls.size() == 1 ? "A woman asks" : std::to_string(m_Girls.size()) + " women ask";
    return count + " for work at " + house->name() + ".\nYour girls there are content and live well, and word gets "
           "around.\nYou can take one of them on.";
}

std::string cApplicants::label(int index) const {
    if (index < 0 || index >= (int)m_Girls.size()) return "";
    const sGirl& girl = *m_Girls[index];
    const SKILLS best = best_skills(girl).front();
    return girl.FullName() + ", " + std::to_string(girl.age()) + ": beauty " + std::to_string(girl.beauty()) +
           ", " + get_skill_name(best) + " " + std::to_string(girl.get_skill(best));
}

std::string cApplicants::details(int index) const {
    if (index < 0 || index >= (int)m_Girls.size()) return "";
    const sGirl& girl = *m_Girls[index];
    std::stringstream ss;
    ss << girl.FullName() << ", " << girl.age() << " years old\n"
       << "Beauty " << girl.beauty() << ", charisma " << girl.charisma() << ", intelligence " << girl.intelligence()
       << ", constitution " << girl.constitution() << "\nBest at: ";
    bool first = true;
    for (SKILLS skill : best_skills(girl)) {
        ss << (first ? "" : ", ") << get_skill_name(skill) << " " << girl.get_skill(skill);
        first = false;
    }
    return ss.str();
}

std::string cApplicants::take(int index) {
    cBuilding* house = building();
    if (!house || index < 0 || index >= (int)m_Girls.size()) return "";
    auto girl = m_Girls[index];
    if (house->free_rooms() <= 0) {
        send_away();
        return "There is no free room left at " + house->name() + ", so she goes home again.";
    }
    g_Game->girl_pool().TakeGirl(girl.get());
    girl->set_default_house_percent();
    // she came because of how the others live, and expects the same
    const int level = (int)std::lround(look_at(*house).accommodation);
    house->add_girl(girl);
    girl->m_AccLevel = establishment::allowed_accommodation(*girl, level);
    send_away();
    return girl->FullName() + " works at " + house->name() + " now. She lives as well as the others there.";
}

void cApplicants::send_away() {
    reset();
}

}
