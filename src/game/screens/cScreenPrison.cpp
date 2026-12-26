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
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "cScreenPrison.h"
#include "Prison.h"
#include "cGangs.h"
#include "cRival.h"
#include "Factions.h"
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
            if (record.rivals()) owner = record.Owner;
            terms = std::to_string(prison::offer_chance(girl).Percent) + "%" + DOT + gold_text(prison::fine(girl));
            possible = prison::why_not_offer(girl, active_building()).empty();
        } else if (prison::on_auction(girl)) {
            owner = "At auction";
            terms = "Bid " + gold_text(g_Game->prison().auction().next());
            possible = prison::why_not_bid(girl).empty();
        } else if (prison::for_sale(girl)) {
            owner = "Nobody";
            terms = gold_text(prison::price(girl));
            possible = prison::why_not_buy(girl).empty();
        } else {
            owner = record.Owner;
        }
        if (prison::is_hired(girl)) owner = "Works for you";
        AddToListBox(m_PrisonList_id, i, std::vector<FormattedCellData>{
                mk_text(girl.FullName()), mk_text(prison::data(record.Offence).Name),
                mk_text(girl.is_slave() ? "Slave" : "Free"), mk_text(owner), mk_num(record.WeeksLeft), mk_text(terms)},
                possible ? COLOR_NEUTRAL : COLOR_NEUTRAL2);
    }
    const auto& gangs = g_Game->prison().gang_men();
    for (int i = 0; i < (int)gangs.size(); ++i) {
        const bool theirs = !gangs[i].Rival.empty(), town = gangs[i].Town;
        AddToListBox(m_PrisonList_id, GANG_ROWS + i, std::vector<FormattedCellData>{
                mk_text(gangs[i].Gang + " (" + std::to_string(gangs[i].Men) + (gangs[i].Men == 1 ? " man)" : " men)")),
                mk_text(theirs || town ? "Fighting in town" : "Caught in a raid"), mk_text(town ? "Men" : "Gang"),
                mk_text(theirs ? gangs[i].Rival : town ? "Nobody" : "You"), mk_num(gangs[i].WeeksLeft),
                mk_text(theirs ? "Not for sale" : gold_text(town ? prison::recruit_cost(gangs[i]) : prison::bail(gangs[i])))},
                (town ? prison::why_not_recruit(gangs[i]) : prison::why_not_bail(gangs[i])).empty() ? COLOR_NEUTRAL : COLOR_NEUTRAL2);
    }
    if (girls.num() > 0) SetSelectedItemInList(m_PrisonList_id, 0, true);
    else if (!gangs.empty()) SetSelectedItemInList(m_PrisonList_id, GANG_ROWS, true);
}

void cScreenPrison::setup_callbacks()
{
    SetButtonCallback(m_ShowMoreBtn_id, [this]() { more_button(); });
    SetButtonCallback(m_ReleaseBtn_id, [this]() {
        // at an auction she stays selected for the next bid
        const int row = selection;
        const sGirl* girl = get_selected_girl();
        const bool auction = girl && prison::on_auction(*girl);
        act();
        init(false);
        if (auction && g_Game->prison().auction().Girl) SetSelectedItemInList(m_PrisonList_id, row, true);
    });
    SetButtonCallback(m_RigBtn_id, [this]() { own_selected() ? break_out() : rig_trial(); });
    SetButtonCallback(m_AskBtn_id, [this]() { ask(); });
    SetButtonCallback(m_HireBtn_id, [this]() { hire(); });
    SetButtonCallback(m_SendBackBtn_id, [this]() { send_back(); });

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
    set_button(m_ReleaseBtn_id, label, icon, title, tooltip, why_not);
}

void cScreenPrison::set_button(int button_id, const std::string& label, const std::string& icon, const std::string& title,
                               const std::string& tooltip, const std::string& why_not)
{
    if (cButton* button = GetButton(button_id)) button->SetLabel(label, icon, button->GetStyle());
    DisableWidget(button_id, !why_not.empty());
    SetWidgetTooltip(button_id, title, why_not.empty() ? tooltip : tooltip.empty() ? why_not : why_not + "\n" + tooltip);
}

