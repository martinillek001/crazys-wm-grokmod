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

#ifndef WM_TREATMENTS_H
#define WM_TREATMENTS_H

#include <string>
#include <vector>
#include "Constants.h"

class sGirl;

/*!
 * The treatments of the clinic, ordered on the girl's card.
 *
 * A treatment still runs as a job of the clinic, with its doctors, nurses and counselors, but it is no job the player
 * plans: he sends a girl from any building, she moves to the clinic, gets the treatment once, and comes back to her
 * building and her jobs at the end of the week it is done.
 */
namespace treatments {
    /// All treatments, in the order of the list.
    const std::vector<JOBS>& all();
    bool is_treatment(JOBS job);

    struct sOffer {
        JOBS Job = JOB_UNSET;
        std::string Name;
        int Price = 0;          ///< paid when the treatment starts; nothing if she already began it
        int Weeks = 0;          ///< about how many; 0: until she is well
        bool Possible = false;
        std::string Reason;     ///< why not
        bool StaffMissing = false;  ///< it would help her, but nobody in the clinic can do it
        /// The line of the list: "Boob Job: 300 gold, about 3 weeks".
        std::string text() const;
    };
    /// What the clinic can do for her.
    std::vector<sOffer> offers(const sGirl& girl);
    /// Why she cannot be sent to the clinic at all; empty if she can.
    std::string blocked(const sGirl& girl);

    /// Whether the player sent her, so that she comes back.
    bool sent(const sGirl& girl);
    /// Sends her. False, and nothing changes, if that is not possible.
    bool send(sGirl& girl, JOBS job);
    /// Takes her out of the treatment and home at once. What was done so far counts if she comes back for the same.
    void take_home(sGirl& girl);

    /// At the end of the week, after all buildings: those who are done go home.
    void week_end();
}

#endif  // WM_TREATMENTS_H
