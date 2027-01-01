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

#include "Trophies.h"
#include <algorithm>
#include "IGame.h"
#include "League.h"
#include "Residence.h"
#include "buildings/cBuildingManager.h"

namespace trophies {
namespace {
    template<class F> void each(F&& f) {
        const auto& legends = g_Game->league().hall_of_fame();
        for (auto it = legends.rbegin(); it != legends.rend(); ++it) {
            if (it->Own && it->Kind != league::sLegend::STREAK) f(*it);
        }
    }
}

std::vector<std::string> all() {
    std::vector<std::string> result;
    each([&](const league::sLegend& entry) {
        const std::string name = entry.Name.substr(0, entry.Name.find(','));
        const std::string season = std::to_string(entry.Season);
        switch (entry.Kind) {
            case league::sLegend::CHAMPION: result.push_back("the cup that " + name + " won in season " + season); break;
            case league::sLegend::RACE_CHAMPION: result.push_back("the cup of the big race that " + name + " won in season " + season); break;
            case league::sLegend::RACE_RETIRED: result.push_back("the reins that " + name + " held in her last season"); break;
            case league::sLegend::LAUREL: result.push_back("the double laurel of season " + season); break;
            default: result.push_back("what " + name + " fought with in her last season");
        }
    });
    return result;
}

int room() { return residence::has(residence::TROPHY_HALL) ? SHOWN_HALL : SHOWN; }

int shown() {
    if (!g_Game->buildings().building_with_type(BuildingType::HOUSE)) return 0;
    int count = 0;
    each([&](const league::sLegend&) { ++count; });
    return std::min(count, room());
}

int quality() { return QUALITY * shown(); }

std::string card() {
    const int seen = shown();
    if (seen == 0) return "";
    return (seen == 1 ? std::string("A trophy") : std::to_string(seen) + " trophies") + " of the arena (+" + std::to_string(quality()) + " for a feast).";
}

std::string text() {
    const int owned = static_cast<int>(all().size()), seen = shown();
    if (owned == 0) return "";
    return (owned == 1 ? std::string("One trophy of the arena") : std::to_string(owned) + " trophies of the arena") +
           (owned > seen ? ", and room for " + std::to_string(seen) : "") + ": +" + std::to_string(quality()) + " for a feast, +" +
           std::to_string(CHANCE * seen) + " % that a woman of the arena signs.";
}
}
