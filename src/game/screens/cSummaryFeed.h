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
#ifndef WM_CSUMMARYFEED_H
#define WM_CSUMMARYFEED_H

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "interface/KeyPress.h"
#include <SDL3/SDL_rect.h>
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/sColor.h"

struct sTooltipContent;

// ---------------------------------------------------------------------------------------------------------------------
//  What the feed shows. The week summary screen fills it in from the game's events; the feed only shows it.
// ---------------------------------------------------------------------------------------------------------------------

/// Who an entry is about. The order is the order of the "By type" filters and their keys 1 to 5.
enum class EFeedKind { BUILDING, GIRL, GANG, DUNGEON, RIVAL, TOWN };
constexpr int NUM_FEED_KINDS = 6;
/// "Buildings", "Girls", ...
const char* feed_kind_name(EFeedKind kind);
/// The kit icon of a kind, e.g. "girls".
const char* feed_kind_icon(EFeedKind kind);

/// How good or bad a report is. Warnings and dangers need the player's attention.
enum class EFeedTone { NEUTRAL, GOOD, WARNING, DANGER };
sColor feed_tone_color(EFeedTone tone);

/// One report of the week: one event of the game, e.g. one customer of a girl's night shift.
struct sFeedReport {
    std::string label;          ///< e.g. "Night shift", "Refused to work"
    std::string icon;           ///< kit icon
    std::string text;           ///< the whole report
    EFeedTone tone = EFeedTone::NEUTRAL;
    bool picture = false;       ///< whether the screen shows a picture with it
    int group = -1;             ///< the group of reports it belongs to (see sFeedEntry::groups); -1: its own
    std::string sublabel;       ///< what this one is within its group, e.g. "Oral" or "Pay"
};

/// Reports that belong together, e.g. all the customers of a night shift. They are one tab of the detail pane, and
/// its pages.
struct sFeedGroup {
    std::string label;          ///< e.g. "Night shift"
    std::string icon;
};

/// A line of the feed: a building's report, or a girl, gang or dungeon girl with all their reports of the week.
struct sFeedEntry {
    EFeedKind kind = EFeedKind::BUILDING;
    int section = 0;            ///< index into the sections
    std::string title;          ///< e.g. the girl's name
    std::string tag;            ///< a short note after the title, e.g. the girl's jobs
    std::vector<sFeedReport> reports;   ///< the reports of a group follow each other
    std::vector<sFeedGroup> groups;     ///< empty: each report is a tab of its own
    bool can_go = true;         ///< whether "Go to" leads somewhere
    std::string go_label = "Go to";
    std::uint64_t key = 0;      ///< identifies the subject, so that the selection survives a rebuild

    /// The worst tone of its reports.
    EFeedTone tone() const;
    /// How many tabs the detail pane shows: one per group.
    int num_tabs() const;
    /// The tab of a report.
    int tab_of(int report) const;
    /// The first and the last report of a tab.
    std::pair<int, int> tab_range(int tab) const;
    /// The label of a tab: the group's, or the report's own.
    const std::string& tab_label(int tab) const;
    /// The worst tone of a tab.
    EFeedTone tab_tone(int tab) const;
    /// The report that the line shows: the first one with the worst tone.
    int lead() const;
    bool important() const { return tone() >= EFeedTone::WARNING; }
};

/// A group of entries in the feed, e.g. a building and its girls.
struct sFeedSection {
    std::string title;
    std::string icon;
    bool building = false;      ///< listed under "By building"
};

/// A number in the strip at the top of the feed.
struct sFeedStat {
    std::string label;
    std::string value;
    sColor color{0xF2, 0xEC, 0xE4};
    std::string tooltip;
};

/// Which entries the feed shows.
struct sFeedFilter {
    enum EType { ALL, IMPORTANT, KIND, SECTION };
    EType type = ALL;
    int value = 0;              ///< the kind or the section

