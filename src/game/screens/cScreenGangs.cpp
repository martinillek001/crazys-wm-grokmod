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

#include "cScreenGangs.h"
#include <algorithm>
#include <cctype>
#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"
#include "widgets/IListBox.h"
#include "cGold.h"
#include "cTariff.h"
#include "InterfaceProcesses.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "IGame.h"
#include "CLog.h"
#include "cKitPainter.h"
#include "cMissionPicker.h"
#include "TournamentWeek.h"
#include <vector>

static std::stringstream ss;

namespace {
    const char* const MISSION_COLUMN = "Mission";
    const char* const DOT = "  \u00B7  ";
}

cScreenGangs::cScreenGangs() : m_Picker(std::make_unique<cMissionPicker>()) {}
cScreenGangs::~cScreenGangs() = default;

void cScreenGangs::setup_callbacks()
{
    //Set the default sort order for columns, so listboxes know the order in which data will be sent
    std::vector<std::string> RecruitColumns{ "GangName", "Number", "Weapons", "Combat", "Magic", "Intelligence", "Agility", "Constitution", "Charisma", "Strength", "Service" };
    SortColumns(m_RecruitList_id, RecruitColumns);

    std::vector<std::string> GangColumns{ "GangName", "Number", "Mission", "Weapons", "Combat", "Magic", "Intelligence", "Agility", "Constitution", "Charisma", "Strength", "Service" };
    SortColumns(m_GangList_id, GangColumns);

    // the mission of a gang is picked in its row; the old mission list stays hidden for the W and S keys
    HideWidget(m_MissionList_id, true);
    HideWidget(m_FireArrow_id, true);
    HideWidget(m_HireArrow_id, true);
    HideWidget(m_Gold_id, true);
    HideWidget(m_LootBar_id, true);
    if (IListBox* table = GetListBox(m_GangList_id)) {
        table->SetActiveColumn(MISSION_COLUMN);
        table->SetCellClickCallback([this](int row, const std::string& column) {
            if (column == MISSION_COLUMN) open_mission_picker(row);
        });
    }

    // set button callbacks
    SetButtonCallback(m_GangFireBtn_id, [this](){
        int selection = GetLastSelectedItemFromList(m_GangList_id);
        if (selection != -1)
        {
            g_Game->gang_manager().FireGang(selection);
            init(false);
        };
    });

    SetButtonCallback(m_GangHireBtn_id, [this]() {
        hire_recruitable();
    });

    SetButtonCallback(m_HeistBtn_id, [this]() { plan_heist(); });

    SetButtonCallback(m_WeaponUpBtn_id, [this]() {
        ForAllSelectedItems(m_GangList_id, [&](int selection) {
            sGang* gang = g_Game->gang_manager().GetGang(selection);
            if(gang) g_Game->gang_manager().UpgradeWeapons(*gang);
        });
        init(false);
    });

    SetButtonCallback(m_BuyNetsBtn_id,    [this]() { buy_nets(1);});
    SetButtonCallback(m_BuyNetsBtn10_id,  [this]() { buy_nets(10);});
    SetButtonCallback(m_BuyNetsBtn20_id,  [this]() { buy_nets(20);});
    SetButtonCallback(m_BuyHealPotBtn_id,   [this]() { buy_potions(1);});
    SetButtonCallback(m_BuyHealPotBtn10_id, [this]() { buy_potions(10);});
    SetButtonCallback(m_BuyHealPotBtn20_id, [this]() { buy_potions(20);});

    SetListBoxSelectionCallback(m_MissionList_id, [this](int sel) { on_select_mission(sel); });
    SetListBoxHotKeys(m_MissionList_id, SDLK_w, SDLK_s);
    SetListBoxSelectionCallback(m_GangList_id, [this](int sel) { on_select_gang(sel); });
    SetListBoxHotKeys(m_GangList_id, SDLK_a, SDLK_d);
    SetListBoxSelectionCallback(m_RecruitList_id, [this](int sel) {
        update_recruit_btn();
    });
    SetListBoxDoubleClickCallback(m_RecruitList_id, [this](int sel) {hire_recruitable(); });
    SetListBoxHotKeys(m_RecruitList_id, SDLK_q, SDLK_e);

    AddKeyCallback(SDLK_SPACE, [this](){ hire_recruitable(); });
    // Enter: the mission list of the selected gang
    AddKeyCallback(SDLK_RETURN, [this]() {
        int selection = GetLastSelectedItemFromList(m_GangList_id);
        if (selection >= 0) open_mission_picker(selection);
    });

    SetCheckBoxCallback(m_AutoBuyNetsToggle_id, [this](bool on) {
        int nets = g_Game->gang_manager().GetNets();
        g_Game->gang_manager().KeepNetStocked(on ? nets : 0);
    });

    SetCheckBoxCallback(m_AutoBuyHealToggle_id, [this](bool on) {
        int potions = g_Game->gang_manager().GetHealingPotions();
        g_Game->gang_manager().KeepHealStocked(on ? potions : 0);
    });

    SetSliderCallback(m_GirlsPercSlider_id, [this](int value) {
        int s1 = value;
        int s2 = SliderValue(m_ItemsPercSlider_id);
        if (s2 < s1)
        {
            s2 = s1;
            SliderRange(m_ItemsPercSlider_id, 0, 100, s2, 1);
        }
        update_sliders();
    });

    SetSliderCallback(m_ItemsPercSlider_id, [this](int value) {
        int s1 = value;
        int s2 = SliderValue(m_GirlsPercSlider_id);
        if (s1 < s2)
        {
            s2 = s1;
            SliderRange(m_GirlsPercSlider_id, 0, 100, s2, 1);
        }
        update_sliders();
    });
}

