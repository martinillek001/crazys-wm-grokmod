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
#ifndef WM_COFFICEVIEW_H
#define WM_COFFICEVIEW_H

#include <functional>
#include <string>
#include <vector>
#include "interface/KeyPress.h"
#include <SDL3/SDL_rect.h>
#include "cKitPainter.h"

struct sTooltipContent;

// ---------------------------------------------------------------------------------------------------------------------
//  What the office shows. The office screen fills it in from the game; the view only shows it.
// ---------------------------------------------------------------------------------------------------------------------

/// How urgent something is. The attention list shows dangers first, then warnings, then the rest.
enum class EOfficeTone { INFO, GOOD, WARNING, DANGER };
sColor office_tone_color(EOfficeTone tone);

/// Something the player can do from the office, e.g. open a girl.
struct sOfficeAction {
    std::string label;
    std::string icon;
    std::string tooltip;            ///< what it does
    std::function<void()> run;
};

/// A line of "Needs your attention".
struct sOfficeAlert {
    EOfficeTone tone = EOfficeTone::INFO;
    std::string icon;
    std::string title;              ///< e.g. "Ivy is badly hurt"
    std::string detail;             ///< e.g. "Health 22 · The Golden Rose"
    std::vector<sOfficeAction> actions;
};

/// A row of "Your buildings".
struct sOfficeBuilding {
    std::string name;
    std::string icon;
    std::string type;               ///< e.g. "Brothel"
    bool active = false;
    int girls = 0;
    int rooms = 0;
    int filth = 0;
    int security = 0;
    long profit = 0;
    bool dirty = false;             ///< filthy enough to show it
    bool unsafe = false;            ///< security low enough to show it
    bool danger = false;            ///< something dangerous happened there last week
    std::function<void()> open;
};

/// An amount of gold with what it is, for the bars of "Last week".
struct sOfficeMoney {
    std::string label;
    long value = 0;
};

/// The money of the buildings last week.
struct sOfficeFinance {
    long income = 0;
    long expenses = 0;
    long profit = 0;
    long goods = 0;                 ///< the part of the income that is goods for the store, not gold
    std::vector<sOfficeMoney> income_by;        ///< largest first
    std::vector<sOfficeMoney> expenses_by;      ///< largest first
    std::string note;
};

/// A line of a card: a label on the left, a value on the right, with a coloured dot.
struct sOfficeLine {
    std::string label;
    std::string value;
    sColor dot = kit_color::TEXT_500;
    sColor value_color = kit_color::TEXT_300;
    std::string tooltip;
};

/// A card under the buildings, e.g. the objective or the gangs.
struct sOfficeCard {
    std::string kicker;             ///< e.g. "Objective"
    std::string icon;
    std::string title;              ///< the main fact, e.g. "3 on missions"
    sColor title_color = kit_color::TEXT_100;
    std::string subtitle;
    std::vector<sOfficeLine> lines;
    float progress = -1.f;          ///< 0 to 1 for a progress bar at the bottom; below 0 for none
    std::string progress_left;
    std::string progress_right;
    std::vector<sOfficeAction> actions;     ///< buttons at the bottom
    int widget_rows = 0;            ///< rows kept free at the bottom for the screen's own widgets
    std::string tooltip;            ///< shown over the title
};

/// A key chip in the title row, e.g. "F1 Girls".
/// A step of the guide for a new game, e.g. "Hire a gang". It is done when the game shows that the player did it.
struct sOfficeGuideStep {
    std::string icon;
    std::string title;
    std::string text;               ///< why, and where to do it
    bool done = false;
    std::vector<sOfficeAction> actions;
};

struct sOfficeKey {
    std::string key;
    std::string label;
    std::string tooltip;
    std::function<void()> run;
};

struct sOfficeContent {
    std::string heading = "Office";
    std::string note;               ///< e.g. "Week 12 · 48 210 gold · 7 buildings · 39 girls"
    std::vector<sOfficeKey> keys;
    std::vector<sOfficeAlert> alerts;
    std::vector<sOfficeBuilding> buildings;
    sOfficeFinance finance;
    sOfficeCard finance_card;       ///< "Last week" as a card, for screens too narrow for the panel
    /// The first steps of a new game. If there are any, they are shown instead of "Last week", which is still empty.
    std::vector<sOfficeGuideStep> guide;
    std::vector<sOfficeCard> cards;
};

/*!
 * \brief The office: what needs the player first, the buildings, last week's money and the state of the empire.
 * \details The view draws itself and handles the mouse and keys; what an action does is up to the screen that filled
 * it in. The screen's own widgets (the buttons in the title row and in the cards) go where HeaderButtons() and
 * CardWidgets() say.
 */
class cOfficeView {
public:
    cOfficeView();
    ~cOfficeView();

    /// The part of the screen that the office fills.
    void SetArea(const SDL_Rect& area);
    const SDL_Rect& Area() const { return m_Area; }
    /// The width the screen's buttons in the title row need, in screen pixels.
    void SetHeaderWidth(int width);

