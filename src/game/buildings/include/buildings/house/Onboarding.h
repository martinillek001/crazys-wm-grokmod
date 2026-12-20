/*
 * Copyright 2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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

#ifndef WM_HOUSE_ONBOARDING_H
#define WM_HOUSE_ONBOARDING_H

/*!
 * \brief Practice Skills in the house is the onboarding of new girls (stage 2a of the rebuild).
 * \details A Mistress teaches the sex skills up to ONBOARDING_SKILL_CAP, 1 to 2 points a shift (+1 when the Mistress
 * performs above 100, +1/-1 for Quick/Slow Learner), so 3 to 5 points a week. Above the cap the girl learns by working.
 * Every shift with a Mistress also makes her a bit more used to the work: +1 enjoyment of the trained activity up to
 * ONBOARDING_ENJOYMENT_CAP, which is +10 willingness at the cap, about one intensity level.
 * Without a Mistress she practises alone: +1 a shift, up to the same cap.
 */
namespace onboarding {
    constexpr int SKILL_CAP = 30;           ///< onboarding teaches the sex skills up to this value
    constexpr int ENJOYMENT_CAP = 30;       ///< and her enjoyment of the trained activity up to this value
    constexpr int STUDENTS_PER_MISTRESS = 4;
}

#endif //WM_HOUSE_ONBOARDING_H
