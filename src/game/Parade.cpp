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
#include "Parade.h"
#include <algorithm>
#include <cstdlib>
#include "Factions.h"
#include "Fear.h"
#include "IGame.h"
#include "League.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "events.h"
#include "xml/util.h"

namespace parade {
namespace {
    using districts::EDistrict;

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }
    sParade& state() { return g_Game->league().parade(); }

    sGirl* winner() {
        const auto id = state().Girl;
        if (!id) return nullptr;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (auto* girl = building->girls().find_by_id(id)) return girl->is_dead() ? nullptr : girl;
        }
        return nullptr;
    }

    sGang* smallest_gang() {
        sGang* found = nullptr;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->m_Num < sGang::max_members() && (!found || gang->m_Num < found->m_Num)) found = gang.get();
        }
        return found;
    }

    int room_in_gangs() {
        int room = 0;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) room += std::max(0, sGang::max_members() - gang->m_Num);
        return room;
    }

    bool has_brothel(EDistrict district) {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::BROTHEL && districts::home_of(building->lot()) == district) return true;
        }
        return false;
    }

    int times(const sGirl& girl) { return is_your_daughter(girl) ? FOR_A_DAUGHTER : 1; }

    /// How the district thanks him.
    std::string thanks(EDistrict district, const sGirl& girl) {
        switch (district) {
            case EDistrict::UPPER_TOWN: return "+" + std::to_string(NOBILITY * times(girl)) + " with the nobility";
            case EDistrict::LOWER_TOWN:
            case EDistrict::HARBOUR: {
                const int men = std::min(MEN * times(girl), room_in_gangs());
                return men > 0 ? std::to_string(men) + (men == 1 ? " man for your gangs" : " men for your gangs") : "no men, as your gangs have no room";
            }
            default: return std::to_string(GOLD * times(girl)) + " gold from the inns and shops";
        }
    }
}

void sParade::save(tinyxml2::XMLElement& league) const {
    if (!Girl && District < 0) return;
    auto& node = PushNewElement(league, "Parade");
    if (Girl) node.SetAttribute("Girl", std::to_string(Girl).c_str());
    if (District < 0) return;
    node.SetAttribute("District", districts::key(EDistrict(District)));
    node.SetAttribute("Week", Week);
    node.SetAttribute("Name", Name.c_str());
}

void sParade::load(const tinyxml2::XMLElement& league) {
    *this = {};
    const auto* node = league.FirstChildElement("Parade");
    if (!node) return;
    if (const char* id = node->Attribute("Girl")) Girl = std::strtoull(id, nullptr, 10);
    EDistrict district;
    const char* key = node->Attribute("District");
    if (!key || !districts::by_key(key, district)) return;
    District = static_cast<int>(district);
    Week = node->IntAttribute("Week", -1);
    if (const char* name = node->Attribute("Name")) Name = name;
}

void ask() {
    if (!state().Girl) return;
    if (winner()) g_Game->PushEvent(events::ARENA_PARADE);
    else state().Girl = 0;      // she is not with him any more
}

std::string text() {
    const sGirl* girl = winner();
    if (!girl) return "";
    const bool daughter = is_your_daughter(*girl);
    return girl->FullName() + " has won the big tournament, and the town carries her through the streets.\n\nThrough which district does she go? The people "
           "there fear you less" + (daughter ? std::string(", and they thank you twice as much because she is your daughter.")
                                             : ", thank you in their own way, and for " + std::to_string(WEEKS) + " weeks " + std::to_string(GUESTS) +
                                               " percent more guests come to your brothels there.");
}

std::vector<std::string> options() {
    std::vector<std::string> all;
    const sGirl* girl = winner();
    if (!girl) return all;
    for (const auto district : districts::ALL) {
        std::string text = std::string(districts::name(district)) + ": " + thanks(district, *girl);
        if (const int fear = g_Game->fear().value(district)) text += ", fear " + std::to_string(fear) + " to " + std::to_string(std::max(0, fear - FEAR));
        if (!is_your_daughter(*girl) && has_brothel(district)) text += ", more guests";
        all.push_back(std::move(text));
    }
    return all;
}

std::string answer(int option) {
    const sGirl* girl = winner();
    state().Girl = 0;
    if (!girl) return "";
    const auto district = districts::ALL[std::clamp(option, 0, districts::COUNT - 1)];
    std::string text = "Flowers fall from the windows, and everybody " + std::string(districts::in(district)) + " wants to touch " + girl->FullName() + ".";
    switch (district) {
        case EDistrict::UPPER_TOWN:
            g_Game->factions().change(factions::EFaction::NOBILITY, NOBILITY * times(*girl), "the parade of a winner");
            text += " The nobility waves from the balconies and speaks well of you.";
            break;
        case EDistrict::LOWER_TOWN:
        case EDistrict::HARBOUR: {
            int joined = 0;
            for (int left = MEN * times(*girl); left > 0; --left) {
                auto* gang = smallest_gang();
                if (!gang) break;
                ++gang->m_Num;
                ++joined;
            }
            if (joined > 0) text += " " + std::to_string(joined) + (joined == 1 ? " man joins" : " men join") + " your gangs.";
            break;
        }
        default:
            g_Game->gold().misc_credit(GOLD * times(*girl));
            text += " The inns and shops along the way thank you with " + std::to_string(GOLD * times(*girl)) + " gold.";
    }
    g_Game->fear().add(district, -FEAR);
    if (!is_your_daughter(*girl)) {
        state().District = static_cast<int>(district);
        state().Week = this_week();
        state().Name = girl->FullName();
        if (has_brothel(district)) text += " For " + std::to_string(WEEKS) + " weeks more guests come to your brothels there.";
    }
    return text;
}

int weeks_left(EDistrict district) {
    const auto& last = state();
    if (last.District != static_cast<int>(district) || this_week() < last.Week) return 0;
    return std::max(0, last.Week + WEEKS - this_week());
}

int more_guests(cBuilding& brothel, int guests, bool night) {
    if (brothel.type() != BuildingType::BROTHEL) return 0;
    const auto district = districts::home_of(brothel.lot());
    const int more = weeks_left(district) > 0 ? guests * GUESTS / 100 : 0;
    if (more <= 0) return 0;
    brothel.m_Given.Parade += more;
    brothel.m_Finance.brothel_work(more * WINE);
    brothel.AddMessage("The town still talks of the parade of " + state().Name + " " + districts::in(district) + ": " + std::to_string(more) +
                       (night ? " more nighttime " : " more daytime ") + (more == 1 ? "customer" : "customers") + " drank to her for " +
                       std::to_string(more * WINE) + " gold.", EVENT_GOODNEWS);
    return more;
}
}
