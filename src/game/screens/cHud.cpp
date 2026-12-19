/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "cHud.h"
#include <algorithm>
#include <cstdlib>
#include "IGame.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cBuilding.h"
#include "InterfaceProcesses.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cNineSlice.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"

namespace {
    // sizes in kit layout pixels (1920 x 1080)
    constexpr int BAR_H = 56;
    constexpr int EDGE = 20;              // space at the left and right edge
    constexpr int GROUP_GAP = 12;         // space around dividers
    constexpr int NAV_PADDING = 16;       // the kit's padding of an L button, on each side
    constexpr int NAV_ICON = 20;
    constexpr int NAV_GAP = 6;
    constexpr int NAV_FONT = 16;
    constexpr int NAV_COMPACT_W = 48;     // a nav item that shows only its icon
    constexpr int SELECTOR_W = 240;
    constexpr int SELECTOR_MIN_W = 150;
    constexpr int CONTROL_H = 40;
    constexpr int NEXT_WEEK_W = 156;
    constexpr int PILL_H = 32;
    constexpr int PILL_PAD = 12;
    constexpr int PILL_ICON = 20;
    constexpr int PILL_GAP = 8;
    constexpr int READOUT_FONT = 16;
    constexpr int DELTA_FONT = 13;
    constexpr int WORDMARK_FONT = 22;
    constexpr int LIST_ROW_H = 40;
    constexpr int LIST_PAD = 8;
    constexpr int LIST_MIN_W = 260;
    constexpr int MAX_LIST_ROWS = 16;

    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor LOSS{0xEF, 0x6B, 0x6F};

    const char* building_icon(BuildingType type) {
        switch (type) {
            case BuildingType::BROTHEL: return "b-brothel";
            case BuildingType::STUDIO:  return "b-studio";
            case BuildingType::CLINIC:  return "b-clinic";
            case BuildingType::ARENA:   return "b-arena";
            case BuildingType::CENTRE:  return "b-centre";
            case BuildingType::HOUSE:   return "b-house";
            case BuildingType::FARM:    return "b-farm";
        }
        return "buildings";
    }

    bool has_game() {
        return g_Game && g_Game->buildings().num_buildings() > 0;
    }
}

EHudSection hud_section_of(const std::string& name) {
    auto starts_with = [&](const char* prefix) { return name.rfind(prefix, 0) == 0; };
    if (name == "Player's Office" || name == "UserSettings") return EHudSection::OFFICE;
    if (starts_with("Girl Management") || name == "Girl Details" || name == "Transfer Screen" || name == "Gallery")
        return EHudSection::GIRLS;
    if (name == "Building Management" || name == "Brothel Management" || name == "Clinic Screen" ||
        name == "Centre Screen" || name == "Arena Screen" || name == "Player House" || name == "Farm Screen" ||
        name == "Movie Screen" || name == "Building Setup" || name == "Movie Maker" || name == "Market Research")
        return EHudSection::BUILDINGS;
    if (name == "Gangs") return EHudSection::GANGS;
    if (name == "Dungeon") return EHudSection::DUNGEON;
    if (name == "Town" || name == "Slave Market" || name == "Mayor" || name == "Bank" || name == "Prison")
        return EHudSection::TOWN;
    if (name == "Item Management") return EHudSection::ITEMS;
    return EHudSection::NONE;
}

std::string format_hud_gold(long long value) {
    std::string digits = std::to_string(std::llabs(value));
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.insert(out.begin(), ' ');
        out.insert(out.begin(), *it);
        ++count;
    }
    return value < 0 ? "-" + out : out;
}

// ---------------------------------------------------------------------------------------------------------------------
//  cHudReadout: a value in a recessed pill (gold, week), with an icon and an optional coloured note
// ---------------------------------------------------------------------------------------------------------------------

