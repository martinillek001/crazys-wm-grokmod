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
#include <algorithm>
#include <cctype>
#include <map>

#include <SDL3/SDL_timer.h>              // needed to detect double clicks
#include "utils/DirPath.h"
#include "widgets/cListBox.h"
#include "interface/CGraphics.h"
#include "interface/sColor.h"
#include "cScrollBar.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cTheme.h"
#include "theme_ids.h"
#include "interface/cNineSlice.h"
#include "interface/constants.h"
using namespace widgets_theme;

namespace {
    sColor HeaderBorderHColor = {15, 49, 69};
    sColor HeaderBorderColor = {120, 155, 176};
    sColor HeaderTextColor = {255, 255, 255};
    sColor ElementBorderColor = {79, 79, 111};
    sColor ElementBorderHColor = {159, 175, 255};
    sColor BorderColor = {0, 0, 0};
    sColor BackgroundColor = {217, 214, 139};
    sColor TextColor = {0, 0, 0};

    constexpr const int NUM_STYLES = 6;
    constexpr const char* ElementBackgrounds[NUM_STYLES] = {ListBoxElementBackground1, ListBoxElementBackground2, ListBoxElementBackground3,
                                                  ListBoxElementBackground4, ListBoxElementBackground5, ListBoxElementBackground6};
    constexpr sColor ElementBackgroundColors[NUM_STYLES] = {{114, 139, 217}, {200, 30, 30}, {80, 80, 250},
                                                  {30, 190, 30}, {190, 190, 00}, {100, 120, 220}};

    constexpr const char* ElementSelected[NUM_STYLES] = {ListBoxSelectedElement1, ListBoxSelectedElement2, ListBoxSelectedElement3,
                                               ListBoxSelectedElement4, ListBoxSelectedElement5, ListBoxSelectedElement6};
    constexpr sColor ElementSelectedColors[NUM_STYLES] = {{187,   90, 224}, {255, 167, 180}, {187, 190, 224},
                                                {0, 250, 0}, {250, 250, 250}, {187, 120, 224}};
}

cListBox::cListBox(cInterfaceWindow* parent, int ID, int x, int y, int width, int height, int BorderSize, bool MultiSelect,
        bool Events, bool ShowHeaders, bool HeaderDiv, bool HeaderSort, int fontsize, int rowheight):
    IListBox(ID, x, y, width, height, parent),
    m_ShowHeaders(ShowHeaders), m_HeaderDividers(HeaderDiv), m_HeaderClicksSort(HeaderSort), m_BorderSize(BorderSize),
    m_FontSize( fontsize == 0 ? 10 : fontsize ),
    m_Font(GetGraphics().LoadFont(GetTheme().normal_font(), m_FontSize)),
    m_EnableEvents(Events)
{
    m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));

    m_LastSelected = m_Items.end();

    DefineColumns(std::vector<std::string>(1), std::vector<std::string>(1),
                  std::vector<int>(1), std::vector<bool>(1));
    SDL_Rect dest_rect;

    m_RowHeight = (rowheight == 0 ? LISTBOX_ITEMHEIGHT : rowheight);

    m_Border = GetGraphics().CreateSurface(width, height, GetTheme().get_color(ListBoxBorderColor, BorderColor));
    m_Background = GetGraphics().CreateSurface(width - (BorderSize * 2) - 16, height - (BorderSize * 2),
                                               GetTheme().get_color(ListBoxBackgroundColor, BackgroundColor));

    m_NumDrawnElements = height / m_RowHeight;
    if (m_ShowHeaders) // Account for headers if shown
        m_NumDrawnElements--;
    m_eWidth = (width - (BorderSize * 2));
    m_eHeight = m_RowHeight;

    for(int i = 0; i < NUM_STYLES; ++i) {
        m_ElementBackgrounds.push_back(
                GetGraphics().CreateSurface(m_eWidth - 2 - 16, m_eHeight - 2,
                                            GetTheme().get_color(ElementBackgrounds[i], ElementBackgroundColors[i])));
        m_SelectedElementBackgrounds.push_back(
                GetGraphics().CreateSurface(m_eWidth - 2 - 16, m_eHeight - 2,
                                            GetTheme().get_color(ElementSelected[i], ElementSelectedColors[i])));
    }

    m_ElementBorder = GetGraphics().CreateSurface(m_eWidth - 16, m_eHeight, GetTheme().get_color(ListBoxElementBorderColor, ElementBorderColor));

    // "beveled" looking border for bottom & right sides of list element
    dest_rect.x = m_BorderSize;
    dest_rect.y = m_BorderSize;
    dest_rect.h = m_eHeight - m_BorderSize;
    dest_rect.w = m_eWidth - m_BorderSize - 16;
    m_ElementBorder = m_ElementBorder.FillRect(dest_rect, GetTheme().get_color(ListBoxElementBorderHColor, ElementBorderHColor));

    if (ShowHeaders)
    {
        // background for optional column header box
        int scroll_space = HeaderSort ? 0 : 16;
        dest_rect.w = m_eWidth - m_BorderSize - scroll_space;
        m_HeaderBackground = GetGraphics().CreateSurface(
                m_eWidth - scroll_space, m_eHeight,GetTheme().get_color(ListBoxHeaderBorderColor, HeaderBorderColor));
        m_HeaderBackground = m_HeaderBackground.FillRect(
                dest_rect,GetTheme().get_color(ListBoxHeaderBorderHColor, HeaderBorderHColor));

        dest_rect.h = m_eHeight - (m_BorderSize * 2);
        dest_rect.w = m_eWidth - (m_BorderSize * 2) - scroll_space;
        m_HeaderBackground = m_HeaderBackground.FillRect(
                dest_rect,GetTheme().get_color(ListBoxHeaderBackgroundColor, {25, 100, 144}));

        m_HeaderUnSort = LoadUIImage("Widgets", "ListboxSortNone.png", -1, -1);

        // draw the "un-sort" clickable header

        if (HeaderSort)
        {
            SDL_Rect area{m_eWidth - 17, 0, 2, m_eHeight};
            m_HeaderBackground = m_HeaderBackground.FillRect(area, GetTheme().get_color(ListBoxHeaderBorderHColor, HeaderBorderHColor));
            area.x++;
            area.w = 1;
            area.h--;
            m_HeaderBackground = m_HeaderBackground.FillRect(area, GetTheme().get_color(ListBoxHeaderBorderColor, HeaderBorderColor));
            area.h++;

            dest_rect.x = m_eWidth - 15;
            dest_rect.y = m_BorderSize;
            dest_rect.h = m_eHeight - 2;
            dest_rect.w = 14;
            m_HeaderBackground = m_HeaderBackground.BlitOther(m_HeaderUnSort, nullptr, &dest_rect);
        }

    }

    m_MultiSelect = MultiSelect;
    m_Gutter = GetTheme().ui_px(18);

    m_Divider.h = m_eHeight - (m_BorderSize * 2) - 3;
    m_Divider.y = m_BorderSize + 1;

    // if showing headers and allowing header clicks to sort list, offset scrollbar and scroll up button
    int header_offset = (ShowHeaders && HeaderSort) ? 21 : 0;

    auto bar = parent->AddScrollBar( x + width - 16 - parent->GetXPos(), y + header_offset + 1 - parent->GetYPos(),
                                     16, height - header_offset - 2, m_NumDrawnElements);
    bar->ParentPosition = &m_ScrollChange;
    m_ScrollBar = bar;
}

