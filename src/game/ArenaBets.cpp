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

#include "ArenaBets.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Patrons.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/casino/cCasino.h"
#include "cGold.h"
#include "cRng.h"
#include "events.h"
#include "interface/constants.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace bets {
namespace {
    constexpr double SURPRISE = 0.20;       ///< how far the town can be wrong about a fight, besides the names it knows
    constexpr double MOST_WRONG = 0.25;

    int margin(bool high) { return high ? HIGH_MARGIN : LOW_MARGIN; }

    std::string gold_text(int gold) { return std::to_string(gold) + " gold"; }

    int rounded(double gold, int step) { return static_cast<int>(gold / step) * step; }

    template<class F>
    void each_casino(F&& f) {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (auto* casino = dynamic_cast<sCasino*>(building.get())) f(*casino);
        }
    }

    /// The casino whose book deals with the noble: the first one with a bookmaker, or the one that has his bet.
    sCasino* house_of_the_noble() {
        sCasino* result = nullptr;
        each_casino([&](sCasino& casino) {
            if (!casino.book().Noble.Noble.empty()) result = &casino;
        });
        return result;
    }

    /// What brings more bets: people who sit in the player's own arena.
    double demand(bool high) {
        int best = -1;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (const auto* business = arena::of(*building)) best = std::max(best, static_cast<int>(business->Class));
        }
        return (1.0 + (best >= 0 ? CLASS_STAKES[best] : 0) / 100.0) * (high ? HIGH_STAKES / 100.0 : 1.0);
    }

    void settle_noble(sCasino& casino) {
        auto& bet = casino.book().Noble;
        auto& league = g_Game->league();
        if (bet.Noble.empty() || !league.cup_week() || !league.cup().Played) return;
        if (bet.Taken) {
            std::string text;
            if (league.cup().Champion != bet.Name) {
                text = bet.Name + " has not won the big tournament. The " + gold_text(bet.Stake) + " of " + bet.Noble + " stay in your casino.";
                g_Game->push_message(text, COLOR_POSITIVE);
            } else {
                const int pays = std::min(bet.Pays, std::max(0, g_Game->gold().ival()));
                g_Game->gold().misc_debit(pays);
                const bool all = pays == bet.Pays;
                g_Game->factions().change(factions::EFaction::NOBILITY, all ? NOBLE_PAID : NOBLE_CHEATED, all ? "a bet you paid at once" : "a bet you could not pay");
                text = bet.Name + " has won the big tournament, and your casino pays " + bet.Noble + " " + gold_text(pays) + ". " +
                       (all ? "The nobility likes a house that pays at once." : "That is not all of it, and the nobility will not forget that.");
                g_Game->push_message(text, COLOR_WARNING);
            }
            casino.AddMessage(text);
        }
        bet = {};
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The book
// ---------------------------------------------------------------------------------------------------------------------
void sBook::save(tinyxml2::XMLElement& root) const {
    auto& el = PushNewElement(root, "Bets");
    if (High) el.SetAttribute("High", true);
    if (Fights) {
        el.SetAttribute("Stakes", Stakes);
        el.SetAttribute("Paid", Paid);
        el.SetAttribute("Fights", Fights);
        if (Short) el.SetAttribute("Short", true);
    }
    if (Noble.Noble.empty()) return;
    auto& bet = PushNewElement(el, "Noble");
    bet.SetAttribute("Name", Noble.Noble.c_str());
    if (Noble.Lady) bet.SetAttribute("Lady", true);
    bet.SetAttribute("Fighter", Noble.Fighter);
    bet.SetAttribute("On", Noble.Name.c_str());
    bet.SetAttribute("Stake", Noble.Stake);
    bet.SetAttribute("Pays", Noble.Pays);
    bet.SetAttribute("Chance", Noble.Chance);
    if (Noble.Taken) bet.SetAttribute("Taken", true);
}

void sBook::load(const tinyxml2::XMLElement& root) {
    *this = {};
    const auto* el = root.FirstChildElement("Bets");
    if (!el) return;
    High = el->BoolAttribute("High", false);
    Stakes = el->IntAttribute("Stakes", 0);
    Paid = el->IntAttribute("Paid", 0);
    Fights = el->IntAttribute("Fights", 0);
    Short = el->BoolAttribute("Short", false);
    const auto* bet = el->FirstChildElement("Noble");
    if (!bet || !bet->Attribute("Name") || !bet->Attribute("On")) return;
    Noble.Noble = bet->Attribute("Name");
    Noble.Lady = bet->BoolAttribute("Lady", false);
    Noble.Fighter = bet->IntAttribute("Fighter", 0);
    Noble.Name = bet->Attribute("On");
    Noble.Stake = bet->IntAttribute("Stake", 0);
    Noble.Pays = bet->IntAttribute("Pays", 0);
    Noble.Chance = bet->DoubleAttribute("Chance", 0);
    Noble.Taken = bet->BoolAttribute("Taken", false);
}

sBook* of(cBuilding& building) {
    auto* casino = dynamic_cast<sCasino*>(&building);
    return casino ? &casino->book() : nullptr;
}

const sBook* of(const cBuilding& building) { return of(const_cast<cBuilding&>(building)); }

double writes(double performance) { return WRITES + WRITES_PERFORMANCE * std::clamp(performance, 0.0, 200.0); }

bool has_bookmaker(const cBuilding& casino) {
    return casino.num_girls_on_job(JOB_BOOKMAKER, false) + casino.num_girls_on_job(JOB_BOOKMAKER, true) > 0;
}

int stakes_of_a_week(bool high) {
    double stakes = STAKES[league::QUALIFICATION] * 10;     // about twenty women
    for (int league = league::GOLD; league < league::QUALIFICATION; ++league) stakes += STAKES[league] * league::PLACES[league] / 2;
    return rounded(stakes * demand(high), 100);
}

void settle(sCasino& casino) {
    settle_noble(casino);
    auto& book = casino.book();
    const double room = book.Room;
    book.Room = 0;
    book.Stakes = book.Paid = book.Fights = 0;
    book.Short = false;
    const auto& fights = g_Game->league().wagers();
    if (room <= 0 || fights.empty()) return;

    // two casinos of the player share the bets of the town
    int books = 1;
    each_casino([&](const sCasino& other) { books += &other != &casino && other.num_girls() > 0 && has_bookmaker(other); });
    const auto stake = [](const league::sWager& fight) { return fight.Cup ? CUP_STAKES : STAKES[fight.League]; };
    double wanted = 0;
    for (const auto& fight : fights) wanted += stake(fight);
    wanted *= demand(book.High) / books;
    const double part = std::min(1.0, room / wanted) * demand(book.High) / books;
    double stakes = 0, paid = 0, surprise = 0;
    const league::sWager* best = nullptr;
    for (const auto& fight : fights) {
        const double put = stake(fight) * part;
        // on the winner by her chance, and more on the one whom the town knows better
        const double wrong = std::clamp(fight.Favour + g_Dice.randomd(2 * SURPRISE) - SURPRISE, -MOST_WRONG, MOST_WRONG);
        const double pays = put * (1 - margin(book.High) / 100.0) * (1 + 4 * wrong * (1 - fight.Chance));
        stakes += put;
        paid += pays;
        if (put - pays > surprise) {
            surprise = put - pays;
            best = &fight;
        }
    }
    book.Stakes = static_cast<int>(std::lround(stakes));
    book.Paid = static_cast<int>(std::lround(paid));
    book.Fights = static_cast<int>(fights.size());
    book.Short = room < wanted;
    if (book.kept() >= 0) casino.m_Finance.gambling_profits(book.kept());
    else casino.m_Finance.arena_costs(-book.kept());

    std::stringstream ss;
    ss << "The town put " << gold_text(book.Stakes) << " on " << book.Fights << " fights of the arena. Your book paid out " << gold_text(book.Paid);
    if (book.kept() >= 0) ss << " and kept " << gold_text(book.kept()) << ".";
    else ss << ": the favourites won, and you lost " << gold_text(-book.kept()) << ".";
    if (best && book.kept() >= 0) ss << " It earned most when " << best->Winner << " beat " << best->Loser << ".";
    if (book.Short) ss << " Your bookmakers had no time for " << gold_text(static_cast<int>(std::lround(wanted - room))) << " more.";
    casino.AddMessage(ss.str());
}

double crowd_factor() {
    double stakes = 0;
    each_casino([&](const sCasino& casino) { stakes += casino.book().Stakes; });
    return 1.0 + std::min<double>(CROWD_MOST, stakes / CROWD_STAKES) / 100.0;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The bet of the noble
// ---------------------------------------------------------------------------------------------------------------------
void noble_comes() {
    auto& league = g_Game->league();
    if (!league.invited() || house_of_the_noble()) return;
    sCasino* house = nullptr;
    each_casino([&](sCasino& casino) { if (!house && has_bookmaker(casino)) house = &casino; });
    const auto& nobles = patrons::all();
    if (!house || nobles.empty()) return;
    const auto chances = league.title_chances();
    const std::size_t first = g_Dice.random(static_cast<int>(nobles.size()));
    for (std::size_t i = 0; i < nobles.size(); ++i) {
        const auto& noble = nobles[(first + i) % nobles.size()];
        // the best of those whose style he likes
        int id = 0;
        double chance = 0;
        for (const auto& [other, hers] : chances) {
            const int style = league.as_opponent(*league.find(other)).Style;
            if (hers < NOBLE_LEAST_CHANCE || hers > NOBLE_MOST_CHANCE || hers <= chance) continue;
            if (!std::count(noble.Fighters.begin(), noble.Fighters.end(), style)) continue;
            id = other;
            chance = hers;
        }
        if (!id) continue;
        const double odds = (1 - NOBLE_MARGIN / 100.0) / chance;
        const int stake = rounded(std::min<double>(noble.Budget * NOBLE_BUDGETS, NOBLE_MOST / odds), 100);
        house->book().Noble = {noble.Name, noble.Female, id, league.find(id)->Name, stake, rounded(stake * odds, 10), chance, false};
        g_Game->PushEvent(events::ARENA_BET);
        return;
    }
}

std::string noble_text() {
    const auto* house = house_of_the_noble();
    if (!house || house->book().Noble.Taken) return "";
    const auto& bet = house->book().Noble;
    const auto* fighter = g_Game->league().find(bet.Fighter);
    const bool own = fighter && g_Game->league().owner(*fighter) == league::EOwner::PLAYER;
    return bet.Noble + " sits down at the table of your bookmaker and puts a heavy purse on it. \"" + gold_text(bet.Stake) + " on " +
           (own ? "your " : "") + bet.Name + ", for the big tournament next week.\"\n\nHer chance to win it is " + gladiators::percent_text(bet.Chance) +
           ". If she does, your casino pays " + (bet.Lady ? "her" : "him") + " " + gold_text(bet.Pays) + ". If she does not, the " +
           gold_text(bet.Stake) + " are yours.";
}

std::string noble_yes() {
    const auto* house = house_of_the_noble();
    return house ? "Take the bet of " + gold_text(house->book().Noble.Stake) : "";
}

std::string noble_no() { return "\"That is too much for my house.\""; }

std::string answer(bool yes) {
    auto* house = house_of_the_noble();
    if (!house || house->book().Noble.Taken) return "";
    auto& bet = house->book().Noble;
    if (!yes) {
        g_Game->factions().change(factions::EFaction::NOBILITY, NOBLE_REFUSED, "a bet you did not take");
        const std::string text = bet.Noble + " takes the purse to a bookmaker of the town.";
        bet = {};
        return text;
    }
    bet.Taken = true;
    g_Game->gold().misc_credit(bet.Stake);
    return "";
}

// ---------------------------------------------------------------------------------------------------------------------
//  The texts
// ---------------------------------------------------------------------------------------------------------------------
std::string book_text(const cBuilding& casino) {
    const auto& book = *of(casino);
    std::stringstream ss;
    ss << "The town bets about " << gold_text(stakes_of_a_week(book.High)) << " a week on the fights of the arena, and "
       << margin(book.High) << "% of it stays in your book.\n";
    if (!has_bookmaker(casino)) ss << "Nobody writes the bets down: you need a bookmaker.";
    else ss << "A good bookmaker writes down " << gold_text(static_cast<int>(writes(100))) << " in a shift.";
    return ss.str();
}

std::string noble_status(const cBuilding& casino) {
    const auto& bet = of(casino)->Noble;
    if (bet.Taken) {
        return "A noble has " + gold_text(bet.Stake) + " on " + bet.Name + ". You pay " + gold_text(bet.Pays) + " if she wins.";
    }
    return "";
}

std::string last_week(const cBuilding& casino) {
    const auto* book = of(casino);
    if (!book || book->Fights == 0) return "";
    return "Last week the town put " + gold_text(book->Stakes) + " on " + std::to_string(book->Fights) + " fights of the arena, and " +
           (book->kept() >= 0 ? gold_text(book->kept()) + " stayed in its book." : "its book lost " + gold_text(-book->kept()) + ".");
}

} // namespace bets
