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

#include "cJobPicker.h"
#include <algorithm>
#include <cctype>
#include <variant>
#include "ArenaKit.h"
#include "Gladiators.h"
#include "League.h"
#include "Races.h"
#include "Stable.h"
#include "IGame.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "character/pregnancy.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "interface/CGraphics.h"
#include "interface/cNineSlice.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"

namespace {
    // sizes in kit layout pixels (1920 x 1080)
    constexpr int WIDTH = 640;
    constexpr int LIST_W = 330;
    constexpr int MIN_H = 420;
    constexpr int MAX_H = 560;
    constexpr int EDGE = 8;             // space to the edges of the screen
    constexpr int PAD = 14;
    constexpr int SEARCH_H = 40;
    constexpr int SEARCH_GAP = 10;
    constexpr int HEADING_H = 30;
    constexpr int ROW_H = 34;
    constexpr int FOOTER_H = 40;
    constexpr int BADGE = 20;
    constexpr int BIG_BADGE = 28;
    constexpr int PANE_GAP = 16;
    constexpr int INFO_VALUE_X = 112;
    constexpr int DESCRIPTION_LINES = 6;
    constexpr int BEST_FIT = 4;

    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor WARNING{0xEE, 0x8A, 0x3C};
    const sColor BG_900{0x14, 0x11, 0x1A};
    const sColor RULE{0x2E, 0x27, 0x36};

    std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }

    std::string upper(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::toupper(c); });
        return text;
    }

    std::string short_name(const sGirl& girl) {
        return girl.FirstName().empty() ? girl.FullName() : girl.FirstName();
    }

    bool shift_allows(const sJobInfo& info, bool night) {
        return !(info.Shift == EJobShift::DAY && night) && !(info.Shift == EJobShift::NIGHT && !night);
    }

    const cTheme& theme() { return window_manager().GetTheme(); }
    int px(int value) { return theme().ui_px(value); }

    std::unique_ptr<cFont> make_font(EFontWeight weight, int size, const sColor& color) {
        auto font = std::make_unique<cFont>(window_manager().GetGraphics().LoadFont(theme().ui_font(weight), px(size)));
        font->SetColor(color);
        return font;
    }

    cSurface render(cFont& font, const std::string& text, const sColor& color) {
        if (text.empty()) return {};
        font.SetColor(color);
        return font.RenderText(text);
    }
}

sJobRating job_rating(const sGirl& girl, JOBS job) {
    FormattedCellData data = girl.GetJobRating(job);
    sJobRating result;
    result.letter = data.fmt_;
    if (const int* value = std::get_if<int>(&data.val_)) {
        result.rank = *value;
    } else {
        // "Incomparable" has only its letter
        if (result.letter.empty()) {
            const std::string* text = std::get_if<std::string>(&data.val_);
            result.letter = (text && !text->empty()) ? *text : "I";
        }
        result.rank = 6;
    }
    return result;
}

sColor job_rating_color(const std::string& letter) {
    if (letter == "I") return BRASS;
    if (letter == "S") return {0x4C, 0xBF, 0x82};
    if (letter == "A") return {0x8C, 0xC5, 0x6A};
    if (letter == "B") return {0x3F, 0xB8, 0xA8};
    if (letter == "C") return {0xA4, 0x9B, 0xB0};
    if (letter == "D") return WARNING;
    if (letter == "E") return LOSS;
    return {0x5A, 0x51, 0x62};
}

