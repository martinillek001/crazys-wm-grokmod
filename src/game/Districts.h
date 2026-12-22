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
 * Stage 3c: the districts of the town. The 250 businesses that the gangs extort belong to the districts, which differ
 * in what a business pays, in how much the guard notices the rackets and in who minds them. Stage 6b: five districts,
 * each with the brothel of one rival (or the player's) in it:
 *
 *  - Rose Street, the brothel street, where the player starts alone.
 *  - the Market: plain businesses, nobody minds. The Townhouse of a rival.
 *  - Upper Town: twice the gold and twice the suspicion, and the nobility minds. The Noble Salon of a rival; the rich
 *    come to its brothels more.
 *  - Lower Town: half the gold and half the suspicion. Whoever holds more than half of it gets its poor for the gangs.
 *    A dive; the poor come to its brothels more.
 *  - the Harbour, cut out of the Market and Lower Town: plain businesses. The other dive, by the slave market.
 *
 * Whoever holds more than half of a district gets the guests of the brothels in it. A rival wants its home district,
 * the one its brothel stands in, most of all (and once it has no free business left, takes its businesses from whoever
 * holds them). The rules go by the district of each brothel, not by Rose Street, so that the new town map can put the
 * player and the rivals in different districts.
 *
 * The player's gangs extort in one district at a time, which the player picks on the town map.
 */
namespace districts {
    /// stage 6b: the Harbour comes last, so that the districts of older saves keep their numbers
    enum class EDistrict : int { ROSE_STREET = 0, MARKET = 1, UPPER_TOWN = 2, LOWER_TOWN = 3, HARBOUR = 4 };
    constexpr int COUNT = 5;
    constexpr EDistrict ALL[COUNT] = {EDistrict::ROSE_STREET, EDistrict::MARKET, EDistrict::UPPER_TOWN,
                                      EDistrict::LOWER_TOWN, EDistrict::HARBOUR};

    struct sDistrict {
        const char* Key;            ///< in saves and on the map, e.g. "rose"
        const char* Name;           ///< e.g. "Rose Street", "Market"
        const char* In;             ///< for the messages, e.g. "in Rose Street", "in the Market"
        int Businesses;             ///< how many businesses it has; they add up to TOWN_NUMBUSINESSES
        int Income;                 ///< what a business pays its master a week
        int SuspicionPercent;       ///< how much the guard notices its rackets, against 100 for the plain districts
        int RivalWeight;            ///< how much a rival wants one of its businesses, HOME_WEIGHT times as much at home
        const char* Label;          ///< the district's label on the town map
        int GuestShift;             ///< stage 6b: points of rich guests (poor if negative) its brothels get
        int Guests;                 ///< the most guests that the player's brothels in it get in a shift
    };
    const sDistrict& data(EDistrict district);
    const char* name(EDistrict district);
    /// "in Rose Street", "in the Market", ...
    const char* in(EDistrict district);
    const char* key(EDistrict district);
    bool by_key(const std::string& key, EDistrict& district);
    /// The district of a lot of the town map; false for the lots outside the walls (the farm).
    bool of_lot(const std::string& lot, EDistrict& district);
    /// The most guests that the player's brothels in the district get in a shift, by day or at night (Martin, 22
    /// December): however many girls he has, a district has only so many men who come. To grow further, he needs a
    /// brothel in another district. The guests his casino sends over come on top.
    int guests_limit(EDistrict district);
    /// The same for his girls on the streets of the district, who find customers of their own.
    int street_guests_limit(EDistrict district);
    /// The district whose label on the town map this is ("district_rose", ...).
    bool of_label(const std::string& lot, EDistrict& district);
    /// The district of a brothel on this lot, its owner's home district: Rose Street for a lot outside the districts
    /// (no brothel stands there on the map).
    EDistrict home_of(const std::string& lot);
    /// How much a rival at home in `home` wants a business of the district.
    int rival_weight(EDistrict district, EDistrict home);

    /// The district the player's gangs extort in, in a new game and in a save from before the districts.
    constexpr EDistrict DEFAULT_TARGET = EDistrict::MARKET;
    /// Upper Town: the nobility loses a point a week for each this many of the player's businesses there.
    constexpr int NOBILITY_BUSINESSES_PER_POINT = 25;
    /// The majority of a district: the guests of the brothels in it, more for the holder's, fewer for everyone else's.
    constexpr int MAJORITY_GUESTS_PERCENT = 10;
    /// A rival wants the businesses of its home district this many times as much as their weight.
    constexpr int HOME_WEIGHT = 3;
    /// Stage 6c: and those of a district where its enemies live (cRivalManager::enemy_districts) this many times: less
    /// than its home, more than the rest (Martin, 22 December: its home first, then where it has enemies).
    constexpr int ENEMY_WEIGHT = 2;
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
    /// How many businesses each district has.
    Counts sizes();
    /// A total split over the districts by their sizes (largest remainders), for the saves from before the districts.
    Counts split(int total);
    /// The same with other sizes: the save converter splits as the town was at the step it converts to.
    Counts split(int total, const Counts& sizes);
    /// A total split over the districts by the weights of a rival at home in `home`, at most what is free in each
    /// (`free`); for the businesses of a new rival. Fewer if not enough are free.
    Counts split_for_rival(int total, const Counts& free, EDistrict home);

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
    void settle(const std::vector<Counts*>& pools, const Counts& sizes);

    // --- the town as it stands (these need the game) ---

    /// The businesses of the district that nobody holds.
    int free_businesses(EDistrict district);
    Counts free_businesses();
    /// Whether the player holds the majority of the district.
    bool player_majority(EDistrict district);
    /// The rival that holds the majority of the district, if any.
    cRival* rival_majority(EDistrict district);
    /// How the majority of a district changes the guests of a brothel in it, in percent: +10 if its owner holds it,
    /// -10 if someone else does, else 0. The owner is a rival, or nullptr for the player.
    int guests_percent(EDistrict district, const cRival* owner);
    /// Where the gang of a rival at home in `home` extorts: a district picked by its weight times its free businesses.
    /// False if none is free.
    bool pick_for_rival(EDistrict home, EDistrict& district);
    /// Stage 6c: the same, and each district marked in `enemies` (not 0) other than its home weighs ENEMY_WEIGHT times.
    bool pick_for_rival(EDistrict home, const Counts& enemies, EDistrict& district);
    /// Who holds what in the district, for the town map: "Yours 24 of 80", "Rook 21 of 40", "Free 80 of 80".
    std::string control_text(EDistrict district);

    /// Saves the counts as attributes "<prefix><key>" (e.g. "Businesses-rose").
    void save_counts(tinyxml2::XMLElement& el, const char* prefix, const Counts& counts);
    /// Loads them; false (and all 0) if the element has none of them.
    bool load_counts(const tinyxml2::XMLElement& el, const char* prefix, Counts& counts);
}

#endif //WM_DISTRICTS_H
