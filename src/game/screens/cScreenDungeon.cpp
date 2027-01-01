/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#include <string>
#include <sstream>
#include <algorithm>
#include "widgets/IListBox.h"
#include "cScreenDungeon.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "DungeonActions.h"
#include "FreedomFight.h"
#include "Law.h"
#include "cTariff.h"
#include "IGame.h"

static std::stringstream ss;

cScreenDungeon::cScreenDungeon()
{
    selection = -1;
}

void cScreenDungeon::setup_callbacks()
{
    m_MainImageId   = get_id("GirlImage");

    // the "release to" row: the player's buildings
    m_Destinations.add_buttons(*this);
    for(const auto& entry : m_Destinations.entries()) {
        SetButtonCallback(entry.id, [this, entry]() {
            change_release(entry.type, entry.index);
        });
    }

    SetButtonCallback(m_BrandSlaveBtn_id, [this]() { enslave(); });
    if (cUIWidget* brand = GetWidget(m_BrandSlaveBtn_id)) m_BrandTooltip = brand->GetTooltipBody();
    SetButtonCallback(m_SelectAllCust_id, [this]() { select_all_customers(); });
    SetButtonCallback(m_SellBtn_id, [this]() { sell_slaves(); });
    SetButtonCallback(m_DetailsBtn_id, [this]() { view_girl(); });
    SetButtonHotKey(m_DetailsBtn_id, SDLK_SPACE);
    SetButtonCallback(m_SelectAllGirls_id, [this]() {
        select_all_girls();
    });

    SetButtonCallback(m_StopFeedingBtn_id, [this]() {
        set_feeding(false);
        selection = -1;
    });

    SetButtonCallback(m_AllowFoodBtn_id, [this]() {
        set_feeding(true);
        selection = -1;
    });

    // these do not touch the selected prisoners
    SetButtonCallback(m_BuyPotionsBtn_id, [this]() {
        buy_anti_preg_potions(g_Game->dungeon().m_AntiPreg, 10);
        update_potions();
    });
    SetCheckBoxCallback(m_AutoBuyPotionToggle_id, [](bool on) {
        g_Game->dungeon().m_AntiPreg.AutoBuy = on;
    });

    SetButtonCallback(m_InteractBtn_id, [this]() {
        if (selection == -1) return;
        talk();
    });

    SetButtonCallback(m_TortureBtn_id, [this]() {
        torture();
        selection = -1;
        init(true);         // the building chosen in the "release to" row stays
    });

    SetButtonCallback(m_ReleaseBtn_id, [this]() {
        release();
        selection = -1;
        init(true);         // the building chosen in the "release to" row stays
    });

    SetButtonCallback(m_HandOverBtn_id, [this]() {
        hand_over();
        selection = -1;
        init(true);         // the building chosen in the "release to" row stays
    });

    SetButtonCallback(m_FreedomBtn_id, [this]() {
        fight_for_freedom();
        selection = -1;
        init(true);         // the building chosen in the "release to" row stays
    });

    SetListBoxSelectionCallback(m_GirlList_id, [this](int selected) {
        selection_change();
        if (IsMultiSelected(m_GirlList_id))         // disable buttons based on multiselection
        {
            DisableWidget(m_InteractBtn_id, true);
        }
        update_image();
    });
    SetListBoxDoubleClickCallback(m_GirlList_id, [this](int selected) {
        view_girl();
    });
    SetListBoxHotKeys(m_GirlList_id, SDLK_A, SDLK_D);
}