std::vector<sJobPickerRow> make_job_picker_rows(const std::vector<EJobFilter>& groups,
                                                const std::vector<sGirl*>& girls, cBuilding& building,
                                                bool night, const std::string& search) {
    auto& jobs = g_Game->job_manager();
    const std::string needle = lower(search);

    auto make_row = [&](JOBS job, EJobFilter group) {
        sJobPickerRow row;
        row.job = job;
        row.group = group;
        row.text = jobs.get_job_name(job);
        if (girls.size() == 1) row.rating = job_rating(*girls.front(), job).letter;
        row.here = building.num_girls_on_job(job, night);
        row.current = !girls.empty() && std::all_of(girls.begin(), girls.end(),
                                                    [&](const sGirl* girl) { return girl->get_job(night) == job; });

        bool any_valid = girls.empty();
        const IGenericJob* data = jobs.get_job(job);
        for (sGirl* girl : girls) {
            auto check = data->IsJobValid(*girl, night);
            if (check) {
                any_valid = true;
            } else if (row.reason.empty()) {
                row.reason = girl->Interpolate(check.Reason);
            }
        }
        if (jobs.get_job_info(job).Singleton) {
            // only one girl of the building may have it in each shift
            const sGirl* holder = building.girls().get_first_girl([&](const sGirl& girl) {
                return girl.get_job(night) == job &&
                       std::find(girls.begin(), girls.end(), &girl) == girls.end();
            });
            if (holder) {
                row.holder = short_name(*holder);
                any_valid = false;
                row.reason = "Only one girl can be " + row.text + " here, and " + row.holder + " is.";
            }
        }
        row.locked = !any_valid;
        if (!row.locked && std::any_of(girls.begin(), girls.end(), [](sGirl* girl) { return may_get_pregnant(*girl); })) {
            row.pregnancy = pregnancy_risk(jobs.get_job_info(job), building);
        }
        return row;
    };

    auto usable = [&](JOBS job) {
        if (jobs.get_job_name(job).empty() || !jobs.get_job(job)) return false;
        return shift_allows(jobs.get_job_info(job), night);
    };

    std::vector<sJobPickerRow> rows;
    if (girls.size() == 1 && needle.empty()) {
        // her best jobs first
        std::vector<std::pair<sJobPickerRow, int>> best;
        for (EJobFilter group : groups) {
            for (JOBS job : jobs.get_filter(group).Contents) {
                if (!usable(job)) continue;
                if (std::any_of(best.begin(), best.end(), [&](auto& entry) { return entry.first.job == job; })) continue;
                auto row = make_row(job, group);
                int rank = job_rating(*girls.front(), job).rank;
                if (!row.locked && rank >= 2) best.emplace_back(std::move(row), rank);
            }
        }
        std::stable_sort(best.begin(), best.end(), [](auto& a, auto& b) { return a.second > b.second; });
        if (!best.empty()) {
            sJobPickerRow heading;
            heading.heading = true;
            heading.text = "Best fit for " + short_name(*girls.front());
            rows.push_back(std::move(heading));
            for (std::size_t i = 0; i < best.size() && i < (std::size_t)BEST_FIT; ++i) rows.push_back(best[i].first);
        }
    }

    for (EJobFilter group : groups) {
        std::vector<sJobPickerRow> found;
        for (JOBS job : jobs.get_filter(group).Contents) {
            if (!usable(job)) continue;
            if (!needle.empty() && lower(jobs.get_job_name(job)).find(needle) == std::string::npos) continue;
            // a group can list a job twice
            if (std::any_of(found.begin(), found.end(), [&](auto& row) { return row.job == job; })) continue;
            found.push_back(make_row(job, group));
        }
        if (found.empty()) continue;
        sJobPickerRow heading;
        heading.heading = true;
        heading.group = group;
        heading.text = jobs.get_filter(group).Display;
        rows.push_back(std::move(heading));
        for (auto& row : found) rows.push_back(std::move(row));
    }
    return rows;
}

// ---------------------------------------------------------------------------------------------------------------------
//  cJobPicker
// ---------------------------------------------------------------------------------------------------------------------

cJobPicker::cJobPicker() = default;
cJobPicker::~cJobPicker() = default;

void cJobPicker::Open(std::vector<sGirl*> girls, cBuilding& building, bool night, std::vector<EJobFilter> groups,
                      const SDL_Rect& anchor, pick_fn on_pick, group_note_fn group_note) {
    if (!m_NameFont) {
        m_HeadingFont = make_font(EFontWeight::SEMIBOLD, 12, TEXT_300);
        m_NameFont = make_font(EFontWeight::MEDIUM, 15, TEXT_100);
        m_NoteFont = make_font(EFontWeight::MEDIUM, 12, TEXT_300);
        m_TitleFont = make_font(EFontWeight::SEMIBOLD, 18, TEXT_100);
        m_BodyFont = make_font(EFontWeight::REGULAR, 14, TEXT_100);
        m_BadgeFont = make_font(EFontWeight::BOLD, 13, BG_900);
        m_BigBadgeFont = make_font(EFontWeight::BOLD, 17, BG_900);
    }
    m_Girls = std::move(girls);
    m_Building = &building;
    m_Night = night;
    m_Groups = std::move(groups);
    m_OnPick = std::move(on_pick);
    m_GroupNote = std::move(group_note);
    m_Anchor = anchor;
    m_Search.clear();
    m_Scroll = 0;
    m_Pressed = -1;
    m_Open = true;

    rebuild();
    // start on her current job
    m_Highlight = -1;
    for (int i = 0; i < (int)m_Rows.size() && m_Highlight < 0; ++i) {
        if (!m_Rows[i].heading && m_Rows[i].current) m_Highlight = i;
    }
    if (m_Highlight < 0) move_highlight(1);
    layout();
    // her job in the middle of the list, with the jobs around it
    if (m_Highlight >= 0) {
        int top = 0;
        for (int i = 0; i < m_Highlight; ++i) top += m_Views[i].height;
        m_Scroll = top - (list_bottom() - list_top() - m_Views[m_Highlight].height) / 2;
    }
    scroll_by(0);
    update_pane();
}

void cJobPicker::Close() {
    m_Open = false;
    m_Rows.clear();
    m_Views.clear();
    m_Pane.clear();
    m_Girls.clear();
    m_Highlight = -1;
    m_Pressed = -1;
}