cListBox::~cListBox() = default;

void cListBox::Clear()
{
    m_Items.clear();
    m_LastSelected = m_Items.end();
    m_Position = 0;
    m_NumElements = 0;

    // update "item total" reference for scroll bar
    m_ScrollBar->m_ItemsTotal = 0;
    m_ScrollBar->SetTopValue(0);
}

// The selection change can run a callback that clears and refills this list (the gang missions do), so the id is read
// before it is selected; the items must not be touched afterwards.
int cListBox::select_and_return(int id)
{
    SetSelectedID(id);
    return id;
}

int cListBox::ArrowDownList()
{
    if(m_Items.empty())
        return -1;

    int selection = GetSelectedID();
    if (selection == -1)
        return select_and_return(m_Items.front().m_ID);

    auto current = std::find_if(begin(m_Items), end(m_Items),
            [selection](const cListItem& item) { return item.m_ID == selection; });

    if(current == m_Items.end())
        return -1;

    ++current;

    // If there is not next item, jump back to the top.
    if(current == m_Items.end())
        return select_and_return(m_Items.front().m_ID);

    return select_and_return(current->m_ID);
}

int cListBox::ArrowUpList()
{
    if(m_Items.empty())
        return -1;

    int selection = GetSelectedID();
    if (selection == -1)
        return select_and_return(m_Items.back().m_ID);

    auto current = std::find_if(begin(m_Items), end(m_Items),
                                [selection](const cListItem& item) { return item.m_ID == selection; });

    if(current == m_Items.end())
        return -1;

    if(current == m_Items.begin())
        return select_and_return(m_Items.back().m_ID);

    --current;
    return select_and_return(current->m_ID);
}

bool cListBox::HasMultiSelected() const
{
    return m_HasMultiSelect;
}

bool cListBox::IsOver(int x, int y) const
{
    if(x > m_XPos && y > m_YPos && x < m_XPos + m_Width && y < m_YPos + m_Height) {
        // the strip on the right belongs to the scrollbar, when there is one
        const bool scrolls = m_ScrollBar && m_ScrollBar->m_ItemsTotal > m_ScrollBar->m_ItemsVisible;
        return (m_ShowHeaders && y < m_YPos + m_BorderSize + m_RowHeight) || x < m_XPos + m_Width - (scrolls ? 15 : 0);
    }
    return false;
}

bool cListBox::DoubleClicked()
{
    // make sure click time values are both set
    if (!m_CurrentClickTime || !m_LastClickTime)
        return false;

    // make sure little enough time has passed... 1000ms = 1 second
    // Windows default maximum for a double-click is 500ms, so let's use that
    if (m_CurrentClickTime > m_LastClickTime + 500)
        return false;

    // make sure click locations aren't spaced too far apart
    if (m_CurrentClickY > m_LastClickY + 2 || m_CurrentClickY < m_LastClickY - 2)
        return false;
    if (m_CurrentClickX > m_LastClickX + 2 || m_CurrentClickX < m_LastClickX - 2)
        return false;

    // all that having passed, looks like a double-click
    m_CurrentClickTime = 0;
    return true;
}

