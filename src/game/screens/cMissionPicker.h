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

#ifndef WM_CMISSIONPICKER_H
#define WM_CMISSIONPICKER_H

#include <functional>
#include <string>
#include <vector>
#include "interface/KeyPress.h"
#include <SDL3/SDL_rect.h>
#include "cKitPainter.h"

struct sGang;

/// The missions the gangs screen offers, in the order of the old mission list (their ids).
constexpr int GANG_MISSION_CHOICES = 12;
/// The name of a mission in the picker and the gangs table, e.g. "Acquire territory".
std::string gang_mission_choice_name(int mission);

/// A line of the mission picker: a group heading or a mission.
struct sMissionPickerRow {
    bool heading = false;
    std::string text;       ///< the heading, or the name of the mission
    int mission = -1;
    std::string icon;
    int cost = 0;           ///< gold a week for one gang
    int gangs = 0;          ///< your gangs on this mission now
    bool current = false;   ///< all the chosen gangs are on it
};

/// The rows of the picker for the chosen gangs, grouped: protect, raid and earn, build up.
std::vector<sMissionPickerRow> make_mission_picker_rows(const std::vector<const sGang*>& chosen);

/// What the picker says about a mission besides its description: nets, loot, businesses.
std::string gang_mission_notes(int mission);

/*!
 * \brief The list that opens from the mission cell of the gangs table: pick a mission for one or more gangs in one
 * click.
 * \details It shows each mission with its weekly cost and how many of your gangs are on it, and the description of the
 * mission under the mouse. It changes nothing itself: picking calls back the screen, which sets the mission the same
 * way as the old mission list.
 */
class cMissionPicker {
public:
    using pick_fn = std::function<void(int mission)>;

    void Open(std::vector<const sGang*> gangs, const SDL_Rect& anchor, pick_fn on_pick);
    void Close();
    bool IsOpen() const { return m_Open; }

    void Draw();
    /// Clicks inside are used. A press outside closes the picker and returns false, so that the screen can use it.
    bool HandleClick(int x, int y, bool down);
    void HandleMouseMove(int x, int y);
    void HandleKey(const sKeyPress& key);

    // for tests
    const SDL_Rect& Rect() const { return m_Rect; }
    const std::vector<sMissionPickerRow>& Rows() const { return m_Rows; }
    /// The row that Enter picks, -1 for none.
    int Highlighted() const { return m_Highlight; }
    /// Where the row is on the screen.
    SDL_Rect RowRect(int index) const;

private:
    void layout();
    void move_highlight(int steps);
    void pick(int index);
    int row_at(int x, int y) const;
    int row_height(int index) const;
    void update_pane();

    bool m_Open = false;
    int m_Chosen = 0;
    std::vector<sMissionPickerRow> m_Rows;
    pick_fn m_OnPick;
    SDL_Rect m_Anchor{0, 0, 0, 0};
    SDL_Rect m_Rect{0, 0, 0, 0};
    int m_Highlight = -1;
    int m_Pressed = -1;

    cSurface m_PaneText;
    cSurface m_PaneNotes;
    int m_PaneFor = -2;
    cKitPainter m_Paint;
};

#endif //WM_CMISSIONPICKER_H
