/*
 * Copyright 2023, The Pink Petal Development Team.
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

#ifndef WM_CDESTINATIONROW_H
#define WM_CDESTINATIONROW_H

#include <memory>
#include <string>
#include <vector>
#include "Constants.h"

class cBuilding;
class cInterfaceWindowXML;
class cKitPainter;

/*!
 * \brief The "send to" buttons of the slave market and the dungeon: one per building the player owns, with its name
 * and icon, and on the slave market the dungeon too.
 * \details The chosen one is highlighted. The buttons are laid out from left to right, starting where the first one is
 * in the XML, and go on in a second row if they do not fit before `right`.
 */
class cDestinationRow {
public:
    cDestinationRow();
    ~cDestinationRow();

    struct sEntry {
        int id;
        BuildingType type;
        int index;              ///< e.g. the second brothel is 1
    };

    /// The buttons named Brothel0 to Brothel6, House, Clinic, Studio, Arena, Casino and Farm, and Dungeon if it exists.
    void add_buttons(cInterfaceWindowXML& screen);
    const std::vector<sEntry>& entries() const { return m_Entries; }
    int dungeon_button() const { return m_Dungeon; }
    /// The building of a button, or nullptr if the player does not have it.
    static cBuilding* building(const sEntry& entry);

    /// Labels the buttons, hides those of buildings the player does not own, highlights `target` (nullptr: the
    /// dungeon) and lays them out up to the x coordinate `right`.
    void update(cInterfaceWindowXML& screen, const cBuilding* target, int right);

    /// "The Golden Rose: 3 free rooms", "The Golden Rose is full" or, for the dungeon, "No room limit".
    static std::string rooms_text(const cBuilding* target);

private:
    std::vector<sEntry> m_Entries;
    int m_Dungeon = -1;
    int m_Left = -1;
    int m_Top = -1;
    std::unique_ptr<cKitPainter> m_Paint;
};

#endif //WM_CDESTINATIONROW_H
