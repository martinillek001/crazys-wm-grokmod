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

#include "CustomerDebts.h"
#include <algorithm>
#include <sstream>
#include <tinyxml2.h>
#include "Audience.h"
#include "Household.h"
#include "IGame.h"
#include "cGold.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cRng.h"
#include "Moneylender.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "xml/util.h"
#include "CLog.h"


namespace customer_debts {
std::string trade(int social_class) {
    if (social_class == 1) {
        return g_Dice.select_text({"a merchant's son", "a young lord", "a ship owner", "a banker"});
    }
    if (social_class == 2) {
        return g_Dice.select_text({"a carpenter", "a clerk", "a baker", "a smith", "a tailor", "an innkeeper"});
    }
    return g_Dice.select_text({"a docker", "a sailor", "a fisherman", "a porter", "a stable hand", "a day labourer"});
}

namespace {
    int repay_chance(int social_class) {
        if (social_class == 1) return REPAY_CHANCE_RICH;
        if (social_class == 2) return REPAY_CHANCE_MIDDLE;
        return REPAY_CHANCE_POOR;
    }

    std::string capitalized(std::string text) {
        if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
        return text;
    }
}
}

int customer_debts::sell_value(int amount) {
    return (amount * SELL_PERCENT + 99) / 100;
}

using namespace customer_debts;

int sDebtBook::add(int social_class, int missing, const std::string& building) {
    if (missing <= 0) return 0;
    sDebtor debtor;
    debtor.Who = trade(social_class);
    debtor.Class = social_class;
    debtor.Amount = missing + missing * PENALTY_PERCENT / 100;
    debtor.Building = building;
    Debtors.push_back(debtor);
    return debtor.Amount;
}

long sDebtBook::total() const {
    long sum = HasPending ? Pending.Amount : 0;
    for (auto& debtor : Debtors) sum += debtor.Amount;
    return sum;
}

std::vector<std::string> sDebtBook::week_end() {
    std::vector<std::string> report;
    // a debtor whose event was not answered: his note goes to the moneylender
    if (HasPending) {
        resolve(SELL);
    }

    std::vector<sDebtor> due;
    long repaid = 0;
    int repaid_count = 0;
    for (auto it = Debtors.begin(); it != Debtors.end();) {
        ++it->Weeks;
        if (g_Dice.percent(repay_chance(it->Class))) {
            repaid += it->Amount;
            ++repaid_count;
            it = Debtors.erase(it);
        } else if (it->Weeks >= DUE_WEEKS) {
            due.push_back(*it);
            it = Debtors.erase(it);
        } else {
            ++it;
        }
    }
    if (repaid > 0) {
        g_Game->gold().brothel_work(repaid);
        std::stringstream ss;
        ss << repaid_count << (repaid_count == 1 ? " customer paid his debt" : " customers paid their debts")
           << " to you: " << repaid << " gold.";
        report.push_back(ss.str());
    }
    if (due.empty()) return report;

    // the biggest debt is for the player to decide; the moneylender buys the others' notes
    std::sort(due.begin(), due.end(), [](const sDebtor& a, const sDebtor& b) { return a.Amount > b.Amount; });
    const std::size_t asked = due.front().Amount >= MIN_QUESTION ? 1 : 0;
    if (asked) {
        Pending = due.front();
        Pending.HasGold = g_Dice.percent(COLLECT_CHANCE);
        HasPending = true;
    }
    long sold = 0;
    for (std::size_t i = asked; i < due.size(); ++i) sold += sell_value(due[i].Amount);
    if (sold > 0) {
        const std::size_t notes = due.size() - asked;
        g_Game->gold().brothel_work(sold);
        std::stringstream ss;
        ss << "The moneylender bought " << notes << (notes == 1 ? " note" : " notes")
           << " of customers who did not pay you for " << sold << " gold.";
        report.push_back(ss.str());
    }
    if (asked) g_Game->audiences().comes(audience::EGuest::DEBTOR);
    return report;
}

