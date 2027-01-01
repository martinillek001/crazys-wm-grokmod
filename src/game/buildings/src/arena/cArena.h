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

#include <algorithm>
#include <vector>
#include "ArenaBusiness.h"
#include "buildings/cBuilding.h"

struct sGirlShiftData;
namespace races { struct sResult; }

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
    /// The posters, the patrons of the fighters and the gate of the big tournament.
    void OnEndWeek() override;

    void save_xml(tinyxml2::XMLElement& root) const override;
    void load_xml(const tinyxml2::XMLElement& root) override;

    /// The class, the equipment and the crowd (ArenaBusiness.h).
    arena::sBusiness& business() { return m_Business; }
    const arena::sBusiness& business() const { return m_Business; }

    /// A girl fought and drew `spectators`, who would pay `gold` on their own. The crowd is one for the whole night, so
    /// she is paid at the end of the shift, when all fights are known (see share) and the announcer has done her work.
    /// `league`: of the fight, league::NUM_LEAGUES for one against a beast. `rivals`: the two are rivals (League.h).
    void record_fight(sGirlShiftData& shift, int spectators, int gold, int league, bool rivals = false);
    /// A girl raced, and a crowd of her own day would pay `gold` for it. The crowd of the day pays by the same rule as the
    /// one of the night, and on its own.
    void record_race(sGirlShiftData& shift, const races::sResult& result, double gold);
    /// What the horses and the chariot of a race cost.
    void race_costs(int gold);
    /// The announcer has worked as well as this. Only the best one of a night counts.
    void record_announcer(double performance) { m_Announcer = std::max(m_Announcer, performance); }

    /// The crowd pays in full for the best fights of a night, FULL_FIGHTS of them if the arena has stands and one fewer if
    /// not, half for the next FULL_FIGHTS and 15 % for the rest. `place` is 0 for the fight that brings the most.
    static constexpr int FULL_FIGHTS = 4;
    static double share(int place, int full = FULL_FIGHTS);
    int full_fights() const { return m_Business.has(arena::STANDS) ? FULL_FIGHTS : FULL_FIGHTS - 1; }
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
        double Gold = 0;
        int League = 0;
        bool Rivals = false;
        double Style = 1;               ///< what the crowd adds or takes for her style
    };
    struct sRaceOfDay {
        sGirlShiftData* Shift = nullptr;
        int League = 0, Heat = 0, Place = 0;
        double Gold = 0;
    };
    /// Pays for the races of the day and tells in a sentence how each racer did.
    void end_races();

    std::vector<sRaceOfDay> m_Races;    ///< of the running shift
    std::vector<sFight> m_Fights;       ///< of the running shift
    double m_Announcer = 0;             ///< of the running shift
    arena::sBusiness m_Business;
};

namespace arena {
    /// The beast fights your girls are down for in a week: the marketer of the farm leaves a beast for each in the store.
    int beasts_needed();
}

#endif  /* __CARENA_H */
