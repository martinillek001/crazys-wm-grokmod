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
#include "Scholarship.h"

class cGirlShift;

/*!
 * \brief The school of stage 2a of the rebuild; since December 2026 it teaches trades.
 * \details Four courses of a trade and two attributes each (service: refinement and charisma; medicine: intelligence and
 * confidence; the stage: agility and beauty; the crafts: constitution and strength). Work teaches a trade too, but more
 * slowly, and the attributes hardly at all. A student learns the whole week and does
 * not work. A teacher takes up to four students a shift and teaches them up to her own value; without a teacher the
 * school hires a tutor for a fee, who teaches up to 60. See school::lesson_gain for the gains. What it does for the arena
 * is in Scholarship.h, and in Gladiators.h for the mages.
 */
struct sSchool : public cBuilding
{
    sSchool();

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    void OnEndWeek() override;
    void save_xml(tinyxml2::XMLElement& root) const override;
    void load_xml(const tinyxml2::XMLElement& root) override;

    /// The girl who learns here for the player's arena (Scholarship.h).
    scholarship::sGrant& grant() { return m_Grant; }

private:
    scholarship::sGrant m_Grant;
};

namespace school {
    constexpr int STUDENTS_PER_TEACHER = 4;
    constexpr int TUTOR_FEE = 25;           ///< gold a shift for a hired tutor (50 a week)
    constexpr int MAGE_FEE = 100;           ///< for the mage who comes for the magic course
    /// What a lesson adds to the progress of a trait the course can give her, of 1 000: 23 lessons for a trait.
    constexpr int TRAIT_STEP = 44;
    constexpr int TUTOR_LIMIT = 60;         ///< a hired tutor teaches up to this value
    constexpr int SLOW_ABOVE = 70;          ///< above this value she learns half as fast
    constexpr int PRICE = 10000;

    /// The points of each attribute in a lesson: 2 or 3, +1 half of the time for a Quick Learner, -1 half of the time for a
    /// Slow Learner, half of it above SLOW_ABOVE. Two shifts a week make 4 to 6 points.
    int lesson_gain(cGirlShift& shift, int value);
    /// The points of the trade in a lesson: 4 or 5, with the same exceptions; 8 to 10 points in two shifts a week, about
    /// three times what work teaches.
    int trade_gain(cGirlShift& shift, int value);
}

#endif //WM_CSCHOOL_H