bool cListBox::HandleClick(int x, int y, bool press)
{
    GetParent()->SetFocusTo(this);

    if (press) return false;
    if (m_Items.empty())    // it doesn't matter if there are no items in the list
        return true;

    // if user clicked on "un-sort" header, do that
    if (m_ShowHeaders && y <= m_YPos + m_BorderSize + m_RowHeight)
    {
        if (m_HeaderClicksSort && x > m_XPos + m_eWidth - 16) {
            UnSortList();
            return true;
        }

        // See if a header was clicked
        m_HeaderClicked = "";
        for (auto& column : m_Columns) {
            if (column.skip) continue;

            int x_start = cell_x(column) - 3;
            if (x >= x_start && x <= x_start + column.width) {
                HandleColumnHeaderClick(column);
                return true;
            }
        }
    }

    // a click on a picker cell of a row that is already selected keeps the selection, so that the picker can
    // change all selected rows
    int picker_row = -1;
    std::string picker_column;
    const bool modifiers = window_manager().IsShiftHeld() || window_manager().IsCtrlHeld();
    if (m_CellClickCallback && !modifiers) {
        auto item = FindItemAtPosition(x - m_XPos, y - m_YPos);
        const sColumnData* column = ColumnAt(x);
        if (item != m_Items.end() && column && column->picker) {
            picker_row = item->m_ID;
            picker_column = column->name;
            if (item->m_Selected) {
                m_CellClickCallback(picker_row, picker_column);
                return true;
            }
        }
    }

    bool deselect = false;
    if (m_MultiSelect)
    {
        if (!window_manager().IsShiftHeld() && !window_manager().IsCtrlHeld())
        {
            m_HasMultiSelect = false;
            deselect = true;
        }
        else m_HasMultiSelect = true;
    }
    else deselect = true;

    // first unselect any currently selected items
    if (deselect)
    {
        for(auto& item : m_Items)
            item.m_Selected = false;
        m_LastSelected = m_Items.end();
    }

    bool singleSelect = true;
    if (m_MultiSelect)
    {
        if (window_manager().IsShiftHeld())
            singleSelect = false;
    }
    else singleSelect = true;

    if (singleSelect)    // find the first element displayed
    {
        auto clicked = FindItemAtPosition(x - m_XPos, y - m_YPos);
        if(clicked != m_Items.end()) {
            clicked->m_Selected = !clicked->m_Selected;
            m_LastSelected = clicked;

            // update info for tracking double-clicks
            m_LastClickTime = m_CurrentClickTime;
            m_LastClickX = m_CurrentClickX;
            m_LastClickY = m_CurrentClickY;
            m_CurrentClickTime = SDL_GetTicks();
            m_CurrentClickX = x;
            m_CurrentClickY = y;
        }
    }
    else
    {
        if (window_manager().IsShiftHeld())    // select from first to last
        {
            auto clicked = FindItemAtPosition(x - m_XPos, y - m_YPos);
            bool select = false;
            for(auto item = m_Items.begin(); item != m_Items.end(); ++item) {
                if(item == clicked || item == m_LastSelected) {
                    if(select) {
                        m_LastSelected = item;
                        item->m_Selected = true;
                        break;
                    }
                    select = true;
                }
                if(select) {
                    item->m_Selected = true;
                }
            }
        }
    }

    if (m_EnableEvents) {
        handle_selection_change();
    }
    if (picker_row >= 0 && m_CellClickCallback) {
        m_CellClickCallback(picker_row, picker_column);
    }

    return true;
}

void cListBox::HandleColumnHeaderClick(const sColumnData& column)
{
    // set it as clicked
    m_HeaderClicked = column.name;

    // should we re-sort list based on header?
    if (m_HeaderClicksSort)
    {
        if (m_SortedColumn == column.name)
            m_SortedDescending = !m_SortedDescending;
        else
        {
            m_SortedColumn     = column.name;
            m_SortedDescending = false;
        }
        ReSortList();
    }

    if (m_EnableEvents) {
        handle_selection_change();
    }
}

auto cListBox::FindItemAtPosition(int x, int y) -> item_list_t::iterator {
    int pos = 0;
    for (auto item = m_Items.begin(); item != m_Items.end(); ++item, ++pos) {
        if (pos < m_Position) continue;

        if ((pos - m_Position) >= m_NumDrawnElements)    // stop if running past the visible list
            break;

        int cX = m_BorderSize;
        int cY = m_BorderSize + m_RowHeight * (pos - m_Position);
        if (m_ShowHeaders) // Account for headers if shown
            cY += m_RowHeight;

        // Check if over the item
        if (x > cX && y > cY && x < cX + m_eWidth && y <= cY + m_eHeight) {
            // then select it
            return item;
        }
    }

    return m_Items.end();
}

int cListBox::cell_x(const sColumnData& column) const {
    return m_XPos + m_BorderSize + 1 + m_Gutter + column.offset;
}

int cListBox::rows_right() const {
    // the rows leave room for the scrollbar only when it is there, that is, when they do not all fit
    const bool scrolls = m_ScrollBar && m_ScrollBar->m_ItemsTotal > m_ScrollBar->m_ItemsVisible;
    return m_XPos + m_BorderSize + m_eWidth - (scrolls ? 16 : 0);
}

namespace {
    /// The states of a row (COLOR_WARNING, ...): a bright colour for the bar on its left and an icon, so that the
    /// state can be told without the colour.
    struct sRowState {
        sColor color{0, 0, 0};
        const char* icon = nullptr;
    };
    bool row_state(int color, sRowState& state) {
        switch (color) {
            case COLOR_WARNING:   state = {sColor{0xEF, 0x6B, 0x6F}, "warning"}; return true;
            case COLOR_EMPHASIS:  state = {sColor{0x6A, 0xA8, 0xE0}, "star"};    return true;
            case COLOR_POSITIVE:  state = {sColor{0x4C, 0xBF, 0x82}, "check"};   return true;
            case COLOR_ATTENTION: state = {sColor{0xEE, 0x8A, 0x3C}, "bell"};    return true;
            default: return false;
        }
    }
    const sColor BRASS{0xD9, 0xA4, 0x41};

    /// Draws a text with its left edge at x, in the middle of a line, cut at `right`.
    void draw_cut(const cSurface& text, int x, int mid, int right) {
        if (!text || x >= right) return;
        SDL_Rect clip{0, 0, std::min(text.GetWidth(), right - x), text.GetHeight()};
        text.DrawSurface(x, mid - text.GetHeight() / 2, &clip);
    }
}

