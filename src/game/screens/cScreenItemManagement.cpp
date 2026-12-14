/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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
#include <sstream>
#include <xml/util.h>
#include "interface/sColor.h"
#include "cScreenItemManagement.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "widgets/IListBox.h"
#include "widgets/cTextItem.h"
#include "cTariff.h"
#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"
#include "cGirls.h"
#include "IGame.h"
#include "cInventory.h"
#include "cShop.h"
#include "CLog.h"
#include "interface/cTheme.h"
#include "character/predicates.h"
#include "cItemTransfer.h"

namespace settings {
    extern const char* MONEY_SELL_ITEM;
}


// TODO make this a config
static bool AutoUseItems = false;


struct cInventoryProviderPlayer: public IInventoryProvider {
    FormattedCellData get_data(int filter, const std::string& column) const override {
        if(column == "Name") {
            return mk_text("Player");
        } else if (column == "Number") {
            int num_items = g_Game->player().inventory().get_num_items();
            return mk_num(num_items);
        } else if (column == "CatNum") {
            int numtype = g_Game->player().inventory().get_num_of_type(filter);
            return mk_num(numtype);
        }
        assert(false);
    }

    void enumerate_items(const std::function<void(const sInventoryItem *, int)> &callback) const override
    {
        for(auto entry : g_Game->player().inventory().all_items()) {
            callback(entry.first, entry.second.count);
        }
    }

    item_transfer::IItemHolder& holder() override { return m_Items; }

    bool equippable(const sInventoryItem *item, bool equip) const override { return false; }
private:
    item_transfer::cPlayerItems m_Items;
};

struct cInventoryProviderShop : public IInventoryProvider {
    FormattedCellData get_data(int filter, const std::string& column) const override {
        if(column == "Name") {
            return mk_text("Shop");
        } else if (column == "Number") {
            int num_items = g_Game->shop().GetInventory().get_num_items();
            return mk_num(num_items);
        } else if (column == "CatNum") {
            int numtype = g_Game->shop().GetInventory().get_num_of_type(filter);
            return mk_num(numtype);
        }
        assert(false);
    }

    void enumerate_items(const std::function<void(const sInventoryItem*, int)> &callback) const override
    {
        g_Game->shop().IterateItems(callback);
    }

    item_transfer::IItemHolder& holder() override { return m_Items; }

    bool equippable(const sInventoryItem *item, bool equip) const override { return false; }
private:
    item_transfer::cShopItems m_Items;
};



struct cInventoryProviderGirl : public IInventoryProvider {
    explicit cInventoryProviderGirl(std::shared_ptr<sGirl> girl) : m_Girl(girl), m_Items(girl, &AutoUseItems) { }
    FormattedCellData get_data(int filter, const std::string& column) const override {
        if(column == "Name") {
            return mk_text(m_Girl->FullName());
        } else if (column == "Number") {
            int num_items = m_Girl->inventory().get_num_items();
            return mk_num(num_items);
        } else if (column == "CatNum") {
            int numtype = m_Girl->inventory().get_num_of_type(filter);
            return mk_num(numtype);
        }
        assert(false);
    }

    std::string get_details() const override
    {
        return cGirls::GetSimpleDetails(*m_Girl);
    }

    void enumerate_items(const std::function<void(const sInventoryItem *, int)> &callback) const override
    {
        for (auto & item : m_Girl->inventory().all_items()) {
            callback(item.first, item.second.count);
        }
    }

    item_transfer::IItemHolder& holder() override { return m_Items; }

    bool equippable(const sInventoryItem *item, bool equip) const override {
        // Note that 'can_equip' alone only checks for a free slot. It does not notice that the item is already worn,
        // so girls would be offered to equip and unequip the same item at the same time.
        return equip ? item_transfer::can_equip_more(*m_Girl, item) : item_transfer::can_unequip(*m_Girl, item);
    }

    std::shared_ptr<sGirl> m_Girl;
    std::shared_ptr<sGirl> girl() const override { return m_Girl; }
private:
    item_transfer::cGirlItems m_Items;
};

extern bool g_AllTogle;
extern bool playershopinventory;

cScreenItemManagement::cScreenItemManagement() : cGameWindow("itemmanagement_screen.xml")
{

}

static int filter = 0;

