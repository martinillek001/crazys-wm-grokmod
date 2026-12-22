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

#include "TownLots.h"
#include <algorithm>
#include <cctype>
#include "Establishment.h"

namespace town_lots {
namespace {
    // the rooms of the brothels on the brothel street, as the town sold them before stage 2a
    const sBrothelLot BROTHELS[] = {
            {20, 200, "Brothel0.jpg"},
            {25, 250, "Brothel1.jpg"},
            {30, 300, "Brothel2.jpg"},
            {35, 350, "Brothel3.jpg"},
            {40, 400, "Brothel4.jpg"},
            {50, 500, "Brothel5.jpg"},
            {80, 600, "Brothel6.jpg"},
    };

    const std::vector<std::string>& other_lots() {
        static const std::vector<std::string> lots = {"centre", "farm", "arena", "studio", "clinic", "workshop",
                                                      "school", "player_house"};
        return lots;
    }

    std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }
}

const std::vector<std::string>& brothel_lots() {
    static const std::vector<std::string> lots = {"golden_rose", "brothel_2", "brothel_3", "brothel_4", "brothel_5"};
    return lots;
}

const std::vector<std::string>& stage_3a_brothel_lots() {
    static const std::vector<std::string> lots = {"golden_rose", "brothel_2", "brothel_3", "brothel_4",
                                                  "brothel_5", "brothel_6", "brothel_7"};
    return lots;
}

const std::vector<std::string>& rival_lots() {
    static const std::vector<std::string> lots = {"brothel_2", "brothel_3", "brothel_4", "brothel_5"};
    return lots;
}

establishment::EClass class_of_lot(const std::string& lot) {
    if (lot == "brothel_5") return establishment::EClass::SALON;
    if (lot == "brothel_4") return establishment::EClass::TOWNHOUSE;
    return establishment::EClass::DIVE;
}

std::string default_lot(BuildingType type, const std::set<std::string>& taken) {
    auto free = [&](const std::string& lot) { return taken.count(lot) == 0; };
    auto first_free = [&](const std::vector<std::string>& lots) -> std::string {
        for (const auto& lot : lots) {
            if (free(lot)) return lot;
        }
        return {};
    };
    switch (type) {
        case BuildingType::BROTHEL:  return first_free(brothel_lots());
        case BuildingType::WORKSHOP: return first_free({"workshop"});
        case BuildingType::SCHOOL:   return first_free({"school"});
        case BuildingType::CASINO:   return first_free({"centre"});
        case BuildingType::FARM:     return first_free({"farm"});
        case BuildingType::ARENA:    return first_free({"arena"});
        case BuildingType::THEATRE:  return first_free({"studio"});
        case BuildingType::CLINIC:   return first_free({"clinic"});
        case BuildingType::HOUSE:    return first_free({"player_house"});
    }
    return {};
}

bool type_of_element(const std::string& element, BuildingType& type) {
    static const std::pair<const char*, BuildingType> TYPES[] = {
            {"brothel", BuildingType::BROTHEL}, {"house", BuildingType::HOUSE}, {"casino", BuildingType::CASINO},
            {"farm", BuildingType::FARM}, {"arena", BuildingType::ARENA}, {"theatre", BuildingType::THEATRE},
            {"moviestudio", BuildingType::THEATRE},     // the element of the theatre in saves before format 10
            {"clinic", BuildingType::CLINIC}, {"school", BuildingType::SCHOOL}, {"workshop", BuildingType::WORKSHOP},
    };
    const std::string name = lower(element);
    for (const auto& entry : TYPES) {
        if (name == entry.first) {
            type = entry.second;
            return true;
        }
    }
    return false;
}

sBrothelLot brothel_lot(const std::string& lot) {
    const auto& lots = stage_3a_brothel_lots();
    for (std::size_t i = 0; i < lots.size(); ++i) {
        if (lots[i] == lot) return BROTHELS[i];
    }
    return BROTHELS[1];
}

int order_of(const std::string& lot) {
    const auto& brothels = brothel_lots();
    auto found = std::find(brothels.begin(), brothels.end(), lot);
    if (found != brothels.end()) return (int)(found - brothels.begin());
    const auto& others = other_lots();
    auto other = std::find(others.begin(), others.end(), lot);
    if (lot == "player_house") return 1000;
    if (other != others.end()) return (int)brothels.size() + (int)(other - others.begin());
    return 500;
}
}
