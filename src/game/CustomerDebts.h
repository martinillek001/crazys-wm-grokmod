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

#ifndef WM_CUSTOMERDEBTS_H
#define WM_CUSTOMERDEBTS_H

#include <string>
#include <vector>

namespace tinyxml2 {
    class XMLElement;
}

/*!
 * Stage R2: the customers who owe the house. A customer asks the price first; one who cannot pay for the girl he wants
 * leaves. A few (drunk, stupid) take her anyway: they pay what they have and sign a note for the rest and a penalty.
 * Most pay within a few weeks; for one who does not, the player decides: sell the note to the moneylender, send a
 * gang, take his daughter as a debt slave (a big debt only) or forgive him. That note waits for him in his house
 * (Audience.h); if he has no time for it, the moneylender buys it too.
 */
namespace customer_debts {
    /// the note is for what he did not pay and this much more, in percent
    constexpr int PENALTY_PERCENT = 50;
    /// he has this many weeks to pay
    constexpr int DUE_WEEKS = 4;
    /// each week, he pays it all with this chance, by his class
    constexpr int REPAY_CHANCE_POOR = 25;
    constexpr int REPAY_CHANCE_MIDDLE = 50;
    constexpr int REPAY_CHANCE_RICH = 90;
    /// the moneylender buys a note for this much of it, in percent
    constexpr int SELL_PERCENT = 50;
    /// a smaller note is not worth a question: he buys it like the others
    constexpr int MIN_QUESTION = 20;
    /// what he pays for a note, at least 1 gold
    int sell_value(int amount);
    /// a gang gets the gold with this chance; the guard notices
    constexpr int COLLECT_CHANCE = 50;
    constexpr int COLLECT_SUSPICION = 1;
    /// from this debt on, the player may take the debtor's daughter as a debt slave (with papers)
    constexpr int DAUGHTER_MIN_DEBT = 300;
    constexpr int DAUGHTER_SUSPICION = 3;
    constexpr int DAUGHTER_EVIL = 5;
    constexpr int FORGIVE_GOOD = 2;

    /// The player's choices for the debtor of the week (DebtCollection.lua).
    enum EChoice { SELL = 0, COLLECT = 1, DAUGHTER = 2, FORGIVE = 3 };

    /// What a customer of this class does for a living, for the messages ("a docker").
    std::string trade(int social_class);
}

struct sDebtor {
    std::string Who;        ///< "a docker"
    int Class = 3;          ///< 1 rich, 2 middle class, 3 poor (sCustomer::m_Class)
    int Amount = 0;         ///< what he owes, the penalty included
    int Weeks = 0;          ///< weeks since he signed the note
    std::string Building;   ///< where he did not pay
    bool HasGold = false;   ///< past due: whether a gang would find the gold at his place
};

/// The customers who owe the player.
struct sDebtBook {
    std::vector<sDebtor> Debtors;
    /// the debtor of this week's event, out of `Debtors` until the player decides
    sDebtor Pending;
    bool HasPending = false;

    /// A customer who could not pay `missing` gold of the price: he signs a note for it and the penalty. Returns the
    /// amount of the note.
    int add(int social_class, int missing, const std::string& building);
    long total() const;
    int count() const { return static_cast<int>(Debtors.size()) + (HasPending ? 1 : 0); }

    /// The end of the week: the debtors who pay, and for those past due the event for the biggest debt (the others'
    /// notes go to the moneylender). Returns the lines for the week's report.
    std::vector<std::string> week_end();

    /// The player's choice for the pending debtor (see customer_debts::EChoice). Returns what happened.
    std::string resolve(int choice);
    bool can_collect() const;
    bool can_take_daughter() const;

    void save(tinyxml2::XMLElement& el) const;
    void load(const tinyxml2::XMLElement* el);
};

#endif //WM_CUSTOMERDEBTS_H
