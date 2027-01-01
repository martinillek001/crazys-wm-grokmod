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

#pragma once

#include <memory>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "ScreenBase.h"

class cRowDrag;
class cBuilding;

/*!
 * \brief Moves girls between two buildings: a building and its girls on each side, the same columns on both, and
 * Move buttons (or dragging girls to the other side) in the middle, with what the colours of the rows mean.
 */
class cScreenTransfer : public screens::cTransferGirlsBase
{
public:
    cScreenTransfer();
    ~cScreenTransfer() override;

    void init(bool back) override;
    int checkjobcolor(const sGirl& temp);

    cBuilding * getBuilding(int index) const;

    enum Side {
        Left = 0,
        Right = 1
    };
    void select_brothel(Side side, int selected);
    /// Moves the selected girls of a side to the building on the other side, as many as there are free rooms.
    void move_girls(Side from);

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;

    // for tests
    /// The index of a building in the building lists (see getBuilding), or -1.
    int building_index(const cBuilding* building) const;
    int building(Side side) const { return side == Left ? leftBrothel : rightBrothel; }
    int girl_list_id(Side side) const { return side == Left ? m_ListLeft_id : m_ListRight_id; }
    int building_list_id(Side side) const { return side == Left ? m_BrothelLeft_id : m_BrothelRight_id; }
    bool dragging() const;
    /// The button that moves the selected girls away from a side.
    int move_button(Side from) const { return from == Left ? m_ShiftRight_id : m_ShiftLeft_id; }
    int legend_id() const { return m_Legend_id; }

private:
    void setup_callbacks() override;
    /// The heading over the girls of a side, and whether the Move buttons can be used.
    void update_headings();
    void fill_buildings(int list_id);
    SDL_Rect drop_area(Side side);
    void draw_legend();

    int leftBrothel = -1;
    int rightBrothel = -1;
    /// The girls in the lists, by row id, so that the right ones move whichever way the lists are sorted.
    std::vector<sGirl*> m_LeftGirls;
    std::vector<sGirl*> m_RightGirls;
    std::unique_ptr<cRowDrag> m_Drag;
};