class cHudReadout : public cUIWidget {
public:
    cHudReadout(cInterfaceWindow* parent, int id, std::string icon) :
        cUIWidget(id, 0, 0, 0, 0, parent), m_Icon(std::move(icon)) {}

    void SetFonts(const cTheme& theme, CGraphics& gfx) {
        m_Font = std::make_unique<cFont>(gfx.LoadFont(theme.ui_font(EFontWeight::SEMIBOLD), theme.ui_px(READOUT_FONT)));
        m_Font->SetColor(TEXT_100);
        m_NoteFont = std::make_unique<cFont>(gfx.LoadFont(theme.ui_font(EFontWeight::MEDIUM), theme.ui_px(DELTA_FONT)));
        m_NoteFont->SetColor(TEXT_100);
    }

    void SetValue(const std::string& text, const std::string& note = {}, const sColor& note_color = TEXT_100) {
        if (text == m_Text && note == m_Note) return;
        m_Text = text;
        m_Note = note;
        m_NoteColor = note_color;
        m_TextSurface = m_Font ? m_Font->RenderText(text) : cSurface{};
        m_NoteSurface = (m_NoteFont && !note.empty()) ? m_NoteFont->RenderText(note) : cSurface{};
    }

    /// The width that the pill needs for its content.
    int Wanted(const cTheme& theme) const {
        int w = theme.ui_px(PILL_PAD) * 2 + theme.ui_px(PILL_ICON) + theme.ui_px(PILL_GAP);
        if (m_TextSurface) w += m_TextSurface.GetWidth();
        if (m_NoteSurface) w += theme.ui_px(PILL_GAP) + m_NoteSurface.GetWidth();
        return w;
    }

    void DrawWidget(const CGraphics& gfx) override {
        const cTheme& theme = GetTheme();
        cUIKit& kit = window_manager_kit();
        float scale = theme.ui_scale();
        if (const cNineSlice& pill = kit.get("field_pill")) pill.Draw(m_XPos, m_YPos, m_Width, m_Height, scale);
        int x = m_XPos + theme.ui_px(PILL_PAD);
        int centre = m_YPos + m_Height / 2;
        int icon = theme.ui_px(PILL_ICON);
        if (const cSurface& surface = kit.icon(m_Icon)) {
            surface.DrawTinted(x, centre - icon / 2, icon, icon, BRASS);
        }
        x += icon + theme.ui_px(PILL_GAP);
        if (m_TextSurface) {
            m_TextSurface.DrawSurface(x, centre - m_TextSurface.GetHeight() / 2);
            x += m_TextSurface.GetWidth() + theme.ui_px(PILL_GAP);
        }
        if (m_NoteSurface) {
            m_NoteSurface.DrawTinted(x, centre - m_NoteSurface.GetHeight() / 2, m_NoteSurface.GetWidth(),
                                     m_NoteSurface.GetHeight(), m_NoteColor);
        }
    }

private:
    cUIKit& window_manager_kit();

    std::string m_Icon;
    std::string m_Text;
    std::string m_Note;
    sColor m_NoteColor = TEXT_100;
    std::unique_ptr<cFont> m_Font;
    std::unique_ptr<cFont> m_NoteFont;
    cSurface m_TextSurface;
    cSurface m_NoteSurface;
};

cUIKit& cHudReadout::window_manager_kit() {
    return ::window_manager().GetUIKit();
}

// ---------------------------------------------------------------------------------------------------------------------
//  cHud
// ---------------------------------------------------------------------------------------------------------------------

cHud::cHud() : cInterfaceWindow("HUD") {
    m_Nav = {
            {EHudSection::OFFICE,    "Office",    "office",    "Your office",       ""},
            {EHudSection::BUILDINGS, "Buildings", "buildings", "Active building",   ""},
            {EHudSection::GIRLS,     "Girls",     "girls",     "Girls of the active building", "F1"},
            {EHudSection::GANGS,     "Gangs",     "gangs",     "Gangs",             "F2"},
            {EHudSection::DUNGEON,   "Dungeon",   "dungeon",   "Dungeon",           "F3"},
            {EHudSection::TOWN,      "Town",      "town",      "Town",              "F10"},
            {EHudSection::ITEMS,     "Items",     "items",     "Items",             "F5"},
    };
}

