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

#include "Establishment.h"
#include "ArenaBusiness.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include "IGame.h"
#include "League.h"
#include "Factions.h"
#include "Residence.h"
#include "cGold.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"

namespace establishment {

namespace {
    const std::array<sClassData, NUM_CLASSES> CLASSES = {{
            // stage 6b: "Dive" (was "Harbour Dive"): a dive stands in Lower Town too
            {"Dive", 70, 25, 5, 0, 0.5, 0, 0, 1.0, 20,
             "Labourers, dockers and sailors with little money: they do not mind the dirt, but few can pay for an "
             "expensive girl."},
            {"Townhouse", 30, 60, 10, 8000, 1.0, 2, BATHS, 1.15, 40,
             "Craftsmen and merchants pay 15% more for a girl of grade D or better, and less for one below it."},
            {"Noble Salon", 0, 40, 60, 25000, 2.0, 3, PARLOURS, 1.3, 60,
             "The nobility pays 30% more for a girl of grade C or better and less for one below it, and hates dirt."},
    }};

    const sEquipmentData BATHS_DATA = {
            "Baths", 4000,
            "The girls heal 8 health and lose 8 tiredness more a week and catch half as many diseases from customers. "
            "A townhouse needs baths."};
    const sEquipmentData PARLOURS_DATA = {
            "Private Parlours", 6000,
            "The rich pay up to 50% more (not 25%) for a refined girl. A noble salon needs private parlours."};

    const std::array<sRoomsData, NUM_ROOM_STANDARDS> ROOMS = {{
            {"Plain Rooms", 5, 0},
            {"Cosy Rooms", 7, 200},
            {"Luxury Rooms", 9, 600},
    }};

    /// the lower ends of the grades E, D, C, B, A, S, I (income::multiplier)
    constexpr std::array<int, 7> GRADE_FLOORS = {40, 70, 100, 145, 185, 245, 350};

