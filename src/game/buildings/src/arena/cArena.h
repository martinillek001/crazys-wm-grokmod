/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders 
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

#pragma once

#ifndef __CARENA_H
#define __CARENA_H

#include <vector>
#include "buildings/cBuilding.h"

struct sGirlShiftData;

// defines a single arena
class sArena : public cBuilding
{
public:
    sArena();
    ~sArena() override;

    std::string meet_no_luck() const override;

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    /// The arena buys the beasts it lacks for the fights of the shift, if the player lets it (buy_beasts).
    void OnShiftPrepared(bool is_night) override;
    void OnEndShift(bool is_night) override;

    /// A girl fought and drew `spectators`, who would pay `gold` on their own. The crowd is one for the whole night, so
    /// she is paid at the end of the shift, when all fights are known (see share).
    void record_fight(sGirlShiftData& shift, int spectators, int gold);

    /// The crowd pays in full for the best FULL_FIGHTS fights of a night, half for the next FULL_FIGHTS and 15 % for the
    /// rest. `place` is 0 for the fight that brings the most.
    static constexpr int FULL_FIGHTS = 4;
    static double share(int place);
    /// What a seat costs, by the league of the fight. A fight against a beast counts for no league and fills few seats
    /// that cost anything.
    static constexpr double TICKETS[] = {22, 17, 13, 10};
    static constexpr double BEAST_TICKET = 3.5;
    /// What League.h says about the pay is what the player keeps of it after the girl's share, about this part.
    static constexpr double OWNER_SHARE = 0.6;

private:
    struct sFight {
        sGirlShiftData* Shift = nullptr;
        int Spectators = 0;
        int Gold = 0;
    };
    std::vector<sFight> m_Fights;       ///< of the running shift
};

namespace arena {
    /// The beast fights your girls are down for in a week: the marketer of the farm leaves a beast for each in the store.
    int beasts_needed();
}

#endif  /* __CARENA_H */
