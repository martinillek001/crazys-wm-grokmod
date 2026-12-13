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
#ifndef WM_CITEMTRANSFER_H
#define WM_CITEMTRANSFER_H

/// The logic behind the item management screen (buying, selling and handing out items), without any UI.

#include <memory>
#include <string>

class sInventoryItem;
class sGirl;

namespace item_transfer {
    /// Why fewer items than requested could be moved.
    enum class eLimit {
        None,       ///< everything could be moved
        Stock,      ///< the source does not have that many items
        Money,      ///< the player cannot pay for that many items
        Space       ///< the target cannot hold that many items
    };

    struct sResult {
        int Requested = 0;
        int Moved = 0;
        eLimit Limit = eLimit::None;
    };

    /// Something that can hold items: The player, the shop or a girl.
    class IItemHolder {
    public:
        virtual ~IItemHolder() = default;

        /// How many of the 'wanted' items can be taken from this holder right now. If that is fewer, 'limit' is set
        /// to the reason.
        virtual int max_take(const sInventoryItem* item, int wanted, eLimit& limit) const = 0;
        /// Takes (at most 'max_take' many) items out of this holder, with all the side effects that has (like
        /// paying for the items). Returns the number of items taken.
        virtual int take_item(const sInventoryItem* item, int amount) = 0;
        /// How many more items of this kind this holder can receive.
        virtual int free_space(const sInventoryItem* item) const = 0;
        /// Gives 'amount' items to this holder. The caller has made sure that they fit ('free_space').
        virtual void give_item(const sInventoryItem* item, int amount) = 0;
        /// The text to show if the holder cannot receive all items.
        virtual std::string full_message() const { return "The inventory is full."; }
    };

    /// Moves up to 'wanted' items from 'from' to 'to'. Only as many items are taken from 'from' as 'to' can receive,
    /// and (for the shop) as the player can pay for, so nothing is ever paid for, lost or refunded.
    sResult transfer_items(IItemHolder& from, IItemHolder& to, const sInventoryItem* item, int wanted);

    /// The items of the player.
    class cPlayerItems : public IItemHolder {
    public:
        int max_take(const sInventoryItem* item, int wanted, eLimit& limit) const override;
        int take_item(const sInventoryItem* item, int amount) override;
        int free_space(const sInventoryItem* item) const override;
        void give_item(const sInventoryItem* item, int amount) override;
        std::string full_message() const override { return "Your inventory is full."; }
    };

    /// The shop. Taking items out of it means buying them; items that are given to it are sold (and gone).
    class cShopItems : public IItemHolder {
    public:
        int max_take(const sInventoryItem* item, int wanted, eLimit& limit) const override;
        int take_item(const sInventoryItem* item, int amount) override;
        int free_space(const sInventoryItem* item) const override;
        void give_item(const sInventoryItem* item, int amount) override;
    };

    /// The items of a girl. Gifts make her happy (or not), and can be used right away.
    class cGirlItems : public IItemHolder {
    public:
        /// If 'auto_use' points to a true value, gifts are equipped right away.
        explicit cGirlItems(std::shared_ptr<sGirl> girl, const bool* auto_use = nullptr);

        int max_take(const sInventoryItem* item, int wanted, eLimit& limit) const override;
        int take_item(const sInventoryItem* item, int amount) override;
        int free_space(const sInventoryItem* item) const override;
        void give_item(const sInventoryItem* item, int amount) override;
        std::string full_message() const override;

        const std::shared_ptr<sGirl>& girl() const { return m_Girl; }
    private:
        std::shared_ptr<sGirl> m_Girl;
        const bool* m_AutoUse;
    };

    /// Can she equip another one of these? That needs a free slot for this type of item, and an item that is not
    /// yet worn: Girls with a single ring that she is already wearing cannot equip it again.
    bool can_equip_more(const sGirl& girl, const sInventoryItem* item);
    /// Does she wear at least one of these?
    bool can_unequip(const sGirl& girl, const sInventoryItem* item);

    /// What she says about a gift.
    std::string gift_reaction_text(int badness, int hate_love, const sGirl& girl);
}

#endif //WM_CITEMTRANSFER_H