namespace {
    /// What a rigged trial costs and does, for the tooltip and the question.
    std::string rig_text(sGirl& girl)
    {
        const cRival* rival = prison::rival_of(girl);
        const int chance = prison::rig_chance();
        return "A bribe of " + gold_text(prison::rig_bribe(girl)) + " and a " + std::to_string(chance) +
               "% chance, by your standing with the city hall. If it works, you pay " + gold_text(prison::rig_price(girl)) +
               " more and she is your slave, with papers. If not, she goes free, your suspicion rises by " +
               std::to_string(prison::RIG_SUSPICION) + " and the city hall's standing falls by " +
               std::to_string(-prison::RIG_CITY_HALL) + ". Either way the church's falls by " +
               std::to_string(-prison::rig_church()) + " and you grow more evil." +
               (rival ? " " + rival->m_Name + " takes it as an attack." : "");
    }

    /// The same for a break-out.
    std::string break_out_text()
    {
        const sGang* gang = prison::break_out_gang();
        if (!gang) return "";
        return gang->name() + " would go, with a chance of " + std::to_string(prison::break_out_chance()) +
               "%, by its skills, its men and how busy the guard is. If it fails, half the gang is locked up, the guard's "
               "standing falls by " + std::to_string(-prison::BREAK_GUARD) + ", your suspicion rises by " +
               std::to_string(prison::BREAK_SUSPICION_FAILED) + " and the time to sit grows by " +
               std::to_string(prison::BREAK_WEEKS) + " weeks. If it works, your suspicion rises by " +
               std::to_string(prison::BREAK_SUSPICION) + ". Then the guard keeps a double watch for " +
               std::to_string(prison::ALERT_WEEKS) + " weeks.";
    }

    std::string auction_text(const cBuilding& destination)
    {
        const auto& auction = g_Game->prison().auction();
        std::string text = auction.Leader.empty() ? "Nobody has bid yet." : auction.Leader + " has bid " + gold_text(auction.Bid) + ".";
        std::string names;
        for (const auto& bidder : auction.Bidders) names += (names.empty() ? "" : ", ") + bidder.Rival;
        text += names.empty() ? " No rival has come." : " In the hall: " + names + ".";
        return text + " If nobody answers your bid, she goes to " + destination.name() + ", or to your dungeon if it is full. "
               "Without you the rivals settle it at the end of the week.";
    }
}

