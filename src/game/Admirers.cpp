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
#include "Admirers.h"
#include <algorithm>
#include "ArenaBusiness.h"
#include "Factions.h"
#include "FreedomFight.h"
#include "IGame.h"
#include "League.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"

namespace admirers {
namespace {
    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    std::string number(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

    /// The one with the most girls; nullptr if nobody works in one.
    const cBuilding* largest(BuildingType type) {
        const cBuilding* found = nullptr;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() != type || building->num_girls() == 0 || building->closed_weeks() > 0) continue;
            if (!found || building->num_girls() > found->num_girls()) found = building.get();
        }
        return found;
    }

    sGang* smallest_gang() {
        sGang* found = nullptr;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->m_Num < sGang::max_members() && (!found || gang->m_Num < found->m_Num)) found = gang.get();
        }
        return found;
    }

    bool fights(const sGirl& girl) {
        return !girl.is_dead() && !girl.m_Gladiator.Retired &&
               (gladiators::is_fight(stamina::planned(girl, false)) || gladiators::is_fight(stamina::planned(girl, true)));
    }

    bool wants_only_fights(const sGirl& girl) {
        const auto* fighter = g_Game->league().find(girl);
        return fighter && (fighter->Terms.OnlyFights || fighter->Terms.Wish == transfers::ONLY_FIGHTS || fighter->Terms.Second == transfers::ONLY_FIGHTS);
    }

    /// The fighters of this arena who have admirers, the strongest first.
    std::vector<sGirl*> stars(const cBuilding& arena) {
        std::vector<sGirl*> all;
        const_cast<cBuilding&>(arena).girls().apply([&](sGirl& girl) { if (fights(girl) && count(girl) > 0) all.push_back(&girl); });
        std::stable_sort(all.begin(), all.end(), [](sGirl* a, sGirl* b) { return gladiators::strength(*a).total() > gladiators::strength(*b).total(); });
        return all;
    }

    std::string what(EPlace place, int number_of) {
        switch (place) {
            case BROTHEL: return number(number_of, "rich guest", "rich guests") + " for " + largest(BuildingType::BROTHEL)->name();
            case CASINO:  return number(number_of, "player", "players") + " for " + largest(BuildingType::CASINO)->name();
            case GANGS:   return "the poor, who tell the guard nothing and may join your gangs";
            case FAMILY:  return "nobles, who speak well of your family";
            default:      return "";
        }
    }
}

int count(const sGirl& girl) {
    const auto* fighter = g_Game->league().find(girl);
    if (!fighter || fighter->League > league::SILVER) return 0;
    return (fighter->League == league::GOLD ? GOLD : SILVER) + std::max(0, girl.fame()) / FAME_PART;
}

EPlace place(const sGirl& girl) {
    switch (arena::liked_by(gladiators::style(girl))) {
        case arena::RICH:
            if (is_your_daughter(girl)) return FAMILY;
            return largest(BuildingType::BROTHEL) ? BROTHEL : NOWHERE;
        case arena::MIDDLE:
            return largest(BuildingType::CASINO) ? CASINO : NOWHERE;
        default:
            return smallest_gang() || g_Game->player().suspicion() > 0 ? GANGS : NOWHERE;
    }
}

int brings(const sGirl& girl) {
    const int all = count(girl);
    switch (place(girl)) {
        case BROTHEL: return all / RICH_PART;
        case CASINO:  return all / MIDDLE_PART;
        case GANGS:   return all / POOR_PART;
        case FAMILY:  return all / NOBLE_PART;
        default:      return 0;
    }
}

std::string text(const sGirl& girl) {
    return count(girl) > 0 ? what(place(girl), brings(girl)) : "";
}

std::string why_not(const sGirl& girl) {
    auto& league = g_Game->league();
    if (count(girl) == 0) return "Only a fighter of the silver or the gold league has admirers.";
    if (wants_only_fights(girl)) return "She wants only to fight.";
    if (gladiators::wounded(girl)) return "She is wounded.";
    if (league.invited() && league.in_cup(girl)) return "She prepares for the big tournament.";
    if (place(girl) == NOWHERE) {
        const auto who = arena::liked_by(gladiators::style(girl));
        return who == arena::RICH ? "They would go on to a brothel, and you have none that is open."
             : who == arena::MIDDLE ? "They would go on to a casino, and you have none that is open."
             : "You have no gang with room for the poor, and the guard suspects you of nothing.";
    }
    return "";
}

