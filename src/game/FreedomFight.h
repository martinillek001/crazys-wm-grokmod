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
#ifndef WM_FREEDOM_FIGHT_H
#define WM_FREEDOM_FIGHT_H

#include <string>
#include <vector>

class cBuilding;
class cDungeon;
class sGirl;

/*!
 * The fight for her freedom, a link of the arena with the dungeon (stage 7 of the changes to the arena, December 2026).
 *
 * The player promises a prisoner, a captive or a slave, that she may go after six wins over other women in the arena. She
 * moves from the dungeon into his arena and believes him: she never refuses a fight, and all that she earns is his. A
 * quarter more people come to see her, and half more to the fight that can set her free.
 *
 * After the sixth win the player decides at the end of the week:
 *  - He keeps his word. She is free, the church is pleased, and she may stay with him for good: a loyal fighter needs no
 *    contract, keeps only a fifth of what she earns, never refuses a fight, and no rival can lure her. Whoever goes
 *    remembers it and comes back more easily.
 *  - He breaks it. She stays where she is and still gets nothing of what she earns, but she does not trust him any more,
 *    and neither do the others whom he has promised the same. For a year no prisoner believes him, and some women of the
 *    league do not stand it, either.
 * To sell her or to throw her back into the dungeon breaks the word, too. The event is Resources/Scripts/FreedomFight.lua.
 */
namespace freedom {
    constexpr int WINS = 6;
    constexpr double CROWD = 0.25;          ///< more people at her fights,
    constexpr double CROWD_LAST = 0.50;     ///< and at the one that can set her free
    constexpr int CHANCE_KEPT = 25;         ///< percent; that she stays, and for half a year that she comes back
    constexpr int CHANCE_LOVE = 5;          ///< one more for so many points of her love
    constexpr int LOYAL_HOUSE = 80;         ///< percent of what she earns, for the player
    constexpr int FAME = 5;                 ///< hers, when she has won it
    constexpr int BROKEN_CHURCH = -3;
    // what it does to her
    constexpr int HOPE_HAPPINESS = 20, HOPE_OBEDIENCE = 10, HOPE_LOVE = 10, HOPE_FEAR = -10;
    constexpr int BROKEN_HAPPINESS = -50, BROKEN_OBEDIENCE = -30, BROKEN_LOVE = -50, BROKEN_FEAR = 10;
    constexpr int OTHERS_PART = 3;          ///< the others with a promise lose a third of that

    bool promised(const sGirl& girl);
    int wins(const sGirl& girl);            ///< since the promise, 0 to WINS
    /// "She fights for her freedom: 2 of 6 wins."; empty for everybody else.
    std::string status(const sGirl& girl);
    /// The same for all women in this building, for its card.
    std::string status(const cBuilding& arena);
    double crowd(const sGirl& girl);        ///< a factor

    /// Empty if the player can promise it to this prisoner now.
    std::string why_not(const sGirl& girl);
    /// She moves from the dungeon into the arena. Returns what happens.
    std::string promise(cDungeon& dungeon, sGirl& girl);
    /// The player sells her or throws her into the dungeon, and that breaks his word. Does nothing without a promise.
    void break_word(sGirl& girl);
    /// The promise does not matter any more: she is free or gone.
    void forget(sGirl& girl);
    /// A win over a beast does not count.
    void beast_won(sGirl& girl);

    /// The end of the week, after the league: asks the player about the women who have won six times.
    void ask();
    /// The words of the question about the next one; empty if nobody waits for an answer.
    std::string text();
    std::vector<std::string> options();
    /// 1 breaks the word, everything else keeps it. Returns what happens, for the player.
    std::string answer(int option);
}

#endif //WM_FREEDOM_FIGHT_H
