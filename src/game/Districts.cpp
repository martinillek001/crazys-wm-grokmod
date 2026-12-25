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

#include "Districts.h"
#include <algorithm>
#include <string>
#include <tinyxml2.h>
#include "Constants.h"
#include "Establishment.h"
#include "IGame.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"

extern cRng g_Dice;

namespace districts {

namespace {
    const sDistrict DISTRICTS[COUNT] = {
            // stage 6b: the Harbour is cut out of the Market (80 -> 70) and Lower Town (80 -> 50), so that the town
            // keeps its 250 businesses: the rivals' starts and the extortion tuned since stage 3a still hold
            //  key        name           in                  businesses income suspicion rival weight label     guest shift, guests a shift
            {"rose",    "Rose Street", "in Rose Street",   40,        10,    100,      2,           "district_rose",    0, 60},
            {"market",  "Market",      "in the Market",    70,        10,    100,      2,           "district_market",  0, 70},
            {"upper",   "Upper Town",  "in Upper Town",    50,        20,    200,      1,           "district_upper",
             establishment::DISTRICT_SHIFT, 50},
            {"lower",   "Lower Town",  "in Lower Town",    50,        5,     50,       2,           "district_lower",
             -establishment::DISTRICT_SHIFT, 80},
            {"harbour", "Harbour",     "in the Harbour",   40,        10,    100,      2,           "district_harbour", 0, 60},
    };

    int size(EDistrict district) { return data(district).Businesses; }

