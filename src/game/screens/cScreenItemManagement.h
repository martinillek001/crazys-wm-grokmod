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
#pragma once

#include <memory>
#include <SDL3/SDL_rect.h>
#include "cGameWindow.h"
#include "cItemTransfer.h"

struct sInventoryItem;
class IListBox;
class cGirlSheetView;
class cRowDrag;

struct sItemTransferSide {
    int sell10_id;
    int sellall_id;
    int buy10_id;
    int shift_id;
    IListBox* owners_list;
    int items_id;
    int equip_id;
    int unequip_id;
    int detail_id;      // `J` Added for .06.02.39
    int header_id;      // the heading over the items: whose they are

    std::vector<const sInventoryItem*> items;
    std::vector<int> counts;    // how many of each item the owner has
    int selected_owner = -1;
    int selected_item = -2;

    /// What was selected the last time, so that it can be restored when the screen is opened again. Owners are
    /// remembered by the girl (their position in the list changes when girls come and go), items by the item.
    std::shared_ptr<sGirl> selected_girl;
    bool         owner_is_girl = false;
    const sInventoryItem* selected_item_ptr = nullptr;
    int owners_scroll = 0;
    int items_scroll = 0;
};

class IInventoryProvider {
    // everything to which an inventory item can be transferred
public:
    virtual ~IInventoryProvider() = default;
    virtual FormattedCellData get_data(int filter, const std::string& column) const = 0;
    virtual std::string get_details() const { return "-"; }
    virtual void enumerate_items(const std::function<void(const sInventoryItem *, int)> &callback) const = 0;

    /// The girl whose inventory this is, or nullptr if it is not a girl's inventory.
    virtual std::shared_ptr<sGirl> girl() const { return nullptr; }

    /// the part that moves items around.
    virtual item_transfer::IItemHolder& holder() = 0;
    virtual bool equippable(const sInventoryItem *item, bool equip) const = 0;
};

class cScreenItemManagement : public cGameWindow
{
public:
    enum Side {
        Left = 0,
        Right = 1
    };
private:
    int desc_id;        // Item Description text: the card of the selected item goes there
    int filter_id;        // Filter list
    int autouse_id;        // Autouse items checkbox

    void load_ids(sItemTransferSide& target, Side side);
    void init_side(sItemTransferSide& target, int owner, int item);

    void remember_selection(sItemTransferSide& side);
    int find_owner(const sItemTransferSide& side) const;
    void restore_item_selection(sItemTransferSide& side);

    sItemTransferSide m_LeftData;
    sItemTransferSide m_RightData;

    void set_ids() override;

    std::vector<std::unique_ptr<IInventoryProvider>> m_OwnerList;

    void AddGirlsFromBuilding(cBuilding * brothel);

    /// The card of the item selected last, on the side where it was selected.
    std::unique_ptr<cGirlSheetView> m_Card;
    Side m_CardSide = Left;
    const sInventoryItem* m_CardItem = nullptr;
    void update_card();

    /// An item dragged from the items of one side to the other side, which moves it there (like the Move button).
    std::unique_ptr<cRowDrag> m_Drag;
    /// Where the items of a side can be dropped: its owners and its items.
    SDL_Rect drop_area(Side side) const;
    bool drop_on(Side to, int x, int y) const;
    void draw_drag();
public:
    cScreenItemManagement();
    ~cScreenItemManagement() override;

    void init(bool back) override;
    void process() override {};
    void update_button_states(Side side);
    void update_equip_buttons(const sItemTransferSide& data);

    void attempt_transfer(Side transfer_from, int num = 1);
    void refresh_item_list(Side which_list);

    void change_equip(Side, bool equip);

    void on_select_filter(int selection);
    void on_select_item(Side side, int selected);

    void sync_owner_selection(const sItemTransferSide& side);

    void update_details(const sItemTransferSide& target);

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    // for tests
    cGirlSheetView& card() { return *m_Card; }
    const sItemTransferSide& side(Side which) const { return which == Left ? m_LeftData : m_RightData; }
    int filter_list_id() const { return filter_id; }
    int owner_index(const std::shared_ptr<sGirl>& girl) const;
    bool dragging() const;
};
