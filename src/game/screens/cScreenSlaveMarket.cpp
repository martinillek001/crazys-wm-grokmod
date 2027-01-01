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

#include <vector>
#include <sstream>
#include "CLog.h"
#include "buildings/cBuildingManager.h"
#include "character/cPlayer.h"
#include "cScreenSlaveMarket.h"
#include "cTariff.h"
#include "IGame.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "SlaveMarketPurchase.h"
#include "widgets/cButton.h"
#include "cGirlSheet.h"

cScreenSlaveMarket::cScreenSlaveMarket() : m_Purchase(std::make_unique<slave_market::cPurchase>())
{
    m_SelectedGirl = -1;
    ImageNum       = -1;
    m_Sheet = std::make_unique<cGirlSheetView>();
    m_Sheet->SetEmptyText("No girl selected");
    sel_pos        = 0;
}

cScreenSlaveMarket::~cScreenSlaveMarket() = default;

void cScreenSlaveMarket::setup_callbacks()
{
    // the "send to" row: the player's buildings and the dungeon
    m_Destinations.add_buttons(*this);

    // set button callbacks
    SetButtonCallback(m_BuySlaveBtn_id, [this](){
        buy_slaves();
        init(true);
    });

    SetButtonHotKey(m_BuySlaveBtn_id, SDLK_SPACE);

    for(const auto& entry: m_Destinations.entries()) {
        SetButtonCallback(entry.id, [this, entry](){
            if (cBuilding* building = cDestinationRow::building(entry)) m_TargetBuilding = building;
            update_release_text();
        });
    }

    SetButtonCallback(m_Dungeon_id, [this]() {
        m_TargetBuilding = nullptr;
        update_release_text();
    });

    // the sheet's tabs and S turn its pages; Shift+S or Ctrl+S shows the job ratings
    SetButtonCallback(m_ShowMoreBtn_id, [this]() { m_Sheet->NextPage(); });

    SetListBoxSelectionCallback(m_SlaveList_id, [this](int sel) { change_selected_girl(sel); });
    SetListBoxHotKeys(m_SlaveList_id, SDLK_A, SDLK_D);

    AddKeyCallback(SDLK_S, [this](){
        if (is_ctrl_held() || (SDL_GetModState() & SDL_KMOD_SHIFT)) m_Sheet->SetPage(SHEET_JOBS);
        else m_Sheet->NextPage();
        return true;
    });
}

void cScreenSlaveMarket::init(bool back)
{
    Focused();
    std::stringstream ss;

    // the sheet takes the place of the detail text and the traits; its tabs take the place of "More Details"
    HideWidget(m_ShowMoreBtn_id, true);
    HideWidget(m_TraitListT_id, true);
    show_sheet(nullptr);

    //buttons enable/disable
    DisableWidget(m_ShowMoreBtn_id, true);
    DisableWidget(m_BuySlaveBtn_id, true);
    m_SelectedGirl = -1;

    ImageNum = -1;

    if(!back) {
        m_TargetBuilding = &active_building();
    }
    update_release_text();

    ClearListBox(m_SlaveList_id);    // clear the list

    for(std::size_t i = 0; i < g_Game->GetSlaveMarket().num(); ++i) {
        int col = COLOR_NEUTRAL;
        auto girl = g_Game->GetSlaveMarket().get_girl(i);
        if (girl->IsUnique())
        {
            col = COLOR_ATTENTION;
        }
        int cost = g_Game->tariff().slave_buy_price(*girl);
        if(!g_Game->gold().afford(cost)) {
            col = COLOR_NEUTRAL2;
        }
        std::vector<FormattedCellData> data = {mk_text(girl->FullName()), mk_num(cost)};
        AddToListBox(m_SlaveList_id, i, data, col);
    }

    m_SelectedGirl = 0;

    if (m_Gold_id >= 0)
    {
        ss.str(""); ss << "Gold: " << g_Game->gold().sval();
        EditTextItem(ss.str(), m_Gold_id);
    }

    // Finds the first girl in the selection, so she is highlighted. This stops the No girl selected that was normal before. --PP
    m_SelectedGirl = g_Game->GetSlaveMarket().num() - 1;

    // if there is still as selection (a non-empty slave list) then highlight the current selection
    if (m_SelectedGirl >= 0) SetSelectedItemInList(m_SlaveList_id, m_SelectedGirl, true);
    // now we need to populate the trait box
    if (m_TraitListT_id >= 0) EditTextItem("Traits:", m_TraitListT_id);
    if (m_GirlDesc_id >= 0)    EditTextItem("", m_GirlDesc_id);
    int tmp = GetLastSelectedItemFromList(m_SlaveList_id);
    // if the last item was -1 I assume the list is empty so we can go home early (and probably should have earlier still)
    if (tmp == -1) return;
    // get the girl under the cursor.
    preparescreenitems(g_Game->GetSlaveMarket().get_girl(tmp));
}

