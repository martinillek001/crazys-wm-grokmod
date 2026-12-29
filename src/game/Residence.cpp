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


#include "Residence.h"
#include <algorithm>
#include <tinyxml2.h>
#include <vector>
#include "cGold.h"
#include "Factions.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/house/cHouse.h"

namespace residence {
namespace {
    constexpr unsigned EVERY_WING = GREAT_HALL | STUDY | CHAPEL | GARDEN | TROPHY_HALL;

    std::string gold_text(int gold) { return std::to_string(gold) + " gold"; }
}

const sWing& data(EWing wing) {
    static const sWing hall{"great hall", 8000,
            "You can give grand feasts. They cost twice as much, and the favour they win or lose is half as much again. After "
            "an excellent one the nobility is twice as likely to send you a gift."};
    static const sWing study{"study", 6000,
            "Every four weeks you can write a letter and choose who comes to talk to you: a woman who seeks protection, a lord "
            "with a maid for your school, or the envoy of a rival."};
    static const sWing chapel{"chapel", 5000,
            "A priest reads a mass every week for 100 gold: 3 points with the church. And a runaway slave you hide in your "
            "house raises no suspicion and is found half as often."};
    static const sWing garden{"garden with baths", 7000,
            "The girls in your house heal 8 health and lose 8 tiredness more a week. A tired girl can come for an evening too, "
            "and it takes 20 tiredness from her."};
    static const sWing trophies{"trophy hall", 5000,
            "The cups of the tournaments your fighters won, and the weapons of those who ended their careers. Your guests see ten "
            "of them, without the hall two. Each makes your feasts a little better, and a woman of the arena is 1 % more likely to "
            "sign with you."};
    switch (wing) {
        case GREAT_HALL: return hall;
        case STUDY:      return study;
        case CHAPEL:     return chapel;
        case TROPHY_HALL: return trophies;
        default:         return garden;
    }
}

void cResidence::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Built", m_Built);
    el.SetAttribute("Wings", m_Wings);
    el.SetAttribute("Masses", m_Masses);
}

void cResidence::load(const tinyxml2::XMLElement* el) {
    *this = {};
    if (!el) return;
    m_Built = el->BoolAttribute("Built", false);
    m_Wings = m_Built ? el->UnsignedAttribute("Wings", 0) & EVERY_WING : 0;
    m_Masses = el->BoolAttribute("Masses", true);
}

cResidence* of(cBuilding& building) {
    auto* house = dynamic_cast<sHouse*>(&building);
    return house ? &house->residence() : nullptr;
}

const cResidence* of(const cBuilding& building) {
    const auto* house = dynamic_cast<const sHouse*>(&building);
    return house ? &house->residence() : nullptr;
}

bool is_residence(const cBuilding& building) {
    const auto* mine = of(building);
    return mine && mine->built();
}

bool has(EWing wing) {
    const cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
    const auto* mine = house ? of(*house) : nullptr;
    return mine && mine->has(wing);
}

int max_rooms(const cBuilding& house) { return is_residence(house) ? ROOMS : HOUSE_ROOMS; }

int positions(const cBuilding& house) { return is_residence(house) ? POSITIONS : HOUSE_POSITIONS; }

std::string why_not_rebuild(const cBuilding& building) {
    const auto* mine = of(building);
    if (!mine) return "Only your house can become a residence.";
    if (mine->built()) return "Your house is a residence already.";
    if (!g_Game->gold().afford(PRICE)) return "A residence costs " + gold_text(PRICE) + ".";
    return "";
}

bool rebuild(cBuilding& building) {
    if (!why_not_rebuild(building).empty() || !g_Game->gold().brothel_cost(PRICE)) return false;
    of(building)->m_Built = true;
    return true;
}

std::string why_not_build(const cBuilding& building, EWing wing) {
    const auto* mine = of(building);
    if (!mine || !mine->built()) return "Only a residence has room for it.";
    if (mine->has(wing)) return "It is built already.";
    if (!g_Game->gold().afford(data(wing).Price)) return "It costs " + gold_text(data(wing).Price) + ".";
    return "";
}

bool build(cBuilding& building, EWing wing) {
    if (!why_not_build(building, wing).empty() || !g_Game->gold().brothel_cost(data(wing).Price)) return false;
    of(building)->m_Wings |= wing;
    return true;
}

std::string wings(const cBuilding& house) {
    std::vector<std::string> built;
    if (const auto* mine = of(house)) {
        for (EWing wing : ALL_WINGS) if (mine->has(wing)) built.push_back(std::string("a ") + data(wing).Name);
    }
    std::string text;
    for (std::size_t i = 0; i < built.size(); ++i) text += (i == 0 ? "" : i + 1 == built.size() ? " and " : ", ") + built[i];
    return text;
}

void week() {
    for (const auto& building : g_Game->buildings().buildings()) {
        const auto* mine = of(*building);
        if (!mine || !mine->built()) continue;
        building->m_Finance.building_upkeep(UPKEEP);
        if (!mine->has(CHAPEL) || !mine->masses()) continue;
        if (!g_Game->gold().afford(MASS_COST)) {
            building->AddMessage("The priest did not get his " + gold_text(MASS_COST) + ", so there was no mass in your chapel.", EVENT_WARNING);
            continue;
        }
        building->m_Finance.building_upkeep(MASS_COST);
        g_Game->factions().change(factions::EFaction::CHURCH, MASS_CHURCH, "masses in your chapel");
    }
}
}
