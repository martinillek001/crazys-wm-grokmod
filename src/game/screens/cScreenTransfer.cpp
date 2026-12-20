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

#include "cScreenTransfer.h"

#include <algorithm>
#include <set>

#include "buildings/cBuildingManager.h"
#include "buildings/queries.h"

#include "widgets/IListBox.h"

#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"
#include "utils/FileList.h"

#include "IGame.h"
#include "cKitPainter.h"
#include "cRowDrag.h"

cScreenTransfer::cScreenTransfer() : m_Drag(std::make_unique<cRowDrag>()) {}

cScreenTransfer::~cScreenTransfer() = default;

void cScreenTransfer::setup_callbacks() {
    SetButtonCallback(m_ShiftRight_id, [this]() { move_girls(Side::Left); });
    SetButtonCallback(m_ShiftLeft_id, [this]() { move_girls(Side::Right); });

    SetListBoxSelectionCallback(m_BrothelLeft_id, [this](int selected) { select_brothel(Side::Left, selected); });
    SetListBoxSelectionCallback(m_BrothelRight_id, [this](int selected) { select_brothel(Side::Right, selected); });
    SetListBoxSelectionCallback(m_ListLeft_id, [this](int) { update_headings(); });
    SetListBoxSelectionCallback(m_ListRight_id, [this](int) { update_headings(); });
    auto go_to_building = [&](int index){
        auto* tgt = getBuilding(index);
        if (!tgt) return;
        set_active_building(tgt);
        push_window("Girl Management");
    };
    SetListBoxDoubleClickCallback(m_BrothelLeft_id, go_to_building);
    SetListBoxDoubleClickCallback(m_BrothelRight_id, go_to_building);
    SortColumns(m_BrothelLeft_id, {"Name", "Girls", "Free"});
    SortColumns(m_BrothelRight_id, {"Name", "Girls", "Free"});
}

namespace {
    /// The order of the buildings in the lists: the brothels (6 and up), then the others (0 to 5, see getBuilding).
    std::vector<int> building_indices() {
        std::vector<int> indices;
        for (int i = 0; i < g_Game->buildings().num_buildings(BuildingType::BROTHEL); ++i) indices.push_back(i + 6);
        const BuildingType others[] = {BuildingType::STUDIO, BuildingType::ARENA, BuildingType::CASINO,
                                       BuildingType::CLINIC, BuildingType::FARM, BuildingType::HOUSE};
        for (int i = 0; i < 6; ++i) {
            if (g_Game->has_building(others[i])) indices.push_back(i);
        }
        return indices;
    }

    int free_rooms(const cBuilding& building) {
        return std::max(0, building.m_NumRooms - building.num_girls());
    }
}

void cScreenTransfer::fill_buildings(int list_id)
{
    ClearListBox(list_id);
    for (int index : building_indices()) {
        cBuilding* building = getBuilding(index);
        if (!building) continue;
        int free = free_rooms(*building);
        AddToListBox(list_id, index, std::vector<FormattedCellData>{
            mk_text(building->name()), mk_num(building->num_girls()), free > 0 ? mk_num(free) : mk_text("full")});
    }
}

int cScreenTransfer::building_index(const cBuilding* building) const
{
    if (!building) return -1;
    for (int index : building_indices()) {
        if (getBuilding(index) == building) return index;
    }
    return -1;
}

void cScreenTransfer::init(bool back)
{
    Focused();
    m_Drag->Cancel();

    fill_buildings(m_BrothelLeft_id);
    fill_buildings(m_BrothelRight_id);
    ClearListBox(m_ListLeft_id);
    ClearListBox(m_ListRight_id);
    m_LeftGirls.clear();
    m_RightGirls.clear();

    // the building in use on the left, and another one on the right; buildings may have been sold since
    auto indices = building_indices();
    auto exists = [&](int index) { return std::find(indices.begin(), indices.end(), index) != indices.end(); };
    if (!back || !exists(leftBrothel)) {
        leftBrothel = window_manager().GetActiveBuilding() ? building_index(window_manager().GetActiveBuilding()) : -1;
        if (leftBrothel < 0 && !indices.empty()) leftBrothel = indices.front();
    }
    if (!exists(rightBrothel) || rightBrothel == leftBrothel) {
        rightBrothel = -1;
        for (int index : indices) {
            if (index != leftBrothel) { rightBrothel = index; break; }
        }
    }
    int left = leftBrothel;
    int right = rightBrothel;
    leftBrothel = rightBrothel = -1;
    SetSelectedItemInList(m_BrothelLeft_id, left);
    SetSelectedItemInList(m_BrothelRight_id, right);
    update_headings();
}

