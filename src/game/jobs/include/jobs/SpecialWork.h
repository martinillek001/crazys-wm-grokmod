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

#ifndef WM_JOBS_SPECIALWORK_H
#define WM_JOBS_SPECIALWORK_H

#include "jobs/cJobManager.h"

class sGirl;
class cRng;

// The shifts of the jobs of SpecialJobs.cpp that live in files of their own. Those files include this header, so that the
// compiler compares the declaration with the function: a declaration that returned nothing let Windows write the result
// over the girl, and the game crashed.

/// One shift of the torturer. The result says what the player pays her.
sWorkJobResult WorkTorturer(sGirl& girl, bool Day0Night1, cRng& rng);

/// One night of the girl who warms the player's bed. The result says what the player pays her; the tips in it are his too:
/// what he promises her so that she stays, and what she takes from his room.
sWorkJobResult WorkPersonalBedWarmer(sGirl& girl, bool Day0Night1, cRng& rng);

#endif //WM_JOBS_SPECIALWORK_H
