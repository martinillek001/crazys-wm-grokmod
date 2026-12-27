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

#ifndef WM_BUILDINGLINKS_H
#define WM_BUILDINGLINKS_H

#include <string>
#include "Constants.h"

class cBuilding;

/*!
 * What the buildings give each other (stage 3 of the changes to the buildings, December 2026), for the cards of the town
 * map: before the player buys one, whom it helps, who works there and what it earns, and later what it gave last week.
 */
namespace links {
    struct sOutline {
        const char* Gives;      ///< what it gives the other buildings
        const char* Needs;      ///< who works there
        /// What eight girls earn there in a week, from average ones to excellent ones, as measured over many games; a
        /// building below 0 costs that much. 0 and 0 where it makes no sense.
        int Low, High;
    };
    const sOutline& outline(BuildingType type);
    /// "900 to 2,300", "costs 100 to 300"
    std::string earns_text(const sOutline& outline);

    /// Whether the district of its lot changes the guests. Only the brothels have guests of their district; the whole town
    /// comes to the casino, the theatre and the arena.
    bool town_guests(BuildingType type);

    /// What it gave your other buildings last week, or what they gave a brothel, in a sentence or two. If it was nothing,
    /// what it could give. Empty for a building nobody works in yet.
    std::string last_week(const cBuilding& building);
}

#endif //WM_BUILDINGLINKS_H
