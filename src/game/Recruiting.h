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

#ifndef WM_RECRUITING_H
#define WM_RECRUITING_H

#include <memory>
#include <string>
#include <vector>

class sGirl;

/*!
 * The recruiter at the city gate (stage 4 of the changes to the buildings, December 2026): one free girl of yours, from
 * any building, stands there in both shifts and talks the women who come to town into working for you. She was a job of
 * your own house before; now you send her from the city gate on the town map, and she keeps her room where she lives.
 */
namespace recruiting {
    /// Your recruiter, also while auto rest gives her a week off; nullptr without one.
    std::shared_ptr<sGirl> recruiter();
    /// Who could do it, the best first: free girls in your buildings who are not in the clinic and have no patron.
    std::vector<std::shared_ptr<sGirl>> candidates();
    /// Sends her to the gate; the one who stood there before gets free time. Returns why not, or an empty string.
    std::string send(sGirl& girl);
    void call_back();

    /// The chance of a shift, in percent, that a recruiter of this performance brings a girl. Your disposition moves it
    /// by up to three points.
    int chance(double performance);
    /// The chance of a week (two shifts) for this girl.
    int week_chance(const sGirl& girl);
}

#endif //WM_RECRUITING_H