    static sFeedFilter all() { return {}; }
    static sFeedFilter important_only() { return {IMPORTANT, 0}; }
    static sFeedFilter kind(EFeedKind k) { return {KIND, (int)k}; }
    static sFeedFilter section(int s) { return {SECTION, s}; }
    bool operator==(const sFeedFilter& o) const { return type == o.type && (type < KIND || value == o.value); }
    bool operator!=(const sFeedFilter& o) const { return !(*this == o); }
};

/*!
 * \brief The week summary: filters on the left, the events of the week in the middle, the selected one on the right.
 * \details The feed draws itself and handles the mouse and keys. Things that need the game (pictures, the buttons
 * that open a girl or a building) stay with the screen: it hears about the selection through the select callback,
 * and puts its picture and buttons where ImageRect() and ButtonRow() say.
 */
class cSummaryFeed {
public:
    using select_fn = std::function<void(int entry, int report)>;
    using go_fn = std::function<void(int entry)>;

    /// Two clicks on the same line within this time open it.
    static constexpr std::uint32_t DOUBLE_CLICK = 400;

    cSummaryFeed();
    ~cSummaryFeed();

    void SetCallbacks(select_fn on_select, go_fn on_go);
    /// The part of the screen that the feed fills.
    void SetArea(const SDL_Rect& area);
    const SDL_Rect& Area() const { return m_Area; }

    /*!
     * Replaces what the feed shows. The filter stays if it still matches something, and the selection stays on the
     * entry with the same key; with `reset`, both start over (e.g. for a new week).
     */
    void SetContent(std::string heading, std::string note, std::vector<sFeedStat> stats,
                    std::vector<sFeedSection> sections, std::vector<sFeedEntry> entries, bool reset);

    const std::vector<sFeedEntry>& entries() const { return m_Entries; }
    const std::vector<sFeedSection>& sections() const { return m_Sections; }

    // what is shown
    const sFeedFilter& filter() const { return m_Filter; }
    void SetFilter(const sFeedFilter& filter);
    /// Moves to the previous (-1) or next filter of the list on the left.
    void StepFilter(int delta);
    /// The filters on the left, in their order.
    std::vector<sFeedFilter> Filters() const;
    /// How many entries a filter shows.
    int Count(const sFeedFilter& filter) const;
    bool Matches(const sFeedFilter& filter, int entry) const;
    /// The entries that the feed shows now, in their order.
    const std::vector<int>& Visible() const { return m_Order; }

    int Selected() const { return m_Selected; }
    int SelectedReport() const { return m_Report; }
    /// Selects an entry and one of its reports (its lead report if -1), and scrolls it into view.
    void Select(int entry, int report = -1);
    /// Moves the selection by `delta` lines of the feed.
    void Step(int delta);
    /// Shows the previous or next report of the selected entry.
    void StepReport(int delta);

    // the picture
    bool IsFullscreen() const { return m_Fullscreen; }
    void SetFullscreen(bool fullscreen);
    /// Whether the selected report has a picture.
    bool HasPicture() const;
    /// A note in the middle of the picture box, e.g. when no picture was found. Empty for none.
    void SetPictureNote(std::string note) { m_PictureNote = std::move(note); }
    /// Where the screen puts the picture: in the detail pane, or over everything when it is on the whole screen.
    /// Empty if the selected report has none.
    SDL_Rect ImageRect() const;
    /// The row at the bottom of the detail pane where the screen puts its buttons.
    SDL_Rect ButtonRow() const;
    /// Where the screen puts its Continue button.
    SDL_Rect ContinueRect() const;

    /// Draws the panels and the feed. Call it before the widgets of the screen.
    void Draw();
    /// Draws what goes above the widgets: the dark backdrop and the hint of the picture on the whole screen.
    void DrawBackdrop();
    void DrawOverlay();

    // input; each returns true if the feed used it
    bool MouseDown(int x, int y, std::uint32_t now);
    bool MouseUp(int x, int y, std::uint32_t now);
    void MouseMove(int x, int y);
    bool Wheel(int x, int y, bool down);
    bool Key(const sKeyPress& key);
    bool TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const;

