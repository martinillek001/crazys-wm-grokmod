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
#include <vector>

class sGirl;
class cBuilding;

/*!
 * Women who ask the player for work. Nobody asks at a house by chance alone: it must be one where a woman would want to
 * work. All of its girls are free, nearly all of them are content, and they live well. Every second week, with a chance
 * of one in two, three women come to one such house, and the player may take one of them on.
 */
namespace applicants {
    constexpr int EVERY_WEEKS = 2;
    constexpr int CHANCE = 50;              ///< percent, each time
    constexpr int COUNT = 3;                ///< how many come at once
    constexpr int MIN_GIRLS = 2;            ///< below this many girls nobody has heard of the house
    constexpr int CONTENT_HAPPINESS = 60;   ///< a girl this happy speaks well of the house...
    constexpr int CONTENT_PERCENT = 90;     ///< ...and so many percent of the girls have to
    constexpr int MIN_ACCOMMODATION = 4;    ///< "Comfortable", on the average of the girls; plain rooms allow it

    /// Why no woman would ask for work in this building, in a few words; empty if they may come.
    std::string why_not(const cBuilding& building);
    /// The same as a line for the screens; empty for a building where nobody works.
    std::string status(const cBuilding& building);

    class cApplicants {
    public:
        void reset();

        /// The end of the week: whether women come to one of the houses.
        void week_end();
        /// Women come to this building now, and the script asks the player. False if they would not.
        bool come_to(cBuilding& building);

        /// The house they came to, or nullptr.
        cBuilding* building() const;
        const std::vector<std::shared_ptr<sGirl>>& girls() const { return m_Girls; }

        /// The words for the script; `index` counts from 0.
        std::string intro() const;
        std::string label(int index) const;
        std::string details(int index) const;
        /// The player takes her on; returns what happens, for the player. The others go.
        std::string take(int index);
        /// Nobody is taken on.
        void send_away();

    private:
        std::vector<std::shared_ptr<sGirl>> m_Girls;    ///< not saved: they do not wait
        int m_Building = -1;                            ///< index in the player's buildings
    };
}

#endif //WM_APPLICANTS_H