void cScreenDungeon::init(bool back)
{
    if(!back)
        m_ReleaseBuilding = &active_building();

    Focused();
    ClearListBox(m_GirlList_id);                // clear the lists

    update_potions();

    ss.str("");    ss << "Your Dungeon where " << g_Game->dungeon().GetNumDied() << " people have died.";
    EditTextItem(ss.str(), m_DungeonHeader_id);
    // Fill the list box
    selection = g_Game->dungeon().GetNumGirls() > 0 ? 0 : -1;
    for (int i = 0; i < g_Game->dungeon().GetNumGirls(); i++)                                                // add girls
    {
        auto* dgirl = g_Game->dungeon().GetGirl(i);         // get the i-th girl
        if (selected_girl().get() == dgirl->m_Girl.get()) selection = i;                                                            // if selected_girl is this girl, update selection
        dgirl->m_Girl->m_DayJob = dgirl->m_Girl->m_NightJob = JOB_INDUNGEON;
        int col = ((dgirl->m_Girl->health() <= 30) || (dgirl->m_Girl->happiness() <= 30)) ? COLOR_WARNING : COLOR_NEUTRAL;            // if she's low health or unhappy, flag her entry to display in red // Anon21
        GetListBox(m_GirlList_id)->AddRow(i, dgirl, col);
    }
    // now add the customers
    int offset = g_Game->dungeon().GetNumGirls();
    for (int i = 0; i < g_Game->dungeon().GetNumCusts(); i++)    // add customers
    {
        sDungeonCust* cust = g_Game->dungeon().GetCust(i);
        int col = (cust->m_Health <= 30) ? COLOR_WARNING : COLOR_NEUTRAL;
        GetListBox(m_GirlList_id)->AddRow(i + g_Game->dungeon().GetNumGirls(), cust, col);
    }

    // disable some buttons
    DisableWidget(m_AllowFoodBtn_id);
    DisableWidget(m_StopFeedingBtn_id);
    DisableWidget(m_InteractBtn_id);
    if (m_InteractCount_id >= 0)
    {
        ss.str(""); ss << "Interactions Left: ";
        if (g_Game->allow_cheats()) ss << "Infinite Cheat";
        else if (g_Game->GetTalkCount() <= 0) ss << "0 (buy more in your office)";
        else ss << g_Game->GetTalkCount();
        EditTextItem(ss.str(), m_InteractCount_id);
    }
    DisableWidget(m_ReleaseBtn_id);
    DisableWidget(m_HandOverBtn_id);
    set_freedom_button(nullptr);
    DisableWidget(m_BrandSlaveBtn_id);
    DisableWidget(m_TortureBtn_id);
    DisableWidget(m_SellBtn_id);
    //    cerr << "::init: disabling torture" << endl;    // `J` commented out
    DisableWidget(m_DetailsBtn_id);
    DisableWidget(m_SelectAllGirls_id, (g_Game->dungeon().GetNumGirls() <= 0));    // only enable "release all girls" if there are girls to release
    DisableWidget(m_SelectAllCust_id, (g_Game->dungeon().GetNumCusts() <= 0));    // similarly...

    HideWidget(m_MainImageId, g_Game->dungeon().GetNumGirls() <= 0);

    // the row of buildings under the list, with the chosen one highlighted
    int right = 0;
    if (cUIWidget* list = GetWidget(m_GirlList_id)) right = list->GetXPos() + list->GetWidth();
    m_Destinations.update(*this, m_ReleaseBuilding, right);
    EditTextItem(cDestinationRow::rooms_text(m_ReleaseBuilding), m_RoomsFree_id);

    // if a selection of girls is stored, try to re-select them
    if (selection >= 0) SetSelectedItemInList(m_GirlList_id, selection);
}

