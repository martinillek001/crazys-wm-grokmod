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

#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

struct sGirl;
namespace league { struct sWoman; struct sLegend; }
namespace races { struct sRacer; }

/**
 * The league of the arena: on the left the season and the women of the player with their next opponents, in the middle the
 * tables of the three leagues and the qualification, the ranking of the year, the last big tournament and the hall of
 * fame, and on the right the woman who is chosen. Nothing has to be done here, but the player can end the career of a
 * great fighter, make peace between two rivals, and win over or buy the women of others (Transfers.h).
 *
 * The switch at the top shows the chariot races of the day (Races.h) in the same way; that part is in
 * cScreenLeagueRaces.cpp. There he can choose how his racers drive.
 */
class cScreenLeague : public cRmlScreen
{
public:
    enum ETab { QUALIFICATION = 3, YEAR, TOURNAMENT, FAME, NUM_TABS };    ///< and before them the leagues

    cScreenLeague();
    void init(bool back) override;

    int tab() const { return m_Tab; }
    bool races() const { return m_Races; }
    /// The file of her picture, empty if she has none.
    const std::string& picture() const { return m_Picture; }
    /// The ID of the chosen woman in the league of the fights or in the races.
    int chosen() const { return m_Races ? m_Racer : m_Woman; }

private:
    struct sTab { Rml::String label, tip_title, tip; bool on = false; };
    /// A woman of the player.
    struct sOwn { int id = 0; Rml::String name, letters, place, next, chance; int face = 0; bool chosen = false; };
    /// A line of a table; `heat` is the line above the women who race against each other.
    struct sRow { int id = 0; Rml::String heat, place, name, style, strength, record, points, owner; bool own = false, star = false, chosen = false; };
    /// A fight of the tournament, a heat of the big race or an entry of the hall of fame.
    struct sResult { Rml::String first; std::vector<Rml::String> cells; bool own = false; };
    struct sFact { Rml::String label, value, more; };
    struct sPart { Rml::String head, text; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String title, season, own_title, own_none;
        bool races = false;
        std::vector<sOwn> own;

        std::vector<sTab> tabs;
        Rml::String heading, about, record_head, style_head, first_head, sort;
        int shown = 0;                                  ///< 0 for a table, or TOURNAMENT or FAME
        bool down = false, stars = false;
        std::vector<sRow> rows;
        std::vector<Rml::String> result_heads;
        std::vector<sResult> results;

        bool has_woman = false, own_woman = false, has_picture = false;
        Rml::String name, kind;
        std::vector<screen_parts::sChip> chips, form;
        std::vector<sFact> facts;
        std::vector<sPart> parts;
        int effort = 0;
        Rml::String offer, offer_not, offer_tip, scout_not, contract_not, contract_tip, peace_not, retire_not, retire_tip;
    };
    /// By what a table can be sorted.
    struct sKeys { int place = 0, strength = 0, record = 0, points = 0; };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);

    void switch_to(bool races);
    void show(int tab);
    void refresh();
    void step(int direction);
    void sort_by(const std::string& column);
    void choose(int id);                                ///< in the table
    void choose_own(int id);                            ///< and shows where she stands

    void show_tabs();
    void show_season();
    void show_own();
    void show_table();
    void show_cup();
    void show_fame();
    void show_woman();
    void show_picture();
    void add_row(sRow row, const sKeys& keys);
    void sort_rows();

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
    void show_deals(const league::sWoman& fighter, const sGirl* own);
    void add_wishes(const league::sWoman& fighter);

    // ----- the races
    void first_racer();
    void show_race_season();
    void show_own_racers();
    void show_race_table();
    void show_big_race();
    void show_racer();
    void choose_way();
    void choose_effort(int effort);

    bool m_Races = false;
    int m_Racer = 0;            ///< her ID in the races
    int m_Tab = 0;
    int m_Woman = 0;            ///< her ID in the league
    std::string m_Picture;
    std::vector<sKeys> m_Keys;  ///< of the rows, by which they are sorted
    sView m_View;
};