void cScreenItemManagement::load_ids(sItemTransferSide& target, Side side)
{
    std::string side_str = side == Side::Left ? "Left" : "Right";
    Side opposite = (side == Side::Left) ? Side::Right : Side::Left;
    target.sell10_id    = get_id("Sell10" + side_str + "Button");
    target.sellall_id   = get_id("SellAll" + side_str + "Button");
    target.buy10_id     = get_id("Buy10" + side_str + "Button");
    target.shift_id     = get_id("Shift" + side_str + "Button");
    target.equip_id     = get_id("Equip" + side_str + "Button");
    target.unequip_id   = get_id("Unequip" + side_str + "Button");
    target.owners_list  = GetListBox(get_id("Owners" + side_str + "List"));
    target.items_id     = get_id("Items" + side_str + "List");
    target.detail_id     = get_id("Owners" + side_str + "Details", "*Optional*");

    // even though it seems weird that buy and sell have the same source, note that when the left
    // sell button is visible, only the right buy button will be shown and vice versa, so in practice
    // these buttons really do have opposite effect
    SetButtonCallback(target.buy10_id, [this, opposite]() { attempt_transfer(opposite, 10); });
    SetButtonCallback(target.sell10_id, [this, opposite]() { attempt_transfer(opposite, 10); });
    SetButtonCallback(target.sellall_id, [this, opposite]() { attempt_transfer(opposite, 999); });
    SetButtonCallback(target.shift_id, [this, opposite]() { attempt_transfer(opposite); });
    SetButtonCallback(target.equip_id, [this, side]() { change_equip(side, true); });
    SetButtonCallback(target.unequip_id, [this, side]() { change_equip(side, false); });
    target.owners_list->SetSelectionCallback([this, side](int selection) { refresh_item_list(side); });
    SetListBoxSelectionCallback(target.items_id, [this, side](int selection) { on_select_item(side, selection); });
}


void cScreenItemManagement::set_ids()
{
    curbrothel_id    = get_id("CurrentBrothel");
    gold_id            = get_id("PlayerGold");
    desc_id            = get_id("ItemDesc");
    filter_id        = get_id("FilterList");
    autouse_id        = get_id("AutoUseItems");
    load_ids(m_LeftData, Side::Left);
    load_ids(m_RightData, Side::Right);

    m_LeftData.owners_list->SetArrowHotKeys(SDLK_t, SDLK_g);
    m_RightData.owners_list->SetArrowHotKeys(SDLK_y, SDLK_h);
    SetListBoxHotKeys(m_LeftData.items_id, SDLK_u, SDLK_j);
    SetListBoxHotKeys(m_RightData.items_id, SDLK_i, SDLK_k);
    SetListBoxSelectionCallback(filter_id, [this](int selection) { on_select_filter(selection); });
    SetListBoxHotKeys(filter_id, SDLK_r, SDLK_f);

    SetCheckBoxCallback(autouse_id, [this](bool on) { AutoUseItems = on; });
}

void cScreenItemManagement::init_side(sItemTransferSide& target, int owner, int item)
{
    target.owners_list->Clear();
    ClearListBox(target.items_id);

    for(std::size_t i = 0; i < m_OwnerList.size(); ++i) {
        /// TODO define colors
        target.owners_list->AddRow(i, [&](const std::string& col){ return m_OwnerList[i]->get_data(filter, col); }, COLOR_NEUTRAL);
    }

    /// this works because here ID == index
    if(owner >= 0) {
        target.owners_list->SetSelectedID(owner, true, true);
        SetSelectedItemInList(target.items_id, item);
    }

    update_details(target);

    // nothing is selected yet, so there is nothing to equip or unequip
    update_equip_buttons(target);
}

void cScreenItemManagement::update_details(const sItemTransferSide& target)
{
    if (target.detail_id > -1)
    {
        int index = target.owners_list->GetSelectedID();
        if(index >= 0 && index < m_OwnerList.size()) {
            EditTextItem(m_OwnerList[index]->get_details(), target.detail_id, true);
        } else {
            EditTextItem("", target.detail_id);
        }
    }
}

