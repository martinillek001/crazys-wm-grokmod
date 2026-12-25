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

#include "Takeover.h"
#include "Districts.h"
#include <algorithm>
#include <sstream>
#include "cRival.h"
#include "IGame.h"
#include "TownLots.h"
#include "Establishment.h"
#include "events.h"
#include "cGold.h"
#include "cGangs.h"
#include "cTariff.h"
#include "cObjectiveManager.hpp"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "Fear.h"
#include "Church.h"

namespace takeover {
namespace {
    /// The rival's brothel as one of the player's: on the same lot, with its rooms, class and equipment.
    cBuilding& make_brothel(const cRival& rival) {
        const auto lot = town_lots::brothel_lot(rival.m_Lot);
        cBuilding& building = g_Game->buildings().AddBuilding(
                BrothelCreationData{rival.m_Rooms, lot.Background, BuildingType::BROTHEL});
        building.set_lot(rival.m_Lot);
        building.set_name(rival.m_BrothelName);
        building.set_brothel_class(rival.m_Class);
        for (int c = 1; c <= static_cast<int>(rival.m_Class); ++c) {
            building.add_equipment(establishment::class_data(static_cast<establishment::EClass>(c)).Needs);
        }
        return building;
    }

    /// The objective to get another brothel is met.
    void pass_objective() {
        if (g_Game->get_objective() && g_Game->get_objective()->m_Objective == OBJECTIVE_GETNEXTBROTHEL)
            g_Game->objective_manager().PassObjective();
    }

    std::string describe(const cBuilding& building) {
        std::stringstream ss;
        ss << building.name() << " is yours: a " << establishment::class_data(building.brothel_class()).Name
           << " with " << building.num_rooms() << " rooms " << districts::in(districts::home_of(building.lot())) << ".";
        return ss.str();
    }

    /// The study of 25 December: a courtship of one of the rival's girls ends with its house. What became of the
    /// girl the player courted (`fate`: "stays with the house", "left with the others"), and of his gifts.
    std::string courtship_over(const std::string& name, int paid, const std::string& fate) {
        if (name.empty()) return {};
        return " " + name + ", whom you courted, " + fate +
               (paid > 0 ? ", with your gifts of " + std::to_string(paid) + " gold." : std::string("."));
    }

