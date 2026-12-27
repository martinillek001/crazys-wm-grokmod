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

#ifndef WM_FEASTS_H
#define WM_FEASTS_H

#include <string>
#include <vector>

class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * The feasts for the nobility in your house (stage 4 of the changes to the buildings, December 2026). Hostesses prepare
 * a feast for four weeks, the cook of the house helps them, and then you pay 500 gold and the nobility comes. How good
 * their work was decides how much favour the feast wins; the patrons of your girls are among the guests, and after a
 * good feast one of the others may ask for a girl. Without hostesses there are no feasts and no costs.
 */
namespace feasts {
    constexpr int WEEKS = 4;            ///< of work for one feast
    constexpr int COST = 500;           ///< gold for a feast
    constexpr int HOSTESSES = 3;        ///< so many work on it in a shift; the best ones count, and the best of three twice
    constexpr int COOK_PERCENT = 25;    ///< the cook's part of the quality
    constexpr int INN_FOOD = 60;        ///< the food without a cook of your own, as a performance
    constexpr int GOOD_GRADE = 4;       ///< from grade B on, a guest may ask for one of your girls at once

    /// The favour of the nobility for a feast of this grade (`establishment::grade_of`).
    int favour(int grade);

    class cFeasts {
    public:
        /// The work of a shift, reported by the hostesses and the cook.
        void hostess(double performance, bool night);
        void cook(double performance, bool night);
        /// The end of the week, after the last shift: holds the feast when it is ready and paid for.
        void week(cBuilding& house);

        int weeks() const { return m_Weeks; }           ///< of work done for the next feast
        int quality() const;                            ///< of this work, as a performance
        bool unpaid() const { return m_Unpaid; }        ///< the last feast had to wait for the gold
        int last_grade() const { return m_LastGrade; }  ///< of the feast of last week, or -1
        int last_favour() const { return m_LastFavour; }

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);
    private:
        struct sShift { std::vector<double> Hostesses; double Cook = 0; };
        sShift m_Shifts[2];             // this week's
        int m_Weeks = 0;
        double m_Work = 0;              // the sum of the quality of these weeks
        bool m_Unpaid = false;
        int m_LastGrade = -1;
        int m_LastFavour = 0;
    };

    /// The feasts of this building, or nullptr if it is not your house.
    cFeasts* of(cBuilding& building);
    const cFeasts* of(const cBuilding& building);
    /// The end of the week for your house.
    void week();
    /// "The next feast for the nobility is in 2 weeks and promises to be of grade B." and what the last one brought;
    /// empty without hostesses.
    std::string text(const cBuilding& house);
}

#endif //WM_FEASTS_H