void cListBox::draw_header() {
    const cTheme& theme = GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    const int x = m_XPos + m_BorderSize;
    const int y = m_YPos + m_BorderSize;
    const SDL_Rect head{x, y, m_eWidth, m_RowHeight};
    GetGraphics().FillRect(head, theme.get_color(ListBoxHeaderBackgroundColor, {25, 100, 144}));
    const sColor line = theme.get_color(ListBoxHeaderBorderColor, HeaderBorderColor);
    GetGraphics().FillRect(SDL_Rect{x, y + m_RowHeight - 1, m_eWidth, 1}, line);

    const int mid = y + m_RowHeight / 2;
    const int right = m_HeaderClicksSort ? x + m_eWidth - 16 : rows_right();
    for (std::size_t i = 0; i < m_Columns.size(); ++i) {
        const auto& column = m_Columns[i];
        if (column.skip) continue;
        const int cx = cell_x(column) + 2;
        if (m_HeaderDividers && i > 0) {
            GetGraphics().FillRect(SDL_Rect{cx - 6, y + m_RowHeight / 4, 1, m_RowHeight / 2}, line);
        }
        const bool last = i + 1 == m_Columns.size();
        draw_cut(column.header_gfx, cx, mid, last ? right : std::min(right, cx + column.width - theme.ui_px(8)));
        // the sorted column: an arrow after its name
        if (!m_SortedColumn.empty() && m_SortedColumn == column.name) {
            const int size = std::max(8, std::min(theme.ui_px(12), m_RowHeight - 8));
            const int ax = cx + column.header_gfx.GetWidth() + theme.ui_px(4);
            if (ax + size <= right) {
                if (const cSurface& arrow = kit.icon(m_SortedDescending ? "chevron-down" : "chevron-up")) {
                    arrow.DrawTinted(ax, mid - size / 2, size, size, BRASS);
                }
            }
        }
    }
    // the corner over the scrollbar puts the rows back in their own order
    if (m_HeaderClicksSort && !m_SortedColumn.empty()) {
        const int size = std::max(8, std::min(theme.ui_px(12), m_RowHeight - 8));
        if (const cSurface& reset = kit.icon("close")) {
            reset.DrawTinted(x + m_eWidth - 8 - size / 2, mid - size / 2, size, size, sColor{0x9A, 0x8F, 0xA5});
        }
    }
}

void cListBox::draw_state(int color, const SDL_Rect& row, bool selected) {
    sRowState state;
    if (!row_state(color, state)) return;
    // on the stronger colour of a selected row, the icon is light
    const sColor icon_color = selected ? sColor{0xF2, 0xEC, 0xE4} : state.color;
    const cTheme& theme = GetTheme();
    // a bar on the left and the icon in the space before the first column
    GetGraphics().FillRect(SDL_Rect{row.x, row.y, std::max(2, theme.ui_px(3)), row.h}, state.color);
    const int size = std::max(8, std::min(theme.ui_px(14), row.h - 6));
    if (const cSurface& icon = window_manager().GetUIKit().icon(state.icon)) {
        const int x = row.x + std::max(2, theme.ui_px(3)) + (m_Gutter - std::max(2, theme.ui_px(3)) - size) / 2;
        icon.DrawTinted(x, row.y + (row.h - size) / 2, size, size, icon_color);
    }
}

void cListBox::DrawWidget(const CGraphics& gfx)
{
    if (m_ScrollChange >= 0)
    {  // scrollbar has changed top position
        m_Position = m_ScrollChange;
        m_ScrollChange = -1;
        m_ScrollBar->SetTopValue(m_Position);
    }

    const cTheme& theme = GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme.ui_scale();

    // the box: a thin frame around the background
    GetGraphics().FillRect(SDL_Rect{m_XPos, m_YPos, m_Width, m_Height}, theme.get_color(ListBoxBorderColor, BorderColor));
    GetGraphics().FillRect(SDL_Rect{m_XPos + m_BorderSize, m_YPos + m_BorderSize, m_Width - 2 * m_BorderSize,
                                    m_Height - 2 * m_BorderSize},
                           theme.get_color(ListBoxBackgroundColor, BackgroundColor));

    if (m_ShowHeaders) draw_header();

    // the rows
    const int left = m_XPos + m_BorderSize;
    const int right = rows_right();
    const int top = m_YPos + m_BorderSize + (m_ShowHeaders ? m_RowHeight : 0);
    const int bar = std::max(2, theme.ui_px(3));
    int pos = 0;
    for (auto item = m_Items.begin(); item != m_Items.end(); ++item, ++pos)
    {
        if ((pos - m_Position) < 0) continue;
        if ((pos - m_Position) >= m_NumDrawnElements) break;
        const int line = pos - m_Position;
        const SDL_Rect row{left, top + m_RowHeight * line, right - left, m_RowHeight};
        const int color = (item->m_Color >= 0 && item->m_Color < (int)m_ElementBackgrounds.size()) ? item->m_Color : 0;

        if (item->m_Selected) {
            // the selected rows: the colour of their state, a little stronger, and a brass bar
            GetGraphics().FillRect(row, theme.get_color(ElementSelected[color], ElementSelectedColors[color]));
        } else if (color != COLOR_NEUTRAL) {
            GetGraphics().FillRect(row, theme.get_color(ElementBackgrounds[color], ElementBackgroundColors[color]));
        } else if (line % 2 == 1) {
            if (const cNineSlice& zebra = kit.get("row_zebra")) zebra.Draw(row.x, row.y, row.w, row.h, scale);
        }
        if (!item->m_Selected && item->m_ID == m_HoverListRow) {
            if (const cNineSlice& hover = kit.get("row_hover")) hover.Draw(row.x, row.y, row.w, row.h, scale);
        }
        draw_state(color, row, item->m_Selected);
        if (item->m_Selected) GetGraphics().FillRect(SDL_Rect{row.x, row.y, bar, row.h}, BRASS);

        // the text, in the middle of the row, cut at the scrollbar
        const int mid = row.y + row.h / 2;
        for (auto& column : m_Columns)
        {
            if (column.skip) continue;
            auto& pre_rendered = item->m_PreRendered.at(column.sort);
            if (column.picker) {
                draw_picker_cell(*item, left + 1 + m_Gutter, row.y + 1, column, pre_rendered);
                continue;
            }
            const int cx = cell_x(column) + 2;
            const bool last = &column == &m_Columns.back();
            draw_cut(pre_rendered, cx, mid, last ? right : std::min(right, cx + column.width - theme.ui_px(4)));
        }
    }
}