void cHud::load(cWindowManager* root) {
    cInterfaceWindow::load(root);
    const cTheme& theme = root->GetTheme();
    CGraphics& gfx = root->GetGraphics();

    m_WordmarkFont = std::make_unique<cFont>(gfx.LoadFont(theme.heading_font(), theme.ui_px(WORDMARK_FONT)));
    m_WordmarkFont->SetColor(BRASS);
    m_Wordmark = m_WordmarkFont->RenderText("WHOREMASTER");

    for (auto& item : m_Nav) {
        item.id = AddButton("", "", "", 0, 0, 1, 1);
        GetButton(item.id)->SetLabel(item.label, item.icon, EButtonStyle::NAV);
        SetWidgetTooltip(item.id, item.tooltip);
        if (item.shortcut[0]) GetWidget(item.id)->SetShortcutHint(item.shortcut);
        EHudSection section = item.section;
        SetButtonCallback(item.id, [this, section]() { go_to(section); });
    }

    m_BuildingId = AddButton("", "", "", 0, 0, 1, 1);
    GetButton(m_BuildingId)->SetLabel(" ", "chevron-down", EButtonStyle::SECONDARY);
    GetButton(m_BuildingId)->SetIconAfterLabel(true);
    SetWidgetTooltip(m_BuildingId, "Active building", "The building that the Buildings and Girls pages show. "
                                                      "Click to pick another one.");
    SetButtonCallback(m_BuildingId, [this]() {
        if (m_DropdownOpen) close_dropdown(); else open_dropdown();
    });

    auto gold = std::make_unique<cHudReadout>(this, (int)NumWidgets(), "coins");
    gold->SetFonts(theme, gfx);
    gold->SetTooltip("Gold", "The gold you have now. The coloured number is the change over the last week.");
    m_Gold = gold.get();
    AddWidget(std::move(gold));

    auto week = std::make_unique<cHudReadout>(this, (int)NumWidgets(), "week");
    week->SetFonts(theme, gfx);
    m_Week = week.get();
    AddWidget(std::move(week));

    m_NextWeekId = AddButton("", "", "", 0, 0, 1, 1);
    GetButton(m_NextWeekId)->SetLabel("Next Week", "next-week", EButtonStyle::PRIMARY);
    SetButtonHotKey(m_NextWeekId, SDLK_n);
    SetWidgetTooltip(m_NextWeekId, "End the week",
                     "Your girls work, gangs do their missions and you get the weekly report. The game saves first; "
                     "hold Ctrl to skip the save.");
    SetButtonCallback(m_NextWeekId, [this]() { next_week(); });

    for (int i = 0; i < MAX_LIST_ROWS; ++i) {
        int id = AddButton("", "", "", 0, 0, 1, 1);
        GetButton(id)->SetLabel(" ", "b-brothel", EButtonStyle::NAV);
        HideWidget(id, true);
        SetButtonCallback(id, [this, i]() { select_building(i); });
        m_DropdownIds.push_back(id);
    }

    update_readouts();
    layout();
}

int cHud::nav_button(EHudSection section) const {
    for (const auto& item : m_Nav) {
        if (item.section == section) return item.id;
    }
    return -1;
}

