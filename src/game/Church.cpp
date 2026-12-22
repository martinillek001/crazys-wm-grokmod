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

#include "Church.h"
#include <algorithm>
#include "IGame.h"
#include "Factions.h"
#include "Establishment.h"
#include "cRival.h"

namespace church {

void judge_player(int points, const std::string& reason) {
    if (g_Game) g_Game->factions().change(factions::EFaction::CHURCH, points, reason);
}

void judge_rival(cRival& rival, int points) {
    rival.m_ChurchTenths = std::max(factions::MIN_STANDING * 10,
                                    std::min(factions::MAX_STANDING * 10, rival.m_ChurchTenths + points * 10));
}

int standing(const cRival& rival) {
    return factions::to_points(rival.m_ChurchTenths);
}

int sermon_percent(const cRival& rival) {
    return factions::sermon_percent(standing(rival)) * establishment::class_data(rival.m_Class).Middle / 100;
}

std::string text(const cRival& rival) {
    return factions::standing_text(standing(rival));
}

int rival_week(cRival& rival, int girls_income) {
    int lost = 0;
    const int percent = sermon_percent(rival);
    if (percent > 0 && girls_income > 0) {
        lost = girls_income * percent / 100;
        if (g_Game) {
            g_Game->rivals().AddMessage("The priests preach against " + rival.m_BrothelName + " of " + rival.m_Name +
                                        ": its guests stay away, and it loses " + std::to_string(lost) +
                                        " gold this week.");
        }
    }
    // a cautious rival buys the church's goodwill before the sermons start, if it can spare the gold
    const int week = g_Game ? static_cast<int>(g_Game->get_weeks_played()) : 0;
    if (rival.is(diplomacy::ECharacter::CAUTIOUS) && standing(rival) <= GIFT_BELOW && !rival.m_InTrouble &&
        rival.m_Gold - GIFT_GOLD >= rival.trouble_line() &&
        (rival.m_ChurchGiftWeek < 0 || week - rival.m_ChurchGiftWeek >= GIFT_WEEKS)) {
        rival.m_Gold -= GIFT_GOLD;
        rival.m_ChurchGiftWeek = week;
        judge_rival(rival, factions::donation_points(GIFT_GOLD));
        if (g_Game) {
            g_Game->rivals().AddMessage(rival.m_Name + " gives the temple " + std::to_string(GIFT_GOLD) +
                                        " gold, to keep the priests quiet.");
        }
    }
    rival.m_ChurchTenths += factions::drift_tenths(rival.m_ChurchTenths);
    return lost;
}

}
