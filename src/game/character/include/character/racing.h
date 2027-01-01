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

#ifndef WM_CHARACTER_RACING_H
#define WM_CHARACTER_RACING_H

namespace tinyxml2 {
    class XMLElement;
}

/// What the arena knows of a girl who drives a chariot: her way of driving, her experience and her results (Races.h). A
/// wound of the races is the same as one of the fights (sGladiator::HealedWeek).
struct sRacing {
    int Way = -1;               ///< races::EWay the player chose; below 0 the game chooses the one that suits her best
    double Experience = 0;      ///< 0..100
    int Effort = 0;             ///< races::EEffort
    int Races = 0;
    int Wins = 0;
    bool Retired = false;       ///< she has ended her career on the track

    void save(tinyxml2::XMLElement& girl) const;
    void load(const tinyxml2::XMLElement& girl);
};

#endif // WM_CHARACTER_RACING_H