void cScreenItemManagement::remember_selection(sItemTransferSide& side)
{
    side.owner_is_girl = false;
    side.selected_girl.reset();
    if(side.selected_owner >= 0 && side.selected_owner < (int)m_OwnerList.size()) {
        if(auto girl = m_OwnerList[side.selected_owner]->girl()) {
            side.owner_is_girl = true;
            side.selected_girl = girl;
        }
    }
    side.owners_scroll = side.owners_list->GetTopPosition();
    side.items_scroll  = GetListBox(side.items_id)->GetTopPosition();

    int item = GetLastSelectedItemFromList(side.items_id);
    side.selected_item_ptr = (item >= 0 && item < (int)side.items.size()) ? side.items[item] : nullptr;
}

int cScreenItemManagement::find_owner(const sItemTransferSide& side) const
{
    if(side.owner_is_girl) {
        for(std::size_t i = 0; i < m_OwnerList.size(); ++i) {
            if(m_OwnerList[i]->girl() == side.selected_girl) return (int)i;
        }
        return -1;      // she is gone
    }
    // the player and the shop are always the first two entries
    if(side.selected_owner == 0 || side.selected_owner == 1) return side.selected_owner;
    return -1;
}

void cScreenItemManagement::restore_item_selection(sItemTransferSide& side)
{
    if(side.selected_item_ptr) {
        for(std::size_t i = 0; i < side.items.size(); ++i) {
            if(side.items[i] == side.selected_item_ptr) {
                SetSelectedItemInList(side.items_id, (int)i);
                break;
            }
        }
    }
    side.items_scroll = std::max(0, std::min(side.items_scroll, GetListBox(side.items_id)->NumItems() - 1));
    GetListBox(side.items_id)->SetTopPosition(side.items_scroll);
}

void cScreenItemManagement::init(bool back)    // `J` bookmark
{
    Focused();

    // Remember what was selected, before the lists are rebuilt. The screen is a single object that lives for the whole
    // game, so this also works when it is opened again later.
    if(!m_OwnerList.empty()) {
        remember_selection(m_LeftData);
        remember_selection(m_RightData);
    }

    std::string brothel = "Current Brothel: ";
    brothel += active_building().name();
    EditTextItem(brothel, curbrothel_id);

    if (playershopinventory)    // `J` to set player and shop when pressing ctrl-I to get to inventory
    {
        if (m_LeftData.selected_owner != 0)                                                m_LeftData.selected_item = -1;
        if (m_LeftData.selected_item < 0 && !g_Game->player().inventory().empty())        m_LeftData.selected_item = 0;
        if (m_RightData.selected_owner != 1)                                            m_RightData.selected_item = -1;
        if (m_RightData.selected_item < 0 && !g_Game->shop().empty())                    m_RightData.selected_item = 0;
        m_LeftData.selected_owner = 0;    m_RightData.selected_owner = 1;
        m_LeftData.owner_is_girl = false;
        m_RightData.owner_is_girl = false;
    }
    playershopinventory = false;


    // clear list boxes
    ClearListBox(filter_id);

    // setup the filter
    AddToListBox(filter_id, 0, "All");
    AddToListBox(filter_id, sInventoryItem::Food, "Consumables");
    AddToListBox(filter_id, sInventoryItem::Misc, "Misc");
    AddToListBox(filter_id, sInventoryItem::Hat, "Hats");
    AddToListBox(filter_id, sInventoryItem::Glasses, "Glasses");
    AddToListBox(filter_id, sInventoryItem::Necklace, "Necklaces");
    AddToListBox(filter_id, sInventoryItem::Armband, "Armbands");
    AddToListBox(filter_id, sInventoryItem::Ring, "Rings");
    AddToListBox(filter_id, sInventoryItem::Dress, "Dress");
    AddToListBox(filter_id, sInventoryItem::Underwear, "Underwear");
    AddToListBox(filter_id, sInventoryItem::Swimsuit, "Swimsuits");
    AddToListBox(filter_id, sInventoryItem::Shoes, "Shoes");
    AddToListBox(filter_id, sInventoryItem::SmWeapon, "Small Weapons");
    AddToListBox(filter_id, sInventoryItem::Weapon, "Large Weapons");
    AddToListBox(filter_id, sInventoryItem::Helmet, "Helmets");
    AddToListBox(filter_id, sInventoryItem::Armor, "Armor");
    AddToListBox(filter_id, sInventoryItem::Shield, "Shields");
    AddToListBox(filter_id, sInventoryItem::Combatshoes, "Combat Shoes");

    if (filter < 0) filter = 0;
    SetSelectedItemInList(filter_id, filter, false);
    
    // shop and player
    m_OwnerList.clear();
    m_OwnerList.push_back(std::make_unique<cInventoryProviderPlayer>());
    m_OwnerList.push_back(std::make_unique<cInventoryProviderShop>());

    // and girls from current brothel to list
    for(auto& b : g_Game->buildings().buildings()) {
        AddGirlsFromBuilding(b.get());
    }

    // add current dungeon girls to list
    for(sDungeonGirl& girl : g_Game->dungeon().girls())
    {
        int i = m_OwnerList.size();
        m_OwnerList.push_back(std::make_unique<cInventoryProviderGirl>(girl.m_Girl));
    }

    // Find the remembered owners again (girls may have come or gone since the last visit).
    int left_owner = find_owner(m_LeftData);
    int right_owner = find_owner(m_RightData);
    bool from_girl_details = false;
    if (g_AllTogle) {
        // opened from the details of a girl: show her on the right
        for(std::size_t i = 2; i < m_OwnerList.size(); ++i) {
            if (selected_girl() && m_OwnerList[i]->girl() == selected_girl()) {
                right_owner = (int)i;
                from_girl_details = true;
            }
        }
    }
    if (right_owner < 0)    right_owner = 1;
    if (left_owner < 0)     left_owner = (right_owner == 0 ? 1 : 0);
    if (left_owner == right_owner) {
        if (from_girl_details) left_owner = (right_owner == 0 ? 1 : 0);
        else                   right_owner = (left_owner == 1 ? 0 : 1);
    }
    m_LeftData.selected_owner = left_owner;
    m_RightData.selected_owner = right_owner;

    // Always rebuild the lists, also when coming back from another screen, so that they show the current state.
    init_side(m_LeftData, left_owner, -1);
    init_side(m_RightData, right_owner, -1);
    restore_item_selection(m_LeftData);
    restore_item_selection(m_RightData);
    for (auto* side : {&m_LeftData, &m_RightData}) {
        side->owners_scroll = std::max(0, std::min(side->owners_scroll, side->owners_list->NumItems() - 1));
        side->owners_list->SetTopPosition(side->owners_scroll);
    }
    update_button_states(Left);
    update_button_states(Right);

    g_AllTogle = false;
}

