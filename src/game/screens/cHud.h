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
enum class BuildingType;

/// Sections of the game that the HUD's navigation leads to.
enum class EHudSection { NONE, OFFICE, BUILDINGS, GIRLS, GANGS, DUNGEON, TOWN, ITEMS };

/// The section that a screen (by its window name) belongs to, for underlining it in the HUD.
EHudSection hud_section_of(const std::string& window_name);

/// Gold as it is shown in the HUD, with thin groups: 48 210, -1 500.
std::string format_hud_gold(long long value);

/// The kit icon of a kind of building, e.g. "b-brothel".
const char* hud_building_icon(BuildingType type);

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
    void OnKeyPress(sKeyPress keysym) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;

    bool WantsMouseAt(int x, int y) const override;
    bool IsCapturingInput() const override { return m_DropdownOpen || m_LogOpen; }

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
    /// Shown while somebody waits in the player's house (Audience.h).
    int guests_button() const { return m_GuestsId; }
    int bell_button() const { return m_BellId; }
    /// The number on the bell: how many messages came since the log was last opened; empty for none.
    const std::string& BadgeText() const { return m_BadgeText; }
    bool IsLogOpen() const { return m_LogOpen; }
    const SDL_Rect& LogRect() const { return m_LogRect; }
    /// The first message that the open log shows (0 is the newest) and how many it shows.
    int LogScroll() const { return m_LogScroll; }
    int LogRowsShown() const { return m_LogShown; }
    /// How many of the messages in the open log came since it was opened before.
    int LogFresh() const { return m_LogFresh; }

private:
    void layout();
    void open_dropdown();
    void close_dropdown();
    void select_building(std::size_t index);
    void go_to(EHudSection section);
    void next_week();
    void update_readouts();
    void update_badge();

    // the message log under the bell
    void open_log();
    void close_log();
    void build_log();
    void layout_log();
    void scroll_log(int by);
    void draw_log(const CGraphics& gfx);
    /// Closes the open list or log if (x, y) is outside it. Returns whether something was closed.
    bool close_popups_outside(int x, int y);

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

    // who waits in the house
    int m_GuestsId = -1;
    std::string m_GuestsText;
    cSurface m_GuestsBadge;

    // the bell and its message log
    int m_BellId = -1;
    std::string m_BadgeText;
    cSurface m_Badge;
    struct sLogPiece {
        cSurface surface;
        int x;
        int y;
    };
    struct sLogRow {
        std::vector<sLogPiece> pieces;
        std::string icon;
        sColor icon_color{0, 0, 0};
        int height = 0;
        sLogPiece stamp{cSurface{}, 0, 0};          // the week, on the right of the title
        bool new_stamp = true;                      // the week differs from the row above
    };
    bool m_LogOpen = false;
    SDL_Rect m_LogRect{0, 0, 0, 0};
    std::vector<sLogRow> m_LogRows;
    std::size_t m_LogVersion = 0;
    int m_LogScroll = 0;
    int m_LogShown = 0;
    int m_LogFresh = 0;
    bool m_LogMore = false;                                 // older messages below the last one shown
    cSurface m_LogHeader;
    cSurface m_LogHeaderNote;
    cSurface m_LogFooter;
    cSurface m_LogLine;
    const cInterfaceWindow* m_LogScreen = nullptr;
    std::unique_ptr<cFont> m_LogHeaderFont;
    std::unique_ptr<cFont> m_LogTitleFont;
    std::unique_ptr<cFont> m_LogTextFont;
    std::unique_ptr<cFont> m_LogStampFont;
    std::unique_ptr<cFont> m_BadgeFont;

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
