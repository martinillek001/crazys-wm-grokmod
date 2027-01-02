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
#include "cSummaryFeed.h"
#include <algorithm>

const char* feed_kind_name(EFeedKind kind) {
    switch (kind) {
        case EFeedKind::BUILDING: return "Buildings";
        case EFeedKind::GIRL:     return "Girls";
        case EFeedKind::GANG:     return "Gangs";
        case EFeedKind::DUNGEON:  return "Dungeon";
        case EFeedKind::RIVAL:    return "Rivals";
        case EFeedKind::TOWN:     return "Town";
    }
    return "";
}

const char* feed_kind_icon(EFeedKind kind) {
    switch (kind) {
        case EFeedKind::BUILDING: return "buildings";
        case EFeedKind::GIRL:     return "girls";
        case EFeedKind::GANG:     return "gangs";
        case EFeedKind::DUNGEON:  return "dungeon";
        case EFeedKind::RIVAL:    return "shield-low";
        case EFeedKind::TOWN:     return "b-mayor";
    }
    return "info";
}

const char* feed_tone_class(EFeedTone tone) {
    switch (tone) {
        case EFeedTone::DANGER:  return "danger";
        case EFeedTone::WARNING: return "warning";
        case EFeedTone::GOOD:    return "gain";
        case EFeedTone::NEUTRAL: break;
    }
    return "plain";
}

EFeedTone sFeedEntry::tone() const {
    EFeedTone worst = EFeedTone::NEUTRAL;
    for (const auto& report : reports) worst = std::max(worst, report.tone);
    return worst;
}

int sFeedEntry::num_tabs() const {
    return groups.empty() ? (int)reports.size() : (int)groups.size();
}

int sFeedEntry::tab_of(int report) const {
    if (report < 0 || report >= (int)reports.size()) return -1;
    if (groups.empty()) return report;
    return std::clamp(reports[report].group, 0, (int)groups.size() - 1);
}

std::pair<int, int> sFeedEntry::tab_range(int tab) const {
    if (groups.empty()) return {tab, tab};
    int first = -1, last = -1;
    for (int i = 0; i < (int)reports.size(); ++i) {
        if (tab_of(i) != tab) continue;
        if (first < 0) first = i;
        last = i;
    }
    return {first, last};
}

const std::string& sFeedEntry::tab_label(int tab) const {
    static const std::string none;
    if (groups.empty()) return tab >= 0 && tab < (int)reports.size() ? reports[tab].label : none;
    return tab >= 0 && tab < (int)groups.size() ? groups[tab].label : none;
}

EFeedTone sFeedEntry::tab_tone(int tab) const {
    EFeedTone worst = EFeedTone::NEUTRAL;
    for (int i = 0; i < (int)reports.size(); ++i) {
        if (tab_of(i) == tab) worst = std::max(worst, reports[i].tone);
    }
    return worst;
}

int sFeedEntry::lead() const {
    EFeedTone worst = tone();
    for (std::size_t i = 0; i < reports.size(); ++i) {
        if (reports[i].tone == worst) return (int)i;
    }
    return 0;
}

void cSummaryFeed::SetContent(std::vector<sFeedSection> sections, std::vector<sFeedEntry> entries, bool reset) {
    const bool had = !reset && m_Selected >= 0;
    const std::uint64_t old_key = had ? m_Entries[m_Selected].key : 0;
    const int old_report = m_Report;

    m_Sections = std::move(sections);
    m_Entries = std::move(entries);
    m_Selected = -1;
    m_Fullscreen = false;
    if (reset) m_Filter = sFeedFilter::all();
    if (m_Filter != sFeedFilter::all() && Count(m_Filter) == 0) m_Filter = sFeedFilter::all();
    rebuild_order();

    if (had) {
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&](const sFeedEntry& e) { return e.key == old_key; });
        if (found != m_Entries.end()) {
            Select(int(found - m_Entries.begin()), std::min(old_report, int(found->reports.size()) - 1));
            return;
        }
    }
    Select(m_Order.empty() ? -1 : m_Order.front());
}

