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

#include "Produce.h"
#include <algorithm>
#include "Feasts.h"
#include "IGame.h"
#include "sStorage.h"
#include "TownDemand.h"
#include "buildings/cBuilding.h"
#include "buildings/theatre/cTheatre.h"

namespace produce {
double price(EProduce what) {
    switch (what) {
        case FOOD:
        case DRINKS:  return 0.1;
        case TOYS:    return 1;
        case ALCHEMY: return 80;
        case BEASTS:  return 80;
        default:      return 0;
    }
}

int worth(EProduce what, int amount) {
    return int(price(what) * amount);
}

std::string text(EProduce what, int amount) {
    static const char* names[] = {"food", "drinks", "handmade goods", "alchemy items", "beasts"};
    return std::to_string(amount) + " " + names[what];
}

bool sold_automatically(EProduce what) {
    return what != BEASTS;
}

namespace {
    int stock(EProduce what) {
        const auto& storage = g_Game->storage();
        switch (what) {
            case FOOD:    return storage.food();
            case DRINKS:  return storage.drinks();
            case TOYS:    return storage.goods();
            case ALCHEMY: return storage.alchemy();
            case BEASTS:  return storage.beasts();
            default:      return 0;
        }
    }

    void add(EProduce what, int amount) {
        auto& storage = g_Game->storage();
        switch (what) {
            case FOOD:    storage.add_to_food(amount); break;
            case DRINKS:  storage.add_to_drinks(amount); break;
            case TOYS:    storage.add_to_goods(amount); break;
            case ALCHEMY: storage.add_to_alchemy(amount); break;
            case BEASTS:  storage.add_to_beasts(amount); break;
            default:      break;
        }
    }
}

void store(cBuilding& building, EProduce what, int amount) {
    if (amount <= 0) return;
    add(what, amount);
    building.m_Produce[what] += amount;
}

void sold(cBuilding& building, EProduce what, int amount) {
    building.m_Produce[what] = std::max(0, building.m_Produce[what] - amount);
}

void end_week(cBuilding& building) {
    if (!building.auto_sell()) return;
    double gold = 0;
    std::string list;
    for (int i = 0; i < NUM_PRODUCE; ++i) {
        const auto what = static_cast<EProduce>(i);
        // the kitchens and the bars had the first pick
        const int amount = std::min(building.m_Produce[what], std::max(0, stock(what)));
        if (amount <= 0 || !sold_automatically(what)) continue;
        add(what, -amount);
        sold(building, what, amount);
        gold += g_Game->town_demand().sell(town_demand::kind_of(what), price(what) * amount);
        list += (list.empty() ? "" : ", ") + text(what, amount);
    }
    if (list.empty()) return;
    building.m_Finance.farm_income(gold);
    building.AddMessage("Sold automatically at the end of the week: " + list + ", for " + std::to_string((int)gold) +
                        " gold.");
}
}

std::string building_need(const cBuilding& building) {
    if (building.num_girls() == 0) return "";
    auto on_job = [&](JOBS job) { return building.num_girls_on_job(job, false) + building.num_girls_on_job(job, true); };
    auto things = [&]() {
        const int kept = building.m_CraftKept;
        return std::to_string(kept) + (kept == 1 ? " thing" : " things") + " unsold last week";
    };
    switch (building.type()) {
        case BuildingType::WORKSHOP:
            if (building.m_CraftKept == 0 || building.auto_sell()) return "";
            return things() + (on_job(JOB_SELLER) == 0 ? ": it has no seller and no automatic sale."
                                                       : ": its sellers are too few.");
        case BuildingType::FARM: {
            // the automatic sale leaves the beasts, which the arena may need
            if (on_job(JOB_RANCHER) > 0 && on_job(JOB_MARKETER) == 0 && !g_Game->has_building(BuildingType::ARENA)) {
                return "Nobody buys its beasts: it has no marketer, and you have no arena.";
            }
            if (building.auto_sell()) return "";
            int stored = 0;
            for (int i = 0; i < produce::NUM_PRODUCE; ++i) {
                const auto what = static_cast<produce::EProduce>(i);
                if (produce::sold_automatically(what)) stored += building.m_Produce[what];
            }
            if (building.m_CraftKept > 0) return things() + ": the automatic sale is off.";
            if (stored > 0 && on_job(JOB_MARKETER) == 0) {
                return "Its produce is unsold: it has no marketer and no automatic sale.";
            }
            return "";
        }
        case BuildingType::CASINO:
            return on_job(JOB_DEALER) == 0 ? "It has no dealer: without tables the shows and the service earn nothing."
                                           : "";
        case BuildingType::CLINIC:
            return on_job(JOB_DOCTOR) == 0 && !building.town_doctor()
                   ? "It has no doctor: nobody treats or cures your girls. You can hire one of the town in its setup." : "";
        case BuildingType::ARENA:
            return on_job(JOB_FIGHTBEASTS) > 0 && g_Game->storage().beasts() == 0
                   ? (building.buy_beasts() ? "It has no beasts to fight, and the shop had none left. A rancher on your farm breeds them."
                                             : "It has no beasts to fight. The shop sells them, or a rancher on your farm breeds them.") : "";
        case BuildingType::SCHOOL: {
            const int students = on_job(JOB_COURSE_SERVICE) + on_job(JOB_COURSE_MEDICINE) + on_job(JOB_COURSE_STAGE) + on_job(JOB_COURSE_CRAFTS) + on_job(JOB_COURSE_MAGIC);
            return students > 0 && on_job(JOB_TEACHER) == 0 ? "It has students but no teacher." : "";
        }
        case BuildingType::THEATRE: {
            const auto* theatre = dynamic_cast<const sTheatre*>(&building);
            if (!theatre) return "";
            if (!theatre->current() && !theatre->next()) return "It has no play: choose one in the repertoire.";
            if (on_job(JOB_ACTRESS) == 0) return "It has no actress.";
            if (theatre->current() && !theatre->playing()) return "Its play has no licence of the city hall.";
            if (on_job(JOB_LIGHTING) == 0 && on_job(JOB_STAGEHAND) == 0) return "It has nobody for the lights and the sets.";
            return "";
        }
        case BuildingType::HOUSE: {
            const auto* feasts = feasts::of(building);
            return feasts && feasts->unpaid() ? "The feast for " + feasts::name(feasts->guests()) + " is ready: it waits for " +
                                                std::to_string(feasts->price()) + " gold."
                                              : "";
        }
        default:
            return "";
    }
}
