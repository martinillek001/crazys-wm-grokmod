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
#include "utils/string.hpp"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cBuilding.h"
#include "InterfaceProcesses.h"
#include "WeekEnd.h"
#include "Audience.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cNineSlice.h"
#include "interface/cToast.h"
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
    constexpr int BELL_W = 40;
    constexpr int BADGE_H = 20;
    constexpr int BADGE_PAD = 6;
    constexpr int BADGE_FONT = 12;
    constexpr int LOG_W = 400;
    constexpr int LOG_PAD = 16;
    constexpr int LOG_HEADER_H = 48;
    constexpr int LOG_FOOTER_H = 34;
    constexpr int LOG_BOTTOM = 24;        // space between the log and the bottom of the screen
    constexpr int LOG_ROW_PAD = 10;
    constexpr int LOG_ICON = 20;
    constexpr int LOG_TEXT_X = 48;
    constexpr int LOG_STAMP_GAP = 12;
    constexpr int LOG_LINE_GAP = 2;
    constexpr int LOG_TEXT_LINES = 3;
    constexpr int LOG_HEADER_FONT = 15;
    constexpr int LOG_TITLE_FONT = 14;
    constexpr int LOG_TEXT_FONT = 13;
    constexpr int LOG_STAMP_FONT = 12;

    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor BG_900{0x14, 0x11, 0x1A};
    const sColor RULE{0x2E, 0x27, 0x36};

    bool has_game() {
        return g_Game && g_Game->buildings().num_buildings() > 0;
    }

    bool inside(const SDL_Rect& r, int x, int y) {
        return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    /// At most `max_lines` lines; if there were more, the last one ends with an ellipsis and still fits `width`.
    std::vector<std::string> limit_lines(std::vector<std::string> lines, std::size_t max_lines, const cFont& font,
                                         int width) {
        if (lines.size() <= max_lines) return lines;
        lines.resize(max_lines);
        std::string& last = lines.back();
        int w = 0, h = 0;
        font.GetSize(last + "\u2026", w, h);
        while (!last.empty() && w > width) {
            pop_utf8(last);
            font.GetSize(last + "\u2026", w, h);
        }
        while (!last.empty() && last.back() == ' ') last.pop_back();
        last += "\u2026";
        return lines;
    }
}

EHudSection hud_section_of(const std::string& name) {
    auto starts_with = [&](const char* prefix) { return name.rfind(prefix, 0) == 0; };
    if (name == "Player's Office" || name == "UserSettings") return EHudSection::OFFICE;
    if (starts_with("Girl Management") || name == "Girl Details" || name == "Transfer Screen" || name == "Gallery")
        return EHudSection::GIRLS;
    if (name == "Building Management" || name == "Building Setup" || name == "Repertoire")
        return EHudSection::BUILDINGS;
    if (name == "Gangs") return EHudSection::GANGS;
    if (name == "Dungeon") return EHudSection::DUNGEON;
    if (name == "Town" || name == "Slave Market" || name == "Prison")
        return EHudSection::TOWN;
    if (name == "Item Management") return EHudSection::ITEMS;
    return EHudSection::NONE;
}