bool cSummaryFeed::Matches(const sFeedFilter& filter, int entry) const {
    const sFeedEntry& e = m_Entries.at(entry);
    switch (filter.type) {
        case sFeedFilter::ALL:       return true;
        case sFeedFilter::IMPORTANT: return e.important();
        case sFeedFilter::KIND:      return (int)e.kind == filter.value;
        case sFeedFilter::SECTION:   return e.section == filter.value;
    }
    return false;
}

int cSummaryFeed::Count(const sFeedFilter& filter) const {
    int count = 0;
    for (std::size_t i = 0; i < m_Entries.size(); ++i) {
        if (Matches(filter, (int)i)) ++count;
    }
    return count;
}

std::vector<sFeedFilter> cSummaryFeed::Filters() const {
    std::vector<sFeedFilter> filters{sFeedFilter::important_only(), sFeedFilter::all()};
    for (int k = 0; k < NUM_FEED_KINDS; ++k) filters.push_back(sFeedFilter::kind((EFeedKind)k));
    for (std::size_t s = 0; s < m_Sections.size(); ++s) {
        if (m_Sections[s].building) filters.push_back(sFeedFilter::section((int)s));
    }
    return filters;
}

void cSummaryFeed::SetFilter(const sFeedFilter& filter) {
    m_Filter = filter;
    rebuild_order();
    if (std::find(m_Order.begin(), m_Order.end(), m_Selected) == m_Order.end()) {
        Select(m_Order.empty() ? -1 : m_Order.front());
    } else {
        notify(false);
    }
}

void cSummaryFeed::StepFilter(int delta) {
    auto filters = Filters();
    auto found = std::find(filters.begin(), filters.end(), m_Filter);
    int index = found == filters.end() ? 1 : (int)(found - filters.begin());
    index = std::clamp(index + delta, 0, (int)filters.size() - 1);
    if (filters[index] != m_Filter) SetFilter(filters[index]);
}

void cSummaryFeed::Select(int entry, int report) {
    if (entry < 0 || entry >= (int)m_Entries.size()) {
        m_Selected = -1;
        m_Report = 0;
    } else {
        m_Selected = entry;
        const int count = (int)m_Entries[entry].reports.size();
        m_Report = report < 0 ? m_Entries[entry].lead() : std::clamp(report, 0, std::max(0, count - 1));
    }
    if (!HasPicture()) m_Fullscreen = false;
    notify(true);
}

void cSummaryFeed::Step(int delta) {
    if (m_Order.empty()) return;
    auto found = std::find(m_Order.begin(), m_Order.end(), m_Selected);
    int pos;
    if (found == m_Order.end()) {
        pos = delta > 0 ? 0 : (int)m_Order.size() - 1;
    } else {
        pos = std::clamp((int)(found - m_Order.begin()) + delta, 0, (int)m_Order.size() - 1);
    }
    if (m_Order[pos] != m_Selected) Select(m_Order[pos]);
}

void cSummaryFeed::StepReport(int delta) {
    if (m_Selected < 0) return;
    const int count = (int)m_Entries[m_Selected].reports.size();
    const int report = std::clamp(m_Report + delta, 0, std::max(0, count - 1));
    if (report != m_Report) Select(m_Selected, report);
}

void cSummaryFeed::StepPage(int delta) {
    if (m_Selected < 0) return;
    const sFeedEntry& entry = m_Entries[m_Selected];
    if (entry.tab_of(m_Report + delta) == entry.tab_of(m_Report)) StepReport(delta);
}

void cSummaryFeed::SelectTab(int tab) {
    if (m_Selected < 0 || m_Entries[m_Selected].tab_of(m_Report) == tab) return;
    const int first = m_Entries[m_Selected].tab_range(tab).first;
    if (first >= 0) Select(m_Selected, first);
}

