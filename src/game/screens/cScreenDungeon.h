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
#include "cDestinationRow.h"
#include "Constants.h"
#include "DungeonActions.h"

class cScreenDungeon : public screens::cDungeonScreenBase
{
public:
    cScreenDungeon();

    enum {
        GirlLoses = 0,
        GirlWins = 1
    };
    bool    torture_possible();
    int     enslave();
    int     view_girl();
    void    init(bool back) override;
    void    process() override {};
    void    selection_change();
    void    select_all_customers();
    void    select_all_girls();
    void    sell_slaves();
    void    set_feeding(bool feed);
    void    torture();
    void    change_release(BuildingType type, int index);
    void    release();
    void    hand_over();
    void    talk();
    void    update_image();
    void    update_potions();

    sGirl* get_image_girl() override;

private:
    int        selection;
    enum    {
        Return,
        Continue
    };

    void setup_callbacks() override;
    dungeon::sSelection selected_prisoners();

    cBuilding* m_ReleaseBuilding = nullptr;
    /// the "release to" buttons: the player's buildings
    cDestinationRow m_Destinations;
    /// stage 3b: the brand button's tooltip from the screen file; a free girl's says what branding her costs
    std::string m_BrandTooltip;
    void set_brand_tooltip(const sGirl* girl, int reason);
    /// Whether the chosen prisoner can fight for her freedom, and why not.
    void set_freedom_button(const sGirl* girl);
    void fight_for_freedom();

public:
    // for tests
    const cBuilding* release_target() const { return m_ReleaseBuilding; }
    const cDestinationRow& destinations() const { return m_Destinations; }
    int list_id() const { return m_GirlList_id; }
    int hand_over_button() const { return m_HandOverBtn_id; }
    int freedom_button() const { return m_FreedomBtn_id; }
    int release_button() const { return m_ReleaseBtn_id; }
    int rooms_text_id() const { return m_RoomsFree_id; }
    int brand_button() const { return m_BrandSlaveBtn_id; }
    int buy_potions_button() const { return m_BuyPotionsBtn_id; }
    int potions_text_id() const { return m_AntiPregPotions_id; }
    int auto_buy_toggle() const { return m_AutoBuyPotionToggle_id; }
    int interact_button() const { return m_InteractBtn_id; }
    int interact_text_id() const { return m_InteractCount_id; }
    int feed_button() const { return m_AllowFoodBtn_id; }
};
