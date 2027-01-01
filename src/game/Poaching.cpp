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
#include <functional>
#include <limits>
#include <vector>
#include "IGame.h"
#include "League.h"
#include "RivalGirls.h"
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


int content_target_at(const sGirl& girl, establishment::EClass c, int house) {
    int target = 40;
    switch (c) {
        case establishment::EClass::SALON:     target = 70; break;
        case establishment::EClass::TOWNHOUSE: target = 55; break;
        default:                               target = 40; break;
    }
    if (girl.is_slave()) target -= 10;
    else target += (RIVAL_HOUSE_PERCENT - house) / 2;
    return std::max(0, std::min(100, target));
}

int content_target(const sGirl& girl, establishment::EClass c) {
    return content_target_at(girl, c, girl.house());
}

int content_after(int now, int target) {
    if (now < target) return now + std::min(CONTENT_STEP, target - now);
    if (now > target) return now - std::min(CONTENT_STEP, now - target);
    return now;
}

void content_week(sGirl& girl, establishment::EClass c) {
    girl.happiness(content_after(girl.happiness(), content_target(girl, c)) - girl.happiness());
}

void welcome(sGirl& girl, establishment::EClass c) {
    // a promise of the player to a girl he courted ends with her leaving him
    girl.end_house_promise();
    if (!girl.is_slave()) girl.house(RIVAL_HOUSE_PERCENT);
    girl.happiness(content_target(girl, c) - girl.happiness());
}

namespace {
    bool friendly(const cRival& rival) {
        return rival.m_Relation == ERivalRelation::ALLIED ||
               static_cast<int>(rival.m_Attitude.tier()) >= static_cast<int>(factions::ETier::FAVOURABLE);
    }

    /// Whether the rival asks the surcharge for its pride: an ally and a rival in trouble do not.
    bool pride_costs_more(const cRival& rival) {
        return rival.m_Relation != ERivalRelation::ALLIED && !rival.m_InTrouble;
    }

    int week_now() {
        return g_Game ? static_cast<int>(g_Game->get_weeks_played()) : 0;
    }

    /// "x 1.5" for 150
    std::string times(int percent) {
        std::string text = "x " + std::to_string(percent / 100);
        if (percent % 100 != 0) text += "." + std::to_string(percent % 100 / 10);
        return text;
    }
}

int grade_percent(int grade) {
    if (grade >= 6) return PRICE_GRADE_S;
    if (grade == 5) return PRICE_GRADE_A;
    if (grade == 4) return PRICE_GRADE_B;
    return 100;
}

bool is_pride(const cRival& rival, const sGirl& girl) {
    if (rival_girls::grade(girl) < PRIDE_MIN_GRADE) return false;
    const double mine = rival_girls::performance(girl);
    int better = 0;
    rival.m_Girls.visit([&](const sGirl& other) {
        if (rival_girls::performance(other) > mine) ++better;
    });
    return better < PRIDE_GIRLS;
}

int weeks_to_next_sale(const cRival& rival) {
    if (rival.m_SoldWeek < 0) return 0;
    return std::max(0, SALE_PAUSE_WEEKS - (week_now() - rival.m_SoldWeek));
}

int girls_to_sell(int rooms) {
    // (girls - 1) * 100 >= rooms * KEEP_ROOMS_PERCENT
    return (rooms * KEEP_ROOMS_PERCENT + 99) / 100 + 1;
}

namespace {
    /// Why the rival has no price for her at all: the reasons the weeks do not mend by themselves.
    std::string why_no_price(const cRival& rival, const sGirl& girl) {
        if (!girl.is_slave()) return "She is free: make her an offer.";
        if (rival.at_war()) return rival.m_Name + " sells you nothing while you are at war.";
        if (static_cast<int>(rival.m_Attitude.tier()) <= static_cast<int>(factions::ETier::HOSTILE))
            return rival.m_Name + " is hostile and sells you nothing. Gifts and time mend its attitude.";
        if (!rival.m_InTrouble && rival.num_girls() < girls_to_sell(rival.max_girls())) {
            return rival.m_Name + " sells no girl while its house is not half full: it has " +
                   std::to_string(rival.num_girls()) + " girls and sells from " +
                   std::to_string(girls_to_sell(rival.max_girls())) + ".";
        }
        return "";
    }
}

