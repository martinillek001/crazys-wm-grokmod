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

#include "cMissionPicker.h"
#include <algorithm>
#include <cctype>
#include "interface/CGraphics.h"
#include "interface/cWindowManager.h"
#include "IGame.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cTariff.h"
#include "cRival.h"
#include "ArenaWatch.h"

namespace {
    // sizes in layout pixels
    constexpr int WIDTH = 660;
    constexpr int LIST_W = 340;
    constexpr int PAD = 12;
    constexpr int PANE_GAP = 18;
    constexpr int HEAD_H = 30;
    constexpr int ROW_H = 36;
    constexpr int FOOTER_H = 44;
    constexpr int EDGE = 8;

    struct sMissionInfo {
        int mission;
        const char* name;
        const char* icon;
    };
    struct sMissionGroup {
        const char* heading;
        std::vector<sMissionInfo> missions;
    };

    const std::vector<sMissionGroup>& mission_groups() {
        static const std::vector<sMissionGroup> groups{
                {"Protect", {{MISS_GUARDING, "Guarding", "security"},
                             {MISS_SPYGIRLS, "Spy on girls", "eye"},
                             {MISS_CAPTUREGIRL, "Recapture", "chain"},
                             {MISS_ESCORT, "Escort fighters", "walk"},
                             {MISS_SCOUT, "Scout the league", "search"}}},
                {"Raid and earn", {{MISS_EXTORTION, "Acquire territory", "flag"},
                                   {MISS_PETYTHEFT, "Petty theft", "coins"},
                                   {MISS_GRANDTHEFT, "Grand theft", "gold"},
                                   {MISS_HEIST, "Planned heist", "unlock"},
                                   {MISS_SABOTAGE, "Sabotage", "bolt"},
                                   {MISS_KIDNAPP, "Kidnapping", "girls"},
                                   {MISS_CATACOMBS, "Catacombs", "dungeon"}}},
                {"Build up", {{MISS_TRAINING, "Training", "train"},
                              {MISS_RECRUIT, "Recruiting", "user-check"},
                              {MISS_SERVICE, "Service", "fame"}}},
        };
        return groups;
    }

    bool contains(const SDL_Rect& r, int x, int y) {
        return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }
}

std::string gang_mission_choice_name(int mission) {
    for (const auto& group : mission_groups()) {
        for (const auto& info : group.missions) {
            if (info.mission == mission) return info.name;
        }
    }
    return gang_mission_short_name(mission);
}

std::vector<sMissionPickerRow> make_mission_picker_rows(const std::vector<const sGang*>& chosen) {
    std::vector<int> on_mission(MISS_COUNT, 0);
    for (const auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
        if (gang->m_MissionID >= 0 && gang->m_MissionID < MISS_COUNT) ++on_mission[gang->m_MissionID];
    }

    std::vector<sMissionPickerRow> rows;
    for (const auto& group : mission_groups()) {
        sMissionPickerRow heading;
        heading.heading = true;
        heading.text = group.heading;
        rows.push_back(std::move(heading));
        for (const auto& info : group.missions) {
            // without an arena these two mean nothing
            if ((info.mission == MISS_ESCORT || info.mission == MISS_SCOUT) && on_mission[info.mission] == 0 && !arena_watch::useful()) continue;
            sMissionPickerRow row;
            row.text = info.name;
            row.mission = info.mission;
            row.icon = info.icon;
            row.cost = g_Game->tariff().goon_mission_cost(info.mission);
            row.gangs = on_mission[info.mission];
            row.current = !chosen.empty() && std::all_of(chosen.begin(), chosen.end(), [&](const sGang* gang) {
                return gang && gang->m_MissionID == info.mission;
            });
            rows.push_back(std::move(row));
        }
    }
    return rows;
}

