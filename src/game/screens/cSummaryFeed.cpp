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
#include <cctype>
#include <sstream>
#include <SDL_render.h>
#include "interface/CGraphics.h"
#include "interface/cNineSlice.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"

namespace {
    // sizes in kit layout pixels
    constexpr int MARGIN = 24;
    constexpr int GAP = 16;
    constexpr int LEFT_W = 280;
    constexpr int RIGHT_W = 640;
    constexpr int RIGHT_MIN = 480;
    constexpr int CENTER_MIN = 560;
    constexpr int PAD = 24;

    constexpr int FILTER_HEADER_H = 32;
    constexpr int FILTER_H = 36;
    constexpr int HINT_H = 26;

    constexpr int STATS_Y = 72;
    constexpr int STATS_H = 76;
    constexpr int STAT_MAX_W = 200;
    constexpr int LIST_GAP = 18;
    constexpr int SECTION_H = 40;
    constexpr int ROW_H = 64;
    constexpr int ROW_GAP = 8;
    constexpr int ROW_ICON = 20;
    constexpr int ROW_TEXT_X = 52;

    constexpr int TITLE_Y = 50;
    constexpr int CHIP_H = 28;
    constexpr int CHIP_GAP = 8;
    constexpr int IMAGE_MAX_H = 380;
    constexpr int TEXT_MIN_H = 150;    // the report under a large picture keeps at least this much
    constexpr int BUTTON_H = 44;
    constexpr int FOOTER_H = 80;
    constexpr int CONTINUE_W = 180;
    constexpr int CONTINUE_H = 48;

    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor TEXT_200{0xD9, 0xD1, 0xDE};
    const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    const sColor TEXT_500{0x7C, 0x72, 0x86};
    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor RULE{0x2E, 0x27, 0x36};
    const sColor BG_900{0x14, 0x11, 0x1A};
    const sColor ROW_BG{0x1E, 0x19, 0x25};
    const sColor ROW_SELECTED_BG{0x27, 0x21, 0x2E};
    const sColor STATS_BG{0x18, 0x14, 0x1E};
    const sColor IMAGE_BG{0x0E, 0x0C, 0x12};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor WARN{0xEE, 0x8A, 0x3C};
    const sColor INFO{0x6A, 0xA8, 0xE0};

    const char* const ELLIPSIS = "\xE2\x80\xA6";
    const char* const DOT = " \xC2\xB7 ";

    const cTheme& theme() { return window_manager().GetTheme(); }
    int px(int value) { return theme().ui_px(value); }

