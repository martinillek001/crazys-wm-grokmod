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

#include "ArenaWatch.h"
#include <algorithm>
#include <tuple>
#include "Constants.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Stamina.h"
#include "Transfers.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "character/sGirl.h"
#include "interface/constants.h"

namespace arena_watch {
namespace {
    /// The player's women of the league, the best first. Not by their strength: that depends on the scouts.
    std::vector<sGirl*> best(int count) {
        std::vector<std::tuple<int, double, sGirl*>> all;
        if (count <= 0) return {};
        const auto& league = g_Game->league();
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() != BuildingType::ARENA) continue;
            building->girls().apply([&](sGirl& girl) {
                if (girl.is_dead() || girl.m_Gladiator.Retired || stamina::planned(girl, true) != JOB_FIGHTARENAGIRLS) return;
                const auto* fighter = league.find(girl);
                const double can = gladiators::skills(girl, gladiators::style(girl)) * (100 + gladiators::experience(girl));
                all.emplace_back(fighter ? fighter->League : league::NUM_LEAGUES, -can, &girl);
            });
        }
        std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) {
            return std::tie(std::get<0>(a), std::get<1>(a)) < std::tie(std::get<0>(b), std::get<1>(b));
        });
        std::vector<sGirl*> result;
        for (const auto& entry : all) if (static_cast<int>(result.size()) < count) result.push_back(std::get<2>(entry));
        return result;
    }

    bool among(const std::vector<sGirl*>& girls, const sGirl& girl) { return std::find(girls.begin(), girls.end(), &girl) != girls.end(); }
    bool has_gang(int mission) { return g_Game->gang_manager().GetGangOnMission(mission) != nullptr; }

    std::string names(const std::vector<sGirl*>& girls) {
        constexpr std::size_t SHOWN = 6;
        std::string text;
        for (std::size_t i = 0; i < std::min(SHOWN, girls.size()); ++i) text += (i ? ", " : "") + girls[i]->FullName();
        if (girls.size() > SHOWN) text += " and " + std::to_string(girls.size() - SHOWN) + " more";
        return text;
    }

    int counts(const sGirl& girl) {
        if (girl.is_dead() || (girl.m_DayJob != JOB_CITYGUARD && girl.m_NightJob != JOB_CITYGUARD)) return 0;
        return girl.m_Gladiator.Retired ? VETERAN : 1;
    }
}

int places(int mission) {
    int all = 0;
    for (const sGang* gang : g_Game->gang_manager().gangs_on_mission(mission)) {
        if (gang->m_Num <= 0) continue;
        all += mission == MISS_ESCORT ? std::max(1, gang->m_Num / MEN_FOR_ONE) : 1 + gang->intelligence() / CLEVER_FOR_ONE;
    }
    return all;
}

std::vector<sGirl*> escorted() { return best(places(MISS_ESCORT)); }
std::vector<sGirl*> scouted() { return best(places(MISS_SCOUT)); }
bool is_escorted(const sGirl& girl) { return has_gang(MISS_ESCORT) && among(escorted(), girl); }
bool is_scouted(const sGirl& girl) { return has_gang(MISS_SCOUT) && among(scouted(), girl); }

bool useful() {
    const auto& all = g_Game->buildings().buildings();
    return std::any_of(all.begin(), all.end(), [](const auto& building) { return building->type() == BuildingType::ARENA; });
}

std::string notes(int mission) {
    const bool escort = mission == MISS_ESCORT;
    if (!has_gang(mission)) return "Your best fighters come first, the gold league before the silver one. The order stands until you give another one.";
    const auto girls = escort ? escorted() : scouted();
    if (girls.empty()) return "None of your women fights in the arena.";
    return (escort ? "They look after " : "They watch the next opponents of ") + names(girls) + ".";
}

std::string status() {
    const auto escort = escorted().size(), scout = scouted().size();
    if (!escort && !scout) return "";
    std::string text = "Your gangs ";
    if (escort) text += "escort " + std::to_string(escort) + " of your fighters";
    if (scout) text += (escort ? " and watch the next opponents of " + std::to_string(scout)
                               : "watch the next opponents of " + std::to_string(scout) + " of your fighters");
    return text + ".";
}

std::string scouts_tell() {
    auto& league = g_Game->league();
    auto& transfers = league.transfers();
    std::string text;
    // the best woman of whom the player does not know everything
    const league::sFighter* secret = nullptr;
    const league::sFighter* comes = nullptr;
    for (const auto& [id, fighter] : league.fighters()) {
        const auto owner = league.owner(fighter);
        if (owner == league::EOwner::PLAYER) continue;
        const auto better = [&](const league::sFighter* than) { return !than || league.strength(fighter) > league.strength(*than); };
        if (!transfers.knows(fighter) && better(secret)) secret = &fighter;
        if (owner == league::EOwner::FREE && transfers.why_not(fighter).empty() && transfers.known_chance(fighter) >= WOULD_COME && better(comes)) comes = &fighter;
    }
    if (secret) {
        const int id = secret->Id;
        transfers.found_out(id);
        const auto& her = *league.find(id);
        text = "They found out all about " + her.Name + ": she wants " + transfers.wish_text(her.Terms.Wish, her);
        if (her.Terms.Second) text += " and " + transfers.wish_text(her.Terms.Second, her);
        if (her.Terms.Dislike) text += ", and can not stand " + transfers.dislike_text(her);
        text += ".";
    }
    if (comes) {
        text += (text.empty() ? "" : " ") + ("They hear that " + comes->Name) + ", " + gladiators::with_article(static_cast<gladiators::EStyle>(comes->Style)) + " of the " +
                league::name(comes->League) + ", would come to you for " + std::to_string(transfers.signing(*comes)) + " gold (about " +
                std::to_string(transfers.known_chance(*comes)) + " %).";
    }
    return text;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The guard of the town
// ---------------------------------------------------------------------------------------------------------------------
int guards(const cBuilding& building) {
    int all = 0;
    building.girls().visit([&](const sGirl& girl) { all += counts(girl); });
    return all;
}

int guards() {
    int all = 0;
    for (const auto& building : g_Game->buildings().buildings()) all += guards(*building);
    return all;
}

int stewards() { return std::min(STEWARDS_MOST, guards()); }

void thank_stewards() {
    const int count = stewards();
    if (count == 0) return;
    g_Game->gold().misc_credit(count * STEWARD_PAY);
    g_Game->factions().change(factions::EFaction::GUARD, count * STEWARD_FAVOUR, "your stewards at the tournament");
    g_Game->push_message("Your women in the city guard kept order at the big tournament. The captain paid " + std::to_string(count * STEWARD_PAY) +
                         " gold for it and thanks you.", COLOR_POSITIVE);
}
}
