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

#ifndef WM_CSCHOOL_H
#define WM_CSCHOOL_H

#include "buildings/cBuilding.h"

class cGirlShift;

/*!
 * \brief The courtesan school of stage 2a of the rebuild: it teaches the attributes that no work trains.
 * \details Four courses of two attributes each (etiquette: refinement and charisma; rhetoric: intelligence and
 * confidence; dance: agility and beauty; fitness: constitution and strength). A student learns the whole week and does
 * not work. A teacher takes up to four students a shift and teaches them up to her own value; without a teacher the
 * school hires a tutor for a fee, who teaches up to 60. See school::lesson_gain for the gains.
 */
struct sSchool : public cBuilding
{
    sSchool();

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
};

namespace school {
    constexpr int STUDENTS_PER_TEACHER = 4;
    constexpr int TUTOR_FEE = 25;           ///< gold a shift for a hired tutor (50 a week)
    constexpr int TUTOR_LIMIT = 60;         ///< a hired tutor teaches up to this value
    constexpr int SLOW_ABOVE = 70;          ///< above this value she learns half as fast
    constexpr int PRICE = 10000;

    /// The points of a lesson: 1 or 2, +1 half of the time for a Quick Learner, -1 half of the time for a Slow Learner,
    /// half of it above SLOW_ABOVE. Two shifts a week make 2 to 4 points.
    int lesson_gain(cGirlShift& shift, int value);
}

#endif //WM_CSCHOOL_H
