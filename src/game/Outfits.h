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

#ifndef WM_OUTFITS_H
#define WM_OUTFITS_H

#include <string>
#include "Constants.h"

class cBuilding;
class sGirl;

/*!
 * The orders for the workshop (stage 3 of the changes to the buildings, December 2026): your other buildings wear what
 * it makes. The theatre wants a costume for each role of a new play, a townhouse and a noble salon a gown for each
 * whore, and the arena armor for each fighter who has none of her own. Who wears it earns 10 % more, and armor also
 * takes a third of the wounds.
 *
 * The seamstresses and the smiths work on the orders before anything they sell, for the materials alone. No building
 * needs the workshop: what it does not make can be bought in the town for more (`cBuilding::buy_outfits`), and without
 * outfits everything works as before.
 */
namespace outfits {
    enum EOutfit { COSTUME, GOWN, ARMOR, NUM_OUTFITS };

    constexpr int WORK = 25;            ///< the craft points of an outfit
    constexpr int MATERIALS = 30;       ///< gold
    constexpr int PAY = 35;             ///< gold for the girl who makes it, about what the same work brings her otherwise
    constexpr int WORTH = 120;          ///< what it is worth in the accounts of the workshop
    constexpr int PRICE = 160;          ///< gold in the town
    constexpr int WEEKS = 6;            ///< how long gowns and armor last; a costume lasts as long as its play
    constexpr int BONUS = 10;           ///< percent, with an outfit for everybody
    constexpr int ARMOR_PERCENT = 33;   ///< of the health a fighter loses

    /// "costume", "costumes"
    const char* name(EOutfit what, int amount);
    std::string text(EOutfit what, int amount);     ///< "3 costumes"
    JOBS craft_of(EOutfit what);

    /// Whether the building wears outfits at all, and which.
    bool wears(const cBuilding& building);
    EOutfit kind_of(const cBuilding& building);
    /// How many it needs now, how many of these it has, and how many it orders (gowns and armor wear out, so it orders
    /// a week ahead).
    int needed(const cBuilding& building);
    int owned(const cBuilding& building);
    int ordered(const cBuilding& building);
    /// The part of those who need an outfit that has one, 0 to 1, and what the building earns by it: 1 to 1.1.
    double share(const cBuilding& building);
    double factor(const cBuilding& building);
    void add(cBuilding& building, int amount);
    /// What a fighter of the arena earns by armor: her own does as much as the arena's.
    double armor_factor(const cBuilding& arena, const sGirl& girl);

    /// The orders of all buildings for this craft.
    int orders(JOBS craft);
    /// A craftswoman of `workshop` works on the orders first. Takes what she needs of her `points`, pays the materials
    /// and returns how many outfits she finished; what she began waits for the next shift. `text` tells what she made.
    int work(cBuilding& workshop, JOBS craft, int& points, std::string& text);

    /// The end of the week, after the last shift: what is missing is bought where the player wants that, and the gowns
    /// and the armor wear out.
    void week();
}

#endif //WM_OUTFITS_H
