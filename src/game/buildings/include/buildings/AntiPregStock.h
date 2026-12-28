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

#ifndef WM_ANTIPREGSTOCK_H
#define WM_ANTIPREGSTOCK_H

#include "tinyxml2.h"

/// The anti-pregnancy potions of a building or of the dungeon.
struct sAntiPregStock {
    int  Potions = 0;           ///< in stock
    int  Used = 0;              ///< taken since the week was last processed
    bool AutoBuy = false;       ///< buy a potion whenever a girl needs one, instead of taking it from the stock

    /// Whether a girl who needs a potion would get one.
    bool available() const { return AutoBuy || Potions > 0; }
    /// A girl needs a potion: takes it from the stock, or buys it. False if there is none for her.
    bool provide();
    /// How many more potions fit into the store.
    int  room() const;
    /// Puts up to `amount` potions into the store and returns how many fitted in. Does not pay for them.
    int  add(int amount);

    void save_xml(tinyxml2::XMLElement& root) const;
    void load_xml(const tinyxml2::XMLElement& root);
};

#endif //WM_ANTIPREGSTOCK_H
