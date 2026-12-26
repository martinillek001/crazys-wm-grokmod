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

#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "cScreenPrison.h"
#include "Prison.h"
#include "interface/cWindowManager.h"
#include "IGame.h"
#include <sstream>
#include "character/predicates.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "widgets/cButton.h"
#include "cGirlSheet.h"

namespace {
    /// the rows of the list from here on are the men of the player's gangs
    constexpr int GANG_ROWS = 1000;
    const char* const DOT = " \xC2\xB7 ";

    std::string gold_text(int gold) {
        return std::to_string(gold) + " gold";
    }
}

cScreenPrison::cScreenPrison() : m_Sheet(std::make_unique<cGirlSheetView>())
{
    m_Sheet->SetEmptyText("No prisoner selected");
}

cScreenPrison::~cScreenPrison() = default;

void cScreenPrison::init(bool back)
{
    Focused();

    // the sheet takes the place of the detail text; its tabs take the place of "More Details"
    HideWidget(m_ShowMoreBtn_id, true);
    selection = -1;
    update_details();

    ClearListBox(m_PrisonList_id);
    auto& girls = g_Game->GetPrison();
    for(int i = 0; i < (int)girls.num(); ++i)
    {
        sGirl& girl = *girls.get_girl(i);
        const prison::sRecord& record = g_Game->prison().record(girl);
        std::string owner = "\xE2\x80\x93", terms = "Not for sale";
        bool possible = false;
        if (record.players()) {
            owner = girl.is_slave() ? "You" : "Works for you";
            terms = gold_text(prison::release_cost(girl));
            possible = g_Game->gold().afford(prison::release_cost(girl));
        } else if (prison::can_be_offered(girl)) {
            terms = std::to_string(prison::offer_chance(girl).Percent) + "%" + DOT + gold_text(prison::fine(girl));
            possible = prison::why_not_offer(girl, active_building()).empty();
        } else if (prison::for_sale(girl)) {
            owner = "Nobody";
            terms = gold_text(prison::price(girl));
            possible = prison::why_not_buy(girl).empty();
        } else {
            owner = record.Owner;
        }
        AddToListBox(m_PrisonList_id, i, std::vector<FormattedCellData>{
                mk_text(girl.FullName()), mk_text(prison::data(record.Offence).Name),
                mk_text(girl.is_slave() ? "Slave" : "Free"), mk_text(owner), mk_num(record.WeeksLeft), mk_text(terms)},
                possible ? COLOR_NEUTRAL : COLOR_NEUTRAL2);
    }
    const auto& gangs = g_Game->prison().gang_men();
    for (int i = 0; i < (int)gangs.size(); ++i) {
        AddToListBox(m_PrisonList_id, GANG_ROWS + i, std::vector<FormattedCellData>{
                mk_text(gangs[i].Gang + " (" + std::to_string(gangs[i].Men) + (gangs[i].Men == 1 ? " man)" : " men)")),
                mk_text("Caught in a raid"), mk_text("Gang"), mk_text("You"), mk_num(gangs[i].WeeksLeft),
                mk_text(gold_text(prison::bail(gangs[i])))},
                prison::why_not_bail(gangs[i]).empty() ? COLOR_NEUTRAL : COLOR_NEUTRAL2);
    }
    if (girls.num() > 0) SetSelectedItemInList(m_PrisonList_id, 0, true);
    else if (!gangs.empty()) SetSelectedItemInList(m_PrisonList_id, GANG_ROWS, true);
}

void cScreenPrison::setup_callbacks()
{
    SetButtonCallback(m_ShowMoreBtn_id, [this]() { more_button(); });
    SetButtonCallback(m_ReleaseBtn_id, [this]() {
        act();
        init(false);
    });

    SetListBoxSelectionCallback(m_PrisonList_id, [this](int sel) { selection_change(sel); });
    SetListBoxHotKeys(m_PrisonList_id, SDLK_a,  SDLK_d);
}

void cScreenPrison::selection_change(int selection)
{
    this->selection = selection;
    update_details();
}

void cScreenPrison::set_action(const std::string& label, const std::string& icon, const std::string& title,
                               const std::string& tooltip, const std::string& why_not)
{
    if (cButton* button = GetButton(m_ReleaseBtn_id)) button->SetLabel(label, icon, button->GetStyle());
    DisableWidget(m_ReleaseBtn_id, !why_not.empty());
    SetWidgetTooltip(m_ReleaseBtn_id, title, why_not.empty() ? tooltip : tooltip.empty() ? why_not : why_not + "\n" + tooltip);
}

