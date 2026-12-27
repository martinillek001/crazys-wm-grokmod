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
#include "Audience.h"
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
        if (auto girl = debt_slave(SpawnReason::CUSTOMER)) g_Game->audiences().comes(audience::EGuest::CASINO, std::move(girl));
    }
}

const char* step_name(int step) {
    switch (step) {
        case CONTENT:         return "He is content";
        case REMINDER:        return "Reminder sent";
        case SECOND_REMINDER: return "Second reminder";
        case COLLECTOR:       return "Collector came";
        default:              return "Last chance";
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

int moneylender::runway() {
    const auto& change = g_Game->moneylender().Change;
    const long gold = g_Game->gold().ival();
    if (change.size() < 2 || gold <= 0) return -1;
    long total = 0;
    for (long week : change) total += week;
    const long average = total / (long)change.size();
    return average < 0 ? (int)std::min(9999L, gold / -average) : -1;
}

const cBuilding* moneylender::worst_building() {
    const cBuilding* worst = nullptr;
    for (auto& building : g_Game->buildings().buildings()) {
        if (building->cash_profit() < (worst ? worst->cash_profit() : 0)) worst = building.get();
    }
    return worst;
}

std::string moneylender::runway_text() {
    const int weeks = runway();
    if (weeks < 0 || weeks > RUNWAY_WEEKS) return "";
    std::string text = weeks < 1 ? " At this rate your gold does not last another week."
                                 : " At this rate your gold lasts for about " + std::to_string(weeks) +
                                   (weeks == 1 ? " more week." : " more weeks.");
    if (const cBuilding* worst = worst_building()) {
        text += " " + worst->name() + " cost you the most: " + std::to_string(-worst->cash_profit()) + " gold.";
    }
    return text;
}

using namespace moneylender;

long sMoneylender::limit() const {
    if (owes()) return 0;
    long total = 0;
    for (long week : Income) total += std::max(0L, week);
    const long average = Income.empty() ? 0 : total / (long)Income.size();
    return std::min(DEBT_LIMIT, std::max(MIN_LIMIT, LIMIT_FACTOR * average));
}

long sMoneylender::interest() const {
    return owes() ? std::max(1L, Debt * INTEREST_PERCENT / 100) : 0;
}

bool sMoneylender::borrow(long amount) {
    if (amount <= 0 || amount > limit()) return false;
    Debt = amount;
    Step = CONTENT;
    // the terms, with the limit, are on his card and in his answer
    Warned = Debt >= DEBT_WARNING;
    g_Game->gold().misc_credit(amount);      // a loan is no income: no taxes on it
    return true;
}

long sMoneylender::repay(long amount) {
    amount = std::min(amount, Debt);
    amount = std::min<long>(amount, std::max(0L, (long)g_Game->gold().ival()));
    if (amount <= 0 || !g_Game->gold().misc_debit(amount)) return 0;
    settle(amount);
    return amount;
}

void sMoneylender::settle(long value) {
    Debt -= std::min(value, Debt);
    if (!above_limit()) Step = CONTENT;
    if (Debt < DEBT_WARNING) Warned = false;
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
    const auto& all = g_Game->buildings().buildings();
    const auto it = std::find_if(all.begin(), all.end(), [&](const auto& b) { return b.get() == &building; });
    const int index = (int)(it - all.begin());
    if (!g_Game->buildings().RemoveBuilding(&building)) return false;
    g_Game->audiences().building_sold(index);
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

void sMoneylender::take_step() {
    ++Step;
    const std::string limit = std::to_string(DEBT_LIMIT);
    std::stringstream ss;
    switch (Step) {
        case REMINDER:
            ss << "The moneylender reminds you: you owe him " << Debt << " gold, and he lets nobody owe more than "
               << limit << ". Pay at least " << Debt - DEBT_LIMIT << " gold at his house in town. If your debt stays "
               << "above " << limit << ", he reminds you once more, then his collector comes, then you get a last "
               << "chance, and after that an assassin.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        case SECOND_REMINDER:
            ss << "The moneylender reminds you for the second time: you owe him " << Debt << " gold, "
               << Debt - DEBT_LIMIT << " more than he allows. Next week he sends his collector.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        case COLLECTOR: {
            sGang* guards = nullptr;
            sGang* biggest = nullptr;
            for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
                if (gang->m_MissionID == MISS_GUARDING && gang->m_Num >= GUARDS_AGAINST_COLLECTOR) guards = gang.get();
                if (!biggest || gang->m_Num > biggest->m_Num) biggest = gang.get();
            }
            const long wanted = Debt - DEBT_LIMIT;
            if (guards) {
                ss << "The moneylender's collector comes for the " << wanted << " gold you owe above the limit, but "
                   << "your gang " << guards->name() << " throws him out. The debt stays.";
            } else {
                const long cash = std::min<long>(wanted, std::max(0L, (long)g_Game->gold().ival()));
                if (cash > 0 && g_Game->gold().misc_debit(cash)) settle(cash);
                ss << "The moneylender's collector comes for his gold";
                if (cash > 0) ss << " and takes " << cash << " gold";
                if (biggest) {
                    const int lost = std::max(1, biggest->m_Num / COLLECTOR_BEATING);
                    biggest->m_Num -= lost;
                    ss << ". His thugs beat up your gang " << biggest->name() << ": " << lost
                       << (lost == 1 ? " man is" : " men are") << " out for good";
                    if (biggest->m_Num <= 0) g_Game->gang_manager().RemoveGang(biggest);
                }
                ss << ". You still owe " << Debt << " gold.";
            }
            if (above_limit()) ss << " It must fall to " << limit << ", or next week is your last chance.";
            else ss << " That is within his limit: he leaves you alone.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        }
        case LAST_CHANCE:
            ss << "LAST CHANCE: you owe the moneylender " << Debt << " gold. By the end of next week it must be "
               << limit << " at most. If you cannot pay, give him slaves (he takes them for " << SLAVE_SHARE
               << "% of their price) or an empty building (for " << BUILDING_SHARE << "% of its price) at his house in "
               << "town. If you do not, he sends someone you will not see coming.";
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

void sMoneylender::check_limit() {
    if (Dead) return;
    if (above_limit()) {
        take_step();
        return;
    }
    Step = CONTENT;
    if (Debt < DEBT_WARNING) {
        Warned = false;
    } else if (!Warned) {
        Warned = true;
        g_Game->push_message("You owe the moneylender " + std::to_string(Debt) + " gold. He is content with the "
                             "interest while you owe him at most " + std::to_string(DEBT_LIMIT) + ". Above that he "
                             "sends reminders, then his collector and, in the end, an assassin.", COLOR_WARNING);
    }
}

void sMoneylender::note_change(long change) {
    Change.push_front(change);
    while ((int)Change.size() > INCOME_WEEKS) Change.pop_back();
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
    const long wanted = interest();
    const long paid = std::min<long>(wanted, std::max(0L, (long)g_Game->gold().ival()));
    if (paid > 0) g_Game->gold().misc_debit(paid);
    Debt += wanted - paid;
    std::stringstream ss;
    if (paid == wanted) {
        ss << "You pay the moneylender " << paid << " gold of interest. You owe him " << Debt << ".";
    } else {
        ss << "You cannot pay the moneylender " << wanted - paid << " gold of his interest. He adds it to your debt: "
           << "you owe him " << Debt << " gold now.";
    }
    g_Game->push_message(ss.str(), paid == wanted ? COLOR_NEUTRAL : COLOR_WARNING);
}

long sMoneylender::cover_shortfall() {
    const long missing = -std::min(0L, (long)g_Game->gold().ival());
    if (missing <= 0 || Dead) return 0;
    const int weeks = (int)g_Game->get_weeks_played();
    if (weeks < SHORTFALL_GRACE_WEEKS) {
        const int left = SHORTFALL_GRACE_WEEKS - weeks;
        g_Game->push_message("You owe the town " + std::to_string(missing) + " gold that you do not have. It waits for " +
                             std::to_string(left) + (left == 1 ? " more week" : " more weeks") +
                             "; then the moneylender takes the debt over, at " + std::to_string(INTEREST_PERCENT) +
                             "% interest a week.",
                             COLOR_WARNING);
        return 0;
    }
    const bool owed = owes();
    g_Game->gold().misc_credit(missing);
    Debt += missing;
    std::stringstream ss;
    ss << "You cannot pay " << missing << " gold of what you owe this week. The moneylender pays it for you";
    if (owed) ss << " and adds it to your debt. You owe him " << Debt << " gold now, at ";
    else ss << ", and now you owe him. He wants ";
    ss << INTEREST_PERCENT << "% interest a week: " << interest() << " gold next week. You may pay the debt back when "
       << "you like, but never owe him more than " << DEBT_LIMIT << " gold.";
    g_Game->push_message(ss.str(), COLOR_WARNING);
    return missing;
}

void sMoneylender::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Debt", (int64_t)Debt);
    el.SetAttribute("Step", Step);
    el.SetAttribute("Warned", Warned);
    auto weeks = [](const std::deque<long>& list) {
        std::string text;
        for (long week : list) text += (text.empty() ? "" : " ") + std::to_string(week);
        return text;
    };
    el.SetAttribute("Income", weeks(Income).c_str());
    el.SetAttribute("Profit", weeks(Profit).c_str());
    el.SetAttribute("Change", weeks(Change).c_str());
}

void sMoneylender::load(const tinyxml2::XMLElement* el) {
    *this = sMoneylender{};
    if (!el) return;
    int64_t value = 0;
    if (el->QueryInt64Attribute("Debt", &value) == tinyxml2::XML_SUCCESS) Debt = (long)value;
    // a save from the time of the installments: what was overdue is a part of the debt, and the steps start anew
    if (el->QueryInt64Attribute("Overdue", &value) == tinyxml2::XML_SUCCESS) Debt += (long)value;
    el->QueryIntAttribute("Step", &Step);
    el->QueryBoolAttribute("Warned", &Warned);
    auto weeks = [&](const char* name, std::deque<long>& list) {
        if (const char* text = el->Attribute(name)) {
            std::stringstream ss(text);
            long week;
            while (ss >> week) list.push_back(week);
        }
    };
    weeks("Income", Income);
    weeks("Profit", Profit);
    weeks("Change", Change);
}
