/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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

#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "cRmlScreen.h"
#include "DungeonActions.h"

class cBuilding;
struct sDungeonGirl;

/// The dungeon: a table of the prisoners, and a card with what the player can do with those he has chosen.
class cScreenDungeon : public cRmlScreen
{
public:
    cScreenDungeon();

    void init(bool back) override;
    sGirl* get_image_girl() override;

    /// The building that released girls go to.
    const cBuilding* release_target() const { return m_Target; }
    void set_release_target(cBuilding* building);

    /// Chooses the prisoner with this number: first the girls, then the customers, as in dungeon::select.
    void choose(int id, bool add = false);
    /// The numbers of the chosen prisoners.
    const std::set<int>& chosen() const { return m_Chosen; }

private:
    struct sChip { Rml::String text, tone; };
    struct sStat { Rml::String label; int value = 0; Rml::String tone; };
    struct sEffect { Rml::String label, text, tone; };
    struct sRow {
        int id = 0;
        Rml::String name, letters;
        int face = 0;
        std::vector<sChip> chips;
        sStat health, happiness, obedience;
        int weeks = 0;
        bool fed = true;
        Rml::String regime, why;
        bool chosen = false;
    };
    struct sPlace {
        Rml::String name, icon, rooms;
        bool free = false;
        bool on = false;
        cBuilding* building = nullptr;
    };
    /// What the document shows; the names are the same there.
    struct sView {
        int num_girls = 0, num_customers = 0, num_chosen = 0, died = 0, tab = 0;
        Rml::String talks, search, sort, hungry, hungry_who, hungry_whom, nobody;
        bool down = false;
        std::vector<sRow> girls, customers;
        int potions = 0, potions_price = 0;
        bool potions_auto = false;

        Rml::String kind = "none", name, regime, info, place, place_icon, place_rooms;
        std::vector<sChip> chips;
        std::vector<sStat> stats;
        std::vector<sEffect> effects;
        bool fed = false, starved = false, has_girls = false, has_customers = false, places_open = false, place_free = false;
        std::vector<sPlace> places;
        // why something cannot be done now; empty if it can
        Rml::String release_not, talk_not, details_not, fight_not, hand_over_not, brand_not, torture_not, sell_not;
        Rml::String release_tip, fight_tip, hand_over_tip, brand_label, brand_text, torture_text, sell_text;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);

    /// Shows the dungeon as it is now.
    void refresh();
    void fill_rows();
    void fill_card();
    void fill_girl(const sDungeonGirl& prisoner);
    void fill_customer(const sDungeonCust& customer);
    void fill_places();
    void fill_actions();
    void update_image();

    /// Chooses the next or the previous prisoner of the table; `extend` keeps the others.
    void step(int direction);
    void click_row(const cRmlPage::sAction& action);
    void select_range(int from, int to);
    std::vector<int> shown_ids() const;
    dungeon::sSelection selected() const;
    /// After something that may have removed prisoners.
    void done();

    void view_details(int id);
    void set_feeding(const dungeon::sSelection& prisoners, bool feed);
    void release();
    void hand_over();
    void talk();
    void enslave();
    void torture();
    void sell();
    void fight_for_freedom();
    void buy_potions();

    sView m_View;
    std::set<int> m_Chosen;
    int m_Cursor = -1;              ///< where the arrow keys go on from
    cBuilding* m_Target = nullptr;
};