void cHud::layout() {
    const cTheme& theme = window_manager().GetTheme();
    auto px = [&](int v) { return theme.ui_px(v); };
    const int width = GetGraphics().GetWidth();
    const int bar_h = theme.hud_height();
    SetPosition(0, 0, width, bar_h);
    const int control_h = px(CONTROL_H);
    const int control_y = (bar_h - control_h) / 2;
    const int pill_h = px(PILL_H);
    const int pill_y = (bar_h - pill_h) / 2;

    // the right group, from the right edge
    int right = width - px(EDGE);
    const int next_w = px(NEXT_WEEK_W);
    GetWidget(m_NextWeekId)->SetPosition(right - next_w, control_y, next_w, control_h);
    right -= next_w + px(GROUP_GAP);
    int week_w = m_Week->Wanted(theme);
    m_Week->SetPosition(right - week_w, pill_y, week_w, pill_h);
    right -= week_w + px(PILL_GAP);
    // leave room for a gold readout with a change, so the bar does not jump when it appears
    int gold_w = std::max(m_Gold->Wanted(theme), px(190));
    m_Gold->SetPosition(right - gold_w, pill_y, gold_w, pill_h);
    right -= gold_w + px(GROUP_GAP);

    // the left group: wordmark, navigation, divider, building
    cFont nav_font = GetGraphics().LoadFont(theme.ui_font(EFontWeight::SEMIBOLD), px(NAV_FONT));
    std::vector<int> label_w;
    int nav_total = 0;
    for (const auto& item : m_Nav) {
        int w = 0, h = 0;
        nav_font.GetSize(item.label, w, h);
        label_w.push_back(w);
        nav_total += w + px(NAV_ICON) + px(NAV_GAP) + 2 * px(NAV_PADDING);
    }
    const int wordmark_w = m_Wordmark ? m_Wordmark.GetWidth() + px(24) : 0;
    auto left_needed = [&](int nav, int selector, bool wordmark) {
        return px(EDGE) + (wordmark ? wordmark_w : 0) + nav + 2 * px(GROUP_GAP) + selector;
    };
    bool wordmark = true;
    int selector_w = px(SELECTOR_W);
    m_Compact = false;
    if (left_needed(nav_total, selector_w, true) > right) {
        m_Compact = true;
        nav_total = int(m_Nav.size()) * px(NAV_COMPACT_W);
    }
    if (left_needed(nav_total, selector_w, wordmark) > right) wordmark = false;
    if (left_needed(nav_total, selector_w, wordmark) > right) {
        selector_w = std::max(px(SELECTOR_MIN_W), right - left_needed(nav_total, 0, wordmark));
    }

    int x = px(EDGE);
    m_WordmarkX = wordmark ? x : -1;
    if (wordmark) x += wordmark_w;
    for (std::size_t i = 0; i < m_Nav.size(); ++i) {
        cButton* button = GetButton(m_Nav[i].id);
        int w = m_Compact ? px(NAV_COMPACT_W) : label_w[i] + px(NAV_ICON) + px(NAV_GAP) + 2 * px(NAV_PADDING);
        button->SetLabel(m_Compact ? "" : m_Nav[i].label, m_Nav[i].icon, EButtonStyle::NAV);
        // the tooltip names the page when the label is not shown
        SetWidgetTooltip(m_Nav[i].id, m_Compact ? m_Nav[i].label : m_Nav[i].tooltip,
                         m_Compact && std::string(m_Nav[i].label) != m_Nav[i].tooltip ? m_Nav[i].tooltip : "");
        button->SetPosition(x, 0, w, bar_h);
        x += w;
    }
    m_DividerX = {x + px(GROUP_GAP)};
    x += 2 * px(GROUP_GAP);
    GetWidget(m_BuildingId)->SetPosition(x, control_y, selector_w, control_h);

    // the building list opens below the selector
    m_DropdownRect = {x, bar_h + px(4), std::max(selector_w, px(LIST_MIN_W)), 0};
}