std::string why_not_sell(const cRival& rival, const sGirl& girl) {
    std::string why = why_no_price(rival, girl);
    if (!why.empty()) return why;
    if (const int weeks = weeks_to_next_sale(rival)) {
        return rival.m_Name + " sells you one girl in " + std::to_string(SALE_PAUSE_WEEKS) + " weeks: the next one in " +
               std::to_string(weeks) + (weeks == 1 ? " week." : " weeks.");
    }
    return "";
}

int sale_attitude(const cRival& rival, const sGirl& girl) {
    if (rival.m_InTrouble) return BOUGHT_PRESSED;
    return is_pride(rival, girl) ? BOUGHT_PRIDE : BOUGHT;
}

int asking_price(const cRival& rival, sGirl& girl) {
    if (!g_Game || !why_no_price(rival, girl).empty()) return -1;
    // a fighter of the arena has a least price at the market (Transfers.h)
    long long price = std::max({1, g_Game->tariff().slave_buy_price(girl), g_Game->league().transfers().least_worth(girl)});
    price = price * (friendly(rival) ? PRICE_FAVOURABLE : PRICE_NEUTRAL) / 100;
    // a fighter of the arena costs as much as her league asks for, if that is more than what her grade does
    price = price * std::max(grade_percent(rival_girls::grade(girl)), g_Game->league().transfers().league_percent(girl)) / 100;
    if (is_pride(rival, girl) && pride_costs_more(rival)) price = price * PRIDE_PERCENT / 100;
    return static_cast<int>(std::min<long long>(price, std::numeric_limits<int>::max()));
}

int sale_price(const cRival& rival, sGirl& girl) {
    return why_not_sell(rival, girl).empty() ? asking_price(rival, girl) : -1;
}

std::string price_text(const cRival& rival, sGirl& girl) {
    if (!g_Game || !why_no_price(rival, girl).empty()) return "";
    const int market = std::max(1, g_Game->tariff().slave_buy_price(girl)), least = g_Game->league().transfers().least_worth(girl);
    std::string text = (least > market ? "the least price of a woman of the arena of " : "the market price of ") + std::to_string(std::max(market, least)) +
                       " " + times(friendly(rival) ? PRICE_FAVOURABLE : PRICE_NEUTRAL);
    if (friendly(rival)) text += " (a friend's price)";
    const int grade = rival_girls::grade(girl);
    const int fighter = g_Game->league().transfers().league_percent(girl);
    if (fighter > 100 && fighter >= grade_percent(grade)) {
        text += " " + times(fighter) + " (" + league::name(g_Game->league().transfers().find(girl)->League) + " of the arena)";
    } else if (grade_percent(grade) != 100) {
        text += " " + times(grade_percent(grade)) + " (grade " + establishment::grade_letter(grade) + ")";
    }
    const bool pride = is_pride(rival, girl);
    if (pride && pride_costs_more(rival)) text += " " + times(PRIDE_PERCENT) + " (pride of its house)";
    text += ".";
    if (pride && !pride_costs_more(rival)) {
        text += rival.m_InTrouble ? " In its trouble it asks no more for the pride of its house."
                                  : " An ally pays no more for the pride of its house.";
    }
    text += " Its attitude falls by " + std::to_string(-sale_attitude(rival, girl)) + ".";
    return text;
}

int alarm(const cRival& rival) {
    const int week = week_now();
    int recent = 0;
    for (int raid : rival.m_RaidWeeks) {
        if (week - raid < ALARM_WEEKS) ++recent;
    }
    return std::min(ALARM_MAX, recent);
}