void cScreenPrison::update_other_actions(sGirl* girl)
{
    const std::string none = "Select a prisoner.";
    if (own_selected()) {
        const int chance = prison::break_out_chance();
        set_button(m_RigBtn_id, girl ? "Break her out" : "Break them out", "unlock", "Break out of the prison",
                   break_out_text(), girl ? prison::why_not_break_out(*girl) : prison::why_not_break_out(*get_selected_men()));
        if (chance > 0) {
            if (cButton* button = GetButton(m_RigBtn_id)) {
                button->SetLabel(button->GetLabel() + DOT + std::to_string(chance) + "%", "unlock", button->GetStyle());
            }
        }
    } else if (girl && prison::can_be_offered(*girl)) {
        set_button(m_RigBtn_id, "Rig her trial" + std::string(DOT) + std::to_string(prison::rig_chance()) + "%", "chain",
                   "Have her sentenced to slavery", rig_text(*girl), prison::why_not_rig(*girl));
    } else {
        set_button(m_RigBtn_id, "Rig her trial", "chain", "Have her sentenced to slavery", "",
                   girl ? prison::why_not_rig(*girl) : none);
    }
    set_button(m_AskBtn_id, "Ask what she knows" + std::string(DOT) + gold_text(prison::ASK_COST), "info",
               "Ask what she knows", !girl ? "" : prison::rival_of(*girl) ? "She tells you how her house stands: its gold, "
               "its earnings and its gangs." : "Your men need a week less to scout the target of the heist.",
               girl ? prison::why_not_ask(*girl) : none);
    if (girl && prison::is_hired(*girl)) {
        const cBuilding* place = g_Game->buildings().building_on(g_Game->prison().record(*girl).WorksAt);
        set_button(m_HireBtn_id, "Back to her cell", "b-farm", "Back to her cell",
                   "She works in " + (place ? place->name() : std::string("a building you lost")) + " for " +
                   gold_text(prison::HIRE_COST) + " a week.", "");
    } else {
        const std::string why = girl ? prison::why_not_hire(*girl) : none;
        std::string text;
        if (girl && why.empty()) {
            const cBuilding* place = prison::workplace(&active_building());
            text = "She works in " + place->name() + " while she sits, and makes goods worth about " +
                   gold_text(prison::work_worth(*girl, *place)) + " a week. Each week she gets away with a chance of " +
                   std::to_string(prison::escape_chance(*girl)) + "%: then you pay " + gold_text(prison::ESCAPE_FINE) +
                   " and the guard's standing falls by " + std::to_string(-prison::ESCAPE_GUARD) + ".";
        }
        set_button(m_HireBtn_id, "Hire her" + std::string(DOT) + gold_text(prison::HIRE_COST) + " a week", "b-farm",
                   "Hire her for the farm or the workshop", text, why);
    }
    if (girl && prison::can_be_offered(*girl) && !prison::rival_of(*girl)) {
        set_button(m_SendBackBtn_id, "Church shelter" + std::string(DOT) + gold_text(prison::fine(*girl)), "user-check",
                   "Get her into the church's shelter", "You pay her fine and the church takes her in. You do not get her, "
                   "but the church's standing rises by " + std::to_string(prison::SHELTER_CHURCH) +
                   " and people think better of you.", prison::why_not_church(*girl));
    } else if (const cRival* rival = girl ? prison::rival_of(*girl) : nullptr) {
        set_button(m_SendBackBtn_id, "Send her back" + std::string(DOT) + gold_text(prison::send_back_cost()), "transfer",
                   "Send her back to " + rival->m_Name, "You pay the guard, and the attitude of " + rival->m_Name +
                   " to you rises by " + std::to_string(prison::SEND_BACK_THANKS) + ".", prison::why_not_send_back(*girl));
    } else {
        set_button(m_SendBackBtn_id, "Send her back", "transfer", "Send her back to a rival", "",
                   girl ? prison::why_not_send_back(*girl) : none);
    }
}

void cScreenPrison::break_out()
{
    const sGirl* girl = get_selected_girl();
    const auto* men = get_selected_men();
    if (!(girl ? prison::why_not_break_out(*girl) : men ? prison::why_not_break_out(*men) : "nobody").empty()) return;
    const std::uint64_t id = girl ? girl->GetID() : 0;
    const int index = selection - GANG_ROWS;
    input_choice("Break " + (girl ? girl->FullName() : "the men of " + men->Gang) + " out of prison? " + break_out_text(),
                 {"Send the gang", "Cancel"}, [this, id, index](int choice) {
        if (choice != 0) return;
        if (id == 0) prison::break_out_men(index);
        else if (sGirl* chosen = g_Game->GetPrison().find_by_id(id)) prison::break_out(*chosen);
        init(false);
    });
}

void cScreenPrison::rig_trial()
{
    sGirl* girl = get_selected_girl();
    if (!girl || !prison::why_not_rig(*girl).empty()) return;
    const std::uint64_t id = girl->GetID();
    input_choice("Have " + girl->FullName() + " sentenced to slavery? " + rig_text(*girl), {"Bribe the judge", "Cancel"},
                 [this, id](int choice) {
        sGirl* chosen = g_Game->GetPrison().find_by_id(id);
        if (choice != 0 || !chosen) return;
        prison::rig_trial(*chosen, active_building());
        init(false);
    });
}

void cScreenPrison::send_back()
{
    sGirl* girl = get_selected_girl();
    if (!girl) return;
    if (prison::rival_of(*girl)) prison::send_back(*girl);
    else prison::send_to_church(*girl);
    init(false);
}

void cScreenPrison::ask()
{
    sGirl* girl = get_selected_girl();
    if (!girl) return;
    const int row = selection;
    prison::ask(*girl);
    init(false);
    SetSelectedItemInList(m_PrisonList_id, row, true);
}