    bool inside(const SDL_Rect& r, int x, int y) {
        return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    std::string upper(std::string text) {
        for (auto& c : text) c = (char)std::toupper((unsigned char)c);
        return text;
    }

    /// The first line of a report, without the whitespace around it.
    std::string first_line(const std::string& text) {
        std::size_t start = text.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return {};
        std::size_t end = text.find_first_of("\r\n", start);
        std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        std::replace(line.begin(), line.end(), '\t', ' ');
        while (!line.empty() && line.back() == ' ') line.pop_back();
        return line;
    }

    void fill_alpha(const SDL_Rect& r, const sColor& color, std::uint8_t alpha) {
        SDL_Renderer* renderer = window_manager().GetGraphics().GetRenderer();
        SDL_BlendMode mode;
        SDL_GetRenderDrawBlendMode(renderer, &mode);
        Uint8 cr, cg, cb, ca;
        SDL_GetRenderDrawColor(renderer, &cr, &cg, &cb, &ca);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
        SDL_RenderFillRect(renderer, &r);
        SDL_SetRenderDrawColor(renderer, cr, cg, cb, ca);
        SDL_SetRenderDrawBlendMode(renderer, mode);
    }

    void outline(const SDL_Rect& r, const sColor& color, int thickness) {
        CGraphics& gfx = window_manager().GetGraphics();
        gfx.FillRect(SDL_Rect{r.x, r.y, r.w, thickness}, color);
        gfx.FillRect(SDL_Rect{r.x, r.y + r.h - thickness, r.w, thickness}, color);
        gfx.FillRect(SDL_Rect{r.x, r.y, thickness, r.h}, color);
        gfx.FillRect(SDL_Rect{r.x + r.w - thickness, r.y, thickness, r.h}, color);
    }

    /// Restricts drawing to a rectangle while it exists.
    class cClip {
    public:
        explicit cClip(const SDL_Rect& r) : m_Renderer(window_manager().GetGraphics().GetRenderer()) {
            m_Had = SDL_RenderIsClipEnabled(m_Renderer);
            SDL_RenderGetClipRect(m_Renderer, &m_Previous);
            SDL_RenderSetClipRect(m_Renderer, &r);
        }
        ~cClip() { SDL_RenderSetClipRect(m_Renderer, m_Had ? &m_Previous : nullptr); }
    private:
        SDL_Renderer* m_Renderer;
        SDL_Rect m_Previous{0, 0, 0, 0};
        bool m_Had = false;
    };

    std::unique_ptr<cFont> make_font(const std::string& file, int size) {
        auto font = std::make_unique<cFont>(window_manager().GetGraphics().LoadFont(file, px(size)));
        font->SetColor(TEXT_100);
        return font;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The content
// ---------------------------------------------------------------------------------------------------------------------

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

sColor feed_tone_color(EFeedTone tone) {
    switch (tone) {
        case EFeedTone::DANGER:  return LOSS;
        case EFeedTone::WARNING: return WARN;
        case EFeedTone::GOOD:    return GAIN;
        case EFeedTone::NEUTRAL: break;
    }
    return INFO;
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

// ---------------------------------------------------------------------------------------------------------------------
//  Setup
// ---------------------------------------------------------------------------------------------------------------------

struct cSummaryFeed::sFonts {
    std::unique_ptr<cFont> heading;
    std::unique_ptr<cFont> title;
    std::unique_ptr<cFont> note;
    std::unique_ptr<cFont> small_bold;
    std::unique_ptr<cFont> label;
    std::unique_ptr<cFont> value;
    std::unique_ptr<cFont> row_title;
    std::unique_ptr<cFont> row_tag;
    std::unique_ptr<cFont> row_text;
    std::unique_ptr<cFont> row_go;
    std::unique_ptr<cFont> filter;
    std::unique_ptr<cFont> count;
    std::unique_ptr<cFont> chip;
    std::unique_ptr<cFont> body;
    std::unique_ptr<cFont> key;
    std::unique_ptr<cFont> hint;
    std::unique_ptr<cFont> empty;
};

cSummaryFeed::cSummaryFeed() = default;
cSummaryFeed::~cSummaryFeed() = default;

void cSummaryFeed::load() {
    if (m_Fonts) return;
    m_Fonts = std::make_unique<sFonts>();
    const std::string regular = theme().ui_font(EFontWeight::REGULAR);
    const std::string medium = theme().ui_font(EFontWeight::MEDIUM);
    const std::string semibold = theme().ui_font(EFontWeight::SEMIBOLD);
    const std::string bold = theme().ui_font(EFontWeight::BOLD);
    m_Fonts->heading = make_font(theme().heading_font(), 26);
    m_Fonts->title = make_font(theme().heading_font(), 24);
    m_Fonts->note = make_font(regular, 13);
    m_Fonts->small_bold = make_font(bold, 11);
    m_Fonts->label = make_font(medium, 12);
    m_Fonts->value = make_font(semibold, 22);
    m_Fonts->row_title = make_font(semibold, 15);
    m_Fonts->row_tag = make_font(regular, 12);
    m_Fonts->row_text = make_font(regular, 13);
    m_Fonts->row_go = make_font(semibold, 13);
    m_Fonts->filter = make_font(medium, 14);
    m_Fonts->count = make_font(medium, 13);
    m_Fonts->chip = make_font(medium, 13);
    m_Fonts->body = make_font(regular, 15);
    m_Fonts->key = make_font(semibold, 11);
    m_Fonts->hint = make_font(regular, 12);
    m_Fonts->empty = make_font(medium, 16);
}

void cSummaryFeed::SetCallbacks(select_fn on_select, go_fn on_go) {
    m_OnSelect = std::move(on_select);
    m_OnGo = std::move(on_go);
}

void cSummaryFeed::SetArea(const SDL_Rect& area) {
    load();
    m_Area = area;
    layout();
}

void cSummaryFeed::SetContent(std::string heading, std::string note, std::vector<sFeedStat> stats,
                              std::vector<sFeedSection> sections, std::vector<sFeedEntry> entries, bool reset) {
    load();
    std::uint64_t old_key = 0;
    int old_report = 0;
    bool had = m_Selected >= 0 && m_Selected < (int)m_Entries.size();
    if (had) {
        old_key = m_Entries[m_Selected].key;
        old_report = m_Report;
    }

    m_Heading = std::move(heading);
    m_Note = std::move(note);
    m_Stats = std::move(stats);
    m_Sections = std::move(sections);
    m_Entries = std::move(entries);
    m_Selected = -1;
    m_Report = 0;
    m_DetailKey.clear();
    m_Hovered = m_PressedEntry = m_HoverChip = m_PressedChip = m_LastClickEntry = -1;
    m_Fullscreen = false;

    if (reset) {
        m_Filter = sFeedFilter::all();
        m_Scroll = 0;
        had = false;
    }
    if (m_Filter.type == sFeedFilter::SECTION && m_Filter.value >= (int)m_Sections.size()) m_Filter = sFeedFilter::all();
    if (m_Filter != sFeedFilter::all() && Count(m_Filter) == 0) m_Filter = sFeedFilter::all();

    layout();

    int found = -1;
    if (had) {
        for (std::size_t i = 0; i < m_Entries.size(); ++i) {
            if (m_Entries[i].key == old_key) { found = (int)i; break; }
        }
    }
    if (found >= 0) {
        Select(found, std::min(old_report, (int)m_Entries[found].reports.size() - 1));
    } else {
        m_Scroll = 0;
        Select(m_Order.empty() ? -1 : m_Order.front());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Filters and the selection
// ---------------------------------------------------------------------------------------------------------------------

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
    m_Scroll = 0;
    rebuild_order();
    if (std::find(m_Order.begin(), m_Order.end(), m_Selected) == m_Order.end()) {
        Select(m_Order.empty() ? -1 : m_Order.front());
    } else {
        keep_visible(m_Selected);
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
        keep_visible(entry);
    }
    m_TextScroll = 0;
    if (m_Fullscreen && !HasPicture()) m_Fullscreen = false;
    layout_detail();
    notify();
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
    int report = std::clamp(m_Report + delta, 0, std::max(0, count - 1));
    if (report == m_Report) return;
    m_Report = report;
    m_TextScroll = 0;
    if (m_Fullscreen && !HasPicture()) m_Fullscreen = false;
    layout_detail();
    notify();
}

void cSummaryFeed::notify() {
    if (m_OnSelect) m_OnSelect(m_Selected, m_Report);
}

bool cSummaryFeed::HasPicture() const {
    if (m_Selected < 0) return false;
    const auto& reports = m_Entries[m_Selected].reports;
    return m_Report >= 0 && m_Report < (int)reports.size() && reports[m_Report].picture;
}

void cSummaryFeed::SetFullscreen(bool fullscreen) {
    m_Fullscreen = fullscreen && HasPicture();
}

// ---------------------------------------------------------------------------------------------------------------------
//  Layout
// ---------------------------------------------------------------------------------------------------------------------

void cSummaryFeed::layout() {
    if (m_Area.w <= 0 || !m_Fonts) return;
    const int m = px(MARGIN);
    const int g = px(GAP);
    const int inner = m_Area.w - 2 * m;
    int left_w = px(LEFT_W);
    int right_w = px(RIGHT_W);
    int center_w = inner - left_w - right_w - 2 * g;
    if (center_w < px(CENTER_MIN)) {
        right_w = std::max(px(RIGHT_MIN), right_w - (px(CENTER_MIN) - center_w));
        center_w = inner - left_w - right_w - 2 * g;
    }
    const int top = m_Area.y + m;
    const int height = m_Area.h - 2 * m;
    m_Left = {m_Area.x + m, top, left_w, height};
    m_Center = {m_Left.x + left_w + g, top, center_w, height};
    m_Right = {m_Center.x + center_w + g, top, right_w, height};

    // the filters
    m_FilterLines.clear();
    int y = m_Left.y + px(12);
    const int fx = m_Left.x + px(8);
    const int fw = m_Left.w - px(16);
    auto header = [&](const char* text) {
        sFilterLine line;
        line.header = true;
        line.text = text;
        line.rect = {fx, y, fw, px(FILTER_HEADER_H)};
        m_FilterLines.push_back(line);
        y += px(FILTER_HEADER_H);
    };
    auto item = [&](const sFeedFilter& filter) {
        sFilterLine line;
        line.filter = filter;
        line.rect = {fx, y, fw, px(FILTER_H)};
        m_FilterLines.push_back(line);
        y += px(FILTER_H);
    };
    header("SHOW");
    item(sFeedFilter::important_only());
    item(sFeedFilter::all());
    y += px(8);
    header("BY TYPE");
    for (int k = 0; k < NUM_FEED_KINDS; ++k) item(sFeedFilter::kind((EFeedKind)k));
    bool buildings = std::any_of(m_Sections.begin(), m_Sections.end(), [](const sFeedSection& s) { return s.building; });
    if (buildings) {
        y += px(8);
        header("BY BUILDING");
        for (std::size_t s = 0; s < m_Sections.size(); ++s) {
            if (m_Sections[s].building) item(sFeedFilter::section((int)s));
        }
    }

    // the numbers at the top of the feed
    m_StatRects.clear();
    if (!m_Stats.empty()) {
        SDL_Rect box{m_Center.x + px(PAD), m_Center.y + px(STATS_Y), m_Center.w - 2 * px(PAD), px(STATS_H)};
        int w = std::min(px(STAT_MAX_W), box.w / (int)m_Stats.size());
        for (std::size_t i = 0; i < m_Stats.size(); ++i) {
            m_StatRects.push_back(SDL_Rect{box.x + (int)i * w, box.y, w, box.h});
        }
    }

    rebuild_order();
    if (m_Selected >= 0) keep_visible(m_Selected);
    layout_detail();
}

void cSummaryFeed::rebuild_order() {
    m_Order.clear();
    m_Lines.clear();
    int y = 0;
    auto add_header = [&](int section) {
        if (!m_Lines.empty()) y += px(6);
        m_Lines.push_back(sLine{true, section, y, px(SECTION_H)});
        y += px(SECTION_H);
    };
    auto add_row = [&](int entry) {
        m_Lines.push_back(sLine{false, entry, y, px(ROW_H)});
        m_Order.push_back(entry);
        y += px(ROW_H) + px(ROW_GAP);
    };

    // what needs attention first, dangers before warnings
    std::vector<int> important;
    for (std::size_t i = 0; i < m_Entries.size(); ++i) {
        if (m_Entries[i].important() && Matches(m_Filter, (int)i)) important.push_back((int)i);
    }
    std::stable_sort(important.begin(), important.end(), [this](int a, int b) {
        return m_Entries[a].tone() > m_Entries[b].tone();
    });
    if (!important.empty()) {
        add_header(-1);
        for (int entry : important) add_row(entry);
    }
    if (m_Filter.type != sFeedFilter::IMPORTANT) {
        for (std::size_t s = 0; s < m_Sections.size(); ++s) {
            bool any = false;
            for (std::size_t i = 0; i < m_Entries.size(); ++i) {
                const sFeedEntry& e = m_Entries[i];
                if (e.section != (int)s || e.important() || !Matches(m_Filter, (int)i)) continue;
                if (!any) add_header((int)s);
                any = true;
                add_row((int)i);
            }
        }
    }
    m_Scroll = std::clamp(m_Scroll, 0, max_scroll());
}

void cSummaryFeed::layout_detail() {
    m_Chips.clear();
    m_ImageBox = {0, 0, 0, 0};
    m_TextRect = {0, 0, 0, 0};
    if (m_Right.w <= 0 || !m_Fonts) return;
    const SDL_Rect& r = m_Right;
    const int x = r.x + px(PAD);
    const int w = r.w - 2 * px(PAD);
    const SDL_Rect row = ButtonRow();
    if (m_Selected < 0) return;
    const sFeedEntry& entry = m_Entries[m_Selected];

    int y = r.y + px(TITLE_Y) + m_Fonts->title->GetFontLineSkip() + px(4);
    if (!entry.tag.empty()) y += m_Fonts->note->GetFontLineSkip() + px(2);
    y += px(12);
    m_PagerPrev = m_PagerNext = m_PagerRow = {0, 0, 0, 0};
    const int tabs = entry.num_tabs();
    if (tabs > 1 || entry.reports.size() > 1) {
        int cx = x;
        for (int t = 0; t < tabs; ++t) {
            int tw = 0, th = 0;
            m_Fonts->chip->GetSize(entry.tab_label(t), tw, th);
            const auto range = entry.tab_range(t);
            const int pages = range.first < 0 ? 0 : range.second - range.first + 1;
            int count_w = 0;
            if (pages > 1) {
                m_Fonts->count->GetSize(std::to_string(pages), count_w, th);
                count_w += px(8);
            }
            int cw = px(12) + px(8) + px(8) + tw + count_w + px(14);
            if (cx > x && cx + cw > x + w) {
                cx = x;
                y += px(CHIP_H) + px(CHIP_GAP);
            }
            m_Chips.push_back(SDL_Rect{cx, y, cw, px(CHIP_H)});
            cx += cw + px(CHIP_GAP);
        }
        y += px(CHIP_H) + px(12);
        // the pages of the current tab
        const auto range = entry.tab_range(entry.tab_of(m_Report));
        if (range.first >= 0 && range.second > range.first) {
            const int h = px(CHIP_H);
            m_PagerRow = {x, y, w, h};
            m_PagerPrev = {x, y, h, h};
            m_PagerNext = {x + h + px(4) + px(64) + px(4), y, h, h};
            y += h + px(12);
        } else {
            y += px(4);
        }
    }
    if (HasPicture()) {
        // as large as it can be, with room for a few lines of the report under it
        const int room = row.y - px(16) - y - px(18) - px(TEXT_MIN_H);
        int h = std::min(px(IMAGE_MAX_H), (r.h * 2) / 5);
        h = std::max(h, std::min(room, w * 3 / 4));
        h = std::max(0, std::min(h, room));
        m_ImageBox = {x, y, w, h};
        y += h + px(18);
    }
    m_TextRect = {x, y, w, std::max(0, row.y - px(16) - y)};
}

SDL_Rect cSummaryFeed::ImageRect() const {
    if (!HasPicture()) return {0, 0, 0, 0};
    if (m_Fullscreen) {
        return {m_Area.x + px(MARGIN), m_Area.y + px(64), m_Area.w - 2 * px(MARGIN), m_Area.h - px(64) - px(72)};
    }
    return {m_ImageBox.x + px(1), m_ImageBox.y + px(1), m_ImageBox.w - 2 * px(1), m_ImageBox.h - 2 * px(1)};
}

SDL_Rect cSummaryFeed::ButtonRow() const {
    if (m_Right.w <= 0) return {0, 0, 0, 0};
    const int footer = m_Right.y + m_Right.h - px(FOOTER_H);
    return {m_Right.x + px(PAD), footer - px(16) - px(BUTTON_H), m_Right.w - 2 * px(PAD), px(BUTTON_H)};
}

SDL_Rect cSummaryFeed::ContinueRect() const {
    if (m_Right.w <= 0) return {0, 0, 0, 0};
    const int footer = m_Right.y + m_Right.h - px(FOOTER_H);
    const int right = m_Right.x + m_Right.w - px(PAD) - px(64);
    return {right - px(CONTINUE_W), footer + (px(FOOTER_H) - px(CONTINUE_H)) / 2, px(CONTINUE_W), px(CONTINUE_H)};
}

int cSummaryFeed::list_top() const {
    return m_Center.y + (m_Stats.empty() ? px(STATS_Y) : px(STATS_Y) + px(STATS_H) + px(LIST_GAP));
}

int cSummaryFeed::list_bottom() const {
    return m_Center.y + m_Center.h - px(16);
}

int cSummaryFeed::content_height() const {
    if (m_Lines.empty()) return 0;
    return m_Lines.back().y + m_Lines.back().h;
}

int cSummaryFeed::max_scroll() const {
    return std::max(0, content_height() - (list_bottom() - list_top()));
}

void cSummaryFeed::keep_visible(int entry) {
    const int room = list_bottom() - list_top();
    for (std::size_t i = 0; i < m_Lines.size(); ++i) {
        const sLine& line = m_Lines[i];
        if (line.header || line.index != entry) continue;
        // show the heading above the first entry of a group as well
        int top = line.y;
        if (i > 0 && m_Lines[i - 1].header) top = m_Lines[i - 1].y;
        if (top < m_Scroll) m_Scroll = top;
        else if (line.y + line.h > m_Scroll + room) m_Scroll = line.y + line.h - room;
        break;
    }
    m_Scroll = std::clamp(m_Scroll, 0, max_scroll());
}

int cSummaryFeed::row_y(int entry) const {
    for (const auto& line : m_Lines) {
        if (!line.header && line.index == entry) return line.y;
    }
    return -1;
}

SDL_Rect cSummaryFeed::RowRect(int entry) const {
    int y = row_y(entry);
    if (y < 0) return {0, 0, 0, 0};
    SDL_Rect r{m_Center.x + px(PAD), list_top() + y - m_Scroll, m_Center.w - 2 * px(PAD), px(ROW_H)};
    // only the part that can be seen
    const int top = std::max(r.y, list_top());
    const int bottom = std::min(r.y + r.h, list_bottom());
    if (bottom <= top) return {0, 0, 0, 0};
    if (top != r.y || bottom != r.y + r.h) return {r.x, top, r.w, bottom - top};
    return r;
}

SDL_Rect cSummaryFeed::GoRect(int entry) const {
    if (entry < 0 || entry >= (int)m_Entries.size() || !m_Entries[entry].can_go) return {0, 0, 0, 0};
    int y = row_y(entry);
    if (y < 0) return {0, 0, 0, 0};
    const int row_top = list_top() + y - m_Scroll;
    SDL_Rect r{m_Center.x + m_Center.w - px(PAD) - px(12) - px(96), row_top + (px(ROW_H) - px(32)) / 2, px(96), px(32)};
    if (r.y < list_top() || r.y + r.h > list_bottom()) return {0, 0, 0, 0};
    return r;
}

SDL_Rect cSummaryFeed::FilterRect(const sFeedFilter& filter) const {
    for (const auto& line : m_FilterLines) {
        if (!line.header && line.filter == filter) return line.rect;
    }
    return {0, 0, 0, 0};
}

SDL_Rect cSummaryFeed::ChipRect(int tab) const {
    if (tab < 0 || tab >= (int)m_Chips.size()) return {0, 0, 0, 0};
    return m_Chips[tab];
}

SDL_Rect cSummaryFeed::PagerRect(int direction) const {
    return direction < 0 ? m_PagerPrev : m_PagerNext;
}

int cSummaryFeed::line_at(int x, int y) const {
    if (x < m_Center.x + px(PAD) || x >= m_Center.x + m_Center.w - px(PAD)) return -1;
    if (y < list_top() || y >= list_bottom()) return -1;
    const int at = y - list_top() + m_Scroll;
    for (const auto& line : m_Lines) {
        if (!line.header && at >= line.y && at < line.y + line.h) return line.index;
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Drawing
// ---------------------------------------------------------------------------------------------------------------------

cSurface& cSummaryFeed::text(const std::string& value, cFont& font, const sColor& color) {
    std::ostringstream key;
    key << &font << '/' << (int)color.r << ',' << (int)color.g << ',' << (int)color.b << '/' << value;
    auto found = m_TextCache.find(key.str());
    if (found != m_TextCache.end()) return found->second;
    font.SetColor(color);
    cSurface& surface = m_TextCache[key.str()];
    if (!value.empty()) surface = font.RenderText(value);
    return surface;
}

const std::string& cSummaryFeed::fit(const std::string& value, cFont& font, int width) {
    std::ostringstream key;
    key << &font << '/' << width << '/' << value;
    auto found = m_FitCache.find(key.str());
    if (found != m_FitCache.end()) return found->second;
    std::string& result = m_FitCache[key.str()];
    int w = 0, h = 0;
    font.GetSize(value, w, h);
    if (w <= width || value.empty()) {
        result = value;
        return result;
    }
    // the longest start that fits with the ellipsis, cut between whole UTF-8 characters
    std::size_t lo = 0;
    std::size_t hi = value.size();
    while (lo < hi) {
        std::size_t mid = (lo + hi + 1) / 2;
        while (mid > 0 && mid < value.size() && ((unsigned char)value[mid] & 0xC0) == 0x80) --mid;
        if (mid <= lo) { hi = lo; break; }
        font.GetSize(value.substr(0, mid) + ELLIPSIS, w, h);
        if (w <= width) lo = mid; else hi = mid - 1;
    }
    std::string start = value.substr(0, lo);
    while (!start.empty() && start.back() == ' ') start.pop_back();
    result = start + ELLIPSIS;
    return result;
}

void cSummaryFeed::draw_panel(const SDL_Rect& r) {
    cUIKit& kit = window_manager().GetUIKit();
    if (const cNineSlice& panel = kit.get("panel")) panel.Draw(r.x, r.y, r.w, r.h, theme().ui_scale());
    else window_manager().GetGraphics().FillRect(r, BG_900);
}

void cSummaryFeed::draw_key(const std::string& key, int x, int y, int& width) {
    cUIKit& kit = window_manager().GetUIKit();
    cSurface& label = text(key, *m_Fonts->key, TEXT_200);
    const int h = px(20);
    width = std::max(h, label ? label.GetWidth() + px(10) : h);
    if (const cNineSlice& chip = kit.get("input_normal")) chip.Draw(x, y, width, h, theme().ui_scale());
    if (label) label.DrawSurface(x + (width - label.GetWidth()) / 2, y + (h - label.GetHeight()) / 2);
}

void cSummaryFeed::Draw() {
    if (!m_Fonts || m_Area.w <= 0) return;
    // the caches are only cleared here, so that no surface drawn this frame goes away
    if (m_TextCache.size() > 800) m_TextCache.clear();
    if (m_FitCache.size() > 800) m_FitCache.clear();
    draw_left();
    draw_center();
    draw_right();
}

void cSummaryFeed::draw_left() {
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    draw_panel(m_Left);

    const int hints_top = m_Left.y + m_Left.h - px(16) - 3 * px(HINT_H);
    {
    cClip clip(SDL_Rect{m_Left.x, m_Left.y, m_Left.w, hints_top - px(8) - m_Left.y});
    for (std::size_t i = 0; i < m_FilterLines.size(); ++i) {
        const sFilterLine& line = m_FilterLines[i];
        const SDL_Rect& r = line.rect;
        if (line.header) {
            cSurface& label = text(line.text, *m_Fonts->small_bold, TEXT_300);
            if (label) label.DrawSurface(r.x + px(12), r.y + r.h - px(9) - label.GetHeight());
            continue;
        }
        const bool selected = line.filter == m_Filter;
        const bool hovered = (int)i == m_HoverFilter;
        if (selected) {
            if (const cNineSlice& image = kit.get("row_selected")) image.Draw(r.x, r.y, r.w, r.h, scale);
        } else if (hovered) {
            if (const cNineSlice& image = kit.get("row_hover")) image.Draw(r.x, r.y, r.w, r.h, scale);
        }
        const int count = Count(line.filter);
        std::string name;
        std::string icon;
        sColor icon_color = selected ? BRASS : TEXT_300;
        switch (line.filter.type) {
            case sFeedFilter::IMPORTANT:
                name = "Important";
                icon = "warning";
                if (count > 0) icon_color = LOSS;
                break;
            case sFeedFilter::ALL:
                name = "All events";
                icon = "list";
                break;
            case sFeedFilter::KIND:
                name = feed_kind_name((EFeedKind)line.filter.value);
                icon = feed_kind_icon((EFeedKind)line.filter.value);
                break;
            case sFeedFilter::SECTION:
                name = m_Sections[line.filter.value].title;
                icon = m_Sections[line.filter.value].icon;
                break;
        }
        const int mid = r.y + r.h / 2;
        const int size = px(16);
        if (count == 0 && !selected) icon_color = TEXT_500;
        if (const cSurface& symbol = kit.icon(icon)) symbol.DrawTinted(r.x + px(14), mid - size / 2, size, size, icon_color);
        cSurface& number = text(std::to_string(count), *m_Fonts->count, count == 0 ? TEXT_500 : TEXT_300);
        int number_x = r.x + r.w - px(12) - (number ? number.GetWidth() : 0);
        if (number) number.DrawSurface(number_x, mid - number.GetHeight() / 2);
        const sColor color = selected ? BRASS : (count == 0 ? TEXT_500 : TEXT_100);
        const int text_x = r.x + px(42);
        cSurface& label = text(fit(name, *m_Fonts->filter, number_x - px(10) - text_x), *m_Fonts->filter, color);
        if (label) label.DrawSurface(text_x, mid - label.GetHeight() / 2);
    }
    }

    // the keys
    struct sHint { std::vector<std::string> keys; const char* joiner; const char* text; };
    const sHint hints[] = {
        {{"1", "6"}, "\xE2\x80\x93", "filter by type"},
        {{"I"}, "", "important only"},
        {{"Q", "E"}, "/", "previous / next filter"},
    };
    int y = hints_top;
    for (const auto& hint : hints) {
        int x = m_Left.x + px(20);
        for (std::size_t k = 0; k < hint.keys.size(); ++k) {
            if (k > 0) {
                cSurface& joiner = text(hint.joiner, *m_Fonts->hint, TEXT_300);
                if (joiner) {
                    joiner.DrawSurface(x + px(3), y + (px(20) - joiner.GetHeight()) / 2);
                    x += joiner.GetWidth() + px(6);
                }
            }
            int w = 0;
            draw_key(hint.keys[k], x, y, w);
            x += w;
        }
        cSurface& label = text(hint.text, *m_Fonts->hint, TEXT_300);
        if (label) label.DrawSurface(x + px(8), y + (px(20) - label.GetHeight()) / 2);
        y += px(HINT_H);
    }
}

void cSummaryFeed::draw_center() {
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const SDL_Rect& c = m_Center;
    draw_panel(c);

    // the title
    const int x = c.x + px(PAD);
    cSurface& heading = text(m_Heading, *m_Fonts->heading, TEXT_100);
    const int heading_y = c.y + px(20);
    int after = x;
    if (heading) {
        heading.DrawSurface(x, heading_y);
        after = x + heading.GetWidth() + px(14);
    }
    const int line_bottom = heading_y + (heading ? heading.GetHeight() : px(32));
    cSurface& note = text(m_Note, *m_Fonts->note, TEXT_300);
    if (note) note.DrawSurface(after, line_bottom - note.GetHeight() - px(5));
    cSurface& back = text("back", *m_Fonts->note, TEXT_300);
    if (back) {
        int bx = c.x + c.w - px(PAD) - back.GetWidth();
        back.DrawSurface(bx, line_bottom - back.GetHeight() - px(5));
        int w = 0;
        cSurface& esc = text("Esc", *m_Fonts->key, TEXT_200);
        int key_w = std::max(px(20), esc ? esc.GetWidth() + px(10) : px(20));
        draw_key("Esc", bx - px(8) - key_w, line_bottom - px(20) - px(4), w);
    }

    // the numbers of the week
    if (!m_StatRects.empty()) {
        SDL_Rect box{c.x + px(PAD), c.y + px(STATS_Y), c.w - 2 * px(PAD), px(STATS_H)};
        gfx.FillRect(box, STATS_BG);
        outline(box, RULE, std::max(1, px(1)));
        for (std::size_t i = 0; i < m_Stats.size() && i < m_StatRects.size(); ++i) {
            const SDL_Rect& r = m_StatRects[i];
            const int sx = r.x + px(20);
            cSurface& label = text(m_Stats[i].label, *m_Fonts->label, TEXT_300);
            if (label) label.DrawSurface(sx, r.y + px(14));
            cSurface& value = text(fit(m_Stats[i].value, *m_Fonts->value, r.w - px(28)), *m_Fonts->value, m_Stats[i].color);
            if (value) value.DrawSurface(sx, r.y + px(32));
        }
    }

    // the feed
    const int top = list_top();
    const int bottom = list_bottom();
    const SDL_Rect list{c.x, top, c.w, bottom - top};
    {
        cClip clip(list);
        for (const auto& line : m_Lines) {
            const int y = top + line.y - m_Scroll;
            if (y + line.h < top || y > bottom) continue;
            const SDL_Rect r{x, y, c.w - 2 * px(PAD), line.h};
            if (line.header) {
                const bool important = line.index < 0;
                const std::string title = important ? "IMPORTANT" : upper(m_Sections[line.index].title);
                const std::string icon = important ? "warning" : m_Sections[line.index].icon;
                const sColor color = important ? LOSS : TEXT_300;
                const int mid = r.y + r.h / 2 + px(4);
                const int size = px(14);
                if (const cSurface& symbol = kit.icon(icon)) {
                    symbol.DrawTinted(r.x + px(2), mid - size / 2, size, size, important ? LOSS : BRASS);
                }
                cSurface& label = text(title, *m_Fonts->small_bold, color);
                int rule_x = r.x + px(24);
                if (label) {
                    label.DrawSurface(r.x + px(24), mid - label.GetHeight() / 2);
                    rule_x += label.GetWidth() + px(12);
                }
                if (rule_x < r.x + r.w) gfx.FillRect(SDL_Rect{rule_x, mid, r.x + r.w - rule_x, std::max(1, px(1))}, RULE);
                continue;
            }
            const sFeedEntry& entry = m_Entries[line.index];
            draw_row(entry, line.index, r, !(entry.important()));
        }

        if (m_Lines.empty()) {
            std::string title = m_Entries.empty() ? "Nothing to report yet" : "Nothing here this week";
            std::string body = m_Entries.empty() ? "What happens in a week shows up here after Next Week."
                                                 : "Choose another filter on the left.";
            cSurface& a = text(title, *m_Fonts->empty, TEXT_200);
            cSurface& b = text(body, *m_Fonts->note, TEXT_300);
            int y = top + px(48);
            if (a) { a.DrawSurface(c.x + (c.w - a.GetWidth()) / 2, y); y += a.GetHeight() + px(6); }
            if (b) b.DrawSurface(c.x + (c.w - b.GetWidth()) / 2, y);
        }
    }

    // a scrollbar when the feed is longer than the panel
    const int room = bottom - top;
    const int content = content_height();
    if (content > room && room > 0) {
        const int bar_w = px(6);
        const int bar_x = c.x + c.w - px(PAD) / 2 - bar_w / 2;
        int thumb_h = std::max(px(32), room * room / content);
        int thumb_y = top + (room - thumb_h) * m_Scroll / std::max(1, max_scroll());
        if (const cNineSlice& track = kit.get("scroll_track")) track.Draw(bar_x, top, bar_w, room, scale);
        if (const cNineSlice& thumb = kit.get("scroll_thumb_normal")) thumb.Draw(bar_x, thumb_y, bar_w, thumb_h, scale);
    }
}

void cSummaryFeed::draw_row(const sFeedEntry& entry, int index, const SDL_Rect& r, bool in_section) {
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const bool selected = index == m_Selected;
    const bool hovered = index == m_Hovered;
    const EFeedTone tone = entry.tone();
    const sColor tone_color = feed_tone_color(tone);
    const int lead = entry.lead();
    const sFeedReport* report = entry.reports.empty() ? nullptr : &entry.reports[lead];

    gfx.FillRect(r, selected ? ROW_SELECTED_BG : ROW_BG);
    if (hovered && !selected) {
        if (const cNineSlice& hover = kit.get("row_hover")) hover.Draw(r.x, r.y, r.w, r.h, scale);
    }
    gfx.FillRect(SDL_Rect{r.x, r.y, px(3), r.h}, tone_color);
    if (selected) outline(r, BRASS, std::max(1, px(1)));

    const int mid = r.y + r.h / 2;
    const int size = px(ROW_ICON);
    const std::string icon = report && !report->icon.empty() ? report->icon : feed_kind_icon(entry.kind);
    if (const cSurface& symbol = kit.icon(icon)) symbol.DrawTinted(r.x + px(18), mid - size / 2, size, size, tone_color);

    // on the right: how many reports, and Go to
    int right = r.x + r.w - px(12);
    SDL_Rect go = GoRect(index);
    if (entry.can_go) {
        const bool go_hot = hovered && m_HoverGo;
        if (go_hot) {
            if (const cNineSlice& hover = kit.get("btn_ghost_hover_s")) hover.Draw(go.x, go.y, go.w, go.h, scale);
        }
        const sColor color = go_hot ? BRASS : (selected || hovered ? TEXT_100 : TEXT_300);
        cSurface& label = text(entry.go_label, *m_Fonts->row_go, color);
        const int chevron = px(14);
        if (label) {
            int lx = right - px(10) - label.GetWidth();
            label.DrawSurface(lx, mid - label.GetHeight() / 2);
            if (const cSurface& arrow = kit.icon("chevron-right")) {
                arrow.DrawTinted(lx - px(4) - chevron, mid - chevron / 2, chevron, chevron, color);
            }
        }
        right = r.x + r.w - px(12) - px(96) - px(8);
    }
    if (entry.reports.size() > 1) {
        cSurface& count = text(std::to_string(entry.reports.size()) + " reports", *m_Fonts->row_tag, TEXT_300);
        if (count) {
            count.DrawSurface(right - count.GetWidth(), mid - count.GetHeight() / 2);
            right -= count.GetWidth() + px(16);
        }
    }

    // the title, a note, and the first line of the report
    const int tx = r.x + px(ROW_TEXT_X);
    const int width = right - tx;
    cSurface& title = text(fit(entry.title, *m_Fonts->row_title, width), *m_Fonts->row_title, TEXT_100);
    const int title_y = r.y + px(11);
    int after = tx;
    if (title) {
        title.DrawSurface(tx, title_y);
        after = tx + title.GetWidth() + px(8);
    }
    std::string tag = entry.tag;
    if (!in_section && entry.section >= 0 && entry.section < (int)m_Sections.size() &&
        m_Sections[entry.section].title != entry.title) {
        tag = m_Sections[entry.section].title + (tag.empty() ? "" : DOT + tag);
    }
    if (!tag.empty() && right - after > px(40)) {
        cSurface& note = text(fit(tag, *m_Fonts->row_tag, right - after), *m_Fonts->row_tag, TEXT_300);
        if (note && title) note.DrawSurface(after, title_y + title.GetHeight() - note.GetHeight() - px(1));
    }
    if (report) {
        std::string line = first_line(report->text);
        std::string preview = entry.reports.size() > 1 || entry.kind != EFeedKind::BUILDING
                              ? report->label + (line.empty() ? "" : DOT + line) : line;
        if (preview.empty()) preview = report->label;
        cSurface& body = text(fit(preview, *m_Fonts->row_text, width), *m_Fonts->row_text, TEXT_200);
        if (body) body.DrawSurface(tx, r.y + px(36));
    }
}

void cSummaryFeed::draw_right() {
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const SDL_Rect& r = m_Right;
    draw_panel(r);
    const int x = r.x + px(PAD);
    const int w = r.w - 2 * px(PAD);

    // the footer: the keys on the left; the screen's Continue button and its key on the right
    const int footer = r.y + r.h - px(FOOTER_H);
    gfx.FillRect(SDL_Rect{x, footer, w, std::max(1, px(1))}, RULE);
    {
        const SDL_Rect cont = ContinueRect();
        int kw = 0;
        draw_key("Enter", cont.x + cont.w + px(10), cont.y + (cont.h - px(20)) / 2, kw);
        int hx = x;
        const int hy = cont.y + (cont.h - px(20)) / 2;
        auto hint = [&](const std::string& key, const std::string& label) {
            int width = 0;
            draw_key(key, hx, hy, width);
            hx += width + px(8);
            cSurface& t = text(label, *m_Fonts->hint, TEXT_300);
            if (t) {
                t.DrawSurface(hx, hy + (px(20) - t.GetHeight()) / 2);
                hx += t.GetWidth() + px(18);
            }
        };
        if (m_Selected >= 0 && m_Entries[m_Selected].can_go) hint("Space", "go to");
        if (m_Selected >= 0 && m_Entries[m_Selected].reports.size() > 1) hint("A / D", "reports");
        if (HasPicture()) hint("F", "picture");
    }

    if (m_Selected < 0) {
        cSurface& note = text(m_Entries.empty() ? "Nothing to read yet." : "Select an entry to read it.",
                              *m_Fonts->note, TEXT_300);
        if (note) note.DrawSurface(r.x + (r.w - note.GetWidth()) / 2, r.y + r.h / 3);
        return;
    }
    const sFeedEntry& entry = m_Entries[m_Selected];
    const sFeedReport* report = entry.reports.empty() ? nullptr : &entry.reports[m_Report];

    // what it is about, and the keys to move on
    const EFeedTone tone = entry.tone();
    std::string kicker = entry.section >= 0 && entry.section < (int)m_Sections.size()
                         ? m_Sections[entry.section].title : feed_kind_name(entry.kind);
    if (entry.important()) kicker = "Important" + std::string(DOT) + kicker;
    const sColor kicker_color = entry.important() ? feed_tone_color(tone) : TEXT_300;
    int kx = x;
    const int ky = r.y + px(22);
    if (entry.important()) {
        if (const cSurface& symbol = kit.icon("warning")) {
            const int size = px(16);
            symbol.DrawTinted(kx, ky, size, size, kicker_color);
            kx += size + px(8);
        }
    }
    cSurface& kicker_text = text(fit(upper(kicker), *m_Fonts->small_bold, w - px(200)), *m_Fonts->small_bold, kicker_color);
    if (kicker_text) kicker_text.DrawSurface(kx, ky + (px(16) - kicker_text.GetHeight()) / 2);
    {
        cSurface& label = text("previous / next", *m_Fonts->hint, TEXT_300);
        int lx = x + w - (label ? label.GetWidth() : 0);
        if (label) label.DrawSurface(lx, ky + (px(16) - label.GetHeight()) / 2);
        const int key = px(20);
        int arrows_x = lx - px(8) - 2 * key - px(4);
        for (int i = 0; i < 2; ++i) {
            SDL_Rect k{arrows_x + i * (key + px(4)), ky - px(2), key, key};
            if (const cNineSlice& chip = kit.get("input_normal")) chip.Draw(k.x, k.y, k.w, k.h, scale);
            if (const cSurface& arrow = kit.icon(i == 0 ? "arrow-up" : "arrow-down")) {
                const int size = px(12);
                arrow.DrawTinted(k.x + (k.w - size) / 2, k.y + (k.h - size) / 2, size, size, TEXT_200);
            }
        }
    }

    // the title and its note
    int y = r.y + px(TITLE_Y);
    cSurface& title = text(fit(entry.title, *m_Fonts->title, w), *m_Fonts->title, TEXT_100);
    if (title) title.DrawSurface(x, y);
    y += m_Fonts->title->GetFontLineSkip() + px(4);
    if (!entry.tag.empty()) {
        cSurface& tag = text(fit(entry.tag, *m_Fonts->note, w), *m_Fonts->note, TEXT_300);
        if (tag) tag.DrawSurface(x, y);
    }

    // one tab per group of reports, with how many it has
    const int current_tab = entry.tab_of(m_Report);
    for (int t = 0; t < (int)m_Chips.size() && t < entry.num_tabs(); ++t) {
        const SDL_Rect& c = m_Chips[t];
        const bool current = t == current_tab;
        const bool hovered = t == m_HoverChip;
        const char* look = current ? "segment_active" : (hovered ? "segment_hover" : "input_normal");
        if (const cNineSlice& chip = kit.get(look)) chip.Draw(c.x, c.y, c.w, c.h, scale);
        else gfx.FillRect(c, current ? ROW_SELECTED_BG : ROW_BG);
        const int dot = px(8);
        gfx.FillRect(SDL_Rect{c.x + px(12), c.y + (c.h - dot) / 2, dot, dot}, feed_tone_color(entry.tab_tone(t)));
        cSurface& label = text(entry.tab_label(t), *m_Fonts->chip, current ? TEXT_100 : TEXT_300);
        int lx = c.x + px(12) + dot + px(8);
        if (label) {
            label.DrawSurface(lx, c.y + (c.h - label.GetHeight()) / 2);
            lx += label.GetWidth() + px(8);
        }
        const auto range = entry.tab_range(t);
        if (range.first >= 0 && range.second > range.first) {
            cSurface& count = text(std::to_string(range.second - range.first + 1), *m_Fonts->count, TEXT_500);
            if (count) count.DrawSurface(lx, c.y + (c.h - count.GetHeight()) / 2);
        }
    }

    // the pages of the current tab: previous, "2 of 7", next, and what this page is
    if (m_PagerRow.w > 0 && report) {
        const auto range = entry.tab_range(current_tab);
        const int page = m_Report - range.first + 1;
        const int pages = range.second - range.first + 1;
        for (int d : {-1, 1}) {
            const SDL_Rect& b = d < 0 ? m_PagerPrev : m_PagerNext;
            const bool enabled = d < 0 ? m_Report > range.first : m_Report < range.second;
            const bool hovered = enabled && m_HoverPager == d;
            if (enabled) {
                if (const cNineSlice& chip = kit.get(hovered ? "segment_hover" : "input_normal")) chip.Draw(b.x, b.y, b.w, b.h, scale);
            } else {
                outline(b, RULE, std::max(1, px(1)));
            }
            if (const cSurface& arrow = kit.icon(d < 0 ? "chevron-left" : "chevron-right")) {
                const int size = px(14);
                arrow.DrawTinted(b.x + (b.w - size) / 2, b.y + (b.h - size) / 2, size, size, enabled ? TEXT_100 : TEXT_500);
            }
        }
        const std::string count = std::to_string(page) + " of " + std::to_string(pages);
        cSurface& number = text(count, *m_Fonts->count, TEXT_200);
        const int mid_x = m_PagerPrev.x + m_PagerPrev.w + (m_PagerNext.x - m_PagerPrev.x - m_PagerPrev.w) / 2;
        if (number) number.DrawSurface(mid_x - number.GetWidth() / 2, m_PagerRow.y + (m_PagerRow.h - number.GetHeight()) / 2);
        const std::string& what = report->sublabel.empty() ? report->label : report->sublabel;
        const int wx = m_PagerNext.x + m_PagerNext.w + px(14);
        cSurface& sub = text(fit(what, *m_Fonts->chip, m_PagerRow.x + m_PagerRow.w - wx), *m_Fonts->chip,
                             report->tone >= EFeedTone::WARNING ? feed_tone_color(report->tone) : TEXT_100);
        if (sub) sub.DrawSurface(wx, m_PagerRow.y + (m_PagerRow.h - sub.GetHeight()) / 2);
    }

    // the picture box; the screen draws the picture into it
    if (m_ImageBox.w > 0) {
        gfx.FillRect(m_ImageBox, IMAGE_BG);
        outline(m_ImageBox, RULE, std::max(1, px(1)));
        if (!m_PictureNote.empty()) {
            cSurface& note = text(m_PictureNote, *m_Fonts->note, TEXT_500);
            if (note) {
                note.DrawSurface(m_ImageBox.x + (m_ImageBox.w - note.GetWidth()) / 2,
                                 m_ImageBox.y + (m_ImageBox.h - note.GetHeight()) / 2);
            }
        }
    }

    // the whole report
    if (report && m_TextRect.w > 0 && m_TextRect.h > 0) {
        std::ostringstream key;
        key << m_Selected << '/' << m_Report << '/' << m_TextRect.w << '/' << report->text;
        if (key.str() != m_DetailKey) {
            m_DetailKey = key.str();
            m_Fonts->body->SetColor(TEXT_200);
            m_Detail = report->text.empty() ? cSurface{} : m_Fonts->body->RenderMultilineText(report->text, m_TextRect.w);
        }
        if (m_Detail) {
            const int max = std::max(0, m_Detail.GetHeight() - m_TextRect.h);
            m_TextScroll = std::clamp(m_TextScroll, 0, max);
            SDL_Rect src{0, m_TextScroll, std::min(m_Detail.GetWidth(), m_TextRect.w),
                         std::min(m_TextRect.h, m_Detail.GetHeight() - m_TextScroll)};
            m_Detail.DrawSurface(m_TextRect.x, m_TextRect.y, &src);
            if (max > 0) {
                const int bar_w = px(4);
                const int bar_x = m_TextRect.x + m_TextRect.w + px(PAD) / 2 - bar_w / 2;
                const int room = m_TextRect.h;
                int thumb_h = std::max(px(24), room * room / m_Detail.GetHeight());
                int thumb_y = m_TextRect.y + (room - thumb_h) * m_TextScroll / max;
                if (const cNineSlice& track = kit.get("scroll_track")) track.Draw(bar_x, m_TextRect.y, bar_w, room, scale);
                if (const cNineSlice& thumb = kit.get("scroll_thumb_normal")) thumb.Draw(bar_x, thumb_y, bar_w, thumb_h, scale);
            }
        }
    }
}

void cSummaryFeed::DrawBackdrop() {
    if (!m_Fullscreen) return;
    fill_alpha(m_Area, BG_900, 240);
}

void cSummaryFeed::DrawOverlay() {
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    if (m_Fullscreen && m_Selected >= 0) {
        // what the picture is about, at the top
        const sFeedEntry& entry = m_Entries[m_Selected];
        std::string title = entry.title;
        const int tab = entry.tab_of(m_Report);
        const std::string& tab_label = entry.tab_label(tab);
        if (!tab_label.empty() && tab_label != title) {
            title += DOT + tab_label;
            const auto range = entry.tab_range(tab);
            if (range.first >= 0 && range.second > range.first) {
                const sFeedReport& report = entry.reports[m_Report];
                if (!report.sublabel.empty()) title += DOT + report.sublabel;
                title += DOT + std::to_string(m_Report - range.first + 1) + " of " +
                         std::to_string(range.second - range.first + 1);
            }
        } else if (entry.section >= 0 && entry.section < (int)m_Sections.size()) {
            title = m_Sections[entry.section].title + DOT + title;
        }
        cSurface& heading = text(title, *m_Fonts->title, TEXT_100);
        if (heading) heading.DrawSurface(m_Area.x + (m_Area.w - heading.GetWidth()) / 2, m_Area.y + px(18));

        // and how to get back, at the bottom
        cSurface& hint = text("Click anywhere or press Esc to close" + std::string(DOT) + "A / D: previous / next report",
                              *m_Fonts->note, TEXT_200);
        if (hint) {
            const int w = hint.GetWidth() + px(40);
            const int h = px(36);
            const int px_ = m_Area.x + (m_Area.w - w) / 2;
            const int py = m_Area.y + m_Area.h - px(24) - h;
            if (const cNineSlice& pill = kit.get("field_pill")) pill.Draw(px_, py, w, h, scale);
            hint.DrawSurface(px_ + px(20), py + (h - hint.GetHeight()) / 2);
        }
        return;
    }
    // the hint on the picture in the detail pane
    if (m_ImageBox.w > 0 && m_PictureNote.empty()) {
        const bool hot = m_HoverImage;
        cSurface& label = text("Click for full screen", *m_Fonts->hint, hot ? TEXT_100 : TEXT_300);
        if (label) {
            const int icon = px(14);
            const int w = label.GetWidth() + icon + px(28);
            const int h = px(26);
            const int lx = m_ImageBox.x + m_ImageBox.w - px(10) - w;
            const int ly = m_ImageBox.y + m_ImageBox.h - px(10) - h;
            if (const cNineSlice& pill = kit.get("field_pill")) pill.Draw(lx, ly, w, h, scale);
            if (const cSurface& eye = kit.icon("eye")) eye.DrawTinted(lx + px(10), ly + (h - icon) / 2, icon, icon, hot ? BRASS : TEXT_300);
            label.DrawSurface(lx + px(10) + icon + px(8), ly + (h - label.GetHeight()) / 2);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------------------------------------------------

void cSummaryFeed::MouseMove(int x, int y) {
    m_HoverFilter = -1;
    m_Hovered = -1;
    m_HoverGo = false;
    m_HoverChip = -1;
    m_HoverPager = 0;
    m_HoverImage = false;
    if (m_Fullscreen) return;
    for (std::size_t i = 0; i < m_FilterLines.size(); ++i) {
        if (!m_FilterLines[i].header && inside(m_FilterLines[i].rect, x, y)) m_HoverFilter = (int)i;
    }
    m_Hovered = line_at(x, y);
    if (m_Hovered >= 0) m_HoverGo = inside(GoRect(m_Hovered), x, y);
    for (std::size_t i = 0; i < m_Chips.size(); ++i) {
        if (inside(m_Chips[i], x, y)) m_HoverChip = (int)i;
    }
    m_HoverPager = inside(m_PagerPrev, x, y) ? -1 : inside(m_PagerNext, x, y) ? 1 : 0;
    m_HoverImage = HasPicture() && inside(m_ImageBox, x, y);
}

bool cSummaryFeed::MouseDown(int x, int y, std::uint32_t now) {
    m_PressedFilter = m_PressedEntry = m_PressedChip = -1;
    m_PressedGo = m_PressedImage = false;
    if (m_Fullscreen) {
        m_PressedImage = true;
        return true;
    }
    MouseMove(x, y);
    m_PressedFilter = m_HoverFilter;
    m_PressedEntry = m_Hovered;
    m_PressedGo = m_HoverGo;
    m_PressedChip = m_HoverChip;
    m_PressedPager = m_HoverPager;
    m_PressedImage = m_HoverImage;
    return m_PressedFilter >= 0 || m_PressedEntry >= 0 || m_PressedChip >= 0 || m_PressedPager != 0 || m_PressedImage;
}

bool cSummaryFeed::MouseUp(int x, int y, std::uint32_t now) {
    if (m_Fullscreen) {
        bool pressed = m_PressedImage;
        m_PressedImage = false;
        if (pressed) {
            m_Fullscreen = false;
            MouseMove(x, y);
        }
        return true;
    }
    MouseMove(x, y);
    const int filter = m_PressedFilter;
    const int entry = m_PressedEntry;
    const bool go = m_PressedGo;
    const int chip = m_PressedChip;
    const int pager = m_PressedPager;
    const bool image = m_PressedImage;
    m_PressedPager = 0;
    m_PressedFilter = m_PressedEntry = m_PressedChip = -1;
    m_PressedGo = m_PressedImage = false;

    if (filter >= 0 && filter == m_HoverFilter) {
        SetFilter(m_FilterLines[filter].filter);
        return true;
    }
    if (entry >= 0 && entry == m_Hovered) {
        if (go && m_HoverGo) {
            if (entry != m_Selected) Select(entry);
            m_LastClickEntry = -1;
            if (m_OnGo) m_OnGo(entry);
            return true;
        }
        const bool twice = entry == m_LastClickEntry && now - m_LastClickTime <= DOUBLE_CLICK;
        if (entry != m_Selected) Select(entry);
        if (twice) {
            m_LastClickEntry = -1;
            if (m_Entries[entry].can_go && m_OnGo) m_OnGo(entry);
        } else {
            m_LastClickEntry = entry;
            m_LastClickTime = now;
        }
        return true;
    }
    if (chip >= 0 && chip == m_HoverChip && m_Selected >= 0) {
        // a tab opens on its first report, or stays where it is
        const sFeedEntry& e = m_Entries[m_Selected];
        if (e.tab_of(m_Report) != chip) {
            const auto range = e.tab_range(chip);
            if (range.first >= 0) StepReport(range.first - m_Report);
        }
        return true;
    }
    if (pager != 0 && pager == m_HoverPager && m_Selected >= 0) {
        const sFeedEntry& e = m_Entries[m_Selected];
        const auto range = e.tab_range(e.tab_of(m_Report));
        const int next = m_Report + pager;
        if (next >= range.first && next <= range.second) StepReport(pager);
        return true;
    }
    if (image && m_HoverImage) {
        SetFullscreen(true);
        return true;
    }
    return entry >= 0 || filter >= 0 || chip >= 0 || pager != 0 || image;
}

bool cSummaryFeed::Wheel(int x, int y, bool down) {
    if (m_Fullscreen) return true;
    const int dir = down ? 1 : -1;
    if (x >= m_Center.x && x < m_Center.x + m_Center.w && y >= list_top() && y < list_bottom()) {
        m_Scroll = std::clamp(m_Scroll + dir * 2 * (px(ROW_H) + px(ROW_GAP)), 0, max_scroll());
        MouseMove(x, y);
        return true;
    }
    if (inside(m_TextRect, x, y) || (inside(m_Right, x, y) && m_TextRect.w > 0)) {
        m_TextScroll = std::max(0, m_TextScroll + dir * 3 * m_Fonts->body->GetFontLineSkip());
        if (m_Detail) m_TextScroll = std::min(m_TextScroll, std::max(0, m_Detail.GetHeight() - m_TextRect.h));
        return true;
    }
    return false;
}

bool cSummaryFeed::Key(const SDL_Keysym& key) {
    if (key.mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)) return false;
    switch (key.sym) {
        case SDLK_UP: case SDLK_w:      Step(-1); return true;
        case SDLK_DOWN: case SDLK_s:    Step(1); return true;
        case SDLK_LEFT: case SDLK_a:    StepReport(-1); return true;
        case SDLK_RIGHT: case SDLK_d:   StepReport(1); return true;
        default: break;
    }
    if (m_Fullscreen) {
        switch (key.sym) {
            case SDLK_ESCAPE: case SDLK_f: case SDLK_SPACE: case SDLK_RETURN: case SDLK_KP_ENTER:
                m_Fullscreen = false;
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
        case SDLK_q:        StepFilter(-1); return true;
        case SDLK_e:        StepFilter(1); return true;
        case SDLK_i:
            SetFilter(m_Filter == sFeedFilter::important_only() ? sFeedFilter::all() : sFeedFilter::important_only());
            return true;
        case SDLK_0: case SDLK_KP_0:
            SetFilter(sFeedFilter::all());
            return true;
        case SDLK_f:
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

bool cSummaryFeed::TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const {
    if (m_Fullscreen) return false;
    for (std::size_t i = 0; i < m_StatRects.size() && i < m_Stats.size(); ++i) {
        if (inside(m_StatRects[i], x, y) && !m_Stats[i].tooltip.empty()) {
            key = &m_Stats[i];
            content.title = m_Stats[i].label;
            content.body = m_Stats[i].tooltip;
            content.shortcut.clear();
            return true;
        }
    }
    for (const auto& line : m_FilterLines) {
        if (line.header || !inside(line.rect, x, y)) continue;
        key = &line;
        content.shortcut.clear();
        switch (line.filter.type) {
            case sFeedFilter::IMPORTANT:
                content.title = "Important only";
                content.body = "Warnings and dangers: what needs you this week.";
                content.shortcut = "I";
                break;
            case sFeedFilter::ALL:
                content.title = "All events";
                content.body = "Everything that happened this week, what needs you first.";
                content.shortcut = "0";
                break;
            case sFeedFilter::KIND:
                content.title = std::string("Only ") + feed_kind_name((EFeedKind)line.filter.value);
                content.body = "Press the key again to see all events.";
                content.shortcut = std::to_string(line.filter.value + 1);
                break;
            case sFeedFilter::SECTION:
                content.title = "Only " + m_Sections[line.filter.value].title;
                content.body = "The building's own reports and those of the girls who work there.";
                break;
        }
        return true;
    }
    for (std::size_t i = 0; i < m_Chips.size(); ++i) {
        if (!inside(m_Chips[i], x, y) || m_Selected < 0) continue;
        key = &m_Chips[i];
        const sFeedEntry& e = m_Entries[m_Selected];
        const auto range = e.tab_range((int)i);
        const int pages = range.first < 0 ? 0 : range.second - range.first + 1;
        content.title = e.tab_label((int)i);
        content.body = pages > 1 ? std::to_string(pages) + " reports, each with its own picture. A and D go through "
                                   "all the reports of the week."
                                 : "A and D go through all the reports of the week.";
        content.shortcut.clear();
        return true;
    }
    for (int d : {-1, 1}) {
        const SDL_Rect& b = d < 0 ? m_PagerPrev : m_PagerNext;
        if (!inside(b, x, y)) continue;
        key = &b;
        content.title = d < 0 ? "Previous report" : "Next report";
        content.body = "The reports of this tab, one by one.";
        content.shortcut = d < 0 ? "A" : "D";
        return true;
    }
    if (HasPicture() && inside(m_ImageBox, x, y)) {
        key = &m_ImageBox;
        content.title = "See the picture on the whole screen";
        content.body = "Click again or press Esc to come back.";
        content.shortcut = "F";
        return true;
    }
    return false;
}
