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

#ifndef WM_ARENAKIT_H
#define WM_ARENAKIT_H

#include <string>
#include <vector>
#include "Constants.h"
#include "Gladiators.h"

class cBuilding;
struct sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * \brief The kit of the fighters of the arena: what the workshop makes for one of them, or the town sells.
 * \details A fighter has four places: a weapon (for a mage a focus), armor (a robe), one accessory and a draught for the
 * evening. The kit belongs to the arena and is no item of the inventory. So a warrior and a mage pay the same for the
 * same strength, and the list of items does not grow. Who owns a better weapon or armor uses that.
 *
 *  - Weapons and armor are of three grades. A masterpiece needs a rare raw material and a woman who has fought for long.
 *  - The accessory of her style takes away what is bad for it. The others give a bit of strength, a second chance, fewer
 *    wounds, or make the beaten join more often. An accessory lasts half a year, and she wears only one.
 *  - A draught makes her stronger for an evening. The salve shortens a wound.
 *
 * The craftswomen of the workshop and the brewers of the farm work on the orders before anything they sell. What nobody
 * makes can be bought in the town for the full price, except for masterpieces, which only the workshop makes. Nothing is ordered or bought until the
 * player asks for it, once for one fighter or for good for all of them.
 */
namespace kit {
    enum ESlot { WEAPON, ARMOR, ACCESSORY, NUM_SLOTS };
    static_assert(NUM_SLOTS == sArenaKit::SLOTS);
    /// Simple are only cheap things of her own and the armor that the arena lends her (Outfits.h).
    enum EGrade { NO_GRADE, SIMPLE, DECENT, EXCELLENT, MASTERLY, NUM_GRADES };
    enum EAccessory { NO_ACCESSORY, GUARD, GRIP, TALISMAN, PADDING, CLOAK, NUM_ACCESSORIES };
    enum EPreparation { DRAUGHT, SALVE, NUM_PREPARATIONS };
    enum EDrinks { NEVER, TOURNAMENT, ALWAYS, NUM_DRINKS };

    /// The strength that a weapon or armor of this grade adds.
    constexpr int POINTS[NUM_GRADES] = {0, 2, 4, 6, 9};

    constexpr int ACCESSORY_FROM = 20;          ///< the experience for an accessory, a draught and the salve
    constexpr int EVENINGS = 26;                ///< an accessory lasts so many evenings of fights
    constexpr int RENEW = 3;                    ///< with so many left the next one is ordered
    constexpr int GRIP_POINTS = 2;
    constexpr double SECOND_BREATH = 0.20;      ///< of the lost fights are fought again
    constexpr int CLOAK_PERCENT = 10;           ///< more of the beaten free women join,
    constexpr int CLOAK_LIMIT = 30;             ///< if they have no more experience than this
    constexpr int DRAUGHT_POINTS = 4;
    constexpr int SALVE_WEEKS = 1;              ///< a wound with the salve
    constexpr int REPAIRS = 1;                  ///< percent of the price for a week with fights
    constexpr int REPAIRS_WORKSHOP = 30;        ///< percent of that, if somebody of the craft works for the player

    /// What she can get for one of her places.
    struct sWare {
        ESlot Slot = WEAPON;
        int What = 0;                           ///< EGrade or EAccessory
    };
    struct sOffer {
        std::string Name;                       ///< "excellent sword"
        std::string Does;                       ///< "+6 strength"
        std::string Short;                      ///< the same for a table
        JOBS Craft = JOB_BLACKSMITH;
        int Price = 0;                          ///< in the town; 0: nobody sells it
        int Materials = 0;                      ///< in the workshop
        int Work = 0;                           ///< craft points
        int Experience = 0;                     ///< that she needs
        bool Rare = false;                      ///< it needs a rare raw material
    };
    sOffer offer(sWare ware, gladiators::EStyle style);
    sOffer offer(EPreparation what);
    /// Everything there is to have, in the order of the screen.
    const std::vector<sWare>& wares();
    const char* grade_name(int grade);
    std::string craft_name(JOBS craft);         ///< "blacksmith"
    /// The player's girls of this craft, in either shift.
    int makers(JOBS craft);

