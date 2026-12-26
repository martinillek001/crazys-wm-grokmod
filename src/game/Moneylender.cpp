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

#include "Moneylender.h"
#include "Law.h"
#include <algorithm>
#include <sstream>
#include <tinyxml2.h>
#include "IGame.h"
#include "cGold.h"
#include "cRng.h"
#include "cTariff.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "character/cPlayer.h"

extern cRng g_Dice;

namespace moneylender {
std::shared_ptr<sGirl> debt_slave(SpawnReason reason) {
    auto girl = g_Game->CreateRandomGirl(reason, 18);
    if (!girl) return nullptr;
    girl->set_slave();
    girl->m_SlaveOrigin = ESlaveOrigin::DEBT;
    return girl;
}

void casino_week() {
    for (auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::CASINO) continue;
        const bool credit = building->play_on_credit();
        if (credit) g_Game->player().suspicion(CREDIT_SUSPICION, "gambling on credit");
        const bool dealer = building->num_girls_on_job(JOB_DEALER, false) > 0 ||
                            building->num_girls_on_job(JOB_DEALER, true) > 0;
        if (!dealer) continue;
        if (g_Dice.random(1000) >= (credit ? CASINO_DEBTOR_CREDIT_PERMILLE : CASINO_DEBTOR_PERMILLE)) continue;
        // a guest of the casino, who signs herself over if the player pays what she owes
        if (auto girl = debt_slave(SpawnReason::CUSTOMER)) girl->TriggerEvent(events::GIRL_DEBT_OFFER_CASINO);
    }
}

long building_price(const cBuilding& building) {
    switch (building.type()) {
        case BuildingType::BROTHEL:  return 10000;
        case BuildingType::CASINO:   return 15000;
        case BuildingType::FARM:     return 10000;
        case BuildingType::ARENA:    return 15000;
        case BuildingType::THEATRE:  return 20000;
        case BuildingType::CLINIC:   return 15000;
        case BuildingType::SCHOOL:   return 10000;
        case BuildingType::WORKSHOP: return 10000;
        default:                     return 0;
    }
}
}

using namespace moneylender;

long sMoneylender::limit() const {
    if (owes()) return 0;
    long total = 0;
    for (long week : Income) total += std::max(0L, week);
    const long average = Income.empty() ? 0 : total / (long)Income.size();
    return std::max(MIN_LIMIT, LIMIT_FACTOR * average);
}

long sMoneylender::interest() const {
    return Debt * INTEREST_PERCENT / 100;
}

long sMoneylender::due() const {
    if (!owes()) return 0;
    const long part = WeeksLeft > 1 ? std::min(Debt, Loan / LOAN_WEEKS) : Debt;
    return Overdue + part + interest();
}

bool sMoneylender::borrow(long amount) {
    if (amount <= 0 || amount > limit()) return false;
    Debt = Loan = amount;
    WeeksLeft = LOAN_WEEKS;
    Overdue = 0;
    Missed = 0;
    Shortfall = false;
    g_Game->gold().misc_credit(amount);      // a loan is no income: no taxes on it
    return true;
}

long sMoneylender::repay(long amount) {
    amount = std::min(amount, Overdue + Debt);
    amount = std::min<long>(amount, std::max(0L, (long)g_Game->gold().ival()));
    if (amount <= 0 || !g_Game->gold().misc_debit(amount)) return 0;
    settle(amount);
    return amount;
}

void sMoneylender::settle(long value) {
    const long overdue = std::min(value, Overdue);
    Overdue -= overdue;
    value -= overdue;
    Debt -= std::min(value, Debt);
    if (Overdue == 0) Missed = 0;
    if (Debt == 0) {
        WeeksLeft = 0;
        if (Overdue == 0) Loan = 0;
    }
}

long sMoneylender::slave_value(sGirl& girl) const {
    return g_Game->tariff().slave_sell_price(girl) * SLAVE_SHARE / 100;
}

bool sMoneylender::settle_with_slave(sGirl& girl) {
    if (!girl.is_slave() || girl.is_dead() || !girl.m_Building) return false;
    const long value = slave_value(girl);
    auto gone = girl.m_Building->remove_girl(&girl);
    if (!gone) return false;
    // stage 3b: a slave without papers tells what was done to her
    law::testify(*gone);
    // he sells her on: a unique girl may turn up again in town or at the market
    gone->m_DayJob = gone->m_NightJob = JOB_RESTING;
    g_Game->girl_pool().GiveGirl(std::move(gone));
    settle(value);
    return true;
}

bool sMoneylender::can_take(const cBuilding& building) const {
    if (building_price(building) <= 0 || building.num_girls() > 0) return false;
    if (building.type() == BuildingType::BROTHEL) {
        int brothels = 0;
        for (auto& b : g_Game->buildings().buildings()) {
            if (b->type() == BuildingType::BROTHEL) ++brothels;
        }
        if (brothels <= 1) return false;
    }
    return true;
}