void cListBox::ScrollDown(int amount, bool updatebar)
{
    if (m_NumDrawnElements >= m_Items.size()) return;
    if (amount <= 0) amount = m_ScrollBar->m_ScrollAmount;
    if (m_Position + m_NumDrawnElements + amount < m_Items.size()) m_Position += amount;
    else m_Position = m_Items.size() - m_NumDrawnElements;
    if (updatebar) m_ScrollBar->SetTopValue(m_Position);
}

void cListBox::ScrollUp(int amount, bool updatebar)
{
    if (m_NumDrawnElements >= m_Items.size()) return;
    if (amount <= 0) amount = m_ScrollBar->m_ScrollAmount;
    if (m_Position - amount >= 0) m_Position -= amount;
    else m_Position = 0;
    if (updatebar) m_ScrollBar->SetTopValue(m_Position);
}

auto cListBox::FindSelected(const std::list<cListItem, std::allocator<cListItem>>::const_iterator& start) const -> item_list_t::const_iterator
{
    auto selected = find_if(start, end(m_Items),
                            [](const cListItem& item) { return item.m_Selected; });
    return selected;
}

int cListBox::GetLastSelected()
{
    if (m_LastSelected != m_Items.end()) return m_LastSelected->m_ID;
    return -1;
}

int cListBox::GetSelectedID() const
{
    if (m_LastSelected == m_Items.end()) return -1;
    //else return m_LastSelected->m_ID;

    auto selected = FindSelected(begin(m_Items));
    if(selected == m_Items.end())
        return -1;

    return selected->m_ID;
}

int cListBox::GetSelectedIndex() const {
    int pos = 0;
    for(auto& item : m_Items) {
        if(item.m_Selected) {
            return pos;
        }
        ++pos;
    }
    return -1;
}


const std::string& cListBox::GetSelectedText()
{
    static std::string empty;
    if (m_LastSelected == m_Items.end())
        return empty;
    else
        return m_LastSelected->m_Data.front().fmt_;
}

int cListBox::NumSelectedElements() const
{
    return std::count_if(begin(m_Items), end(m_Items), [](const cListItem& item){ return item.m_Selected; });
}

void cListBox::SetElementText(int ID, std::string data)
{
    std::string datarray[] = { std::move(data) };
    SetElementText(ID, datarray, 1);
}

void cListBox::SetElementText(int ID, std::string data[], int columns)
{
    for(auto& item : m_Items) {
        if (item.m_ID == ID)
        {
            for (int i = 0; i < columns; i++) {
                item.m_Data[i].val_ = data[i];
                item.m_Data[i].fmt_ = data[i];
                if(item.m_TextColor) {
                    m_Font.SetColor(item.m_TextColor.value());
                } else {
                    m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));
                }
                item.m_PreRendered[i] = m_Font.RenderText(item.m_Data[i].fmt_);
            }
            break;
        }
    }
    ReSortList();
}

void cListBox::SetElementColumnText(int ID, std::string data, const std::string& column)
{
    int column_id = -1;
    for (int i = 0; i < m_Columns.size(); i++)
    {
        if (m_Columns[i].name == column) {
            column_id = i;
            break;
        }
    }

    if(column_id == -1) return;

    for(auto& item : m_Items) {
        if (item.m_ID == ID)
        {
            if(item.m_TextColor) {
                m_Font.SetColor(item.m_TextColor.value());
            } else {
                m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));
            }
            item.m_PreRendered[column_id] = m_Font.RenderText(data);

            item.m_Data[column_id].val_ = data;
            item.m_Data[column_id].fmt_ = std::move(data);
            break;
        }
    }
    ReSortList();
}

void cListBox::SetElementTextColor(int ID, sColor color)
{
    for(auto& item : m_Items) {
        if (item.m_ID == ID)
        {
            item.m_TextColor = color;
            m_Font.SetColor(color);
            for(unsigned i = 0; i < item.m_Data.size(); ++i) {
                item.m_PreRendered[i] = m_Font.RenderText(item.m_Data[i].fmt_);
            }
            break;
        }
    }
}
void cListBox::AddElement(int ID, std::vector<FormattedCellData> data, int color)
{
    m_Items.emplace_back();
    auto& newItem = m_Items.back();
    if(data.size() != m_Columns.size()) {
        m_Items.pop_back();     // remove the invalid element again
        throw std::logic_error("Column count mismatch when adding new element to list box");
    }
    newItem.m_Data = std::move(data);
    newItem.m_PreRendered.reserve(newItem.m_Data.size());
    for(std::size_t i = 0; i < newItem.m_Data.size(); ++i) {
        /// TODO add ability to use reference to existing font with new text
        m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));
        auto gfx = m_Font.RenderText(newItem.m_Data[i].fmt_);
        newItem.m_PreRendered.push_back(std::move(gfx));
    }

    newItem.m_ID = ID;
    newItem.m_Color = color;
    newItem.m_InsertionOrder = m_NumElements;
    m_NumElements++;
    ReSortList();

    // update "item total" reference for scroll bar
    if(m_ScrollBar)
        m_ScrollBar->m_ItemsTotal = m_NumElements;
}