void cScreenItemManagement::AddGirlsFromBuilding(cBuilding * brothel) {
    brothel->girls().visit([&](const sGirl& girl){
        int i = m_OwnerList.size();
        m_OwnerList.push_back(std::make_unique<cInventoryProviderGirl>(brothel->girls().get_ref_counted(&girl)));
    });
}

void cScreenItemManagement::write_item_text(const sInventoryItem* item, int owner, int target)
{
    std::stringstream ss;
    std::stringstream iCost;
    std::stringstream iSell;
    std::stringstream iType;

    if (item == nullptr || owner < 0) {
        EditTextItem("", desc_id);
        return;
    }
    else
    {
        iCost << item->m_Cost << " gold";
        iSell << int(((float)item->m_Cost) * g_Game->settings().get_percent(settings::MONEY_SELL_ITEM).as_ratio()) << " gold";
        iType << item->m_Type;
    }
    ss << "Item Name:      " << item->m_Name;
    ss << "\nCost:  " << iCost.str();
    if (target == 1) ss << "Sell for:  " << iSell.str();
    ss << "\nType:  " << iType.str();
    ss << "\n \n" << item->m_Desc;

    EditTextItem(ss.str(), desc_id);
};

void cScreenItemManagement::on_select_item(Side side, int selected)
{
    auto& own_side = side == Side::Left ? m_LeftData : m_RightData;
    auto& other_side = side == Side::Right ? m_LeftData : m_RightData;
    own_side.selected_item = GetLastSelectedItemFromList(own_side.items_id);

    if (selected != -1)
    {
        const sInventoryItem * item = own_side.items.at(selected);
        write_item_text(item, own_side.selected_owner, other_side.selected_owner);
    }
    // (the equip buttons are updated together with the other buttons)

    update_button_states(Side::Left);
    update_button_states(Side::Right);
}

