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

#include "ShowFight.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "Bodyguard.h"
#include "cRng.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace show {
namespace {
    constexpr const char* KEYS[NUM_WHO] = {"nobody", "best", "novices"};

    double strength_of(const sGirl& girl) { return gladiators::strength(girl, gladiators::style(girl)).total(); }

    bool able(const sGirl& girl) {
        return !girl.is_dead() && girl.health() >= HEALTH_FROM && girl.tiredness() <= TOO_TIRED && gladiators::weeks_wounded(girl) == 0;
    }
}

int sPair::quality() const { return std::clamp(static_cast<int>(std::lround(Strength * QUALITY)), 0, QUALITY_MOST); }

std::optional<sPair> pair(EWho who) {
    if (who == NOBODY) return {};
    std::vector<sGirl*> fighters;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (!able(girl) || !league::planned(girl)) return;
            if (who == NOVICES && gladiators::experience(girl) >= NOVICE_BELOW) return;
            fighters.push_back(&girl);
        });
    }
    std::stable_sort(fighters.begin(), fighters.end(), [who](const sGirl* a, const sGirl* b) {
        return who == NOVICES ? gladiators::experience(*a) < gladiators::experience(*b) : strength_of(*a) > strength_of(*b);
    });
    if (sGirl* guard = bodyguard::on_duty(); guard && able(*guard)) fighters.insert(fighters.begin(), guard);
    if (fighters.size() < 2) return {};
    return sPair{fighters[0], fighters[1], (strength_of(*fighters[0]) + strength_of(*fighters[1])) / 2};
}

std::string fought(EWho who, const sPair& pair, bool nobility) {
    const double lead = strength_of(*pair.First) - strength_of(*pair.Second);
    const bool first = g_Dice.randomd(1.0) < gladiators::win_chance(lead);
    const sGirl* winner = first ? pair.First : pair.Second;
    const sGirl* loser = first ? pair.Second : pair.First;
    std::string patron;
    for (sGirl* girl : {pair.First, pair.Second}) {
        girl->tiredness(TIREDNESS);
        std::string text = "She fought against " + (girl == pair.First ? pair.Second : pair.First)->FullName() + " at your feast, with blunt weapons, and " +
                           (girl == winner ? "won." : "lost.");
        if (who == NOVICES && gladiators::experience(*girl) < NOVICE_BELOW) {
            girl->m_Gladiator.Experience = std::min(NOVICE_BELOW, gladiators::experience(*girl) + LESSON);
            text += " She has learned from it.";
        }
        if (who == BEST) {
            girl->fame(FAME);
            if (nobility && patron.empty() && g_Game->league().seen_by_nobles(*girl, PATRON_CHANCE)) patron = girl->FullName();
        }
        girl->AddMessage(text, EImageBaseType::COMBAT, EVENT_DAYSHIFT);
    }
    return " " + winner->FullName() + " beat " + loser->FullName() + " in a show fight" + (patron.empty() ? "." : ", and " + patron + " has found a patron.");
}

const char* key(EWho who) { return KEYS[std::clamp<int>(who, 0, NUM_WHO - 1)]; }

EWho from_key(const char* key) {
    for (int i = 0; key && i < NUM_WHO; ++i) if (std::string(key) == KEYS[i]) return EWho(i);
    return NOBODY;
}

const char* name(EWho who) {
    static constexpr const char* NAMES[NUM_WHO] = {"nobody", "your best two", "two novices"};
    return NAMES[std::clamp<int>(who, 0, NUM_WHO - 1)];
}

std::string text(EWho who) {
    if (who == NOBODY) return "";
    const auto two = pair(who);
    if (!two) return who == NOVICES ? "No two novices can fight for your guests now." : "You have no two fighters for your guests now.";
    return two->First->FullName() + " and " + two->Second->FullName() + " fight for your guests (+" + std::to_string(two->quality()) + ").";
}
}
