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
#include "cGirlSheet.h"
#include "cItemCard.h"
#include "Inventory.h"
#include "cKitPainter.h"
#include "cRowDrag.h"

namespace settings {
    extern const char* MONEY_SELL_ITEM;
}


// TODO make this a config
static bool AutoUseItems = false;

namespace {
    /// Whether the filter of the item lists shows an item of this type (0 shows all; consumables include makeup).
    bool filter_shows(int filter, int type) {
        return filter == 0 || type == filter || (filter == sInventoryItem::Food && type == sInventoryItem::Makeup);
    }
    /// How many kinds of items an inventory has that the filter shows.
    int kinds_shown(const Inventory& inventory, int filter) {
        int kinds = 0;
        for (const auto& entry : inventory.all_items()) {
            if (filter_shows(filter, entry.first->m_Type)) ++kinds;
        }
        return kinds;
    }
}


struct cInventoryProviderPlayer: public IInventoryProvider {
    FormattedCellData get_data(int filter, const std::string& column) const override {
        if(column == "Name") {
            return mk_text("You");
        } else if (column == "Number") {
            int num_items = g_Game->player().inventory().get_num_items();
            return mk_num(num_items);
        } else if (column == "CatNum") {
            return mk_num(kinds_shown(g_Game->player().inventory(), filter));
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
            return mk_num(kinds_shown(g_Game->shop().GetInventory(), filter));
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
            return mk_num(kinds_shown(m_Girl->inventory(), filter));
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

cScreenItemManagement::cScreenItemManagement() : cGameWindow("itemmanagement_screen.xml"),
    m_Card(std::make_unique<cGirlSheetView>()), m_Drag(std::make_unique<cRowDrag>())
{
    m_Card->SetEmptyText("Select an item to see what it does.");
}

cScreenItemManagement::~cScreenItemManagement() = default;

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
    target.header_id     = get_id("Items" + side_str + "Header", "*Optional*");
    SortColumns(target.items_id, {"Name", "Type", "Count", "Worn"});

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
    update_card();

    g_AllTogle = false;
}

void cScreenItemManagement::AddGirlsFromBuilding(cBuilding * brothel) {
    brothel->girls().visit([&](const sGirl& girl){
        int i = m_OwnerList.size();
        m_OwnerList.push_back(std::make_unique<cInventoryProviderGirl>(brothel->girls().get_ref_counted(&girl)));
    });
}

int cScreenItemManagement::owner_index(const std::shared_ptr<sGirl>& girl) const
{
    for (std::size_t i = 0; i < m_OwnerList.size(); ++i) {
        if (m_OwnerList[i]->girl() == girl) return (int)i;
    }
    return -1;
}

void cScreenItemManagement::update_card()
{
    const sItemTransferSide& own = m_CardSide == Left ? m_LeftData : m_RightData;
    const sItemTransferSide& other = m_CardSide == Left ? m_RightData : m_LeftData;
    int index = GetLastSelectedItemFromList(own.items_id);
    if (index < 0 || index >= (int)own.items.size() || own.selected_owner < 0 ||
        own.selected_owner >= (int)m_OwnerList.size()) {
        m_CardItem = nullptr;
        m_Card->SetSheet(sGirlSheet{}, false);
        return;
    }

    sItemCardContext context;
    context.item = own.items[index];
    context.auto_use = AutoUseItems;
    const int count = index < (int)own.counts.size() ? own.counts[index] : 0;
    auto owner_girl = m_OwnerList[own.selected_owner]->girl();
    std::shared_ptr<sGirl> other_girl;
    if (other.selected_owner >= 0 && other.selected_owner < (int)m_OwnerList.size()) {
        other_girl = m_OwnerList[other.selected_owner]->girl();
    }
    if (owner_girl) {
        context.girl = owner_girl.get();
        context.girl_has_it = true;
        context.other_side_takes = other.selected_owner >= 0;
        context.count_label = "She has";
    } else {
        context.girl = other_girl.get();
        context.count_label = own.selected_owner == 0 ? "You have" : "In the shop";
    }
    context.count_value = count >= Inventory::MAX_ITEM_COUNT || (own.selected_owner == 1 && context.item->m_Infinite)
                          ? "plenty" : std::to_string(count);

    const bool same = context.item == m_CardItem;
    m_CardItem = context.item;
    m_Card->SetSheet(build_item_card(context), same);
}

void cScreenItemManagement::on_select_item(Side side, int selected)
{
    auto& own_side = side == Side::Left ? m_LeftData : m_RightData;
    auto& other_side = side == Side::Right ? m_LeftData : m_RightData;
    own_side.selected_item = GetLastSelectedItemFromList(own_side.items_id);

    // the card shows the item selected last, on either side
    if (selected != -1) m_CardSide = side;
    // (the equip buttons are updated together with the other buttons)

    update_button_states(Side::Left);
    update_button_states(Side::Right);
    update_card();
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
    update_card();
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
    sItemTransferSide& data = (which_list == Side::Left) ? m_LeftData : m_RightData;
    sItemTransferSide& other = (which_list == Side::Right) ? m_LeftData : m_RightData;

    update_details(m_LeftData);
    update_details(m_RightData);

    int selected_item = GetListBox(data.items_id)->GetSelectedIndex();
    ClearListBox(data.items_id);
    data.items.clear();
    data.counts.clear();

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
            if (!filter_shows(filter, item->m_Type)) return;
            std::vector<FormattedCellData> row(4);
            row[0] = mk_text(item->m_Name);
            row[1] = mk_text(item_type_name(item->m_Type));
            // the shop has some items without end
            row[2] = amount >= 999 ? mk_text("plenty") : mk_num(amount);
            int worn = 0;
            if (auto girl = m_OwnerList[selection]->girl()) worn = girl->inventory().num_equipped(item);
            row[3] = worn <= 0 ? mk_text("") : mk_text(worn == amount ? "yes" : std::to_string(worn) + " of " + std::to_string(amount));
            AddToListBox(data.items_id, i, std::move(row));
            std::string color_lookup = "ItemRarity_";
            color_lookup[color_lookup.size()-1] = char(item->m_Rarity) + '0';
            SetSelectedItemTextColor(data.items_id, i,
                                     window_manager().GetTheme().get_color(color_lookup, {0, 0, 0}));

            data.items.push_back(item);
            data.counts.push_back(amount);
            ++i;
        });

