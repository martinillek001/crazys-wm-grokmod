/*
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

#ifndef WM_TOWNLOTS_H
#define WM_TOWNLOTS_H

#include <set>
#include <string>
#include <vector>
#include "Constants.h"

/// Stage 3a: the lots of the town map on which buildings stand. A building remembers its lot (cBuilding::lot), so
/// that a brothel taken over from a rival stays where it stood. The names are the ones of town_map.xml.
namespace town_lots {
    /// The brothel street, in order: the player's first brothel stands on the first lot.
    const std::vector<std::string>& brothel_lots();

    /// The lots on which the rivals keep their brothels: the brothel street without the player's first brothel and
    /// without the last two lots, which hold the workshop and the school.
    const std::vector<std::string>& rival_lots();

    /// The lot a building of this type gets when nothing else says (an older save, a new game), given the lots that
    /// are taken; "" if none of its lots is free. A brothel takes the first free lot of the brothel street, the
    /// workshop and the school the last two, the other buildings their own lot.
    std::string default_lot(BuildingType type, const std::set<std::string>& taken);

    /// The building type of a save's building element, e.g. "Brothel" or "MovieStudio"; false if there is none.
    bool type_of_element(const std::string& element, BuildingType& type);

    /// A brothel on a lot of the brothel street: its rooms, how far it can grow and its picture.
    struct sBrothelLot {
        int Rooms;
        int MaxRooms;
        const char* Background;
    };
    sBrothelLot brothel_lot(const std::string& lot);

    /// Where a lot comes when Tab goes through the player's buildings: the brothel street first, the house last.
    int order_of(const std::string& lot);
}

#endif //WM_TOWNLOTS_H