void cScreenTransfer::select_brothel(Side side, int selected)
{
    int own_list_id = side == Side::Right ? m_ListRight_id : m_ListLeft_id;
    auto& girls = side == Side::Right ? m_RightGirls : m_LeftGirls;

    ClearListBox(own_list_id);
    girls.clear();
    (side == Side::Right ? rightBrothel : leftBrothel) = selected;
    cBuilding* temp = selected != -1 ? getBuilding(selected) : nullptr;
    if (temp)
    {
        int selection = 0;
        int i = 0;
        temp->girls().visit([&](const sGirl& girl) {
            if (selected_girl().get() == &girl) selection = i;
            GetListBox(own_list_id)->AddRow(i, &girl, checkjobcolor(girl));
            girls.push_back(const_cast<sGirl*>(&girl));
            i++;
        });
        if (!girls.empty()) SetSelectedItemInList(own_list_id, std::min(selection, (int)girls.size() - 1));
    }
    update_headings();
}

void cScreenTransfer::update_headings()
{
    for (Side side : {Side::Left, Side::Right}) {
        int header = side == Side::Left ? m_GirlsLeftHeader_id : m_GirlsRightHeader_id;
        cBuilding* building = getBuilding(side == Side::Left ? leftBrothel : rightBrothel);
        if (header < 0) continue;
        if (!building) {
            EditTextItem("Choose a building", header);
            continue;
        }
        int free = free_rooms(*building);
        std::string text = building->name() + " \xC2\xB7 " + std::to_string(building->num_girls()) +
                           (building->num_girls() == 1 ? " girl" : " girls") + " \xC2\xB7 " +
                           (free > 0 ? std::to_string(free) + (free == 1 ? " free room" : " free rooms") : "full");
        EditTextItem(text, header);
    }

    // moving needs two different buildings and girls selected on the side they leave
    const bool two = leftBrothel >= 0 && rightBrothel >= 0 && leftBrothel != rightBrothel &&
                     getBuilding(leftBrothel) && getBuilding(rightBrothel);
    DisableWidget(m_ShiftRight_id, !two || GetListBox(m_ListLeft_id)->NumSelectedElements() == 0);
    DisableWidget(m_ShiftLeft_id, !two || GetListBox(m_ListRight_id)->NumSelectedElements() == 0);
}

cBuilding * cScreenTransfer::getBuilding(int index) const
{
    cBuilding * temp = nullptr;
    if (index > 5) { temp = g_Game->buildings().building_with_type(BuildingType::BROTHEL, index - 6); }
    else if (index == 5) { temp = g_Game->buildings().building_with_type(BuildingType::HOUSE); }
    else if (index == 4) { temp = g_Game->buildings().building_with_type(BuildingType::FARM); }
    else if (index == 3) { temp = g_Game->buildings().building_with_type(BuildingType::CLINIC); }
    else if (index == 2) { temp = g_Game->buildings().building_with_type(BuildingType::CASINO); }
    else if (index == 1) { temp = g_Game->buildings().building_with_type(BuildingType::ARENA); }
    else if (index == 0) { temp = g_Game->buildings().building_with_type(BuildingType::STUDIO); }
    return temp;
}

void cScreenTransfer::move_girls(Side from)
{
    const int from_index = from == Side::Left ? leftBrothel : rightBrothel;
    const int to_index = from == Side::Left ? rightBrothel : leftBrothel;
    cBuilding* source = getBuilding(from_index);
    cBuilding* target = getBuilding(to_index);
    if (!source || !target || source == target) return;

    // the girls by row id: the lists may be sorted, so the order of the rows is not the order in the building
    const auto& girls = from == Side::Left ? m_LeftGirls : m_RightGirls;
    std::vector<sGirl*> chosen;
    ForAllSelectedItems(girl_list_id(from), [&](int id) {
        if (id >= 0 && id < (int)girls.size()) chosen.push_back(girls[id]);
    });
    if (chosen.empty()) return;

    std::set<const sGirl*> moved;
    for (sGirl* girl : chosen) {
        if (target->num_girls() >= target->m_NumRooms) break;
        if (girl->m_Building != source) continue;
        moved.insert(girl);
        target->add_girl(source->remove_girl(girl), false);
    }
    if (moved.size() < chosen.size()) {
        std::string text = target->name() + " is full";
        if (!moved.empty()) {
            text += ": " + std::to_string(moved.size()) + " of " + std::to_string(chosen.size()) + " girls moved";
        }
        push_notice(text, COLOR_WARNING);
    }

    // show the new numbers, and the girls who moved selected where they are now
    fill_buildings(m_BrothelLeft_id);
    fill_buildings(m_BrothelRight_id);
    int left = leftBrothel;
    int right = rightBrothel;
    SetSelectedItemInList(m_BrothelLeft_id, left);
    SetSelectedItemInList(m_BrothelRight_id, right);
    const Side to = from == Side::Left ? Side::Right : Side::Left;
    const auto& now = to == Side::Left ? m_LeftGirls : m_RightGirls;
    bool first = true;
    for (int id = 0; id < (int)now.size(); ++id) {
        if (moved.count(now[id])) {
            SetSelectedItemInList(girl_list_id(to), id, false, first);
            first = false;
        }
    }
    update_headings();
}

