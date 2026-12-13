/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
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

#ifndef WM_PREGNANCY_H
#define WM_PREGNANCY_H

#include <string>
#include "utils/sPercent.h"

class sGirl;
class sChild;
class ICharacter;

int fertility(const sGirl& girl);

/// The chance (in percent, 0-100) that a girl with the given fertility (in percent) gets pregnant from one or more
/// partners, each of which has the given base chance (the "pregnancy.chance.*" settings) to impregnate her.
/// The result is scaled by 'factor'. The base chance of the partner is a fraction of the girl's fertility,
/// so e.g. 25% fertility and 25% partner chance results in 6.25%.
double pregnancy_chance(double fertility, sPercent partner_chance, double factor = 1.0, int num_partners = 1);
void create_pregnancy(sGirl& girl, int num_children, int type, const ICharacter& father);
void handle_children(sGirl& girl, std::string& summary, bool PlayerControlled);

#endif //WM_PREGNANCY_H
