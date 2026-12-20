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

#ifndef WM_CWORKSHOP_H
#define WM_CWORKSHOP_H

#include "buildings/cBuilding.h"

/*!
 * \brief The workshop of stage 2a of the rebuild: the crafts of the arena (blacksmith, cobbler, jeweler) and of the
 * farm (tailor, craftswoman) under one roof, with a seller.
 * \details What a craftswoman makes goes to the player's inventory, unless a seller works the same shift: she sells it
 * for the craftswoman, up to four craftswomen a shift, at the usual price of an item plus 0 to 20 % by her performance.
 */
struct sWorkshop : public cBuilding
{
    sWorkshop();

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
};

namespace workshop {
    constexpr int CRAFTERS_PER_SELLER = 4;
    constexpr int PRICE = 10000;

    /// What a seller adds to the usual price of an item, in percent: a tenth of her performance, at most 20.
    int seller_bonus(int performance);
}

#endif //WM_CWORKSHOP_H