bool sDebtBook::can_collect() const {
    return HasPending && !g_Game->gang_manager().GetPlayerGangs().empty();
}

bool sDebtBook::can_take_daughter() const {
    return HasPending && Pending.Amount >= DAUGHTER_MIN_DEBT;
}

std::string sDebtBook::resolve(int choice) {
    if (!HasPending) return "";
    std::stringstream ss;
    const sDebtor debtor = Pending;
    HasPending = false;
    Pending = sDebtor{};
    cPlayer& player = g_Game->player();
    if (choice == COLLECT && !g_Game->gang_manager().GetPlayerGangs().empty()) {
        player.suspicion(COLLECT_SUSPICION, "collecting debts");
        if (debtor.HasGold) {
            g_Game->gold().misc_credit(debtor.Amount);
            ss << "Your men pay " << debtor.Who << " a visit. He finds the " << debtor.Amount << " gold he owes you.";
        } else {
            ss << "Your men beat " << debtor.Who << " black and blue, but there is no gold to be found.";
        }
    } else if (choice == DAUGHTER && debtor.Amount >= DAUGHTER_MIN_DEBT) {
        auto girl = moneylender::debt_slave();
        if (girl) {
            player.suspicion(DAUGHTER_SUSPICION, "taking a debtor's daughter");
            player.evil(DAUGHTER_EVIL);
            ss << capitalized(debtor.Who) << " signs his daughter " << girl->FullName() << " over to you as a debt slave for his debt of "
               << debtor.Amount << " gold. ";
            girl->AddMessage("${name}'s father owed you " + std::to_string(debtor.Amount) +
                             " gold for a night in your brothel, so he gave her to you as a debt slave.",
                             EImageBaseType::PROFILE, EVENT_DUNGEON);
            ss << g_Game->household().arrive(std::move(girl), DUNGEON_NEWSLAVE);
        }
    } else if (choice == FORGIVE) {
        player.disposition(FORGIVE_GOOD);
        ss << "You tear up the note of " << debtor.Who << ". Word gets around that you are a fair one.";
    } else {
        const int value = g_Game->audiences().dearer(sell_value(debtor.Amount));
        g_Game->gold().misc_credit(value);
        ss << "The moneylender buys the note of " << debtor.Who << " for " << value << " gold. Collecting it is his "
           << "business now.";
    }
    return ss.str();
}

void sDebtBook::save(tinyxml2::XMLElement& el) const {
    auto write = [&](const sDebtor& debtor, const char* name) {
        auto& d = PushNewElement(el, name);
        d.SetAttribute("Who", debtor.Who.c_str());
        d.SetAttribute("Class", debtor.Class);
        d.SetAttribute("Amount", debtor.Amount);
        d.SetAttribute("Weeks", debtor.Weeks);
        d.SetAttribute("Building", debtor.Building.c_str());
        if (debtor.HasGold) d.SetAttribute("HasGold", true);
    };
    for (auto& debtor : Debtors) write(debtor, "Debtor");
    if (HasPending) write(Pending, "Pending");
}

void sDebtBook::load(const tinyxml2::XMLElement* el) {
    Debtors.clear();
    HasPending = false;
    Pending = sDebtor{};
    if (!el) return;
    auto read = [](const tinyxml2::XMLElement& d) {
        sDebtor debtor;
        if (const char* who = d.Attribute("Who")) debtor.Who = who;
        debtor.Class = d.IntAttribute("Class", 3);
        debtor.Amount = d.IntAttribute("Amount", 0);
        debtor.Weeks = d.IntAttribute("Weeks", 0);
        if (const char* building = d.Attribute("Building")) debtor.Building = building;
        debtor.HasGold = d.BoolAttribute("HasGold", false);
        return debtor;
    };
    for (auto* d = el->FirstChildElement("Debtor"); d; d = d->NextSiblingElement("Debtor")) {
        Debtors.push_back(read(*d));
    }
    if (auto* p = el->FirstChildElement("Pending")) {
        Pending = read(*p);
        HasPending = true;
    }
}