bool cSummaryFeed::HasPicture() const {
    if (m_Selected < 0) return false;
    const auto& reports = m_Entries[m_Selected].reports;
    return m_Report >= 0 && m_Report < (int)reports.size() && reports[m_Report].picture;
}

void cSummaryFeed::SetFullscreen(bool fullscreen) {
    fullscreen = fullscreen && HasPicture();
    if (fullscreen == m_Fullscreen) return;
    m_Fullscreen = fullscreen;
    notify(false);
}

void cSummaryFeed::rebuild_order() {
    m_Groups.clear();
    // what needs attention first, dangers before warnings
    sGroup important;
    for (int i = 0; i < (int)m_Entries.size(); ++i) {
        if (m_Entries[i].important() && Matches(m_Filter, i)) important.entries.push_back(i);
    }
    std::stable_sort(important.entries.begin(), important.entries.end(), [this](int a, int b) {
        return m_Entries[a].tone() > m_Entries[b].tone();
    });
    if (!important.entries.empty()) m_Groups.push_back(std::move(important));
    for (int s = 0; s < (int)m_Sections.size(); ++s) {
        sGroup group{s, {}};
        for (int i = 0; i < (int)m_Entries.size(); ++i) {
            if (m_Entries[i].section == s && !m_Entries[i].important() && Matches(m_Filter, i)) group.entries.push_back(i);
        }
        if (!group.entries.empty()) m_Groups.push_back(std::move(group));
    }
    m_Order.clear();
    for (const auto& group : m_Groups) m_Order.insert(m_Order.end(), group.entries.begin(), group.entries.end());
}

bool cSummaryFeed::Key(const sKeyPress& key) {
    if (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) return false;
    switch (key.sym) {
        case SDLK_UP: case SDLK_W:      Step(-1); return true;
        case SDLK_DOWN: case SDLK_S:    Step(1); return true;
        case SDLK_LEFT: case SDLK_A:    StepReport(-1); return true;
        case SDLK_RIGHT: case SDLK_D:   StepReport(1); return true;
        default: break;
    }
    if (m_Fullscreen) {
        switch (key.sym) {
            case SDLK_ESCAPE: case SDLK_F: case SDLK_SPACE: case SDLK_RETURN: case SDLK_KP_ENTER:
                SetFullscreen(false);
                return true;
            default:
                return false;
        }
    }
    switch (key.sym) {
        case SDLK_PAGEUP:   Step(-5); return true;
        case SDLK_PAGEDOWN: Step(5); return true;
        case SDLK_HOME:     if (!m_Order.empty()) Select(m_Order.front()); return true;
        case SDLK_END:      if (!m_Order.empty()) Select(m_Order.back()); return true;
        case SDLK_Q:        StepFilter(-1); return true;
        case SDLK_E:        StepFilter(1); return true;
        case SDLK_I:
            SetFilter(m_Filter == sFeedFilter::important_only() ? sFeedFilter::all() : sFeedFilter::important_only());
            return true;
        case SDLK_0: case SDLK_KP_0:
            SetFilter(sFeedFilter::all());
            return true;
        case SDLK_F:
            if (!HasPicture()) return false;
            SetFullscreen(true);
            return true;
        default: break;
    }
    int kind = -1;
    if (key.sym >= SDLK_1 && key.sym < SDLK_1 + NUM_FEED_KINDS) kind = key.sym - SDLK_1;
    if (key.sym >= SDLK_KP_1 && key.sym < SDLK_KP_1 + NUM_FEED_KINDS) kind = key.sym - SDLK_KP_1;
    if (kind >= 0) {
        sFeedFilter filter = sFeedFilter::kind((EFeedKind)kind);
        SetFilter(m_Filter == filter ? sFeedFilter::all() : filter);
        return true;
    }
    return false;
}