void cListBox::AddRow(int id, const std::function<FormattedCellData(const std::string&)>& query, int color) {
    std::vector<FormattedCellData> data;
    data.reserve(m_Columns.size());
    for(auto& col : m_Columns) {
        data.push_back( query(col.name) );
    }

    AddElement(id, std::move(data), color);
}


void cListBox::UpdateRow(int id, const std::function<FormattedCellData(const std::string&)>& query, int color) {
    auto found = std::find_if(begin(m_Items), end(m_Items), [id](const cListItem& item){ return item.m_ID == id; });
    if(found == end(m_Items)) {
        throw std::logic_error("Trying to update an element that is not in the list box.");
    }

    for(int i = 0; i < m_Columns.size(); ++i) {
        found->m_Data[i] = query(m_Columns[i].name);
        m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));
        auto gfx = m_Font.RenderText(found->m_Data[i].fmt_);
        found->m_PreRendered[i] = std::move(gfx);
    }

    if(color >= 0) {
        found->m_Color = color;
    }
}

void cListBox::DefineColumns(std::vector<std::string> name, std::vector<std::string> header, std::vector<int> offset, std::vector<bool> skip)
{
    m_Columns.clear();

    // the headers: small capitals in the semibold font of the kit, quieter than the rows
    const int header_size = std::max(9, m_FontSize * 3 / 4);
    cFont header_font = GetGraphics().LoadFont(GetTheme().ui_font(EFontWeight::SEMIBOLD), header_size);
    header_font.SetColor(GetTheme().get_color(ListBoxHeaderTextColor, HeaderTextColor));
    for (int i = 0; i < name.size(); i++)
    {
        int left = offset[i];
        int right = i == name.size() - 1 ? m_eWidth : offset[i + 1];
        std::string caps = header[i];
        for (auto& c : caps) c = (char)std::toupper((unsigned char)c);
        auto gfx = header_font.RenderText(caps);
        m_Columns.emplace_back(sColumnData{std::move(name[i]), std::move(header[i]), left, right - left, i, skip[i], false, gfx});
    }

    if (!m_HeaderDividers || !m_ShowHeaders) return;

    // while we're here, let's pre-draw the header dividers on the stored header background image
    for (int i = 1; i < name.size(); i++)
    {
        if (m_Columns[i].skip) continue;
        m_Divider.x = m_Columns[i].offset - 4;
        m_Divider.w = 2;
        m_HeaderBackground = m_HeaderBackground.FillRect(m_Divider, GetTheme().get_color(ListBoxHeaderBorderHColor, HeaderBorderHColor));
        m_Divider.x++;
        m_Divider.w = 1;
        m_Divider.y++;
        m_Divider.h--;
        m_HeaderBackground = m_HeaderBackground.FillRect(m_Divider, GetTheme().get_color(ListBoxHeaderBorderColor, HeaderBorderColor));
        m_Divider.y--;
        m_Divider.h++;
    }
}

void cListBox::SetColumnSort(const std::vector<std::string>& column_name)
{
    for (int i = 0; i < column_name.size(); i++)
    {
        for (auto & column : m_Columns)
        {
            if (column.name == column_name[i]) {
                column.sort = i;
                break;
            }
        }
    }
}

void cListBox::SetSelectedID(int ID, bool ev, bool deselect_others)
{

    m_LastSelected = m_Items.end();
    m_HeaderClicked = "";

    if (m_Items.empty()) return;

    // special case if ID "-2" is sent, select first actual list item (not based on ID)
    if (ID == -2)
    {
        m_Items.front().m_Selected = true;
        m_LastSelected = m_Items.begin();
        m_Position = 0;
        m_ScrollBar->SetTopValue(m_Position);
        if (ev) handle_selection_change();
        return;
    }

    int count = 0; int posit = 0;
    for(auto current = m_Items.begin(); current != m_Items.end(); ++current) {
        if (current->m_ID == ID)
        {
            current->m_Selected = true;
            m_LastSelected = current;
            posit = count;
            if (!deselect_others) break;
        }
        else
        {
            if (deselect_others) current->m_Selected = false;
        }
        count++;
    }

    if (ev) handle_selection_change();

    UpdateSelectionPosition(posit);
}

void cListBox::SetSelectedIndex(int index, bool trigger, bool deselect) {
    if (m_Items.empty()) return;

    int count = m_Items.size();
    assert(index >= 0 && index < count);

    int pos = 0;
    bool changed = false;
    for(auto current = m_Items.begin(); current != m_Items.end(); ++current) {
        if (pos == index)
        {
            changed |= current->m_Selected == false;
            current->m_Selected = true;
            m_LastSelected = current;
            if (!deselect) break;
        }
        else
        {
            if (deselect) {
                changed |= current->m_Selected == true;
                current->m_Selected = false;
            }
        }
        ++pos;
    }

    if(trigger && changed && m_EnableEvents) {
        handle_selection_change();
    }

    UpdateSelectionPosition(index);
}

void cListBox::ReSortList()
{
    if (m_SortedColumn.empty() || m_NumElements <= 0)
        return;
    SortByColumn(m_SortedColumn, m_SortedDescending);
}

void cListBox::UnSortList()
{
    if (m_NumElements <= 0)
        return;
    m_SortedColumn = "";
    // sort by insertion order
    m_Items.sort([](const cListItem& a, const cListItem& b) {
        return a.m_InsertionOrder < b.m_InsertionOrder;
    });
    UpdatePositionsAfterSort();
}

