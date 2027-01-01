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
#include "Races.h"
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
    constexpr double RACE_SURPRISE = 0.40;  ///< about a race; as a part of what is on the winner
    constexpr int USUAL_CANDIDATES = 5;     ///< races in the qualification

    std::string event_name(const sNobleBet& bet) { return bet.Race ? "the big race" : "the big tournament"; }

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
        const auto& race = g_Game->races().big_race();
        if (bet.Noble.empty() || !league.cup_week() || (bet.Race ? race.Champion.empty() || race.Season != league.season() : !league.cup().Played)) return;
        if (bet.Taken) {
            std::string text;
            if ((bet.Race ? race.Champion : league.cup().Champion) != bet.Name) {
                text = bet.Name + " has not won " + event_name(bet) + ". The " + gold_text(bet.Stake) + " of " + bet.Noble + " stay in your casino.";
                g_Game->push_message(text, COLOR_POSITIVE);
            } else {
                const int pays = std::min(bet.Pays, std::max(0, g_Game->gold().ival()));
                g_Game->gold().misc_debit(pays);
                const bool all = pays == bet.Pays;
                g_Game->factions().change(factions::EFaction::NOBILITY, all ? NOBLE_PAID : NOBLE_CHEATED, all ? "a bet you paid at once" : "a bet you could not pay");
                text = bet.Name + " has won " + event_name(bet) + ", and your casino pays " + bet.Noble + " " + gold_text(pays) + ". " +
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
    if (Fights + Races) {
        el.SetAttribute("Stakes", Stakes);
        el.SetAttribute("Paid", Paid);
        el.SetAttribute("Fights", Fights);
        if (Races) el.SetAttribute("Races", Races);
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
    if (Noble.Race) bet.SetAttribute("Race", true);
}

void sBook::load(const tinyxml2::XMLElement& root) {
    *this = {};
    const auto* el = root.FirstChildElement("Bets");
    if (!el) return;
    High = el->BoolAttribute("High", false);
    Stakes = el->IntAttribute("Stakes", 0);
    Paid = el->IntAttribute("Paid", 0);
    Fights = el->IntAttribute("Fights", 0);
    Races = el->IntAttribute("Races", 0);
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
    Noble.Race = bet->BoolAttribute("Race", false);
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

namespace {
    double fights_of_a_week() {
        double stakes = STAKES[league::QUALIFICATION] * 10;     // about twenty women
        for (int league = league::GOLD; league < league::QUALIFICATION; ++league) stakes += STAKES[league] * league::PLACES[league] / 2;
        return stakes;
    }
    double races_of_a_week() {
        double stakes = RACE_STAKES[races::QUALIFICATION] * USUAL_CANDIDATES;
        for (int league = races::GOLD; league < races::QUALIFICATION; ++league) stakes += RACE_STAKES[league] * races::PLACES[league] / races::FIELD;
        return stakes;
    }

    /// "62 fights and 17 races of the arena"
    std::string events_text(const sBook& book) {
        const auto count = [](int number, const char* one) { return std::to_string(number) + " " + one + (number == 1 ? "" : "s"); };
        return (book.Fights || !book.Races ? count(book.Fights, "fight") : std::string()) + (book.Fights && book.Races ? " and " : "") +
               (book.Races ? count(book.Races, "race") : std::string()) + " of the arena";
    }
}

int stakes_of_a_week(bool high) { return rounded((fights_of_a_week() + races_of_a_week()) * demand(high), 100); }
int race_stakes_of_a_week(bool high) { return rounded(races_of_a_week() * demand(high), 100); }

void settle(sCasino& casino) {
    settle_noble(casino);
    auto& book = casino.book();
    const double room = book.Room;
    book.Room = 0;
    book.Stakes = book.Paid = book.Fights = book.Races = 0;
    book.Short = false;
    const auto& fights = g_Game->league().wagers();
    const auto& races = g_Game->races().wagers();
    if (room <= 0 || (fights.empty() && races.empty())) return;

    // two casinos of the player share the bets of the town
    int books = 1;
    each_casino([&](const sCasino& other) { books += &other != &casino && other.num_girls() > 0 && has_bookmaker(other); });
    const auto stake = [](const league::sWager& fight) { return fight.Cup ? CUP_STAKES : STAKES[fight.League]; };
    const auto race_stake = [](const races::sWager& race) { return race.Big ? BIG_RACE_STAKES : RACE_STAKES[race.League]; };
    double wanted = 0;
    for (const auto& fight : fights) wanted += stake(fight);
    for (const auto& race : races) wanted += race_stake(race);
    wanted *= demand(book.High) / books;
    const double part = std::min(1.0, room / wanted) * demand(book.High) / books;
    double stakes = 0, paid = 0, surprise = 0;
    std::string best;
    /// `wrong` is how much more than by her chance the town has put on the winner
    const auto pay = [&](double put, double wrong, const auto& text) {
        const double pays = put * (1 - margin(book.High) / 100.0) * (1 + wrong);
        stakes += put;
        paid += pays;
        if (put - pays <= surprise) return;
        surprise = put - pays;
        best = text();
    };
    for (const auto& fight : fights) {
        const double wrong = std::clamp(fight.Favour + g_Dice.randomd(2 * SURPRISE) - SURPRISE, -MOST_WRONG, MOST_WRONG);
        pay(stake(fight) * part, 4 * wrong * (1 - fight.Chance), [&] { return fight.Winner + " beat " + fight.Loser; });
    }
    for (const auto& race : races) {
        pay(race_stake(race) * part, race.Favour + g_Dice.randomd(2 * RACE_SURPRISE) - RACE_SURPRISE, [&] { return race.Winner + " won her race"; });
    }
    book.Stakes = static_cast<int>(std::lround(stakes));
    book.Paid = static_cast<int>(std::lround(paid));
    book.Fights = static_cast<int>(fights.size());
    book.Races = static_cast<int>(races.size());
    book.Short = room < wanted;
    if (book.kept() >= 0) casino.m_Finance.gambling_profits(book.kept());
    else casino.m_Finance.arena_costs(-book.kept());

    std::stringstream ss;
    ss << "The town put " << gold_text(book.Stakes) << " on " << events_text(book) << ". Your book paid out " << gold_text(book.Paid);
    if (book.kept() >= 0) ss << " and kept " << gold_text(book.kept()) << ".";
    else ss << ": the favourites won, and you lost " << gold_text(-book.kept()) << ".";
    if (!best.empty() && book.kept() >= 0) ss << " It earned most when " << best << ".";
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
void noble_comes(std::optional<bool> race) {
    auto& league = g_Game->league();
    if (!league.invited() || house_of_the_noble()) return;
    sCasino* house = nullptr;
    each_casino([&](sCasino& casino) { if (!house && has_bookmaker(casino)) house = &casino; });
    const auto& nobles = patrons::all();
    if (!house || nobles.empty()) return;
    const std::size_t first = g_Dice.random(static_cast<int>(nobles.size()));
    if (!race) race = g_Dice.percent(50);
    for (const bool races : {*race, !*race}) {
        const auto chances = races ? g_Game->races().title_chances() : league.title_chances();
        for (std::size_t i = 0; i < nobles.size(); ++i) {
            const auto& noble = nobles[(first + i) % nobles.size()];
            // the best of those whose style or way of driving he likes
            int id = 0;
            double chance = 0;
            for (const auto& [other, hers] : chances) {
                if (hers < NOBLE_LEAST_CHANCE || hers > NOBLE_MOST_CHANCE || hers <= chance) continue;
                const int style = races ? g_Game->races().way(*g_Game->races().find(other)) : league.as_opponent(*league.find(other)).Style;
                const auto& likes = races ? noble.Drivers : noble.Fighters;
                if (!std::count(likes.begin(), likes.end(), style)) continue;
                id = other;
                chance = hers;
            }
            if (!id) continue;
            const double odds = (1 - NOBLE_MARGIN / 100.0) / chance;
            const int stake = rounded(std::min<double>(noble.Budget * NOBLE_BUDGETS, NOBLE_MOST / odds), 100);
            const std::string name = races ? g_Game->races().find(id)->Name : league.find(id)->Name;
            house->book().Noble = {noble.Name, noble.Female, id, name, stake, rounded(stake * odds, 10), chance, false, races};
            g_Game->PushEvent(events::ARENA_BET);
            return;
        }
    }
}

std::string noble_text() {
    const auto* house = house_of_the_noble();
    if (!house || house->book().Noble.Taken) return "";
    const auto& bet = house->book().Noble;
    const auto* fighter = bet.Race ? nullptr : g_Game->league().find(bet.Fighter);
    const auto* racer = bet.Race ? g_Game->races().find(bet.Fighter) : nullptr;
    const bool own = (fighter && g_Game->league().owner(*fighter) == league::EOwner::PLAYER) || (racer && g_Game->races().owner(*racer) == league::EOwner::PLAYER);
    return bet.Noble + " sits down at the table of your bookmaker and puts a heavy purse on it. \"" + gold_text(bet.Stake) + " on " +
           (own ? "your " : "") + bet.Name + ", for " + event_name(bet) + " next week.\"\n\nHer chance to win it is " + gladiators::percent_text(bet.Chance) +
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
    ss << "The town bets about " << gold_text(stakes_of_a_week(book.High)) << " a week on the fights and races of the arena, and "
       << margin(book.High) << "% of it stays in your book.\n";
    if (!has_bookmaker(casino)) ss << "Nobody writes the bets down: you need a bookmaker.";
    else ss << "A good bookmaker writes down " << gold_text(static_cast<int>(writes(100))) << " in a shift.";
    return ss.str();
}

std::string noble_status(const cBuilding& casino) {
    const auto& bet = of(casino)->Noble;
    if (bet.Taken) {
        return "A noble has " + gold_text(bet.Stake) + " on " + bet.Name + (bet.Race ? " in the big race" : "") + ". You pay " + gold_text(bet.Pays) + " if she wins.";
    }
    return "";
}

std::string last_week(const cBuilding& casino) {
    const auto* book = of(casino);
    if (!book || book->Fights + book->Races == 0) return "";
    return "Last week the town put " + gold_text(book->Stakes) + " on " + events_text(*book) + ", and " +
           (book->kept() >= 0 ? gold_text(book->kept()) + " stayed in its book." : "its book lost " + gold_text(-book->kept()) + ".");
}

} // namespace bets
