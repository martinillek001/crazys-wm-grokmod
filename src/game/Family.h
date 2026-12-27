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

#ifndef WM_FAMILY_H
#define WM_FAMILY_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class cBuilding;
class sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * Those who are close to you (stage 3 of the changes to the player's house, December 2026).
 *
 * You invite a girl for an evening, which costs your time like a lesson (Household.h). After a few evenings together she may
 * be your favourite, a free girl or a slave; there is one, and no job: she has the best room of your house, and the others
 * may be jealous. A free girl who has been with you for half a year may marry you, if she wants to. And a slave who served
 * you for a year can be set free with honours.
 *
 * Your daughter and a lord's maid (Audience.h) never spend an evening with you, and are neither favourite nor wife.
 */
namespace family {
    // ---- the evenings ----
    constexpr int EVENING_LOVE = 3;
    constexpr int EVENING_HAPPINESS = 5;
    constexpr int EVENING_FEAR = -2;
    constexpr int SPOILED_LOVE = -3;            ///< something in her drink, or you did not leave her alone
    /// Why you cannot invite her, in a few words ("you spent an evening with her this week"), or an empty string. The talk
    /// itself is paid already; the evening costs another one, except with your favourite.
    std::string why_no_evening(const sGirl& girl);

    // ---- your favourite ----
    constexpr int FAVOURITE_EVENINGS = 3;
    constexpr int FAVOURITE_LOVE = 50;
    /// She loves you more, is happy and obeys, each week.
    constexpr int WEEK_LOVE = 2, WEEK_HAPPINESS = 5, WEEK_OBEDIENCE = 1;
    /// Of the others in your house who love you, at most one is jealous in a week: this chance for each, up to a limit.
    constexpr int JEALOUS_FROM_LOVE = 60, JEALOUS_CHANCE = 5, JEALOUS_CHANCE_MAX = 30;
    constexpr int JEALOUS_LOVE = -3, JEALOUS_HAPPINESS = -10;
    /// When she is no longer your favourite.
    constexpr int DROPPED_LOVE = -10, DROPPED_HAPPINESS = -20;
    bool is_favourite(const sGirl& girl);
    std::string why_not_favourite(const sGirl& girl);

    // ---- your wife ----
    constexpr int WEDDING_WEEKS = 26;           ///< with you
    constexpr int WEDDING_EVENINGS = 8;         ///< spent together
    constexpr int WEDDING_COST = 5000;
    constexpr int ASK_AGAIN_WEEKS = 8;          ///< after a no
    constexpr int WEDDING_CHURCH = 10;
    constexpr int WEDDING_LOVE = 10, WEDDING_HAPPINESS = 30;
    bool is_wife(const sGirl& girl);
    std::string why_no_wedding(const sGirl& girl);
    /// The chance that she says yes, 5 to 95 %.
    int yes_chance(const sGirl& girl);
    /// What the nobility thinks of her: -5 to 5 points, by her refinement.
    int wedding_nobility(const sGirl& girl);
    /// Your wife does not work for customers; each week in which she does costs you this.
    constexpr int WORKS_CHURCH = -3, WORKS_LOVE = -10, WORKS_HAPPINESS = -10;
    /// Another girl is your favourite: what your wife feels, each week.
    constexpr int RIVAL_LOVE = -3, RIVAL_HAPPINESS = -5;
    /// The end of the marriage. She takes her share if you part, or if she runs away.
    constexpr int DIVORCE_CHURCH = -10;
    constexpr int DIVORCE_PERCENT = 10;
    constexpr long DIVORCE_MAX = 20000;
    /// A tenth of your gold and your savings.
    long divorce_share();

    // ---- a slave leaves with honours ----
    constexpr int SERVICE_WEEKS = 52;
    constexpr int STAYS_FROM_LOVE = 40;         ///< she stays if you ask her to
    constexpr int FAREWELL_GOLD = 500;
    constexpr int FAREWELL_DISPOSITION = 5;
    /// Your other slaves see that service is rewarded, once in so many weeks.
    constexpr int EXAMPLE_WEEKS = 8;
    constexpr int EXAMPLE_HAPPINESS = 5, EXAMPLE_OBEDIENCE = 2;
    std::string why_no_release(const sGirl& girl);

    class cFamily {
    public:
        void reset();
        void load(const tinyxml2::XMLElement* el);
        void save(tinyxml2::XMLElement& el) const;

        /// Your evening: it costs your time now, and she remembers it when it is over. Returns false if you cannot invite her.
        bool begin_evening(sGirl& girl);
        /// Whatever you did, it was no evening for her.
        void spoil_evening() { m_Spoiled = true; }
        /// Returns whether it counts as an evening together.
        bool end_evening(sGirl& girl);

        sGirl* favourite() const;
        /// She takes the best room of your house. The favourite so far has to leave it, and is hurt.
        void make_favourite(sGirl& girl);
        void end_favourite();

        /// Your wife, wherever she is: in a building, in your dungeon or in the prison of the town.
        sGirl* wife() const;
        /// You ask her. If she says yes, you are married at once: she moves into your house and is your favourite.
        bool propose(sGirl& girl);
        /// She takes her share and leaves you at the end of the week.
        void divorce();

        /// She is free, and an example for the others. Returns whether she stays; she leaves at the end of the week if she
        /// does not want to, or if you send her off with some gold.
        bool release(sGirl& girl, bool ask_her_to_stay);
        /// Whether she has packed her things.
        bool leaving(const sGirl& girl) const;

        void begin_week();
        void week_end();

    private:
        friend bool is_favourite(const sGirl& girl);
        friend bool is_wife(const sGirl& girl);
        void best_room(sGirl& girl);
        /// Takes the best room and the title from her.
        void drop_favourite(sGirl& girl);
        void check_favourite();
        void check_wife();
        void end_marriage(sGirl* girl, bool with_share, const std::string& what);
        void favourite_week(sGirl& girl);
        void jealousy(const sGirl& favourite);
        void wife_week(sGirl& girl);
        void move_out();

        std::uint64_t m_Favourite = 0;          // 0: none
        int m_RoomBefore = 0;                   // the accommodation she had before
        std::uint64_t m_Wife = 0;
        std::shared_ptr<sGirl> m_WifeGirl;      // so that we still know who she was when she is gone; not saved
        bool m_WifeWorks = false;               // for customers, in the week in progress
        std::vector<std::uint64_t> m_Leaving;
        int m_ExampleWeek = -1;                 // when a slave last left with honours
        bool m_Spoiled = false;                 // the evening in progress
    };
}

#endif //WM_FAMILY_H
