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
#include "Poaching.h"
#include "Establishment.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "interface/TableCells.h"
#include "interface/constants.h"
#include "widgets/cButton.h"

namespace {
    std::string gold(int amount) { return amount > 0 ? std::to_string(amount) + " gold" : std::string("no gold"); }
}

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
    // back from a question (which gang, whether he courts her), the girl he looked at stays selected
    const sGirl* looked_at = back ? selected() : nullptr;
    const std::uint64_t keep = looked_at ? looked_at->GetID() : 0;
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
        sGirl* girl = owner->m_Girls.get_girl(i);
        const int grade = rival_girls::grade(*girl);
        const int earns = rival_girls::weekly_income(*girl, owner->m_Class);
        // stage 5c: what it asks for a slave ("-": she is free, or it sells him nothing). The price also shows in
        // the weeks in which the rival sells him no girl yet, so he can plan.
        const int price = poaching::asking_price(*owner, *girl);
        AddToListBox(m_GirlList_id, i, std::vector<FormattedCellData>{
                mk_text(girl->FullName()),
                FormattedCellData{grade, establishment::grade_letter(grade)},
                mk_text(girl->is_slave() ? "Slave" : "Free"),
                mk_num(girl->happiness()),
                mk_num(earns),
                price > 0 ? mk_num(price) : FormattedCellData{-1, "-"}});
    }
    update_details();
    int select = 0;
    for (int i = 0; looked_at && i < (int)owner->m_Girls.num(); ++i) {
        if (owner->m_Girls.get_girl(i)->GetID() == keep) select = i;
    }
    if (owner->num_girls() > 0) SetSelectedItemInList(m_GirlList_id, select, true);
}

void cScreenRivalGirls::setup_callbacks()
{
    SetListBoxSelectionCallback(m_GirlList_id, [this](int sel) { selection_change(sel); });
    SetListBoxHotKeys(m_GirlList_id, SDLK_A, SDLK_D);
    SetButtonCallback(m_BuyBtn_id, [this]() { buy(); });
    SetButtonCallback(m_OfferBtn_id, [this]() { offer(); });
    SetButtonCallback(m_GangBtn_id, [this]() { send_gang(); });
    SetButtonCallback(m_TargetBtn_id, [this]() {
        if (g_Game->buildings().num_buildings() > 1) cycle_building(1);
        update_actions();
    });
}

sGirl* cScreenRivalGirls::selected() const
{
    cRival* owner = rival();
    return owner && m_Selection >= 0 ? owner->m_Girls.get_girl(m_Selection) : nullptr;
}

cBuilding* cScreenRivalGirls::target() const
{
    if (!g_Game || g_Game->buildings().num_buildings() == 0) return nullptr;
    return &active_building();
}

std::string cScreenRivalGirls::deal_text() const
{
    cRival* owner = rival();
    sGirl* girl = selected();
    if (!owner || !girl) return {};
    auto& rivals = g_Game->rivals();
    if (girl->is_slave()) {
        const std::string why = rivals.why_not_buy_girl(*owner, *girl, target());
        const int price = poaching::asking_price(*owner, *girl);
        if (!why.empty()) {
            // in the pause between two sales he still sees what she would cost him
            if (price > 0 && poaching::weeks_to_next_sale(*owner) > 0 && why == poaching::why_not_sell(*owner, *girl))
                return why + " It would ask " + gold(price) + " for her today.";
            return why;
        }
        return owner->m_Name + " asks " + gold(price) + " for her: " + poaching::price_text(*owner, *girl);
    }
    // a free girl: what she asks to come, or how his courtship of her stands
    std::string text = rivals.court_text(*owner, *girl);
    if (owner->m_CourtGirl == 0) {
        const std::string why = rivals.why_not_court(*owner, *girl, target());
        if (!why.empty()) text += " " + why;
    }
    return text;
}

void cScreenRivalGirls::update_actions()
{
    cRival* owner = rival();
    sGirl* girl = selected();
    cBuilding* where = target();
    if (cButton* button = GetButton(m_TargetBtn_id)) {
        std::string label = where ? "To " + where->name() + " (" + std::to_string(where->free_rooms()) + " free)"
                                  : std::string("To: no building");
        button->SetLabel(label, button->GetIcon(), button->GetStyle());
    }
    auto& rivals = g_Game->rivals();
    DisableWidget(m_BuyBtn_id, !owner || !girl || !girl->is_slave() ||
                                  !rivals.why_not_buy_girl(*owner, *girl, where).empty());
    // a free girl he can court, or the one he courts (to give her up)
    DisableWidget(m_OfferBtn_id, !owner || !girl || girl->is_slave() ||
                                    (owner->m_CourtGirl != girl->GetID() &&
                                     !rivals.why_not_court(*owner, *girl, where).empty()));
    DisableWidget(m_GangBtn_id, !owner || !girl || cRivalManager::spared(*owner) ||
                                   g_Game->gang_manager().GetPlayerGangs().empty());
    EditTextItem(deal_text(), m_DealText_id);
}