std::string gang_mission_notes(int mission) {
    auto& gangs = g_Game->gang_manager();
    switch (mission) {
        case MISS_EXTORTION:
        {
            // stage 3c: in the district picked on the town map
            const auto district = gangs.extortion_target();
            std::string note = "Each business under your control pays you every week. You control " +
                               std::to_string(gangs.GetNumBusinessExtorted()) + ". Your gangs extort " +
                               districts::in(district) + " (" + std::to_string(gangs.businesses(district)) + " of " +
                               std::to_string(districts::data(district).Businesses) +
                               " are yours); pick the district on the town map.";
            // stage 3a: at war, extortion takes the enemy's businesses first
            if (const cRival* enemy = g_Game->rivals().enemy()) {
                note += " At war, they take the businesses of " + enemy->m_Name + " there first.";
            }
            return note;
        }
        case MISS_SABOTAGE:
            if (const cRival* enemy = g_Game->rivals().enemy()) {
                return "You are at war with " + enemy->m_Name + ": they attack only " + enemy->m_Name +
                       ", and storm the brothel once its gangs are gone.";
            }
            return "They attack the rival with the most girls. Declare war on a rival on the town map to choose.";
        case MISS_HEIST:
        {
            const auto crew = gangs.gangs_on_mission(MISS_HEIST);
            const int target = gangs.heist().target();
            return gangs.heist().status() + " (" + heist::target_text(target) + ". Its guards: " +
                   heist::odds_text(crew, target, gangs.heist().when() == heist::EWhen::TOURNAMENT) + ".) All gangs on this mission strike together. Plan it with the "
                   "Plan heist button.";
        }
        case MISS_ESCORT:
        case MISS_SCOUT:
            return arena_watch::notes(mission);
        case MISS_CAPTUREGIRL:
        case MISS_KIDNAPP:
            return "They use nets to catch girls. You have " + std::to_string(gangs.GetNets()) + ".";
        case MISS_CATACOMBS:
            return "They use nets to catch girls (you have " + std::to_string(gangs.GetNets()) + "). They look for girls " +
                   std::to_string(gangs.Gang_Gets_Girls()) + "%, items " + std::to_string(gangs.Gang_Gets_Items()) +
                   "%, beasts " + std::to_string(gangs.Gang_Gets_Beast()) + "%, as set under Catacomb loot.";
        default:
            return {};
    }
}

// ---------------------------------------------------------------------------------------------------------------------

void cMissionPicker::Open(std::vector<const sGang*> gangs, const SDL_Rect& anchor, pick_fn on_pick) {
    m_Rows = make_mission_picker_rows(gangs);
    m_Chosen = (int)gangs.size();
    m_OnPick = std::move(on_pick);
    m_Anchor = anchor;
    m_Pressed = -1;
    m_PaneFor = -2;
    m_Open = true;

    // start on their mission
    m_Highlight = -1;
    for (int i = 0; i < (int)m_Rows.size() && m_Highlight < 0; ++i) {
        if (m_Rows[i].current) m_Highlight = i;
    }
    if (m_Highlight < 0) move_highlight(1);
    layout();
}

void cMissionPicker::Close() {
    m_Open = false;
    m_Rows.clear();
    m_Highlight = -1;
    m_Pressed = -1;
    m_PaneText = cSurface();
    m_PaneNotes = cSurface();
    m_PaneFor = -2;
}

int cMissionPicker::row_height(int index) const {
    return kit_px(m_Rows[index].heading ? HEAD_H : ROW_H);
}

void cMissionPicker::layout() {
    const CGraphics& gfx = window_manager().GetGraphics();
    const int screen_w = gfx.GetWidth();
    const int screen_h = gfx.GetHeight();
    const int top_limit = kit_theme().hud_height() + kit_px(EDGE);

    int content = 0;
    for (int i = 0; i < (int)m_Rows.size(); ++i) content += row_height(i);
    const int width = kit_px(WIDTH);
    const int height = std::min(kit_px(PAD) + content + kit_px(FOOTER_H), screen_h - top_limit - kit_px(EDGE));

    int x = std::max(kit_px(EDGE), std::min(m_Anchor.x, screen_w - kit_px(EDGE) - width));
    int y = m_Anchor.y + m_Anchor.h + kit_px(4);
    if (y + height > screen_h - kit_px(EDGE)) {
        int above = m_Anchor.y - kit_px(4) - height;
        y = above >= top_limit ? above : std::max(top_limit, screen_h - kit_px(EDGE) - height);
    }
    m_Rect = SDL_Rect{x, y, width, height};
}

SDL_Rect cMissionPicker::RowRect(int index) const {
    if (index < 0 || index >= (int)m_Rows.size()) return SDL_Rect{0, 0, 0, 0};
    int y = m_Rect.y + kit_px(PAD);
    for (int i = 0; i < index; ++i) y += row_height(i);
    return SDL_Rect{m_Rect.x + kit_px(PAD), y, kit_px(LIST_W) - kit_px(PAD) - kit_px(6), row_height(index)};
}

