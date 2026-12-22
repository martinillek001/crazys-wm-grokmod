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

#ifndef WM_FEAR_H
#define WM_FEAR_H

#include <array>
#include <string>
#include "Districts.h"

class cBuilding;
class cRival;
namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 5d: the fear of the player in each district (decision R7 A of the plan; the old CustomerFear, which nothing
 * read). It is a fourth gauge beside the suspicion, the factions and the rivals' attitudes, and another way than
 * paying guards (60 gold a gang and week): to be feared, and pay for it with the guests, the church and the nobility.
 *
 * From 0 to 100 in each district, kept in tenths of a point; each week it fades by 5% toward 0, as the standings of
 * the factions do. The deeds of the player raise it where they happen:
 *   - a week of extortion in the district +1, a successful sabotage of a rival +2 in its home district, a girl taken
 *     from a rival's house +3 there, a brothel stormed +15 in its district, a beaten rival executed +10 everywhere;
 *   - violence in the player's buildings (a girl's customer beaten up, the dungeon) where the building stands, and the
 *     thefts of his gangs where he holds the most businesses (his seat). Community service lowers it there.
 *
 * From FEARED (50) on, in that district:
 *   - a rival's men keep away from the player: a cautious rival never attacks him there, the others only in half of
 *     the cases, and a vengeful rival in revenge does not care;
 *   - extortion takes one business more;
 *   - fear / 5 percent of the middle-class guests stay away from his brothels there, and the church and the nobility
 *     think half a point a week less of him.
 */
namespace fear {
    constexpr int MAX_FEAR = 100;
    /// the deeds
    constexpr int EXTORTION = 1;
    constexpr int SABOTAGE = 2;
    constexpr int CAPTURE = 3;
    constexpr int STORM = 15;
    constexpr int EXECUTION = 10;
    /// the effects start here
    constexpr int FEARED = 50;
    /// a rival that is not cautious keeps away in this many percent of the cases
    constexpr int DETER_PERCENT = 50;
    /// fear / GUESTS_DIVISOR percent of the middle-class guests stay away
    constexpr int GUESTS_DIVISOR = 5;
    /// what a feared district costs with the church and the nobility a week, in tenths of a point
    constexpr int FACTION_TENTHS = -5;
    /// extortion in a feared district takes this many businesses more
    constexpr int EXTORTION_BONUS = 1;

    class cFear {
    public:
        /// The fear in the district, in points (0 to 100).
        int value(districts::EDistrict district) const;
        int tenths(districts::EDistrict district) const { return m_Tenths[static_cast<int>(district)]; }
        /// Raises (or lowers) the fear in the district, within 0 and 100.
        void add(districts::EDistrict district, int points);
        void add_tenths(districts::EDistrict district, int tenths);
        void reset() { m_Tenths.fill(0); }
        /// The end of a week: the fear fades by 5% toward 0, at least a tenth of a point.
        void week_end();

        void save(tinyxml2::XMLElement& el) const;
        /// Without an element (an older save) there is no fear yet.
        void load(const tinyxml2::XMLElement* el);

    private:
        std::array<int, districts::COUNT> m_Tenths{};
    };

    // --- these need the game ---
    /// The district where the player holds the most businesses (Rose Street if none).
    districts::EDistrict seat();
    /// The district of a building of the player, by its lot; his seat for a building outside the districts.
    districts::EDistrict of_building(const cBuilding& building);
    /// The player's deeds: fear in a district, where a building stands, in his seat, everywhere.
    void in(districts::EDistrict district, int points);
    void at_building(const cBuilding& building, int points);
    void in_seat(int points);
    void everywhere(int points);
    /// Whether the rival's men keep away from the player in the district this time (see above).
    bool deters(const cRival& rival, districts::EDistrict district, bool revenge);
    /// Whether a rival's men would keep away for sure (for the tests and the measurements: no roll).
    bool feared(districts::EDistrict district);
    /// The percent of the middle-class guests that stay away from his brothels in the district.
    int guests_percent(districts::EDistrict district);
    /// The extra businesses of a week of extortion in the district.
    int extortion_bonus(districts::EDistrict district);
    /// What the feared districts cost the player with the church and the nobility this week, in tenths (0 or less).
    int faction_tenths();
    /// "Feared 62", "Fear 12", for the district card.
    std::string text(districts::EDistrict district);
}

#endif //WM_FEAR_H
