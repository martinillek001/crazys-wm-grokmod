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

#ifndef WM_HOUSEHOLD_H
#define WM_HOUSEHOLD_H

#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "Constants.h"

class cBuilding;
class sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * Your household (stage 1 of the changes to the player's house, December 2026).
 *
 * Who comes to you of her own will, as a gift or with papers moves into the house and starts with the onboarding; who is
 * brought by force waits in the dungeon. The onboarding ends by itself, and then she goes to the building you chose.
 *
 * The house has room for three of five positions, a residence for four (Residence.h): the housekeeper (the Head
 * Girl), the teacher (the Mistress), the companion (the best of the hostesses) and the scribe. And your own time buys a girl
 * a personal lesson.
 */
namespace household {
    // ---- the onboarding ----
    constexpr int ONBOARDING_MIN_WEEKS = 4;     ///< it ends after so many weeks, if she obeys by then
    constexpr int ONBOARDING_MAX_WEEKS = 8;     ///< and now in any case
    constexpr int ONBOARDING_OBEDIENCE = 50;
    /// sGirl::m_OnboardingWeeks counts her weeks; below zero it is over:
    constexpr int WAITS_FOR_ROOM = -1;          ///< the building she should go to is full
    constexpr int ONBOARDED = -2;

    /// Whether the onboarding can still teach her something: a sex skill the house allows, below its cap.
    bool can_learn(const sGirl& girl);
    /// Whether the Head Girl sends her to the onboarding by herself: a new girl who does not obey yet or knows little.
    /// Never your daughter.
    bool needs_onboarding(const sGirl& girl);

    // ---- the positions ----
    enum class EPosition { HOUSEKEEPER, TEACHER, COMPANION, SCRIBE, BODYGUARD, NONE };
    EPosition position_of(JOBS job);
    /// The positions the girls of the house hold, also while auto rest gives them a week off.
    std::vector<EPosition> positions(const cBuilding& house, const sGirl* without = nullptr);
    /// Those that take up the room for them: what your wife does is beside them (Family.h).
    std::vector<EPosition> positions_beside_wife(const cBuilding& house, const sGirl* without = nullptr);
    /// Why the rules of the house keep her from this job, or an empty string.
    std::string why_not(const sGirl& girl, JOBS job);

    /// The companion: the best of the hostesses, or nullptr.
    const sGirl* companion();
    /// How much her word counts when somebody comes to talk to you (Audience.h), 0 to 3. The nobility listens less to a
    /// slave.
    int companions_word(bool nobility);

    // ---- the housekeeper ----
    constexpr long SAVES_AT_MOST = 1000;        ///< gold a week, of the profit tax and the food together
    constexpr int KEEPS_CLEAN = 10;             ///< in a house with up to so many girls nobody else has to clean
    /// What she saves of the profit tax and the bought food, in percent.
    int saves_percent(double performance);

    // ---- the scribe ----
    /// How many more talks she makes time for in a week.
    int talks(double performance);
    /// Whether she is good enough to find out what your guests want before you receive them (Audience.h).
    bool scribe_finds_out();

    // ---- your lessons ----
    constexpr int LESSONS_A_WEEK = 5;           ///< together with your evenings (Family.h)
    constexpr int LESSON_LIMIT = 80;            ///< you teach a skill up to this value
    constexpr int LESSON_SLOW_ABOVE = 60;       ///< and from here on half as fast
    /// The skills you may teach her now, the ones she knows least first.
    std::vector<SKILLS> lesson_skills(const sGirl& girl);
    /// What a lesson in this skill gives her: at least and at most.
    std::pair<int, int> lesson_gain(const sGirl& girl, SKILLS skill);
    /// Why you cannot give her a lesson, in a few words ("she had her lesson this week"), or an empty string. The talk
    /// itself is paid already; the lesson costs another one.
    std::string why_no_lesson(const sGirl& girl);

    class cHousehold {
    public:
        void reset();
        void load(const tinyxml2::XMLElement* el);
        void save(tinyxml2::XMLElement& el) const;

        /// A new girl who did not come by force. She moves into the house, into another building if that is full, or into
        /// the dungeon (for this reason) if there is no room at all; while a week is processed she does so at its end.
        /// Returns where she goes, as a sentence.
        std::string arrive(std::shared_ptr<sGirl> girl, int dungeon_reason);

        /// The building with a free room she would move into, the house first; nullptr without any.
        cBuilding* free_home() const;

        /// Where the girls go after the onboarding: a building, or nullptr if they stay in the house.
        cBuilding* after_onboarding() const;
        void after_onboarding(const cBuilding* building);

        /// The start of the week: nobody holds a position the house has no room for.
        void begin_week();
        /// The work of a shift, reported by the housekeeper and the scribe.
        void housekeeper(double performance, bool night) { m_Housekeeper[night] = performance; }
        void scribe(double performance, bool night) { m_Scribe[night] = performance; }
        /// What the housekeeper saves of a bill for food or of the profit tax this week, in gold.
        long save_on(long bill);
        /// After the last shift: what the scribe did for the next week.
        void shifts_done();
        /// The end of the week, after the taxes: the onboarding, and what the housekeeper saved.
        void week_end();
        /// The girls who arrived during the week move in.
        void move_in();

        long saved_last_week() const { return m_SavedLastWeek; }

        /// Your lessons and evenings of this week.
        int lessons() const;
        /// One more of them.
        void spend_time();
        /// Your lesson: she learns, and it costs you a talk. Returns the points she gained.
        int give_lesson(sGirl& girl, SKILLS skill);

    private:
        struct sArrival {
            std::shared_ptr<sGirl> Girl;
            cBuilding* Building;
        };
        /// Whether one more girl fits in, besides those who are on their way.
        bool has_room(const cBuilding& building) const;
        void onboarding_week(cBuilding& house);

        std::vector<sArrival> m_Arrivals;       // not saved: they have moved in when the week is over
        double m_Housekeeper[2] = {-1, -1};     // the performance by day and at night, -1 if she did not work
        double m_Scribe[2] = {-1, -1};
        long m_Saved = 0;
        long m_SavedLastWeek = 0;
        std::string m_After;                    // the lot of the building, "house", or empty for your first brothel
        int m_Lessons = 0;                      // and evenings
        int m_LessonWeek = -1;                  // the week they were in
    };
}

#endif //WM_HOUSEHOLD_H
