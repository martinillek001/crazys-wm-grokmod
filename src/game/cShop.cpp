#include <algorithm>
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

#include "cInventory.h"
#include "cShop.h"
#include "character/sGirl.h"
#include "cGirls.h"
#include "IGame.h"
#include "cGold.h"
#include "sStorage.h"

namespace settings {
    extern const char* WORLD_SHOP_UPDATE;
}

bool is_warrior(const sGirl& girl) {
    return girl.has_active_trait(traits::ADVENTURER) || girl.has_active_trait(traits::ASSASSIN) ||
        girl.combat() >= 50 || girl.magic() >= 50;
}

bool cShop::GirlWantsItem(const sGirl& girl, const sInventoryItem& item) const {
    if (girl.has_item(&item)            // if she already has one
        || girl.m_Money - item.m_Cost < 0)             // or if she can't afford it
        return false;                                // skip it

    if (!g_Dice.percent(item.m_GirlBuyChance))
        return false;

    switch (item.m_Type) {
        default: return true;
        case sInventoryItem::Armband:
        case sInventoryItem::SmWeapon:
            if(is_warrior(girl)) {
                int magic = 0, combat = 0;
                for (const auto &curEffect : item.m_Effects)
                {
                    if (curEffect.m_EffectID == SKILL_COMBAT)    combat += curEffect.m_Amount;
                    if (curEffect.m_EffectID == SKILL_MAGIC)    magic += curEffect.m_Amount;
                }
                if ((girl.combat() >= girl.magic() && combat >= magic) ||    // if the girl favors combat and the item favors combat
                    (girl.magic() >= girl.combat() && magic >= combat))    // or if the girl favors magic and the item favors magic
                {
                    return true;        // buy it
                }
            }
            return false;
    }
    return true;
}

bool cShop::GirlBuyItem(sGirl& girl, const sInventoryItem& item) {
    int MaxItems = 1;
    bool AutoEquip = true;
    switch (item.m_Type) {
        default:
            MaxItems = 1;
            break;
        case sInventoryItem::Ring:
            MaxItems = 8;
            break;
        case sInventoryItem::Food:
        case sInventoryItem::Makeup:
        case sInventoryItem::Misc:
            MaxItems = 15; AutoEquip = false;
            break;
        case sInventoryItem::Armband:
        case sInventoryItem::SmWeapon:
            MaxItems = 2;
            break;
    }

    // cannot afford it
    if(girl.m_Money < item.m_Cost) return false;

    // the shop must have the item on its shelves
    if(m_Inventory.get_num_items(&item) <= 0) return false;

    if (cGirls::GetNumItemType(girl, item.m_Type) >= MaxItems)
    {
        // if she has enough of this type, she won't buy more unless it's better than what she has
        auto nicerThan = cGirls::GetWorseItem(girl, (int)item.m_Type, item.m_Cost);
        if (!nicerThan)
        {
            return false;
        }
        // found a worse item of the same type in her inventory
        cGirls::SellInvItem(girl, nicerThan);
    }

    // she takes the item off the shelves (like the player does), so other buyers cannot get the same one
    if(BuyItem(&item, 1) < 1) return false;
    girl.m_Money -= item.m_Cost;
    girl.add_item(&item);
    if (AutoEquip) girl.equip(&item, false);    // MYR: Check temp value
    return true;

}

const sInventoryItem* cShop::GetRandomItem() {
    if(m_Inventory.empty())
        return nullptr;

    int index = g_Dice % m_Inventory.all_items().size();
    auto it = m_Inventory.all_items().begin();
    std::advance(it, index);
    return it->first;
}

cShop::cShop(int capacity) : m_Capacity(capacity) {

}

int cShop::CountItem(const std::string &name) const {
    return m_Inventory.get_num_items(name);
}

int cShop::AddItem(const sInventoryItem* item, int count) {
    return m_Inventory.add_item(item, count);
}

int cShop::BuyItem(const sInventoryItem *item, int amount) {
    // Infinite items never run out while the shop carries them. (They used to be stocked 1000 times and could be
    // bought out until the next restock.)
    if(item && item->m_Infinite && m_Inventory.get_num_items(item) > 0) {
        return std::max(0, amount);
    }
    return m_Inventory.remove_item(item, amount);
}

void cShop::RemoveItem(const sInventoryItem* item) {
    m_Inventory.remove_item(item, m_Inventory.get_num_items(item));
}

void cShop::SellItem(const sInventoryItem* item, int amount) {
    // Items sold to the shop are put on its shelves, so they can be bought back (at the full price). Infinite items
    // that are already stocked do not change.
    if(!item || amount <= 0) return;
    if(item->m_Infinite && m_Inventory.get_num_items(item) > 0) return;
    m_Inventory.add_item(item, amount);
}

void cShop::save(tinyxml2::XMLElement& root) {
    m_Inventory.save_to_xml(root);
    root.SetAttribute("Beasts", m_Beasts);
}

void cShop::load(const tinyxml2::XMLElement& root) {
    m_Inventory.all_items().clear();
    m_Inventory.load_from_xml(root, nullptr);
    m_Beasts = std::clamp(root.IntAttribute("Beasts", BEASTS_PER_WEEK), 0, int(BEASTS_PER_WEEK));
}

int cShop::buy_beasts(int amount, cGoldBase* account) {
    amount = std::clamp(amount, 0, std::min(m_Beasts, std::max(0, g_Game->gold().ival()) / BEAST_PRICE));
    if (amount == 0) return 0;
    if (account) account->arena_costs(amount * BEAST_PRICE);
    else if (!g_Game->gold().item_cost(amount * BEAST_PRICE)) return 0;
    m_Beasts -= amount;
    g_Game->storage().add_to_beasts(amount);
    return amount;
}

void cShop::RestockShop() {
    m_Beasts = BEASTS_PER_WEEK;
    // remove x% of old items
    sPercent update_chance = g_Game->settings().get_percent(settings::WORLD_SHOP_UPDATE);
    for(auto it = m_Inventory.all_items().begin(); it != m_Inventory.all_items().end(); ) {
        if(g_Dice.percent(update_chance)) {
            it = m_Inventory.all_items().erase(it);
        } else {
            it = ++it;
        }
    }

    // fill up again
    while(m_Inventory.all_items().size() < m_Capacity) {
        // find a random item
        const sInventoryItem* item = g_Game->inventory_manager().GetRandomItem();
        if(!item) break;        // supplier is all out :(

        // check spawn chance
        int chance = g_Dice.d100();
        if (!(item->m_Rarity == Item_Rarity::COMMON ||
            (item->m_Rarity == Item_Rarity::SHOP50 && chance <= 50) ||
            (item->m_Rarity == Item_Rarity::SHOP25 && chance <= 25) ||
            (item->m_Rarity == Item_Rarity::SHOP05 && chance <= 5))) {
            continue;
        }

        // check duplicates
        m_Inventory.add_item(item, 1);
    }
}
