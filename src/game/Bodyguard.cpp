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

#include "Bodyguard.h"
#include <algorithm>
#include <cmath>
#include "cRng.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace bodyguard {
sGirl* on_duty() {
    auto* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
    if (!house) return nullptr;
    return house->girls().get_first_girl([](const sGirl& girl) {
        return !girl.is_dead() && (girl.m_DayJob == JOB_BODYGUARD || girl.m_NightJob == JOB_BODYGUARD) && girl.health() >= ABLE_FROM;
    });
}

int chance(const sGirl& girl) {
    return std::clamp(static_cast<int>(std::lround(girl.job_performance(JOB_BODYGUARD) / CHANCE_PART)), CHANCE_LEAST, CHANCE_MOST);
}

sMeeting stands(bool for_gold, const std::string& them) {
    sGirl* girl = on_duty();
    if (!girl) return {};
    const std::string who = " Your bodyguard " + girl->FullName();
    if (g_Dice.percent(chance(*girl))) {
        girl->fame(1);
        const std::string text = who + (for_gold ? " stood before your chest, and they got none of your gold." : " was there before them, and they ran.");
        girl->AddMessage(for_gold ? "She stood before your chest when " + them + " came for your gold. They got none of it."
                                  : std::string("The men of a rival came for one of your slaves. She was there before them, and they ran."),
                         EImageBaseType::COMBAT, EVENT_GOODNEWS);
        return {EMet::STOPPED, text};
    }
    girl->health(std::max(HURT, 5 - girl->health()));
    std::string text = them + " came, and there were too many of them for her. She is hurt.";
    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    girl->AddMessage(text, EImageBaseType::COMBAT, EVENT_DANGER);
    return {EMet::BEATEN, who + " fought them, but there were too many. She is hurt."};
}
}