void cScreenDungeon::selection_change()
{
    selection = GetSelectedItemFromList(m_GirlList_id);
    // if nothing is selected, then we just need to disable some buttons and we're done
    if (selection == -1)
    {
        set_active_girl(nullptr);
        DisableWidget(m_BrandSlaveBtn_id);
        DisableWidget(m_AllowFoodBtn_id);
        DisableWidget(m_StopFeedingBtn_id);
        DisableWidget(m_InteractBtn_id);
        DisableWidget(m_ReleaseBtn_id);
        DisableWidget(m_HandOverBtn_id);
        set_freedom_button(nullptr);
        DisableWidget(m_TortureBtn_id);
        DisableWidget(m_DetailsBtn_id);
        DisableWidget(m_SellBtn_id);
        return;
    }
    // otherwise, we need to enable some buttons...
    DisableWidget(m_SellBtn_id);
    DisableWidget(m_TortureBtn_id, !torture_possible());
    DisableWidget(m_InteractBtn_id, g_Game->GetTalkCount() == 0 || IsMultiSelected(m_GirlList_id));
    EnableWidget(m_ReleaseBtn_id);
    {
        const auto chosen = selected_prisoners();
        DisableWidget(m_HandOverBtn_id, std::none_of(chosen.Customers.begin(), chosen.Customers.end(),
                                                     [](const sDungeonCust* cust) { return dungeon::guard_takes(*cust); }));
    }
    DisableWidget(m_BrandSlaveBtn_id);
    // and then decide if this is a customer selected, or a girl customer is easiest, so we do that first
    if ((selection - g_Game->dungeon().GetNumGirls()) >= 0)
    {
        // It's a customer! All we need to do is toggle some buttons
        int num = (selection - g_Game->dungeon().GetNumGirls());
        sDungeonCust* cust = g_Game->dungeon().GetCust(num);
        if(cust == nullptr) {
            push_message("Could not select the target. If you encounter this error, please"
                         "provide us a description / save game of how you managed this.", COLOR_WARNING);
            return;
        }
        DisableWidget(m_DetailsBtn_id);
        set_freedom_button(nullptr);
        DisableWidget(m_InteractBtn_id);
        DisableWidget(m_AllowFoodBtn_id, cust->m_Feeding);
        DisableWidget(m_StopFeedingBtn_id, !cust->m_Feeding);
        return;
    }
    // Not a customer then. Must be a girl...
    int num = selection;
    auto dgirl = g_Game->dungeon().GetGirl(num);
    auto girl = dgirl->m_Girl;
    // again, we're just enabling and disabling buttons
    EnableWidget(m_DetailsBtn_id);

    DisableWidget(m_AllowFoodBtn_id, dgirl->m_Feeding);
    DisableWidget(m_StopFeedingBtn_id, !dgirl->m_Feeding);
    // some of them partly depend upon whether she's a slave or not
    if (dgirl->m_Girl->is_slave())
    {
        EnableWidget(m_SellBtn_id);
        DisableWidget(m_BrandSlaveBtn_id);
        set_brand_tooltip(nullptr, 0);
    }
    else
    {
        EnableWidget(m_BrandSlaveBtn_id);
        DisableWidget(m_SellBtn_id);
        // stage 3b: what branding her costs with the law, for a single girl
        set_brand_tooltip(IsMultiSelected(m_GirlList_id) ? nullptr : dgirl->m_Girl.get(), dgirl->m_Reason);
    }
    set_freedom_button(IsMultiSelected(m_GirlList_id) ? nullptr : girl.get());
    set_active_girl(std::move(girl));
}

void cScreenDungeon::set_freedom_button(const sGirl* girl)
{
    const std::string why_not = girl ? freedom::why_not(*girl) : "Choose one woman.";
    DisableWidget(m_FreedomBtn_id, !why_not.empty());
    const std::string wins = std::to_string(freedom::WINS);
    SetWidgetTooltip(m_FreedomBtn_id, "Fight for her freedom", why_not.empty() || !girl ?
                     "You promise that she is free after " + wins + " wins over other women. Until then she never refuses a fight, all "
                     "she earns is yours, and more people come. You can still break your word." : why_not);
}

void cScreenDungeon::fight_for_freedom()
{
    const auto chosen = selected_prisoners();
    if (chosen.Girls.size() != 1) return;
    push_message(freedom::promise(g_Game->dungeon(), *chosen.Girls.front()), COLOR_NEUTRAL);
}

void cScreenDungeon::set_brand_tooltip(const sGirl* girl, int reason)
{
    std::string body = girl ? law::branding_cost_text(*girl, reason) : m_BrandTooltip;
    if (cUIWidget* brand = GetWidget(m_BrandSlaveBtn_id)) {
        SetWidgetTooltip(m_BrandSlaveBtn_id, brand->GetTooltipTitle(), std::move(body));
    }
}

int cScreenDungeon::view_girl()
{
    selection = GetSelectedItemFromList(m_GirlList_id);

    if (selection == -1) return Continue;                            // nothing selected, nothing to do.
    if ((selection - g_Game->dungeon().GetNumGirls()) >= 0) return Continue;    // if this is a customer, we're not interested
    reset_cycle_list();

    if(IsMultiSelected(m_GirlList_id)) {
        // if multiple girls are selected, put them into the selection list
        ForAllSelectedItems(m_GirlList_id, [&](int sel) {
            if(sel < g_Game->dungeon().GetNumGirls()) {
                add_to_cycle_list(g_Game->dungeon().GetGirl(sel)->m_Girl);
            }
        });
    } else {
        auto girl = g_Game->dungeon().GetGirl(selection)->m_Girl;
        // TODO can this happen?
        if(!girl) return Continue;
        else if(girl->is_dead()) {
            push_notice("This is a dead girl. She has ceased to be.", COLOR_WARNING);
            return Return;
        }
        // if only a single girl is selected, allow iterating over all
        for(auto& g : g_Game->dungeon().girls()) {
            if (!g.m_Girl->is_dead()) {
                add_to_cycle_list(g.m_Girl);
            }
        }
        cycle_to(girl.get());
    }
    push_window("Girl Details");
    return Return;
}

