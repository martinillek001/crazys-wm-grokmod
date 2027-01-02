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

#ifndef WM_WEEKEND_H
#define WM_WEEKEND_H

#include <string>

/// The player wants to end the week, from whatever screen is open. If somebody still waits in his house, he is asked
/// first: he may receive his guests, end the week anyway, or go back. The game saves itself before, unless Ctrl is held.
void end_week();

/// Asks which of the guests who wait (Audience.h) the player receives, and opens the office for it.
void receive_guests();

/// "Ivy asks for your protection; a councillor wants to talk to you": who waits; empty if nobody does.
std::string waiting_guests();

#endif //WM_WEEKEND_H
