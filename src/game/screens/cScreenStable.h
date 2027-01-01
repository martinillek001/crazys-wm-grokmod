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

#include <vector>
#include "ScreenBase.h"
#include "Stable.h"

/**
 * The stables: what each racer of the player drives, what there is for the one who is picked, from the town, the workshop
 * or the stables, and what the player wants for all of them without being asked.
 */
class cScreenStable : public screens::cStableScreenBase
{
public:
    void init(bool back) override;

private:
    void setup_callbacks() override;

    sGirl* girl() const;                    ///< the one who is picked
    void update();
    void update_racers();
    void update_woman();
    void update_offers();
    void update_piece();
    void update_wishes();

    std::vector<sGirl*> m_Racers;           ///< as long as the screen is open
    int m_Girl = 0;                         ///< in m_Racers
    int m_Piece = 0;                        ///< a row of the offers: see cScreenStable.cpp
};