dungeon::sSelection cScreenDungeon::selected_prisoners()
{
    std::vector<int> rows;
    ForAllSelectedItems(m_GirlList_id, [&](int sel) { rows.push_back(sel); });
    return dungeon::select(g_Game->dungeon(), rows);
}

int cScreenDungeon::enslave()
{
    dungeon::enslave(g_Game->dungeon(), selected_prisoners());
    init(true);
    return Return;
}

void cScreenDungeon::sell_slaves()
{
    if (dungeon::sell_slaves(g_Game->dungeon(), selected_prisoners()) <= 0) return;
    selection = -1;
    init(true);
}

void cScreenDungeon::select_all_girls()
{
    for (int i = 0; i < g_Game->dungeon().GetNumGirls(); i++)
    {
        SetSelectedItemInList(m_GirlList_id, i, false, false);
    }
    selection_change();
}

void cScreenDungeon::select_all_customers()
{
    int offset = g_Game->dungeon().GetNumGirls();
    for (int i = 0; i < g_Game->dungeon().GetNumCusts(); i++)
    {
        SetSelectedItemInList(m_GirlList_id, i + offset, false, false);
    }
    selection_change();
}


void cScreenDungeon::set_feeding(bool feed)
{
    dungeon::set_feeding(g_Game->dungeon(), selected_prisoners(), feed);
    ForAllSelectedItems(m_GirlList_id, [&](int sel) {
        SetSelectedItemColumnText(m_GirlList_id, sel, feed ? "Yes" : "No", "Feeding");
    });
    selection_change();
}

/*
* If we have a multiple selection, then the torture button
* should be enabled if just one of the selected rows can
* be tortured
*/
bool cScreenDungeon::torture_possible()
{
    return dungeon::can_torture(selected_prisoners());
}

void cScreenDungeon::torture()
{
    dungeon::torture(g_Game->dungeon(), selected_prisoners());
}

void cScreenDungeon::change_release(BuildingType building, int index)
{
    m_ReleaseBuilding = g_Game->buildings().building_with_type(building, index);
    init(true);
}

void cScreenDungeon::release()
{
    dungeon::release(g_Game->dungeon(), selected_prisoners(), *m_ReleaseBuilding);
}

void cScreenDungeon::hand_over()
{
    dungeon::hand_over(g_Game->dungeon(), selected_prisoners());
}

void cScreenDungeon::talk()
{
    if (g_Game->GetTalkCount() <= 0) return;    // if we have no talks left, we can go home
    // customers are always last in the list, so we can determine if this is a customer by simple aritmetic
    if ((selection - g_Game->dungeon().GetNumGirls()) >= 0) return;        // it is a customer

    // OK, it wasn't a customer
    int num = selection;
    sDungeonGirl* girl = g_Game->dungeon().GetGirl(num);

    g_Game->TalkToGirl(*girl->m_Girl);

}

void cScreenDungeon::update_potions()
{
    const auto& potions = g_Game->dungeon().m_AntiPreg;
    if (m_Gold_id >= 0) EditTextItem("Gold: " + std::to_string(g_Game->gold().ival()), m_Gold_id);
    EditTextItem("Anti-pregnancy potions: " + std::to_string(potions.Potions) + " (" +
                 std::to_string(g_Game->tariff().anti_preg_price(1)) + " gold each)", m_AntiPregPotions_id);
    SetCheckBox(m_AutoBuyPotionToggle_id, potions.AutoBuy);
}

void cScreenDungeon::update_image()
{
    if ((selection - g_Game->dungeon().GetNumGirls()) >= 0)    // Makes it so when on a customer it doesnt keep the last girls pic up
    {
        HideWidget(m_MainImageId, true);
    }
    else if (selected_girl() && !IsMultiSelected(m_GirlList_id))
    {
        UpdateImage(selected_girl()->m_Tort ? EImageBaseType::TORTURE : EImageBaseType::JAIL);
    }
    else
    {
        HideWidget(m_MainImageId, true);
    }
}

sGirl* cScreenDungeon::get_image_girl() {
    return selected_girl().get();
}

std::shared_ptr<cInterfaceWindow> screens::cDungeonScreenBase::create() {
    return std::make_shared<cScreenDungeon>();
}

