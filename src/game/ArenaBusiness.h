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

#ifndef WM_ARENABUSINESS_H
#define WM_ARENABUSINESS_H

#include <string>

class cBuilding;
struct sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * \brief The arena as a business: its class with a licence, its equipment, its crowd, the posters and the announcer.
 * \details A new arena is a courtyard. A city arena and a colosseum need equipment and a licence, both bought once. The
 * class says who comes, and what a fight brings:
 *
 *   gold = what the league pays x class x style x posters x fame, and a quarter more for a fight between two rivals
 *
 *  - Class: a fighter of a league above the class of her arena fights elsewhere and brings 15 % less. In a colosseum every
 *    fight brings 15 % more.
 *  - Style: the poor like berserkers and fire mages, the middle class ironclads, netfighters, ice and ward mages, the rich
 *    swordswomen and illusionists. What the crowd likes brings up to 10 % more, what it does not like up to 10 % less. The
 *    announcer wins the crowd over for the styles it does not like by itself.
 *  - Posters: rich guests come instead of the poor and pay more (Establishment.h has the same for the brothel).
 *  - Fame: each woman of yours in the hall of fame (League.h) brings 1 % more, 5 % at the most.
 *
 * An arena of an older save is a city arena, so that nobody loses what it earned.
 */
namespace arena {
    enum class EClass : int { COURTYARD = 0, CITY = 1, COLOSSEUM = 2 };
    constexpr int NUM_CLASSES = 3;

    enum EEquipment : unsigned {
        STANDS = 1u,        ///< the crowd pays in full for one more fight of a night
        INFIRMARY = 2u,     ///< heals one wound in four weeks a week sooner
        FENCE = 4u,         ///< protects the crowd from spells and blades; the city hall wants it for the gold league
        BOXES = 8u,         ///< room for a second noble patron of a fighter
        STABLES = 16u,      ///< horses and chariots of your own for the races (Stable.h)
    };
    constexpr EEquipment ALL_EQUIPMENT[] = {STANDS, INFIRMARY, FENCE, BOXES, STABLES};

    struct sClassData {
        const char* Name;
        int Poor, Middle, Rich;     ///< the crowd in percent
        int Licence;                ///< from the city hall, once
        unsigned Needs;             ///< the equipment it needs before
        int League;                 ///< the best league whose fights take place here (league::ELeague)
        double Pay;                 ///< what any fight here brings
        const char* Description;
    };
    const sClassData& class_data(EClass c);

    struct sEquipmentData {
        const char* Name;
        int Price;
        const char* Effect;
    };
    const sEquipmentData& equipment_data(EEquipment e);

    /// What an arena is and has; a part of sArena.
    struct sBusiness {
        EClass Class = EClass::COURTYARD;
        unsigned Equipment = 0;
        int InfirmaryFree = 0;          ///< the week from which the infirmary takes the next one
        int Admirers = 0;               ///< admirers::EWho: which of the best fighters meet their admirers

        bool has(unsigned e) const { return (Equipment & e) == e; }
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement& el);
    };
    /// Of this building; nullptr if it is no arena.
    sBusiness* of(cBuilding& building);
    const sBusiness* of(const cBuilding& building);
    /// Whether one of the player's arenas has it.
    bool any_has(EEquipment e);

    // ----- buying
    constexpr int ELSEWHERE_PERCENT = 85;               ///< what is left when a fight takes place in another arena
    /// With the standing of the city hall and its thanks for a won tournament. 0 for a colosseum.
    int licence_price(const cBuilding& building);
    std::string why_not_upgrade(const cBuilding& building);     ///< empty if it can rise
    bool upgrade(cBuilding& building);
    std::string why_not_buy(const cBuilding& building, EEquipment e);
    bool buy(cBuilding& building, EEquipment e);

    // ----- the crowd
    struct sCrowd {
        int Poor = 0, Middle = 0, Rich = 0;
        int Posters = 0;                                ///< the points of rich guests who come thanks to the posters
    };
    sCrowd crowd(const cBuilding& building);
    /// Which part of the crowd likes a style. Each likes as many styles with a weapon as with magic.
    enum EGroup { POOR, MIDDLE, RICH };
    EGroup liked_by(int style);
    constexpr double STYLE_LIMIT = 0.10;
    double style_factor(const sCrowd& crowd, int style);        ///< 0.9..1.1
    /// The styles this crowd likes best (or least) of all: "berserkers and fire mages".
    std::string styles_text(const sCrowd& crowd, bool best);
    double class_factor(EClass c, int league);          ///< league::NUM_LEAGUES for a fight against a beast
    /// A point more of rich guests brings so much more gold: the 20 points between a city arena and a colosseum are 15 %.
    constexpr double POSTER_PAY = 0.0075;
    double posters_factor(const sCrowd& crowd);

    // ----- the announcer
    constexpr double ANNOUNCER_BEST = 200;              ///< the performance that does all an announcer can
    /// What she adds to the factor of a style, 0..0.1; the sum is at most 1.1.
    double announcer_points(double performance);
    /// Whether somebody is down for the job in this building.
    bool has_announcer(const cBuilding& building);

    // ----- the rest
    constexpr double RIVALS_PAY = 1.25;                 ///< a fight between two rivals (League.h)
    constexpr double LEGEND_PAY = 0.01;                 ///< for each woman of the player in the hall of fame
    constexpr int LEGENDS = 5;                          ///< so many count at the most
    double fame_factor();
    constexpr int INFIRMARY_WEEKS = 4;                  ///< how often the infirmary heals a wound sooner
    /// She is wounded: the infirmary of her arena takes her if it is free.
    bool infirmary_takes(const sGirl& girl);
    /// The big tournament takes place in the first colosseum of the player: its gold from the gate, and the thanks of the
    /// nobility for a seat of honour.
    constexpr int GATE = 3000;
    constexpr int GATE_NOBILITY = 3;
    const cBuilding* host();                            ///< nullptr without a colosseum

    // ----- the texts of the setup of the building
    std::string class_text(const cBuilding& building);
    std::string equipment_text(const cBuilding& building);
    std::string crowd_text(const cBuilding& building);
}

#endif // WM_ARENABUSINESS_H