        // whose items these are
        if (data.header_id >= 0) {
            std::string owner = std::get<std::string>(m_OwnerList[selection]->get_data(filter, "Name").val_);
            std::string heading = owner == "You" ? "Your items" : owner == "Shop" ? "In the shop" : owner + "'s items";
            if (filter != 0) heading += " \xC2\xB7 filtered";
            EditTextItem(heading, data.header_id);
        }
    }

    SortListItems(data.items_id, "Name");

    if(selected_item >= 0 && selected_item < GetListBox(data.items_id)->NumItems())
        GetListBox(data.items_id)->SetSelectedIndex(selected_item, true, true);
    data.selected_item = GetLastSelectedItemFromList(data.items_id);

    if (data.selected_item < 0)
    {
        DisableWidget(data.shift_id, true);
    }

    update_button_states(Left);
    update_button_states(Right);
    update_card();
}

void cScreenItemManagement::attempt_transfer(Side transfer_from, int num)
{
    sItemTransferSide& from_data = (transfer_from == Side::Left) ? m_LeftData : m_RightData;
    sItemTransferSide& to_data = (transfer_from == Side::Right) ? m_LeftData : m_RightData;

    if (from_data.selected_owner == -1 || to_data.selected_owner == -1) return;

    m_LeftData.selected_item  = GetLastSelectedItemFromList(m_LeftData.items_id);
    m_RightData.selected_item = GetLastSelectedItemFromList(m_RightData.items_id);

    ForAllSelectedItems(from_data.items_id, [&](int selection) {
        const sInventoryItem* item = from_data.items[selection];
        auto& from = m_OwnerList[from_data.selected_owner]->holder();
        auto& to = m_OwnerList[to_data.selected_owner]->holder();
        // Only what fits and what we can pay for is moved. (Previously, everything was taken from the source first,
        // and what did not fit was given back -- for the shop at the sell factor, and without restocking it.)
        auto result = item_transfer::transfer_items(from, to, item, num);
        if(result.Limit == item_transfer::eLimit::Space) {
            g_Game->notify(to.full_message(), COLOR_WARNING);
        } else if(result.Limit == item_transfer::eLimit::Money) {
            g_Game->notify("You cannot afford that many", COLOR_WARNING);
        }
    });

    // update the item lists
    refresh_item_list(Side::Left);
    refresh_item_list(Side::Right);
}

// ---------------------------------------------------------------------------------------------------------------------
//  the card of the selected item
// ---------------------------------------------------------------------------------------------------------------------

void cScreenItemManagement::Draw(const CGraphics& gfx)
{
    cGameWindow::Draw(gfx);
    // the card of the item in place of the description text, on its own panel (also on the light legacy themes)
    if (cUIWidget* desc = GetWidget(desc_id)) {
        if (!desc->IsHidden()) desc->SetHidden(true);
        SDL_Rect panel{desc->GetXPos(), desc->GetYPos(), desc->GetWidth(), desc->GetHeight()};
        cKitPainter kit;
        kit.Panel(panel, "card");
        const int pad = kit_px(16);
        SDL_Rect inner{panel.x + pad, panel.y + pad, panel.w - 2 * pad, panel.h - 2 * pad};
        const SDL_Rect& area = m_Card->Area();
        if (inner.x != area.x || inner.y != area.y || inner.w != area.w || inner.h != area.h) m_Card->SetArea(inner);
    }
    m_Card->Draw();
    draw_drag();
}

