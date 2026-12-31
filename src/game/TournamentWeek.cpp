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
#include "TournamentWeek.h"
#include <algorithm>
#include "Bodyguard.h"
#include "Factions.h"
#include "Heist.h"
#include "IGame.h"
#include "Law.h"
#include "League.h"
#include "Moneylender.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirlGangFight.h"
#include "cGold.h"
#include "cRng.h"
#include "interface/constants.h"

extern cRng g_Dice;

namespace tournament {
namespace {
    std::vector<sGang*> on_guard() {
        auto gangs = g_Game->gang_manager().gangs_on_mission(MISS_GUARDING);
        gangs.erase(std::remove_if(gangs.begin(), gangs.end(), [](const sGang* gang) { return gang->m_Num < heist::MIN_MEN; }), gangs.end());
        return gangs;
    }

    bool beats_them(sGang& gang) {
        sGang thieves = g_Game->gang_manager().GetTempGang(THIEVES_SKILL);
        thieves.give_potions(5);
        return GangBrawl(gang, thieves) == EFightResult::VICTORY;
    }

    bool worth_it() { return g_Game->gold().ival() >= WORTH_FROM; }

    void warn() {
        if (!worth_it() && g_Game->gang_manager().GetNumGangs() == 0) return;
        const auto guards = on_guard();
        std::string text = "Next week the guard of the town watches the big tournament. The target of a heist has a gang of guards less, and thieves "
                           "may come to you. ";
        if (guards.empty()) text += "No gang is on guard. Your savings are safe with the moneylender, the gold in your chest is not.";
        else if (guards.size() == 1) text += "Your gang " + guards.front()->name() + " is on guard.";
        else text += std::to_string(guards.size()) + " of your gangs are on guard.";
        g_Game->push_message(text, guards.empty() ? COLOR_ATTENTION : COLOR_NEUTRAL);
    }

    void thieves() {
        using factions::EFaction;
        auto& town = g_Game->factions();
        const bool liked = town.standing(EFaction::GUARD) >= factions::FAVOURABLE_FROM;
        const int chance = (liked ? THIEVES_LIKED : THIEVES) - arena_watch::STEWARD_THIEVES * arena_watch::stewards();
        if (!worth_it() || !g_Dice.percent(std::max(arena_watch::THIEVES_LEAST, chance))) return;

        std::string text = "While the guard of the town watched the tournament, thieves came to you.";
        const auto guards = on_guard();
        for (sGang* gang : guards) {
            if (!beats_them(*gang)) continue;
            text += " Your gang " + gang->name() + " beat them and handed them over to the guard, which thanks you.";
            town.change(EFaction::GUARD, GUARD_THANKS, "the thieves you caught");
            gang->AddMessage(text, EVENT_GANG);
            g_Game->push_message(text, COLOR_POSITIVE);
            return;
        }
        if (!guards.empty()) {
            text += " They got past your men.";
            for (sGang* gang : guards) gang->AddMessage(text, EVENT_DANGER);
        }
        const auto met = bodyguard::stands(true, "thieves");
        text += met.Text;
        if (met.What == bodyguard::EMet::STOPPED) {
            g_Game->push_message(text, COLOR_POSITIVE);
            return;
        }

        const long most = std::min(static_cast<long>(g_Game->gold().ival()), law::theft_cap(g_Game->moneylender().average_profit()));
        const long taken = most - g_Dice.random(static_cast<int>(most / 2) + 1);
        g_Game->gold().rival_raids(static_cast<double>(taken));
        text += " They got away with " + std::to_string(taken) + " gold.";
        if (guards.empty()) text += " No gang was on guard.";
        g_Game->push_message(text, COLOR_WARNING);
    }
}

bool just_held() {
    auto& league = g_Game->league();
    return league.cup().Played && league.round() == 1;
}

int weeks_until() { return league::SEASON_WEEKS - g_Game->league().round(); }

std::string when_text(int weeks) {
    if (weeks <= 0) return "this week";
    return weeks == 1 ? "next week" : "in " + std::to_string(weeks) + " weeks";
}

void week() {
    if (just_held()) {
        thieves();
        arena_watch::thank_stewards();
    }
    else if (weeks_until() == 0) warn();
}
}
