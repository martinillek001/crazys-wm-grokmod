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

#ifndef WM_FACTIONS_H
#define WM_FACTIONS_H

#include <array>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "cEvents.h"

namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 3b: the factions of the town. The guard, the city hall, the nobility and the church each have a standing
 * with the player, from -100 to 100 in five tiers. The player's deeds move it, and each week the standing the week
 * began with fades by 5% toward 0: a single deed fades by half in about 13 weeks, and only steady behaviour keeps a
 * faction on your side (3 points a week settle at 60, an ally). The game keeps the standings in tenths of a point,
 * so that small steps and the fading add up; the player sees whole points.
 */
namespace factions {
    enum class EFaction : int { GUARD = 0, CITY_HALL = 1, NOBILITY = 2, CHURCH = 3 };
    constexpr int COUNT = 4;
    constexpr EFaction ALL[COUNT] = {EFaction::GUARD, EFaction::CITY_HALL, EFaction::NOBILITY, EFaction::CHURCH};

    enum class ETier : int { ENEMY = 0, HOSTILE = 1, NEUTRAL = 2, FAVOURABLE = 3, ALLY = 4 };
    constexpr int MIN_STANDING = -100;
    constexpr int MAX_STANDING = 100;
    /// the tiers: an ally from 60, favourable from 20, hostile at -20 and below, an enemy at -60 and below
    constexpr int ALLY_FROM = 60;
    constexpr int FAVOURABLE_FROM = 20;
    constexpr int HOSTILE_FROM = -20;
    constexpr int ENEMY_FROM = -60;
    /// each week the standing the week began with moves this many percent back toward 0, at least a tenth of a point
    constexpr int DRIFT_PERCENT = 5;
    /// the office explains the standing with what moved it in the last this many weeks
    constexpr int REASON_WEEKS = 4;

    /// "The guard", "The city hall", ...
    const char* name(EFaction faction);
    /// "Guard", "City hall", ... (for lists and the save)
    const char* short_name(EFaction faction);
    /// The faction of a name as the scripts write it ("guard", "City hall", "the church", ...); false if none.
    bool faction_by_name(const std::string& name, EFaction& faction);
    ETier tier_of(int standing);
    /// "an enemy", "hostile", "neutral", "favourable", "an ally"
    const char* tier_name(ETier tier);
    /// "Enemy", "Hostile", "Neutral", "Favourable", "Ally" (for the cards)
    const char* tier_label(ETier tier);
    /// "Favourable +25", for the cards
    std::string standing_text(int standing);
    /// The drift of a week, in tenths of a point: how much a standing of `tenths` at the start of the week moves back
    /// toward 0 (negative for a positive standing).
    int drift_tenths(int tenths);
    /// A standing in tenths as whole points, rounded.
    int to_points(int tenths);

    // --- the guard and the city hall ----------------------------------------------------------------------------------
    /// A bribe of a week raises the standing by one point for each `BRIBE_PER_POINT` gold, at most `BRIBE_MAX_POINTS`.
    constexpr int BRIBE_PER_POINT = 50;
    constexpr int BRIBE_MAX_POINTS = 4;
    int bribe_points(int gold);
    /// each girl who serves in the city guard raises the guard's standing by this much a week, at most the second
    constexpr int CITY_GUARD_POINTS = 1;
    constexpr int CITY_GUARD_MAX_POINTS = 4;
    /// the guard's standing falls by a third of the suspicion that crimes in town raised this week
    constexpr int SUSPICION_SHARE = 3;
    /// How much the guard's standing falls for the suspicion of the street crimes of a week, in tenths.
    int street_crime_tenths(int suspicion);
    /// a slave without papers that a raid finds; the court
    constexpr int CONFISCATION_GUARD = -5;
    constexpr int COURT_GUARD = -10;
    constexpr int COURT_CITY_HALL = -15;
    /// a hostile guard (an enemy) arrests a gang on a criminal mission from this suspicion on, instead of 60
    constexpr int ENEMY_GANG_ARREST_LEVEL = 40;
    /// The raid chance in percent of the chance without a standing: 100 - standing / 2, so an ally cuts the raids by
    /// at least 30% and an enemy raises them by at least 30%.
    int raid_percent(int guard);
    /// The price of a brothel licence in percent: 75 from an ally, 125 from an enemy, else 100.
    int licence_percent(int city_hall);
    /// A city hall on your side keeps a protective hand over you: its officials bury the complaints, and the suspicion
    /// falls faster. Each week it falls by this many percent: 10, plus an eighth of a positive standing (an ally at 60
    /// 17%, at most 22%). A hostile city hall does not slow it down: the guard and the courts already punish enough.
    constexpr int SUSPICION_FADE_PERCENT = 10;
    constexpr int CITY_HALL_FADE_DIVISOR = 8;
    int suspicion_fade_percent(int city_hall);
    /// The chance that a bribed judge looks away: 50% plus half the city hall's standing, from 5% to 95%.
    int judge_bribe_chance(int city_hall);
    /// Whether a source of suspicion is a crime in the streets that the guard takes personally (rackets, theft,
    /// attacks, debt collecting). The crimes behind closed doors only count once they come out.
    bool street_crime(const std::string& source);

