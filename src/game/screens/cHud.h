/*
 * Copyright 2026, The Pink Petal Development Team.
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

#ifndef WM_CHUD_H
#define WM_CHUD_H

#include <memory>
#include <string>
#include <vector>
#include "interface/cInterfaceWindow.h"
#include "interface/cFont.h"

class cBuilding;
class cHudReadout;

/// Sections of the game that the HUD's navigation leads to.
enum class EHudSection { NONE, OFFICE, BUILDINGS, GIRLS, GANGS, DUNGEON, TOWN, ITEMS };

/// The section that a screen (by its window name) belongs to, for underlining it in the HUD.
EHudSection hud_section_of(const std::string& window_name);

/// Gold as it is shown in the HUD, with thin groups: 48 210, -1 500.
std::string format_hud_gold(long long value);

/*!
 * \brief The bar at the top of every game screen: navigation, the active building, gold, week and Next Week.
 * \details The window manager draws it above the screens that have HasHud() set, and lays those screens out below
 * it. It shows what it reads from the game each frame and changes the game only through the same functions that
 * the screens' own buttons use.
 */
class cHud : public cInterfaceWindow {
public:
    cHud();

    void load(cWindowManager* root) override;
    void process() override;
    void Draw(const CGraphics& gfx) override;
    void OnKeyPress(SDL_Keysym keysym) override;
    void MouseClick(int x, int y, bool down) override;

    bool WantsMouseAt(int x, int y) const override;
    bool IsCapturingInput() const override { return m_DropdownOpen; }

    // for tests
    int nav_button(EHudSection section) const;
    int building_button() const { return m_BuildingId; }
    int next_week_button() const { return m_NextWeekId; }
    bool IsDropdownOpen() const { return m_DropdownOpen; }
    /// The buttons of the open building list, in the order of the game's buildings.
    const std::vector<int>& dropdown_buttons() const { return m_DropdownIds; }
    /// Whether the navigation shows icons only, because the screen is too narrow for the labels.
    bool IsCompact() const { return m_Compact; }
    const std::string& GoldText() const { return m_GoldText; }
    const std::string& WeekText() const { return m_WeekText; }

private:
    void layout();
    void open_dropdown();
    void close_dropdown();
    void select_building(std::size_t index);
    void go_to(EHudSection section);
    void next_week();
    void update_readouts();

    struct sNavItem {
        EHudSection section;
        const char* label;
        const char* icon;
        const char* tooltip;
        const char* shortcut;
        int id = -1;
    };
    std::vector<sNavItem> m_Nav;

    int m_BuildingId = -1;
    int m_NextWeekId = -1;
    cHudReadout* m_Gold = nullptr;
    cHudReadout* m_Week = nullptr;

    // building list
    bool m_DropdownOpen = false;
    std::vector<int> m_DropdownIds;
    SDL_Rect m_DropdownRect{0, 0, 0, 0};
    const cInterfaceWindow* m_DropdownScreen = nullptr;     // the list closes when the screen changes

    // what is shown, to render text only when it changes
    std::string m_GoldText;
    std::string m_WeekText;
    std::string m_BuildingText;
    EHudSection m_Section = EHudSection::NONE;

    // gold at the start of the current and the previous week, for the change over the last week
    int m_SeenWeek = -1;
    long long m_WeekStartGold = 0;
    bool m_HasDelta = false;
    long long m_Delta = 0;

    bool m_Compact = false;
    std::unique_ptr<cFont> m_WordmarkFont;
    cSurface m_Wordmark;
    int m_WordmarkX = 0;
    std::vector<int> m_DividerX;
};

#endif //WM_CHUD_H
