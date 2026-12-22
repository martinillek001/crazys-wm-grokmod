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

#ifndef WM_RULE_H
#define WM_RULE_H

#include <array>
#include <string>
#include <vector>
#include "Districts.h"

class cBuilding;

/*!
 * Stage 5d: how far the player is from ruling the town (the office's "Rule of the town"). The game has no victory
 * screen (a sandbox, as decided); no new rival comes (decision 4), so a town without rivals stays the player's.
 *
 * The gauge: the districts in which he holds the majority (of 4), the rivals he has beaten (taken their brothels),
 * his tributaries and allies, and the brothels he took and their classes. For each district it says what is missing:
 * "Market: 31 of 80, a majority needs 41; Severed Swords holds the most (38)".
 */
namespace rule {
    /// The districts in which the player holds the majority.
    int districts_held();
    /// The player's brothels taken from rivals (bought or stormed): those on the rivals' lots.
    std::vector<const cBuilding*> taken_brothels();
    /// The rivals beaten (as many as the brothels taken) and those left.
    int rivals_beaten();
    int rivals_left();
    /// The rivals that pay the player tribute, and his allies.
    int tributaries();
    int allies();
    /// The value of a district's line, short enough for a narrow card: "yours", or "need 10" (more businesses).
    std::string district_value(districts::EDistrict district);
    /// What the district needs, for the tooltip: "Market: you hold 31 of 80 businesses; a majority needs 41. Severed
    /// Swords holds the most (38)."
    std::string district_text(districts::EDistrict district);

    /// The state at the start of a week, to tell the player at its end what changed.
    struct sSnapshot {
        std::array<bool, districts::COUNT> Majority{};
        int RivalsLeft = 0;
    };
    sSnapshot snapshot();
    /// The news of the week: a majority won or lost, a rival beaten, the town won.
    std::vector<std::string> news(const sSnapshot& before, const sSnapshot& after);
}

#endif //WM_RULE_H
