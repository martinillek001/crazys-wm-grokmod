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
#include "cDestinationRow.h"

namespace slave_market { class cPurchase; }
class cGirlSheetView;

class cScreenSlaveMarket : public screens::cSlavemarketScreenBase
{
private:
    int m_SelectedGirl;
    int ImageNum;
    int sel_pos;
    void setup_callbacks() override;

    /// where bought girls go; nullptr is the dungeon
    cBuilding* m_TargetBuilding = nullptr;
    /// the "send to" buttons: the player's buildings and the dungeon
    cDestinationRow m_Destinations;
    /// the game logic of buying girls
    std::unique_ptr<slave_market::cPurchase> m_Purchase;
    /// the selected girl's sheet, in place of the old detail text
    std::unique_ptr<cGirlSheetView> m_Sheet;
    const sGirl* m_SheetGirl = nullptr;
    void show_sheet(sGirl* girl);
public:
    cScreenSlaveMarket();
    ~cScreenSlaveMarket();

    void init(bool back) override;
    void process() override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    bool buy_slaves();            // `J` used when buying slaves
    void update_release_text();
    void preparescreenitems(sGirl* girl);

    int &image_num() { return ImageNum; }
    int &selected_item() { return m_SelectedGirl; }
    bool change_selected_girl(int selected);

    // for tests
    const cBuilding* target() const { return m_TargetBuilding; }
    const cDestinationRow& destinations() const { return m_Destinations; }
    int buy_button() const { return m_BuySlaveBtn_id; }
    int list_id() const { return m_SlaveList_id; }
    int dungeon_button() const { return m_Dungeon_id; }
    int rooms_text_id() const { return m_RoomsFree_id; }
    cGirlSheetView& sheet() { return *m_Sheet; }
};
