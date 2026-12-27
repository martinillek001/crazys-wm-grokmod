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

#ifndef WM_APPLICANTS_H
#define WM_APPLICANTS_H

#include <memory>
#include <string>

class sGirl;
class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * Women who ask the player for work. Nobody asks at a house by chance alone: it must be one where a woman would want to
 * work, where the girls are happy and live well. Every second week, with a chance of one in two, a woman comes to one
 * such house, and the player may take her on. She waits in the player's house until he receives her (Audience.h).
 */
namespace applicants {
    constexpr int EVERY_WEEKS = 2;
    constexpr int CHANCE = 50;              ///< percent, each time
    constexpr int MIN_GIRLS = 2;            ///< below this many girls nobody has heard of the house
    constexpr int MIN_HAPPINESS = 90;       ///< on the average of the girls, free or slaves
    constexpr int MIN_ACCOMMODATION = 4;    ///< "Comfortable", on the average of the girls; plain rooms allow it

    /// Why no woman would ask for work in this building, in a few words; empty if they may come.
    std::string why_not(const cBuilding& building);
    /// The same as a line for the screens; empty for a building where nobody works.
    std::string status(const cBuilding& building);

    class cApplicants {
    public:
        void reset();

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        /// The end of the week: whether a woman comes to one of the houses.
        void week_end();
        /// A woman comes to this building now and waits for the player. False if none would.
        bool come_to(cBuilding& building);

        /// The player lost the building at this index in his list.
        void building_sold(int index);

        /// The house she came to, or nullptr.
        cBuilding* building() const;
        /// The woman who asks for work now, or nullptr.
        const std::shared_ptr<sGirl>& girl() const { return m_Girl; }

        /// Who she is and where she wants to work, for the script.
        std::string text() const;
        /// The player takes her on, or not. Returns what happens, for the player; empty if there is nothing to say.
        std::string answer(bool take);

    private:
        std::shared_ptr<sGirl> m_Girl;
        int m_Building = -1;                ///< index in the player's buildings
    };
}

#endif //WM_APPLICANTS_H
