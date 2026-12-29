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

#ifndef WM_TOWN_EVENTS_H
#define WM_TOWN_EVENTS_H

#include <cstdint>
#include <string>
#include <vector>

namespace tinyxml2 { class XMLElement; }
class sGirl;
class cBuilding;

/*!
 * Stage 3b: the events of the factions. At the end of a week the town may come to the player with one of eleven
 * events, two for each faction, one for a rich house and two for an arena (ArenaEvents.h), picked by how the faction
 * stands with him: the captain of the guard wants a bigger share of the bribe, a hostile guard closes the street to a
 * brothel, a councillor asks for a gift for the bridge, a hostile city hall sends its tax collector, a countess invites
 * a girl to her ball, a nobleman complains of a rough guest, a hostile church preaches in front of a brothel, and a
 * priest asks the player to set an unhappy slave free.
 *
 * The game decides whether an event comes and prepares what it is about (the brothel, the girl, the sums); the
 * script (TownEvents.lua) asks the player and does what his answer means through the factions functions of the
 * script API.
 *
 * Stage 2 of the changes to the player's house (December 2026): the councillor, the mayor's secretary, the lord with a
 * complaint and the priest want to talk to the player. They wait in his house until he receives them (Audience.h), and
 * one he does not receive counts as refused. The other events happen at the end of the week, as before.
 */
namespace factions {
    enum class ETownEvent : int {
        NONE = -1,
        CAPTAIN = 0,    ///< the guard (not hostile, paid less than the full bribe): the captain wants a bigger share
        STREET,         ///< a hostile guard closes the street to a brothel for a week
        BRIDGE,         ///< the city hall (not hostile): a councillor asks for a gift for the bridge
        TAXES,          ///< a hostile city hall: the tax collector finds the books in disorder
        BALL,           ///< a favourable nobility: a countess invites one of the girls to her ball
        GUEST,          ///< the nobility (not favourable): a nobleman complains of a rough guest
        PREACHER,       ///< a hostile church: a preacher preaches in front of a brothel
        PRIEST,         ///< the church (not hostile): a priest asks the player to set an unhappy slave free
        WORKS,          ///< the city hall (not hostile) asks a rich house to pay for a public building, see HouseSize.h
        SERMON,         ///< the church (not favourable): a preacher in front of the arena, see ArenaEvents.h
        DUEL,           ///< the nobility (not hostile): a countess wants a fight at her ball, see ArenaEvents.h
    };
    constexpr int TOWN_EVENT_COUNT = 11;

    /// "captain", "street", ... (for the save and the log)
    const char* town_event_key(ETownEvent event);
    ETownEvent town_event_from_key(const char* key);

    /// Whether somebody comes to talk to the player, and waits in his house until he has time for him.
    bool visits(ETownEvent event);
    /// The favour that sending such a visitor away costs.
    constexpr int BRIDGE_REFUSED = -2;
    constexpr int WORKS_REFUSED = -5;
    constexpr int GUEST_REFUSED = -5;
    constexpr int PRIEST_REFUSED = -3;

    /// the captain wants this much more a week, up to the bribe that still buys his favour (see BRIBE_MAX_POINTS)
    constexpr int CAPTAIN_RAISE = 50;
    /// a week ends with an event at this chance, if one fits and the last was at least `TOWN_EVENT_PAUSE` weeks ago
    constexpr int TOWN_EVENT_CHANCE = 30;
    constexpr int TOWN_EVENT_PAUSE = 3;
    /// the same event comes again at the earliest this many weeks later (the town has more than one councillor, but
    /// the player should not meet the same one every season)
    constexpr int TOWN_EVENT_REPEAT = 26;
    /// the street closed by the guard: the bribe to open it is this many percent of the brothel's income last week
    constexpr int STREET_BRIBE_PERCENT = 20;
    constexpr int STREET_MIN_BRIBE = 100;
    /// the tax collector: the back taxes are this many percent of the average weekly profit; his bribe is a quarter
    constexpr int TAX_FINE_PERCENT = 50;
    constexpr int TAX_MIN_FINE = 300;
    constexpr int TAX_BRIBE_DIVISOR = 4;
    /// the priest asks for a slave whose happiness is below this
    constexpr int PRIEST_UNHAPPY = 40;
    /// a girl goes to the ball in this gown, unless she has one fit for court already
    constexpr const char* BALL_GOWN = "Noble Gown";
    constexpr const char* ROYAL_GOWN = "Royal Gown";