int cMissionPicker::row_at(int x, int y) const {
    for (int i = 0; i < (int)m_Rows.size(); ++i) {
        if (!m_Rows[i].heading && contains(RowRect(i), x, y)) return i;
    }
    return -1;
}

void cMissionPicker::move_highlight(int steps) {
    if (m_Rows.empty()) return;
    int count = (int)m_Rows.size();
    int index = m_Highlight;
    int dir = steps < 0 ? -1 : 1;
    int remaining = std::abs(steps);
    while (remaining > 0) {
        int next = index + dir;
        while (next >= 0 && next < count && m_Rows[next].heading) next += dir;
        if (next < 0 || next >= count) break;
        index = next;
        --remaining;
    }
    if (index >= 0 && index < count && !m_Rows[index].heading) m_Highlight = index;
}

void cMissionPicker::pick(int index) {
    if (index < 0 || index >= (int)m_Rows.size() || m_Rows[index].heading) return;
    const sMissionPickerRow row = m_Rows[index];
    auto on_pick = m_OnPick;
    Close();
    if (row.current) return;
    if (on_pick) on_pick(row.mission);
}

void cMissionPicker::update_pane() {
    if (m_PaneFor == m_Highlight) return;
    m_PaneFor = m_Highlight;
    m_PaneText = cSurface();
    m_PaneNotes = cSurface();
    if (m_Highlight < 0 || m_Highlight >= (int)m_Rows.size()) return;
    const int width = kit_px(WIDTH - LIST_W - PANE_GAP - PAD);
    const int mission = m_Rows[m_Highlight].mission;

    cFont& body = m_Paint.Font(EFontWeight::REGULAR, 15);
    body.SetColor(kit_color::TEXT_100);
    m_PaneText = body.RenderMultilineText(gang_mission_description(mission), width);

    std::string notes = gang_mission_notes(mission);
    if (!notes.empty()) {
        cFont& small = m_Paint.Font(EFontWeight::REGULAR, 13);
        small.SetColor(kit_color::TEXT_300);
        m_PaneNotes = small.RenderMultilineText(notes, width);
    }
}