namespace {
  enum class Direction { Ascending, Descending };

  // Sorts `list` by column `col_id`.
  void do_sort(cListBox::item_list_t& list, int col_id, Direction dir) noexcept
  {
    auto get_value
       = [col_id] (cListItem const& item) noexcept {
            return item.m_Data[col_id].val_;
         };

    auto less_than
      = [get_value](cListItem const& a, cListItem const& b) noexcept {
	  return get_value(a) < get_value(b);
	};

    switch(dir) {
    case Direction::Ascending:
      list.sort([less_than](const cListItem& a, const cListItem& b) noexcept {
		  return less_than(a, b);
		});
      break;
    case Direction::Descending:
      list.sort([less_than](const cListItem& a, const cListItem& b) noexcept {
		  return less_than(b, a);
		});
      break;
    }
  }
}

void cListBox::SortByColumn(std::string ColumnName, bool Descending)
{
    if (m_Items.empty())  // any items in list?
        return;

    int col_ref = -1;
    // Find the column id from the supplied column name
    int col_id = -1;
    for (int j = 0; j < m_Columns.size(); j++) {
        if (m_Columns[j].name == ColumnName) {
            col_id  = m_Columns[j].sort;
            col_ref = j;
            break;
        }
    }
    if (col_id == -1)  // match found for column name?
        return;

    // Sort the list
    //
    // Note: std::list<>::sort() preserves all iterators; so
    // `m_LastSelected` will effectively be carried along to the
    // target element's new position.

    auto direction = Descending ? Direction::Descending : Direction::Ascending;
    do_sort(m_Items, col_id, direction);

    UpdatePositionsAfterSort();

    if (m_ShowHeaders)
    {
        // Prepare Ascending/Descending image indicator for column header
        int dwidth;
        if (col_ref < m_Columns.size() - 1)
            dwidth = m_Columns[col_ref].width - 6;
        else
            dwidth = m_Columns[col_ref].width - 19;
        if (col_ref == 0)
            dwidth -= 2 + m_BorderSize;
        m_HeaderSortBack = LoadUIImage("Widgets", Descending ? "ListboxSortDesc.png" : "ListboxSortAsc.png", dwidth, -1);
    }

    m_ScrollBar->SetTopValue(m_Position);
}

void cListBox::UpdatePositionsAfterSort()
{// Update m_Position
    int count = 0;
    for(auto & m_Item : m_Items)
{
        if (m_Item.m_Selected)
        {
            if (count < m_Position)
                m_Position = count;
            else if (count >(m_Position + m_NumDrawnElements - 1))
            {
                while (count > (m_Position + m_NumDrawnElements))
                    m_Position++;
                m_Position++;
            }
        }
        count++;
    }
}

void cListBox::handle_selection_change()
{
    if(DoubleClicked()) {
        if (m_DoubleClickCallback)
            m_DoubleClickCallback(GetSelectedID());
    } else {
        if (m_SelectionCallback)
            m_SelectionCallback(GetSelectedID());
    }
}

void cListBox::SetSelectionCallback(std::function<void(int)> cb)
{
    m_SelectionCallback = std::move(cb);
}

void cListBox::SetDoubleClickCallback(std::function<void(int)> cb)
{
    m_DoubleClickCallback = std::move(cb);
}

bool cListBox::HandleKeyPress(sKeyPress key) {
    if(HasFocus()) {
        if(key.sym == SDLK_UP) {
            ArrowUpList();
            return true;
        } else if(key.sym == SDLK_DOWN) {
            ArrowDownList();
            return true;
        }
    }
    if(m_UpArrowHotKey != SDLK_UNKNOWN && key.sym == m_UpArrowHotKey) {
        ArrowUpList();
        return true;
    } else if(m_DownArrowHotKey != SDLK_UNKNOWN && key.sym == m_DownArrowHotKey) {
        ArrowDownList();
        return true;
    }
    return false;
}

void cListBox::SetArrowHotKeys(SDL_Keycode up, SDL_Keycode down)
{
    m_UpArrowHotKey = up;
    m_DownArrowHotKey = down;
}

void cListBox::Reset()
{
    Clear();
}

bool cListBox::HandleMouseWheel(bool down)
{
    if(down) {
        ScrollDown();
    } else {
        ScrollUp();
    }
    return true;
}

std::vector<std::string> cListBox::GetColumnNames() const
{
    std::vector<std::string> result(m_Columns.size());
    std::transform(begin(m_Columns), end(m_Columns), begin(result), [](const sColumnData& d){ return d.name; });
    return std::move(result);
}

int cListBox::HandleSelectedIndices(std::function<void(int)> handler) {
    int count = 0;
    for(auto& item : m_Items) {
        if(item.m_Selected) {
            handler(item.m_ID);
            ++count;
        }
    }
    return count;
}

int cListBox::NumItems() const {
    return m_Items.size();
}

int cListBox::GetTopPosition() const {
    return m_Position;
}

void cListBox::SetTopPosition(int pos) {
    // TODO verify pos
    m_Position = pos;
    if(m_ScrollBar) {
        m_ScrollBar->SetTopValue(pos);
    }
}

void cListBox::UpdateSelectionPosition(int index) {
    int count = m_Items.size();
    if (count <= m_NumDrawnElements)
    {
        m_Position = 0;
    }
    else
    {
        if (m_Position >= index)    // if the item is above the top of the list
        {
            m_Position = index - 1;    // shift the list up
        }
        else if (m_Position < index && index < m_Position + m_NumDrawnElements - 1)
        {
            // don't change m_Position
        }
        else if (m_Position + m_NumDrawnElements - 1 <= index)
            m_Position = index - m_NumDrawnElements + 2;
    }

    if (m_Position > count - m_NumDrawnElements) m_Position = count - m_NumDrawnElements;
    if (m_Position < 0) m_Position = 0;

    m_ScrollBar->SetTopValue(m_Position);
}

