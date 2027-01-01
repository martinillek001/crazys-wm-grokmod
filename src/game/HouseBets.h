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
#ifndef WM_HOUSE_BETS_H
#define WM_HOUSE_BETS_H

#include <cstdint>
#include <string>
#include <vector>
#include "RivalDiplomacy.h"

class cRival;
struct sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * The bet of the houses, a link of the arena with the rivals (stage 8 of the changes to the arena, December 2026).
 *
 * The player bets with a rival on a fight between two of their women. He chooses one of his fighters, and the rival sends
 * the one of its fighters who has the best chance against her. The two meet in the league this week instead of the
 * opponents they would have had, whatever their leagues are, and the fight counts there like any other. The player sees the
 * chance before he bets.
 *
 * The stakes are even, so in the long run the bet pays only for a house with the better fighters. A rival knows that: it
 * takes the bet only if its own fighter has a fair chance, and how fair depends on its character. What they bet:
 *  - gold;
 *  - a slave of each house, of about the same worth;
 *  - a truce of diplomacy::TRUCE_WEEKS weeks against the gold that the rival asks for one. At war this is all it bets.
 *
 * What he gives his fighter after the bet, the rival gives its own one, too: her lead does not grow any more.
 *
 * A rival bets once in PAUSE_WEEKS weeks. If the fight does not take place, everybody keeps what is his. The state of the
 * bet belongs to the rival (cRival::m_Bet).
 *
 * Since January 2027 the two can also be racers (Races.h). They start in the heat of the player's one, and the rival's one
 * changes the place with another woman of it. Whoever of the two comes in first wins the bet, the other two of the heat do
 * not matter. Each race counts in the league of the woman.
 */
namespace houses {
    constexpr int PAUSE_WEEKS = 13;                 ///< a season of the league
    constexpr int GOLD_STEPS[] = {1000, 3000, 6000};
    constexpr int GOLD_PART = 3;                    ///< a rival bets at most this part of the gold it can spare
    /// The least chance in percent with which a rival takes a bet: predatory 20, vengeful 30, cautious 40.
    int least_chance(diplomacy::ECharacter character);
    constexpr double WORTH_FROM = 0.8, WORTH_TO = 1.25;     ///< the worth of its slave against the player's
    constexpr int SLAVES = 3;                       ///< the player chooses among so many pairs of slaves
    constexpr int FIGHTERS = 8;                     ///< and among so many of his women
    constexpr int WON = -3, LOST = 3;               ///< how the attitude of the rival changes when the player wins or loses

    enum EStake : int { GOLD, SLAVE, TRUCE };

    struct sBet {
        int Week = -1;                              ///< of the last bet; below 0 for none
        std::uint64_t Girl = 0;                     ///< the player's fighter; 0 if the bet is over
        int Other = 0;                              ///< the rival's one: league::sFighter::Id
        int Stake = GOLD;
        int Gold = 0;                               ///< what the player has put aside, and for GOLD the rival, too
        std::uint64_t Own = 0, Theirs = 0;          ///< the slaves of the bet
        double Lead = 0;                            ///< how much stronger the player's fighter was when they made it
        int Result = -1;                            ///< 1 if the player's fighter has won, 0 if she has lost
        bool Race = false;                          ///< the two are racers, and Other is a races::sRacer::Id

        bool open() const { return Girl != 0; }
        void save(tinyxml2::XMLElement& rival) const;
        void load(const tinyxml2::XMLElement& rival);
    };

    /// One of the player's fighters, and the rival's fighter who would meet her.
    struct sPair {
        sGirl* Girl = nullptr;
        int Other = 0;
        std::string Against;                        ///< "Mira Voss"
        double Chance = 0;                          ///< of the player's one, 0..1
        double Lead = 0;                            ///< how much stronger she is
        bool Taken = false;                         ///< the rival takes this bet
        bool Race = false;                          ///< they do not fight but race, and the chance is that she comes in before the other one
    };
    struct sStake {
        int Kind = GOLD;
        int Gold = 0;
        std::uint64_t Own = 0, Theirs = 0;
        std::string Text;                           ///< "3000 gold of each house"
    };

    /// Whether the player has an arena, so that there is something to bet on.
    bool possible();
    /// Why the player cannot bet with the rival now; empty if he can.
    std::string why_not(const cRival& rival);
    /// The player's fighters and racers who are fit, those with a bet that the rival takes first.
    std::vector<sPair> pairs(const cRival& rival);
    /// Those among whom he chooses: the best FIGHTERS with a bet that the rival takes, and at least half of the places for
    /// each of fighters and racers if there are so many.
    std::vector<sPair> choice(const cRival& rival);
    /// What the two can bet on this fight.
    std::vector<sStake> stakes(const cRival& rival, const sPair& pair);
    /// The words of the two questions: which fighter, and which stake.
    std::string question(const cRival& rival);
    std::string question(const cRival& rival, const sPair& pair);
    /// "Runa Hale against Mira Voss (about 62 %)"
    std::string text(const sPair& pair);
    /// The bet is on. Returns what happens, for the player.
    std::string make(cRival& rival, const sPair& pair, const sStake& stake);
    /// "Runa Hale meets Mira Voss this week, for 3000 gold of each house."; empty if there is no bet.
    std::string text(const cRival& rival);

    /// For the card of the arena: the bets of this week, or else who would take one; empty if nobody would.
    std::string status();

    // ----- for the league
    /// The bet because of which this girl of the player meets a fighter of a rival in this week; nullptr for none.
    const sBet* agreed(const sGirl& girl, int week);
    /// The open bets on a race of this week.
    std::vector<const sBet*> race_bets(int week);
    /// The two have fought or raced. Returns the name of the rival.
    std::string fought(const sGirl& girl, bool won);

    // ----- the week
    /// All fights are over: the winners get the stakes.
    void week();
    /// The rival is gone: the player takes his stake back.
    void call_off(cRival& rival);
}

#endif //WM_HOUSE_BETS_H