    /// A district picked by weights; false if they are all 0.
    bool pick_weighted(const Counts& weights, EDistrict& district) {
        const int sum = total(weights);
        if (sum <= 0) return false;
        int roll = g_Dice % sum;
        for (EDistrict d : ALL) {
            const int weight = std::max(0, at(weights, d));
            if (roll < weight) {
                district = d;
                return true;
            }
            roll -= weight;
        }
        return false;
    }
}

const sDistrict& data(EDistrict district) {
    return DISTRICTS[static_cast<int>(district)];
}

int guests_limit(EDistrict district) {
    return data(district).Guests;
}

int street_guests_limit(EDistrict district) { return guests_limit(district) / 2; }

const char* name(EDistrict district) { return data(district).Name; }

const char* in(EDistrict district) { return data(district).In; }

const char* key(EDistrict district) { return data(district).Key; }

bool by_key(const std::string& text, EDistrict& district) {
    for (EDistrict d : ALL) {
        if (text == key(d)) {
            district = d;
            return true;
        }
    }
    return false;
}

bool of_lot(const std::string& lot, EDistrict& district) {
    // stage 6b: the town of five districts (Docs&Tools/TownMap/blender/town_map.py); every rival lot in a district
    // of its own, whose class it has (town_lots::class_of_lot). brothel_6 and brothel_7 are gone from the map, but a
    // brothel of an old save may still stand on one, off the map: it stays in Rose Street, where they were.
    static const struct { const char* lot; EDistrict district; } LOTS[] = {
            {"golden_rose", EDistrict::ROSE_STREET}, {"clinic", EDistrict::ROSE_STREET},
            {"player_house", EDistrict::ROSE_STREET},
            {"brothel_6", EDistrict::ROSE_STREET}, {"brothel_7", EDistrict::ROSE_STREET},
            {"town_hall", EDistrict::UPPER_TOWN}, {"studio", EDistrict::UPPER_TOWN},
            {"school", EDistrict::UPPER_TOWN}, {"brothel_5", EDistrict::UPPER_TOWN},
            {"temple", EDistrict::MARKET}, {"bank", EDistrict::MARKET}, {"centre", EDistrict::MARKET},
            {"shop", EDistrict::MARKET}, {"brothel_4", EDistrict::MARKET},
            {"city_gate", EDistrict::LOWER_TOWN}, {"prison", EDistrict::LOWER_TOWN},
            {"workshop", EDistrict::LOWER_TOWN}, {"arena", EDistrict::LOWER_TOWN},
            {"brothel_2", EDistrict::LOWER_TOWN},
            {"slave_market", EDistrict::HARBOUR}, {"brothel_3", EDistrict::HARBOUR},
    };
    for (const auto& entry : LOTS) {
        if (lot == entry.lot) {
            district = entry.district;
            return true;
        }
    }
    return false;
}

bool of_label(const std::string& lot, EDistrict& district) {
    for (EDistrict d : ALL) {
        if (lot == data(d).Label) {
            district = d;
            return true;
        }
    }
    return false;
}

EDistrict home_of(const std::string& lot) {
    EDistrict district = EDistrict::ROSE_STREET;
    of_lot(lot, district);
    return district;
}

int rival_weight(EDistrict district, EDistrict home) {
    return data(district).RivalWeight * (district == home ? HOME_WEIGHT : 1);
}

int total(const Counts& counts) {
    int sum = 0;
    for (int count : counts) sum += count;
    return sum;
}

Counts sizes() {
    Counts counts{};
    for (EDistrict d : ALL) at(counts, d) = size(d);
    return counts;
}

Counts split(int amount) {
    return split(amount, sizes());
}

Counts split(int amount, const Counts& sizes) {
    Counts counts{};
    const int town = std::max(1, total(sizes));
    amount = std::max(0, std::min(amount, town));
    std::array<int, COUNT> remainders{};
    int given = 0;
    for (EDistrict d : ALL) {
        const int share = amount * at(sizes, d);
        at(counts, d) = share / town;
        remainders[static_cast<int>(d)] = share % town;
        given += at(counts, d);
    }
    // the rest to the largest remainders, the first district first on a tie
    while (given < amount) {
        int best = 0;
        for (int i = 1; i < COUNT; ++i) {
            if (remainders[i] > remainders[best]) best = i;
        }
        ++counts[best];
        remainders[best] = -1;
        ++given;
    }
    return counts;
}

Counts split_for_rival(int amount, const Counts& free, EDistrict home) {
    Counts counts{};
    Counts left = free;
    for (int i = 0; i < amount; ++i) {
        Counts weights{};
        for (EDistrict d : ALL) at(weights, d) = rival_weight(d, home) * std::max(0, at(left, d));
        EDistrict district;
        if (!pick_weighted(weights, district)) break;
        ++at(counts, district);
        --at(left, district);
    }
    return counts;
}

int majority(EDistrict district) {
    return size(district) / 2 + 1;
}

int income(const Counts& counts) {
    int gold = 0;
    for (EDistrict d : ALL) gold += at(counts, d) * data(d).Income;
    return gold;
}

int taking_income(EDistrict district) {
    return 2 * data(district).Income;
}

int suspicion_weight(const Counts& counts) {
    int weight = 0;
    for (EDistrict d : ALL) weight += at(counts, d) * data(d).SuspicionPercent;
    return weight / 100;
}

int extortion_suspicion(EDistrict district) {
    return district == EDistrict::UPPER_TOWN ? UPPER_TOWN_EXTORTION_SUSPICION : EXTORTION_SUSPICION;
}

int nobility_tenths(const Counts& counts) {
    return -(at(counts, EDistrict::UPPER_TOWN) * 10 / NOBILITY_BUSINESSES_PER_POINT);
}

bool pick_by_counts(const Counts& counts, EDistrict& district) {
    return pick_weighted(counts, district);
}

int take(Counts& counts, int n) {
    int taken = 0;
    for (; taken < n; ++taken) {
        EDistrict district;
        if (!pick_by_counts(counts, district)) break;
        --at(counts, district);
    }
    return taken;
}

void settle(const std::vector<Counts*>& pools) {
    settle(pools, sizes());
}

void settle(const std::vector<Counts*>& pools, const Counts& sizes) {
    auto size = [&](EDistrict d) { return at(sizes, d); };
    auto held = [&](EDistrict d) {
        int sum = 0;
        for (const Counts* pool : pools) sum += at(*pool, d);
        return sum;
    };
    for (EDistrict d : ALL) {
        for (Counts* pool : pools) {
            while (held(d) > size(d) && at(*pool, d) > 0) {
                // the first district with room takes it
                bool moved = false;
                for (EDistrict other : ALL) {
                    if (other == d || held(other) >= size(other)) continue;
                    --at(*pool, d);
                    ++at(*pool, other);
                    moved = true;
                    break;
                }
                // the whole town is taken: the business is lost
                if (!moved) --at(*pool, d);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------

int free_businesses(EDistrict district) {
    int held = 0;
    if (g_Game) {
        held += g_Game->gang_manager().businesses(district);
        for (const auto& rival : g_Game->rivals().GetRivals()) held += at(rival->m_Businesses, district);
    }
    return std::max(0, size(district) - held);
}

Counts free_businesses() {
    Counts counts{};
    for (EDistrict d : ALL) at(counts, d) = free_businesses(d);
    return counts;
}

bool player_majority(EDistrict district) {
    return g_Game && g_Game->gang_manager().businesses(district) >= majority(district);
}

cRival* rival_majority(EDistrict district) {
    if (!g_Game) return nullptr;
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (at(rival->m_Businesses, district) >= majority(district)) return rival.get();
    }
    return nullptr;
}

int guests_percent(EDistrict district, const cRival* owner) {
    const bool player_holds = player_majority(district);
    const cRival* rival = rival_majority(district);
    if (!player_holds && !rival) return 0;
    const bool owner_holds = owner ? rival == owner : player_holds;
    return owner_holds ? MAJORITY_GUESTS_PERCENT : -MAJORITY_GUESTS_PERCENT;
}

bool pick_for_rival(EDistrict home, EDistrict& district) {
    return pick_for_rival(home, Counts{}, district);
}

bool pick_for_rival(EDistrict home, const Counts& enemies, EDistrict& district) {
    Counts weights{};
    for (EDistrict d : ALL) {
        int weight = rival_weight(d, home);
        if (d != home && at(enemies, d) != 0) weight *= ENEMY_WEIGHT;
        at(weights, d) = weight * free_businesses(d);
    }
    return pick_weighted(weights, district);
}

std::string control_text(EDistrict district) {
    const std::string of = " of " + std::to_string(size(district));
    if (player_majority(district)) {
        return "Held by you \u00B7 " + std::to_string(g_Game->gang_manager().businesses(district)) + of;
    }
    if (const cRival* rival = rival_majority(district)) {
        return "Held by " + rival->m_Name + " \u00B7 " + std::to_string(at(rival->m_Businesses, district)) + of;
    }
    const int yours = g_Game ? g_Game->gang_manager().businesses(district) : 0;
    return "Yours " + std::to_string(yours) + of;
}

void save_counts(tinyxml2::XMLElement& el, const char* prefix, const Counts& counts) {
    for (EDistrict d : ALL) el.SetAttribute((std::string(prefix) + key(d)).c_str(), at(counts, d));
}

bool load_counts(const tinyxml2::XMLElement& el, const char* prefix, Counts& counts) {
    counts = Counts{};
    bool any = false;
    for (EDistrict d : ALL) {
        const std::string attribute = std::string(prefix) + key(d);
        if (el.Attribute(attribute.c_str())) {
            at(counts, d) = std::max(0, el.IntAttribute(attribute.c_str()));
            any = true;
        }
    }
    return any;
}

}
