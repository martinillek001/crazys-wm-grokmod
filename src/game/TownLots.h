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

namespace establishment { enum class EClass : int; }

/// Stage 3a: the lots of the town map on which buildings stand. A building remembers its lot (cBuilding::lot), so
/// that a brothel taken over from a rival stays where it stood. The names are the ones of town_map.xml.
namespace town_lots {
    /// The brothel lots of the map, in order: the player's first brothel stands on the first (the Golden Rose), the
    /// rivals on the others. Stage 6b: the two further lots of Rose Street (brothel_6, brothel_7) are gone, since the
    /// town sells no brothels; only the save converter still knows them.
    const std::vector<std::string>& brothel_lots();

    /// The seven lots of the brothel street of stage 3a, the last two of which are gone (for the save converter).
    const std::vector<std::string>& stage_3a_brothel_lots();

    /// The lots on which the rivals keep their brothels. Stage 6b: one in each district but Rose Street: brothel_2 in
    /// Lower Town, brothel_3 in the Harbour, brothel_4 in the Market, brothel_5 in Upper Town.
    const std::vector<std::string>& rival_lots();

    /// Stage 6b: the class of a brothel on the lot, which fits its district: a salon in Upper Town, a townhouse in
    /// the Market, a dive anywhere else. A rival starts with it; the player's own brothels have the class he gives them.
    establishment::EClass class_of_lot(const std::string& lot);

    /// The lot a building of this type gets when nothing else says (an older save, a new game), given the lots that
    /// are taken; "" if none of its lots is free. A brothel takes the first free lot of the brothel street, every
    /// other building its own lot (stage 6b: the workshop and the school too, no longer the last two brothel lots).
    std::string default_lot(BuildingType type, const std::set<std::string>& taken);

    /// The building type of a save's building element, e.g. "Brothel" or "Theatre"; false if there is none.
    bool type_of_element(const std::string& element, BuildingType& type);

    /// A brothel on a lot of the brothel street: its rooms and its picture (also for the two lots that are gone). How
    /// far it can grow depends on its class (`establishment::max_rooms`).
    struct sBrothelLot {
        int Rooms;
        const char* Background;
    };
    sBrothelLot brothel_lot(const std::string& lot);

    /// Where a lot comes when Tab goes through the player's buildings: the brothel street first, the house last.
    int order_of(const std::string& lot);
}

#endif //WM_TOWNLOTS_H
