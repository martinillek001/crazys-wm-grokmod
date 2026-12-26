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
#include <string>
#include "ScreenBase.h"

class cGirlSheetView;
namespace prison { struct sGangMen; }

class cScreenPrison : public screens::cPrisonScreenBase
{
public:
    cScreenPrison();
    ~cScreenPrison() override;

    void init(bool back) override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(SDL_Keysym keysym) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    // for tests
    cGirlSheetView& sheet() { return *m_Sheet; }
    int list_id() const { return m_PrisonList_id; }
    int release_button_id() const { return m_ReleaseBtn_id; }
    int rig_button_id() const { return m_RigBtn_id; }
    int send_back_button_id() const { return m_SendBackBtn_id; }
    void more_button();
    /// asks whether to have her sentenced to slavery, and does it
    void rig_trial();
    /// asks whether a gang shall break the player's girl or men out, and does it
    void break_out();
    int ask_button_id() const { return m_AskBtn_id; }
    int hire_button_id() const { return m_HireBtn_id; }
    /// asks her what she knows, and shows it
    void ask();
    /// hires her for the farm or the workshop, or sends her back to her cell
    void hire();
    /// pays for a rival's girl and sends her back, or gets a woman of the town into the church's shelter
    void send_back();
    /// what the button of the selected prisoner does
    void act();
    void update_details();
    /// the selected girl, or nullptr for the men of a gang
    sGirl* get_selected_girl();
    void selection_change(int selection);

private:
    int selection  = -1;
    void setup_callbacks() override;
    /// the selected prisoner's sheet, in place of the old detail text
    std::unique_ptr<cGirlSheetView> m_Sheet;
    const sGirl* m_SheetGirl = nullptr;
    /// Labels the button for the selected prisoner; `why_not` disables it and says why.
    void set_button(int button_id, const std::string& label, const std::string& icon, const std::string& title,
                    const std::string& tooltip, const std::string& why_not);
    /// The four buttons above the main one.
    void update_other_actions(sGirl* girl);
    /// The men of a gang in the selected row, or nullptr.
    prison::sGangMen* get_selected_men();
    /// Whether the selected prisoner is one of the player's own.
    bool own_selected();
    void set_action(const std::string& label, const std::string& icon, const std::string& title,
                    const std::string& tooltip, const std::string& why_not);
};