void cScreenRivalGirls::buy()
{
    cRival* owner = rival();
    sGirl* girl = selected();
    cBuilding* where = target();
    if (!owner || !girl || !where) return;
    const std::string why = g_Game->rivals().why_not_buy_girl(*owner, *girl, where);
    if (!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    push_message(g_Game->rivals().buy_girl(*owner, *girl, *where), COLOR_POSITIVE);
    init(true);
}

void cScreenRivalGirls::offer()
{
    cRival* owner = rival();
    sGirl* girl = selected();
    if (!owner || !girl) return;
    auto& rivals = g_Game->rivals();
    const std::string name = girl->FullName();

    // the girl he courts: he can give her up
    if (owner->m_CourtGirl == girl->GetID()) {
        std::vector<std::string> options;
        options.push_back(owner->m_CourtPaid > 0 ? "Give her up: your gifts of " + gold(owner->m_CourtPaid) + " are lost"
                                                 : std::string("Give her up"));
        options.emplace_back("Go on courting her");
        input_choice(rivals.court_text(*owner, *girl), std::move(options), [this](int choice) {
            cRival* house = rival();
            if (!house || choice != 0) return;
            push_message(g_Game->rivals().give_up_courting(*house), COLOR_WARNING);
            init(true);
        });
        return;
    }

    const std::string why = rivals.why_not_court(*owner, *girl, target());
    if (!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    // he sees what she asks before he begins
    const int asks = rivals.court_asks(*owner, *girl);
    const std::string weeks = std::to_string(poaching::COURT_WEEKS);
    std::vector<std::string> options;
    options.push_back("Court her: " + (asks > 0 ? gold(asks) + " in " + weeks + " weekly gifts" : std::string("no gold")));
    options.emplace_back("Cancel");
    const std::string question =
            "Do you court " + name + "? " + rivals.court_text(*owner, *girl) + " She comes after " + weeks +
            " weeks, if she has all of it by then; if not, she stays and your gifts are lost. For " +
            std::to_string(poaching::PROMISE_WEEKS) + " weeks after she came you cannot take more of her earnings "
            "than you promise her now.";
    input_choice(question, std::move(options), [this](int choice) {
        if (choice == 0) begin_courting();
    });
}

void cScreenRivalGirls::begin_courting()
{
    cRival* owner = rival();
    sGirl* girl = selected();
    cBuilding* where = target();
    if (!owner || !girl || !where) return;
    const std::string why = g_Game->rivals().why_not_court(*owner, *girl, where);
    if (!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    push_message(g_Game->rivals().court(*owner, *girl, *where), COLOR_POSITIVE);
    init(true);
}

std::string cScreenRivalGirls::gang_question() const
{
    cRival* owner = rival();
    sGirl* girl = selected();
    if (!owner || !girl) return {};
    return "Which gang breaks into " + owner->m_BrothelName + " for " + girl->FullName() + "? " +
           poaching::guards_text(*owner, *girl) + " Your men must beat them all in one week; if they are beaten, "
           "they come home and the house is on its guard for " + std::to_string(poaching::ALARM_WEEKS) + " weeks. " +
           owner->m_Name + " will want revenge, and the town guard counts it as a kidnapping." +
           // it pays for a girl once
           (g_Game->rivals().bought_back(*owner, *girl)
                    ? " It bought her back from you once: it will not offer gold for her again."
                    : std::string());
}

void cScreenRivalGirls::send_gang()
{
    cRival* owner = rival();
    sGirl* girl = selected();
    if (!owner || !girl) return;
    if (cRivalManager::spared(*owner)) {
        push_message("You gave " + owner->m_Name + " your word: your men leave it alone.", COLOR_WARNING);
        return;
    }
    auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    if (gangs.empty()) {
        push_message("You have no gang to send.", COLOR_WARNING);
        return;
    }
    std::vector<std::string> options;
    for (auto& gang : gangs) {
        options.push_back(gang->name() + " (" + std::to_string(gang->m_Num) + " men, " +
                          gang_mission_short_name(gang->m_MissionID) + ")");
    }
    options.emplace_back("Cancel");
    const std::string lot = s_Lot;
    const std::uint64_t id = girl->GetID();
    const std::string name = girl->FullName();
    input_choice(gang_question(), std::move(options), [this, lot, id, name](int choice) {
        auto& list = g_Game->gang_manager().GetPlayerGangs();
        if (choice < 0 || choice >= (int)list.size()) return;
        sGang& gang = *list[choice];
        g_Game->gang_manager().SendForGirl(gang, lot, id, name);
        push_message(gang.name() + " goes for " + name + " this week.", COLOR_POSITIVE);
        update_actions();
    });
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
    update_actions();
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

void cScreenRivalGirls::OnKeyPress(sKeyPress keysym)
{
    // S: the next page of the sheet; Shift+S: the job ratings
    if (keysym.sym == SDLK_S) {
        if (keysym.mod & SDL_KMOD_SHIFT) m_Sheet->SetPage(SHEET_JOBS);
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
