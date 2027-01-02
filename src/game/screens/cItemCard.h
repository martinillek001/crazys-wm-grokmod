/*
 * Copyright 2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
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

#ifndef WM_CITEMCARD_H
#define WM_CITEMCARD_H

#include <string>
#include "cGirlSheet.h"

struct sAttribute;
struct sInventoryItem;
struct sGirl;

/// The name of a stat or skill for the player: "Love" for PCLove and "Fear" for PCFear.
std::string attribute_label(const sAttribute& attribute);
/// The name of an item type for the player, e.g. "Small weapon".
std::string item_type_name(int type);

/// What the item card is about: an item, where it is, and the girl it is for (if any).
struct sItemCardContext {
    const sInventoryItem* item = nullptr;
    /// The girl who has it, or who would get it; nullptr if neither side is a girl.
    const sGirl* girl = nullptr;
    /// true: the girl has the item; false: she would get it from the other side.
    bool girl_has_it = false;
    /// How many the owner of the selected list has, e.g. "You have 3"; empty for none.
    std::string count_label;
    std::string count_value;
    /// The girl has it, and the other side could take it from her (for what that costs her).
    bool other_side_takes = false;
    /// Girls put on what they get (the screen's Auto Use).
    bool auto_use = false;
};

/*!
 * \brief The card of an item: what it is, what it costs, and what it does to a girl, before and after.
 * \details For a girl who would get or put on the item, each stat and skill shows her value now and after
 * ("40 -> 44"); for a girl who wears it, what it adds. Traits and statuses it gives or takes, and what giving it does
 * to her (happiness, love, the first good gift of the week). The values are those the game would apply; nothing is
 * changed. Shown on the girl sheet's view as a page named after the item.
 */
sGirlSheet build_item_card(const sItemCardContext& context);

#endif //WM_CITEMCARD_H