std::vector<int> cScreenGangs::selected_gangs()
{
    std::vector<int> rows;
    ForAllSelectedItems(m_GangList_id, [&](int sel) { if (sel >= 0) rows.push_back(sel); });
    return rows;
}

void cScreenGangs::init(bool back)
{
    Focused();
    m_Picker->Close();

    auto& gangs = g_Game->gang_manager();
    std::vector<int> selected = selected_gangs();
    int last = GetLastSelectedItemFromList(m_GangList_id);

    // hidden: it keeps the W and S keys of the old mission list working
    ClearListBox(m_MissionList_id);
    for (int mission = 0; mission < GANG_MISSION_CHOICES; ++mission) {
        AddToListBox(m_MissionList_id, mission, gang_mission_choice_name(mission));
    }

    SliderRange(m_GirlsPercSlider_id, 0, 100, gangs.Gang_Gets_Girls(), 1);
    SliderRange(m_ItemsPercSlider_id, 0, 100, gangs.Gang_Gets_Girls() + gangs.Gang_Gets_Items(), 1);
    show_loot_shares();     // only shows them: the shares change when the player moves a handle

    SetCheckBox(m_AutoBuyNetsToggle_id, (gangs.GetNetRestock() > 0));
    SetCheckBox(m_AutoBuyHealToggle_id, (gangs.GetHealingRestock() > 0));

    int nets = gangs.GetNets();
    ss.str(""); ss << "Nets: " << nets << " of 60" << DOT << g_Game->tariff().nets_price(1) << " gold each";
    EditTextItem(ss.str(), m_NetDescription_id);
    DisableWidget(m_BuyNetsBtn_id, nets >= 60);
    DisableWidget(m_BuyNetsBtn10_id, nets >= 60);
    DisableWidget(m_BuyNetsBtn20_id, nets >= 60);
    DisableWidget(m_AutoBuyNetsToggle_id, nets < 1);

    int potions = gangs.GetHealingPotions();
    ss.str(""); ss << "Healing potions: " << potions << " of 200" << DOT << g_Game->tariff().healing_price(1) << " gold each";
    EditTextItem(ss.str(), m_HealPotDescription_id);
    DisableWidget(m_BuyHealPotBtn_id, potions >= 200);
    DisableWidget(m_BuyHealPotBtn10_id, potions >= 200);
    DisableWidget(m_BuyHealPotBtn20_id, potions >= 200);
    DisableWidget(m_AutoBuyHealToggle_id, potions < 1);

    update_cost_and_gold();
    EditTextItem(gangs.heist().status(), m_HeistStatus_id);

    ClearListBox(m_GangList_id);
    int num = 0;

    // loop through the gangs, populating the list box
    g_LogFile.log(ELogLevel::DEBUG, "Setting gang mission descriptions\n");
    for(auto& gang : gangs.GetPlayerGangs())
    {
        std::vector<FormattedCellData> Data(12);

        Data[0]  = mk_text(gang->name());
        Data[1]  = mk_num(gang->m_Num);
        Data[2]  = mk_text(gang->m_MissionID == MISS_CAPTURE_RIVAL_GIRL && !gang->m_TargetName.empty()
                           ? "Taking " + gang->m_TargetName : gang_mission_choice_name(gang->m_MissionID));
        Data[3]  = mk_num(gang->weapon_level());
        Data[4]  = mk_percent(gang->m_Skills[SKILL_COMBAT]);
        Data[5]  = mk_percent(gang->m_Skills[SKILL_MAGIC]);
        Data[6]  = mk_percent(gang->m_Stats[STAT_INTELLIGENCE]);
        Data[7]  = mk_percent(gang->m_Stats[STAT_AGILITY]);
        Data[8]  = mk_percent(gang->m_Stats[STAT_CONSTITUTION]);
        Data[9]  = mk_percent(gang->m_Stats[STAT_CHARISMA]);
        Data[10] = mk_percent(gang->m_Stats[STAT_STRENGTH]);
        Data[11] = mk_percent(gang->m_Skills[SKILL_SERVICE]);

        // gangs that are low on numbers stand out
        int color = (gang->m_Num < 6 ? COLOR_WARNING : COLOR_NEUTRAL);
        if (gang->m_Num < 6 && (gang->m_MissionID == MISS_SERVICE || gang->m_MissionID == MISS_TRAINING)) color = COLOR_ATTENTION;
        AddToListBox(m_GangList_id, num++, std::move(Data), color);
    }

    ClearListBox(m_RecruitList_id);
    num = 0;

    g_LogFile.log(ELogLevel::DEBUG, "Setting recruitable gang info\n");
    for (auto& current : gangs.GetHireableGangs())
    {
        std::vector<FormattedCellData> Data(11);
        Data[0] = mk_text(current->name());
        Data[1] = mk_num(current->m_Num);
        Data[2] = mk_num(current->weapon_level());
        Data[3] = mk_percent(current->combat());
        Data[4] = mk_percent(current->magic());
        Data[5] = mk_percent(current->intelligence());
        Data[6] = mk_percent(current->agility());
        Data[7] = mk_percent(current->constitution());
        Data[8] = mk_percent(current->charisma());
        Data[9] = mk_percent(current->strength());
        Data[10] = mk_percent(current->service());

        int color = current->m_Num < 6 ? COLOR_WARNING : COLOR_NEUTRAL;
        AddToListBox(m_RecruitList_id, num++, std::move(Data), color);
    }

    // select the same gangs again; the last one selected gets the event, which fills in its mission
    const int count = GetListBoxSize(m_GangList_id);
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](int row) { return row >= count; }), selected.end());
    if (last >= count) last = count - 1;
    if (selected.empty() && last >= 0) selected.push_back(last);
    if (selected.empty() && count > 0) selected.push_back(0);
    if (!selected.empty() && std::find(selected.begin(), selected.end(), last) == selected.end()) last = selected.back();
    bool first = true;
    for (int row : selected) {
        if (row == last) continue;
        SetSelectedItemInList(m_GangList_id, row, false, first);
        first = false;
    }
    if (last >= 0) SetSelectedItemInList(m_GangList_id, last, true, first);
    if (count == 0) {
        EditTextItem("No gangs", m_TxtMissions_id);
        EditTextItem("Hire a gang from the list below. Gangs guard your buildings, take over businesses (you need "
                     "them to buy new buildings), steal, kidnap girls and explore the catacombs.", m_MissionDescription_id);
        update_wpn_info();
    }

    ss.str(""); ss << "Your gangs" << DOT << gangs.GetNumGangs() << " of " << gangs.GetMaxNumGangs();
    EditTextItem(ss.str(), m_TxtControlledGangs_id);

    if (m_HireHint_id >= 0) {
        int room = gangs.GetMaxNumGangs() - gangs.GetNumGangs();
        ss.str("");
        if (gangs.GetNumHireableGangs() <= 0) ss << "No gangs for hire this week.";
        else if (room <= 0) ss << "You have as many gangs as you can keep. Each brothel you own adds room for one more.";
        else ss << "Room for " << room << " more" << DOT << "hiring is free" << DOT << "Space or a double-click hires the selected gang";
        EditTextItem(ss.str(), m_HireHint_id);
    }

    update_recruit_btn();
    DisableWidget(m_GangFireBtn_id, (gangs.GetNumGangs() <= 0) || (GetLastSelectedItemFromList(m_GangList_id) == -1));
}

