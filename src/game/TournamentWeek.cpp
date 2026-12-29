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

#include "TournamentWeek.h"
#include <algorithm>
#include "Bodyguard.h"
#include "Factions.h"
#include "Fear.h"
#include "Heist.h"
#include "IGame.h"
#include "Law.h"
#include "League.h"
#include "Moneylender.h"
#include "Trophies.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirlGangFight.h"
#include "cGold.h"
#include "cRng.h"
#include "interface/constants.h"
#include "events.h"

extern cRng g_Dice;

namespace tournament {
namespace {
    using league::sLegend;

    sLegend* stolen() {
        for (auto& entry : g_Game->league().hall_of_fame()) if (entry.Trophy == sLegend::STOLEN) return &entry;
        return nullptr;
    }

    /// Those that hang in the house, but for the cup that was won only now.
    std::vector<sLegend*> within_reach() {
        std::vector<sLegend*> found;
        auto& league = g_Game->league();
        int room = trophies::shown();
        for (auto it = league.hall_of_fame().rbegin(); it != league.hall_of_fame().rend() && room > 0; ++it) {
            if (!it->Own || it->Kind == sLegend::STREAK || it->Trophy != sLegend::HERE) continue;
            --room;
            if (it->Kind != sLegend::CHAMPION || it->Season < league.season() - 1) found.push_back(&*it);
        }
        return found;
    }

    std::vector<sGang*> on_guard() {
        auto gangs = g_Game->gang_manager().gangs_on_mission(MISS_GUARDING);
        gangs.erase(std::remove_if(gangs.begin(), gangs.end(), [](const sGang* gang) { return gang->m_Num < heist::MIN_MEN; }), gangs.end());
        return gangs;
    }

    /// The gang that would fetch the trophy.
    sGang* best_gang() {
        sGang* best = nullptr;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->m_Num < heist::MIN_MEN) continue;
            if (!best || heist::odds_against({gang.get()}, THIEVES_SKILL, 1) > heist::odds_against({best}, THIEVES_SKILL, 1)) best = gang.get();
        }
        return best;
    }

    bool beats_them(sGang& gang) {
        sGang thieves = g_Game->gang_manager().GetTempGang(THIEVES_SKILL);
        thieves.give_potions(5);
        return GangBrawl(gang, thieves) == EFightResult::VICTORY;
    }

    enum EAnswer { BUY, FETCH, LEAVE };
    struct sChoice {
        EAnswer What;
        std::string Text;
        sGang* Gang = nullptr;
    };
    std::vector<sChoice> choices() {
        std::vector<sChoice> all;
        if (g_Game->gold().ival() >= RANSOM) all.push_back({BUY, "Buy it back for " + std::to_string(RANSOM) + " gold"});
        if (auto* gang = best_gang()) {
            all.push_back({FETCH, "Send your gang " + gang->name() + " to fetch it (" +
                                  heist::odds_text(heist::odds_against({gang}, THIEVES_SKILL, 1)) + ")", gang});
        }
        all.push_back({LEAVE, "Let the thieves keep it"});
        return all;
    }

    bool worth_it() { return g_Game->gold().ival() >= WORTH_FROM || !within_reach().empty(); }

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
        if (!worth_it() || !g_Dice.percent(liked ? THIEVES_LIKED : THIEVES)) return;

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

        const auto cups = within_reach();
        const long gold = g_Game->gold().ival();
        if (!cups.empty() && (gold < WORTH_FROM || g_Dice.percent(TROPHY))) {
            auto* trophy = cups[g_Dice.random(static_cast<int>(cups.size()))];
            trophy->Trophy = sLegend::STOLEN;
            text += " They took " + trophies::name(*trophy) + ".";
        } else {
            const long most = std::min(gold, law::theft_cap(g_Game->moneylender().average_profit()));
            const long taken = most - g_Dice.random(static_cast<int>(most / 2) + 1);
            g_Game->gold().rival_raids(static_cast<double>(taken));
            text += " They got away with " + std::to_string(taken) + " gold.";
        }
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
    if (just_held()) thieves();
    else if (weeks_until() == 0) warn();
    if (stolen()) g_Game->PushEvent(events::ARENA_TROPHY);
}

std::string text() {
    const auto* trophy = stolen();
    if (!trophy) return "";
    return "During the big tournament thieves were in your house and took " + trophies::name(*trophy) + ".\n\nA fence in the harbour lets you know that "
           "he could find it. The guests of your feasts liked to look at it. If you do nothing, it is gone for good.";
}

std::vector<std::string> options() {
    std::vector<std::string> all;
    if (stolen()) for (auto& choice : choices()) all.push_back(std::move(choice.Text));
    return all;
}

std::string answer(int option) {
    auto* trophy = stolen();
    if (!trophy) return "";
    const std::string name = trophies::name(*trophy);
    const auto all = choices();
    const auto& chosen = all[std::clamp(option, 0, static_cast<int>(all.size()) - 1)];
    if (chosen.What == BUY) {
        g_Game->gold().misc_debit(RANSOM);
        trophy->Trophy = sLegend::HERE;
        return "The fence counts your gold twice. In the evening " + name + " is back in its place.";
    }
    if (chosen.What == LEAVE) {
        trophy->Trophy = sLegend::LOST;
        return "The thieves drink to you. You will not see " + name + " again.";
    }
    const std::string men = chosen.Gang->name();
    if (beats_them(*chosen.Gang)) {
        trophy->Trophy = sLegend::HERE;
        fear::in_seat(FEAR);
        return "Your gang " + men + " finds the thieves in a cellar at the harbour. They will not steal from you again, and " + name +
               " is back in its place.";
    }
    trophy->Trophy = sLegend::LOST;
    if (chosen.Gang->m_Num <= 0) g_Game->gang_manager().RemoveGang(chosen.Gang);
    return "The thieves were ready for your gang " + men + ", and the men had to run. You will not see " + name + " again.";
}
}
