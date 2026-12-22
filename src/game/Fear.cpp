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

#include "Fear.h"
#include <algorithm>
#include <tinyxml2.h>
#include "IGame.h"
#include "Factions.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"

extern cRng g_Dice;

namespace fear {

int cFear::value(districts::EDistrict district) const {
    return factions::to_points(tenths(district));
}

void cFear::add(districts::EDistrict district, int points) {
    add_tenths(district, points * 10);
}

void cFear::add_tenths(districts::EDistrict district, int tenths) {
    int& value = m_Tenths[static_cast<int>(district)];
    value = std::max(0, std::min(MAX_FEAR * 10, value + tenths));
}

void cFear::week_end() {
    for (int& value : m_Tenths) value = std::max(0, value + factions::drift_tenths(value));
}

void cFear::save(tinyxml2::XMLElement& el) const {
    for (auto district : districts::ALL) {
        el.SetAttribute(districts::key(district), tenths(district));
    }
}

void cFear::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    for (auto district : districts::ALL) {
        m_Tenths[static_cast<int>(district)] = std::max(0, std::min(MAX_FEAR * 10, el->IntAttribute(districts::key(district), 0)));
    }
}

districts::EDistrict seat() {
    const auto& held = g_Game->gang_manager().businesses();
    districts::EDistrict best = districts::EDistrict::ROSE_STREET;
    int most = 0;
    for (auto district : districts::ALL) {
        if (districts::at(held, district) > most) {
            most = districts::at(held, district);
            best = district;
        }
    }
    return best;
}

districts::EDistrict of_building(const cBuilding& building) {
    districts::EDistrict district;
    if (districts::of_lot(building.lot(), district)) return district;
    return seat();
}

void in(districts::EDistrict district, int points) {
    if (g_Game) g_Game->fear().add(district, points);
}

void at_building(const cBuilding& building, int points) {
    if (g_Game) in(of_building(building), points);
}

void in_seat(int points) {
    if (g_Game) in(seat(), points);
}

void everywhere(int points) {
    for (auto district : districts::ALL) in(district, points);
}

bool feared(districts::EDistrict district) {
    return g_Game && g_Game->fear().value(district) >= FEARED;
}

bool deters(const cRival& rival, districts::EDistrict district, bool revenge) {
    if (!feared(district)) return false;
    if (rival.is(diplomacy::ECharacter::VENGEFUL) && revenge) return false;
    if (rival.is(diplomacy::ECharacter::CAUTIOUS)) return true;
    return g_Dice.percent(DETER_PERCENT);
}

int guests_percent(districts::EDistrict district) {
    if (!feared(district)) return 0;
    return g_Game->fear().value(district) / GUESTS_DIVISOR;
}

int extortion_bonus(districts::EDistrict district) {
    return feared(district) ? EXTORTION_BONUS : 0;
}

int faction_tenths() {
    int tenths = 0;
    for (auto district : districts::ALL) if (feared(district)) tenths += FACTION_TENTHS;
    return tenths;
}

std::string text(districts::EDistrict district) {
    const int value = g_Game ? g_Game->fear().value(district) : 0;
    return std::string(value >= FEARED ? "Feared " : "Fear ") + std::to_string(value);
}

}
