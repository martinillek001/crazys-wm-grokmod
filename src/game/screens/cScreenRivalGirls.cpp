/*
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

#include "cScreenRivalGirls.h"
#include "cGirlSheet.h"
#include "IGame.h"
#include "cRival.h"
#include "RivalGirls.h"
#include "Establishment.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "interface/TableCells.h"

std::string cScreenRivalGirls::s_Lot;

cScreenRivalGirls::cScreenRivalGirls() : m_Sheet(std::make_unique<cGirlSheetView>())
{
    m_Sheet->SetEmptyText("No girl selected");
}

cScreenRivalGirls::~cScreenRivalGirls() = default;

void cScreenRivalGirls::show(const std::string& lot)
{
    s_Lot = lot;
}

cRival* cScreenRivalGirls::rival() const
{
    return g_Game ? g_Game->rivals().rival_on(s_Lot) : nullptr;
}

void cScreenRivalGirls::init(bool back)
{
    Focused();
    m_Selection = -1;
    ClearListBox(m_GirlList_id);

    cRival* owner = rival();
    if (!owner) {
        EditTextItem("A rival's girls", m_ScreenHeader_id);
        EditTextItem("", m_SubHeader_id);
        update_details();
        return;
    }
    EditTextItem("The girls of " + owner->m_BrothelName, m_ScreenHeader_id);
    EditTextItem(owner->m_Name + " \xC2\xB7 " + establishment::class_data(owner->m_Class).Name + " \xC2\xB7 " +
                 std::to_string(owner->num_girls()) + " of " + std::to_string(owner->max_girls()) + " rooms",
                 m_SubHeader_id);
    for (int i = 0; i < (int)owner->m_Girls.num(); ++i) {
        const sGirl* girl = owner->m_Girls.get_girl(i);
        const int grade = rival_girls::grade(*girl);
        const int earns = rival_girls::weekly_income(*girl, owner->m_Class);
        AddToListBox(m_GirlList_id, i, std::vector<FormattedCellData>{
                mk_text(girl->FullName()),
                FormattedCellData{grade, establishment::grade_letter(grade)},
                mk_text(girl->is_slave() ? "Slave" : "Free"),
                mk_num(girl->happiness()),
                mk_num(earns)});
    }
    update_details();
    if (owner->num_girls() > 0) SetSelectedItemInList(m_GirlList_id, 0, true);
}

void cScreenRivalGirls::setup_callbacks()
{
    SetListBoxSelectionCallback(m_GirlList_id, [this](int sel) { selection_change(sel); });
    SetListBoxHotKeys(m_GirlList_id, SDLK_a, SDLK_d);
}

void cScreenRivalGirls::selection_change(int selection)
{
    m_Selection = selection;
    update_details();
}

void cScreenRivalGirls::update_details()
{
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    cRival* owner = rival();
    sGirl* girl = owner && m_Selection >= 0 ? owner->m_Girls.get_girl(m_Selection) : nullptr;
    if (!girl) {
        m_Sheet->SetSheet(sGirlSheet{}, false);
        m_SheetGirl = nullptr;
        HideWidget(m_GirlImage_id, true);
        return;
    }
    PrepareImage(m_GirlImage_id, *girl, EImageBaseType::PORTRAIT);
    HideWidget(m_GirlImage_id, false);
    const bool same_girl = girl == m_SheetGirl;
    m_SheetGirl = girl;
    m_Sheet->SetSheet(build_girl_sheet(*girl, true), same_girl);
}

std::shared_ptr<cInterfaceWindow> screens::cRivalGirlsScreenBase::create() {
    return std::make_shared<cScreenRivalGirls>();
}

void cScreenRivalGirls::Draw(const CGraphics& gfx)
{
    cRivalGirlsScreenBase::Draw(gfx);
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    m_Sheet->Draw();
}

void cScreenRivalGirls::MouseClick(int x, int y, bool down)
{
    if (down ? m_Sheet->MouseDown(x, y) : m_Sheet->MouseUp(x, y)) return;
    cRivalGirlsScreenBase::MouseClick(x, y, down);
}

void cScreenRivalGirls::MouseWheel(int x, int y, bool down)
{
    if (m_Sheet->Wheel(x, y, down)) return;
    cRivalGirlsScreenBase::MouseWheel(x, y, down);
}

void cScreenRivalGirls::UpdateWindow(int x, int y)
{
    cRivalGirlsScreenBase::UpdateWindow(x, y);
    m_Sheet->MouseMove(x, y);
}

void cScreenRivalGirls::OnKeyPress(SDL_Keysym keysym)
{
    // S: the next page of the sheet; Shift+S: the job ratings
    if (keysym.sym == SDLK_s) {
        if (keysym.mod & KMOD_SHIFT) m_Sheet->SetPage(SHEET_JOBS);
        else m_Sheet->NextPage();
        MarkKeyHandled();
        return;
    }
    cRivalGirlsScreenBase::OnKeyPress(keysym);
}

bool cScreenRivalGirls::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return m_Sheet->TooltipAt(x, y, key, content);
}