SDL_Rect cScreenItemManagement::drop_area(Side side) const
{
    const sItemTransferSide& data = side == Left ? m_LeftData : m_RightData;
    auto* self = const_cast<cScreenItemManagement*>(this);
    return cRowDrag::Around(data.owners_list, self->GetWidget(data.items_id));
}

bool cScreenItemManagement::drop_on(Side to, int x, int y) const
{
    return cRowDrag::Contains(drop_area(to), x, y);
}

bool cScreenItemManagement::dragging() const
{
    return m_Drag->Active();
}

void cScreenItemManagement::MouseClick(int x, int y, bool down)
{
    if (down ? m_Card->MouseDown(x, y) : m_Card->MouseUp(x, y)) return;
    if (down) {
        // a press on an item may start a drag to the other side
        m_Drag->Cancel();
        m_Drag->Press(GetListBox(m_LeftData.items_id), Left, x, y);
        m_Drag->Press(GetListBox(m_RightData.items_id), Right, x, y);
        cGameWindow::MouseClick(x, y, down);
        return;
    }

    auto drop = m_Drag->Release();
    Side from = drop.side == Left ? Left : Right;
    Side to = from == Left ? Right : Left;
    if (!drop.active || !drop_on(to, x, y)) {
        cGameWindow::MouseClick(x, y, down);
        return;
    }

    // dropped on the other side: the dragged item moves (or all selected items, if it is one of them)
    sItemTransferSide& source = from == Left ? m_LeftData : m_RightData;
    sItemTransferSide& target = to == Left ? m_LeftData : m_RightData;
    cRowDrag::SelectDragged(*GetListBox(source.items_id), drop.row);

    // dropped on one of the owners there: the item goes to her
    IListBox* owners = target.owners_list;
    if (owners && owners->IsOver(x, y)) {
        int owner = owners->HoveredRow();
        if (owner >= 0 && owner != source.selected_owner && owner != target.selected_owner) {
            owners->SetSelectedID(owner, true, true);
        }
    }
    attempt_transfer(from, 1);
}

void cScreenItemManagement::draw_drag()
{
    if (!m_Drag->Active()) return;
    Side from = m_Drag->Side() == Left ? Left : Right;
    Side to = from == Left ? Right : Left;
    const sItemTransferSide& source = from == Left ? m_LeftData : m_RightData;
    const sItemTransferSide& target = to == Left ? m_LeftData : m_RightData;
    const int row = m_Drag->Row();
    const int mx = m_Drag->X();
    const int my = m_Drag->Y();

    // what moves: the item under the mouse, or all selected items if it is one of them
    int count = cRowDrag::Moving(*GetListBox(source.items_id), row);
    std::string what;
    if (count > 1) {
        what = std::to_string(count) + " items";
    } else if (row >= 0 && row < (int)source.items.size()) {
        what = source.items[row]->m_Name;
    }

    // what letting go does: the owner under the mouse, or the one shown there
    const bool over = drop_on(to, mx, my);
    std::string hint = "Drop it on the other side";
    if (over) {
        IListBox* owners = target.owners_list;
        int owner = owners && owners->IsOver(mx, my) ? owners->HoveredRow() : -1;
        if (owner < 0 || owner >= (int)m_OwnerList.size() || owner == source.selected_owner) {
            owner = target.selected_owner;
        }
        const bool from_shop = source.selected_owner == 1;
        if (owner == 0) {
            hint = from_shop ? "Release to buy it" : "Release to take it";
        } else if (owner == 1) {
            hint = "Release to sell it";
        } else if (owner > 1 && owner < (int)m_OwnerList.size() && m_OwnerList[owner]->girl()) {
            const std::string name = m_OwnerList[owner]->girl()->FirstName();
            hint = from_shop ? "Release to buy it for " + name : "Release to give it to " + name;
        } else {
            hint = "Release to move it";
        }
    }
    m_Drag->Draw(drop_area(to), over, what, hint);
}

void cScreenItemManagement::MouseWheel(int x, int y, bool down)
{
    if (m_Card->Wheel(x, y, down)) return;
    cGameWindow::MouseWheel(x, y, down);
}

void cScreenItemManagement::UpdateWindow(int x, int y)
{
    cGameWindow::UpdateWindow(x, y);
    m_Card->MouseMove(x, y);
    m_Drag->Move(x, y);
}

bool cScreenItemManagement::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return m_Card->TooltipAt(x, y, key, content);
}