    // ---------------------------------------------------------------------------------------------------------------
    //  What a fighter has
    // ---------------------------------------------------------------------------------------------------------------
    /// The grade that her kit has for this style: none if it is made for the other path. Without experience she uses a
    /// masterpiece like an excellent piece.
    int grade(const sGirl& girl, ESlot slot, gladiators::EStyle style);
    bool wears_armor(const sGirl& girl);
    /// Whether she has this accessory and it helps her.
    bool has(const sGirl& girl, EAccessory accessory);
    /// Whether the accessory of a style guards her while she fights in this one.
    bool guards(const sGirl& girl, gladiators::EStyle style);
    /// Whether she fights with a draught this week.
    bool drinks(const sGirl& girl);
    /// "excellent sword (+6)", "Long Sword (+4)", "nothing"
    std::string text(const sGirl& girl, ESlot slot);
    /// The same for a narrow column: "excellent, +6", "talisman", "none"
    std::string short_text(const sGirl& girl, ESlot slot);
    /// "excellent sword, 40 % done", "" without an order
    std::string order_text(const sGirl& girl, ESlot slot);
    const char* drinks_text(int drinks);        ///< "never", "in the tournament", "always"
    std::string draught_name(const sGirl& girl);

    // ---------------------------------------------------------------------------------------------------------------
    //  What the player can do for her
    // ---------------------------------------------------------------------------------------------------------------
    /// Why she can not have it, or empty.
    std::string why_not(const sGirl& girl, sWare ware);
    /// Why the player can not order it: as above, or no raw material.
    std::string why_no_order(const sGirl& girl, sWare ware);
    void order(sGirl& girl, sWare ware);
    void cancel(sGirl& girl, ESlot slot);
    /// Buys it in the town. False if nobody sells it or the player can not pay.
    bool buy(sGirl& girl, sWare ware);
    /// From the store of the arena. False if there is none.
    bool take(sGirl& girl, sWare ware);
    /// Weapon and armor go to the store, and her orders are cancelled.
    void take_off(sGirl& girl);

    /// A craftswoman of `workshop` works on the orders. Takes what she needs of her `points`.
    struct sWorked {
        int Pieces = 0;
        int Cost = 0;                           ///< the materials, paid
        int Pay = 0;                            ///< for the girl
        std::string Text;                       ///< what she made and for whom
    };
    sWorked work(cBuilding& workshop, const sGirl& maker, JOBS craft, int& points);
    /// The orders that wait for this craft, with the draughts and salves that are missing.
    int orders(JOBS craft);

    // ---------------------------------------------------------------------------------------------------------------
    //  The store of the arena
    // ---------------------------------------------------------------------------------------------------------------
    class cArmory {
    public:
        /// What the player wants for all of his fighters without asking him.
        struct sWishes {
            int Grade = NO_GRADE;               ///< weapons and armor up to this grade, as soon as she can use it
            bool Accessories = false;           ///< who has none gets the one of her style; one that wears out comes again
            bool Salve = false;                 ///< there is always a salve, and the wounded get it
            bool Buys = false;                  ///< what nobody of his makes is bought in the town
        };
        sWishes Wishes;

        void reset();
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        // ----- weapons and armor that nobody uses
        int spares(ESlot slot, bool magic, int grade) const { return m_Spares[slot][magic][grade]; }
        void store(ESlot slot, bool magic, int grade);
        bool take(ESlot slot, bool magic, int grade);

        int rare() const { return m_Rare; }     ///< the raw materials for masterpieces
        void add_rare(int amount) { m_Rare += amount; }

        int stock(EPreparation what) const { return m_Stock[what]; }
        /// How many he needs for the coming week.
        int wanted(EPreparation what) const;
        void add_stock(EPreparation what, int amount) { m_Stock[what] += amount; }
        int& begun(EPreparation what) { return m_Begun[what]; }     ///< craft points
        /// Whether the next wound of this girl gets a salve: the player wants that and there is one.
        bool heals(const sGirl& girl) const;
        bool use_salve(const sGirl& girl);
        /// Whether the draughts of this week have been handed out.
        bool handed_out() const;

        // ----- the week
        /// Before the shifts: what the player wants for all is ordered, and the fighters get their draughts.
        void begin_week();
        /// After the shifts: what nobody makes is bought, the kit is repaired and wears out.
        void week_end();

    private:
        int m_Spares[2][2][NUM_GRADES] = {};
        int m_Rare = 0;
        int m_Stock[NUM_PREPARATIONS] = {};
        int m_Begun[NUM_PREPARATIONS] = {};
        int m_HandedWeek = -1;
    };
}

#endif // WM_ARENAKIT_H