void cMissionPicker::Draw() {
    if (!m_Open) return;
    m_Paint.BeginFrame();
    update_pane();
    const SDL_Rect& r = m_Rect;
    m_Paint.Panel(r, "shadow_e2_r8");
    m_Paint.Panel(r, "popover");

    cFont& heading_font = m_Paint.Font(EFontWeight::SEMIBOLD, 12);
    cFont& name_font = m_Paint.Font(EFontWeight::MEDIUM, 15);
    cFont& note_font = m_Paint.Font(EFontWeight::MEDIUM, 12);

    for (int i = 0; i < (int)m_Rows.size(); ++i) {
        const sMissionPickerRow& row = m_Rows[i];
        const SDL_Rect rect = RowRect(i);
        if (row.heading) {
            std::string caps = row.text;
            std::transform(caps.begin(), caps.end(), caps.begin(), [](unsigned char c) { return (char)std::toupper(c); });
            cSurface& text = m_Paint.Text(caps, heading_font, kit_color::TEXT_500);
            if (text) text.DrawSurface(rect.x + kit_px(8), rect.y + rect.h - kit_px(6) - text.GetHeight());
            continue;
        }
        const int mid = rect.y + rect.h / 2;
        if (i == m_Highlight) m_Paint.Panel(SDL_Rect{rect.x, rect.y + 1, rect.w, rect.h - 2}, "row_selected");
        int x = rect.x + kit_px(8);
        const int icon = kit_px(18);
        m_Paint.Icon(row.icon, x, mid - icon / 2, icon, row.current ? kit_color::BRASS : kit_color::TEXT_300);
        x += icon + kit_px(10);

        std::string note = std::to_string(row.cost) + " gold";
        if (row.gangs > 0) note = std::to_string(row.gangs) + (row.gangs == 1 ? " gang  \u00B7  " : " gangs  \u00B7  ") + note;
        const int note_w = m_Paint.Width(note, note_font);
        const int right = rect.x + rect.w - kit_px(8);
        m_Paint.DrawTextRightMid(note, note_font, kit_color::TEXT_300, right, mid);

        int name_room = right - note_w - kit_px(12) - x - (row.current ? kit_px(22) : 0);
        const std::string& name = m_Paint.Fit(row.text, name_font, std::max(0, name_room));
        x += m_Paint.DrawTextMid(name, name_font, row.current ? kit_color::BRASS : kit_color::TEXT_100, x, mid);
        if (row.current) m_Paint.Icon("check", x + kit_px(8), mid - kit_px(7), kit_px(14), kit_color::BRASS);
    }

    // the divider and the mission under the highlight
    const int pane_x = r.x + kit_px(LIST_W);
    const int footer_y = r.y + r.h - kit_px(FOOTER_H);
    m_Paint.Fill(SDL_Rect{pane_x, r.y + kit_px(PAD), std::max(1, kit_px(1)), footer_y - r.y - kit_px(PAD) - kit_px(4)},
                 kit_color::RULE);
    if (m_Highlight >= 0 && m_Highlight < (int)m_Rows.size()) {
        const sMissionPickerRow& row = m_Rows[m_Highlight];
        int x = pane_x + kit_px(PANE_GAP);
        int y = r.y + kit_px(PAD) + kit_px(6);
        const int big = kit_px(26);
        m_Paint.Icon(row.icon, x, y, big, kit_color::BRASS);
        cFont& title = m_Paint.Font(EFontWeight::SEMIBOLD, 20);
        m_Paint.DrawTextMid(row.text, title, kit_color::TEXT_100, x + big + kit_px(10), y + big / 2);
        y += big + kit_px(14);

        cFont& fact = m_Paint.Font(EFontWeight::MEDIUM, 14);
        std::string cost = std::to_string(row.cost) + " gold a week for each gang";
        m_Paint.DrawText(cost, fact, kit_color::BRASS, x, y);
        y += fact.GetFontLineSkip();
        if (m_Chosen > 1) {
            std::string total = "For the " + std::to_string(m_Chosen) + " chosen gangs: " +
                                std::to_string(row.cost * m_Chosen) + " gold a week";
            m_Paint.DrawText(total, fact, kit_color::TEXT_300, x, y);
            y += fact.GetFontLineSkip();
        }
        y += kit_px(10);
        if (m_PaneText) {
            m_PaneText.DrawSurface(x, y);
            y += m_PaneText.GetHeight() + kit_px(12);
        }
        if (m_PaneNotes) {
            m_Paint.Icon("info", x, y + kit_px(1), kit_px(14), kit_color::INFO);
            m_PaneNotes.DrawSurface(x + kit_px(20), y);
        }
    }

    // the keys
    m_Paint.Fill(SDL_Rect{r.x + kit_px(PAD), footer_y, r.w - 2 * kit_px(PAD), std::max(1, kit_px(1))}, kit_color::RULE);
    const int key_y = footer_y + (kit_px(FOOTER_H) - kit_px(20)) / 2;
    const int key_mid = key_y + kit_px(10);
    int kx = r.x + kit_px(PAD);
    const char* keys[3][2] = {{"\u2191 \u2193", "move"}, {"Enter", "choose"}, {"Esc", "close"}};
    for (auto& key : keys) {
        kx += m_Paint.DrawKey(key[0], kx, key_y) + kit_px(6);
        kx += m_Paint.DrawTextMid(key[1], note_font, kit_color::TEXT_300, kx, key_mid) + kit_px(16);
    }
}

bool cMissionPicker::HandleClick(int x, int y, bool down) {
    if (!m_Open) return false;
    if (!contains(m_Rect, x, y)) {
        if (down) Close();
        return false;
    }
    if (down) {
        m_Pressed = row_at(x, y);
        return true;
    }
    int row = row_at(x, y);
    if (row >= 0 && row == m_Pressed) pick(row);
    m_Pressed = -1;
    return true;
}

void cMissionPicker::HandleMouseMove(int x, int y) {
    if (!m_Open) return;
    int row = row_at(x, y);
    if (row >= 0) m_Highlight = row;
}

void cMissionPicker::HandleKey(const SDL_Keysym& key) {
    if (!m_Open) return;
    switch (key.sym) {
        case SDLK_ESCAPE:   Close(); return;
        case SDLK_UP:
        case SDLK_w:        move_highlight(-1); return;
        case SDLK_DOWN:
        case SDLK_s:        move_highlight(1); return;
        case SDLK_HOME:     move_highlight(-(int)m_Rows.size()); return;
        case SDLK_END:      move_highlight((int)m_Rows.size()); return;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:    pick(m_Highlight); return;
        default: return;
    }
}