void cScreenItemManagement::on_select_filter(int selection)
{
    filter    = selection;
    int filterpos = GetListBox(filter_id)->GetTopPosition();
    sync_owner_selection(m_LeftData);
    sync_owner_selection(m_RightData);
    init_side(m_LeftData, m_LeftData.selected_owner, 0);
    init_side(m_RightData, m_RightData.selected_owner, 0);
    update_button_states(Left);
    update_button_states(Right);

    GetListBox(filter_id)->SetTopPosition(filterpos);
}

void cScreenItemManagement::sync_owner_selection(const sItemTransferSide& side)
{
    if (side.owners_list->GetSelectedID() != side.selected_owner) {
        side.owners_list->SetSelectedID(side.selected_owner, true, true);
    }
}

void cScreenItemManagement::change_equip(Side side, bool equip)
{
    sItemTransferSide& own_side = side == Side::Left ? m_LeftData : m_RightData;
    sItemTransferSide& other_side = side == Side::Right ? m_LeftData : m_RightData;

    auto targetGirl = dynamic_cast<cInventoryProviderGirl&>(*m_OwnerList.at(own_side.selected_owner)).m_Girl;

    int item = GetLastSelectedItemFromList(own_side.items_id);
    if (item != -1)
    {
        if(equip) {
            targetGirl->equip(own_side.items[item], true);
        } else {
            targetGirl->unequip(own_side.items[item]);
        }
        sync_owner_selection(own_side);
        sync_owner_selection(other_side);
    }
    refresh_item_list(side);
    update_button_states(Right);
}

void cScreenItemManagement::update_button_states(Side side)
{
    sItemTransferSide& data = (side == Side::Left) ? m_LeftData : m_RightData;
    sItemTransferSide& other_data = (side == Side::Right) ? m_LeftData : m_RightData;
    const sInventoryItem* item  = nullptr;
    if(other_data.selected_item >= 0) {
        item = other_data.items[other_data.selected_item];
    }
    
    // check the shop for infinite items and check Player for multiples of the same item
    int disable_shift   = 0;        // 0 = hidden
    int disable_buy10   = 0;        // 1 = off
    int disable_sell10  = 0;        // 2 = on
    int disable_sellall = 0;    //
    
    disable_shift = (item  ? 2 : 1);

    if (data.selected_owner == 0/*Player*/ && other_data.selected_owner == 1/*Shop*/)
    {
        disable_buy10 = (item  && item->m_Infinite && g_Game->gold().afford(item->m_Cost * 10) ? 2 : 1);
        disable_shift = (item  && g_Game->gold().afford(item->m_Cost) ? 2 : 1);
    }
    if (data.selected_owner == 1/*Shop*/ && other_data.selected_owner == 0/*Player*/)
    {
        disable_sell10  = (item ? 2 : 1);
        if(!item) {
            disable_sellall = 1;
        } else {
            disable_sellall = (g_Game->player().inventory().get_num_items(item) > 0 ? 2 : 1);
        }
    }
    DisableWidget(data.shift_id, disable_shift <= 1);
    HideWidget(data.buy10_id, disable_buy10 == 0);
    DisableWidget(data.buy10_id, disable_buy10 <= 1);
    HideWidget(data.sell10_id, disable_sell10 == 0);
    DisableWidget(data.sell10_id, disable_sell10 <= 1);
    HideWidget(data.sellall_id, disable_sellall == 0);
    DisableWidget(data.sellall_id, disable_sellall <= 1);

    update_equip_buttons(data);
}

void cScreenItemManagement::update_equip_buttons(const sItemTransferSide& data)
{
    // Only show what can be done with the selected item: equip, unequip, or both if she wears some of them, but
    // not all.
    bool can_equip = false;
    bool can_unequip = false;
    int item_index = GetLastSelectedItemFromList(data.items_id);
    if(data.selected_owner >= 0 && data.selected_owner < m_OwnerList.size() &&
       item_index >= 0 && item_index < data.items.size()) {
        const sInventoryItem* item = data.items[item_index];
        can_equip = m_OwnerList[data.selected_owner]->equippable(item, true);
        can_unequip = m_OwnerList[data.selected_owner]->equippable(item, false);
    }
    HideWidget(data.equip_id, !can_equip);
    DisableWidget(data.equip_id, !can_equip);
    HideWidget(data.unequip_id, !can_unequip);
    DisableWidget(data.unequip_id, !can_unequip);
}