    constexpr SKILLS SEX_SKILLS[] = {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX,
                                     SKILL_FOOTJOB, SKILL_BDSM, SKILL_GROUP, SKILL_LESBIAN, SKILL_STRIP};
}

int garrison(const cRival& rival) {
    if (!rival.at_war()) return 0;
    return std::max(0, std::min(GARRISON, rival.m_NumGangs));
}

int field_gangs(const cRival& rival) {
    return std::max(0, rival.m_NumGangs) - garrison(rival);
}

long brothel_value(const cRival& rival) {
    long value = g_Game->tariff().add_room_cost(rival.m_Rooms);
    for (int c = 1; c <= static_cast<int>(rival.m_Class); ++c) {
        const auto& data = establishment::class_data(static_cast<establishment::EClass>(c));
        value += data.Licence;
        if (data.Needs) value += establishment::equipment_data(static_cast<establishment::EEquipment>(data.Needs)).Price;
    }
    return value;
}

long house_price(const cRival& rival) {
    return brothel_value(rival) / 2;
}

long girls_price(const cRival& rival) {
    long market = 0;
    // the market asks the girl herself for her price
    const_cast<cRival&>(rival).m_Girls.apply([&market](sGirl& girl) {
        if (stays(girl)) market += std::max(1, g_Game->tariff().slave_buy_price(girl));
    });
    return market * GIRLS_PRICE_PERCENT / 100;
}

long buyout_price(const cRival& rival) {
    return house_price(rival) + girls_price(rival);
}

std::string price_parts(const cRival& rival) {
    const int girls = girls_bought(rival);
    std::string text = std::to_string(house_price(rival)) + " for the house";
    if (girls == 0) return text + "; none of its girls would stay";
    return text + " and " + std::to_string(girls_price(rival)) + " for " +
           (girls == 1 ? std::string("its one girl who stays") : "its " + std::to_string(girls) + " girls who stay") +
           ", half " + (girls == 1 ? "her" : "their") + " market price";
}

bool stays(const sGirl& girl) {
    return girl.is_slave() || girl.happiness() >= STAY_HAPPINESS;
}

int girls_bought(const cRival& rival) {
    return static_cast<int>(rival.m_Girls.count([](const sGirl& girl) { return stays(girl); }));
}

std::string why_not_buy(const cRival& rival) {
    // stage 3c: a tributary keeps it for sale at that price
    if (!rival.m_InTrouble && rival.m_Relation != ERivalRelation::TRIBUTARY) {
        return rival.m_Name + " sells only when in trouble, unable to pay the gangs and the girls.";
    }
    const long price = buyout_price(rival);
    if (!g_Game->gold().afford((double)price)) {
        return "You need " + std::to_string(price - std::max(0L, (long)g_Game->gold().ival())) + " more gold.";
    }
    return {};
}

cBuilding& take_by_force(cRival& rival, sGang& gang, std::string& report) {
    cBuilding& building = make_brothel(rival);
    // after the fight: dirty, and nobody guards it
    building.m_Filthiness = 40;
    building.m_SecurityLevel = 0;

    const long loot = std::max(0, rival.m_Gold) * STORM_LOOT_PERCENT / 100;
    if (loot > 0) g_Game->gold().plunder((double)loot);
    g_Game->player().suspicion(STORM_SUSPICION, "storming a brothel");
    // stage 5d: the district fears the player, and the church judges it
    fear::at_building(building, fear::STORM);
    church::judge_player(church::STORMING, "the brothels you stormed");

    // stage 5b: the slaves are the gang's loot, the free girls run
    int slaves = 0, fled = 0;
    std::string courted;
    while (rival.num_girls() > 0) {
        auto girl = rival.m_Girls.TakeGirl(0);
        if (rival.m_CourtGirl != 0 && girl->GetID() == rival.m_CourtGirl) courted = girl->FullName();
        if (girl->is_slave()) {
            girl->AddMessage("${name} was a slave of " + rival.m_Name + " in " + rival.m_BrothelName + ". Your men "
                             "took her when they stormed the house.", EImageBaseType::PROFILE, EVENT_DUNGEON);
            g_Game->dungeon().AddGirl(std::move(girl), DUNGEON_GIRLKIDNAPPED);
            ++slaves;
        } else {
            g_Game->girl_pool().GiveGirl(std::move(girl));
            ++fled;
        }
    }

    std::stringstream ss;
    ss << gang.name() << " stormed " << rival.m_BrothelName << " and beat its guard. " << describe(building);
    if (slaves > 0) {
        ss << " Your men took " << (slaves == 1 ? "its slave" : "its " + std::to_string(slaves) + " slaves")
           << " to your dungeon.";
    }
    if (fled > 0) ss << (fled == 1 ? " Its free girl has" : " Its free girls have") << " scattered.";
    else if (slaves == 0) ss << " It had no girls left.";
    ss << courtship_over(courted, rival.m_CourtPaid, "ran with the others");
    if (loot > 0) ss << " Your men carried off " << loot << " gold.";
    ss << " The guard will not overlook a fight like this (+" << STORM_SUSPICION << " suspicion).";
    report = ss.str();
    g_Game->push_message(report, COLOR_POSITIVE);

    pass_objective();
    g_Game->PushEvent(events::RIVAL_LOST);
    g_Game->rivals().RemoveRival(&rival);
    return building;
}

cBuilding& buy(cRival& rival) {
    const long price = buyout_price(rival);
    const std::string parts = price_parts(rival);
    g_Game->gold().brothel_cost((double)price);
    cBuilding& building = make_brothel(rival);

    // stage 5b: its own girls: the slaves belong to the house, the free girls stay if they are content there
    std::vector<std::string> names;
    int left = 0;
    std::string courted;
    bool courted_stays = false;
    while (rival.num_girls() > 0) {
        auto girl = rival.m_Girls.TakeGirl(0);
        if (rival.m_CourtGirl != 0 && girl->GetID() == rival.m_CourtGirl) {
            courted = girl->FullName();
            courted_stays = stays(*girl);
        }
        if (!stays(*girl)) {
            g_Game->girl_pool().GiveGirl(std::move(girl));
            ++left;
            continue;
        }
        girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
        girl->AddMessage("${name} worked for " + rival.m_Name + " in " + rival.m_BrothelName +
                         ". She stayed when you bought the house.", EImageBaseType::PROFILE, EVENT_GOODNEWS);
        names.push_back(girl->FullName());
        building.add_girl(std::move(girl), true);
    }

    std::stringstream ss;
    ss << "You bought " << rival.m_BrothelName << " from " << rival.m_Name << " for " << price
       << " gold (" << parts << "), and " << rival.m_Name << " has left the city. " << describe(building);
    if (names.empty()) {
        ss << " None of the girls stayed.";
    } else {
        constexpr std::size_t NAMED = 5;
        ss << " " << (names.size() == 1 ? "One girl stays" : std::to_string(names.size()) + " girls stay")
           << " and work for you: ";
        for (std::size_t i = 0; i < names.size() && i < NAMED; ++i) ss << (i > 0 ? ", " : "") << names[i];
        if (names.size() > NAMED) ss << " and " << names.size() - NAMED << " more";
        ss << ".";
    }
    if (left > 0) {
        ss << " " << (left == 1 ? "One free girl was" : std::to_string(left) + " free girls were")
           << " not content there and left.";
    }
    ss << courtship_over(courted, rival.m_CourtPaid, courted_stays ? "stays with the house" : "left with the others");
    g_Game->push_message(ss.str(), COLOR_POSITIVE);

    pass_objective();
    g_Game->rivals().RemoveRival(&rival);
    return building;
}

void train_for_class(sGirl& girl, int min_grade) {
    const IGenericJob* job = g_Game->job_manager().get_job(JOB_WHOREBROTHEL);
    if (!job) return;
    for (int step = 0; step < 30 && establishment::grade_of(job->GetPerformance(girl, false)) < min_grade; ++step) {
        for (SKILLS skill : SEX_SKILLS) girl.set_skill(skill, std::min(100, girl.get_skill(skill) + 5));
        for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) {
            girl.set_stat(stat, std::min(100, girl.get_stat(stat) + 5));
        }
    }
}
}