void cScreenSlaveMarket::process()
{
    /*
    HideWidget(m_GirlImage_id, (m_SelectedGirl < 0));        // hide/show image based on whether a girl is selected
    if (m_SelectedGirl < 0)                                // if no girl is selected, clear girl info
    {
        EditTextItem("No girl selected", m_SlaveDetails_id);
        if (trait_id >= 0) EditTextItem("", trait_id);
    }
    // nothing selected == nothing further to do
    */
}

bool cScreenSlaveMarket::buy_slaves()
{
    // The game logic (room and gold checks, payment, texts, stat changes, moving the girls, scripts) is in
    // slave_market::cPurchase; the screen only collects the selected girls and updates itself afterwards.
    std::vector<sGirl*> girls;
    ForAllSelectedItems(m_SlaveList_id, [&](int sel) {
        girls.push_back(g_Game->GetSlaveMarket().get_girl(sel));
    });

    auto result = m_Purchase->buy(girls, m_TargetBuilding);
    if(!result.success())
        return false;

    m_SelectedGirl = -1;
    HideWidget(m_GirlImage_id, true);        // no girl is selected any more, so clear the girl info
    show_sheet(nullptr);
    return true;
}

bool cScreenSlaveMarket::change_selected_girl(int selected)
{
    ImageNum       = -1;
    /*
     *    Since this is a multiselect box, GetLastSelectedItemFromList
     *    returns the last clicked list item, even if it's deselected.
     *    So, we'll check for that and show first truly selected item
     *    if the last clicked one is actually deselected.
     */
    m_SelectedGirl = selected;
    HideWidget(m_GirlImage_id, (m_SelectedGirl < 0));        // hide/show image based on whether a girl is selected
    if (m_SelectedGirl < 0)
    {
        // if no girl is selected, clear girl info
        show_sheet(nullptr);
    }
    bool MatchSel = false;
    int first_candidate = -1;

    ForAllSelectedItems(m_SlaveList_id, [&](int sel) {
        MatchSel |= sel == m_SelectedGirl;
        if(first_candidate == -1)  first_candidate = sel;
    });

    if (!MatchSel) m_SelectedGirl = first_candidate;
    // if the player selected an empty slot make that into "nothing selected" and return
    //if (MarketSlaveGirls[selection] == nullptr) selection = -1;
    // disable/enable buttons based on whether a girl is selected
    DisableWidget(m_ShowMoreBtn_id, (m_SelectedGirl == -1));
    DisableWidget(m_BuySlaveBtn_id, (m_SelectedGirl == -1));
    if (m_TraitListT_id >= 0) EditTextItem("Traits:", m_TraitListT_id);
    if (m_GirlDesc_id >= 0)    EditTextItem("", m_GirlDesc_id);
    // selection of -1 means nothing selected, so we get to go home early
    if (m_SelectedGirl == -1) { show_sheet(nullptr); return true; }
    /*
     *    otherwise, we have (potentially) a new girl:
     *    set the global girl pointer
     *
     *    if we can't find the pointer. log an error and go home
     */
    sGirl *girl = g_Game->GetSlaveMarket().get_girl(m_SelectedGirl);
    if (!girl)
    {
        g_LogFile.log(ELogLevel::ERROR, "cScreenSlaveMarket::change_selected_girl: can't find girl data for selection (",
                m_SelectedGirl, ')');
        return true;
    }
    show_sheet(girl);
    ImageNum = -1;                                        // I don't understand where this is used...

    preparescreenitems(girl);
    PrepareImage(m_GirlImage_id, *girl, EImageBaseType::PRESENTED);
    HideWidget(m_GirlImage_id, false);

    return true;
}

