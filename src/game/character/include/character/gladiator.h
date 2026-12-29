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

#ifndef WM_CHARACTER_GLADIATOR_H
#define WM_CHARACTER_GLADIATOR_H

#include <string>

namespace tinyxml2 {
    class XMLElement;
}

/// The woman (or the beast) that a girl of the arena fights next. She exists only as these numbers.
struct sArenaOpponent {
    int Id = 0;                 ///< in the league (League.h); 0 for somebody from outside of it
    std::string Name;           ///< empty: nobody is chosen yet
    int Style = 0;              ///< gladiators::EStyle
    double Skills = 0;          ///< 0..100
    double Experience = 0;      ///< 0..100
    int Gear = 0;               ///< what her weapon and armor add
    bool Free = false;          ///< nobody owns her, so she may join the player
    int Week = 0;               ///< the week in which the arena chose her
};

/// What the arena knows of a girl: her style, her experience and her next fight (Gladiators.h).
struct sGladiator {
    int Style = -1;             ///< gladiators::EStyle; below 0 until she fights, trains or the player chooses
    int NewStyle = -1;          ///< the style she learns, below 0 for none
    int StyleWeeks = 0;         ///< how long she still learns it
    int StyleWeek = -1;         ///< the last week that counted
    double Experience = -1;     ///< 0..100; below 0 until she fights or trains
    int Tactics = 0;            ///< gladiators::ETactics
    int HealedWeek = 0;         ///< a wound keeps her out of the arena until this week
    int Wins = 0;
    int Losses = 0;
    sArenaOpponent Opponent;

    void save(tinyxml2::XMLElement& girl) const;
    void load(const tinyxml2::XMLElement& girl);
};

#endif // WM_CHARACTER_GLADIATOR_H
