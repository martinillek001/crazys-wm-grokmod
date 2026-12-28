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

#ifndef WM_EVENTACTS_H
#define WM_EVENTACTS_H

#include <optional>
#include <string>
#include <vector>
#include "Constants.h"

class cGirlShift;
class sGirl;

/*!
 * \brief The sexual acts that an event of a job text can name (`<Text Level="4" Act="sex">`).
 * \details When she agrees to the event she does the act: she practises the skill (+1), the event shows the matching
 * image, a customer counts as served, vaginal sex can make her pregnant and a climax releases her lust. Whether she
 * agrees is her willingness at the level of the event, with the enjoyment of the act's activity (see willingness.h).
 */
namespace event_acts {
    struct sAct {
        const char* Name;
        int Skill;              ///< the skill she practises (SKILLS), -1 for none
        EActivity Activity;     ///< whose enjoyment counts for her willingness
        bool Customer;          ///< with a customer, who counts as served
        bool Pregnancy;         ///< vaginal sex: the customer can make her pregnant
        bool Release;           ///< she comes: it releases her lust
        bool Extreme;           ///< extreme content: a higher threshold of willingness
        bool NeedsExperience;   ///< not for a virgin
    };

    /// All acts, for the checks of the job texts.
    const std::vector<sAct>& all();

    /// The act with this name, or nullptr.
    const sAct* find(const std::string& name);

    /// Whether she can do the act at all: a virgin has no sex in an event, and her building may prohibit it.
    bool possible(const sGirl& girl, const sAct& act);

    /// What she does for a customer who wants `wanted`: just that, or one of `others` if her building prohibits it (no
    /// normal sex or group sex for a virgin). Nothing if all of them are prohibited.
    std::optional<SKILLS> allowed_act(cGirlShift& shift, SKILLS wanted, const std::vector<SKILLS>& others);

    /// She has sex with a customer, or with several at once: she can get pregnant, unless she uses anti-preg.
    void risk_pregnancy(cGirlShift& shift, int partners = 1);

    /// She does the act in this shift.
    void perform(cGirlShift& shift, const sAct& act);
}

#endif //WM_EVENTACTS_H