void cScreenGangs::update_sliders()
{
    int s1 = SliderValue(m_GirlsPercSlider_id);
    int s2 = SliderValue(m_ItemsPercSlider_id);
    g_Game->gang_manager().SetLootShares(s1, s2 - s1);
    show_loot_shares();
}

void cScreenGangs::show_loot_shares()
{
    auto& gangs = g_Game->gang_manager();
    ss.str(""); ss << "Girls " << gangs.Gang_Gets_Girls() << "%";
    EditTextItem(ss.str(), m_GangGetsGirls_id);
    ss.str(""); ss << "Items " << gangs.Gang_Gets_Items() << "%";
    EditTextItem(ss.str(), m_GangGetsItems_id);
    ss.str(""); ss << "Beasts " << gangs.Gang_Gets_Beast() << "%";
    EditTextItem(ss.str(), m_GangGetsBeast_id);
}

void cScreenGangs::on_select_gang(int selection)
{
    if (selection != -1)
    {
        sGang* gang = g_Game->gang_manager().GetGang(selection);
        if (gang) {
            SetSelectedItemInList(m_MissionList_id, gang->m_MissionID, false);
            set_mission_desc(gang->m_MissionID);        // set the long description for the mission
        }
    }

    update_wpn_info();
    DisableWidget(m_GangFireBtn_id, GetLastSelectedItemFromList(m_GangList_id) == -1);
}

