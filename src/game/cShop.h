/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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

#ifndef CRAZYS_WM_MOD_CSHOP_H
#define CRAZYS_WM_MOD_CSHOP_H

#include <vector>
#include <string>
#include <functional>
#include "Inventory.h"

class cGoldBase;
class sInventoryItem;
class sGirl;

/*!
 * \brief The shop allows the player (and girls) to purchase some items.
 * \details Each week, the shop carries a certain selection of items. The
 * number of items is based on a (mostly) fixed shop capacity, and on the
 * number of items sold in the preceeding week.
 */
class cShop {
public:
    explicit cShop(int capacity);

    // iterate items
    template<class F>
    void IterateItems(F&& callback) const {
        for(auto& item : m_Inventory.all_items()) {
            callback(item.first, item.second.count);
        }
    }

    /// fill up the shop's inventory after the end of the week.
    void RestockShop();

    /// The shelves are part of a save.
    void save(tinyxml2::XMLElement& root);
    void load(const tinyxml2::XMLElement& root);

    /// Gets a direct reference to the inventory
    const Inventory& GetInventory() const {
        return m_Inventory;
    }

    /// returns whether the shop's inventory is emtpy
    bool empty() const { return m_Inventory.empty(); }

    /// returns how many items `name` are in the shop.
    int CountItem(const std::string& name) const;

    /// Returns a randomly selected item.
    const sInventoryItem* GetRandomItem();

    /// Takes an item off the shelves completely (also infinite ones).
    void RemoveItem(const sInventoryItem* item);

    /// The shop buys 'amount' items from the player: they are put on the shelves.
    void SellItem(const sInventoryItem* item, int amount);

    /// Puts 'count' items on the shelves. Returns how many were added.
    int AddItem(const sInventoryItem* item, int count);

    // Buy an item -- remove `amount` many from the shop's inventory. Returns the amount of items removed from the
    // shop's inventory.
    int BuyItem(const sInventoryItem *item, int amount);

    // girl shopping
    bool GirlWantsItem(const sGirl& girl, const sInventoryItem& item) const;
    /// girl buys selected item if possible (she can pay, wants room for it and the shop has it; it is taken off the
    /// shelves); returns true if bought
    bool GirlBuyItem(sGirl& girl, const sInventoryItem& item);

    /// Beasts for the arena (stage 3 of the changes to the buildings): dearer than a farm sells them, and few.
    static constexpr int BEAST_PRICE = 120;
    static constexpr int BEASTS_PER_WEEK = 5;
    /// How many it still has this week.
    int beasts() const { return m_Beasts; }
    /// Buys up to `amount` into the player's store, as long as the shop has some and he can pay. The gold is booked
    /// to `account`, or taken from his purse. Returns how many.
    int buy_beasts(int amount, cGoldBase* account = nullptr);
private:
    int m_Beasts = BEASTS_PER_WEEK;
    int m_Capacity;                             // basic amount of items the shop carries
    Inventory m_Inventory;
};


#endif //CRAZYS_WM_MOD_CSHOP_H
