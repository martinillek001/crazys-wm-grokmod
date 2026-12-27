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

#ifndef WM_STAMINA_H
#define WM_STAMINA_H

#include <string>
#include "Constants.h"

class sGirl;
struct sGirlShiftData;

/*!
 * Whether a girl can stand two shifts (stage 3 of the changes to the buildings, December 2026). Strong girls manage two
 * jobs, weaker ones a job and a free shift, and the player can see which is which before he plans.
 *
 * What a shift costs her is measured while she works and remembered with her job. For a job she has not done yet it is
 * estimated from measurements of all jobs: customers, fights and hunts tire a girl, farming and making things get
 * easier with skill, and most jobs cost nothing. On top of that comes a week of life (10, less her constitution / 10).
 */
namespace stamina {
    constexpr double FREE_SHIFT = -21;      ///< what a free shift gives back, on average
    constexpr int STANDS_WEEKS = 6;         ///< she stands a plan that tires her out no sooner than this
    constexpr int TIRES_WEEKS = 2;          ///< sooner than this it is too much

    /// What a shift of this job costs her: measured if she has it now or had it last in this shift, else estimated.
    double cost(const sGirl& girl, JOBS job, bool night);
    double estimate(const sGirl& girl, JOBS job);
    /// How much more tired a week with these jobs makes her, with the rest she gets anyway.
    double week(const sGirl& girl, JOBS day, JOBS night);

    /// Her job in this shift, or the one she goes back to if she rests now.
    JOBS planned(const sGirl& girl, bool night);

    enum class EVerdict { STANDS, TIRES, TOO_MUCH };
    struct sOutlook {
        double Week = 0;            ///< how much more tired a week makes her
        int Weeks = 0;              ///< after how many weeks she needs a week off; 0 for never
        EVerdict Verdict = EVerdict::STANDS;
    };
    sOutlook outlook(const sGirl& girl, JOBS day, JOBS night);
    /// With the jobs she is planned for.
    sOutlook outlook(const sGirl& girl);

    /// For the girl's card: a few words ("Rests a week in 4"), how good that is, and what to do about it.
    struct sAdvice {
        std::string Short;
        std::string Long;
        EVerdict Verdict = EVerdict::STANDS;
    };
    sAdvice advice(const sGirl& girl);
    /// "never tired out", "a week off after about 4 weeks"
    std::string text(const sOutlook& outlook);

    /// The end of a shift: remembers what it cost her.
    void record(const sGirlShiftData& shift, bool night);
}

#endif //WM_STAMINA_H