void cScreenGangs::on_select_mission(int mission_id)
{
    // -1 most likely means that nothing is selected in the missions list
    if (mission_id == -1) return;
    set_mission(selected_gangs(), mission_id);
}

void cScreenGangs::set_mission(const std::vector<int>& rows, int mission)
{
    for (int row : rows) {
        sGang* gang = g_Game->gang_manager().GetGang(row);
        if (gang == nullptr)
        {
            g_LogFile.log(ELogLevel::ERROR, "No gang for index ", row);
            continue;
        }
        g_Game->gang_manager().SetMission(*gang, mission);
    }
    init(false);
}

void cScreenGangs::plan_heist()
{
    auto& gangs = g_Game->gang_manager();
    const auto crew = gangs.gangs_on_mission(MISS_HEIST);
    std::vector<std::string> options;
    // the two other orders than the one they have
    std::vector<heist::EWhen> orders;
    for (const auto when : {heist::EWhen::READY, heist::EWhen::TOURNAMENT, heist::EWhen::HOLD}) {
        if (when != gangs.heist().when()) orders.push_back(when);
    }
    for (const auto when : orders) {
        options.emplace_back(when == heist::EWhen::READY ? "Strike as soon as the target is scouted"
                           : when == heist::EWhen::HOLD  ? std::string("Hold the strike until I say so")
                           : "Strike during the big tournament, when the guard watches the arena (" +
                             tournament::when_text(gangs.heist().weeks_to_tournament()) + ")");
    }
    const bool tournament = gangs.heist().when() == heist::EWhen::TOURNAMENT;
    for (int i = 0; i < heist::NUM_TARGETS; ++i) {
        std::string text = heist::target_line(i, tournament);
        if (!crew.empty()) text += " (" + heist::odds_text(crew, i, tournament) + ")";
        options.push_back(std::move(text));
    }
    options.emplace_back("Change nothing");
    std::string question = gangs.heist().status() + "\n" +
            (crew.empty() ? std::string("No gang is on the heist yet: send some with the mission Planned heist.")
                          : std::to_string(crew.size()) + (crew.size() == 1 ? " gang is" : " gangs are") + " on it.") +
            " A new target must be scouted from the start.\nDuring the tournament there is a gang of guards less, but at least one.";
    if (const std::string newcomer = heist::newcomer_text(); !newcomer.empty()) question += "\n" + newcomer + ".";
    input_choice(std::move(question), std::move(options), [this, orders](int choice) {
        auto& plan = g_Game->gang_manager().heist();
        const int first = static_cast<int>(orders.size());
        if (choice >= 0 && choice < first) plan.when(orders[choice]);
        else if (choice >= first && choice < first + heist::NUM_TARGETS) plan.target(choice - first);
        init(false);
    });
}

