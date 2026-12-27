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
#include <algorithm>
#include <climits>
#include "cItemTransfer.h"
#include "TownDemand.h"
#include "IGame.h"
#include "cGold.h"
#include "cGirls.h"
#include "cInventory.h"
#include "cShop.h"
#include "Inventory.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "character/predicates.h"

using namespace item_transfer;

sResult item_transfer::transfer_items(IItemHolder& from, IItemHolder& to, const sInventoryItem* item, int wanted) {
    sResult result;
    result.Requested = wanted;
    if(!item || wanted <= 0) {
        return result;
    }

    eLimit source_limit = eLimit::None;
    int available = from.max_take(item, wanted, source_limit);
    int space = to.free_space(item);

    int amount = std::min(available, space);
    if(amount < wanted) {
        // Report the first thing that went wrong. If the target is full, that is what the player has to know,
        // otherwise the source could not provide all items.
        result.Limit = (space < available) ? eLimit::Space : source_limit;
    }

    if(amount > 0) {
        // This pays for the items, so we only take what we are going to hand over.
        amount = from.take_item(item, amount);
        to.give_item(item, amount);
        result.Moved = amount;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// Player

int cPlayerItems::max_take(const sInventoryItem* item, int wanted, eLimit& limit) const {
    int have = g_Game->player().inventory().get_num_items(item);
    if(have < wanted) {
        limit = eLimit::Stock;
        return have;
    }
    return wanted;
}

int cPlayerItems::take_item(const sInventoryItem* item, int amount) {
    return g_Game->player().inventory().remove_item(item, amount);
}

int cPlayerItems::free_space(const sInventoryItem* item) const {
    return g_Game->player().inventory().free_space(item);
}

void cPlayerItems::give_item(const sInventoryItem* item, int amount) {
    g_Game->player().inventory().add_item(item, amount);
}

// ---------------------------------------------------------------------------------------------------------------------
// Shop

int cShopItems::max_take(const sInventoryItem* item, int wanted, eLimit& limit) const {
    int amount = wanted;
    int stock = g_Game->shop().GetInventory().get_num_items(item);
    // infinite items never run out (if the shop carries them at all)
    if(item->m_Infinite && stock > 0)
        stock = INT_MAX;
    if(stock < amount) {
        amount = stock;
        limit = eLimit::Stock;
    }

    // we can only buy what we can pay. Binary search for the largest affordable number (this used to count down
    // one by one, which takes up to 'amount' steps, e.g. for many infinite items).
    auto can_pay = [&](int n) { return g_Game->gold().afford(static_cast<double>(item->m_Cost) * n); };
    int affordable = amount;
    if(amount > 0 && !can_pay(amount)) {
        int lo = 0, hi = amount;        // can_pay(lo) is true (0 items are free), can_pay(hi) is false
        while(hi - lo > 1) {
            int mid = lo + (hi - lo) / 2;
            if(can_pay(mid)) lo = mid; else hi = mid;
        }
        affordable = lo;
    }
    if(affordable < amount) {
        amount = affordable;
        limit = eLimit::Money;
    }
    return amount;
}

int cShopItems::take_item(const sInventoryItem* item, int amount) {
    int bought = g_Game->shop().BuyItem(item, amount);
    g_Game->gold().item_cost(static_cast<double>(item->m_Cost) * bought);
    return bought;
}

int cShopItems::free_space(const sInventoryItem*) const {
    // the shop buys everything; the items end up on its shelves (see give_item).
    return INT_MAX;
}

void cShopItems::give_item(const sInventoryItem* item, int amount) {
    // the usual price for selling, and less for more of the same kind in a week
    g_Game->gold().item_sales(g_Game->town_demand().sell(*item, amount));
    // sold items are no longer destroyed, they can be bought back
    g_Game->shop().SellItem(item, amount);
}

// ---------------------------------------------------------------------------------------------------------------------
// Girls

cGirlItems::cGirlItems(std::shared_ptr<sGirl> girl, const bool* auto_use) :
    m_Girl(std::move(girl)), m_AutoUse(auto_use) {
}

int cGirlItems::max_take(const sInventoryItem* item, int wanted, eLimit& limit) const {
    int have = m_Girl->inventory().get_num_items(item);
    if(have < wanted) {
        limit = eLimit::Stock;
        return have;
    }
    return wanted;
}

int cGirlItems::take_item(const sInventoryItem* item, int amount) {
    int num_taken = m_Girl->remove_item(item, amount);
    if (item->m_Badness >= 20)    // happy to get rid of bad items
        m_Girl->happiness(5);
    else    // sad to see good items go
    {
        int happiness = g_Game->inventory_manager().HappinessFromItem(item);
        m_Girl->happiness(-happiness);
    }
    return num_taken;
}

int cGirlItems::free_space(const sInventoryItem* item) const {
    return m_Girl->inventory().free_space(item);
}

void cGirlItems::give_item(const sInventoryItem* item, int amount) {
    for(; amount > 0; --amount) {
        int goodbad = item->m_Badness;
        g_Game->push_message(gift_reaction_text(goodbad, m_Girl->pclove(), *m_Girl), 0);

        if (goodbad < 20) {
            int happiness = g_Game->inventory_manager().HappinessFromItem(item);

            // the first good gift of the week is a reward that makes her more willing; spamming gifts does not
            auto& tracker = m_Girl->m_ObedienceTracker;
            if (!tracker.Rewarded) {
                tracker.Rewarded = true;
                obedience::change(*m_Girl, item->m_Cost >= 100 ? 2 : 1, "gift");
            }
            m_Girl->happiness(happiness);
            m_Girl->pclove(happiness + 1);
            m_Girl->pcfear(-1);
        }

        m_Girl->add_item(item);
        if (m_AutoUse && *m_AutoUse && item->m_Type != sInventoryItem::Misc) {
            m_Girl->equip(item, false);
        }
    }
}

std::string cGirlItems::full_message() const {
    return m_Girl->FullName() + " cannot carry more of these.";
}

bool item_transfer::can_equip_more(const sGirl& girl, const sInventoryItem* item) {
    if(!item || !g_Game->inventory_manager().IsItemEquipable(item))
        return false;
    // wearing all of them already? Then there is nothing left to put on.
    if(girl.inventory().num_equipped(item) >= girl.inventory().get_num_items(item))
        return false;
    return girl.can_equip(item);
}

bool item_transfer::can_unequip(const sGirl& girl, const sInventoryItem* item) {
    if(!item || !g_Game->inventory_manager().IsItemEquipable(item))
        return false;
    return girl.inventory().num_equipped(item) > 0;
}

std::string item_transfer::gift_reaction_text(int goodbad, int HateLove, const sGirl& girl)
{
    std::string message;
    if (goodbad < 20)
    {
        if (HateLove < -80)         message = "She grudgingly accepts the gift, but makes it clear that she still thinks that you rate slightly below a toad in her worldview.";
        else if (HateLove < -60)    message = "She takes your gift in hand, looks at it, looks at you, than walks away without a word.";
        else if (HateLove < -40)
        {
            if (girl.has_active_trait(traits::YOUR_DAUGHTER))
            {
                message = "Are you trying to make up for being an ass dad?"; //hopefully this works.. will add more
            }
            else message = "You know, if you wanted to fuck, you shoulda just said so.  That way I'd have had more fun saying no.";
        }
        else if (HateLove < -20)
        {
            if (girl.has_active_trait(traits::YOUR_DAUGHTER))
            {
                message = "You still have a long way to go if you want me to like you dad."; //hopefully this works.. will add more CRAZY
            }
            else message = "If you think giving me pretty things will get you between my legs, you're wrong!";
        }
        else if (HateLove < 0)        message = "She is shocked you would give her anything nice.";
        else if (HateLove < 20)        message = "She is happy with the gift.";
        else if (HateLove < 40)        message = "She is happy with the gift and thanks you.";
        else if (HateLove < 60)        message = "She is happy with the gift and gives you a big hug.";
        else if (HateLove < 80)        message = "She is happy with the gift and gives you a big hug and a kiss on the cheek.";
        else
        {
            if (girl.has_active_trait(traits::YOUR_DAUGHTER)) message = "She is happy with the gift and gives you a big hug and a kiss on the cheek saying she loves her daddy."; //hopefully this works.. will add more
            else if (!likes_men(girl)) message = "She is happy with the gift and gives you a big hug and a kiss on the cheek and says that if you weren't a \"man\" she might have to show you how much she loved that gift.";
            else /*                                   */    message = "She is happy with the gift and gives you a big hug and kisses you hard.  After the kiss she whispers to you to see her later so she can thank you \"properly\".";
        }
    }
    else
    {
        if (HateLove < -80)            message = "'Wow, what's next?  A dead rat?  Your shit sucks almost as bad as your technique!";
        else if (HateLove < -60)    message = "She takes your gift in hand, looks at it, looks at you, than walks away without a word.";
        else if (HateLove < -40)    message = "Hey, present for you!' 'Fuck off and die!";
        else if (HateLove < -20)    message = "'Fuck off, and take your cheap garbage with you!";
        else if (HateLove < 0)        message = "She doesn't seem happy with the gift.  But has come to expect this kinda thing from you.";
        else if (HateLove < 20)        message = "She doesn't seem happy with the gift.";
        else if (HateLove < 40)        message = "She doesn't seem happy with the gift and looks a little sad.";
        else if (HateLove < 60)        message = "She doesn't seem happy with the gift and looks sad.";
        else if (HateLove < 80)        message = "She doesn't seem happy with the gift and tears can be seen in her eyes.";
        else
        {
            if (girl.has_active_trait(traits::YOUR_DAUGHTER)) message = "She looks at you and says \"Why would you give me such a thing daddy?\"."; //hopefully this works.. will add more
            else /*                                   */    message = "She can't belive you would give her such a gift and runs off crying.";
        }
    }
    return message;
}

