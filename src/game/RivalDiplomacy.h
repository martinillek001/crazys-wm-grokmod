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

#ifndef WM_RIVALDIPLOMACY_H
#define WM_RIVALDIPLOMACY_H

#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Factions.h"

namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 3c: diplomacy with the rivals. Each rival has a character and an attitude to the player.
 *
 * The attitude runs from -100 to 100, in the tiers of the factions (an enemy, hostile, neutral, favourable, an ally),
 * and only the player's deeds move it: a war, the extortion and the sabotage that hit the rival (twice as much in its
 * home district, the district of its brothel), gifts and kept truces. It drifts back toward 0 by 5% a week, but only in
 * a week in which the player did not hit the rival, and never at war: leave a rival alone, and it leaves you alone.
 * The attitude sets how often the rival's gangs come for the player, and they come only into the districts where both
 * hold businesses (at war, and for a vengeful rival from hostile on, anywhere).
 *
 * The character changes how the rival grows, when it comes for the player and how it ends a war:
 *  - predatory: extorts twice as often, and comes twice as often for a player with fewer gangs;
 *  - vengeful: takes every blow twice as hard and holds a grudge (no drift for 8 weeks after one); from hostile on it
 *    comes for the player anywhere, and a truce does not soften it;
 *  - cautious: does not fight for its home district, comes for the player only at war or, half as often, when the
 *    player has at most half its gangs, and takes a cheap truce early.
 *
 * A war ends only with a truce: the player pays a ransom, or accepts the truce that a losing rival offers with a third
 * of its businesses. A rival in trouble may become the player's tributary, and a favourable rival his ally against
 * the rival he is at war with. Breaking a truce, a tributary's peace or an alliance costs the attitude and every
 * rival's trust for half a year.
 *
 * The player picks the characters of the four rivals of a new game (or leaves them to chance), and they set the
 * difficulty.
 */
namespace diplomacy {
    enum class ECharacter : int { PREDATORY = 0, VENGEFUL = 1, CAUTIOUS = 2 };
    constexpr int CHARACTERS = 3;
    constexpr ECharacter ALL_CHARACTERS[CHARACTERS] = {ECharacter::PREDATORY, ECharacter::VENGEFUL,
                                                       ECharacter::CAUTIOUS};
    /// "Predatory", "Vengeful", "Cautious"
    const char* name(ECharacter character);
    /// "predatory", ... (in saves)
    const char* key(ECharacter character);
    bool by_key(const std::string& key, ECharacter& character);
    /// What the character means for the player, for the card of the rival.
    const char* description(ECharacter character);
    /// A character picked at random, for the rivals of a new game and the new rivals.
    ECharacter random_character();

    // --- the attitude, in points ---
    constexpr int WAR = -20;            ///< the player declares war on it
    constexpr int TAKEN = -2;           ///< the player's extortion takes its businesses (a mission)
    constexpr int TAKEN_AT_HOME = -4;   ///< ... in its home district
    constexpr int SABOTAGE = -3;        ///< the player's sabotage hits it
    constexpr int SABOTAGE_AT_HOME = -6;///< ... and destroys businesses in its home district
    constexpr int GIFT = 5;             ///< a gift of the player
    /// The study of 25 December: each gift the rival got in the last GIFT_FADE_WEEKS halves what the next one is
    /// worth (5, 2.5, 1.2 points...), so that gifts do not pay for one purchase after another.
    constexpr int GIFT_FADE_WEEKS = 13;
    /// What a gift is worth after `recent` gifts in that time, in tenths of a point.
    constexpr int gift_tenths(int recent) { return recent >= 0 && recent < 16 ? (GIFT * 10) >> recent : 0; }
    /// Tenths of a point as points: "5" for 50, "2.5" for 25.
    std::string tenths_text(int tenths);
    constexpr int GIFT_GOLD = 500;      ///< what a gift costs (at most one a week to each rival)
    constexpr int TRUCE_KEPT = 10;      ///< a truce ran its course
    constexpr int BREACH = -40;         ///< the player broke a truce or a tributary's peace
    /// after a breach, no rival deals with the player for this many weeks
    constexpr int BREACH_WEEKS = 26;
    /// a vengeful rival: every blow counts this many times, and the attitude does not drift for this many weeks
    constexpr int VENGEFUL_FACTOR = 2;
    constexpr int GRUDGE_WEEKS = 8;

    // --- the truce and the tributary ---
    constexpr int TRUCE_WEEKS = 8;
    /// the ransom: this many weeks of the rival's war wages, at least MIN_RANSOM, times ransom_percent
    constexpr int RANSOM_WEEKS = 4;
    constexpr int MIN_RANSOM = 500;
    /// what the character asks for a truce, in percent of the ransom: 150, 100, 50
    int ransom_percent(ECharacter character);
    /// a rival at war offers a truce once it has at most this share (in %) of the gangs it began the war with: 33, 50,
    /// 67
    int losing_percent(ECharacter character);
    /// a losing rival gives this share of its businesses for the truce: a third
    constexpr int CEDED_DIVISOR = 3;
    /// a tributary pays this share of its weekly income, within MIN and MAX
    constexpr int TRIBUTE_PERCENT = 10;
    constexpr int MIN_TRIBUTE = 100;
    constexpr int MAX_TRIBUTE = 300;
    int tribute(int weekly_income);