void cScreenGangs::open_mission_picker(int row)
{
    std::vector<int> rows = selected_gangs();
    // a click on a gang that is not selected works on that gang only
    if (std::find(rows.begin(), rows.end(), row) == rows.end()) rows = {row};
    std::vector<const sGang*> chosen;
    for (int r : rows) {
        if (const sGang* gang = g_Game->gang_manager().GetGang(r)) chosen.push_back(gang);
    }
    if (chosen.empty()) return;

    IListBox* table = GetListBox(m_GangList_id);
    SDL_Rect anchor = table->GetCellRect(row, MISSION_COLUMN);
    if (anchor.w == 0) anchor = SDL_Rect{table->GetXPos(), table->GetYPos(), table->GetWidth(), 0};
    m_Picker->Open(std::move(chosen), anchor, [this, rows](int mission) { set_mission(rows, mission); });
}

void cScreenGangs::update_cost_and_gold()
{
    ss.str(""); ss << "Missions cost " << g_Game->gang_manager().WeeklyMissionCost() << " gold a week" << DOT
                   << "you control " << g_Game->gang_manager().GetNumBusinessExtorted() << " businesses";
    EditTextItem(ss.str(), m_TotalCost_id);
}

int cScreenGangs::set_mission_desc(int mid)
{
    int price = g_Game->tariff().goon_mission_cost(mid);
    EditTextItem(gang_mission_choice_name(mid), m_TxtMissions_id);
    ss.str("");
    ss << price << " gold a week for each gang.\n\n" << gang_mission_description(mid);
    std::string notes = gang_mission_notes(mid);
    if (!notes.empty()) ss << "\n\n" << notes;
    ss << "\n\nTo change it, click the mission in the table, or press Enter, W or S.";
    EditTextItem(ss.str(), m_MissionDescription_id);
    return price;
}

void cScreenGangs::hire_recruitable()
{
    std::vector<int> selected;
    ForAllSelectedItems(m_RecruitList_id, [&](int sel_recruit) {
        if (sel_recruit != -1) selected.push_back(sel_recruit);
    });
    g_Game->gang_manager().HireGangs(std::move(selected));

    init(false);
}

void cScreenGangs::buy_potions(int buypots)
{
    g_Game->gang_manager().BuyHealingPotions(buypots, IsCheckboxOn(m_AutoBuyHealToggle_id));
    init(false);
}

void cScreenGangs::buy_nets(int buynets)
{
    g_Game->gang_manager().BuyNets(buynets, IsCheckboxOn(m_AutoBuyNetsToggle_id));
    init(false);
}