// ---------------------------------------------------------------------------------------------------------------------
//  dragging girls, and what the colours mean
// ---------------------------------------------------------------------------------------------------------------------

SDL_Rect cScreenTransfer::drop_area(Side side)
{
    return cRowDrag::Around(GetWidget(building_list_id(side)), GetWidget(girl_list_id(side)));
}

bool cScreenTransfer::dragging() const
{
    return m_Drag->Active();
}

void cScreenTransfer::MouseClick(int x, int y, bool down)
{
    if (down) {
        m_Drag->Cancel();
        m_Drag->Press(GetListBox(m_ListLeft_id), Side::Left, x, y);
        m_Drag->Press(GetListBox(m_ListRight_id), Side::Right, x, y);
        cGameWindow::MouseClick(x, y, down);
        return;
    }
    auto drop = m_Drag->Release();
    const Side from = drop.side == Side::Left ? Side::Left : Side::Right;
    const Side to = from == Side::Left ? Side::Right : Side::Left;
    if (!drop.active || !cRowDrag::Contains(drop_area(to), x, y)) {
        cGameWindow::MouseClick(x, y, down);
        return;
    }
    cRowDrag::SelectDragged(*GetListBox(girl_list_id(from)), drop.row);
    // dropped on a building there: she goes to it
    IListBox* buildings = GetListBox(building_list_id(to));
    if (buildings->IsOver(x, y)) {
        int index = buildings->HoveredRow();
        int own = from == Side::Left ? leftBrothel : rightBrothel;
        int shown = to == Side::Left ? leftBrothel : rightBrothel;
        if (index >= 0 && index != own && index != shown) SetSelectedItemInList(building_list_id(to), index);
    }
    move_girls(from);
}

void cScreenTransfer::UpdateWindow(int x, int y)
{
    cGameWindow::UpdateWindow(x, y);
    m_Drag->Move(x, y);
}

namespace {
    /// Splits a text into lines that fit `width`.
    std::vector<std::string> wrap_words(cKitPainter& kit, const std::string& text, cFont& font, int width) {
        std::vector<std::string> lines;
        std::string line;
        std::size_t pos = 0;
        while (pos < text.size()) {
            std::size_t end = text.find(' ', pos);
            if (end == std::string::npos) end = text.size();
            std::string word = text.substr(pos, end - pos);
            std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && kit.Width(candidate, font) > width) {
                lines.push_back(line);
                line = word;
            } else {
                line = candidate;
            }
            pos = end + 1;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }
}

void cScreenTransfer::draw_legend()
{
    cUIWidget* area = GetWidget(m_Legend_id);
    if (!area) return;
    if (!area->IsHidden()) area->SetHidden(true);
    struct sLine { const char* icon; sColor color; const char* text; };
    const sLine lines[] = {
        {"warning", kit_color::LOSS, "Needed here: she is in charge, has patients or is in treatment"},
        {"bell", kit_color::WARN, "Her job has nothing to do here"},
        {"star", kit_color::INFO, "Can go: others share her job, or her treatment has not begun"},
        {"check", kit_color::GAIN, "Resting"},
    };
    cKitPainter kit;
    // in the colours of the theme's texts, so that it can be read on the light legacy themes too
    const cTheme& theme = window_manager().GetTheme();
    const sColor text_color = theme.get_color("TextColor", kit_color::TEXT_200);
    const sColor title_color = theme.get_color("TextMutedColor", text_color);
    cFont& title = kit.Font(EFontWeight::SEMIBOLD, 13);
    cFont& font = kit.Font(EFontWeight::REGULAR, 14);
    int x = area->GetXPos();
    int y = area->GetYPos();
    const int bottom = y + area->GetHeight();
    kit.DrawText("ROW COLOURS", title, title_color, x, y);
    y += kit_px(26);
    const int icon = kit_px(14);
    const int text_x = x + icon + kit_px(10);
    const int width = area->GetWidth() - (text_x - x);
    const int line_h = kit_px(20);
    for (const auto& line : lines) {
        auto wrapped = wrap_words(kit, line.text, font, width);
        if (y + line_h > bottom) break;
        kit.Icon(line.icon, x, y + (line_h - icon) / 2, icon, line.color);
        for (const auto& part : wrapped) {
            if (y + line_h > bottom) break;
            kit.DrawText(part, font, text_color, text_x, y);
            y += line_h;
        }
        y += kit_px(8);
    }
}

