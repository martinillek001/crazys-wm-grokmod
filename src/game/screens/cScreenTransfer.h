/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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

#include <array>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

class cBuilding;

/// Moves girls between two buildings: one on each side with its girls, what is left of its rooms afterwards, and what a
/// girl leaves behind if she goes. Girls can also be dragged to the other side.
class cScreenTransfer : public cRmlScreen
{
public:
    enum Side { Left = 0, Right = 1 };

    cScreenTransfer();
    ~cScreenTransfer() override;

    void init(bool back) override;

    /// Shows a building at a side. If the other side has it, both change places.
    void show(int side, cBuilding* building);
    /// Moves the chosen girls of a side to the building on the other side, as many as there are free rooms.
    void move_girls(int from);

    // for tests
    cBuilding* building(int side) const { return m_Buildings[side]; }
    const std::set<std::uint64_t>& chosen(int side) const { return m_Chosen[side]; }
    int active_side() const { return m_Side; }

private:
    using sChip = screen_parts::sChip;
    using sStat = screen_parts::sStat;
    /// What it means if she goes.
    struct sNote { Rml::String text, tone, icon, tip; };
    struct sRow {
        int id = 0;                 ///< her place in the building
        Rml::String name, letters, day, night, note, note_tone, note_icon, note_tip;
        int face = 0;
        std::vector<sChip> chips;
        std::vector<sStat> stats;
        bool chosen = false;

        std::uint64_t girl = 0;
        bool slave = false, rests = false;
    };
    struct sTab { Rml::String label; int count = 0; };
    struct sPlace {
        Rml::String name, icon, girls, free, tone;
        bool on = false;
    };
    /// One side as the document shows it; the names are the same there.
    struct sSide {
        Rml::String name, icon, rooms, free, free_tone, after, after_free, after_tone;
        Rml::String search, sort, nobody;
        Rml::String move, move_to, move_not;
        int used = 0;               ///< of the rooms, in percent
        int tab = 0, num_chosen = 0;
        bool open = false, down = false;
        std::vector<sTab> tabs;
        std::vector<sRow> rows;
    };
    struct sView {
        std::vector<sSide> sides;
        std::vector<sPlace> places;
        int side = Left, dragging = -1;
        bool open = false;          ///< one of the lists of buildings
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void refresh();
    sRow read_girl(const sGirl& girl, int id) const;
    static sNote note_of(const sGirl& girl);
    void fill_side(int side);
    /// How many rooms both have after the move, and what the button says.
    void fill_outlook(int side);
    std::vector<sGirl*> chosen_girls(int side) const;
    void open_places(int side);
    void click_row(const cRmlPage::sAction& action);
    void choose(int side, int id, bool add = false);
    void step(int direction);
    void use_side(int side);

    sView m_View;
    std::array<cBuilding*, 2> m_Buildings{};
    std::array<std::set<std::uint64_t>, 2> m_Chosen;
    std::array<int, 2> m_Cursor{-1, -1};    ///< the girl from whom the arrow keys go on, by her place in the building
    int m_Side = Left;                      ///< the one the keys are for
};
