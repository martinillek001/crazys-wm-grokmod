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

#include <memory>
#include <set>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

class cMissionPicker;
struct sGang;

/// Your gangs and those for hire in one table, and at the right the chosen ones, the supplies and the catacomb loot.
class cScreenGangs : public cRmlScreen
{
public:
    cScreenGangs();
    ~cScreenGangs() override;

    void init(bool back) override;

    // the open mission list is above the page, and takes the mouse and the keys
    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(sKeyPress key) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    cMissionPicker& mission_picker() { return *m_Picker; }
    /// The places of the chosen gangs among yours.
    std::vector<int> chosen() const;

private:
    using sChip = screen_parts::sChip;
    struct sNumber { int value = 0; bool best = false; };
    struct sRow {
        int id = 0;                             ///< its place among your gangs, or among those for hire
        Rml::String name, mission;
        int men = 0, weapons = 0;
        std::vector<sChip> chips;
        std::vector<sNumber> numbers;
        bool chosen = false;
    };
    struct sHead { Rml::String id, label, brief, tip; };
    /// Something that all gangs share.
    struct sSupply {
        Rml::String name, icon, about, tip, keep;
        int have = 0, most = 0;
        bool kept = false, can_keep = false;
        Rml::String buy_not;
    };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about, sort, hire_hint, hire_not, heist;
        bool down = false;
        int num_chosen = 0, most_men = 0;
        std::vector<sHead> heads;
        std::vector<sRow> gangs, recruits;
        std::vector<sSupply> supplies;
        int girls = 0, items = 0, beasts = 0;

        Rml::String name, mission, cost, text, note, weapons, upgrade, upgrade_not;
        std::vector<sChip> chips;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    /// Looks at everything again and shows it.
    void refresh();
    void fill_rows();
    void fill_card();
    void fill_supplies();
    sRow read_gang(const sGang& gang, int id) const;

    void choose(int id, bool add = false);
    void click_row(const cRmlPage::sAction& action);
    void step(int direction);
    void step_recruit(int direction);
    void hire(int id);
    void fire();
    void upgrade();
    void buy(int supply, int amount);
    void keep(int supply);
    void share_loot(bool girls, int percent);
    /// Asks for the target of the planned heist and when to strike.
    void plan_heist();
    /// Opens the mission list at an element of the document, for the chosen gangs.
    void open_mission_picker(const std::string& anchor);
    /// W and S: the previous or next mission, by number.
    void step_mission(int steps);
    void set_mission(int mission);

    sView m_View;
    std::unique_ptr<cMissionPicker> m_Picker;
    std::set<const sGang*> m_Chosen;
    int m_Cursor = -1;                          ///< where the arrow keys go on from
    int m_Recruit = -1;                         ///< the one for hire that Space hires
};
