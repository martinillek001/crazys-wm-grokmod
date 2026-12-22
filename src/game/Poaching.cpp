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

#include "Poaching.h"
#include <algorithm>
#include "IGame.h"
#include "cRival.h"
#include "cTariff.h"
#include "Factions.h"
#include "character/sGirl.h"

namespace settings {
    extern const char* USER_HOUSE_PERCENT_FREE;
}

namespace poaching {

int player_house_percent() {
    return g_Game->settings().get_integer(settings::USER_HOUSE_PERCENT_FREE);
}


int content_target(const sGirl& girl, establishment::EClass c) {
    int target = 40;
    switch (c) {
        case establishment::EClass::SALON:     target = 70; break;
        case establishment::EClass::TOWNHOUSE: target = 55; break;
        default:                               target = 40; break;
    }
    if (girl.is_slave()) target -= 10;
    else target += (RIVAL_HOUSE_PERCENT - girl.house()) / 2;
    return std::max(0, std::min(100, target));
}

void content_week(sGirl& girl, establishment::EClass c) {
    const int target = content_target(girl, c);
    const int now = girl.happiness();
    if (now < target) girl.happiness(std::min(CONTENT_STEP, target - now));
    else if (now > target) girl.happiness(-std::min(CONTENT_STEP, now - target));
}

void welcome(sGirl& girl, establishment::EClass c) {
    if (!girl.is_slave()) girl.house(RIVAL_HOUSE_PERCENT);
    girl.happiness(content_target(girl, c) - girl.happiness());
}

std::string why_not_sell(const cRival& rival, const sGirl& girl) {
    if (!girl.is_slave()) return "She is free: make her an offer.";
    if (rival.m_Stance == diplomacy::EStance::RETREAT) return "";
    if (rival.at_war()) return rival.m_Name + " sells you nothing while you are at war.";
    if (static_cast<int>(rival.m_Attitude.tier()) <= static_cast<int>(factions::ETier::HOSTILE))
        return rival.m_Name + " is hostile and sells you nothing.";
    return "";
}

int sale_price(const cRival& rival, sGirl& girl) {
    if (!why_not_sell(rival, girl).empty() || !g_Game) return -1;
    int percent = PRICE_NEUTRAL;
    if (rival.m_Stance == diplomacy::EStance::RETREAT) percent = PRICE_RETREAT;
    else if (rival.m_Relation == ERivalRelation::ALLIED ||
             static_cast<int>(rival.m_Attitude.tier()) >= static_cast<int>(factions::ETier::FAVOURABLE))
        percent = PRICE_FAVOURABLE;
    return std::max(1, g_Game->tariff().slave_buy_price(girl)) * percent / 100;
}

int offer_chance(int happiness, int rival_house, int player_house, int gold, int worth) {
    const int from_gold = worth > 0 ? static_cast<int>(static_cast<long long>(OFFER_GOLD_WEIGHT) * std::max(0, gold) / worth)
                                    : OFFER_GOLD_WEIGHT;
    const int chance = 60 - happiness + (rival_house - player_house) + from_gold;
    return std::max(0, std::min(MAX_OFFER_CHANCE, chance));
}

}
