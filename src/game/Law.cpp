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

#include "Law.h"
#include <algorithm>
#include <sstream>

namespace law {

int weekly_decay(int suspicion) {
    if (suspicion <= 0) return 0;
    return std::min(suspicion, std::max(2, suspicion / 10));
}

int bribe_factor(int bribe) {
    bribe = std::max(0, bribe);
    return 100 * 100 / (100 + bribe);
}

int raid_chance(int suspicion, int bribe, int rival_influence) {
    if (suspicion <= RAID_THRESHOLD) return 0;
    int chance = (suspicion - RAID_THRESHOLD) * bribe_factor(bribe) / 100;
    chance += std::max(0, rival_influence) / 4;
    return std::min(100, chance);
}

int racket_suspicion(int businesses) {
    return std::max(0, businesses) / BUSINESSES_PER_POINT;
}

std::string warning_text(int suspicion, int bribe, int rival_influence) {
    if (suspicion < WARNING_LEVEL) return {};
    std::stringstream ss;
    ss << "The guard is watching you: suspicion " << suspicion << ", a " << raid_chance(suspicion, bribe, rival_influence)
       << "% chance of a raid each week.";
    if (bribe <= 0) {
        ss << " Bribes at the Mayor's Office would lower it: 100 gold a week halve the raids.";
    }
    return ss.str();
}

std::string explain(int suspicion, int bribe, int rival_influence,
                    const std::vector<std::pair<std::string, int>>& sources) {
    std::stringstream ss;
    const int chance = raid_chance(suspicion, bribe, rival_influence);
    if (chance > 0) {
        ss << "The guard may raid you: a " << chance << "% chance each week.";
    } else {
        ss << "No raids while the suspicion stays at " << RAID_THRESHOLD << " or below.";
    }
    ss << " The suspicion falls by a tenth each week.";
    if (!sources.empty()) {
        ss << " Raised in the last weeks by ";
        for (std::size_t i = 0; i < sources.size(); ++i) {
            if (i > 0) ss << (i + 1 == sources.size() ? " and " : ", ");
            ss << sources[i].first << " (+" << sources[i].second << ")";
        }
        ss << ".";
    }
    if (bribe > 0) {
        ss << " Your bribes of " << bribe << " gold a week leave " << bribe_factor(bribe) << "% of the raids.";
    } else {
        ss << " Bribes at the Mayor's Office lower the raids: 100 gold a week halve them.";
    }
    return ss.str();
}

}
