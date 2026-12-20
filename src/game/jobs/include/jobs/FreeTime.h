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

#ifndef WM_JOBS_FREETIME_H
#define WM_JOBS_FREETIME_H

class sGirl;
class cRng;

/// The experience a girl gets from one shift of free time: half of what a shift of work gives (most jobs give 10 to
/// 15). Before stage 2a of the rebuild it was 101, which made resting the best training of the game.
constexpr int FREE_TIME_EXPERIENCE = 5;

/// One shift of free time: she rests, shops, goes out, and may run into trouble.
void WorkFreetime(sGirl& girl, bool Day0Night1, cRng& rng);

#endif //WM_JOBS_FREETIME_H
