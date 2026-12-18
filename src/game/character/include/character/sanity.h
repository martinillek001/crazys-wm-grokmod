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

#ifndef WM_CHARACTER_SANITY_H
#define WM_CHARACTER_SANITY_H

class ICharacter;
class sGirl;

/// Sanity runs from -100 (broken) over 0 (stable) to 100. It drops through torture, injuries, misery and a bad
/// mood in her building, and recovers when she is happy, or in (extreme) therapy at the centre.
namespace sanity {
    /// Below this value, her mind starts to get in the way of her work.
    constexpr int UNSTABLE = -25;
    /// Below this value, she can have a breakdown.
    constexpr int BREAKDOWN = -50;

    /// How much lower her job performance is because of her state of mind: 0 down to -25, then up to 37 at -100.
    int performance_penalty(const ICharacter& character);

    /// Weekly chance in percent of a breakdown: 0 above -50, then 5% at -50 up to 30% at -100.
    int breakdown_chance(const ICharacter& character);

    /// The weekly update: a happy girl slowly recovers, a miserable one slowly loses it, and a very unstable girl
    /// may have a breakdown (a few weeks of the Aggressive or Nervous trait).
    void handle_weekly(sGirl& girl);
}

#endif //WM_CHARACTER_SANITY_H