    // the places of things on the screen (also for tests); empty if not shown
    SDL_Rect LeftRect() const { return m_Left; }
    SDL_Rect CenterRect() const { return m_Center; }
    SDL_Rect RightRect() const { return m_Right; }
    SDL_Rect FilterRect(const sFeedFilter& filter) const;
    SDL_Rect RowRect(int entry) const;
    SDL_Rect GoRect(int entry) const;
    /// The tab of a group of reports (one per group); the pager below it when the group has more than one.
    SDL_Rect ChipRect(int tab) const;
    SDL_Rect PagerRect(int direction) const;
    SDL_Rect TextRect() const { return m_TextRect; }
    int Scroll() const { return m_Scroll; }
    int TextScroll() const { return m_TextScroll; }

private:
    struct sFonts;
    struct sLine {
        bool header = false;
        int index = 0;          ///< header: the section (-1 for "Important"); row: the entry
        int y = 0;              ///< from the top of the list
        int h = 0;
    };
    struct sFilterLine {
        bool header = false;
        std::string text;
        sFeedFilter filter;
        SDL_Rect rect{0, 0, 0, 0};
    };

    void load();
    void layout();
    void rebuild_order();
    void layout_detail();
    void keep_visible(int entry);
    void notify();
    int list_top() const;
    int list_bottom() const;
    int content_height() const;
    int max_scroll() const;
    int line_at(int x, int y) const;
    int row_y(int entry) const;
    cSurface& text(const std::string& value, cFont& font, const sColor& color);
    /// The text cut to `width` pixels, with "..." at the end if it had to be cut.
    const std::string& fit(const std::string& value, cFont& font, int width);
    void draw_panel(const SDL_Rect& r);
    void draw_key(const std::string& key, int x, int y, int& width);
    void draw_left();
    void draw_center();
    void draw_row(const sFeedEntry& entry, int index, const SDL_Rect& r, bool in_section);
    void draw_right();
    int chips_height(int width) const;

    std::unique_ptr<sFonts> m_Fonts;
    std::map<std::string, cSurface> m_TextCache;
    std::map<std::string, std::string> m_FitCache;

    SDL_Rect m_Area{0, 0, 0, 0};
    SDL_Rect m_Left{0, 0, 0, 0};
    SDL_Rect m_Center{0, 0, 0, 0};
    SDL_Rect m_Right{0, 0, 0, 0};
    SDL_Rect m_ImageBox{0, 0, 0, 0};
    SDL_Rect m_TextRect{0, 0, 0, 0};
    std::vector<SDL_Rect> m_Chips;
    SDL_Rect m_PagerPrev{0, 0, 0, 0};
    SDL_Rect m_PagerNext{0, 0, 0, 0};
    SDL_Rect m_PagerRow{0, 0, 0, 0};

    std::string m_Heading;
    std::string m_Note;
    std::vector<sFeedStat> m_Stats;
    std::vector<SDL_Rect> m_StatRects;
    std::vector<sFeedSection> m_Sections;
    std::vector<sFeedEntry> m_Entries;
    std::vector<sFilterLine> m_FilterLines;

    sFeedFilter m_Filter;
    std::vector<int> m_Order;
    std::vector<sLine> m_Lines;
    int m_Selected = -1;
    int m_Report = 0;
    int m_Scroll = 0;
    int m_TextScroll = 0;
    bool m_Fullscreen = false;
    std::string m_PictureNote;

    // the whole text of the selected report, wrapped
    cSurface m_Detail;
    std::string m_DetailKey;

    // the mouse
    int m_Hovered = -1;             ///< entry under the mouse
    bool m_HoverGo = false;
    int m_HoverFilter = -1;
    int m_HoverChip = -1;
    int m_HoverPager = 0;
    bool m_HoverImage = false;
    int m_PressedEntry = -1;
    bool m_PressedGo = false;
    int m_PressedFilter = -1;
    int m_PressedChip = -1;
    int m_PressedPager = 0;
    bool m_PressedImage = false;
    int m_LastClickEntry = -1;
    std::uint32_t m_LastClickTime = 0;

    select_fn m_OnSelect;
    go_fn m_OnGo;
};

#endif //WM_CSUMMARYFEED_H