void cScreenPrison::update_details()
{
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    const auto& gangs = g_Game->prison().gang_men();
    sGirl* girl = get_selected_girl();

    m_Sheet->SetEmptyText("No prisoner selected");
    if (selection >= GANG_ROWS && selection - GANG_ROWS < (int)gangs.size()) {
        const auto& men = gangs[selection - GANG_ROWS];
        m_Sheet->SetEmptyText("Men of your gang " + men.Gang);
        set_action("Pay their bail" + std::string(DOT) + gold_text(prison::bail(men)), "unlock", "Pay their bail",
                   "They go back to their gang at once.", prison::why_not_bail(men));
    } else if (!girl) {
        set_action("Release", "unlock", "", "", "Select a prisoner.");
    } else if (g_Game->prison().record(*girl).players()) {
        const int cost = prison::release_cost(*girl);
        set_action("Pay her release" + std::string(DOT) + gold_text(cost), "unlock", "Pay for her release",
                   "She goes to " + active_building().name() + ", or to your dungeon if it is full. Otherwise she comes "
                   "back when her time is over.",
                   g_Game->gold().afford(cost) ? "" : "You cannot pay " + gold_text(cost) + ".");
    } else if (prison::can_be_offered(*girl)) {
        const auto chance = prison::offer_chance(*girl);
        const int fine = prison::fine(*girl);
        set_action("Make an offer" + std::string(DOT) + std::to_string(chance.Percent) + "%", "talk", "Make her an offer",
                   "You pay her fine of " + gold_text(fine) + " and she works off " +
                   gold_text((fine * prison::WORK_OFF_PERCENT + 50) / 100) + " in " + active_building().name() +
                   ". If she refuses, you pay nothing.\n" + chance.text(),
                   prison::why_not_offer(*girl, active_building()));
    } else if (prison::for_sale(*girl)) {
        set_action("Buy" + std::string(DOT) + gold_text(prison::price(*girl)), "buy", "Buy her",
                   "She goes to " + active_building().name() + ", or to your dungeon if it is full. She has papers, but a "
                   "slave from the prison sells for three quarters of her price.", prison::why_not_buy(*girl));
    } else {
        set_action("Belongs to someone", "chain", "Not for sale", "", prison::why_not_buy(*girl));
    }

    if (!girl) {
        m_Sheet->SetSheet(sGirlSheet{}, false);
        m_SheetGirl = nullptr;
        return;
    }
    const bool same_girl = girl == m_SheetGirl;
    m_SheetGirl = girl;
    m_Sheet->SetSheet(build_girl_sheet(*girl, true), same_girl);
}

sGirl* cScreenPrison::get_selected_girl()
{
    return selection < 0 || selection >= GANG_ROWS ? nullptr : g_Game->GetPrison().get_girl(selection);
}

void cScreenPrison::more_button()
{
    m_Sheet->NextPage();
}

void cScreenPrison::act()
{
    if (selection >= GANG_ROWS) {
        prison::buy_bail(selection - GANG_ROWS);
        return;
    }
    sGirl* girl = get_selected_girl();
    if (!girl) return;
    if (g_Game->prison().record(*girl).players()) prison::buy_release(*girl, active_building());
    else if (prison::can_be_offered(*girl)) prison::make_offer(*girl, active_building());
    else prison::buy_slave(*girl, active_building());
}

std::shared_ptr<cInterfaceWindow> screens::cPrisonScreenBase::create() {
    return std::make_shared<cScreenPrison>();
}

void cScreenPrison::Draw(const CGraphics& gfx)
{
    cPrisonScreenBase::Draw(gfx);
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    m_Sheet->Draw();
}

void cScreenPrison::MouseClick(int x, int y, bool down)
{
    if (down ? m_Sheet->MouseDown(x, y) : m_Sheet->MouseUp(x, y)) return;
    cPrisonScreenBase::MouseClick(x, y, down);
}

void cScreenPrison::MouseWheel(int x, int y, bool down)
{
    if (m_Sheet->Wheel(x, y, down)) return;
    cPrisonScreenBase::MouseWheel(x, y, down);
}

void cScreenPrison::UpdateWindow(int x, int y)
{
    cPrisonScreenBase::UpdateWindow(x, y);
    m_Sheet->MouseMove(x, y);
}

void cScreenPrison::OnKeyPress(SDL_Keysym keysym)
{
    // S: the next page of the sheet; Shift+S: the job ratings
    if (keysym.sym == SDLK_s) {
        if (keysym.mod & KMOD_SHIFT) m_Sheet->SetPage(SHEET_JOBS);
        else m_Sheet->NextPage();
        MarkKeyHandled();
        return;
    }
    cPrisonScreenBase::OnKeyPress(keysym);
}

bool cScreenPrison::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return m_Sheet->TooltipAt(x, y, key, content);
}
