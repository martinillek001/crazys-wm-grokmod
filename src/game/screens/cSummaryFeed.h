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
#include <string>
#include <utility>
#include <vector>
#include "interface/KeyPress.h"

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
/// The class of a tone in summary.rml, e.g. "danger".
const char* feed_tone_class(EFeedTone tone);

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
 * \brief The events of a week, which of them are shown, and which one is chosen.
 * \details It knows nothing of how this looks: cScreenTurnSummary shows it with the document summary.rml, and hears
 * about every change through the callback.
 */
class cSummaryFeed {
public:
    /// `chosen`: another entry or report is chosen now, so that there is another picture.
    using change_fn = std::function<void(bool chosen)>;
    /// Entries that are shown together. `section` is -1 for those that need attention, which come first.
    struct sGroup { int section = -1; std::vector<int> entries; };

    void OnChange(change_fn on_change) { m_OnChange = std::move(on_change); }

    /*!
     * Replaces the events. The filter stays if it still matches something, and the selection stays on the entry with
     * the same key; with `reset`, both start over (e.g. for a new week).
     */
    void SetContent(std::vector<sFeedSection> sections, std::vector<sFeedEntry> entries, bool reset);

    const std::vector<sFeedEntry>& entries() const { return m_Entries; }
    const std::vector<sFeedSection>& sections() const { return m_Sections; }

    const sFeedFilter& filter() const { return m_Filter; }
    void SetFilter(const sFeedFilter& filter);
    /// Moves to the previous (-1) or next filter.
    void StepFilter(int delta);
    /// All filters, in their order.
    std::vector<sFeedFilter> Filters() const;
    /// How many entries a filter shows.
    int Count(const sFeedFilter& filter) const;
    bool Matches(const sFeedFilter& filter, int entry) const;
    /// The entries that are shown now, in their order.
    const std::vector<int>& Visible() const { return m_Order; }
    const std::vector<sGroup>& Groups() const { return m_Groups; }

    int Selected() const { return m_Selected; }
    int SelectedReport() const { return m_Report; }
    /// Selects an entry and one of its reports (its lead report if -1).
    void Select(int entry, int report = -1);
    /// Moves the selection by `delta` lines.
    void Step(int delta);
    /// Shows the previous or next report of the selected entry.
    void StepReport(int delta);
    /// As StepReport, but stays in the tab.
    void StepPage(int delta);
    /// Shows the first report of a tab, unless one of them is shown already.
    void SelectTab(int tab);

    /// Whether the selected report has a picture, and whether it is shown on the whole screen.
    bool HasPicture() const;
    bool IsFullscreen() const { return m_Fullscreen; }
    void SetFullscreen(bool fullscreen);

    /// Returns true if the key was for the feed.
    bool Key(const sKeyPress& key);

private:
    void rebuild_order();
    void notify(bool chosen) { if (m_OnChange) m_OnChange(chosen); }

    std::vector<sFeedSection> m_Sections;
    std::vector<sFeedEntry> m_Entries;
    sFeedFilter m_Filter;
    std::vector<sGroup> m_Groups;
    std::vector<int> m_Order;
    int m_Selected = -1;
    int m_Report = 0;
    bool m_Fullscreen = false;
    change_fn m_OnChange;
};

#endif //WM_CSUMMARYFEED_H