void cScreenSlaveMarket::preparescreenitems(sGirl* girl)
{

    int trait_count = 0;
    std::stringstream traits_text;
    traits_text << "Traits:      ";

    // loop through her traits, populating the box
    auto traits = girl->get_trait_info();
    for (std::size_t i = 0; i < traits.size(); i++)
    {
        if (!traits[i].active) continue;
        trait_count++;
        if (m_TraitListT_id)
        {
            if (trait_count > 1) traits_text << ",   ";
            traits_text << traits[i].trait->display_name();
        }
    }
    // and finally, highlight the selected entry?
    if (m_TraitListT_id >= 0) EditTextItem(traits_text.str(), m_TraitListT_id);
    if (m_GirlDesc_id >= 0)    EditTextItem(girl->m_Desc, m_GirlDesc_id);
}

void cScreenSlaveMarket::update_release_text()
{
    // the row of buildings and the dungeon under the picture, with the chosen one highlighted
    int right = 0;
    if (cUIWidget* image = GetWidget(m_GirlImage_id)) right = image->GetXPos() + image->GetWidth();
    m_Destinations.update(*this, m_TargetBuilding, right);
    EditTextItem(cDestinationRow::rooms_text(m_TargetBuilding), m_RoomsFree_id);

    // the buy button says where they go
    if (cButton* buy = GetButton(m_BuySlaveBtn_id)) {
        std::string where = m_TargetBuilding ? m_TargetBuilding->name() : std::string("Dungeon");
        buy->SetLabel("Buy \xE2\x86\x92 " + where, buy->GetIcon(), buy->GetStyle());
    }
}

void cScreenSlaveMarket::show_sheet(sGirl* girl)
{
    m_Sheet->FollowWidget(GetWidget(m_SlaveDetails_id));
    if (!girl) {
        m_Sheet->SetSheet(sGirlSheet{}, false);
        m_SheetGirl = nullptr;
        return;
    }
    const bool same_girl = girl == m_SheetGirl;
    m_SheetGirl = girl;
    m_Sheet->SetSheet(build_girl_sheet(*girl, true), same_girl);
}

void cScreenSlaveMarket::Draw(const CGraphics& gfx)
{
    cSlavemarketScreenBase::Draw(gfx);
    m_Sheet->FollowWidget(GetWidget(m_SlaveDetails_id));
    m_Sheet->Draw();
}

void cScreenSlaveMarket::MouseClick(int x, int y, bool down)
{
    if (down ? m_Sheet->MouseDown(x, y) : m_Sheet->MouseUp(x, y)) return;
    cSlavemarketScreenBase::MouseClick(x, y, down);
}

void cScreenSlaveMarket::MouseWheel(int x, int y, bool down)
{
    if (m_Sheet->Wheel(x, y, down)) return;
    cSlavemarketScreenBase::MouseWheel(x, y, down);
}

void cScreenSlaveMarket::UpdateWindow(int x, int y)
{
    cSlavemarketScreenBase::UpdateWindow(x, y);
    m_Sheet->MouseMove(x, y);
}

bool cScreenSlaveMarket::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return m_Sheet->TooltipAt(x, y, key, content);
}

std::shared_ptr<cInterfaceWindow> screens::cSlavemarketScreenBase::create() {
    return std::make_shared<cScreenSlaveMarket>();
}

