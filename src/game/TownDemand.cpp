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

#include "TownDemand.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <tinyxml2.h>
#include "IGame.h"
#include "cGameSettings.h"
#include "buildings/cBuilding.h"

namespace settings {
    extern const char* MONEY_SELL_ITEM;
}

namespace town_demand {
namespace {
    /// What a thing sells for in full.
    double full_price(const sInventoryItem& item) {
        return g_Game->settings().get_percent(settings::MONEY_SELL_ITEM).as_ratio() * double(item.m_Cost);
    }

    const char* const KEYS[NUM_KINDS] = {"Food", "Drinks", "Toys", "Alchemy", "Beasts",
                                         "Jewelry", "Clothes", "Shoes", "Arms", "Sundries"};
}

EKind kind_of(produce::EProduce what) {
    static_assert(int(FOOD) == int(produce::FOOD) && int(BEASTS) == int(produce::BEASTS));
    return static_cast<EKind>(what);
}

EKind kind_of(const sInventoryItem& item) {
    switch (item.m_Type) {
        case sInventoryItem::Ring:
        case sInventoryItem::Necklace:
        case sInventoryItem::Armband:     return JEWELRY;
        case sInventoryItem::Dress:
        case sInventoryItem::Underwear:
        case sInventoryItem::Hat:
        case sInventoryItem::Glasses:
        case sInventoryItem::Swimsuit:    return CLOTHES;
        case sInventoryItem::Shoes:       return SHOES;
        case sInventoryItem::Weapon:
        case sInventoryItem::SmWeapon:
        case sInventoryItem::Armor:
        case sInventoryItem::Helmet:
        case sInventoryItem::Combatshoes:
        case sInventoryItem::Shield:      return ARMS;
        default:                          return SUNDRIES;
    }
}

const char* name(EKind kind) {
    static const char* const names[NUM_KINDS] = {"food", "drinks", "handmade goods", "alchemy items", "beasts",
                                                 "jewelry", "clothes", "shoes", "weapons and armor",
                                                 "treats, potions and sundries"};
    return names[kind];
}

double pays(double before, double worth) {
    double gold = 0;
    double left = std::max(0.0, worth);
    before = std::max(0.0, before);
    double share = 1;
    for (double end : {double(STEP), 2.0 * STEP}) {
        const double part = std::min(left, std::max(0.0, end - before));
        gold += part * share;
        left -= part;
        before += part;
        share /= 2;
    }
    return gold + left * share;
}

int materials(int worth) {
    return std::max(worth * 3 / 5, worth - 10 * (int)std::sqrt(std::max(0, worth)));
}

double cTownDemand::offer(EKind kind, double worth) const {
    return pays(m_Sold[kind], worth);
}

double cTownDemand::sell(EKind kind, double worth) {
    const double gold = offer(kind, worth);
    m_Sold[kind] += std::max(0.0, worth);
    return gold;
}

double cTownDemand::offer(const sInventoryItem& item, int amount) const {
    const double price = full_price(item);
    const int cost = materials(int(price));
    return double(cost) * amount + offer(kind_of(item), (price - cost) * amount);
}

double cTownDemand::sell(const sInventoryItem& item, int amount) {
    const double gold = offer(item, amount);
    const double price = full_price(item);
    m_Sold[kind_of(item)] += (price - materials(int(price))) * std::max(0, amount);
    return gold;
}

void cTownDemand::week_end() {
    m_LastWeek = m_Sold;
    m_Sold.fill(0);
}

void cTownDemand::reset() {
    m_LastWeek.fill(0);
    m_Sold.fill(0);
}

void cTownDemand::save(tinyxml2::XMLElement& el) const {
    for (int i = 0; i < NUM_KINDS; ++i) {
        if (m_Sold[i] > 0) el.SetAttribute(KEYS[i], m_Sold[i]);
        if (m_LastWeek[i] > 0) el.SetAttribute((std::string("Last") + KEYS[i]).c_str(), m_LastWeek[i]);
    }
}

void cTownDemand::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    for (int i = 0; i < NUM_KINDS; ++i) {
        m_Sold[i] = std::max(0.0, el->DoubleAttribute(KEYS[i], 0));
        m_LastWeek[i] = std::max(0.0, el->DoubleAttribute((std::string("Last") + KEYS[i]).c_str(), 0));
    }
}

std::string enough_text(const cBuilding& building) {
    std::vector<EKind> kinds;
    if (building.type() == BuildingType::WORKSHOP) kinds = {JEWELRY, CLOTHES, SHOES, ARMS, SUNDRIES};
    else if (building.type() == BuildingType::FARM) kinds = {FOOD, DRINKS, TOYS, ALCHEMY, BEASTS, SUNDRIES};
    std::string half, quarter;
    for (EKind kind : kinds) {
        const double sold = g_Game->town_demand().sold(kind);
        if (sold <= STEP) continue;
        std::string& list = sold > 2 * STEP ? quarter : half;
        list += (list.empty() ? "" : ", ") + std::string(name(kind));
    }
    if (half.empty() && quarter.empty()) return "";
    std::string text = "The town had more than it needs this week. ";
    if (!half.empty()) text += "It paid only half for a part of these: " + half + ". ";
    if (!quarter.empty()) text += "It paid only a quarter for a part of these: " + quarter + ". ";
    return text + "Goods of another kind would sell in full.";
}
}