// ---------------------------------------------------------------------------------------------------------------------
//  picker cells
// ---------------------------------------------------------------------------------------------------------------------

void cListBox::SetColumnPicker(const std::string& column, bool picker) {
    for (auto& data : m_Columns) {
        if (data.name == column) data.picker = picker;
    }
}

void cListBox::SetCellClickCallback(std::function<void(int, const std::string&)> callback) {
    m_CellClickCallback = std::move(callback);
}

const sColumnData* cListBox::ColumnAt(int x) const {
    for (auto& column : m_Columns) {
        if (column.skip) continue;
        int start = cell_x(column) - 3;
        if (x >= start && x < start + column.width) return &column;
    }
    return nullptr;
}

SDL_Rect cListBox::picker_cell(int row_x, int row_y, const sColumnData& column) const {
    const int gap = std::max(2, GetTheme().ui_px(6));
    return SDL_Rect{row_x + column.offset - 3, row_y + 2, std::max(1, column.width - gap), std::max(1, m_RowHeight - 4)};
}

SDL_Rect cListBox::GetCellRect(int id, const std::string& column_name) const {
    const sColumnData* column = nullptr;
    for (auto& data : m_Columns) {
        if (data.name == column_name && !data.skip) column = &data;
    }
    if (!column) return SDL_Rect{0, 0, 0, 0};
    int pos = 0;
    for (auto& item : m_Items) {
        if (item.m_ID == id) break;
        ++pos;
    }
    if (pos >= (int)m_Items.size() || pos < m_Position || pos - m_Position >= m_NumDrawnElements) {
        return SDL_Rect{0, 0, 0, 0};
    }
    int row_x = m_XPos + m_BorderSize + 1 + m_Gutter;
    int row_y = m_YPos + m_BorderSize + m_RowHeight * (pos - m_Position) + 1;
    if (m_ShowHeaders) row_y += m_RowHeight;
    if (column->picker) return picker_cell(row_x, row_y, *column);
    return SDL_Rect{row_x + column->offset - 3, row_y, column->width, m_RowHeight};
}

void cListBox::HandleMouseMove(bool over, int x, int y) {
    m_HoverRow = -1;
    m_HoverColumn.clear();
    m_HoverListRow = -1;
    if (!over) return;
    if (x < rows_right()) {
        auto row = FindItemAtPosition(x - m_XPos, y - m_YPos);
        if (row != m_Items.end()) m_HoverListRow = row->m_ID;
    }
    const sColumnData* column = ColumnAt(x);
    if (!column || !column->picker) return;
    auto item = FindItemAtPosition(x - m_XPos, y - m_YPos);
    if (item == m_Items.end()) return;
    m_HoverRow = item->m_ID;
    m_HoverColumn = column->name;
}

void cListBox::draw_picker_cell(const cListItem& item, int row_x, int row_y, const sColumnData& column,
                                const cSurface& text) {
    const cTheme& theme = GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme.ui_scale();
    const SDL_Rect cell = picker_cell(row_x, row_y, column);
    const bool hovered = item.m_ID == m_HoverRow && column.name == m_HoverColumn;
    const bool active = item.m_Selected && column.name == m_ActiveColumn;
    const sColor brass{0xD9, 0xA4, 0x41};
    const sColor dim{0x9A, 0x8F, 0xA5};

    const char* box = active ? "input_focus" : (hovered ? "input_hover" : nullptr);
    if (box) {
        if (const cNineSlice& slice = kit.get(box)) slice.Draw(cell.x, cell.y, cell.w, cell.h, scale);
    }

    const int pad = theme.ui_px(6);
    const int centre = cell.y + cell.h / 2;
    int x = cell.x + pad;

    // the badge: a coloured square with a dark label
    sCellBadge badge;
    if (m_BadgeProvider && m_BadgeProvider(item.m_ID, column.name, badge) && !badge.text.empty()) {
        const int size = std::max(8, std::min(cell.h - theme.ui_px(6), theme.ui_px(20)));
        GetGraphics().FillRect(SDL_Rect{x, centre - size / 2, size, size}, badge.color);
        cSurface& label = m_BadgeText[badge.text];
        if (!label) {
            m_Font.SetFontBold(true);
            m_Font.SetColor(sColor{0x14, 0x11, 0x1A});
            label = m_Font.RenderText(badge.text);
            m_Font.SetFontBold(false);
            m_Font.SetColor(GetTheme().get_color(ListBoxTextColor, TextColor));
        }
        if (label) {
            int w = std::min(label.GetWidth(), size);
            SDL_Rect clip{0, 0, w, std::min(label.GetHeight(), size + 4)};
            label.DrawSurface(x + (size - w) / 2, centre - clip.h / 2, &clip);
        }
        x += size + theme.ui_px(8);
    }

    // the chevron on the right, and the text between
    const int chevron = theme.ui_px(14);
    const int chevron_x = cell.x + cell.w - pad - chevron;
    if (const cSurface& icon = kit.icon("chevron-down")) {
        icon.DrawTinted(chevron_x, centre - chevron / 2, chevron, chevron, active ? brass : dim);
    }
    if (text) {
        int room = chevron_x - theme.ui_px(4) - x;
        if (room > 0) {
            SDL_Rect clip{0, 0, std::min(text.GetWidth(), room), text.GetHeight()};
            text.DrawSurface(x, centre - text.GetHeight() / 2, &clip);
        }
    }
}
