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

#ifndef WM_SHOW_FIGHT_H
#define WM_SHOW_FIGHT_H

#include <optional>
#include <string>

class sGirl;

/*!
 * The show fight at the feasts in the house of the player (stage 7 of the changes to the arena, December 2026). Two of his fighters
 * meet with blunt weapons in front of his guests. The player chooses once who does it, until he changes his mind:
 *
 *  - his best two: the better they are, the better is the feast. They become more famous, and a noble who sees them may
 *    become the patron of one of them (League.h);
 *  - two novices: it is less of a show, but they learn from it.
 *
 * It tires them, beside their fight in the league. The bodyguard (Bodyguard.h) takes the place of one of them. The poor of
 * the church get no such fight. If he does not have two who can fight, the feast goes on without it.
 */
namespace show {
    enum EWho { NOBODY, BEST, NOVICES };
    constexpr int NUM_WHO = 3;

    constexpr double QUALITY = 0.35;        ///< of a feast, as a performance, for each point of their average strength
    constexpr int QUALITY_MOST = 40;        ///< a grade at most
    constexpr int TIREDNESS = 25;
    constexpr int TOO_TIRED = 80;
    constexpr int HEALTH_FROM = 50;
    constexpr double NOVICE_BELOW = 40;     ///< of experience
    constexpr double LESSON = 2;            ///< of experience, for a novice
    constexpr int FAME = 2;                 ///< for the best
    constexpr int PATRON_CHANCE = 40;       ///< percent, at a feast for the nobility

    struct sPair {
        sGirl* First = nullptr;
        sGirl* Second = nullptr;
        double Strength = 0;                ///< the average of both
        int quality() const;
    };
    /// Who would fight at a feast today; nothing if there are no two of them.
    std::optional<sPair> pair(EWho who);
    /// They have fought. Returns a sentence for the news.
    std::string fought(EWho who, const sPair& pair, bool nobility);

    const char* key(EWho who);              ///< for the save
    EWho from_key(const char* key);
    /// "your best two", ...
    const char* name(EWho who);
    /// "At a feast Mira Hale and Sela Ward fight for the guests (+28)."
    std::string text(EWho who);
}

#endif //WM_SHOW_FIGHT_H
