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

#ifndef WM_CHURCH_H
#define WM_CHURCH_H

#include <string>

class cRival;

/*!
 * Stage 5d: the church judges everyone by the same measure (decision 6 of 21 December). It has a standing with each
 * rival as it has with the player: from -100 to 100, in the same tiers, fading by 5% a week toward 0.
 *
 * The same deed costs the same, whoever does it: a girl kidnapped (from the street, a rival's house or the player's)
 * -4, a successful sabotage -2, a brothel stormed -5. The deeds that only the player does (torture, deaths, forced
 * sex, brands, gifts, freeing slaves) stay as they were (stage 3b).
 *
 * It preaches against whoever is hostile (-20 and below) or an enemy (-60 and below): 10% or 20% of the middle-class
 * guests stay away. The player loses them in his brothels as before; a rival loses that share of what its girls earn,
 * times the middle-class share of its class's guests. A cautious rival that comes close to it (GIFT_BELOW) gives the
 * temple a gift. The rivals' news says against whom the church preached.
 */
namespace church {
    constexpr int KIDNAPPING = -4;
    constexpr int SABOTAGE = -2;
    constexpr int STORMING = -5;
    /// a cautious rival gives a gift of GIFT_GOLD at this standing and below, at most once in GIFT_WEEKS weeks
    constexpr int GIFT_BELOW = -15;
    constexpr int GIFT_GOLD = 200;
    constexpr int GIFT_WEEKS = 4;

    /// The player's deed: the church's standing with him moves by `points`.
    void judge_player(int points, const std::string& reason);
    /// A rival's deed.
    void judge_rival(cRival& rival, int points);
    /// The church's standing with the rival, in points.
    int standing(const cRival& rival);
    /// The share of what the rival's girls earn that the sermons cost it, in percent.
    int sermon_percent(const cRival& rival);
    /// "Hostile -34", for the rival's card.
    std::string text(const cRival& rival);
    /// The rival's week with the church: what the sermons cost it (gold, 0 or more; the caller takes it from its
    /// income), a cautious rival's gift, and the standing fades. `girls_income` is what its girls earned this week.
    int rival_week(cRival& rival, int girls_income);
}

#endif //WM_CHURCH_H