void cJobPicker::rebuild() {
    m_Rows = make_job_picker_rows(m_Groups, m_Girls, *m_Building, m_Night, m_Search);
    prepare_rows();
    m_SearchText = m_Search.empty() ? render(*m_NameFont, "Type to filter jobs", TEXT_300)
                                    : render(*m_NameFont, m_Search, TEXT_100);
    std::string who = m_Girls.size() == 1 ? short_name(*m_Girls.front())
                                          : std::to_string(m_Girls.size()) + " girls";
    m_ShiftText = render(*m_NoteFont, std::string(m_Night ? "Night shift" : "Day shift") + " \u00B7 " + who, TEXT_300);
}

void cJobPicker::prepare_rows() {
    m_Views.clear();
    for (const auto& row : m_Rows) {
        sRowView view;
        if (row.heading) {
            view.name = render(*m_HeadingFont, upper(row.text), TEXT_300);
            view.height = px(HEADING_H);
        } else {
            view.name = render(*m_NameFont, row.text, row.locked ? TEXT_300 : TEXT_100);
            std::string note;
            if (row.locked) {
                note = row.holder.empty() ? "not possible" : "1 max \u00B7 " + row.holder;
            } else if (row.current) {
                note = row.here > 0 ? "current \u00B7 " + std::to_string(row.here) + " here" : "current";
            } else if (row.here > 0) {
                note = std::to_string(row.here) + " here";
            }
            view.note = render(*m_NoteFont, note, TEXT_300);
            view.height = px(ROW_H);
        }
        m_Views.push_back(std::move(view));
    }
}

int cJobPicker::content_height() const {
    int total = 0;
    for (const auto& view : m_Views) total += view.height;
    return total;
}

void cJobPicker::layout() {
    const CGraphics& gfx = window_manager().GetGraphics();
    const int screen_w = gfx.GetWidth();
    const int screen_h = gfx.GetHeight();
    const int top_limit = theme().hud_height() + px(EDGE);

    const int width = px(WIDTH);
    int height = px(PAD) + px(SEARCH_H) + px(SEARCH_GAP) + content_height() + px(FOOTER_H) + px(4);
    height = std::max(px(MIN_H), std::min(height, px(MAX_H)));
    height = std::min(height, screen_h - top_limit - px(EDGE));

    int x = std::max(px(EDGE), std::min(m_Anchor.x, screen_w - px(EDGE) - width));
    int y = m_Anchor.y + m_Anchor.h + px(4);
    if (y + height > screen_h - px(EDGE)) {
        int above = m_Anchor.y - px(4) - height;
        y = above >= top_limit ? above : std::max(top_limit, screen_h - px(EDGE) - height);
    }
    m_Rect = SDL_Rect{x, y, width, height};

    // the legend and the keys do not change while it is open
    m_Fixed.clear();
    m_Chips.clear();
    const int left = px(LIST_W) + px(PANE_GAP);
    const int line = m_NoteFont->GetFontLineSkip();
    int legend_y = height - px(FOOTER_H) - px(10) - 3 * line;
    const char* legend[3][3][2] = {
            {{"I", "Best of all"}, {"S", "Superior"}, {"A", "Amazing"}},
            {{"B", "Better"}, {"C", "Can do it"}, {"D", "Weak"}},
            {{"E", "Expect failure"}, {"X", "Can't do it"}, {"", ""}},
    };
    for (auto& pair : legend) {
        int lx = left;
        for (int i = 0; i < 3; ++i) {
            if (!*pair[i][0]) continue;
            cSurface letter = render(*m_NoteFont, pair[i][0], job_rating_color(pair[i][0]));
            cSurface text = render(*m_NoteFont, std::string(pair[i][1]) + (i < 2 && *pair[i + 1][0] ? "  \u00B7  " : ""), TEXT_300);
            int letter_w = letter ? letter.GetWidth() : 0;
            m_Fixed.push_back({std::move(letter), lx, legend_y});
            lx += letter_w + px(5);
            int text_w = text ? text.GetWidth() : 0;
            m_Fixed.push_back({std::move(text), lx, legend_y});
            lx += text_w;
        }
        legend_y += line;
    }

    const char* keys[4][2] = {{"\u2191 \u2193", "move"}, {"Enter", "assign"}, {"Shift+Enter", "day and night"},
                              {"Esc", "close"}};
    int kx = px(PAD);
    const int chip_h = px(22);
    const int footer_mid = height - px(FOOTER_H) / 2;
    for (auto& key : keys) {
        cSurface cap = render(*m_NoteFont, key[0], TEXT_100);
        cSurface label = render(*m_NoteFont, key[1], TEXT_300);
        int cap_w = (cap ? cap.GetWidth() : 0) + 2 * px(7);
        m_Chips.push_back(SDL_Rect{kx, footer_mid - chip_h / 2, cap_w, chip_h});
        if (cap) {
            int cy = footer_mid - cap.GetHeight() / 2;
            m_Fixed.push_back({std::move(cap), kx + px(7), cy});
        }
        kx += cap_w + px(6);
        if (label) {
            int ly = footer_mid - label.GetHeight() / 2;
            int lw = label.GetWidth();
            m_Fixed.push_back({std::move(label), kx, ly});
            kx += lw;
        }
        kx += px(16);
    }
}