    // --- the alliance against the enemy ---
    /// a rival joins the player against his enemy from this attitude on (favourable)
    constexpr int ALLIANCE_FROM = factions::FAVOURABLE_FROM;
    /// the war chest that the ally asks: this many weeks of its war wages, at least MIN_RANSOM
    constexpr int WAR_CHEST_WEEKS = 2;
    /// each week the ally sends this share of its gangs (at least one) against the enemy: half
    constexpr int ALLY_GANGS_DIVISOR = 2;
    /// the enemy falls: the ally thinks better of the player
    constexpr int ALLIANCE_WON = 15;

    // --- the new game ---
    /// The rivals of a new game: one character for each of the four (a dive, a townhouse, a salon and a dive), or
    /// none for chance.
    constexpr int STARTING_RIVALS = 4;
    /// How hard a character makes the game, in points: predatory 3, vengeful 2, cautious 1; chance counts 2.
    int difficulty_points(const ECharacter* character);
    enum class EDifficulty : int { EASY, NORMAL, HARD };
    /// The difficulty of four rivals: up to 6 points easy, up to 9 normal, more hard.
    EDifficulty difficulty(int points);
    const char* difficulty_name(EDifficulty difficulty);

    /// How much a rival's gang wants the player, against 2 for another rival: by the tier of the attitude, 6 for an
    /// enemy, 4 hostile, 2 neutral, 1 favourable, 0 for an ally.
    int player_weight(factions::ETier tier);

    // --- stage 5a: the stance of the week ---
    /*!
     * What a rival does this week, by what the player did to it. While he leaves it alone, it grows (expansion: its
     * gangs go about their business as before stage 5a). When he hits it, it takes revenge (unless his gifts made it
     * favourable): REVENGE_GANGS of its gangs go for him each week, where he hit it, until he has left it alone for
     * REVENGE_WEEKS. At war it always takes revenge, with WAR_REVENGE_GANGS. And once his blows have cost it its gangs
     * (it has at most losing_percent of those it had before them), or it is in trouble, it pulls back: its gangs guard
     * the house and steal a little.
     *
     * The character sets the thresholds: a vengeful rival keeps up its revenge for GRUDGE_WEEKS; a cautious one takes
     * revenge only at war, and pulls back early (67 %); a predatory one late (33 %).
     */
    enum class EStance : int { EXPANSION = 0, REVENGE = 1, RETREAT = 2 };
    /// "Expansion", "Revenge", "Retreat"
    const char* stance_name(EStance stance);
    /// "expansion", ... (in saves)
    const char* stance_key(EStance stance);
    bool stance_by_key(const std::string& key, EStance& stance);
    /// a rival takes revenge for a blow of the last this many weeks (a vengeful one for GRUDGE_WEEKS)
    constexpr int REVENGE_WEEKS = 4;
    /// in revenge, this many of its gangs go for the player each week; at war this many
    constexpr int REVENGE_GANGS = 1;
    constexpr int WAR_REVENGE_GANGS = 2;
    /// after this many weeks without a blow and out of war, the rival forgets the gangs it had before the blows
    constexpr int CALM_WEEKS = 8;
    /// What the stance is decided by.
    struct sStanceInput {
        ECharacter Character = ECharacter::VENGEFUL;
        bool AtWar = false;
        bool AtPeace = false;           ///< a truce, a tributary or an ally
        bool InTrouble = false;
        factions::ETier Attitude = factions::ETier::NEUTRAL;
        int WeeksSinceHit = -1;         ///< since the player's last blow; -1 if he never hit it
        int Gangs = 0;
        int GangsBefore = 0;            ///< the gangs it had before the player's blows (or the war); 0 if none
    };
    EStance stance(const sStanceInput& input);
    /// How many weeks a rival of this character remembers a blow (for revenge).
    int revenge_weeks(ECharacter character);

    /// A rival's attitude to the player, in tenths of a point, and what moved it.
    class cAttitude {
    public:
        int points() const;
        int tenths() const { return m_Tenths; }
        factions::ETier tier() const { return factions::tier_of(points()); }
        /// "Hostile -34"
        std::string text() const { return factions::standing_text(points()); }
        /// Moves the attitude by `amount` points (within -100 and 100), noted under `reason`; the real change.
        int change(int amount, const std::string& reason);
        /// The same in tenths of a point; the real change in tenths.
        int change_tenths(int tenths, const std::string& reason);
        /// The player hit the rival: the attitude moves by `amount` (times VENGEFUL_FACTOR for a vengeful rival, who
        /// then holds a grudge), and it does not drift this week. The real change.
        int offend(int amount, const std::string& reason, bool vengeful);
        /// Whether the player hit the rival this week.
        bool offended() const { return m_Offended; }
        /// Weeks of a vengeful rival's grudge left.
        int grudge() const { return m_Grudge; }
        /// The end of the week: unless the player hit the rival this week, at war or under a grudge, the attitude moves
        /// 5% back toward 0 (and the reasons with it).
        void week_end(bool at_war);
        /// What moved the attitude, the biggest first, at most `count` of them: "war" -20, ...
        std::vector<std::pair<std::string, int>> reasons(int count) const;
        /// "war -20, your sabotage -9"
        std::string reasons_text(int count) const;

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement& el);

    private:
        int m_Tenths = 0;
        bool m_Offended = false;
        int m_Grudge = 0;
        std::map<std::string, int> m_Reasons;     ///< in tenths, together about the attitude
    };
}

#endif //WM_RIVALDIPLOMACY_H