void cScreenPrison::hire()
{
    sGirl* girl = get_selected_girl();
    if (!girl) return;
    const int row = selection;
    if (prison::is_hired(*girl)) prison::end_hire(*girl);
    else prison::hire(*girl, &active_building());
    init(false);
    SetSelectedItemInList(m_PrisonList_id, row, true);
}

void cScreenPrison::update_details()
{
    m_Sheet->FollowWidget(GetWidget(m_GirlDescription_id));
    const auto& gangs = g_Game->prison().gang_men();
    sGirl* girl = get_selected_girl();

    m_Sheet->SetEmptyText("No prisoner selected");
    if (selection >= GANG_ROWS && selection - GANG_ROWS < (int)gangs.size()) {
        const auto& men = gangs[selection - GANG_ROWS];
        m_Sheet->SetEmptyText(men.Town ? "Brawlers of the town" : men.Rival.empty() ? "Men of your gang " + men.Gang : "Men of " + men.Rival);
        if (men.Town) {
            const int room = prison::recruits(men), joining = room > 0 ? room : men.Men;
            set_action("Recruit " + std::to_string(joining) + (joining == 1 ? " man" : " men") + DOT +
                       gold_text(prison::recruit_cost(men)), "gangs", "Recruit them",
                       "They join your gang with the fewest men.", prison::why_not_recruit(men));
        } else if (!men.Rival.empty()) {
            set_action("Belong to someone", "chain", "Not for sale", "", prison::why_not_bail(men));
        } else set_action("Pay their bail" + std::string(DOT) + gold_text(prison::bail(men)), "unlock", "Pay their bail",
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
        const cRival* rival = prison::rival_of(*girl);
        set_action("Make an offer" + std::string(DOT) + std::to_string(chance.Percent) + "%", "talk", "Make her an offer",
                   "You pay her fine of " + gold_text(fine) + " and she works off " +
                   gold_text((fine * prison::WORK_OFF_PERCENT + 50) / 100) + " in " + active_building().name() +
                   ". If she refuses, you pay nothing." +
                   (rival ? " If she agrees, " + rival->m_Name + " will want revenge." : "") + "\n" + chance.text(),
                   prison::why_not_offer(*girl, active_building()));
    } else if (prison::on_auction(*girl)) {
        set_action("Bid" + std::string(DOT) + gold_text(g_Game->prison().auction().next()), "buy", "Bid for her",
                   auction_text(active_building()), prison::why_not_bid(*girl));
    } else if (prison::for_sale(*girl)) {
        set_action("Buy" + std::string(DOT) + gold_text(prison::price(*girl)), "buy", "Buy her",
                   "She goes to " + active_building().name() + ", or to your dungeon if it is full. She has papers, but a "
                   "slave from the prison sells for three quarters of her price.", prison::why_not_buy(*girl));
    } else {
        set_action("Belongs to someone", "chain", "Not for sale", "", prison::why_not_buy(*girl));
    }

    update_other_actions(girl);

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

prison::sGangMen* cScreenPrison::get_selected_men()
{
    auto& men = g_Game->prison().gang_men();
    const int index = selection - GANG_ROWS;
    return index < 0 || index >= (int)men.size() ? nullptr : &men[index];
}

bool cScreenPrison::own_selected()
{
    if (const sGirl* girl = get_selected_girl()) return g_Game->prison().record(*girl).players();
    const auto* men = get_selected_men();
    return men && men->players();
}

void cScreenPrison::more_button()
{
    m_Sheet->NextPage();
}

void cScreenPrison::act()
{
    if (selection >= GANG_ROWS) {
        const int index = selection - GANG_ROWS;
        const auto& men = g_Game->prison().gang_men();
        if (index < (int)men.size() && men[index].Town) prison::recruit(index);
        else prison::buy_bail(index);
        return;
    }
    sGirl* girl = get_selected_girl();
    if (!girl) return;
    if (g_Game->prison().record(*girl).players()) prison::buy_release(*girl, active_building());
    else if (prison::can_be_offered(*girl)) prison::make_offer(*girl, active_building());
    else if (prison::on_auction(*girl)) prison::bid(*girl, active_building());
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
