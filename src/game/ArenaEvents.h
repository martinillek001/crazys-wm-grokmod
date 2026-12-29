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
#ifndef WM_ARENAEVENTS_H
#define WM_ARENAEVENTS_H

#include <string>
#include <vector>

class cBuilding;

/*!
 * Two events of the town around the arena (stage 8 of the changes to the arena, December 2026). They come as the others of
 * TownEvents.h do: at most one event in three weeks, and the same one not within half a year. The game prepares the words
 * and does what the answer means, ArenaEvents.lua only asks.
 *
 *  - The sermon: a church that is not a friend of the player sends a preacher in front of his arena. The player pays for the
 *    poor, lets one of his fighters speak to him, sends a gang, or lets him preach, and then a part of the crowd stays at
 *    home for a week. The church likes ward mages and ironclads, and can not stand illusionists and berserkers.
 *  - The duel: a countess wants a fight with blunt weapons at her ball. She has invited a real woman of the league, and the
 *    player chooses who of his fighters meets her, or declines. A win brings gold, fame, the favour of the nobility and
 *    maybe a patron, a defeat costs favour. It is no fight of the league, and nobody is hurt.
 */
namespace arena_events {
    // ----- the sermon
    constexpr int GIFT = 300;               ///< gold for the poor, at least
    constexpr int GIFT_PERCENT = 10;        ///< percent of what the arena earned this week, if that is more
    constexpr int GIFT_CHURCH = 5;
    constexpr int WON_OVER_CHURCH = 2;      ///< the fighter has won the preacher over, or she has not
    constexpr int WON_OVER_CROWD = 10;      ///< percent more gold from the crowd for a week
    constexpr int WON_OVER_FAME = 3;
    constexpr int LOST_CHURCH = -2;
    constexpr int GANG_CHURCH = -10;        ///< as for the preacher in front of a brothel
    constexpr int GANG_SUSPICION = 10;
    constexpr int SERMON_CROWD = 20;        ///< percent less gold from the crowd for a week
    constexpr int STYLE_LIKED = 15;         ///< percent, for the word of a fighter
    constexpr int SPEAK_LEAST = 10;
    constexpr int SPEAK_MOST = 90;

    /// The arena of the player with the most fighters of the league, or nullptr if nobody fights in one.
    cBuilding* arena();

    // ----- the duel
    constexpr int PURSE = 1000;
    constexpr int DUEL_NOBILITY = 6;
    constexpr int DUEL_LOST = -3;
    constexpr int DUEL_FAME = 5;
    constexpr int DUEL_PATRON = 40;         ///< percent, that the winner finds a noble patron, if she has none and won two of her last three league fights
    constexpr int DUEL_TIREDNESS = 25;
    constexpr double DUEL_LESSON = 1;       ///< of experience, for a win and for a defeat
    constexpr std::size_t DUEL_CHOICES = 3; ///< so many of his fighters at most
    constexpr double DUEL_EVEN_FROM = 0.40; ///< his best one has such a chance, if there is somebody for it
    constexpr double DUEL_EVEN_TO = 0.80;

    /// Whether he has a fighter of the gold or the silver league who could go to the ball.
    bool duel_possible();
    /// Whom the countess has invited: the Id of a woman of the same league who is not his. 0 if there is nobody.
    int find_opponent();

    // ----- for ArenaEvents.lua, about the event that is prepared
    std::string text();
    std::vector<std::string> options();
    /// The answer chosen. Returns what happens.
    std::string answer(int option);
}

#endif //WM_ARENAEVENTS_H
