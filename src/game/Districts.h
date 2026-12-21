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

#ifndef WM_DISTRICTS_H
#define WM_DISTRICTS_H

#include <array>
#include <string>
#include <vector>

class cRival;
namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 3c: the districts of the town. The 250 businesses that the gangs extort belong to four districts, which differ
 * in what a business pays, in how much the guard notices the rackets and in who minds them:
 *
 *  - Rose Street, the brothel street: the rivals' ground, which they want most of all (and once it has no free business
 *    left, they take its businesses from each other and from the player). Whoever holds more than half of it gets its
 *    guests.
 *  - the Market: plain businesses, nobody minds.
 *  - Upper Town: twice the gold and twice the suspicion, and the nobility minds.
 *  - Lower Town: half the gold and half the suspicion. Whoever holds more than half of it gets its poor for the gangs.
 *
 * The player's gangs extort in one district at a time, which the player picks on the town map.
 */
namespace districts {
    enum class EDistrict : int { ROSE_STREET = 0, MARKET = 1, UPPER_TOWN = 2, LOWER_TOWN = 3 };
    constexpr int COUNT = 4;
    constexpr EDistrict ALL[COUNT] = {EDistrict::ROSE_STREET, EDistrict::MARKET, EDistrict::UPPER_TOWN,
                                      EDistrict::LOWER_TOWN};

    struct sDistrict {
        const char* Key;            ///< in saves and on the map, e.g. "rose"
        const char* Name;           ///< e.g. "Rose Street", "Market"
        const char* In;             ///< for the messages, e.g. "in Rose Street", "in the Market"
        int Businesses;             ///< how many businesses it has; the four add up to TOWN_NUMBUSINESSES
        int Income;                 ///< what a business pays its master a week
        int SuspicionPercent;       ///< how much the guard notices its rackets, against 100 for the plain districts
        int RivalWeight;            ///< how much the rivals want one of its businesses
        const char* Label;          ///< the district's label on the town map
    };
    const sDistrict& data(EDistrict district);
    const char* name(EDistrict district);
    /// "in Rose Street", "in the Market", ...
    const char* in(EDistrict district);
    const char* key(EDistrict district);
    bool by_key(const std::string& key, EDistrict& district);
    /// The district of a lot of the town map; false for the lots outside the walls (the farm, the player's house).
    bool of_lot(const std::string& lot, EDistrict& district);
    /// The district whose label on the town map this is ("district_rose", ...).
    bool of_label(const std::string& lot, EDistrict& district);

    /// The district the player's gangs extort in, in a new game and in a save from before the districts.
    constexpr EDistrict DEFAULT_TARGET = EDistrict::MARKET;
    /// Upper Town: the nobility loses a point a week for each this many of the player's businesses there.
    constexpr int NOBILITY_BUSINESSES_PER_POINT = 25;
    /// Rose Street: the guests of the player's brothels, more with the majority, fewer when a rival holds it.
    constexpr int ROSE_STREET_GUESTS_PERCENT = 10;
    /// Lower Town: with the majority, a recruiting gang finds this many more men to ask.
    constexpr int LOWER_TOWN_RECRUITS = 2;
    /// A week of extortion: the suspicion of the mission, more in Upper Town.
    constexpr int EXTORTION_SUSPICION = 1;
    constexpr int UPPER_TOWN_EXTORTION_SUSPICION = 2;

    /// Businesses by district.
    using Counts = std::array<int, COUNT>;
    inline int& at(Counts& counts, EDistrict district) { return counts[static_cast<int>(district)]; }
    inline int at(const Counts& counts, EDistrict district) { return counts[static_cast<int>(district)]; }
    int total(const Counts& counts);
    /// A total split over the districts by their sizes (largest remainders), for the saves from before the districts.
    Counts split(int total);
    /// A total split over the districts by the rivals' weights, at most what is free in each (`free`); for the
    /// businesses of a new rival. Fewer if not enough are free.
    Counts split_for_rival(int total, const Counts& free);

    /// The businesses that a district needs for the majority: more than half.
    int majority(EDistrict district);
    /// What the businesses pay their master a week.
    int income(const Counts& counts);
    /// What taking a free business brings at once: two weeks of it.
    int taking_income(EDistrict district);
    /// The businesses as the guard counts them for the suspicion of the rackets: Upper Town twice, Lower Town half.
    int suspicion_weight(const Counts& counts);
    /// The suspicion of a week of extortion in the district.
    int extortion_suspicion(EDistrict district);
    /// What the player's rackets in Upper Town cost with the nobility in a week, in tenths of a point (0 or less).
    int nobility_tenths(const Counts& counts);

    /// A district picked by the counts (where a loss hits); false if all are 0.
    bool pick_by_counts(const Counts& counts, EDistrict& district);
    /// Takes up to `n` businesses from `counts`, each from a district picked by the counts. Returns how many.
    int take(Counts& counts, int n);
    /// Moves businesses out of the districts that hold more than they have into districts with room, the first
    /// pools first (an older save, split district by district, may round one over). The totals stay.
    void settle(const std::vector<Counts*>& pools);

    // --- the town as it stands (these need the game) ---

    /// The businesses of the district that nobody holds.
    int free_businesses(EDistrict district);
    Counts free_businesses();
    /// Whether the player holds the majority of the district.
    bool player_majority(EDistrict district);
    /// The rival that holds the majority of the district, if any.
    cRival* rival_majority(EDistrict district);
    /// How Rose Street changes the guests of the player's brothels, in percent: +10 with the majority, -10 while a
    /// rival holds it, else 0.
    int rose_street_percent();
    /// Where a rival's gang extorts: a district picked by its weight times its free businesses. False if none is free.
    bool pick_for_rival(EDistrict& district);
    /// Who holds what in the district, for the town map: "Yours 24 of 80", "Rook 21 of 40", "Free 80 of 80".
    std::string control_text(EDistrict district);

    /// Saves the counts as attributes "<prefix><key>" (e.g. "Businesses-rose").
    void save_counts(tinyxml2::XMLElement& el, const char* prefix, const Counts& counts);
    /// Loads them; false (and all 0) if the element has none of them.
    bool load_counts(const tinyxml2::XMLElement& el, const char* prefix, Counts& counts);
}

#endif //WM_DISTRICTS_H