long sMoneylender::building_value(const cBuilding& building) const {
    return building_price(building) * BUILDING_SHARE / 100;
}

bool sMoneylender::settle_with_building(cBuilding& building) {
    if (!can_take(building)) return false;
    const long value = building_value(building);
    if (!g_Game->buildings().RemoveBuilding(&building)) return false;
    settle(value);
    return true;
}

void sMoneylender::savings_week() {
    const long savings = g_Game->GetBankMoney();
    if (savings <= 0) return;
    if (g_Dice.percent(DEFAULT_CHANCE)) {
        const long lost = savings * g_Dice.in_range(DEFAULT_LOSS_MIN, DEFAULT_LOSS_MAX) / 100;
        g_Game->WithdrawFromBank(lost);
        std::stringstream ss;
        ss << "A debtor the moneylender lent your savings to cannot pay: you lose " << lost
           << " gold. Instead of the gold, he offers you a woman of his family as a debt slave.";
        g_Game->push_message(ss.str(), COLOR_WARNING);
        // the debtor's daughter or wife, as a debt slave for good; the event keeps her alive until the player decides
        if (auto girl = moneylender::debt_slave()) girl->TriggerEvent(events::GIRL_DEBT_OFFER_SAVINGS);
        return;
    }
    const long gain = savings * SAVINGS_RATE_PERMILLE / 1000;
    g_Game->DepositInBank(gain);
    g_Game->gold().bank_interest(gain);     // not added to the gold on hand, only recorded
}

void sMoneylender::missed_week(long due_now) {
    // the installment becomes overdue, with a penalty
    const long part = due_now - Overdue - interest();
    Overdue = due_now + std::max(0L, part) * PENALTY_PERCENT / 100;
    Debt -= std::min(Debt, part);
    if (WeeksLeft > 0) --WeeksLeft;
    // a small debt that he took over himself does not go past the reminder
    if (Shortfall && Overdue + Debt <= SHORTFALL_PATIENCE) Missed = 0;
    ++Missed;
    std::stringstream ss;
    switch (Missed) {
        case REMINDER:
            ss << "The moneylender reminds you that you owe him " << Overdue << " gold, a tenth more for being late. "
               << "Pay it at his house in town.";
            if (Shortfall) {
                ss << " He waits as long as you owe him at most " << SHORTFALL_PATIENCE
                   << " gold; above that, he sends his collector.";
            }
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        case COLLECTOR: {
            sGang* guards = nullptr;
            sGang* biggest = nullptr;
            for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
                if (gang->m_MissionID == MISS_GUARDING && gang->m_Num >= GUARDS_AGAINST_COLLECTOR) guards = gang.get();
                if (!biggest || gang->m_Num > biggest->m_Num) biggest = gang.get();
            }
            if (guards) {
                ss << "The moneylender's collector comes for the " << Overdue << " gold you owe, but your gang "
                   << guards->name() << " throws him out. The debt stays.";
            } else {
                const long cash = std::min<long>(Overdue, std::max(0L, (long)g_Game->gold().ival()));
                if (cash > 0 && g_Game->gold().misc_debit(cash)) settle(cash);
                ss << "The moneylender's collector comes for his gold";
                if (cash > 0) ss << " and takes the " << cash << " gold he finds";
                if (biggest) {
                    const int lost = std::max(1, biggest->m_Num / COLLECTOR_BEATING);
                    biggest->m_Num -= lost;
                    ss << ". His thugs beat up your gang " << biggest->name() << ": " << lost
                       << (lost == 1 ? " man is" : " men are") << " out for good";
                    if (biggest->m_Num <= 0) g_Game->gang_manager().RemoveGang(biggest);
                }
                ss << ". You still owe " << Overdue << " gold.";
            }
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        }
        case LAST_CHANCE:
            ss << "LAST CHANCE: the moneylender wants the " << Overdue << " gold you owe by the end of next week. "
               << "If you cannot pay, give him slaves (he takes them for " << SLAVE_SHARE << "% of their price) or an "
               << "empty building (for " << BUILDING_SHARE << "% of its price) at his house in town. If you do not, "
               << "he sends someone you will not see coming.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            g_Game->PushEvent(events::MONEYLENDER_LAST_CHANCE);
            break;
        default:
            Dead = true;
            g_Game->push_message("The moneylender's assassin finds you. Your debts die with you.", COLOR_WARNING);
            g_Game->PushEvent(events::MONEYLENDER_ASSASSIN);
            break;
    }
}

