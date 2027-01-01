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

#ifndef WM_ARENABETS_H
#define WM_ARENABETS_H

#include <optional>
#include <string>

class cBuilding;
struct sCasino;
namespace tinyxml2 {
    class XMLElement;
}

/*!
 * \brief Stage 7 of the arena: the book of bets in the casino.
 * \details The town bets on every fight of the arena, some seventy a week and the fifteen of the big tournament. A
 * bookmaker in the player's casino writes the bets down, and a part of them, the margin, stays with the house:
 *
 *   gold = the stakes x the margin, a little more or less as the favourites of the town win or lose
 *
 *  - The odds are fair: they follow the chance of each woman. But the town puts more on the women it knows, the stars and
 *    those with a nickname, so a week in which they win is a bad one for the book, and one in which they lose a good one.
 *  - A bookmaker writes down so many bets in a shift, the more the better she is. What nobody writes down goes to the
 *    bookmakers of the town.
 *  - With a low margin more bets come. Whoever bets stays at the tables, and goes to the arena to see the fight: the
 *    crowd of the player's own arena pays up to 5 % more. With a high margin 40 % fewer bets come, and more of each stays.
 *  - The races of the arena (Races.h) are in the same book. Together they bring about half as much as the fights.
 *  - Nobody bets on a fight that is arranged: the player can not have his women lose.
 *  - Before a big tournament a noble may want to put a large sum on one woman, or on a racer in the big race. The player takes it or not.
 */
namespace bets {
    constexpr int LOW_MARGIN = 8, HIGH_MARGIN = 15;     ///< percent of the stakes
    constexpr int HIGH_STAKES = 60;                     ///< percent of the bets that still come with the high margin
    constexpr int STAKES[] = {160, 80, 40, 20};         ///< on a fight, by the league
    constexpr int CUP_STAKES = 600;                     ///< on a fight of the big tournament
    constexpr int RACE_STAKES[] = {300, 160, 80, 40};   ///< on a race of four women
    constexpr int BIG_RACE_STAKES = 750;                ///< on a heat of the big race
    constexpr int CLASS_STAKES[] = {0, 10, 25};         ///< percent more if the player's best arena is of this class
    /// What a bookmaker writes down in a shift: 2,100 gold if she does her work well, 3,300 if she could not do it better.
    constexpr int WRITES = 900, WRITES_PERFORMANCE = 12;
    constexpr double LOW_GUESTS = 2.5, HIGH_GUESTS = 1.0;   ///< who stay at the tables, for a bookmaker and shift
    constexpr int CROWD_STAKES = 1000;                  ///< each so much in bets of the last week brings the own arena 1 % more
    constexpr int CROWD_MOST = 5;                       ///< percent

    constexpr int NOBLE_BUDGETS = 4;                    ///< he stakes so many weeks of what he pays a patron's girl
    constexpr int NOBLE_MARGIN = 15;                    ///< he does not haggle about the odds
    constexpr int NOBLE_MOST = 15000;                   ///< the house pays no more on one bet
    constexpr double NOBLE_LEAST_CHANCE = 0.05, NOBLE_MOST_CHANCE = 0.45;
    constexpr int NOBLE_REFUSED = -1, NOBLE_PAID = 3, NOBLE_CHEATED = -10;     ///< with the nobility

    /// The large bet of a noble on the winner of the coming tournament.
    struct sNobleBet {
        std::string Noble;
        bool Lady = false;
        int Fighter = 0;                                ///< league::sFighter::Id
        std::string Name;                               ///< of her
        int Stake = 0;
        int Pays = 0;                                   ///< what he gets if she wins, with his stake
        double Chance = 0;                              ///< that she does, 0..1
        bool Taken = false;
        bool Race = false;                              ///< on the winner of the big race, and Fighter is a races::sRacer::Id
    };

    /// The book; a part of sCasino.
    struct sBook {
        bool High = false;                              ///< the margin
        double Room = 0;                                ///< what the bookmakers of this week can write down
        // the last week
        int Stakes = 0, Paid = 0, Fights = 0, Races = 0;
        bool Short = false;                             ///< they could not write down everything
        sNobleBet Noble;

        int kept() const { return Stakes - Paid; }
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement& el);
    };
    /// Of this building; nullptr if it is no casino.
    sBook* of(cBuilding& building);
    const sBook* of(const cBuilding& building);

    /// How much a bookmaker writes down in a shift.
    double writes(double performance);
    /// Whether somebody is down for the job in this casino.
    bool has_bookmaker(const cBuilding& casino);
    /// What the town would put on the fights and the races of a usual week, with this margin, and on the races alone.
    int stakes_of_a_week(bool high);
    int race_stakes_of_a_week(bool high);

    /// The fights and the races of the week are over: the book pays the winners.
    void settle(sCasino& casino);
    /// 1.0 to 1.05: those who have a bet come to see the fight.
    double crowd_factor();

    // ----- the bet of the noble
    /// The invitations to the tournament are out: a noble may come. Asks the player (ArenaBet.lua).
    /// With `race` he prefers the big race or the tournament. If he likes nobody there, he takes the other one.
    void noble_comes(std::optional<bool> race = {});
    std::string noble_text();                           ///< what he wants; empty if there is no such bet
    std::string noble_yes();
    std::string noble_no();
    std::string answer(bool yes);                       ///< and what comes of it

    // ----- the texts of the setup of the building
    std::string book_text(const cBuilding& casino);
    std::string noble_status(const cBuilding& casino);
    /// "Last week the town put 4,400 gold on 62 fights, and 380 stayed in your book."; empty if there was none.
    std::string last_week(const cBuilding& casino);
}

#endif // WM_ARENABETS_H
