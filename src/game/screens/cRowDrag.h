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

#ifndef WM_CROWDRAG_H
#define WM_CROWDRAG_H

#include <string>
#include <SDL3/SDL_rect.h>

class IListBox;
class cUIWidget;

/*!
 * \brief Rows dragged from a list on one side of a screen to the other side, where letting go moves them (like the
 * screen's Move button).
 * \details A press on a row may start a drag; it becomes one once the mouse has moved a little, so that a click stays
 * a click. Lists select rows when the mouse is let go, so on a drop the screen selects the dragged row with
 * SelectDragged (unless it is one of several selected rows: then all of them move).
 */
class cRowDrag {
public:
    /// A press at (x, y): if it is on a row of `list`, a drag from `side` may start.
    void Press(IListBox* list, int side, int x, int y);
    /// A press at (x, y) on something that is not a list row, such as a card: a drag of `row` from `side` may start.
    void Start(int side, int row, int x, int y);
    /// The mouse moved.
    void Move(int x, int y);
    /// Forgets the drag.
    void Cancel();

    struct sDrop {
        int side = -1;          ///< the side it came from, -1 for none
        int row = -1;           ///< the row (its id) that was pressed
        bool active = false;    ///< the mouse moved far enough: a drag, not a click
    };
    /// The mouse was let go: what was dragged, if anything. Forgets the drag.
    sDrop Release();

    bool Active() const { return m_Active && m_Side >= 0; }
    int Side() const { return m_Side; }
    int Row() const { return m_Row; }
    int X() const { return m_X; }
    int Y() const { return m_Y; }

    /// Draws the place to drop on, highlighted if the mouse is over it, and a label at the mouse: what moves, and
    /// what letting go does.
    void Draw(const SDL_Rect& target, bool over, const std::string& what, const std::string& hint) const;

    static bool Contains(const SDL_Rect& r, int x, int y);
    /// The rectangle around two widgets (either may be nullptr).
    static SDL_Rect Around(const cUIWidget* a, const cUIWidget* b);
    /// How many rows a drag of `row` moves: all selected rows if it is one of them, else just it.
    static int Moving(IListBox& list, int row);
    /// Makes sure that the dragged row moves: selects it alone, unless it is one of the selected rows.
    static void SelectDragged(IListBox& list, int row);

private:
    int m_Side = -1;
    int m_Row = -1;
    int m_StartX = 0;
    int m_StartY = 0;
    int m_X = 0;
    int m_Y = 0;
    bool m_Active = false;
};

#endif //WM_CROWDRAG_H
