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

#ifndef WM_MONEYLENDER_H
#define WM_MONEYLENDER_H

#include <deque>
#include <memory>
#include <string>
#include "Constants.h"

namespace tinyxml2 {
    class XMLElement;
}
class sGirl;
class cBuilding;

/*!
 * Stage 2c: the moneylender takes the place of the bank. He lends to the player, keeps the player's savings and lends
 * them on, and he is the only way to lose the game. A debt has no term: he is content as long as the interest is paid,
 * and what is not paid of it is added to the debt. Only a debt above `DEBT_LIMIT` makes him act, from reminders through
 * a collector and a last chance to the assassin, until it is down to the limit again. Gold that the player owes the
 * town becomes such a debt too.
 */
namespace moneylender {
    /// the weekly interest on the debt, in percent
    constexpr int INTEREST_PERCENT = 4;
    /// He leaves the player alone while the debt is at most this much. Above it, he takes a step each week.
    constexpr long DEBT_LIMIT = 10000;
    /// from this debt on, the player is warned that the limit is near
    constexpr long DEBT_WARNING = 7500;
    /// the player can borrow this much at least, so that he can borrow at the start
    constexpr long MIN_LIMIT = 2000;
    /// ...or this many times his average weekly income of the last `INCOME_WEEKS` weeks, but never above `DEBT_LIMIT`
    constexpr int LIMIT_FACTOR = 4;
    constexpr int INCOME_WEEKS = 4;
    /// Whoever cannot pay the town (a fine, the wages) owes the gold to the moneylender from then on, after the first
    /// weeks of a game: until then nobody asks for it.
    constexpr int SHORTFALL_GRACE_WEEKS = 8;
    /// the collector beats up a gang: it loses this part of its men (1 / 3)
    constexpr int COLLECTOR_BEATING = 3;
    /// a gang on guard with at least this many men drives the collector away
    constexpr int GUARDS_AGAINST_COLLECTOR = 5;
    /// what the moneylender gives for a slave, in percent of what she sells for; for a building, of its price
    constexpr int SLAVE_SHARE = 70;
    constexpr int BUILDING_SHARE = 50;
    /// the savings earn this much a week (in tenths of a percent: 15 = 1.5%)...
    constexpr int SAVINGS_RATE_PERMILLE = 15;
    /// ...but each week, with this chance in percent, a debtor does not pay and the savings lose 10 to 30%
    constexpr int DEFAULT_CHANCE = 3;
    constexpr int DEFAULT_LOSS_MIN = 10;
    constexpr int DEFAULT_LOSS_MAX = 30;

    /// Each week, a casino with a dealer on duty has this chance (in tenths of a percent) of a woman who lost more
    /// than she has and offers herself as a debt slave; twice as much when its players may play on credit.
    constexpr int CASINO_DEBTOR_PERMILLE = 125;
    constexpr int CASINO_DEBTOR_CREDIT_PERMILLE = 250;
    /// playing on credit draws the guard's attention: suspicion each week, for each casino that allows it
    constexpr int CREDIT_SUSPICION = 1;

    /// What he does about a debt above the limit, by the weeks in a row that it is there.
    enum EStep { CONTENT = 0, REMINDER = 1, SECOND_REMINDER = 2, COLLECTOR = 3, LAST_CHANCE = 4, ASSASSIN = 5 };
    /// A step in a few words, for the screens.
    const char* step_name(int step);

    /// A new woman who is a debt slave by law (with papers), e.g. a debtor's daughter. She is in no pool or building:
    /// whoever gets her decides where she goes.
    std::shared_ptr<sGirl> debt_slave(SpawnReason reason = SpawnReason::KIDNAPPED);

    /// The end of the week in the casinos: the suspicion for playing on credit, and the women in debt.
    void casino_week();

    /// The player is told how long his gold lasts when it is at most this many weeks.
    constexpr int RUNWAY_WEEKS = 8;
    /// For how many weeks the player's gold lasts if he goes on losing as much as in the last weeks (the average of
    /// `INCOME_WEEKS`); -1 if he does not lose any, or if there is no more than one week to judge by.
    int runway();
    /// " At this rate your gold lasts for about 3 more weeks. ..." for the end of the week; empty if there is no hurry.
    std::string runway_text();
    /// The player's building that lost the most gold last week, or nullptr if none did.
    const cBuilding* worst_building();

    /// The price of a building for the moneylender, by its type; 0 for a building he does not take (the house).
    long building_price(const cBuilding& building);
}

/// The player's business with the moneylender. The savings are the game's bank money (IGame::GetBankMoney).
struct sMoneylender {
    long Debt = 0;          ///< what the player owes, with the interest he did not pay
    int Step = 0;           ///< weeks in a row with a debt above the limit, see moneylender::EStep
    bool Warned = false;    ///< the player was told that his debt is near the limit
    bool Dead = false;      ///< the assassin came: the game is over
    std::deque<long> Income;    ///< the player's income of the last weeks, the newest first
    std::deque<long> Profit;    ///< ...and his profit: he knows the player's books (the court and the rivals use it)
    std::deque<long> Change;    ///< how much the player's gold changed in the week end, without what he was lent

    /// The player's average weekly profit over the last `INCOME_WEEKS` weeks (0 without any).
    long average_profit() const;

    void note_change(long change);

    /// How much the player may borrow now: 4 times his average weekly income, at least 2 000 and at most
    /// `DEBT_LIMIT`. Nothing while he owes.
    long limit() const;
    bool owes() const { return Debt > 0; }
    bool above_limit() const { return Debt > moneylender::DEBT_LIMIT; }
    /// The interest at the end of this week.
    long interest() const;

    /// Borrows `amount`: gives the player the gold. False if he owes already or asks for more than the limit.
    bool borrow(long amount);
    /// Pays up to `amount` of the debt. Returns what was paid.
    long repay(long amount);

    /// What the moneylender gives for her: 70% of what she sells for.
    long slave_value(sGirl& girl) const;
    /// Gives her to the moneylender against the debt. False if she is no slave of yours.
    bool settle_with_slave(sGirl& girl);
    /// Whether he takes this building: an empty one, not the house and not your last brothel.
    bool can_take(const cBuilding& building) const;
    long building_value(const cBuilding& building) const;
    /// Gives him the building against the debt. False if he does not take it.
    bool settle_with_building(cBuilding& building);

    /// The end of the week: notes the week's income, pays the savings their interest (or loses some of them) and
    /// takes the interest on the debt. What the player cannot pay of it is added to the debt.
    void week_end(long income, long profit = 0);

    /// The end of the week, after the interest: if the player's gold is below nothing, the moneylender pays what is
    /// missing and adds it to the debt. Not in the first weeks of the game. Returns what he paid.
    long cover_shortfall();

    /// The end of the week, when all of the debt is known: warns the player near the limit, and above it moves him a
    /// step closer to the assassin.
    void check_limit();

    void save(tinyxml2::XMLElement& el) const;
    void load(const tinyxml2::XMLElement* el);

private:
    void savings_week();
    void take_step();
    void settle(long value);
};

#endif //WM_MONEYLENDER_H
