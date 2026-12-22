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

#include "Rule.h"
#include <algorithm>
#include "IGame.h"
#include "Establishment.h"
#include "TownLots.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"

namespace rule {

int districts_held() {
    int held = 0;
    for (auto district : districts::ALL) if (districts::player_majority(district)) ++held;
    return held;
}

std::vector<const cBuilding*> taken_brothels() {
    std::vector<const cBuilding*> taken;
    if (!g_Game) return taken;
    const auto& lots = town_lots::rival_lots();
    for (auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::BROTHEL) continue;
        if (std::find(lots.begin(), lots.end(), building->lot()) != lots.end()) taken.push_back(building.get());
    }
    return taken;
}

int rivals_beaten() { return static_cast<int>(taken_brothels().size()); }

int rivals_left() {
    if (!g_Game) return 0;
    int left = 0;
    for (const auto& rival : g_Game->rivals().GetRivals()) if (!rival->is_defeated()) ++left;
    return left;
}

int tributaries() {
    int count = 0;
    if (g_Game) for (const auto& rival : g_Game->rivals().GetRivals())
        if (!rival->is_defeated() && rival->m_Relation == ERivalRelation::TRIBUTARY) ++count;
    return count;
}

int allies() {
    int count = 0;
    if (g_Game) for (const auto& rival : g_Game->rivals().GetRivals())
        if (!rival->is_defeated() && rival->m_Relation == ERivalRelation::ALLIED) ++count;
    return count;
}

namespace {
    /// The rival that holds the most businesses of the district, and how many; nullptr if none holds any.
    const cRival* biggest_rival(districts::EDistrict district, int& most) {
        const cRival* found = nullptr;
        most = 0;
        for (const auto& rival : g_Game->rivals().GetRivals()) {
            const int theirs = districts::at(rival->m_Businesses, district);
            if (theirs > most) {
                most = theirs;
                found = rival.get();
            }
        }
        return found;
    }
}

std::string district_value(districts::EDistrict district) {
    if (districts::player_majority(district)) return "yours";
    return "need " + std::to_string(districts::majority(district) - g_Game->gang_manager().businesses(district));
}

std::string district_text(districts::EDistrict district) {
    const int size = districts::data(district).Businesses;
    const int yours = g_Game->gang_manager().businesses(district);
    std::string text = std::string(districts::name(district)) + ": you hold " + std::to_string(yours) + " of " +
                       std::to_string(size) + " businesses";
    if (districts::player_majority(district)) return text + ", the majority.";
    text += "; a majority needs " + std::to_string(districts::majority(district)) + ".";
    int most = 0;
    if (const cRival* rival = biggest_rival(district, most)) {
        text += " " + rival->m_Name + " holds the most (" + std::to_string(most) + ").";
    }
    return text;
}

sSnapshot snapshot() {
    sSnapshot snap;
    for (auto district : districts::ALL) snap.Majority[static_cast<int>(district)] = districts::player_majority(district);
    snap.RivalsLeft = rivals_left();
    return snap;
}

std::vector<std::string> news(const sSnapshot& before, const sSnapshot& after) {
    std::vector<std::string> lines;
    int held = 0;
    for (bool yours : after.Majority) if (yours) ++held;
    const std::string districts_now = std::to_string(held) + " of " + std::to_string(districts::COUNT) +
                                      (held == 1 ? " districts is yours." : " districts are yours.");
    for (auto district : districts::ALL) {
        const int i = static_cast<int>(district);
        if (after.Majority[i] && !before.Majority[i]) {
            lines.push_back("You hold the majority " + std::string(districts::in(district)) + " now: " + districts_now);
        } else if (!after.Majority[i] && before.Majority[i]) {
            lines.push_back("You lost the majority " + std::string(districts::in(district)) + ": " + districts_now);
        }
    }
    // the last one: the victory says it (cRivalManager::peace_breaks_out)
    if (after.RivalsLeft < before.RivalsLeft && after.RivalsLeft > 0) {
        lines.push_back("A rival is beaten: " + std::to_string(after.RivalsLeft) +
                        (after.RivalsLeft == 1 ? " rival is left." : " rivals are left."));
    }
    return lines;
}

}