void cScreenGangs::update_wpn_info() {
    int count = 0;
    int level = 0;
    int wpn_cost = 0;
    ForAllSelectedItems(m_GangList_id, [&](int selection) {
        sGang* gang = g_Game->gang_manager().GetGang(selection);
        if(gang) {
            ++count;
            level = gang->weapon_level();
            wpn_cost += cGangManager::WeaponUpgradeCost(*gang);
        }
    });

    ss.str("");
    if (count == 0) {
        ss << "Select a gang to upgrade its weapons.";
    } else if (count == 1) {
        ss << "Weapons level " << level << " of " << sGang::MAX_WEAPON_LEVEL;
        if (wpn_cost > 0) ss << DOT << "the next level costs " << wpn_cost << " gold";
        else ss << DOT << "the best there are";
    } else {
        ss << count << " gangs selected";
        if (wpn_cost > 0) ss << DOT << "better weapons for all of them cost " << wpn_cost << " gold";
        else ss << DOT << "they have the best weapons there are";
    }
    DisableWidget(m_WeaponUpBtn_id, wpn_cost == 0);
    EditTextItem(ss.str(), m_WeaponDescription_id);
}

void cScreenGangs::update_recruit_btn() {
    int sel_recruit = GetLastSelectedItemFromList(m_RecruitList_id);
    DisableWidget(m_GangHireBtn_id, (g_Game->gang_manager().GetNumHireableGangs() <= 0) ||
                               (g_Game->gang_manager().GetNumGangs() >= g_Game->gang_manager().GetMaxNumGangs()) ||
                               (sel_recruit == -1));
}

// ---------------------------------------------------------------------------------------------------------------------
//  drawing and input: the mission list and the catacomb loot bar
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGangs::draw_loot_bar()
{
    if (m_LootBar_id < 0) return;
    const cUIWidget* bar = GetWidget(m_LootBar_id);
    if (!bar) return;
    CGraphics& gfx = window_manager().GetGraphics();
    const SDL_Rect r{bar->GetXPos(), bar->GetYPos(), bar->GetWidth(), bar->GetHeight()};
    if (r.w <= 0 || r.h <= 0) return;
    auto& gangs = g_Game->gang_manager();
    gfx.FillRect(r, kit_color::TRACK);
    const int girls = r.w * gangs.Gang_Gets_Girls() / 100;
    const int items = r.w * (gangs.Gang_Gets_Girls() + gangs.Gang_Gets_Items()) / 100 - girls;
    gfx.FillRect(SDL_Rect{r.x, r.y, girls, r.h}, kit_color::BRASS);
    gfx.FillRect(SDL_Rect{r.x + girls, r.y, items, r.h}, kit_color::INFO);
    gfx.FillRect(SDL_Rect{r.x + girls + items, r.y, r.w - girls - items, r.h}, kit_color::GAIN);
    // thin gaps between the parts
    const int gap = std::max(1, kit_px(2));
    if (girls > 0 && girls < r.w) gfx.FillRect(SDL_Rect{r.x + girls - gap / 2, r.y, gap, r.h}, kit_color::BG_900);
    if (girls + items > 0 && girls + items < r.w) {
        gfx.FillRect(SDL_Rect{r.x + girls + items - gap / 2, r.y, gap, r.h}, kit_color::BG_900);
    }
}

void cScreenGangs::Draw(const CGraphics& gfx)
{
    cGangsScreenBase::Draw(gfx);
    draw_loot_bar();
    m_Picker->Draw();
}

void cScreenGangs::MouseClick(int x, int y, bool down)
{
    if (m_Picker->IsOpen() && m_Picker->HandleClick(x, y, down)) return;
    cGangsScreenBase::MouseClick(x, y, down);
}

void cScreenGangs::MouseWheel(int x, int y, bool down)
{
    // the list stays where it is while the mission list is open over it
    if (m_Picker->IsOpen()) return;
    cGangsScreenBase::MouseWheel(x, y, down);
}

void cScreenGangs::UpdateWindow(int x, int y)
{
    if (m_Picker->IsOpen()) {
        m_Picker->HandleMouseMove(x, y);
        return;
    }
    cGangsScreenBase::UpdateWindow(x, y);
}

void cScreenGangs::OnKeyPress(SDL_Keysym keysym)
{
    // the open mission list takes all keys
    if (m_Picker->IsOpen()) {
        m_Picker->HandleKey(keysym);
        MarkKeyHandled();
        return;
    }
    cGangsScreenBase::OnKeyPress(keysym);
}

std::shared_ptr<cInterfaceWindow> screens::cGangsScreenBase::create() {
    return std::make_shared<cScreenGangs>();
}

