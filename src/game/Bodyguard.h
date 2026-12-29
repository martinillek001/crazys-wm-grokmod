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

#ifndef WM_BODYGUARD_H
#define WM_BODYGUARD_H

#include <string>

class sGirl;

/*!
 * The bodyguard of the player (stage 7 of the changes to the arena, December 2026): a position of the household
 * (Household.h) for a woman who can fight, with weapons or with magic. A fighter gives up her place in the league for it,
 * so it suits a woman who has ended her career in the arena.
 *
 *  - When the men of a rival get past the gangs of the player to take one of his slaves, she stands in their way.
 *  - When they come for his gold, she guards the chest. The businesses in the town are not hers to protect.
 *  - The envoy of a rival gives in more often with her behind the chair of the player.
 *  - She shows a fight at the feasts, so that only one fighter of the arena is needed for it (ShowFight.h).
 *
 * If she loses, she is hurt, but nobody dies.
 */
namespace bodyguard {
    constexpr double CHANCE_PART = 2.5;     ///< a performance of 150 stops them in 60 percent of the cases
    constexpr int CHANCE_LEAST = 10;
    constexpr int CHANCE_MOST = 90;
    constexpr int ABLE_FROM = 30;           ///< the health she needs
    constexpr int HURT = -20;               ///< the health a lost fight costs her
    constexpr int ENVOY = 10;               ///< percent

    /// The bodyguard who can do her work now, or nullptr.
    sGirl* on_duty();
    /// The chance that she stops the men of a rival, in percent.
    int chance(const sGirl& girl);

    enum class EMet { NOBODY, STOPPED, BEATEN };
    struct sMeeting {
        EMet What = EMet::NOBODY;
        std::string Text;                   ///< a sentence for the news, with a space before it; empty without a bodyguard
    };
    /// The men of a rival, or `who` else, have come past the gangs, for a slave or for the gold.
    sMeeting stands(bool for_gold, const std::string& who = "the men of a rival");
}

#endif //WM_BODYGUARD_H
