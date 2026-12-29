/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#include "ScreenBase.h"
#include "Constants.h"

class cScreenBuildingSetup : public screens::cBuildingSetupScreenBase
{
public:
    cScreenBuildingSetup();

    void init(bool back) override;

    void buy_rooms();
    void buy_potions(int amount);
    // stage R2
    void refit_rooms();
    void upgrade_class();
    void update_arena_widgets();
    void equip_arena();
    // what the casino and the clinic have with the arena (ArenaBets.h, ArenaPatients.h)
    void update_book_widgets();
    void update_ward_widgets();
    void update_farm_widgets();
    void choose_beds();
    void update_school_widgets();
    void choose_scholar();
    void choose_show_fight();
    void choose_admirers();
    void downgrade_class();
    void buy_equipment(unsigned equipment);
    /// Only for your house: the next building the girls can go to after the onboarding.
    void next_onboarding_target();
    void next_feast_guests();
    /// What you can make of your house: a residence, and then its wings.
    void extend_house();
    void write_letter();

private:
    void setup_callbacks() override;
    void set_sex_type_allowed(SKILLS sex_type, bool is_forbidden);
    void update_advertising_text();
    void update_auto_rest_widgets();
    void update_rooms_widgets();
    void update_class_widgets();
    void update_residence_widgets();
    int new_rooms_cost() const;

    struct STCB {
        int id;
        SKILLS skill;
    };

    std::vector<STCB> m_SexTypeAllowedMap;
};
