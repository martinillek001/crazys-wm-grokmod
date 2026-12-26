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
#include <vector>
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
        double happiness = 0;
        double accommodation = 0;
    };

    sHouse look_at(const cBuilding& building) {
        sHouse house;
        building.girls().visit([&](const sGirl& girl) {
            if (girl.is_dead()) return;
            ++house.girls;
            house.happiness += girl.happiness();
            house.accommodation += girl.m_AccLevel;
        });
        if (house.girls > 0) {
            house.happiness /= house.girls;
            house.accommodation /= house.girls;
        }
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
    if (house.happiness < MIN_HAPPINESS) {
        return "the girls are not happy enough (" + std::to_string((int)house.happiness) + ", not " +
               std::to_string(MIN_HAPPINESS) + ")";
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
    return reason.empty() ? "yes" : "no\n  " + reason;
}

// ---------------------------------------------------------------------------------------------------------------------

void cApplicants::reset() {
    m_Girl.reset();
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
    if (g_Dice.percent(g_Game->settings().get_percent(settings::WORLD_ENCOUNTER_UNIQUE))) {
        m_Girl = g_Game->GetRandomUniqueGirl(false, false, arena, false, false);
        // she stays in the pool of the game, so that she is not lost if she is not taken on
        if (m_Girl) g_Game->girl_pool().AddGirl(m_Girl);
    }
    if (!m_Girl) m_Girl = g_Game->CreateRandomGirl(arena ? SpawnReason::ARENA : SpawnReason::RECRUITED);
    if (!m_Girl) return false;

    g_LogFile.info("girls", m_Girl->FullName(), " asks for work at ", target.name());
    g_Game->PushEvent(events::APPLICANT);
    return true;
}

std::string cApplicants::text() const {
    const cBuilding* house = building();
    if (!house || !m_Girl) return "";
    const sGirl& girl = *m_Girl;
    std::stringstream ss;
    ss << girl.FullName() << ", " << girl.age() << ", asks for work at " << house->name() << ".\n"
       << "She heard that your girls there are happy and live well.\n"
       << "Beauty " << girl.beauty() << ", charisma " << girl.charisma() << ", intelligence " << girl.intelligence()
       << ", constitution " << girl.constitution() << "\nBest at: ";
    bool first = true;
    for (SKILLS skill : best_skills(girl)) {
        ss << (first ? "" : ", ") << get_skill_name(skill) << " " << girl.get_skill(skill);
        first = false;
    }
    return ss.str();
}

std::string cApplicants::answer(bool take) {
    cBuilding* house = building();
    const std::shared_ptr<sGirl> girl = m_Girl;
    reset();
    if (!take || !house || !girl) return "";
    if (house->free_rooms() <= 0) return "There is no free room left at " + house->name() + ", so she goes home again.";
    g_Game->girl_pool().TakeGirl(girl.get());
    girl->set_default_house_percent();
    // she came because of how the others live, and expects the same
    const int level = (int)std::lround(look_at(*house).accommodation);
    house->add_girl(girl);
    girl->m_AccLevel = establishment::allowed_accommodation(*girl, level);
    return girl->FullName() + " works at " + house->name() + " now. She lives as well as the others there.";
}

}
