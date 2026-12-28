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

#ifndef WM_GEAR_CHOICE_H
#define WM_GEAR_CHOICE_H

#include <vector>

class ICharacter;
struct sInventoryItem;

/// Of all she owns, the armor, helmet, boots, shield and weapons she fights best with: for what they do to her blows and
/// spells, her skills and her traits. Ask when she wears nothing of the kind, or it counts twice.
std::vector<const sInventoryItem*> best_gear(ICharacter& her);

#endif // WM_GEAR_CHOICE_H
