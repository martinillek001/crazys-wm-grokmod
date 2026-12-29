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

#ifndef WM_RESIDENCE_H
#define WM_RESIDENCE_H

#include <string>

class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * Your house becomes a residence (stage 4 of the changes to the player's house, December 2026).
 *
 * The player rebuilds his house once. A residence costs gold every week, but it has room for more girls and for four
 * positions of the household (Household.h), and he can add wings to it. Each wing is bought once and gives him something
 * new to do: grand feasts in the great hall (Feasts.h), letters from the study (Audience.h), masses in the chapel, and
 * evenings in the garden (Family.h).
 */
namespace residence {
    constexpr int PRICE = 25000;                ///< as much as the licence of a noble salon
    constexpr int UPKEEP = 300;                 ///< gold a week
    constexpr int HOUSE_ROOMS = 20;             ///< the most rooms of the house; those of an older game stay
    constexpr int ROOMS = 30;                   ///< and of a residence
    constexpr int HOUSE_POSITIONS = 3;          ///< of the household
    constexpr int POSITIONS = 4;

    /// A bit set.
    enum EWing : unsigned { GREAT_HALL = 1u, STUDY = 2u, CHAPEL = 4u, GARDEN = 8u, TROPHY_HALL = 16u };
    constexpr EWing ALL_WINGS[] = {GREAT_HALL, STUDY, CHAPEL, GARDEN, TROPHY_HALL};
    struct sWing {
        const char* Name;                       ///< "great hall"
        int Price;
        const char* Effect;
    };
    const sWing& data(EWing wing);

    // --- the chapel ---
    constexpr int MASS_COST = 100;              ///< gold a week
    constexpr int MASS_CHURCH = 3;
    // --- the garden ---
    constexpr int GARDEN_TIREDNESS = -20;       ///< an evening there; she may come tired

    class cResidence {
    public:
        bool built() const { return m_Built; }
        bool has(EWing wing) const { return (m_Wings & wing) != 0; }
        /// Whether a priest reads a mass in the chapel every week.
        bool masses() const { return m_Masses; }
        void masses(bool on) { m_Masses = on; }

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);
    private:
        friend bool rebuild(cBuilding& house);
        friend bool build(cBuilding& house, EWing wing);

        bool m_Built = false;
        unsigned m_Wings = 0;
        bool m_Masses = true;
    };

    /// The residence of this building, built or not; nullptr if it is not your house.
    cResidence* of(cBuilding& building);
    const cResidence* of(const cBuilding& building);
    /// Whether this is your house and a residence.
    bool is_residence(const cBuilding& building);
    /// Whether your house has this wing.
    bool has(EWing wing);

    int max_rooms(const cBuilding& house);
    int positions(const cBuilding& house);

    /// Why the house cannot become a residence now; empty if it can.
    std::string why_not_rebuild(const cBuilding& building);
    /// Returns false (and changes nothing) if `why_not_rebuild` is not empty.
    bool rebuild(cBuilding& building);
    std::string why_not_build(const cBuilding& building, EWing wing);
    bool build(cBuilding& building, EWing wing);

    /// "a great hall and a chapel", or empty.
    std::string wings(const cBuilding& house);

    /// The end of the week, before the buildings close their accounts: the upkeep and the mass.
    void week();
}

#endif //WM_RESIDENCE_H
