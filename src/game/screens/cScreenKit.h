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


#pragma once

#include <string>
#include <vector>
#include "ArenaKit.h"
#include "ScreenBase.h"

/**
 * The kit of the fighters of the arena: who has what, what there is for the one who is picked, from the workshop, the
 * town or the store, and what the player wants for all of them without being asked.
 */
class cScreenKit : public screens::cKitScreenBase
{
public:
    void init(bool back) override;

private:
    void setup_callbacks() override;

    sGirl* girl() const;                    ///< the one who is picked
    kit::sWare ware() const;                ///< the piece that is picked
    void update();
    void update_store();
    void update_fighters();
    void update_woman();
    void update_offers();
    void update_piece();
    void update_wishes();

    std::vector<sGirl*> m_Fighters;         ///< as long as the screen is open
    int m_Girl = 0;                         ///< in m_Fighters
    int m_Ware = 0;                         ///< in kit::wares()
};
