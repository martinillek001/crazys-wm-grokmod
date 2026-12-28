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

#ifndef WM_WEAPON_CHOICE_H
#define WM_WEAPON_CHOICE_H

#include <vector>

class ICharacter;
struct sInventoryItem;

/// The weapons she fights best with, two at the most: for what they do to her blows and spells, and to her skills. Ask when
/// she wears no weapon, or the skills it gives count twice.
std::vector<const sInventoryItem*> best_weapons(const ICharacter& her);

#endif // WM_WEAPON_CHOICE_H
