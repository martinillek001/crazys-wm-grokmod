/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "buildings/AntiPregStock.h"

#include <algorithm>
#include "IGame.h"
#include "cGold.h"
#include "cTariff.h"

bool sAntiPregStock::provide() {
    if (AutoBuy) {
        // beyond the number in stock, the supplier delivers at once, for five times the price
        const int price = g_Game->tariff().anti_preg_price(1) * (Potions < Used ? 5 : 1);
        g_Game->gold().consumable_cost(price);
        Used++;
        return true;
    }
    if (Potions > 0) {
        Used++;
        Potions--;
        return true;
    }
    return false;
}

int sAntiPregStock::room() const {
    return std::max(0, g_Game->MaxSupplies() - Potions);
}

int sAntiPregStock::add(int amount) {
    const int added = std::min(amount, room());
    Potions += added;
    return added;
}

void sAntiPregStock::save_xml(tinyxml2::XMLElement& root) const {
    root.SetAttribute("AntiPregPotions", Potions);
    root.SetAttribute("AntiPregUsed", Used);
    root.SetAttribute("KeepPotionsStocked", AutoBuy);
}

void sAntiPregStock::load_xml(const tinyxml2::XMLElement& root) {
    root.QueryIntAttribute("AntiPregPotions", &Potions);
    root.QueryIntAttribute("AntiPregUsed", &Used);
    root.QueryBoolAttribute("KeepPotionsStocked", &AutoBuy);
}