int cJobPicker::list_top() const {
    return m_Rect.y + px(PAD) + px(SEARCH_H) + px(SEARCH_GAP);
}

int cJobPicker::list_bottom() const {
    return m_Rect.y + m_Rect.h - px(FOOTER_H) - px(4);
}

SDL_Rect cJobPicker::RowRect(int index) const {
    if (index < 0 || index >= (int)m_Views.size()) return SDL_Rect{0, 0, 0, 0};
    int y = list_top() - m_Scroll;
    for (int i = 0; i < index; ++i) y += m_Views[i].height;
    const int h = m_Views[index].height;
    if (y < list_top() || y + h > list_bottom()) return SDL_Rect{m_Rect.x + px(8), y, 0, h};
    return SDL_Rect{m_Rect.x + px(8), y, px(LIST_W) - px(16), h};
}

int cJobPicker::row_at(int x, int y) const {
    for (int i = 0; i < (int)m_Rows.size(); ++i) {
        if (m_Rows[i].heading) continue;
        SDL_Rect r = RowRect(i);
        if (r.w > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return i;
    }
    return -1;
}

void cJobPicker::highlight(int index) {
    if (index == m_Highlight) return;
    m_Highlight = index;
    scroll_to_highlight();
    update_pane();
}

void cJobPicker::move_highlight(int steps) {
    if (m_Rows.empty()) return;
    int index = m_Highlight;
    int direction = steps < 0 ? -1 : 1;
    int remaining = std::abs(steps);
    int last_job = index;
    for (int i = index + direction; i >= 0 && i < (int)m_Rows.size() && remaining > 0; i += direction) {
        if (m_Rows[i].heading) continue;
        last_job = i;
        --remaining;
    }
    if (last_job < 0) {
        // nothing was highlighted: take the first job
        for (int i = 0; i < (int)m_Rows.size(); ++i) {
            if (!m_Rows[i].heading) { last_job = i; break; }
        }
    }
    highlight(last_job);
}

void cJobPicker::scroll_by(int pixels) {
    const int room = list_bottom() - list_top();
    const int max_scroll = std::max(0, content_height() - room);
    m_Scroll = std::max(0, std::min(m_Scroll + pixels, max_scroll));
}

void cJobPicker::scroll_to_highlight() {
    if (m_Highlight < 0) return;
    int top = 0;
    for (int i = 0; i < m_Highlight; ++i) top += m_Views[i].height;
    int bottom = top + m_Views[m_Highlight].height;
    // show the heading of the first job of a group too
    if (m_Highlight > 0 && m_Rows[m_Highlight - 1].heading) top -= m_Views[m_Highlight - 1].height;
    const int room = list_bottom() - list_top();
    if (top < m_Scroll) m_Scroll = top;
    if (bottom > m_Scroll + room) m_Scroll = bottom - room;
    scroll_by(0);
}

void cJobPicker::update_pane() {
    m_Pane.clear();
    m_PaneRating.clear();
    const int left = px(LIST_W) + px(PANE_GAP);
    const int width = px(WIDTH) - px(PAD) - left;
    int y = px(PAD) + px(SEARCH_H) + px(SEARCH_GAP) + px(4);
    const int line = m_NoteFont->GetFontLineSkip();
    const int legend_top = m_Rect.h - px(FOOTER_H) - px(10) - 3 * line - px(8);

    auto add_lines = [&](cFont& font, const std::string& text, const sColor& color, std::size_t max_lines) {
        auto lines = font.break_lines(text, width);
        for (std::size_t i = 0; i < lines.size() && i < max_lines; ++i) {
            if (y + font.GetFontLineSkip() > legend_top) return;
            std::string shown = lines[i];
            if (i + 1 == max_lines && lines.size() > max_lines) shown += "\u2026";
            if (cSurface surface = render(font, shown, color)) m_Pane.push_back({std::move(surface), left, y});
            y += font.GetFontLineSkip();
        }
    };

    if (m_Highlight < 0 || m_Highlight >= (int)m_Rows.size()) {
        add_lines(*m_TitleFont, "No job matches", TEXT_100, 1);
        y += px(6);
        add_lines(*m_BodyFont, "Press Backspace to change the search, or Esc to close.", TEXT_300, 3);
        return;
    }

    const sJobPickerRow& row = m_Rows[m_Highlight];
    auto& jobs = g_Game->job_manager();
    const sJobInfo& info = jobs.get_job_info(row.job);

    // the job, with her rating
    m_PaneRating = row.rating;
    m_PaneBadgeY = y;
    int title_x = left + (row.rating.empty() ? 0 : px(BIG_BADGE) + px(10));
    cSurface title = render(*m_TitleFont, row.text, TEXT_100);
    int title_h = title ? title.GetHeight() : 0;
    m_Pane.push_back({std::move(title), title_x, y});
    std::string shift = jobs.is_full_time(row.job) ? "day and night" : (m_Night ? "night shift" : "day shift");
    cSurface subtitle = render(*m_NoteFont, jobs.get_filter(row.group).Display + " \u00B7 " + shift, TEXT_300);
    int subtitle_h = subtitle ? subtitle.GetHeight() : 0;
    m_Pane.push_back({std::move(subtitle), title_x, y + title_h});
    y += std::max(px(BIG_BADGE), title_h + subtitle_h) + px(12);

    add_lines(*m_BodyFont, info.Description, TEXT_100, DESCRIPTION_LINES);
    y += px(10);

    auto add_info = [&](const std::string& label, const std::string& value, const sColor& color) {
        if (y + line > legend_top) return;
        m_Pane.push_back({render(*m_NoteFont, label, TEXT_300), left, y});
        auto lines = m_NoteFont->break_lines(value, width - px(INFO_VALUE_X));
        if (!lines.empty()) {
            m_Pane.push_back({render(*m_NoteFont, lines.front() + (lines.size() > 1 ? "\u2026" : ""), color),
                              left + px(INFO_VALUE_X), y});
        }
        y += line + px(4);
    };

    std::string pregnancy_note;
    if (m_Girls.size() > 1 && row.pregnancy != EPregnancyRisk::NONE) {
        const auto risky = std::count_if(m_Girls.begin(), m_Girls.end(), [](sGirl* girl) { return may_get_pregnant(*girl); });
        add_info("Pregnancy", std::string(row.pregnancy == EPregnancyRisk::OFTEN ? "a risk" : "a small risk") + " for " +
                              std::to_string(risky) + " of " + std::to_string(m_Girls.size()), WARNING);
    }
    if (m_Girls.size() == 1 && !row.locked) {
        const IGenericJob* job = jobs.get_job(row.job);
        IGenericJob::sRefusalEstimate refuse;
        if (job && job->IsJobValid(*m_Girls.front(), m_Night)) refuse = job->EstimateRefusal(*m_Girls.front());
        if (refuse.Chance >= 0) {
            // the main reason, e.g. "30 % - ashamed (dignity)", or what forcing her costs
            std::string text = std::to_string(refuse.Chance) + " %";
            if (!refuse.Reason.empty()) text += " - " + refuse.Reason;
            add_info("Refuse chance", text, refuse.Chance >= 25 || refuse.Forced ? WARNING : TEXT_100);
        }
        {
            // whether she can stand it with what she does in the other shift
            const sGirl& girl = *m_Girls.front();
            const bool both = jobs.is_full_time(row.job);
            const auto outlook = stamina::outlook(girl, !m_Night || both ? row.job : stamina::planned(girl, false),
                                                  m_Night || both ? row.job : stamina::planned(girl, true));
            add_info("Both her shifts", outlook.Weeks == 0 ? std::string("do not tire her")
                                                         : "rests 1 week in " + std::to_string(outlook.Weeks + 1),
                     outlook.Verdict == stamina::EVerdict::TOO_MUCH ? LOSS
                     : outlook.Verdict == stamina::EVerdict::TIRES ? WARNING : TEXT_100);
        }
        const cBuilding* building = m_Girls.front()->m_Building;
        const auto pregnancy = building ? pregnancy_risk(info, *building) : info.PregnancyRisk;
        if (pregnancy != EPregnancyRisk::NONE) {
            const auto outlook = pregnancy_outlook(*m_Girls.front());
            if (outlook == EPregnancyOutlook::PROTECTED) {
                add_info("Pregnancy", "protected by potions", TEXT_100);
            } else if (outlook != EPregnancyOutlook::CANNOT) {
                add_info("Pregnancy", pregnancy == EPregnancyRisk::OFTEN ? "a risk every shift" : "a small risk",
                         WARNING);
                pregnancy_note = outlook == EPregnancyOutlook::NOT_USING
                        ? short_name(*m_Girls.front()) + " does not use anti-pregnancy potions."
                        : "There are no anti-pregnancy potions here. Buy them in the setup of the building.";
            }
        }
        if (row.job == JOB_RACER) {
            const sGirl& girl = *m_Girls.front();
            auto& racing = g_Game->races();
            const auto hers = races::strength(girl);
            const auto* place = racing.find(girl);
            add_info("Strength", std::to_string(std::lround(hers.total())) + " = " + hers.text(), TEXT_100);
            add_info("Drives", std::string("she ") + races::data(races::way(girl)).Does + ", best " + races::data(races::way(girl)).Part, TEXT_100);
            add_info("Horses", g_Game->stable().horses_text(girl), TEXT_100);
            add_info("League", place ? std::string(league::name(place->League)) + ", place " + std::to_string(racing.place(*place))
                                     : std::string("starts in the qualification"), TEXT_100);
            if (place) {
                if (const auto [number, heat] = racing.heat_of(*place); number >= 0) {
                    add_info("Wins the race", gladiators::percent_text(racing.chance(*place, heat)) + " in " + races::heat_name(heat.League, number), TEXT_100);
                }
            }
            add_info("Costs", std::to_string(g_Game->stable().drive(girl).cost()) + " gold a race for the horses and the chariot", TEXT_100);
            if (const auto* fighter = g_Game->league().find(girl)) {
                add_info("Gives up", "her place among the fighters (" + std::string(league::name(fighter->League)) + ")", LOSS);
            }
            if (const int weeks = gladiators::weeks_wounded(girl)) {
                add_info("Wounded", std::to_string(weeks) + (weeks == 1 ? " week more" : " weeks more"), LOSS);
            }
        }
        if (gladiators::is_fight(row.job)) {
            sGirl& girl = *m_Girls.front();
            const bool beasts = row.job == JOB_FIGHTBEASTS;
            const auto fight = gladiators::outlook(girl, row.job);
            const auto hers = beasts || fight.Rests ? gladiators::strength(girl) : gladiators::strength(girl, gladiators::opponent(girl));
            add_info("Strength", std::to_string(std::lround(hers.total())) + " = " + hers.text(), TEXT_100);
            if (beasts) {
                add_info("Against", "a beast of " + std::to_string(gladiators::WEAKEST_BEAST) + " to " +
                                    std::to_string(gladiators::STRONGEST_BEAST), TEXT_100);
            } else if (fight.Rests) {
                add_info("Against", "nobody: it is the week of the big tournament", TEXT_100);
            } else {
                const auto& other = gladiators::opponent(girl);
                add_info("Against", std::to_string(std::lround(gladiators::strength(other))) + ", " +
                                    gladiators::with_article(gladiators::EStyle(other.Style)) +
                                    (hers.Advantage ? std::string(", ") + gladiators::advantage_text(hers.Advantage) : ""),
                         hers.Advantage < 0 ? WARNING : TEXT_100);
            }
            if (!fight.Rests) {
                add_info("Wins the fight", gladiators::percent_text(fight.Wins), TEXT_100);
                add_info("Risk of a wound", gladiators::percent_text(fight.Wound) + ", then " +
                                            (g_Game->armory().heals(girl) ? "a week off" : std::to_string(gladiators::WOUND_WEEKS) + " weeks off"), TEXT_100);
            }
            if (!beasts) {
                const auto* place = g_Game->league().find(girl);
                add_info("Horses", g_Game->stable().horses_text(girl), TEXT_100);
            add_info("League", place ? std::string(league::name(place->League)) + ", place " + std::to_string(g_Game->league().place(*place))
                                         : std::string("starts in the qualification"), TEXT_100);
            }
            if (const int weeks = gladiators::weeks_wounded(girl)) {
                add_info("Wounded", std::to_string(weeks) + (weeks == 1 ? " week more" : " weeks more"), LOSS);
            }
        }
    }

    // who already does it
    std::vector<std::string> names;
    int others = 0;
    m_Building->girls().visit([&](const sGirl& girl) {
        if (girl.get_job(m_Night) != row.job) return;
        if (names.size() < 3) names.push_back(short_name(girl)); else ++others;
    });
    std::string who;
    for (std::size_t i = 0; i < names.size(); ++i) who += (i ? ", " : "") + names[i];
    if (others > 0) who += " +" + std::to_string(others);
    add_info(m_Night ? "At night here" : "By day here", who.empty() ? "nobody yet" : who, TEXT_100);
    y += px(4);

    if (row.locked && !row.reason.empty()) add_lines(*m_BodyFont, row.reason, LOSS, 3);

    if (!pregnancy_note.empty()) add_lines(*m_BodyFont, pregnancy_note, WARNING, 3);

    // a treatment that would have to start over
    if (m_Girls.size() == 1) {
        JOBS treatment = m_Girls.front()->get_active_treatment();
        if (treatment != JOB_UNSET && treatment != row.job) {
            add_lines(*m_BodyFont, short_name(*m_Girls.front()) + " is in the middle of " + jobs.get_job_name(treatment) +
                                   ". It starts over if she leaves it.", WARNING, 3);
        }
    }

    // what the building needs for this group, e.g. a doctor for surgeries
    if (m_GroupNote) {
        std::string note = m_GroupNote(row.group);
        std::size_t start = 0;
        while (start < note.size()) {
            std::size_t end = note.find('\n', start);
            std::string part = note.substr(start, end == std::string::npos ? std::string::npos : end - start);
            start = end == std::string::npos ? note.size() : end + 1;
            if (part.find('*') == std::string::npos) continue;
            part.erase(std::remove(part.begin(), part.end(), '*'), part.end());
            auto first = part.find_first_not_of(' ');
            if (first == std::string::npos) continue;
            add_lines(*m_BodyFont, part.substr(first), WARNING, 3);
        }
    }
}

void cJobPicker::pick(int index, bool both_shifts) {
    if (index < 0 || index >= (int)m_Rows.size() || m_Rows[index].heading || m_Rows[index].locked) return;
    const sJobPickerRow row = m_Rows[index];
    auto on_pick = m_OnPick;
    Close();
    if (row.current && !both_shifts) return;
    if (on_pick) on_pick(row.job, both_shifts);
}

void cJobPicker::draw_badge(const std::string& letter, int x, int y, int size, const cFont& font) {
    window_manager().GetGraphics().FillRect(SDL_Rect{x, y, size, size}, job_rating_color(letter));
    std::string key = letter + "/" + std::to_string(size);
    cSurface& surface = m_Letters[key];
    if (!surface) surface = font.RenderText(letter);
    if (surface) surface.DrawSurface(x + (size - surface.GetWidth()) / 2, y + (size - surface.GetHeight()) / 2);
}

void cJobPicker::Draw() {
    if (!m_Open) return;
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const SDL_Rect& r = m_Rect;

    if (const cNineSlice& shadow = kit.get("shadow_e2_r8")) shadow.Draw(r.x, r.y, r.w, r.h, scale);
    if (const cNineSlice& popover = kit.get("popover")) popover.Draw(r.x, r.y, r.w, r.h, scale);

    // the search field
    SDL_Rect field{r.x + px(PAD), r.y + px(PAD), r.w - 2 * px(PAD), px(SEARCH_H)};
    if (const cNineSlice& box = kit.get("input_focus")) box.Draw(field.x, field.y, field.w, field.h, scale);
    const int field_mid = field.y + field.h / 2;
    const int icon = px(18);
    if (const cSurface& search = kit.icon("search")) {
        search.DrawTinted(field.x + px(12), field_mid - icon / 2, icon, icon, TEXT_300);
    }
    int text_x = field.x + px(40);
    if (m_SearchText) m_SearchText.DrawSurface(text_x, field_mid - m_SearchText.GetHeight() / 2);
    int caret_x = m_Search.empty() ? text_x - px(3) : text_x + m_SearchText.GetWidth() + px(2);
    gfx.FillRect(SDL_Rect{caret_x, field_mid - px(9), std::max(1, px(2)), px(18)}, BRASS);
    if (m_ShiftText) {
        int shift_x = field.x + field.w - px(12) - m_ShiftText.GetWidth();
        m_ShiftText.DrawSurface(shift_x, field_mid - m_ShiftText.GetHeight() / 2);
        if (const cSurface& moon = kit.icon(m_Night ? "night" : "day")) {
            int size = px(14);
            moon.DrawTinted(shift_x - size - px(6), field_mid - size / 2, size, size, TEXT_300);
        }
    }

    // the jobs
    const cNineSlice& selected = kit.get("row_selected");
    for (int i = 0; i < (int)m_Rows.size(); ++i) {
        SDL_Rect row_rect = RowRect(i);
        if (row_rect.w == 0) continue;
        const sJobPickerRow& row = m_Rows[i];
        const sRowView& view = m_Views[i];
        const int mid = row_rect.y + row_rect.h / 2;
        if (row.heading) {
            if (view.name) view.name.DrawSurface(row_rect.x + px(8), row_rect.y + row_rect.h - px(6) - view.name.GetHeight());
            continue;
        }
        if (i == m_Highlight && selected) selected.Draw(row_rect.x, row_rect.y + 1, row_rect.w, row_rect.h - 2, scale);
        int x = row_rect.x + px(8);
        if (!row.rating.empty()) draw_badge(row.rating, x, mid - px(BADGE) / 2, px(BADGE), *m_BadgeFont);
        x += px(BADGE) + px(10);
        if (view.name) {
            view.name.DrawSurface(x, mid - view.name.GetHeight() / 2);
            x += view.name.GetWidth() + px(8);
        }
        if (row.current) {
            if (const cSurface& check = kit.icon("check")) {
                int size = px(14);
                check.DrawTinted(x, mid - size / 2, size, size, BRASS);
                x += size + px(8);
            }
        }
        if (row.pregnancy != EPregnancyRisk::NONE) {
            if (const cSurface& baby = kit.icon("pregnancy")) {
                int size = px(16);
                baby.DrawTinted(x, mid - size / 2, size, size,
                                row.pregnancy == EPregnancyRisk::OFTEN ? WARNING : TEXT_300);
            }
        }
        int note_right = row_rect.x + row_rect.w - px(8);
        if (view.note) {
            view.note.DrawSurface(note_right - view.note.GetWidth(), mid - view.note.GetHeight() / 2);
            note_right -= view.note.GetWidth() + px(5);
        }
        if (row.locked) {
            if (const cSurface& lock = kit.icon("lock")) {
                int size = px(13);
                lock.DrawTinted(note_right - size, mid - size / 2, size, size, TEXT_300);
            }
        }
    }

    // a thin bar shows that the list scrolls
    const int room = list_bottom() - list_top();
    const int content = content_height();
    if (content > room && room > 0) {
        int bar_x = r.x + px(LIST_W) - px(6);
        int thumb_h = std::max(px(24), room * room / content);
        int thumb_y = list_top() + (room - thumb_h) * m_Scroll / std::max(1, content - room);
        gfx.FillRect(SDL_Rect{bar_x, thumb_y, std::max(2, px(3)), thumb_h}, {0x5A, 0x51, 0x62});
    }

    // the divider, the job under the highlight, the legend and the keys
    gfx.FillRect(SDL_Rect{r.x + px(LIST_W), list_top() - px(2), std::max(1, px(1)), list_bottom() - list_top() + px(2)}, RULE);
    if (!m_PaneRating.empty()) {
        draw_badge(m_PaneRating, r.x + px(LIST_W) + px(PANE_GAP), r.y + m_PaneBadgeY, px(BIG_BADGE), *m_BigBadgeFont);
    }
    for (const auto& piece : m_Pane) {
        if (piece.surface) piece.surface.DrawSurface(r.x + piece.x, r.y + piece.y);
    }
    gfx.FillRect(SDL_Rect{r.x + px(PAD), r.y + r.h - px(FOOTER_H), r.w - 2 * px(PAD), std::max(1, px(1))}, RULE);
    if (const cNineSlice& chip = kit.get("input_normal")) {
        for (const auto& rect : m_Chips) chip.Draw(r.x + rect.x, r.y + rect.y, rect.w, rect.h, scale);
    }
    for (const auto& piece : m_Fixed) {
        if (piece.surface) piece.surface.DrawSurface(r.x + piece.x, r.y + piece.y);
    }
}

bool cJobPicker::HandleClick(int x, int y, bool down) {
    if (!m_Open) return false;
    bool inside = x >= m_Rect.x && y >= m_Rect.y && x < m_Rect.x + m_Rect.w && y < m_Rect.y + m_Rect.h;
    if (!inside) {
        if (down) Close();
        return false;
    }
    if (down) {
        m_Pressed = row_at(x, y);
        return true;
    }
    int row = row_at(x, y);
    if (row >= 0 && row == m_Pressed) {
        pick(row, window_manager().IsShiftHeld());
    }
    m_Pressed = -1;
    return true;
}

void cJobPicker::HandleMouseMove(int x, int y) {
    if (!m_Open) return;
    int row = row_at(x, y);
    if (row >= 0 && row != m_Highlight) {
        m_Highlight = row;
        update_pane();
    }
}

void cJobPicker::HandleWheel(int x, int y, bool down) {
    if (!m_Open) return;
    bool inside = x >= m_Rect.x && y >= m_Rect.y && x < m_Rect.x + m_Rect.w && y < m_Rect.y + m_Rect.h;
    if (inside) scroll_by((down ? 3 : -3) * px(ROW_H));
}

void cJobPicker::HandleKey(const sKeyPress& key) {
    if (!m_Open) return;
    const bool shift = (key.mod & SDL_KMOD_SHIFT) != 0;
    switch (key.sym) {
        case SDLK_ESCAPE:   Close(); return;
        case SDLK_UP:       move_highlight(-1); return;
        case SDLK_DOWN:     move_highlight(1); return;
        case SDLK_PAGEUP:   move_highlight(-8); return;
        case SDLK_PAGEDOWN: move_highlight(8); return;
        case SDLK_HOME:     move_highlight(-(int)m_Rows.size()); return;
        case SDLK_END:      move_highlight((int)m_Rows.size()); return;
        case SDLK_RETURN:
        case SDLK_KP_ENTER: pick(m_Highlight, shift); return;
        default: break;
    }

    std::string search = m_Search;
    if (key.sym == SDLK_BACKSPACE) {
        if (search.empty()) return;
        search.pop_back();
    } else if ((key.sym >= SDLK_A && key.sym <= SDLK_Z) || (key.sym >= SDLK_0 && key.sym <= SDLK_9) ||
               key.sym == SDLK_SPACE || key.sym == SDLK_MINUS) {
        if (search.size() >= 24) return;
        char c = (char)key.sym;
        if (shift && key.sym >= SDLK_A && key.sym <= SDLK_Z) c = (char)std::toupper((unsigned char)c);
        search += c;
    } else {
        return;
    }

    // keep the same job highlighted if it is still there
    JOBS job = (m_Highlight >= 0 && m_Highlight < (int)m_Rows.size()) ? m_Rows[m_Highlight].job : JOB_UNSET;
    m_Search = search;
    rebuild();
    m_Highlight = -1;
    m_Scroll = 0;
    for (int i = 0; i < (int)m_Rows.size() && m_Highlight < 0; ++i) {
        if (!m_Rows[i].heading && m_Rows[i].job == job) m_Highlight = i;
    }
    if (m_Highlight < 0) move_highlight(1);
    scroll_to_highlight();
    update_pane();
}
