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

#include "Outfits.h"
#include <algorithm>
#include <cmath>
#include "ArenaKit.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/theatre/cTheatre.h"
#include "cGold.h"
#include "cInventory.h"
#include "character/sGirl.h"

namespace outfits {
namespace {
    /// The play the costumes are for: the next one, and the one that runs if nothing is rehearsed.
    const theatre::sPlay* dressed_play(const cBuilding& building) {
        const auto* house = dynamic_cast<const sTheatre*>(&building);
        if (!house) return nullptr;
        return house->next() ? house->next() : house->current();
    }

    bool wears_one(const cBuilding& building, const sGirl& girl) {
        if (girl.is_dead()) return false;
        auto works = [&](JOBS job) { return girl.m_DayJob == job || girl.m_NightJob == job; };
        if (building.type() == BuildingType::ARENA) {
            return (works(JOB_FIGHTBEASTS) || works(JOB_FIGHTARENAGIRLS)) &&
                   girl.get_num_item_equiped(sInventoryItem::Armor) == 0 && !kit::wears_armor(girl);
        }
        return works(JOB_WHOREBROTHEL);
    }
}

const char* name(EOutfit what, int amount) {
    static const char* names[NUM_OUTFITS][2] = {{"costume", "costumes"}, {"gown", "gowns"},
                                                {"suit of armor", "suits of armor"}};
    return names[what][amount == 1 ? 0 : 1];
}

std::string text(EOutfit what, int amount) {
    return std::to_string(amount) + " " + name(what, amount);
}

JOBS craft_of(EOutfit what) {
    return what == ARMOR ? JOB_BLACKSMITH : JOB_TAILOR;
}

bool wears(const cBuilding& building) {
    switch (building.type()) {
        case BuildingType::THEATRE:
        case BuildingType::ARENA:   return true;
        case BuildingType::BROTHEL: return building.brothel_class() != establishment::EClass::DIVE;
        default:                    return false;
    }
}

EOutfit kind_of(const cBuilding& building) {
    switch (building.type()) {
        case BuildingType::THEATRE: return COSTUME;
        case BuildingType::ARENA:   return ARMOR;
        default:                    return GOWN;
    }
}

int needed(const cBuilding& building) {
    if (!wears(building)) return 0;
    if (building.type() == BuildingType::THEATRE) {
        const auto* play = dressed_play(building);
        return play ? play->Roles : 0;
    }
    int count = 0;
    building.girls().visit([&](const sGirl& girl) { count += wears_one(building, girl); });
    return count;
}

int owned(const cBuilding& building) {
    if (building.type() == BuildingType::THEATRE) {
        const auto* play = dressed_play(building);
        return play ? play->Costumes : 0;
    }
    return std::min(needed(building), static_cast<int>(std::ceil(building.m_Outfits - 1e-6)));
}

int ordered(const cBuilding& building) {
    const int need = needed(building);
    if (building.type() == BuildingType::THEATRE) return std::max(0, need - owned(building));
    // a week of wear on top, so that nobody goes without at the end of the week
    const double wanted = need * (1.0 + 1.0 / WEEKS) - building.m_Outfits;
    return std::max(0, static_cast<int>(std::ceil(wanted - 1e-6)));
}

double share(const cBuilding& building) {
    const int need = needed(building);
    return need > 0 ? std::min(1.0, double(owned(building)) / need) : 0.0;
}

double factor(const cBuilding& building) {
    return 1.0 + BONUS / 100.0 * share(building);
}

double armor_factor(const cBuilding& arena, const sGirl& girl) {
    const bool own = girl.get_num_item_equiped(sInventoryItem::Armor) > 0 || kit::wears_armor(girl);
    return own ? 1.0 + BONUS / 100.0 : factor(arena);
}

void add(cBuilding& building, int amount) {
    if (auto* house = dynamic_cast<sTheatre*>(&building)) {
        auto* play = house->next() ? house->next() : house->current();
        if (play) play->Costumes = std::min(play->Roles, play->Costumes + amount);
        return;
    }
    building.m_Outfits += amount;
}

int orders(JOBS craft) {
    int count = 0;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (wears(*building) && craft_of(kind_of(*building)) == craft) count += ordered(*building);
    }
    return count;
}

int work(cBuilding& workshop, JOBS craft, int& points, std::string& text) {
    int made = 0;
    int& begun = workshop.m_OrderWork[craft == JOB_BLACKSMITH ? 1 : 0];
    for (const auto& building : g_Game->buildings().buildings()) {
        if (!wears(*building) || craft_of(kind_of(*building)) != craft) continue;
        const EOutfit what = kind_of(*building);
        int here = 0;
        for (int left = ordered(*building); left > 0 && points > 0; --left) {
            const int used = std::min(points, WORK - begun);
            if (begun + used >= WORK && !g_Game->gold().consumable_cost(MATERIALS)) return made;
            points -= used;
            begun += used;
            if (begun < WORK) break;
            begun = 0;
            add(*building, 1);
            workshop.m_CraftCost += MATERIALS;
            ++workshop.m_OutfitsMade[what];
            ++here;
        }
        if (here > 0) text += "\n" + outfits::text(what, here) + " for " + building->name();
        made += here;
    }
    return made;
}

void week() {
    for (const auto& building : g_Game->buildings().buildings()) {
        if (!wears(*building)) continue;
        const EOutfit what = kind_of(*building);
        // the workshop had its chance this week
        int amount = building->buy_outfits() ? ordered(*building) : 0;
        amount = std::clamp(amount, 0, std::max(0, g_Game->gold().ival()) / PRICE);
        if (amount > 0) {
            add(*building, amount);
            const int cost = amount * PRICE;
            if (what == COSTUME) building->m_Finance.theatre_cost(cost);
            else if (what == ARMOR) building->m_Finance.arena_costs(cost);
            else building->m_Finance.building_upkeep(cost);
            building->AddMessage("Bought in the town: " + text(what, amount) + " for " + std::to_string(cost) + " gold.");
        }
        if (what != COSTUME) {
            building->m_Outfits = std::max(0.0, building->m_Outfits - double(needed(*building)) / WEEKS);
        }
    }
}
}
