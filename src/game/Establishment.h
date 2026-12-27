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

#ifndef WM_ESTABLISHMENT_H
#define WM_ESTABLISHMENT_H

#include <string>

class cBuilding;
class sGirl;

/*!
 * Stage R2: the class and the equipment of a brothel and the standard of the rooms of every building.
 *
 * The class decides who comes: a dive gets labourers and dockers, a salon the nobility. The customers ask the price first
 * and those who cannot pay for a girl leave, so an expensive girl earns her price only where the customers have the
 * money. A class is bought once (a licence from the town hall) and costs nothing to keep; a sentence of the court
 * takes it down a step. The rooms of a building set the best accommodation its girls can have; a customer pays more
 * for a girl with a better room.
 */
namespace establishment {
    // --- the class of a brothel ----------------------------------------------------------------------------------
    enum class EClass : int { DIVE = 0, TOWNHOUSE = 1, SALON = 2 };
    constexpr int NUM_CLASSES = 3;

    /// The equipment of a brothel, bought once; a bit set.
    enum EEquipment : unsigned {
        BATHS = 1u,         ///< the girls heal faster and catch fewer diseases
        PARLOURS = 2u,      ///< the rich pay up to +50% (not +25%) for a refined girl
    };
    constexpr unsigned ALL_EQUIPMENT = BATHS | PARLOURS;

    struct sClassData {
        const char* Name;
        /// the clientele in percent (poor, middle class, rich); the town's week moves it a little (see `clientele`)
        int Poor, Middle, Rich;
        /// the one-time price of the licence from the town hall
        int Licence;
        /// how much the filth drives the customers away, against the rule of the other buildings (filth / 10)
        double FilthFactor;
        /// the customers pay a quarter less for each grade a girl is below this one (0: they take anybody)
        int MinGrade;
        /// the equipment the brothel needs before it can rise to this class
        unsigned Needs;
        /// the guests pay this much for the same girl: they pay for the house too
        double PriceFactor;
        /// the most rooms a brothel of this class can build (Martin, 22 December)
        int MaxRooms;
        const char* Description;
    };
    const sClassData& class_data(EClass c);
    EClass next_class(EClass c);
    EClass previous_class(EClass c);

    struct sEquipmentData {
        const char* Name;
        int Price;
        const char* Effect;
    };
    const sEquipmentData& equipment_data(EEquipment e);

    // --- the rooms ---------------------------------------------------------------------------------------------
    /// The standard of the rooms of a building: the best accommodation a girl can have there.
    enum class ERooms : int { PLAIN = 0, COSY = 1, LUXURY = 2 };
    constexpr int NUM_ROOM_STANDARDS = 3;

    struct sRoomsData {
        const char* Name;
        /// the best accommodation level (0 to 9) of the girls in these rooms
        int MaxAccommodation;
        /// the refit from the standard below, per room of the building
        int RefitPerRoom;
    };
    const sRoomsData& rooms_data(ERooms r);
    /// The cheapest standard that allows this accommodation level.
    ERooms rooms_for(int accommodation);

    /// The price of refitting all rooms of the building one standard up; 0 if it is at the top.
    int refit_cost(const cBuilding& building);
    /// What a new room costs on top of the plain room (`cTariff::add_room_cost`): it is built to the standard.
    int room_extra_cost(const cBuilding& building);

    /// The most rooms the building can have: for a brothel by its class, for your house by what you have made of it
    /// (Residence.h), for any other building as many as a salon. Rooms
    /// already built stay (an older save, a brothel taken over, a class lost), but no more can be built above it.
    int max_rooms(const cBuilding& building);
    constexpr int OTHER_MAX_ROOMS = 60;
    /// How many rooms the player builds at once.
    constexpr int ROOMS_STEP = 5;
    /// How many rooms he can build now: `ROOMS_STEP`, less just below the limit, 0 at it or above.
    int rooms_to_build(const cBuilding& building);
    /// What these rooms cost, built to the standard of the others.
    int new_rooms_cost(const cBuilding& building);
    /// Why no rooms can be built now; empty if they can.
    std::string why_not_build_rooms(const cBuilding& building);
    /// Builds `rooms_to_build` rooms. Returns false (and changes nothing) if `why_not_build_rooms` is not empty.
    bool build_rooms(cBuilding& building);

    // --- the price of a girl ----------------------------------------------------------------------------------
    /// The grade of a performance: 0 below E, 1 E, 2 D, 3 C, 4 B, 5 A, 6 S, 7 I (the curve of the job analysis).
    int grade_of(double performance);
    /// The letter of a grade, for the messages.
    const char* grade_letter(int grade);
    /// What the customers of this class pay for a girl of this performance: 1, or a quarter less for each grade
    /// below the class's `MinGrade`, at least a quarter.
    double grade_factor(EClass c, double performance);
    /// What the guests of this class pay for a girl of this performance, against a dive: the class's `PriceFactor` for
    /// a girl of its grade or better, `grade_factor` for one below it (they do not pay for the house then).
    double price_factor(EClass c, double performance);
    /// The customer in a better room pays more: +0% (accommodation 0 to 3), +10% (4, 5), +20% (6, 7), +30% (8, 9).
    double room_price_factor(int accommodation);
    /// The share of the refinement bonus of a rich customer (see `cGirls::refinement_price_bonus`).
    double refinement_share(const cBuilding& building);

