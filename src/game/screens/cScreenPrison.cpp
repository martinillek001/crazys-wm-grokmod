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
#include "interface/cWindowManager.h"
#include "IGame.h"
#include <sstream>
#include "character/predicates.h"
#include "character/cGirlPool.h"
#include "widgets/cButton.h"
#include "cGirlSheet.h"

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
    DisableWidget(m_ReleaseBtn_id, true);
    selection = -1;
    update_details();

    ClearListBox(m_PrisonList_id);
    auto& prison = g_Game->GetPrison();
    for(int i = 0; i < prison.num(); ++i)
    {
        sGirl* girl = prison.get_girl(i);
        const int cost = PrisonReleaseCost(*girl);
        const int color = g_Game->gold().afford((double)cost) ? COLOR_NEUTRAL : COLOR_NEUTRAL2;
        AddToListBox(m_PrisonList_id, i, std::vector<FormattedCellData>{mk_text(girl->FullName()), mk_num(cost)}, color);
    }
    if (prison.num() > 0) SetSelectedItemInList(m_PrisonList_id, 0, true);
}

void cScreenPrison::setup_callbacks()
{
    SetButtonCallback(m_ShowMoreBtn_id, [this]() { more_button(); });
    SetButtonCallback(m_ReleaseBtn_id, [this]() {
        release_button();
        init(false);
    });

    SetListBoxSelectionCallback(m_PrisonList_id, [this](int sel) { selection_change(sel); });
    SetListBoxHotKeys(m_PrisonList_id, SDLK_a,  SDLK_d);
}

void cScreenPrison::selection_change(int selection)
{
    DisableWidget(m_ReleaseBtn_id, (selection == -1));
    this->selection = selection;
    update_details();
}

void cScreenPrison::update_details()
{
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    sGirl* girl = selection == -1 ? nullptr : get_selected_girl();

    // the release button says what it costs
    if (cButton* release = GetButton(m_ReleaseBtn_id)) {
        std::string label = "Release";
        if (girl) label += " \xC2\xB7 " + std::to_string(PrisonReleaseCost(*girl)) + " gold";
        release->SetLabel(label, release->GetIcon(), release->GetStyle());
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
    return g_Game->GetPrison().get_girl(selection);
}

void cScreenPrison::more_button()
{
    m_Sheet->NextPage();
}

void cScreenPrison::release_button()
{
    if (selection == -1) return;
    sGirl* pgirls = get_selected_girl();
    if (!pgirls) return;
    int cost = PrisonReleaseCost(*pgirls);
    if (!g_Game->gold().afford((double)cost))
    {
        push_notice("Not enough gold\nHer release costs " + std::to_string(cost) + " gold.", COLOR_WARNING);
        return;
    }
    g_Game->gold().item_cost((double)cost);
    g_Game->gold().girl_support((double)cost);
    auto girl = g_Game->GetPrison().TakeGirl(pgirls);
    cBuilding& bld = active_building();
    if (bld.free_rooms() < 1)
    {
        std::string text = pgirls->FullName();
        text += " has been sent to your dungeon, since current brothel is full.";
        push_message(text, 0);
        g_Game->dungeon().AddGirl(std::move(girl), DUNGEON_NEWGIRL);
    }
    else
    {
        std::string text = pgirls->FullName();
        text += " has been sent to your current brothel.";
        push_message(text, 0);
        bld.add_girl(std::move(girl));
    }
}

int cScreenPrison::PrisonReleaseCost(sGirl& girl)
{
    cGirls::UpdateAskPrice(girl, false);
    int cost = girl.askprice() * 15;
    cost += cGirls::GetSkillWorth(girl);
    if (is_virgin(girl)) cost += int(cost / 2);    //    `J` fixed virgin adds half cost more
    cost *= 2;
    return cost;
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
