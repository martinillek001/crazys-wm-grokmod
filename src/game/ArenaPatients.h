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

#ifndef WM_ARENAPATIENTS_H
#define WM_ARENAPATIENTS_H

#include <string>
#include <vector>

class cBuilding;
struct sClinic;
struct sGirl;
namespace league {
    struct sFighter;
}
namespace tinyxml2 {
    class XMLElement;
}

/*!
 * \brief Stage 7 of the arena: the wounded fighters in the clinic.
 * \details A clinic with a doctor and a nurse closes a wound in one week, not in two.
 *  - The player's own fighters are always first, and it costs him nothing.
 *  - The wounded of the others come, too: for gold, more of it for a woman of a better league. Each needs as much care as
 *    three visits to girls of the player, and she is back in the ring a week sooner. But she remembers it: she comes to
 *    the player more easily for half a year (Transfers.h), and she has told the nurses what she wants. A rival whose
 *    fighter was nursed likes the player a little more.
 *  - Who can not stand something about the player does not come, and neither do the women of his enemies.
 *  - The player says who gets a bed: nobody, the women of the gold and the silver league, or everybody.
 */
namespace patients {
    enum EBeds { NOBODY, BEST, EVERYBODY, NUM_BEDS };
    constexpr int FEE[] = {200, 100, 60, 40};           ///< by the league
    constexpr int FEE_STAR = 300;
    constexpr int CARE = 6;                             ///< of the nurses, for one patient: sClinic::CARE_PER_VISIT is 2
    constexpr int WEEKS = 1;                            ///< a wound in the clinic
    constexpr int CHANCE_NURSED = 10;                   ///< more, that she comes to the player
    constexpr int NURSED_WEEKS = 26;
    constexpr int RIVAL_THANKS = 1;                     ///< points of attitude

    /// Who lies there; a part of sClinic.
    struct sWard {
        int Beds = BEST;
        int Own = 0;                                    ///< the player's fighters of the running week
        // the last week
        int LastOwn = 0, Fees = 0, TurnedAway = 0;
        std::vector<std::string> Strangers;             ///< "Diana (gold league)"

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement& el);
    };
    /// Of this building; nullptr if it is no clinic.
    sWard* of(cBuilding& building);
    const sWard* of(const cBuilding& building);

    /// Whether wounds can be treated here: with a doctor and a nurse.
    bool works(const cBuilding& clinic);
    int fee(const league::sFighter& fighter);

    /// The player's fighter is wounded: true if one of his clinics takes her.
    bool takes(const sGirl& girl);
    /// The end of the week: the care for the player's fighters, and then the strangers. Returns what is left of the care.
    int week(sClinic& clinic, int care);

    // ----- the texts of the setup of the building
    const char* beds_text(int beds);                    ///< "yours, the gold and the silver league"
    std::string ward_text(const cBuilding& clinic);
    /// "Last week it healed one of your fighters and 2 of others, for 450 gold."; empty if there was none.
    std::string last_week(const cBuilding& clinic);
}

#endif // WM_ARENAPATIENTS_H