const char* hud_building_icon(BuildingType type) {
    switch (type) {
        case BuildingType::BROTHEL: return "b-brothel";
        case BuildingType::THEATRE: return "b-studio";
        case BuildingType::CLINIC:  return "b-clinic";
        case BuildingType::ARENA:   return "b-arena";
        case BuildingType::CASINO:  return "b-centre";
        case BuildingType::HOUSE:   return "b-house";
        case BuildingType::FARM:    return "b-farm";
        case BuildingType::SCHOOL:  return "b-school";
        case BuildingType::WORKSHOP: return "b-workshop";
    }
    return "buildings";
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
    m_Wordmark = m_WordmarkFont->RenderText("VELVET CROWN");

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

    auto font = [&](EFontWeight weight, int size, const sColor& color) {
        auto result = std::make_unique<cFont>(gfx.LoadFont(theme.ui_font(weight), theme.ui_px(size)));
        result->SetColor(color);
        return result;
    };
    m_LogHeaderFont = font(EFontWeight::SEMIBOLD, LOG_HEADER_FONT, TEXT_100);
    m_LogTitleFont = font(EFontWeight::SEMIBOLD, LOG_TITLE_FONT, TEXT_100);
    m_LogTextFont = font(EFontWeight::REGULAR, LOG_TEXT_FONT, TEXT_300);
    m_LogStampFont = font(EFontWeight::MEDIUM, LOG_STAMP_FONT, TEXT_300);
    m_BadgeFont = font(EFontWeight::SEMIBOLD, BADGE_FONT, BG_900);

    auto gold = std::make_unique<cHudReadout>(this, (int)NumWidgets(), "coins");
    gold->SetFonts(theme, gfx);
    gold->SetTooltip("Gold", "The gold you have now. The coloured number is the change over the last week.");
    m_Gold = gold.get();
    AddWidget(std::move(gold));

    auto week = std::make_unique<cHudReadout>(this, (int)NumWidgets(), "week");
    week->SetFonts(theme, gfx);
    m_Week = week.get();
    AddWidget(std::move(week));

    m_BellId = AddButton("", "", "", 0, 0, 1, 1);
    GetButton(m_BellId)->SetLabel("", "bell", EButtonStyle::GHOST);
    SetWidgetTooltip(m_BellId, "Messages", "The short messages of the game, newest first, so you can read them "
                                           "again after they are gone from the corner.");
    SetButtonCallback(m_BellId, [this]() {
        if (m_LogOpen) close_log(); else open_log();
    });

    m_GuestsId = AddButton("", "", "", 0, 0, 1, 1);
    GetButton(m_GuestsId)->SetLabel("", "talk", EButtonStyle::SECONDARY);
    HideWidget(m_GuestsId, true);
    SetButtonCallback(m_GuestsId, [this]() {
        close_dropdown();
        close_log();
        if (has_game()) receive_guests();
    });

    m_NextWeekId = AddButton("", "", "", 0, 0, 1, 1);
    GetButton(m_NextWeekId)->SetLabel("Next Week", "next-week", EButtonStyle::PRIMARY);
    SetButtonHotKey(m_NextWeekId, SDLK_N);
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

    // the log tells in which week a message came
    root->SetToastStamp([]() {
        return has_game() ? "Week " + std::to_string(g_Game->get_weeks_played() + 1) : std::string{};
    });

    update_readouts();
    update_badge();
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
    const int bell_w = px(BELL_W);
    GetWidget(m_BellId)->SetPosition(right - bell_w, control_y, bell_w, control_h);
    right -= bell_w + px(PILL_GAP);
    if (!m_GuestsText.empty()) {
        GetWidget(m_GuestsId)->SetPosition(right - bell_w, control_y, bell_w, control_h);
        right -= bell_w + px(PILL_GAP);
    }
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
    if (m_LogOpen) layout_log();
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

    // who waits in the house; the button is only there when somebody does
    const std::string guests = waiting_guests();
    if (guests != m_GuestsText) {
        m_GuestsText = guests;
        const auto count = g_Game->audiences().waiting().size();
        m_GuestsBadge = guests.empty() ? cSurface{} : m_BadgeFont->RenderText(std::to_string(count));
        SetWidgetTooltip(m_GuestsId, count == 1 ? "A guest in your house" : "Guests in your house",
                         guests + ". Click to receive " + (count == 1 ? "the guest" : "them") + " before the week ends.");
        HideWidget(m_GuestsId, guests.empty());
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
    if (m_LogOpen && screen != m_LogScreen) close_log();

    // messages that come while the log is open show up in it right away, and count as read
    if (m_LogOpen && window_manager().GetToastLog().version() != m_LogVersion) {
        int unread = (int)window_manager().GetToastLog().unread();
        window_manager().MarkToastsRead();
        window_manager().DismissToasts();
        m_LogFresh += unread;
        build_log();
        layout_log();
    }
    update_badge();
}

void cHud::update_badge() {
    std::size_t unread = window_manager().GetToastLog().unread();
    std::string text = unread == 0 ? std::string{} : unread > 9 ? std::string("9+") : std::to_string(unread);
    if (text == m_BadgeText) return;
    m_BadgeText = text;
    m_Badge = (m_BadgeFont && !text.empty()) ? m_BadgeFont->RenderText(text) : cSurface{};
    SetWidgetTooltip(m_BellId, "Messages", text.empty() ?
            "The short messages of the game, newest first, so you can read them again after they are gone from "
            "the corner." :
            std::to_string(unread) + (unread == 1 ? " new message." : " new messages.") + " Click to read them.");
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
    // a pill with a number on the top right of a button's icon
    auto draw_badge = [&](int button, const cSurface& number) {
        if (!number) return;
        const cUIWidget* widget = GetWidget(button);
        int h = theme.ui_px(BADGE_H);
        int w = std::max(h, number.GetWidth() + 2 * theme.ui_px(BADGE_PAD));
        int x = widget->GetXPos() + widget->GetWidth() / 2 + theme.ui_px(1);
        int y = widget->GetYPos() + theme.ui_px(1);
        if (const cNineSlice& badge = kit.get("badge_count")) badge.Draw(x, y, w, h, scale);
        number.DrawSurface(x + (w - number.GetWidth()) / 2, y + (h - number.GetHeight()) / 2);
    };
    draw_badge(m_BellId, m_Badge);
    draw_badge(m_GuestsId, m_GuestsBadge);
    if (m_LogOpen) draw_log(gfx);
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
    if (m_DropdownOpen && inside(m_DropdownRect, x, y)) return true;
    if (m_LogOpen && inside(m_LogRect, x, y)) return true;
    return false;
}

bool cHud::close_popups_outside(int x, int y) {
    bool closed = false;
    if (m_DropdownOpen && !inside(m_DropdownRect, x, y) && !GetWidget(m_BuildingId)->IsOver(x, y)) {
        close_dropdown();
        closed = true;
    }
    if (m_LogOpen && !inside(m_LogRect, x, y) && !GetWidget(m_BellId)->IsOver(x, y)) {
        close_log();
        closed = true;
    }
    return closed;
}

void cHud::MouseClick(int x, int y, bool down) {
    // with the list or the log open, a click anywhere else closes it; on the bar, the click also does its job
    if (down && close_popups_outside(x, y) && !(y >= 0 && y < m_Height)) return;
    cInterfaceWindow::MouseClick(x, y, down);
}

void cHud::MouseWheel(int x, int y, bool down) {
    if (m_LogOpen && inside(m_LogRect, x, y)) {
        scroll_log(down ? 1 : -1);
        return;
    }
    cInterfaceWindow::MouseWheel(x, y, down);
}

void cHud::OnKeyPress(sKeyPress keysym) {
    if (m_DropdownOpen) {
        // the list takes the keys while it is open; Escape closes it
        if (keysym.sym == SDLK_ESCAPE) close_dropdown();
        return;
    }
    if (m_LogOpen) {
        switch (keysym.sym) {
            case SDLK_ESCAPE:   close_log(); break;
            case SDLK_UP:       scroll_log(-1); break;
            case SDLK_DOWN:     scroll_log(1); break;
            case SDLK_PAGEUP:   scroll_log(-std::max(1, m_LogShown)); break;
            case SDLK_PAGEDOWN: scroll_log(std::max(1, m_LogShown)); break;
            case SDLK_HOME:     scroll_log(-(int)m_LogRows.size()); break;
            case SDLK_END:      scroll_log((int)m_LogRows.size()); break;
            default: break;
        }
        return;
    }
    cInterfaceWindow::OnKeyPress(keysym);
}

void cHud::open_dropdown() {
    if (!has_game()) return;
    close_log();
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
        button->SetLabel(building.name(), hud_building_icon(building.type()), EButtonStyle::NAV);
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
    close_log();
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
    close_log();
    if (!has_game()) return;
    end_week();
}

// ---------------------------------------------------------------------------------------------------------------------
//  the message log
// ---------------------------------------------------------------------------------------------------------------------

void cHud::open_log() {
    close_dropdown();
    cWindowManager& wm = window_manager();
    m_LogFresh = (int)wm.GetToastLog().unread();
    wm.MarkToastsRead();
    // they are all in the log, and would cover it in the corner
    wm.DismissToasts();
    m_LogScroll = 0;
    m_LogOpen = true;
    m_LogScreen = wm.GetWindow(false);
    build_log();
    layout_log();
    update_badge();
}

void cHud::close_log() {
    m_LogOpen = false;
    m_LogRows.clear();
    m_LogRect = {0, 0, 0, 0};
}

void cHud::build_log() {
    const cTheme& theme = window_manager().GetTheme();
    auto px = [&](int v) { return theme.ui_px(v); };
    const cToastLog& log = window_manager().GetToastLog();
    m_LogVersion = log.version();
    m_LogRows.clear();
    m_LogFresh = std::min(m_LogFresh, (int)log.entries().size());

    const int text_x = px(LOG_TEXT_X);
    const int text_w = px(LOG_W) - text_x - px(LOG_PAD);
    const std::string* last_stamp = nullptr;
    for (const auto& entry : log.entries()) {
        sLogRow row;
        row.icon = toast_icon(entry.toast.kind);
        row.icon_color = toast_color(entry.toast.kind);
        int y = px(LOG_ROW_PAD);

        // the week shows where it changes and on the top row, not on every row
        row.new_stamp = !last_stamp || *last_stamp != entry.stamp;
        last_stamp = &entry.stamp;
        cSurface stamp = entry.stamp.empty() ? cSurface{} : m_LogStampFont->RenderText(entry.stamp);
        int title_w = text_w - (stamp ? stamp.GetWidth() + px(LOG_STAMP_GAP) : 0);
        std::string title = entry.toast.title;
        if (entry.count > 1) title += "  \u00D7" + std::to_string(entry.count);
        auto title_lines = limit_lines(m_LogTitleFont->break_lines(title, title_w), 2, *m_LogTitleFont, title_w);
        if (stamp) {
            int line_h = m_LogTitleFont->GetFontLineSkip();
            int x = px(LOG_W) - px(LOG_PAD) - stamp.GetWidth();
            int stamp_y = y + (line_h - stamp.GetHeight()) / 2;
            row.stamp = {std::move(stamp), x, stamp_y};
        }
        for (const auto& line : title_lines) {
            if (!line.empty()) {
                if (cSurface rendered = m_LogTitleFont->RenderText(line)) row.pieces.push_back({std::move(rendered), text_x, y});
            }
            y += m_LogTitleFont->GetFontLineSkip();
        }
        if (!entry.toast.text.empty()) {
            y += px(LOG_LINE_GAP);
            auto lines = limit_lines(m_LogTextFont->break_lines(entry.toast.text, text_w), LOG_TEXT_LINES,
                                     *m_LogTextFont, text_w);
            for (const auto& line : lines) {
                if (!line.empty()) {
                    if (cSurface rendered = m_LogTextFont->RenderText(line)) row.pieces.push_back({std::move(rendered), text_x, y});
                }
                y += m_LogTextFont->GetFontLineSkip();
            }
        }
        row.height = y + px(LOG_ROW_PAD);
        m_LogRows.push_back(std::move(row));
    }

    m_LogHeader = m_LogHeaderFont->RenderText("Messages");
    if (m_LogFresh > 0) {
        m_LogStampFont->SetColor(BRASS);
        m_LogHeaderNote = m_LogStampFont->RenderText(std::to_string(m_LogFresh) + " new");
        m_LogStampFont->SetColor(TEXT_300);
    } else {
        m_LogHeaderNote = m_LogRows.empty() ? cSurface{} : m_LogStampFont->RenderText("Newest first");
    }
    if (m_LogRows.empty()) {
        // the empty log says what it is for
        sLogRow row;
        row.icon = "bell";
        row.icon_color = TEXT_300;
        int y = px(LOG_ROW_PAD);
        if (cSurface rendered = m_LogTitleFont->RenderText("No messages yet")) row.pieces.push_back({std::move(rendered), text_x, y});
        y += m_LogTitleFont->GetFontLineSkip() + px(LOG_LINE_GAP);
        for (const auto& line : m_LogTextFont->break_lines("Short messages that show in the bottom right corner stay "
                                                           "here, so you can read them again.", text_w)) {
            if (cSurface rendered = m_LogTextFont->RenderText(line)) row.pieces.push_back({std::move(rendered), text_x, y});
            y += m_LogTextFont->GetFontLineSkip();
        }
        row.height = y + px(LOG_ROW_PAD);
        m_LogRows.push_back(std::move(row));
    }
}

void cHud::layout_log() {
    const cTheme& theme = window_manager().GetTheme();
    auto px = [&](int v) { return theme.ui_px(v); };
    const int screen_w = GetGraphics().GetWidth();
    const int screen_h = GetGraphics().GetHeight();
    const cUIWidget* bell = GetWidget(m_BellId);

    const int width = px(LOG_W);
    int x = bell->GetXPos() + bell->GetWidth() - width;
    x = std::max(px(8), std::min(x, screen_w - px(8) - width));
    const int top = theme.hud_height() + px(4);
    const int max_h = std::max(px(160), screen_h - top - px(LOG_BOTTOM));

    int total = 0;
    for (const auto& row : m_LogRows) total += row.height;
    const int frame = px(LOG_HEADER_H) + px(LOG_PAD) / 2;
    const bool scrolls = frame + total > max_h;
    const int room = max_h - frame - (scrolls ? px(LOG_FOOTER_H) : 0);

    // the last scroll position shows the oldest message at the bottom
    int max_scroll = (int)m_LogRows.size() - 1;
    for (int used = 0; max_scroll >= 0; --max_scroll) {
        used += m_LogRows[max_scroll].height;
        if (used > room) {
            ++max_scroll;
            break;
        }
    }
    max_scroll = std::max(0, std::min(max_scroll, (int)m_LogRows.size() - 1));
    m_LogScroll = std::max(0, std::min(m_LogScroll, max_scroll));

    int used = 0;
    m_LogShown = 0;
    for (std::size_t i = m_LogScroll; i < m_LogRows.size(); ++i) {
        if (m_LogShown > 0 && used + m_LogRows[i].height > room) break;
        used += m_LogRows[i].height;
        ++m_LogShown;
    }
    m_LogMore = m_LogScroll + m_LogShown < (int)m_LogRows.size();

    int height = scrolls ? max_h : frame + total;
    m_LogRect = {x, top, width, height};
    m_LogLine = GetGraphics().CreateSurface(width - 2 * px(LOG_PAD), std::max(1, px(1)), RULE);
    if (scrolls) {
        std::string footer = m_LogMore ? "Scroll for older messages" : "Oldest message";
        m_LogFooter = m_LogStampFont->RenderText(footer);
    } else {
        m_LogFooter = cSurface{};
    }
}

void cHud::scroll_log(int by) {
    if (!m_LogOpen) return;
    m_LogScroll = std::max(0, m_LogScroll + by);
    layout_log();
}

void cHud::draw_log(const CGraphics& gfx) {
    const cTheme& theme = window_manager().GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    auto px = [&](int v) { return theme.ui_px(v); };
    const float scale = theme.ui_scale();
    const SDL_Rect& r = m_LogRect;

    if (const cNineSlice& shadow = kit.get("shadow_e2_r8")) shadow.Draw(r.x, r.y, r.w, r.h, scale);
    if (const cNineSlice& popover = kit.get("popover")) popover.Draw(r.x, r.y, r.w, r.h, scale);

    const int header_h = px(LOG_HEADER_H);
    if (m_LogHeader) m_LogHeader.DrawSurface(r.x + px(LOG_PAD), r.y + (header_h - m_LogHeader.GetHeight()) / 2);
    if (m_LogHeaderNote) {
        m_LogHeaderNote.DrawSurface(r.x + r.w - px(LOG_PAD) - m_LogHeaderNote.GetWidth(),
                                    r.y + (header_h - m_LogHeaderNote.GetHeight()) / 2);
    }
    if (m_LogLine) m_LogLine.DrawSurface(r.x + px(LOG_PAD), r.y + header_h - 1);

    const cNineSlice& fresh = kit.get("row_hover");
    const int icon = px(LOG_ICON);
    const int first_line = m_LogTitleFont->GetFontLineSkip();
    int y = r.y + header_h;
    for (int i = m_LogScroll; i < m_LogScroll + m_LogShown; ++i) {
        const sLogRow& row = m_LogRows[i];
        // the messages that came since the log was last opened stand out a little
        if (i < m_LogFresh && fresh) fresh.Draw(r.x + px(6), y + px(2), r.w - px(12), row.height - px(4), scale);
        if (const cSurface& surface = kit.icon(row.icon)) {
            surface.DrawTinted(r.x + px(LOG_PAD), y + px(LOG_ROW_PAD) + (first_line - icon) / 2, icon, icon,
                               row.icon_color);
        }
        for (const auto& piece : row.pieces) piece.surface.DrawSurface(r.x + piece.x, y + piece.y);
        if (row.stamp.surface && (row.new_stamp || i == m_LogScroll)) {
            row.stamp.surface.DrawSurface(r.x + row.stamp.x, y + row.stamp.y);
        }
        y += row.height;
        if (i + 1 < m_LogScroll + m_LogShown && m_LogLine) m_LogLine.DrawSurface(r.x + px(LOG_PAD), y);
    }

    if (m_LogFooter) {
        const int footer_h = px(LOG_FOOTER_H);
        int footer_y = r.y + r.h - px(LOG_PAD) / 2 - footer_h;
        if (m_LogLine) m_LogLine.DrawSurface(r.x + px(LOG_PAD), footer_y);
        int text_x = r.x + (r.w - m_LogFooter.GetWidth()) / 2;
        m_LogFooter.DrawSurface(text_x, footer_y + (footer_h - m_LogFooter.GetHeight()) / 2);
        if (m_LogMore) {
            if (const cSurface& chevron = kit.icon("chevron-down")) {
                int size = px(16);
                chevron.DrawTinted(text_x - size - px(6), footer_y + (footer_h - size) / 2, size, size, TEXT_300);
            }
        }
    }
}