    /// How the ball went for her: 2 the belle of the ball (her evening at least B), 0 a faux pas (below C, and with a
    /// refinement below patrons::FAUX_PAS_REFINEMENT), else 1.
    int ball_outcome(const sGirl& girl);

    class cTownEvents {
    public:
        void reset();

        /// The end of the week: the customers a past event kept away come back, and an event may come.
        void week_end();
        /// Whether the event fits the town now.
        bool fits(ETownEvent event) const;
        /// Starts the event (the week end, or the tests): prepares it and runs its script. False if it does not fit.
        bool start(ETownEvent event);
        /// Only prepares it: the visitor waits. False if it does not fit.
        bool prepare(ETownEvent event);
        /// The event in the scripts (events.h) of the one that is prepared.
        const char* script_event() const;

        /// Whether the visitor still has something to talk about: the slave the priest asks for is still a slave, ...
        bool waits() const;
        /// The player lost the building at this index in his list.
        void building_sold(int index);
        /// The visitor and what he wants, for the office.
        std::string visitor() const;
        std::string matter() const;
        /// The player sent the visitor away, or had no time for him: it costs him favour, a little less after the word
        /// of the companion if she sits with him. Returns what happened, for the news of the week.
        std::string refused();

        /// The event the script is about, and what it is about.
        ETownEvent pending() const { return m_Pending; }
        /// the captain's raise, the bribe to open the street, the back taxes, the price of the gown (0 if she has
        /// one), or the gift for the poor
        int gold() const { return m_Gold; }
        /// the chance in percent that the tax collector takes the bribe
        int chance() const { return m_Chance; }
        /// the brothel of the event (the street, the preacher) or its arena (the sermon), or nullptr
        cBuilding* brothel() const;
        /// the girl of the event (the ball, the priest), or nullptr
        sGirl* girl() const;
        /// the woman of the league whom the countess has invited (the duel), or 0
        int other() const { return m_Other; }

        /// Next week, this many percent of the guests of the event's brothel stay away, for the reason given ("The
        /// guard has closed the street to your brothel"). For an arena it is the gold of the crowd, and below 0 more of it.
        void keep_away(int percent, std::string reason);
        /// How many percent of its guests stay away from this brothel this week.
        int kept_away(const cBuilding& brothel) const;
        /// By how many percent the crowd of this arena pays more this week, below 0 less.
        int crowd_percent(const cBuilding& arena) const;
        const std::string& kept_away_reason() const { return m_AwayReason; }

        /// Whether the week end brings events, the town's and the incidents of the theatre (the tests of other things
        /// turn them off; not saved).
        bool enabled() const { return m_Enabled; }
        void enabled(bool on) { m_Enabled = on; }

        /// The player paid for a public building: for so many weeks the city does not tax his profit.
        void free_of_profit_tax(int weeks);
        int tax_free_weeks() const;

        int last_week() const { return m_LastWeek; }
        void last_week(int week) { m_LastWeek = week; }
        ETownEvent last() const { return m_Last; }
        /// The week the event last came (-1000: never).
        int week_of(ETownEvent event) const;

        void save(tinyxml2::XMLElement& el) const;
        /// Loads the state; without an element (an older save), no event has come yet.
        void load(const tinyxml2::XMLElement* el);

    private:
        /// the events that fit now, in the order of ETownEvent
        std::vector<ETownEvent> fitting() const;
        cBuilding* busiest_brothel() const;
        sGirl* belle() const;
        sGirl* unhappy_slave() const;

        bool m_Enabled = true;
        ETownEvent m_Pending = ETownEvent::NONE;
        int m_Gold = 0;
        int m_Chance = 0;
        int m_Brothel = -1;             ///< index in the player's buildings
        std::uint64_t m_Girl = 0;
        int m_Other = 0;
        ETownEvent m_Last = ETownEvent::NONE;
        int m_Weeks[TOWN_EVENT_COUNT] = {-1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000};
        int m_LastWeek = -1000;
        int m_AwayBrothel = -1;         ///< index in the player's buildings
        int m_AwayPercent = 0;
        std::string m_AwayReason;
        int m_TaxFreeUntil = 0;         ///< the first week of the profit tax again
    };
}

#endif //WM_TOWN_EVENTS_H