void cScreenTransfer::Draw(const CGraphics& gfx)
{
    cGameWindow::Draw(gfx);
    draw_legend();
    if (!m_Drag->Active()) return;

    const Side from = m_Drag->Side() == Side::Left ? Side::Left : Side::Right;
    const Side to = from == Side::Left ? Side::Right : Side::Left;
    const auto& girls = from == Side::Left ? m_LeftGirls : m_RightGirls;
    const int count = cRowDrag::Moving(*GetListBox(girl_list_id(from)), m_Drag->Row());
    std::string what;
    if (count > 1) what = std::to_string(count) + " girls";
    else if (m_Drag->Row() >= 0 && m_Drag->Row() < (int)girls.size()) what = girls[m_Drag->Row()]->FullName();

    const SDL_Rect area = drop_area(to);
    const bool over = cRowDrag::Contains(area, m_Drag->X(), m_Drag->Y());
    std::string hint = "Drop on the other side to move";
    if (over) {
        // the building under the mouse, or the one shown on that side
        int index = to == Side::Left ? leftBrothel : rightBrothel;
        IListBox* buildings = GetListBox(building_list_id(to));
        if (buildings->IsOver(m_Drag->X(), m_Drag->Y()) && buildings->HoveredRow() >= 0) index = buildings->HoveredRow();
        cBuilding* target = getBuilding(index);
        cBuilding* source = getBuilding(from == Side::Left ? leftBrothel : rightBrothel);
        if (!target) {
            hint = "Choose a building there first";
        } else if (target == source) {
            hint = count > 1 ? "They are already there" : "She is already there";
        } else if (free_rooms(*target) == 0) {
            hint = target->name() + " is full";
        } else {
            hint = "Release to move " + std::string(count > 1 ? "them" : "her") + " to " + target->name();
        }
    }
    m_Drag->Draw(area, over, what, hint);
}

int cScreenTransfer::checkjobcolor(const sGirl& temp)
{
    if (temp.m_DayJob == JOB_CASINOMANAGER || temp.m_NightJob == JOB_CASINOMANAGER || temp.m_DayJob == JOB_CHAIRMAN || temp.m_NightJob == JOB_CHAIRMAN
        || temp.m_DayJob == JOB_DOCTORE || temp.m_NightJob == JOB_DOCTORE || temp.m_DayJob == JOB_FARMMANGER || temp.m_NightJob == JOB_FARMMANGER
        || temp.m_DayJob == JOB_HEADGIRL || temp.m_NightJob == JOB_HEADGIRL || temp.m_DayJob == JOB_MATRON || temp.m_NightJob == JOB_MATRON
        || temp.m_NightJob == JOB_DIRECTOR)
        return COLOR_WARNING;
    else if ((temp.m_DayJob == JOB_RESTING && temp.m_NightJob == JOB_RESTING))
        return COLOR_POSITIVE;
    else if (temp.m_DayJob == JOB_COUNSELOR || temp.m_NightJob == JOB_COUNSELOR)
    {
        if (temp.m_Building->num_girls_on_job(JOB_REHAB, SHIFT_NIGHT) < 1) return COLOR_ATTENTION;
        else return COLOR_WARNING;
    }
    else if (temp.m_DayJob == JOB_DOCTOR || temp.m_NightJob == JOB_DOCTOR)
    {
        if (GetNumberPatients(*temp.m_Building, false)  < 1 && GetNumberPatients(*temp.m_Building, false) < 1)        return COLOR_ATTENTION;
        else return COLOR_WARNING;
    }
    else if (temp.get_active_treatment() != JOBS::JOB_UNSET)
    {
        if (temp.get_treatment_progress() == 0) return COLOR_EMPHASIS;
        else return COLOR_WARNING;
    }
    else if (temp.m_DayJob == JOB_GETHEALING || temp.m_NightJob == JOB_GETHEALING)
    {
        if (temp.health() > 70 && temp.tiredness() < 30) return COLOR_EMPHASIS;
        else return COLOR_WARNING;
    }
    else if (temp.m_NightJob == JOB_CAMERAMAGE)
    {
        if (temp.m_Building->num_girls_on_job(JOB_CAMERAMAGE, SHIFT_NIGHT) > 1) return COLOR_EMPHASIS;
        else return COLOR_WARNING;
    }
    else if (temp.m_NightJob == JOB_CRYSTALPURIFIER)
    {
        if (temp.m_Building->num_girls_on_job(JOB_CRYSTALPURIFIER, SHIFT_NIGHT) > 1) return COLOR_EMPHASIS;
        else return COLOR_WARNING;
    }
    return COLOR_NEUTRAL;
}

std::shared_ptr<cInterfaceWindow> screens::cTransferGirlsBase::create() {
    return std::make_shared<cScreenTransfer>();
}