void cScreenItemManagement::refresh_item_list(Side which_list)
{
    // good enough place as any to update the cost shown on the screen
    std::string temp = "PLAYER GOLD: ";
    temp += g_Game->gold().sval();
    EditTextItem(temp, gold_id);

    sItemTransferSide& data = (which_list == Side::Left) ? m_LeftData : m_RightData;
    sItemTransferSide& other = (which_list == Side::Right) ? m_LeftData : m_RightData;

    update_details(m_LeftData);
    update_details(m_RightData);

    int selected_item = GetListBox(data.items_id)->GetSelectedIndex();
    ClearListBox(data.items_id);
    data.items.clear();

    int selection = data.owners_list->GetSelectedID();

    // prevent selecting the same on both sides. in that case, just reset to old selection.
    if (selection == other.selected_owner) {
        if(selection == data.selected_owner)
            std::cout << "THIS IS WEIRD\n";
        else {
            data.owners_list->SetSelectedID(data.selected_owner, true, true);
        }
        return;
    } else {
        data.selected_owner = selection;
    }

    if (selection != -1)
    {
        int i = 0;
        m_OwnerList[selection]->enumerate_items([this, selection, &data, &i](const sInventoryItem* item, int amount) {
            std::stringstream it;
            it << item->m_Name;
            if(amount > 1 && amount < 999) {
                it << " (" << amount << ")";
            }

            if(m_OwnerList[selection]->equippable(item, false)) {
                it << " [Eq.]";
            }
            int item_type = item->m_Type;
            if ((filter == 0)  // unfiltered?
                || (item_type == filter)  // matches filter exactly?
                || ((filter == sInventoryItem::Food) && (item_type == sInventoryItem::Makeup))  // passes "consumable" filter?
                    ) {  // passed the filter, so add it
                AddToListBox(data.items_id, i, it.str());
                std::string color_lookup = "ItemRarity_";
                color_lookup[color_lookup.size()-1] = char(item->m_Rarity) + '0';
                SetSelectedItemTextColor(data.items_id, i,
                                         window_manager().GetTheme().get_color(color_lookup, {0, 0, 0}));

                data.items.push_back(item);
                ++i;
            }
        });
    }

    SortListItems(data.items_id, "");

    if(selected_item >= 0 && selected_item < GetListBox(data.items_id)->NumItems())
        GetListBox(data.items_id)->SetSelectedIndex(selected_item, true, true);
    data.selected_item = GetLastSelectedItemFromList(data.items_id);

    if (data.selected_item < 0)
    {
        write_item_text(nullptr, -1, -1);
        DisableWidget(data.shift_id, true);
    }

    update_button_states(Left);
    update_button_states(Right);
}

void cScreenItemManagement::attempt_transfer(Side transfer_from, int num)
{
    sItemTransferSide& from_data = (transfer_from == Side::Left) ? m_LeftData : m_RightData;
    sItemTransferSide& to_data = (transfer_from == Side::Right) ? m_LeftData : m_RightData;

    if (from_data.selected_owner == -1 || to_data.selected_owner == -1) return;

    m_LeftData.selected_item  = GetLastSelectedItemFromList(m_LeftData.items_id);
    m_RightData.selected_item = GetLastSelectedItemFromList(m_RightData.items_id);

    ForAllSelectedItems(from_data.items_id, [&](int selection) {
        // since items sold to shop are simply destroyed, no selection to track here
        const sInventoryItem* item = from_data.items[selection];
        auto& from = m_OwnerList[from_data.selected_owner]->holder();
        auto& to = m_OwnerList[to_data.selected_owner]->holder();
        // Only what fits and what we can pay for is moved. (Previously, everything was taken from the source first,
        // and what did not fit was given back -- for the shop at the sell factor, and without restocking it.)
        auto result = item_transfer::transfer_items(from, to, item, num);
        if(result.Limit == item_transfer::eLimit::Space) {
            g_Game->push_message(to.full_message(), 1);
        } else if(result.Limit == item_transfer::eLimit::Money) {
            g_Game->push_message("You cannot afford that many.", 1);
        }
    });

    // update the item lists
    refresh_item_list(Side::Left);
    refresh_item_list(Side::Right);
}