void cHud::update_readouts() {
    if (!has_game()) return;

    long long gold = g_Game->gold().ival();
    int week = (int)g_Game->get_weeks_played();
    if (week != m_SeenWeek) {
        if (m_SeenWeek >= 0 && week == m_SeenWeek + 1) {
            m_Delta = gold - m_WeekStartGold;
            m_HasDelta = true;
        } else {
            // a loaded or new game: the change is not known yet
            m_HasDelta = false;
        }
        m_SeenWeek = week;
        m_WeekStartGold = gold;
    }

    std::string gold_text = format_hud_gold(gold);
    std::string note;
    sColor note_color = GAIN;
    if (m_HasDelta && m_Delta != 0) {
        note = (m_Delta > 0 ? "+" : "") + format_hud_gold(m_Delta);
        note_color = m_Delta > 0 ? GAIN : LOSS;
    }
    if (gold_text + note != m_GoldText) {
        m_GoldText = gold_text + note;
        m_Gold->SetValue(gold_text, note, note_color);
    }

    std::string week_text = "Week " + std::to_string(week + 1);
    if (week_text != m_WeekText) {
        m_WeekText = week_text;
        m_Week->SetValue(week_text);
        const Date& date = g_Game->date();
        m_Week->SetTooltip(week_text, "Day " + std::to_string(date.day) + ", month " + std::to_string(date.month) +
                                      ", year " + std::to_string(date.year) + ".");
        layout();
    }

    cBuilding* active = window_manager().GetActiveBuilding();
    std::string building_text = active ? active->name() : std::string("No building");
    if (building_text != m_BuildingText) {
        m_BuildingText = building_text;
        GetButton(m_BuildingId)->SetLabel(building_text, "chevron-down", EButtonStyle::SECONDARY);
    }
}

void cHud::process() {
    update_readouts();

    cInterfaceWindow* screen = window_manager().GetWindow(false);
    EHudSection section = screen ? hud_section_of(screen->name()) : EHudSection::NONE;
    if (section != m_Section) {
        m_Section = section;
        for (const auto& item : m_Nav) {
            GetButton(item.id)->SetSelected(item.section == section);
        }
    }
    // a list that was opened on another screen closes
    if (m_DropdownOpen && screen != m_DropdownScreen) close_dropdown();
}

void cHud::Draw(const CGraphics& gfx) {
    const cTheme& theme = window_manager().GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme.ui_scale();
    const int bar_h = theme.hud_height();

    if (const cNineSlice& bar = kit.get("hud_bar")) {
        bar.Draw(0, 0, GetGraphics().GetWidth(), bar_h, scale);
    }
    if (m_Wordmark && m_WordmarkX >= 0) {
        m_Wordmark.DrawSurface(m_WordmarkX, (bar_h - m_Wordmark.GetHeight()) / 2);
    }
    if (const cNineSlice& divider = kit.get("hud_divider")) {
        int h = theme.ui_px(32);
        for (int x : m_DividerX) divider.Draw(x, (bar_h - h) / 2, std::max(1, theme.ui_px(2)), h, scale);
    }

    // the bar's widgets, then the open list above the screen
    for (auto& widget : m_Widgets) {
        if (std::find(m_DropdownIds.begin(), m_DropdownIds.end(), widget->get_id()) == m_DropdownIds.end())
            widget->Draw(gfx);
    }
    if (m_DropdownOpen) {
        if (const cNineSlice& shadow = kit.get("shadow_e2_r8")) {
            shadow.Draw(m_DropdownRect.x, m_DropdownRect.y, m_DropdownRect.w, m_DropdownRect.h, scale);
        }
        if (const cNineSlice& popover = kit.get("popover")) {
            popover.Draw(m_DropdownRect.x, m_DropdownRect.y, m_DropdownRect.w, m_DropdownRect.h, scale);
        }
        for (int id : m_DropdownIds) GetWidget(id)->Draw(gfx);
    }
}

bool cHud::WantsMouseAt(int x, int y) const {
    if (y >= 0 && y < m_Height) return true;
    if (m_DropdownOpen) {
        const SDL_Rect& r = m_DropdownRect;
        return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }
    return false;
}

