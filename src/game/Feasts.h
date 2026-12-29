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

#include <map>
#include "ShowFight.h"
#include <string>
#include <vector>

class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * The feasts for the nobility in your house (stage 4 of the changes to the buildings, December 2026). Hostesses prepare
 * a feast for four weeks, the cook of the house helps them, and then you pay 500 gold and the nobility comes. How good
 * their work was decides how much favour the feast wins; the patrons of your girls are among the guests, and after a
 * good feast one of the others may ask for a girl. Without hostesses there are no feasts and no costs.
 *
 * Stage 2 of the changes to the player's house: before the hostesses begin, you choose whom the feast is for. The
 * nobility comes as often as you invite it. The city hall, the poor of the church and each rival come once in eight
 * weeks at most, and then the next feast is for the nobility again. Stage 4: in the great hall of a residence the player
 * can give grand feasts.
 */
namespace feasts {
    constexpr int WEEKS = 4;            ///< of work for one feast
    constexpr int COST = 500;           ///< gold for a feast
    constexpr int COST_CHURCH = 250;    ///< the poor want no wine and no musicians
    constexpr int HOSTESSES = 3;        ///< so many work on it in a shift; the best ones count, and the best of three twice
    constexpr int COOK_PERCENT = 25;    ///< the cook's part of the quality
    constexpr int COOK_PERCENT_CHURCH = 60; ///< the poor come for the food
    constexpr int INN_FOOD = 60;        ///< the food without a cook of your own, as a performance
    constexpr int GOOD_GRADE = 4;       ///< from grade B on, a guest may ask for one of your girls at once

    constexpr int GRAND_COST = 2;       ///< a grand feast in the great hall (Residence.h) costs so many times as much
    constexpr int GRAND_PERCENT = 150;  ///< and changes the favour of its guests by so much

    constexpr int PAUSE = 8;            ///< weeks between two feasts for the same guests, except for the nobility

    enum class EGuests : int { NOBILITY, CITY_HALL, CHURCH, RIVAL };
    /// Whom a feast is for.
    struct sInvitation {
        EGuests Guests = EGuests::NOBILITY;
        std::string Rival;              ///< his name, for a dinner of reconciliation
        bool operator==(const sInvitation& other) const { return Guests == other.Guests && Rival == other.Rival; }
        bool operator!=(const sInvitation& other) const { return !(*this == other); }
    };
    /// "the nobility", "the city hall", "the poor of the church", or the name of the rival.
    std::string name(const sInvitation& invitation);
    /// Everyone you could invite: the nobility, the city hall, the church and the rivals.
    std::vector<sInvitation> everyone();
    int cost(EGuests guests);
    int cook_percent(EGuests guests);
    /// What a feast for them costs and brings, in a sentence or two.
    std::string describe(const sInvitation& invitation, bool grand = false);

    /// The favour of these guests for a feast of this grade (`establishment::grade_of`); of a rival, his attitude.
    int favour(EGuests guests, int grade, bool grand = false);

    class cFeasts {
    public:
        /// The work of a shift, reported by the hostesses and the cook.
        void hostess(double performance, bool night);
        void cook(double performance, bool night);
        /// The end of the week, after the last shift: holds the feast when it is ready and paid for.
        void week(cBuilding& house);

        /// Whom the feast in preparation is for, and the one after it. Without any work done yet, the choice is for the
        /// next feast; otherwise for the one after it.
        const sInvitation& guests() const { return m_Guests; }
        const sInvitation& later() const { return m_Later; }
        /// The invitation that `invite` changes.
        const sInvitation& open() const { return m_Weeks == 0 ? m_Guests : m_Later; }
        /// Why they would not come to the feast you can still choose the guests of; empty if they would.
        std::string why_not(const sInvitation& invitation) const;
        /// False if they would not come.
        bool invite(const sInvitation& invitation);

        /// The player gives grand feasts from now on; only with a great hall.
        void grand(bool on) { m_Grand = on; }
        bool grand() const { return m_Grand; }
        /// What the feast in preparation costs.
        int price() const { return cost(m_Guests.Guests) * (m_Grand ? GRAND_COST : 1); }

        /// Who shows a fight at the feasts (ShowFight.h). The poor of the church get none.
        void show(show::EWho who) { m_Show = who; }
        show::EWho show() const { return m_Show; }
        /// What the trophies of the arena and the show fight would add to the quality of the feast in preparation now.
        int extra() const;

        int weeks() const { return m_Weeks; }           ///< of work done for the next feast
        int quality() const;                            ///< of this work, as a performance
        bool unpaid() const { return m_Unpaid; }        ///< the last feast had to wait for the gold
        int last_grade() const { return m_LastGrade; }  ///< of the feast of last week, or -1
        int last_favour() const { return m_LastFavour; }
        bool last_show() const { return m_LastShow; }   ///< two women of the arena fought there
        const sInvitation& last_guests() const { return m_LastGuests; }

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);
    private:
        struct sShift { std::vector<double> Hostesses; double Cook = 0; };
        bool may_come(const sInvitation& invitation, int in_weeks) const;
        std::string hold(int grade);    // the effects of the feast on its guests, for the news

        sInvitation m_Guests;
        sInvitation m_Later;
        sInvitation m_LastGuests;
        std::map<std::string, int> m_LastWeeks;     // by guests, the week of their last feast
        sShift m_Shifts[2];             // this week's
        int m_Weeks = 0;
        double m_Work = 0;              // the sum of the quality of these weeks
        bool m_Unpaid = false;
        bool m_Grand = false;
        show::EWho m_Show = show::NOBODY;
        bool m_LastShow = false;
        int m_LastGrade = -1;
        int m_LastFavour = 0;
    };

    /// The feasts of this building, or nullptr if it is not your house.
    cFeasts* of(cBuilding& building);
    const cFeasts* of(const cBuilding& building);
    /// The end of the week for your house.
    void week();
    /// "The next feast, for the nobility, is in 2 weeks and promises to be of grade B." and what the last one brought;
    /// empty without hostesses.
    std::string text(const cBuilding& house);
}

#endif //WM_FEASTS_H