int alarm_weeks(const cRival& rival) {
    // the weeks left of each break-in it remembers, the newest first: it has as many more guards as now until the
    // last of those that count is forgotten
    const int week = week_now();
    std::vector<int> left;
    for (int raid : rival.m_RaidWeeks) {
        if (week - raid < ALARM_WEEKS) left.push_back(ALARM_WEEKS - (week - raid));
    }
    if (left.empty()) return 0;
    std::sort(left.begin(), left.end(), std::greater<int>());
    return left[std::min<std::size_t>(ALARM_MAX, left.size()) - 1];
}

int guards(const cRival& rival, const sGirl& girl) {
    return (is_pride(rival, girl) ? GUARDS_PRIDE : GUARDS) + alarm(rival);
}

int capture_attitude(const cRival& rival, const sGirl& girl) {
    const int points = is_pride(rival, girl) ? CAPTURED_PRIDE : CAPTURED;
    return rival.is(diplomacy::ECharacter::VENGEFUL) ? points * diplomacy::VENGEFUL_FACTOR : points;
}

std::string guards_text(const cRival& rival, const sGirl& girl) {
    std::string text = std::to_string(guards(rival, girl)) + " guards stand before her: " + std::to_string(GUARDS) +
                       " for any girl";
    if (is_pride(rival, girl)) {
        text += ", " + std::to_string(GUARDS_PRIDE - GUARDS) + " more for the pride of its house";
    }
    if (const int more = alarm(rival)) {
        const int weeks = alarm_weeks(rival);
        text += ", " + std::to_string(more) + " more for " + std::to_string(weeks) + (weeks == 1 ? " week" : " weeks") +
                ", for the house is on its guard";
    }
    text += ". Taking her costs you " + std::to_string(-capture_attitude(rival, girl)) + " of its attitude.";
    return text;
}

int leaning(int happiness, int rival_house, int player_house, int gold, int worth, bool pride) {
    const int from_gold = worth > 0 ? static_cast<int>(static_cast<long long>(OFFER_GOLD_WEIGHT) * std::max(0, gold) / worth)
                                    : OFFER_GOLD_WEIGHT;
    return 60 - happiness + (rival_house - player_house) + from_gold - (pride ? COURT_PRIDE : 0);
}

int gold_for(int happiness, int rival_house, int player_house, int worth, bool pride) {
    const int missing = COURT_NEED - leaning(happiness, rival_house, player_house, 0, worth, pride);
    if (missing <= 0 || worth <= 0) return 0;
    // the least gold that gives her `missing` points: OFFER_GOLD_WEIGHT * gold / worth, rounded down, is no less
    int gold = static_cast<int>((static_cast<long long>(missing) * worth + OFFER_GOLD_WEIGHT - 1) / OFFER_GOLD_WEIGHT);
    while (leaning(happiness, rival_house, player_house, gold, worth, pride) < COURT_NEED) ++gold;
    return gold;
}

bool answers(const cRival& rival, const sGirl& girl) {
    return !girl.is_slave() && !rival.m_InTrouble && girl.house() > MIN_RIVAL_HOUSE_PERCENT && is_pride(rival, girl);
}

int answered_house(int house) {
    return std::max(MIN_RIVAL_HOUSE_PERCENT, house - COURT_ANSWER);
}

sCourtEnd court_end(const cRival& rival, const sGirl& girl) {
    sCourtEnd end{girl.happiness(), girl.house()};
    bool to_come = answers(rival, girl);
    // each week: her happiness moves toward what the house gives her, then the rival answers
    for (int week = 0; week < COURT_WEEKS; ++week) {
        end.Happiness = content_after(end.Happiness, content_target_at(girl, rival.m_Class, end.House));
        if (to_come) {
            end.House = answered_house(end.House);
            to_come = false;
        }
    }
    return end;
}

}