long sMoneylender::average_profit() const {
    if (Profit.empty()) return 0;
    long total = 0;
    for (long week : Profit) total += week;
    return total / (long)Profit.size();
}

void sMoneylender::week_end(long income, long profit) {
    Income.push_front(income);
    while ((int)Income.size() > INCOME_WEEKS) Income.pop_back();
    Profit.push_front(profit);
    while ((int)Profit.size() > INCOME_WEEKS) Profit.pop_back();

    savings_week();

    if (!owes() || Dead) return;
    const long due_now = due();
    if (g_Game->gold().ival() >= due_now && g_Game->gold().misc_debit(due_now)) {
        const long part = due_now - Overdue - interest();
        Overdue = 0;
        Missed = 0;
        Debt -= std::min(Debt, part);
        if (WeeksLeft > 0) --WeeksLeft;
        if (Debt == 0) {
            Loan = 0;
            WeeksLeft = 0;
            g_Game->push_message("You pay the moneylender the last " + std::to_string(due_now) +
                                 " gold. You owe him nothing now.", COLOR_POSITIVE);
        } else {
            g_Game->push_message("You pay the moneylender " + std::to_string(due_now) + " gold. You still owe him " +
                                 std::to_string(Debt) + ".", COLOR_NEUTRAL);
        }
        return;
    }
    missed_week(due_now);
}

long sMoneylender::cover_shortfall() {
    const long missing = -std::min(0L, (long)g_Game->gold().ival());
    if (missing <= 0 || Dead) return 0;
    const int weeks = (int)g_Game->get_weeks_played();
    if (weeks < SHORTFALL_GRACE_WEEKS) {
        const int left = SHORTFALL_GRACE_WEEKS - weeks;
        g_Game->push_message("You owe the town " + std::to_string(missing) + " gold that you do not have. It waits for " +
                             std::to_string(left) + (left == 1 ? " more week" : " more weeks") +
                             "; then the moneylender takes the debt over, and he wants it back with interest.",
                             COLOR_WARNING);
        return 0;
    }
    const bool owed = owes();
    if (!owed) Shortfall = true;
    g_Game->gold().misc_credit(missing);
    // all that is not overdue is paid in new installments, the first one next week
    Debt += missing;
    Loan = Debt;
    WeeksLeft = LOAN_WEEKS;
    std::stringstream ss;
    ss << "You cannot pay " << missing << " gold of what you owe this week. The moneylender pays it for you";
    if (owed) ss << " and adds it to your debt. You owe him " << Overdue + Debt << " gold now, ";
    else ss << ", and now you owe him. ";
    ss << (owed ? "in " : "He wants it back in ") << LOAN_WEEKS << " weekly installments with " << INTEREST_PERCENT
       << "% interest: " << due() << " gold next week. If you do not pay";
    if (Shortfall) ss << " and owe him more than " << SHORTFALL_PATIENCE << " gold";
    ss << ", he sends his collector and, in the end, an assassin. You can also pay him with slaves or an empty "
       << "building at his house in town.";
    g_Game->push_message(ss.str(), COLOR_WARNING);
    return missing;
}

void sMoneylender::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Debt", (int64_t)Debt);
    el.SetAttribute("Loan", (int64_t)Loan);
    el.SetAttribute("WeeksLeft", WeeksLeft);
    el.SetAttribute("Overdue", (int64_t)Overdue);
    el.SetAttribute("Missed", Missed);
    el.SetAttribute("Shortfall", Shortfall);
    auto weeks = [](const std::deque<long>& list) {
        std::string text;
        for (long week : list) text += (text.empty() ? "" : " ") + std::to_string(week);
        return text;
    };
    el.SetAttribute("Income", weeks(Income).c_str());
    el.SetAttribute("Profit", weeks(Profit).c_str());
}

void sMoneylender::load(const tinyxml2::XMLElement* el) {
    *this = sMoneylender{};
    if (!el) return;
    int64_t value = 0;
    if (el->QueryInt64Attribute("Debt", &value) == tinyxml2::XML_SUCCESS) Debt = (long)value;
    if (el->QueryInt64Attribute("Loan", &value) == tinyxml2::XML_SUCCESS) Loan = (long)value;
    el->QueryIntAttribute("WeeksLeft", &WeeksLeft);
    if (el->QueryInt64Attribute("Overdue", &value) == tinyxml2::XML_SUCCESS) Overdue = (long)value;
    el->QueryIntAttribute("Missed", &Missed);
    el->QueryBoolAttribute("Shortfall", &Shortfall);
    auto weeks = [&](const char* name, std::deque<long>& list) {
        if (const char* text = el->Attribute(name)) {
            std::stringstream ss(text);
            long week;
            while (ss >> week) list.push_back(week);
        }
    };
    weeks("Income", Income);
    weeks("Profit", Profit);
}
