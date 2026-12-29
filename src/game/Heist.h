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

#ifndef WM_HEIST_H
#define WM_HEIST_H

#include <string>
#include <vector>
#include "cGangs.h"

namespace tinyxml2 {
    class XMLElement;
}

/// The planned heists: the player picks a target, the gangs on MISS_HEIST scout it for some weeks (they train or
/// recruit meanwhile) and then strike together. The loot is hot: a fence buys it bit by bit, and a raid of the guard
/// finds half of what is left and fines the player as much again.
/// In the week of the big tournament the guard of the town watches the arena, so the target has a gang of guards less. The
/// player can order the gangs to wait for it (TournamentWeek.h).
namespace heist {
    struct sTarget {
        const char* Key;        ///< in the save
        const char* Name;       ///< "a merchant's house"
        int Weeks;              ///< of scouting
        int Guards;             ///< gangs of guards, fought one after the other
        int GuardSkill;         ///< added to the best skill of the guards, see cGangManager::GetTempGang
        int MinLoot;
        int MaxLoot;
        int Suspicion;          ///< a strike that fails raises half of it
    };
    constexpr int NUM_TARGETS = 4;
    const sTarget& target(int index);
    /// The gangs of guards there, in an ordinary week or in the one of the tournament. One always stays.
    int guards(int target, bool tournament);

    /// When the gangs strike: when the player says so, as soon as they know the target, or in the week of the tournament.
    enum class EWhen { HOLD, READY, TOURNAMENT };

    /// what the fence pays for the loot in a week, at most
    constexpr int FENCE_WEEKLY = 4000;
    /// a raid finds this part of the loot that is still in the cellar, in percent
    constexpr int RAID_FINDS = 50;
    constexpr int RAID_SUSPICION = 5;
    constexpr int RAID_GUARD = -5;
    /// the gangs lie low for this many weeks after a strike
    constexpr int REST_WEEKS = 1;
    /// The fence does not know a newcomer: in the first weeks of a game he pays only this share for the loot.
    constexpr int NEWCOMER_WEEKS = 10;
    constexpr int NEWCOMER_PERCENT = 50;
    /// The share in percent that the loot of a strike this week is worth.
    int loot_percent(int weeks_played);
    /// a gang with fewer men stays out of the fight
    constexpr int MIN_MEN = 4;

    /// The strength of the gangs against so many others, which come from cGangManager::GetTempGang with this skill. They
    /// fight one after the other with fresh men, so about 1.3 is an even fight.
    double odds_against(const std::vector<sGang*>& crew, int skill, int gangs);
    /// The same against the guards of the target.
    double odds(const std::vector<sGang*>& crew, int target, bool tournament = false);
    /// The odds in words, for the player.
    std::string odds_text(double odds);
    std::string odds_text(const std::vector<sGang*>& crew, int target, bool tournament = false);

    /// What the player reads before he picks the target: the scouting, the guards, the loot and the suspicion.
    std::string target_text(int target);
    /// The same in a line for the list of the targets, without what the fence pays a newcomer: "A trade caravan: 2 weeks, ..."
    std::string target_line(int target, bool tournament);
    /// "The fence does not know you yet: until week 10 he pays half", or nothing.
    std::string newcomer_text();

    /// The plan of the player.
    class cPlan {
    public:
        int target() const { return m_Target; }
        /// Picks the target; a new one must be scouted from the start.
        void target(int index);
        int scouted() const { return m_Scouted; }
        bool ready() const { return m_Scouted >= heist::target(m_Target).Weeks; }
        /// Somebody in the town prison knows the place (Prison.h): a week less of scouting, once for each heist. Why it
        /// would not help now; empty if it would.
        std::string why_no_tip() const;
        bool tip();
        /// Whether the gangs strike as soon as the target is scouted, wait for the tournament or until the player says so.
        EWhen when() const { return m_When; }
        void when(EWhen when) { m_When = when; }
        bool strike_when_ready() const { return m_When == EWhen::READY; }
        void strike_when_ready(bool strike) { m_When = strike ? EWhen::READY : EWhen::HOLD; }
        /// The weeks until the strike in the tournament, 0 for this one: the next tournament for which they can be ready.
        int weeks_to_tournament() const;
        /// The loot that is not sold yet.
        int loot() const { return m_Loot; }
        void add_loot(int gold) { m_Loot += gold; }
        /// The weeks the gangs still lie low. During the week of a strike it is above 0.
        int resting() const { return m_Rest; }
        /// Whether the gangs strike in the week that ends now if at least one of them is there.
        bool strikes_this_week() const;

        /// The week of the gangs on the heist (it may be empty), after they have trained or recruited. The fence buys.
        void week(const std::vector<sGang*>& crew);
        /// The guard raids the player: it finds a part of the loot and fines him as much again. Returns what it took.
        int raided();
        /// The plan in a sentence or two, for the gangs screen.
        std::string status() const;

        void save(tinyxml2::XMLElement& parent) const;
        void load(const tinyxml2::XMLElement& parent);

    private:
        void strike(const std::vector<sGang*>& crew);

        int m_Target = 0;
        int m_Scouted = 0;
        int m_Rest = 0;
        int m_Loot = 0;
        EWhen m_When = EWhen::HOLD;
        bool m_Tipped = false;
    };
}

#endif //WM_HEIST_H