void cHud::MouseClick(int x, int y, bool down) {
    // with the list open, a click anywhere else closes it
    if (m_DropdownOpen && down) {
        const SDL_Rect& r = m_DropdownRect;
        bool in_list = x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
        cUIWidget* selector = GetWidget(m_BuildingId);
        bool on_selector = selector && selector->IsOver(x, y);
        if (!in_list && !on_selector) {
            close_dropdown();
            return;
        }
    }
    cInterfaceWindow::MouseClick(x, y, down);
}

void cHud::OnKeyPress(SDL_Keysym keysym) {
    if (m_DropdownOpen) {
        // the list takes the keys while it is open; Escape closes it
        if (keysym.sym == SDLK_ESCAPE) close_dropdown();
        return;
    }
    cInterfaceWindow::OnKeyPress(keysym);
}

void cHud::open_dropdown() {
    if (!has_game()) return;
    const cTheme& theme = window_manager().GetTheme();
    auto& buildings = g_Game->buildings();
    int count = std::min(buildings.num_buildings(), MAX_LIST_ROWS);
    cBuilding* active = window_manager().GetActiveBuilding();
    const int row_h = theme.ui_px(LIST_ROW_H);
    const int pad = theme.ui_px(LIST_PAD);
    int y = m_DropdownRect.y + pad;
    for (int i = 0; i < MAX_LIST_ROWS; ++i) {
        int id = m_DropdownIds[i];
        if (i >= count) {
            HideWidget(id, true);
            continue;
        }
        const cBuilding& building = buildings.get_building(i);
        cButton* button = GetButton(id);
        button->SetLabel(building.name(), building_icon(building.type()), EButtonStyle::NAV);
        button->SetSelected(&building == active);
        button->SetPosition(m_DropdownRect.x + pad, y, m_DropdownRect.w - 2 * pad, row_h);
        HideWidget(id, false);
        y += row_h;
    }
    m_DropdownRect.h = y + pad - m_DropdownRect.y;
    m_DropdownOpen = true;
    m_DropdownScreen = window_manager().GetWindow(false);
}

void cHud::close_dropdown() {
    m_DropdownOpen = false;
    for (int id : m_DropdownIds) HideWidget(id, true);
}

void cHud::select_building(std::size_t index) {
    close_dropdown();
    if (!has_game() || index >= (std::size_t)g_Game->buildings().num_buildings()) return;
    auto& building = const_cast<cBuilding&>(g_Game->buildings().get_building((int)index));
    window_manager().SetActiveBuilding(&building);
    // the building and girl pages switch to the new building right away
    if (m_Section == EHudSection::BUILDINGS || m_Section == EHudSection::GIRLS) {
        go_to(m_Section);
    }
}

void cHud::go_to(EHudSection section) {
    close_dropdown();
    cWindowManager& wm = window_manager();
    wm.PopToWindow("Player's Office");
    switch (section) {
        case EHudSection::OFFICE:    break;
        case EHudSection::BUILDINGS: wm.push("Building Management"); break;
        case EHudSection::GIRLS:     wm.push("Building Management"); wm.push("Girl Management"); break;
        case EHudSection::GANGS:     wm.push("Gangs"); break;
        case EHudSection::DUNGEON:   wm.push("Dungeon"); break;
        case EHudSection::TOWN:      wm.push("Town"); break;
        case EHudSection::ITEMS:     wm.push("Item Management"); break;
        case EHudSection::NONE:      break;
    }
}

void cHud::next_week() {
    close_dropdown();
    if (!has_game()) return;
    cWindowManager& wm = window_manager();
    if (!wm.IsCtrlHeld()) AutoSaveGame();
    cInterfaceWindow* screen = wm.GetWindow(false);
    if (screen && screen->name() == "Turn Summary") {
        // the report shows the new week, as its own Next Week button does
        g_Game->NextWeek();
        screen->init(true);
        return;
    }
    // switch to the report first, so that the events of the new week show up there
    wm.push("Turn Summary");
    g_Game->NextWeek();
}
