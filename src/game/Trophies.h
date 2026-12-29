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

#ifndef WM_TROPHIES_H
#define WM_TROPHIES_H

#include <string>
#include <vector>

class cBuilding;
namespace league { struct sLegend; }

/*!
 * The trophies of the arena in the house of the player (stage 7 of the changes to the arena, December 2026): the cup of each
 * big tournament that a fighter of his won, and the weapon or the staff of each fighter who ended her career there. They come from the
 * hall of fame of the league (League.h) by themselves, also in an older game.
 *
 * The guests of a feast like to look at them, except for the poor of the church, and a free woman of the arena who thinks of
 * a contract with him sees what became of the others. The entrance has room for two; the trophy hall, a wing of the
 * residence (Residence.h), for ten.
 */
namespace trophies {
    constexpr int SHOWN = 2;
    constexpr int SHOWN_HALL = 10;
    constexpr int QUALITY = 3;              ///< of a feast, as a performance, for each one the guests see
    constexpr int CHANCE = 1;               ///< percent, that a free woman of the arena signs, for each

    /// "the cup that Xena won in season 2", the last one first, without the stolen ones.
    std::vector<std::string> all();
    std::string name(const league::sLegend& entry);
    /// How many of them a guest sees.
    int shown();
    int room();
    /// What they do for the quality of a feast.
    int quality();
    /// "2 trophies hang in your house: ... The feasts are better for it (+6), ..." for the setup of the house.
    std::string text();
    /// "3 trophies of the arena (+9 for a feast)." for the card of the house.
    std::string card();
}

#endif //WM_TROPHIES_H