    /// The clientele of a brothel in percent. The town's week moves the class's mix: `town_rich` (10 to 40, the
    /// rich share of the town this week) moves up to `TOWN_SHIFT` points between the rich and the poorest class
    /// the brothel has. Stage 3b: the nobility's standing moves up to `NOBILITY_SHIFT` points more the same way
    /// (`nobility_shift`): nobles come as guests to a house the nobility favours, and avoid one it scorns.
    /// Stage 6b: the district of the brothel moves `district` points more (`districts::sDistrict::GuestShift`): the
    /// rich of Upper Town come instead of the poor, then of the middle class; the poor of Lower Town instead of the
    /// rich, then of the middle class. A house the poor do not come to (a salon) gets the middle class instead.
    void clientele(EClass c, int town_rich, int& poor, int& middle, int& rich, int nobility = 0, int district = 0);
    /// Martin's order of 26 December: more guests are of no use to a brothel, because each whore already brings as many
    /// as she can take. Its advertising makes them richer instead: points of rich guests who come instead of the poor,
    /// then of the middle class. The first gold does the most: 100 gold a week 5 points, 300 gold 10, 2 000 gold 17.
    constexpr int ADVERTISING_SHIFT = 20;       ///< what no budget reaches
    constexpr int ADVERTISING_HALF = 300;       ///< the budget that does half of it
    int advertising_shift(double budget);
    /// The points for the guests of this brothel now: its budget times the work of the girls who advertise.
    int advertising_shift(const cBuilding& building);
    /// The budget times the work of the girls who advertise, in gold.
    double advertising_reach(const cBuilding& building);
    /// Moves `points` of the mix to the rich.
    void more_rich(int points, int& poor, int& middle, int& rich);
    /// Whether guests come here at all, so that advertising makes sense.
    bool can_advertise(const cBuilding& building);
    /// What the advertising of the last week brought, for the setup of the building and the weekly report.
    long advertising_gold(const cBuilding& building);
    std::string advertising_result(const cBuilding& building);

    constexpr int TOWN_SHIFT = 10;
    constexpr int NOBILITY_SHIFT = 10;
    /// Stage 6b (Martin's decision 2 of the new map): as strong as the town's week, so that the district colours the
    /// guests without overruling the class, which the player pays for with licences and equipment.
    constexpr int DISTRICT_SHIFT = 10;
    /// The points of rich customers the nobility's standing adds (or takes): a tenth of it, -10 to +10.
    int nobility_shift(int nobility);

    // --- the baths ---------------------------------------------------------------------------------------------
    /// health and tiredness the baths add to the weekly recovery (2 and 2 without them)
    constexpr int BATH_HEALTH = 8;
    constexpr int BATH_TIREDNESS = 8;
    /// the chance to catch a disease from a customer, in percent of the chance without baths
    constexpr int BATH_DISEASE_PERCENT = 50;

    // --- buying ------------------------------------------------------------------------------------------------
    /// What the licence of the next class costs now: its price, times `factions::licence_percent` of the city hall's
    /// standing (stage 3b: 75% from an ally, 125% from an enemy). 0 for a salon.
    int licence_price(const cBuilding& building);
    /// Why the brothel cannot rise a class now; empty if it can. Stage 3b: a hostile city hall does not license a
    /// noble salon.
    std::string why_not_upgrade(const cBuilding& building);
    /// Buys the licence of the next class. Returns false (and changes nothing) if `why_not_upgrade` is not empty.
    bool upgrade(cBuilding& building);
    /// Takes the brothel a class down. The licence is lost: to rise again, the player buys it anew.
    bool downgrade(cBuilding& building);
    std::string why_not_buy(const cBuilding& building, EEquipment e);
    bool buy_equipment(cBuilding& building, EEquipment e);
    std::string why_not_refit(const cBuilding& building);
    /// Refits all rooms of the building one standard up.
    bool refit_rooms(cBuilding& building);

    /// The court's sentence (stage 2c): the nobility does not come to a house the court convicted. The brothel of the
    /// highest class falls a step; the equipment stays. Returns a sentence for the court's message, or "".
    std::string court_sentence();

    /// The accommodation the girl can have in her building: her level, at most the building's standard.
    int allowed_accommodation(const sGirl& girl, int wanted);
    /// Brings her accommodation down to the standard of her building; returns true if it changed.
    bool fit_accommodation(sGirl& girl);
}

#endif //WM_ESTABLISHMENT_H
