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
#ifndef WM_TOWNFEASTS_H
#define WM_TOWNFEASTS_H

#include <string>
#include <vector>

/// What the town celebrates this week. Nothing in the game depends on it: the living town shows it (cTownLife.h).
namespace town_feasts {
    struct sFeast {
        std::string Where;              ///< a lot of the town map, or a district: "player_house", "district_market"
        bool Fireworks = false;         ///< in the night, besides the lanterns
    };
    /// - the first week of the year: every district
    /// - the week of the big tournament: lanterns at its organiser; fireworks in the week after it
    /// - the parade of a winner (Parade.h): her district, as long as it brings guests; fireworks in the first week
    /// - a feast in the player's house last week (Feasts.h); without fireworks if it was for the poor
    std::vector<sFeast> this_week();
}

#endif
