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
#include "TownFeasts.h"
#include "Districts.h"
#include "Feasts.h"
#include "IGame.h"
#include "League.h"
#include "Parade.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"

namespace town_feasts {

std::vector<sFeast> this_week() {
    std::vector<sFeast> feasts;
    const auto add = [&feasts](const std::string& where, bool fireworks) {
        for (auto& one : feasts) {
            if (one.Where != where) continue;
            one.Fireworks |= fireworks;
            return;
        }
        feasts.push_back({where, fireworks});
    };
    const auto& date = g_Game->date();
    const bool new_year = date.month == 1 && date.day <= 7;
    for (int i = 0; i < districts::COUNT; ++i) {
        const auto district = districts::EDistrict(i);
        const std::string where = std::string("district_") + districts::key(district);
        if (new_year) add(where, true);
        if (const int weeks = parade::weeks_left(district)) add(where, weeks == parade::WEEKS);
    }
    auto& league = g_Game->league();
    static const char* places[league::NUM_ORGANISERS] = {"town_hall", "district_market", "district_upper", "temple"};
    if (league.cup_week()) add(places[league.organiser()], false);
    else if (league.cup().Played && league.round() == 1) add(places[league.cup().Organiser], true);
    for (auto& building : g_Game->buildings().buildings()) {
        const auto* house = feasts::of(*building);
        if (house && house->last_grade() >= 0) add("player_house", house->last_guests().Guests != feasts::EGuests::CHURCH);
    }
    return feasts;
}

}