void week() {
    for (const auto& building : g_Game->buildings().buildings()) {
        const auto* business = arena::of(*building);
        if (!business || business->Admirers == NOBODY) continue;
        auto all = stars(*building);
        if (business->Admirers == ALL_BUT_BEST && !all.empty()) all.erase(all.begin());
        std::string who;
        for (sGirl* girl : all) {
            auto& her = girl->m_Gladiator;
            if (!gladiators::fought(*girl) || !why_not(*girl).empty()) continue;
            const EPlace where = place(*girl);
            const int number_of = brings(*girl);
            std::string result = what(where, number_of);
            her.MetWeek = this_week();
            her.InTime = arena_watch::is_escorted(*girl);
            her.Guests = where == BROTHEL || where == CASINO ? number_of : 0;
            building->m_Given.Fans += her.Guests;
            if (where == GANGS) {
                g_Game->player().suspicion(-CALM);
                result = "the poor will tell the guard nothing";
                if (sGang* gang = smallest_gang()) {
                    const int men = std::min(number_of, sGang::max_members() - gang->m_Num);
                    gang->m_Num += men;
                    building->m_Given.Men += men;
                    if (men > 0) result += ", and " + number(men, "man has", "men have") + " joined " + gang->name();
                }
            } else if (where == FAMILY) {
                g_Game->factions().change_tenths(factions::EFaction::NOBILITY, number_of, "the admirers of your daughter");
            }
            who += "\n" + girl->FullName() + ": " + result + ".";
        }
        if (!who.empty()) building->AddMessage("After the fights your best fighters met their admirers." + who, EVENT_GOODNEWS);
    }
}

int tired_points(const sGirl& girl) { return girl.m_Gladiator.InTime ? arena_watch::HOME_IN_TIME : TIRED; }
bool tired(const sGirl& girl) { return girl.m_Gladiator.MetWeek >= 0 && girl.m_Gladiator.MetWeek == this_week() - 1; }

int guests(cBuilding& building, bool night) {
    if (!night || largest(building.type()) != &building) return 0;
    const EPlace here = building.type() == BuildingType::BROTHEL ? BROTHEL : building.type() == BuildingType::CASINO ? CASINO : NOWHERE;
    if (here == NOWHERE) return 0;
    int all = 0;
    for (const auto& other : g_Game->buildings().buildings()) {
        other->girls().visit([&](const sGirl& girl) {
            if (!girl.is_dead() && tired(girl) && place(girl) == here) all += girl.m_Gladiator.Guests;
        });
    }
    building.m_Given.Fans = all;
    if (all > 0) {
        const int gold = all * (here == BROTHEL ? RICH_SPENDS : MIDDLE_SPENDS);
        if (here == BROTHEL) building.m_Finance.brothel_work(gold);
        else building.m_Finance.gambling_profits(gold);
        building.AddMessage(number(all, here == BROTHEL ? "rich guest" : "guest", here == BROTHEL ? "rich guests" : "guests") +
                            " came on from your arena, where they had met the fighters they admire. They paid " + std::to_string(gold) +
                            (here == BROTHEL ? " gold for wine." : " gold more at the tables and at the bar."));
    }
    return all;
}

const char* name(EWho who) { return who == ALL ? "all of them" : who == ALL_BUT_BEST ? "all but the strongest" : "nobody"; }

std::string question(const cBuilding& building) {
    std::string text = "Who meets her admirers after her fight? Only fighters of the silver and the gold league have some. The rich like swordswomen and "
                       "illusionists and go on to your brothel. The middle class likes ironclads, netfighters, ice and ward mages and goes on to your "
                       "casino. The poor like berserkers and fire mages: some join your gangs, and they tell the guard nothing. In her next "
                       "fight she is " + std::to_string(TIRED) + " points weaker, or " + std::to_string(arena_watch::HOME_IN_TIME) + " if a gang escorts her.";
    constexpr std::size_t SHOWN = 8;            // the window has room for so many
    std::string list;
    const auto all = stars(building);
    for (std::size_t i = 0; i < std::min(SHOWN, all.size()); ++i) {
        const sGirl* girl = all[i];
        const std::string reason = why_not(*girl);
        list += "\n" + girl->FullName() + ": " + (reason.empty() ? admirers::text(*girl) + "." : reason);
    }
    if (all.size() > SHOWN) list += "\nAnd " + std::to_string(all.size() - SHOWN) + " more.";
    return text + (list.empty() ? "\n\nNone of your fighters here is in these leagues yet." : "\n" + list);
}
}