    /// Replaces what is shown. The keyboard selection stays on the same line if there still is one.
    void SetContent(sOfficeContent content);
    const sOfficeContent& Content() const { return m_Content; }

    /// Whether "Last week" is a panel (wide screens) or a card (narrow ones).
    bool FinanceAsPanel() const { return m_FinancePanel; }
    /// The cards in their order on the screen; "Last week" first when it is a card.
    const std::vector<const sOfficeCard*>& Cards() const { return m_Cards; }

    /// The alert that Enter acts on: the one selected with the arrow keys, else the first.
    int Current() const { return m_Current; }
    void SetCurrent(int alert);
    /// Runs the first action of the current alert. False if there is none.
    bool RunCurrent();

    void Draw();

    // input; each returns true if the view used it
    bool MouseDown(int x, int y);
    bool MouseUp(int x, int y);
    void MouseMove(int x, int y);
    bool Wheel(int x, int y, bool down);
    bool Key(const sKeyPress& key);
    bool TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const;

    // the places of things (also for tests); empty if not shown
    SDL_Rect HeaderButtons() const { return m_HeaderButtons; }
    SDL_Rect AttentionRect() const { return m_Attention; }
    SDL_Rect BuildingsRect() const { return m_Buildings; }
    SDL_Rect FinanceRect() const { return m_Finance; }
    SDL_Rect CardRect(int card) const;
    /// The free rows at the bottom of a card for the screen's widgets.
    SDL_Rect CardWidgets(int card) const;
    SDL_Rect AlertRect(int alert) const;
    SDL_Rect ActionRect(int alert, int action) const;
    SDL_Rect BuildingRect(int building) const;
    SDL_Rect CardActionRect(int card, int action) const;
    SDL_Rect KeyRect(int key) const;
    /// A step of the guide, and one of its buttons; empty if the guide is not shown as a panel.
    SDL_Rect GuideStepRect(int step) const;
    SDL_Rect GuideActionRect(int step, int action) const;
    int AlertScroll() const { return m_AlertScroll; }
    int BuildingScroll() const { return m_BuildingScroll; }

private:
    enum class EHit { NONE, ACTION, BUILDING, CARD_ACTION, KEY, GUIDE_ACTION };
    struct sHit {
        EHit what = EHit::NONE;
        int index = -1;
        int sub = -1;
        bool operator==(const sHit& o) const { return what == o.what && index == o.index && sub == o.sub; }
        bool operator!=(const sHit& o) const { return !(*this == o); }
    };

    void layout();
    void layout_cards();
    sHit hit(int x, int y) const;
    void run(const sHit& target);
    void keep_visible(int alert);

    // the parts of the list and table
    int alert_list_top() const;
    int alert_list_bottom() const;
    int alerts_height() const;
    int max_alert_scroll() const;
    int table_rows_top() const;
    int table_rows_bottom() const;
    int max_building_scroll() const;
    std::vector<int> action_widths(const std::vector<sOfficeAction>& actions);
    bool guide_shown() const { return m_FinancePanel && !m_Content.guide.empty() && m_Finance.h > 0; }
    int guide_top() const;
    int guide_row_h() const;

    void draw_title();
    void draw_panel_header(const SDL_Rect& panel, const std::string& icon, const std::string& title, int count,
                           const std::string& hint, bool enter_hint);
    void draw_attention();
    void draw_alert(int index, const SDL_Rect& r);
    void draw_buildings();
    void draw_finance();
    void draw_guide();
    void draw_money_column(const std::vector<sOfficeMoney>& lines, const std::string& title, const SDL_Rect& r,
                           long scale, const sColor& color);
    void draw_card(int index, const sOfficeCard& card, const SDL_Rect& r);
    void draw_scrollbar(const SDL_Rect& track, int scroll, int max_scroll, int content);

    cKitPainter m_Paint;
    sOfficeContent m_Content;
    std::vector<const sOfficeCard*> m_Cards;

    SDL_Rect m_Area{0, 0, 0, 0};
    int m_HeaderWidth = 0;
    bool m_FinancePanel = true;
    SDL_Rect m_HeaderButtons{0, 0, 0, 0};
    SDL_Rect m_Attention{0, 0, 0, 0};
    SDL_Rect m_Buildings{0, 0, 0, 0};
    SDL_Rect m_Finance{0, 0, 0, 0};
    std::vector<SDL_Rect> m_CardRects;
    std::vector<SDL_Rect> m_KeyRects;
    // the buttons of each alert, from the right edge of its row: width of each
    std::vector<std::vector<int>> m_ActionWidths;
    std::vector<std::vector<int>> m_GuideWidths;

    int m_Current = 0;
    int m_AlertScroll = 0;
    int m_BuildingScroll = 0;
    sHit m_Hover;
    sHit m_Pressed;
    int m_HoverAlert = -1;
};

#endif //WM_COFFICEVIEW_H
