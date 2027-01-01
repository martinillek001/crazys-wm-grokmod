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
#include "ScreenBase.h"

struct sGirl;
namespace league { struct sWoman; }

/**
 * The league of the arena: the girls of the player with their places and their next opponents, the tables of the three
 * leagues and the qualification, the ranking of the year, the last big tournament and the hall of fame. Nothing has to be
 * done here, but the player can end the career of a great fighter, make peace between two rivals, and win over or buy the
 * women of others (Transfers.h).
 *
 * The switch at the top shows the chariot races of the day (Races.h) in the same way; that part is in
 * cScreenLeagueRaces.cpp. There he can choose how his racers drive.
 */
class cScreenLeague : public screens::cLeagueScreenBase
{
public:
    void init(bool back) override;

private:
    enum ETab { QUALIFICATION = 3, YEAR, TOURNAMENT, FAME, NUM_TABS };    ///< and before them the leagues

    void setup_callbacks() override;

    void show(int tab);
    void update_season();
    void update_own();
    void update_table();
    void update_woman();
    void update_fame();
    void retire();
    void offer();               ///< to a free woman or to the owner of a slave; a rival's woman is found in his house
    void scout();
    void contract();
    void make_peace();
    void tell(const std::string& text, bool good);  ///< shows what came of it

    /// The woman whom the player has picked, in the fights or in the races, and her ID for the transfers.
    const league::sWoman* woman() const;
    int key() const { return m_Races ? -m_Racer : m_Woman; }
    /// The buttons for the offers, the scout, the contract and the peace.
    void update_deals(const league::sWoman* fighter, const sGirl* own, int contract, int peace);

    // ----- the races
    void setup_race_callbacks();
    void set_races(bool races);     ///< switches between the fights and the races
    void init_races();
    void update_race_season();
    void update_own_racers();
    void update_race_table();
    void update_racer();
    void choose_way();
    void choose_effort();

    bool m_Races = false;
    int m_Racer = 0;            ///< her ID in the races
    int m_Tab = 0;
    int m_Woman = 0;            ///< her ID in the league
};