    cGoldBase& purse() { return g_Game->gold(); }
}

const sClassData& class_data(EClass c) {
    return CLASSES.at(static_cast<std::size_t>(c));
}

EClass next_class(EClass c) {
    return static_cast<EClass>(std::min(NUM_CLASSES - 1, static_cast<int>(c) + 1));
}

EClass previous_class(EClass c) {
    return static_cast<EClass>(std::max(0, static_cast<int>(c) - 1));
}

const sEquipmentData& equipment_data(EEquipment e) {
    return e == BATHS ? BATHS_DATA : PARLOURS_DATA;
}

const sRoomsData& rooms_data(ERooms r) {
    return ROOMS.at(static_cast<std::size_t>(r));
}

ERooms rooms_for(int accommodation) {
    for (int r = 0; r < NUM_ROOM_STANDARDS; ++r) {
        if (accommodation <= ROOMS[r].MaxAccommodation) return static_cast<ERooms>(r);
    }
    return ERooms::LUXURY;
}

int refit_cost(const cBuilding& building) {
    const int next = static_cast<int>(building.rooms_standard()) + 1;
    if (next >= NUM_ROOM_STANDARDS) return 0;
    return ROOMS[next].RefitPerRoom * std::max(0, building.m_NumRooms);
}

int room_extra_cost(const cBuilding& building) {
    int cost = 0;
    for (int r = 1; r <= static_cast<int>(building.rooms_standard()); ++r) cost += ROOMS[r].RefitPerRoom;
    return cost;
}

int max_rooms(const cBuilding& building) {
    if (building.type() == BuildingType::BROTHEL) return class_data(building.brothel_class()).MaxRooms;
    if (building.type() == BuildingType::HOUSE) return residence::max_rooms(building);
    return OTHER_MAX_ROOMS;
}

int rooms_to_build(const cBuilding& building) {
    return std::max(0, std::min(ROOMS_STEP, max_rooms(building) - building.m_NumRooms));
}

int new_rooms_cost(const cBuilding& building) {
    const int rooms = rooms_to_build(building);
    return g_Game->tariff().add_room_cost(rooms) + rooms * room_extra_cost(building);
}

std::string why_not_build_rooms(const cBuilding& building) {
    const int rooms = rooms_to_build(building);
    if (rooms <= 0) {
        if (building.type() == BuildingType::HOUSE && !residence::is_residence(building)) {
            return "Your house has at most " + std::to_string(residence::HOUSE_ROOMS) + " rooms. A residence can have " +
                   std::to_string(residence::ROOMS) + ".";
        }
        if (building.type() != BuildingType::BROTHEL) return "No more rooms can be built here.";
        const EClass c = building.brothel_class();
        std::string reason = std::string("A ") + class_data(c).Name + " has at most " +
                             std::to_string(class_data(c).MaxRooms) + " rooms.";
        if (c != EClass::SALON) {
            const auto& next = class_data(next_class(c));
            reason += std::string(" A ") + next.Name + " can have " + std::to_string(next.MaxRooms) + ".";
        }
        return reason;
    }
    const int cost = new_rooms_cost(building);
    if (!purse().afford(cost)) {
        return "You need " + std::to_string(cost) + " gold to add " + std::to_string(rooms) + " rooms.";
    }
    return "";
}

bool build_rooms(cBuilding& building) {
    if (!why_not_build_rooms(building).empty()) return false;
    const int rooms = rooms_to_build(building);
    if (!purse().brothel_cost(new_rooms_cost(building))) return false;
    building.m_NumRooms += rooms;
    return true;
}

int grade_of(double performance) {
    int grade = 0;
    for (int floor : GRADE_FLOORS) {
        if (performance >= floor) ++grade;
    }
    return grade;
}

const char* grade_letter(int grade) {
    static const char* const LETTERS[] = {"F", "E", "D", "C", "B", "A", "S", "I"};
    return LETTERS[std::max(0, std::min(7, grade))];
}

double grade_factor(EClass c, double performance) {
    const int below = class_data(c).MinGrade - grade_of(performance);
    if (below <= 0) return 1.0;
    return std::max(0.25, 1.0 - 0.25 * below);
}

double price_factor(EClass c, double performance) {
    const double grade = grade_factor(c, performance);
    return grade < 1.0 ? grade : class_data(c).PriceFactor;
}

double room_price_factor(int accommodation) {
    if (accommodation >= 8) return 1.3;
    if (accommodation >= 6) return 1.2;
    if (accommodation >= 4) return 1.1;
    return 1.0;
}

double refinement_share(const cBuilding& building) {
    return building.has_equipment(PARLOURS) ? 0.5 : 0.25;
}

int nobility_shift(int nobility) {
    return std::max(-NOBILITY_SHIFT, std::min(NOBILITY_SHIFT, nobility / 10));
}

void clientele(EClass c, int town_rich, int& poor, int& middle, int& rich, int nobility, int district) {
    const auto& data = class_data(c);
    poor = data.Poor;
    middle = data.Middle;
    rich = data.Rich;
    // the town's week: 10 to 40% rich (25 on average) moves -10 to +10 points; the nobility up to 10 more
    const int shift = std::max(-TOWN_SHIFT, std::min(TOWN_SHIFT,
            (int)std::lround((town_rich - 25) * TOWN_SHIFT / 15.0))) + nobility_shift(nobility);
    if (shift > 0) {
        // more rich this week: they come instead of the poorest who come here
        int take = std::min(shift, poor);
        poor -= take;
        middle -= std::min(shift - take, middle);
        rich = 100 - poor - middle;
    } else if (shift < 0) {
        const int give = std::min(-shift, rich);
        rich -= give;
        if (poor > 0 || middle == 0) poor += give; else middle += give;
    }
    // stage 6b: the district, on top of the week and the nobility
    district = std::max(-DISTRICT_SHIFT, std::min(DISTRICT_SHIFT, district));
    if (district > 0) {
        // the rich of Upper Town come instead of the poor, then of the middle class
        more_rich(district, poor, middle, rich);
    } else if (district < 0) {
        // the poor of Lower Town come instead of the rich, then of the middle class; to a house they do not come to,
        // the middle class comes instead of the rich
        const int from_rich = std::min(-district, rich);
        rich -= from_rich;
        if (data.Poor == 0) {
            middle += from_rich;
        } else {
            const int from_middle = std::min(-district - from_rich, middle);
            middle -= from_middle;
            poor = 100 - middle - rich;
        }
    }
}

void more_rich(int points, int& poor, int& middle, int& rich) {
    const int from_poor = std::min(points, poor);
    poor -= from_poor;
    middle -= std::min(points - from_poor, middle);
    rich = 100 - poor - middle;
}

int advertising_shift(double budget) {
    if (budget <= 0) return 0;
    return static_cast<int>(std::lround(ADVERTISING_SHIFT * budget / (budget + ADVERTISING_HALF)));
}

double advertising_reach(const cBuilding& building) {
    double budget = building.m_AdvertisingBudget;
    if (building.m_AdvertisingLevel <= 1.0) return budget;
    // the girls who advertise do a little without any budget
    return (budget + 50) * building.m_AdvertisingLevel;
}

int advertising_shift(const cBuilding& building) {
    return building.type() == BuildingType::BROTHEL ? advertising_shift(advertising_reach(building)) : 0;
}

bool can_advertise(const cBuilding& building) {
    return building.type() == BuildingType::BROTHEL || building.type() == BuildingType::CASINO || building.type() == BuildingType::ARENA;
}

long advertising_gold(const cBuilding& building) {
    const int served = building.m_ServedByClass[0] + building.m_ServedByClass[1] + building.m_ServedByClass[2];
    // without the advertising other guests would have asked, and some of them would have found the price too high
    const int others = served - building.m_AdvertisingGuests + building.m_PriceTooHigh;
    if (building.m_AdvertisingGuests <= 0 || others <= 0) return 0;
    const double more = building.m_PaidForAdvertising -
                        double(building.m_PaidByOthers) * building.m_AdvertisingGuests / others;
    // half of it, because a girl has the time to ask a second guest when the first one is too poor: measured on 40
    // dives each with 100, 300 and 500 gold a week, this comes within a third of what they really earned more
    return std::max(0L, std::lround(more / 20) * 10);
}

std::string advertising_result(const cBuilding& building) {
    if (!can_advertise(building)) return "Guests come to a brothel, a casino or an arena. Advertising does nothing here.";
    if (building.type() == BuildingType::ARENA) return arena::crowd_text(building);
    auto guests = [](int number) { return std::to_string(number) + (number == 1 ? " guest" : " guests"); };
    const int brought = building.m_AdvertisingGuests;
    if (building.type() == BuildingType::CASINO) {
        std::string text = "Last week: " + guests(building.m_TotalCustomers);
        if (brought > 0) text += ", " + std::to_string(brought) + " of them thanks to the advertising";
        return text + ".";
    }
    const int served = building.m_ServedByClass[0] + building.m_ServedByClass[1] + building.m_ServedByClass[2];
    std::string text = "Last week your girls took " + guests(served) + ". ";
    if (brought > 0) {
        text += std::to_string(brought) + (brought == 1 ? " rich one" : " rich ones") + " came thanks to the advertising " +
                "and brought about " + std::to_string(building.m_AdvertisingGold) + " gold more. ";
    }
    text += guests(building.m_GuestsLeft) + " left without a girl";
    if (building.m_PriceTooHigh > 0) {
        text += "; the price was too high " + std::to_string(building.m_PriceTooHigh) +
                (building.m_PriceTooHigh == 1 ? " time" : " times");
    }
    return text + ".";
}

int licence_price(const cBuilding& building) {
    if (building.brothel_class() == EClass::SALON) return 0;
    const int price = class_data(next_class(building.brothel_class())).Licence;
    const int city_hall = g_Game->factions().standing(factions::EFaction::CITY_HALL);
    // the city hall thanks the owner of a winner of the arena (League.h)
    return price * factions::licence_percent(city_hall) / 100 * (100 - g_Game->league().licence_discount()) / 100;
}

std::string why_not_upgrade(const cBuilding& building) {
    if (building.type() != BuildingType::BROTHEL) return "Only a brothel has a class.";
    if (building.brothel_class() == EClass::SALON) return "This is already a noble salon.";
    const EClass target = next_class(building.brothel_class());
    const auto& next = class_data(target);
    if (next.Needs && !building.has_equipment(next.Needs)) {
        return std::string("A ") + next.Name + " needs " + equipment_data(static_cast<EEquipment>(next.Needs)).Name +
               " first.";
    }
    if (target == EClass::SALON) {
        const auto tier = g_Game->factions().tier(factions::EFaction::CITY_HALL);
        if (tier == factions::ETier::HOSTILE || tier == factions::ETier::ENEMY) {
            return "The city hall is " + std::string(factions::tier_name(tier)) + " to you and will not license a "
                   "noble salon. Bribes to the officials win it over.";
        }
    }
    const int price = licence_price(building);
    if (!purse().afford(price)) {
        return "The licence for a " + std::string(next.Name) + " costs " + std::to_string(price) + " gold.";
    }
    return "";
}

bool upgrade(cBuilding& building) {
    if (!why_not_upgrade(building).empty()) return false;
    const EClass next = next_class(building.brothel_class());
    if (!purse().brothel_cost(licence_price(building))) return false;
    g_Game->league().licence_bought();
    building.set_brothel_class(next);
    return true;
}

bool downgrade(cBuilding& building) {
    if (building.type() != BuildingType::BROTHEL || building.brothel_class() == EClass::DIVE) return false;
    building.set_brothel_class(previous_class(building.brothel_class()));
    return true;
}

std::string why_not_buy(const cBuilding& building, EEquipment e) {
    if (building.type() != BuildingType::BROTHEL) return "Only a brothel has this equipment.";
    if (building.has_equipment(e)) return std::string(equipment_data(e).Name) + " are already here.";
    if (!purse().afford(equipment_data(e).Price)) {
        return std::string(equipment_data(e).Name) + " cost " + std::to_string(equipment_data(e).Price) + " gold.";
    }
    return "";
}

bool buy_equipment(cBuilding& building, EEquipment e) {
    if (!why_not_buy(building, e).empty()) return false;
    if (!purse().brothel_cost(equipment_data(e).Price)) return false;
    building.add_equipment(e);
    return true;
}

std::string why_not_refit(const cBuilding& building) {
    if (building.rooms_standard() == ERooms::LUXURY) return "The rooms are already luxurious.";
    const int cost = refit_cost(building);
    if (!purse().afford(cost)) {
        return "Refitting the " + std::to_string(building.m_NumRooms) + " rooms costs " + std::to_string(cost) +
               " gold.";
    }
    return "";
}

bool refit_rooms(cBuilding& building) {
    if (!why_not_refit(building).empty()) return false;
    if (!purse().brothel_cost(refit_cost(building))) return false;
    building.set_rooms_standard(static_cast<ERooms>(static_cast<int>(building.rooms_standard()) + 1));
    return true;
}

std::string court_sentence() {
    cBuilding* highest = nullptr;
    for (auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::BROTHEL || building->brothel_class() == EClass::DIVE) continue;
        if (!highest || building->brothel_class() > highest->brothel_class()) highest = building.get();
    }
    if (!highest) return "";
    downgrade(*highest);
    std::stringstream ss;
    ss << "The guests of " << highest->name() << " do not come to a house the court convicted: it is a "
       << class_data(highest->brothel_class()).Name << " again, and its licence is lost.";
    return ss.str();
}

int allowed_accommodation(const sGirl& girl, int wanted) {
    wanted = std::max(0, std::min(9, wanted));
    if (!girl.m_Building) return wanted;
    return std::min(wanted, girl.m_Building->max_accommodation());
}

bool fit_accommodation(sGirl& girl) {
    const int allowed = allowed_accommodation(girl, girl.m_AccLevel);
    if (allowed == girl.m_AccLevel) return false;
    girl.m_AccLevel = allowed;
    return true;
}

}