    // --- the church ----------------------------------------------------------------------------------------------------
    /// The church's points for a donation to the temple: 50 gold +2, 200 gold +5, 500 gold +10.
    int donation_points(int gold);
    /// two visits of your girls to the church in their free time in a week raise its standing by a point (at most one)
    constexpr int CHURCH_VISITS_PER_POINT = 2;
    constexpr int CHURCH_VISIT_MAX_POINTS = 1;
    /// each slave you set free
    constexpr int FREEING_CHURCH = 3;
    /// A hostile church preaches against the brothels: this many percent of the middle-class guests stay away (10,
    /// an enemy 20, else 0).
    int sermon_percent(int church);
    /// An allied church blesses your house: your girls catch diseases from the customers at this many percent of the
    /// chance (75), else 100.
    int blessing_disease_percent(int church);
    /// An enemy church hides your runaways in the temple, where your gangs cannot take them back.
    bool church_hides_runaways(int church);
    /// An allied church talks a runaway into coming back: this chance a week, for each.
    constexpr int CHURCH_RETURN_CHANCE = 20;
    bool church_returns_runaways(int church);

    class cFactions {
    public:
        /// A new game: everyone neutral, the church at half the player's disposition.
        void reset(int disposition);

        int standing(EFaction faction) const;
        ETier tier(EFaction faction) const;
        /// Moves the standing by `amount` points (within -100 and 100) and notes it under `reason`. Returns the real
        /// change in points.
        int change(EFaction faction, int amount, const std::string& reason);
        /// The same in tenths of a point, for the small steps (a third of a point of suspicion, ...).
        int change_tenths(EFaction faction, int tenths, const std::string& reason);
        /// The standing in tenths of a point.
        int tenths(EFaction faction) const;
        /// How much the standing changed over the last weeks (since the oldest week the office remembers).
        int trend(EFaction faction) const;
        /// What moved the standing in the last `REASON_WEEKS` weeks, the biggest first, at most `count` of them.
        std::vector<std::pair<std::string, int>> reasons(EFaction faction, int count) const;
        /// For the office: the tier, the standing, what moved it and what it does.
        std::string explain(EFaction faction) const;

        /// The end of the week: the standings drift back toward 0, the week's changes go to the town report and a new
        /// week of reasons begins.
        void week_end();
        /// The town report of the last week (the week summary's "Town").
        const cEvents& GetEvents() const { return m_Events; }
        void clear_events() { m_Events.Clear(); }

        /// The weekly bribe to the captain of the guard, apart from the bribes to the officials of the city hall.
        int guard_bribe() const { return m_GuardBribe; }
        void guard_bribe(int gold) { m_GuardBribe = gold < 0 ? 0 : gold; }
        /// A girl of the player went to church in her free time (counted for the week, see `church_visit_points`).
        void church_visit() { ++m_ChurchVisits; }
        /// The church's points for the visits of this week, and a new week of visits.
        int church_visit_points();
        /// An allied guard warns the player a week before a raid: the raid comes next week.
        bool raid_warned() const { return m_RaidWarned; }
        void raid_warned(bool warned) { m_RaidWarned = warned; }

        void save(tinyxml2::XMLElement& el) const;
        /// Loads the standings; without an element (an old save), everyone is neutral and the church at half the
        /// player's disposition.
        void load(const tinyxml2::XMLElement* el, int disposition);

    private:
        /// all in tenths of a point
        struct sStanding {
            int Value = 0;
            int WeekStart = 0;                              ///< the standing when this week began
            std::deque<int> Past;                           ///< the standings at the ends of the last weeks, newest first
            std::deque<std::map<std::string, int>> Log;     ///< what moved it, this week first
        };
        sStanding& at(EFaction faction) { return m_Standing[static_cast<int>(faction)]; }
        const sStanding& at(EFaction faction) const { return m_Standing[static_cast<int>(faction)]; }
        std::string effects(EFaction faction) const;

        std::array<sStanding, COUNT> m_Standing;
        int m_GuardBribe = 0;
        bool m_RaidWarned = false;
        int m_ChurchVisits = 0;     ///< in the shifts of this week; counted and used within the week's processing
        cEvents m_Events;
    };
}

#endif //WM_FACTIONS_H
