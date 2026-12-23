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

#include <memory>
#include <vector>
#include "ScreenBase.h"

class cMissionPicker;

class cScreenGangs : public screens::cGangsScreenBase
{
public:
    cScreenGangs();
    ~cScreenGangs() override;

    void init(bool back) override;

    int set_mission_desc(int mid);

    void buy_nets(int buynets);

    void buy_potions(int buypots);

    void on_select_mission(int missing_id);

    void on_select_gang(int selection);

    void update_sliders();
    void show_loot_shares();
    void update_wpn_info();
    void update_recruit_btn();
    void update_cost_and_gold();

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(SDL_Keysym keysym) override;

    /// Asks for the target of the planned heist and when to strike.
    void plan_heist();
    /// Opens the mission list from the mission cell of a gang's row.
    void open_mission_picker(int row);

    // for tests
    cMissionPicker& mission_picker() { return *m_Picker; }
    int gang_list_id() const { return m_GangList_id; }
    int recruit_list_id() const { return m_RecruitList_id; }
    int hire_button_id() const { return m_GangHireBtn_id; }
    int fire_button_id() const { return m_GangFireBtn_id; }
    int heist_button_id() const { return m_HeistBtn_id; }
    int weapons_button_id() const { return m_WeaponUpBtn_id; }

private:
    void setup_callbacks() override;
    void hire_recruitable();
    std::vector<int> selected_gangs();
    void set_mission(const std::vector<int>& gangs, int mission);
    void draw_loot_bar();

    std::unique_ptr<cMissionPicker> m_Picker;
};
