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
#include "cOfficeView.h"
#include <algorithm>
#include <cctype>
#include "interface/cNineSlice.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"

using namespace kit_color;

namespace {
    // sizes in layout pixels
    constexpr int MARGIN = 24;
    constexpr int GAP = 16;
    constexpr int TITLE_TOP = 16;
    constexpr int TITLE_H = 44;
    constexpr int HEADER_BUTTON_H = 40;
    constexpr int PANEL_HEADER_H = 52;
    constexpr int PAD = 20;

    constexpr int ALERT_H = 64;
    constexpr int ALERT_GAP = 8;
    constexpr int ACTION_H = 32;
    constexpr int ACTION_GAP = 8;
    constexpr int ACTION_MIN_W = 76;

    constexpr int TABLE_HEAD_H = 32;
    constexpr int ROW_H = 40;
    constexpr int TOTAL_H = 44;
    constexpr int WIDE_TABLE = 720;

    constexpr int CARD_GAP = 12;
    constexpr int CARD_PAD = 16;
    constexpr int CARD_LINE_H = 22;
    constexpr int WIDGET_ROW_H = 34;
    // narrower cards: "Last week" becomes a card and the cards get the whole row (stage 5d: 200, so that six cards
    // leave room for the panel at 1080p)
    constexpr int MIN_CARD_W = 200;
    constexpr int MIN_FINANCE_W = 520;  // "Last week" as a panel gives the cards room, down to this width

    const char* const DOT = " \xC2\xB7 ";

    bool inside(const SDL_Rect& r, int x, int y) {
        return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    std::string upper(std::string text) {
        for (auto& c : text) c = (char)std::toupper((unsigned char)c);
        return text;
    }

    std::string with_thousands(long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        std::string result;
        int count = 0;
        for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
            if (count > 0 && count % 3 == 0) result.insert(result.begin(), ' ');
            result.insert(result.begin(), *it);
            ++count;
        }
        return value < 0 ? "\xE2\x88\x92" + result : result;
    }

    std::string signed_gold(long value) {
        return (value > 0 ? "+" : "") + with_thousands(value);
    }

    sColor profit_color(long value) {
        return value > 0 ? GAIN : value < 0 ? LOSS : TEXT_300;
    }

    /// The badges of a building row: icon, colour, tooltip title and text.
    struct sBadge {
        const char* icon;
        sColor color;
        const char* title;
        const char* text;
    };
    std::vector<sBadge> badges_of(const sOfficeBuilding& b) {
        std::vector<sBadge> badges;
        if (b.danger) badges.push_back({"warning", LOSS, "Danger last week",
                                        "Something dangerous happened here. The week summary has the details."});
        if (b.profit < 0) badges.push_back({"loss", LOSS, "Lost money", "It cost more than it earned last week."});
        if (b.dirty) badges.push_back({"filth", WARN, "Filthy", "Customers dislike dirt. A girl on a cleaning job helps."});
        if (b.unsafe) badges.push_back({"shield-low", WARN, "Low security",
                                        "Few guards for the girls working here."});
        return badges;
    }
}

sColor office_tone_color(EOfficeTone tone) {
    switch (tone) {
        case EOfficeTone::DANGER:  return LOSS;
        case EOfficeTone::WARNING: return WARN;
        case EOfficeTone::GOOD:    return GAIN;
        case EOfficeTone::INFO:    break;
    }
    return INFO;
}

cOfficeView::cOfficeView() = default;
cOfficeView::~cOfficeView() = default;

void cOfficeView::SetArea(const SDL_Rect& area) {
    m_Area = area;
    layout();
}

void cOfficeView::SetHeaderWidth(int width) {
    if (width == m_HeaderWidth) return;
    m_HeaderWidth = width;
    layout();
}

void cOfficeView::SetContent(sOfficeContent content) {
    m_Content = std::move(content);
    m_Hover = m_Pressed = sHit{};
    m_HoverAlert = -1;
    m_Current = std::clamp(m_Current, 0, std::max(0, (int)m_Content.alerts.size() - 1));
    layout();
    m_AlertScroll = std::clamp(m_AlertScroll, 0, max_alert_scroll());
    m_BuildingScroll = std::clamp(m_BuildingScroll, 0, max_building_scroll());
}

void cOfficeView::SetCurrent(int alert) {
    if (m_Content.alerts.empty()) {
        m_Current = 0;
        return;
    }
    m_Current = std::clamp(alert, 0, (int)m_Content.alerts.size() - 1);
    keep_visible(m_Current);
}

bool cOfficeView::RunCurrent() {
    if (m_Current < 0 || m_Current >= (int)m_Content.alerts.size()) return false;
    const auto& actions = m_Content.alerts[m_Current].actions;
    if (actions.empty() || !actions.front().run) return false;
    run(sHit{EHit::ACTION, m_Current, 0});
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Layout
// ---------------------------------------------------------------------------------------------------------------------

void cOfficeView::layout() {
    m_Cards.clear();
    m_CardRects.clear();
    m_KeyRects.clear();
    m_ActionWidths.clear();
    if (m_Area.w <= 0 || m_Area.h <= 0) return;

    const int m = kit_px(MARGIN);
    const int g = kit_px(GAP);
    const int x0 = m_Area.x + m;
    const int w = m_Area.w - 2 * m;
    const int title_y = m_Area.y + kit_px(TITLE_TOP);
    const int button_h = kit_px(HEADER_BUTTON_H);
    m_HeaderButtons = {x0 + w - m_HeaderWidth, title_y + (kit_px(TITLE_H) - button_h) / 2, m_HeaderWidth, button_h};

    // the key chips, right-aligned before the buttons, as many as fit after the title and note
    cFont& heading = m_Paint.Heading(26);
    cFont& note = m_Paint.Font(EFontWeight::REGULAR, 13);
    cFont& label = m_Paint.Font(EFontWeight::REGULAR, 12);
    const int title_end = x0 + m_Paint.Width(m_Content.heading, heading) + kit_px(14) +
                          m_Paint.Width(m_Content.note, note) + kit_px(32);
    const int keys_right = m_HeaderButtons.x - kit_px(m_HeaderWidth > 0 ? 28 : 0);
    std::vector<int> widths;
    for (const auto& key : m_Content.keys) {
        widths.push_back(m_Paint.KeyWidth(key.key) + kit_px(6) + m_Paint.Width(key.label, label));
    }
    const int key_gap = kit_px(16);
    int count = (int)widths.size();
    auto total = [&](int n) {
        int sum = 0;
        for (int i = 0; i < n; ++i) sum += widths[i] + (i > 0 ? key_gap : 0);
        return sum;
    };
    while (count > 0 && keys_right - total(count) < title_end) --count;
    int kx = keys_right - total(count);
    const int key_y = title_y + (kit_px(TITLE_H) - kit_px(20)) / 2;
    for (int i = 0; i < count; ++i) {
        m_KeyRects.push_back(SDL_Rect{kx, key_y, widths[i], kit_px(20)});
        kx += widths[i] + key_gap;
    }

    // two rows: what needs you and the buildings, then the money and the cards
    const int top = title_y + kit_px(TITLE_H) + kit_px(14);
    const int bottom = m_Area.y + m_Area.h - kit_px(20);
    const int avail = std::max(0, bottom - top - g);
    int row2 = std::clamp(avail * 40 / 100, kit_px(290), kit_px(380));
    if (avail - row2 < kit_px(260)) row2 = std::max(kit_px(200), avail - kit_px(260));
    const int row1 = std::max(0, avail - row2);
    const int left_w = (w - g) * 48 / 100;
    const int right_x = x0 + left_w + g;
    const int right_w = w - left_w - g;
    // "Last week" as a panel next to the cards only if the cards stay wide enough to read. The panel is as wide as
    // what needs attention above it, or narrower when the cards need the room (stage 3b: the town card).
    int finance_w = left_w;
    {
        const int n = (int)m_Content.cards.size();
        const int cg = kit_px(CARD_GAP);
        const int cards_min = n > 0 ? n * kit_px(MIN_CARD_W) + cg * (n - 1) : 0;
        finance_w = std::min(left_w, w - g - cards_min);
        m_FinancePanel = finance_w >= kit_px(MIN_FINANCE_W);
    }

    m_Attention = {x0, top, left_w, row1};
    m_Buildings = {right_x, top, right_w, row1};
    const int row2_y = top + row1 + g;
    SDL_Rect cards;
    if (m_FinancePanel) {
        m_Finance = {x0, row2_y, finance_w, row2};
        cards = {x0 + finance_w + g, row2_y, w - finance_w - g, row2};
    } else {
        m_Finance = {0, 0, 0, 0};
        cards = {x0, row2_y, w, row2};
        m_Cards.push_back(&m_Content.finance_card);
    }
    for (const auto& card : m_Content.cards) m_Cards.push_back(&card);
    const int n = (int)m_Cards.size();
    if (n > 0) {
        const int cg = kit_px(CARD_GAP);
        const int cw = (cards.w - cg * (n - 1)) / n;
        for (int i = 0; i < n; ++i) m_CardRects.push_back(SDL_Rect{cards.x + i * (cw + cg), cards.y, cw, cards.h});
    }

    for (const auto& alert : m_Content.alerts) m_ActionWidths.push_back(action_widths(alert.actions));
    m_GuideWidths.clear();
    for (const auto& step : m_Content.guide) m_GuideWidths.push_back(action_widths(step.actions));
}

int cOfficeView::guide_top() const { return m_Finance.y + kit_px(PANEL_HEADER_H) + kit_px(10); }

int cOfficeView::guide_row_h() const {
    const int n = std::max(1, (int)m_Content.guide.size());
    const int avail = m_Finance.y + m_Finance.h - kit_px(12) - guide_top();
    return std::clamp(avail / n, kit_px(34), kit_px(60));
}

SDL_Rect cOfficeView::GuideStepRect(int step) const {
    if (!guide_shown() || step < 0 || step >= (int)m_Content.guide.size()) return {0, 0, 0, 0};
    const int h = guide_row_h();
    return {m_Finance.x + kit_px(PAD), guide_top() + step * h, m_Finance.w - 2 * kit_px(PAD), h - kit_px(4)};
}

SDL_Rect cOfficeView::GuideActionRect(int step, int action) const {
    const SDL_Rect r = GuideStepRect(step);
    if (r.h <= 0 || step >= (int)m_GuideWidths.size() || m_Content.guide[step].done) return {0, 0, 0, 0};
    const auto& widths = m_GuideWidths[step];
    if (action < 0 || action >= (int)widths.size()) return {0, 0, 0, 0};
    int right = r.x + r.w - kit_px(10);
    for (int i = 0; i < action; ++i) right -= widths[i] + kit_px(ACTION_GAP);
    const int h = std::min(kit_px(ACTION_H), r.h - kit_px(6));
    return {right - widths[action], r.y + (r.h - h) / 2, widths[action], h};
}

std::vector<int> cOfficeView::action_widths(const std::vector<sOfficeAction>& actions) {
    std::vector<int> widths;
    for (const auto& action : actions) {
        widths.push_back(std::max(kit_px(ACTION_MIN_W), m_Paint.ButtonWidth(action.label, action.icon, kit_px(ACTION_H))));
    }
    return widths;
}

int cOfficeView::alert_list_top() const { return m_Attention.y + kit_px(PANEL_HEADER_H) + kit_px(12); }
int cOfficeView::alert_list_bottom() const { return m_Attention.y + m_Attention.h - kit_px(16); }

int cOfficeView::alerts_height() const {
    const int n = (int)m_Content.alerts.size();
    return n == 0 ? 0 : n * kit_px(ALERT_H) + (n - 1) * kit_px(ALERT_GAP);
}

int cOfficeView::max_alert_scroll() const {
    return std::max(0, alerts_height() - (alert_list_bottom() - alert_list_top()));
}

int cOfficeView::table_rows_top() const {
    return m_Buildings.y + kit_px(PANEL_HEADER_H) + kit_px(8) + kit_px(TABLE_HEAD_H);
}

int cOfficeView::table_rows_bottom() const {
    return m_Buildings.y + m_Buildings.h - kit_px(12) - kit_px(TOTAL_H);
}

int cOfficeView::max_building_scroll() const {
    const int content = (int)m_Content.buildings.size() * kit_px(ROW_H);
    return std::max(0, content - (table_rows_bottom() - table_rows_top()));
}

void cOfficeView::keep_visible(int alert) {
    const SDL_Rect r = AlertRect(alert);
    if (r.h <= 0) return;
    const int top = alert_list_top();
    const int bottom = alert_list_bottom();
    if (r.y < top) m_AlertScroll -= top - r.y;
    else if (r.y + r.h > bottom) m_AlertScroll += r.y + r.h - bottom;
    m_AlertScroll = std::clamp(m_AlertScroll, 0, max_alert_scroll());
}

SDL_Rect cOfficeView::CardRect(int card) const {
    if (card < 0 || card >= (int)m_CardRects.size()) return {0, 0, 0, 0};
    return m_CardRects[card];
}

SDL_Rect cOfficeView::CardWidgets(int card) const {
    if (card < 0 || card >= (int)m_Cards.size() || m_Cards[card]->widget_rows <= 0) return {0, 0, 0, 0};
    const SDL_Rect r = m_CardRects[card];
    const int rows = m_Cards[card]->widget_rows;
    const int h = rows * kit_px(WIDGET_ROW_H) + (rows - 1) * kit_px(8);
    const int pad = kit_px(CARD_PAD);
    return {r.x + pad, r.y + r.h - pad - h, r.w - 2 * pad, h};
}

SDL_Rect cOfficeView::AlertRect(int alert) const {
    if (alert < 0 || alert >= (int)m_Content.alerts.size() || m_Attention.h <= 0) return {0, 0, 0, 0};
    const int x = m_Attention.x + kit_px(PAD);
    const int w = m_Attention.w - 2 * kit_px(PAD) - (max_alert_scroll() > 0 ? kit_px(14) : 0);
    const int y = alert_list_top() + alert * (kit_px(ALERT_H) + kit_px(ALERT_GAP)) - m_AlertScroll;
    return {x, y, w, kit_px(ALERT_H)};
}

SDL_Rect cOfficeView::ActionRect(int alert, int action) const {
    const SDL_Rect r = AlertRect(alert);
    if (r.h <= 0 || alert >= (int)m_ActionWidths.size()) return {0, 0, 0, 0};
    const auto& widths = m_ActionWidths[alert];
    if (action < 0 || action >= (int)widths.size()) return {0, 0, 0, 0};
    // the first action is on the right, the others before it
    int right = r.x + r.w - kit_px(14);
    for (int i = 0; i < action; ++i) right -= widths[i] + kit_px(ACTION_GAP);
    const int h = kit_px(ACTION_H);
    return {right - widths[action], r.y + (r.h - h) / 2, widths[action], h};
}

SDL_Rect cOfficeView::BuildingRect(int building) const {
    if (building < 0 || building >= (int)m_Content.buildings.size() || m_Buildings.h <= 0) return {0, 0, 0, 0};
    const int x = m_Buildings.x + kit_px(PAD);
    const int w = m_Buildings.w - 2 * kit_px(PAD) - (max_building_scroll() > 0 ? kit_px(14) : 0);
    return {x, table_rows_top() + building * kit_px(ROW_H) - m_BuildingScroll, w, kit_px(ROW_H)};
}

SDL_Rect cOfficeView::CardActionRect(int card, int action) const {
    if (card < 0 || card >= (int)m_Cards.size()) return {0, 0, 0, 0};
    const sOfficeCard& c = *m_Cards[card];
    if (action < 0 || action >= (int)c.actions.size()) return {0, 0, 0, 0};
    const SDL_Rect r = m_CardRects[card];
    const int pad = kit_px(CARD_PAD);
    const int h = kit_px(ACTION_H);
    int y = r.y + r.h - pad - h;
    if (c.widget_rows > 0) y -= CardWidgets(card).h + kit_px(8);
    const int n = (int)c.actions.size();
    const int gap = kit_px(8);
    const int w = (r.w - 2 * pad - gap * (n - 1)) / n;
    return {r.x + pad + action * (w + gap), y, w, h};
}

SDL_Rect cOfficeView::KeyRect(int key) const {
    if (key < 0 || key >= (int)m_KeyRects.size()) return {0, 0, 0, 0};
    return m_KeyRects[key];
}

// ---------------------------------------------------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------------------------------------------------

cOfficeView::sHit cOfficeView::hit(int x, int y) const {
    for (std::size_t i = 0; i < m_KeyRects.size(); ++i) {
        if (inside(m_KeyRects[i], x, y)) return {EHit::KEY, (int)i, -1};
    }
    if (inside(m_Attention, x, y) && y >= alert_list_top() && y < alert_list_bottom()) {
        for (int a = 0; a < (int)m_Content.alerts.size(); ++a) {
            for (int b = 0; b < (int)m_Content.alerts[a].actions.size(); ++b) {
                if (inside(ActionRect(a, b), x, y)) return {EHit::ACTION, a, b};
            }
        }
    }
    if (inside(m_Buildings, x, y) && y >= table_rows_top() && y < table_rows_bottom()) {
        for (int b = 0; b < (int)m_Content.buildings.size(); ++b) {
            if (inside(BuildingRect(b), x, y)) return {EHit::BUILDING, b, -1};
        }
    }
    for (int c = 0; c < (int)m_Cards.size(); ++c) {
        for (int a = 0; a < (int)m_Cards[c]->actions.size(); ++a) {
            if (inside(CardActionRect(c, a), x, y)) return {EHit::CARD_ACTION, c, a};
        }
    }
    if (guide_shown() && inside(m_Finance, x, y)) {
        for (int s = 0; s < (int)m_Content.guide.size(); ++s) {
            for (int a = 0; a < (int)m_Content.guide[s].actions.size(); ++a) {
                if (inside(GuideActionRect(s, a), x, y)) return {EHit::GUIDE_ACTION, s, a};
            }
        }
    }
    return {};
}

void cOfficeView::run(const sHit& target) {
    // a copy: the action may open another screen, which may fill the office in again
    std::function<void()> action;
    switch (target.what) {
        case EHit::ACTION:
            if (target.index < (int)m_Content.alerts.size() &&
                target.sub < (int)m_Content.alerts[target.index].actions.size()) {
                action = m_Content.alerts[target.index].actions[target.sub].run;
            }
            break;
        case EHit::BUILDING:
            if (target.index < (int)m_Content.buildings.size()) action = m_Content.buildings[target.index].open;
            break;
        case EHit::CARD_ACTION:
            if (target.index < (int)m_Cards.size() && target.sub < (int)m_Cards[target.index]->actions.size()) {
                action = m_Cards[target.index]->actions[target.sub].run;
            }
            break;
        case EHit::KEY:
            if (target.index < (int)m_Content.keys.size()) action = m_Content.keys[target.index].run;
            break;
        case EHit::GUIDE_ACTION:
            if (target.index < (int)m_Content.guide.size() &&
                target.sub < (int)m_Content.guide[target.index].actions.size()) {
                action = m_Content.guide[target.index].actions[target.sub].run;
            }
            break;
        case EHit::NONE:
            break;
    }
    if (action) action();
}

bool cOfficeView::MouseDown(int x, int y) {
    m_Pressed = hit(x, y);
    if (m_Pressed.what == EHit::ACTION) m_Current = m_Pressed.index;
    if (m_Pressed.what != EHit::NONE) return true;
    // a click on an alert picks it for Enter
    if (inside(m_Attention, x, y) && y >= alert_list_top() && y < alert_list_bottom()) {
        for (int a = 0; a < (int)m_Content.alerts.size(); ++a) {
            if (inside(AlertRect(a), x, y)) {
                m_Current = a;
                return true;
            }
        }
    }
    return false;
}

bool cOfficeView::MouseUp(int x, int y) {
    const sHit pressed = m_Pressed;
    m_Pressed = sHit{};
    if (pressed.what == EHit::NONE) return false;
    if (hit(x, y) == pressed) run(pressed);
    return true;
}

void cOfficeView::MouseMove(int x, int y) {
    m_Hover = hit(x, y);
    m_HoverAlert = -1;
    if (inside(m_Attention, x, y) && y >= alert_list_top() && y < alert_list_bottom()) {
        for (int a = 0; a < (int)m_Content.alerts.size(); ++a) {
            if (inside(AlertRect(a), x, y)) m_HoverAlert = a;
        }
    }
}

bool cOfficeView::Wheel(int x, int y, bool down) {
    if (inside(m_Attention, x, y) && max_alert_scroll() > 0) {
        const int step = kit_px(ALERT_H) + kit_px(ALERT_GAP);
        m_AlertScroll = std::clamp(m_AlertScroll + (down ? step : -step), 0, max_alert_scroll());
        MouseMove(x, y);
        return true;
    }
    if (inside(m_Buildings, x, y) && max_building_scroll() > 0) {
        const int step = kit_px(ROW_H);
        m_BuildingScroll = std::clamp(m_BuildingScroll + (down ? step : -step), 0, max_building_scroll());
        MouseMove(x, y);
        return true;
    }
    return false;
}

bool cOfficeView::Key(const sKeyPress& key) {
    if (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) return false;
    switch (key.sym) {
        case SDLK_UP:
            if (m_Content.alerts.empty()) return false;
            SetCurrent(m_Current - 1);
            return true;
        case SDLK_DOWN:
            if (m_Content.alerts.empty()) return false;
            SetCurrent(m_Current + 1);
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return RunCurrent();
        default:
            return false;
    }
}

bool cOfficeView::TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const {
    content.shortcut.clear();
    const sHit target = hit(x, y);
    if (target.what == EHit::KEY) {
        const auto& k = m_Content.keys[target.index];
        key = &k;
        content.title = k.label;
        content.body = k.tooltip;
        content.shortcut = k.key;
        return !k.tooltip.empty();
    }
    if (target.what == EHit::ACTION) {
        const auto& action = m_Content.alerts[target.index].actions[target.sub];
        key = &action;
        content.title = action.label;
        content.body = action.tooltip;
        if (target.index == m_Current && target.sub == 0) content.shortcut = "Enter";
        return !action.tooltip.empty();
    }
    if (target.what == EHit::GUIDE_ACTION) {
        const auto& action = m_Content.guide[target.index].actions[target.sub];
        key = &action;
        content.title = action.label;
        content.body = action.tooltip;
        return !action.tooltip.empty();
    }
    if (guide_shown() && inside(m_Finance, x, y)) {
        for (int s = 0; s < (int)m_Content.guide.size(); ++s) {
            if (!inside(GuideStepRect(s), x, y)) continue;
            const sOfficeGuideStep& step = m_Content.guide[s];
            key = &step;
            content.title = step.done ? step.title + " (done)" : step.title;
            content.body = step.text;
            return !step.text.empty();
        }
    }
    if (target.what == EHit::CARD_ACTION) {
        const auto& action = m_Cards[target.index]->actions[target.sub];
        key = &action;
        content.title = action.label;
        content.body = action.tooltip;
        return !action.tooltip.empty();
    }
    if (target.what == EHit::BUILDING) {
        const sOfficeBuilding& b = m_Content.buildings[target.index];
        const SDL_Rect r = BuildingRect(target.index);
        // the badges at the end of the row
        const int size = kit_px(16);
        int bx = r.x + r.w - kit_px(8) - size;
        auto badges = badges_of(b);
        for (int i = (int)badges.size() - 1; i >= 0; --i) {
            SDL_Rect br{bx - kit_px(3), r.y, size + kit_px(6), r.h};
            if (inside(br, x, y)) {
                key = (const char*)&b + 1 + i;
                content.title = badges[i].title;
                content.body = badges[i].text;
                return true;
            }
            bx -= size + kit_px(6);
        }
        key = &b;
        content.title = b.name;
        content.body = b.type.empty() ? std::string("Click to manage it.") : b.type + ". Click to manage it.";
        return true;
    }
    for (int c = 0; c < (int)m_Cards.size(); ++c) {
        const SDL_Rect r = m_CardRects[c];
        if (!inside(r, x, y)) continue;
        const sOfficeCard& card = *m_Cards[c];
        // the lines below the title
        const int line_top = r.y + kit_px(CARD_PAD) + kit_px(24) + kit_px(26) + (card.subtitle.empty() ? 0 : kit_px(18)) +
                             kit_px(20);
        if (y >= line_top) {
            const int line = (y - line_top) / kit_px(CARD_LINE_H);
            if (line >= 0 && line < (int)card.lines.size() && !card.lines[line].tooltip.empty()) {
                key = &card.lines[line];
                content.title = card.lines[line].label;
                content.body = card.lines[line].tooltip;
                return true;
            }
        } else if (!card.tooltip.empty()) {
            key = &card;
            content.title = card.kicker;
            content.body = card.tooltip;
            return true;
        }
        return false;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Drawing
// ---------------------------------------------------------------------------------------------------------------------

void cOfficeView::Draw() {
    if (m_Area.w <= 0 || m_Area.h <= 0) return;
    m_Paint.BeginFrame();
    draw_title();
    draw_attention();
    draw_buildings();
    if (m_FinancePanel) {
        if (m_Content.guide.empty()) draw_finance();
        else draw_guide();
    }
    for (int i = 0; i < (int)m_Cards.size() && i < (int)m_CardRects.size(); ++i) draw_card(i, *m_Cards[i], m_CardRects[i]);
}

void cOfficeView::draw_title() {
    const int x = m_Area.x + kit_px(MARGIN);
    const int title_y = m_Area.y + kit_px(TITLE_TOP);
    const int mid = title_y + kit_px(TITLE_H) / 2;
    cFont& heading = m_Paint.Heading(26);
    cSurface& h = m_Paint.Text(m_Content.heading, heading, TEXT_100);
    int after = x;
    if (h) {
        h.DrawSurface(x, mid - h.GetHeight() / 2);
        after = x + h.GetWidth() + kit_px(14);
    }
    m_Paint.DrawTextMid(m_Content.note, m_Paint.Font(EFontWeight::REGULAR, 13), TEXT_300, after, mid + kit_px(2));

    cFont& label = m_Paint.Font(EFontWeight::REGULAR, 12);
    for (std::size_t i = 0; i < m_KeyRects.size() && i < m_Content.keys.size(); ++i) {
        const SDL_Rect& r = m_KeyRects[i];
        const bool hover = m_Hover.what == EHit::KEY && m_Hover.index == (int)i;
        const int kw = m_Paint.DrawKey(m_Content.keys[i].key, r.x, r.y);
        m_Paint.DrawTextMid(m_Content.keys[i].label, label, hover ? TEXT_100 : TEXT_300, r.x + kw + kit_px(6),
                            r.y + r.h / 2);
    }
}

void cOfficeView::draw_panel_header(const SDL_Rect& panel, const std::string& icon, const std::string& title, int count,
                                    const std::string& hint, bool enter_hint) {
    const int x = panel.x + kit_px(PAD);
    const int mid = panel.y + kit_px(PANEL_HEADER_H) / 2;
    const int size = kit_px(18);
    m_Paint.Icon(icon, x, mid - size / 2, size, BRASS);
    int after = x + size + kit_px(12);
    after += m_Paint.DrawTextMid(title, m_Paint.Heading(17), TEXT_100, after, mid);
    if (count >= 0) {
        cFont& font = m_Paint.Font(EFontWeight::SEMIBOLD, 12);
        const std::string number = std::to_string(count);
        const int h = kit_px(22);
        const int w = std::max(h, m_Paint.Width(number, font) + kit_px(12));
        SDL_Rect badge{after + kit_px(12), mid - h / 2, w, h};
        m_Paint.Fill(badge, RULE);
        m_Paint.DrawTextMid(number, font, TEXT_200, badge.x + (w - m_Paint.Width(number, font)) / 2, mid);
    }
    int right = panel.x + panel.w - kit_px(PAD);
    cFont& font = m_Paint.Font(EFontWeight::REGULAR, 12);
    if (enter_hint) {
        right -= m_Paint.DrawTextRightMid("does the first action", font, TEXT_300, right, mid);
        const int kw = m_Paint.KeyWidth("Enter");
        right -= kit_px(6) + kw;
        m_Paint.DrawKey("Enter", right, mid - kit_px(10));
        right -= kit_px(6);
    }
    if (!hint.empty()) m_Paint.DrawTextRightMid(hint, font, TEXT_300, right, mid);
    m_Paint.Fill(SDL_Rect{panel.x + kit_px(2), panel.y + kit_px(PANEL_HEADER_H), panel.w - kit_px(4), std::max(1, kit_px(1))},
                 RULE);
}

void cOfficeView::draw_scrollbar(const SDL_Rect& track, int scroll, int max_scroll, int content) {
    if (max_scroll <= 0 || track.h <= 0 || content <= 0) return;
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = kit_theme().ui_scale();
    const int thumb_h = std::max(kit_px(24), track.h * track.h / content);
    const int thumb_y = track.y + (track.h - thumb_h) * scroll / max_scroll;
    if (const cNineSlice& t = kit.get("scroll_track")) t.Draw(track.x, track.y, track.w, track.h, scale);
    if (const cNineSlice& t = kit.get("scroll_thumb_normal")) t.Draw(track.x, thumb_y, track.w, thumb_h, scale);
}

void cOfficeView::draw_attention() {
    const SDL_Rect& p = m_Attention;
    if (p.h <= 0) return;
    m_Paint.Panel(p);
    const int count = (int)m_Content.alerts.size();
    const bool enter = count > 0 && !m_Content.alerts[std::clamp(m_Current, 0, count - 1)].actions.empty();
    const bool roomy = p.w >= kit_px(640);
    draw_panel_header(p, "warning", "Needs your attention", count, roomy ? (enter ? "Most urgent first \xC2\xB7" : "Most urgent first") : "",
                      enter);

    const int top = alert_list_top();
    const int bottom = alert_list_bottom();
    if (m_Content.alerts.empty()) {
        const int mid = (top + bottom) / 2;
        const int size = kit_px(28);
        m_Paint.Icon("check", p.x + (p.w - size) / 2, mid - size - kit_px(12), size, GAIN);
        cFont& a = m_Paint.Font(EFontWeight::MEDIUM, 16);
        cFont& b = m_Paint.Font(EFontWeight::REGULAR, 13);
        const std::string title = "All quiet";
        const std::string text = "Nothing needs you right now. Next Week (N) plays the week.";
        m_Paint.DrawText(title, a, TEXT_200, p.x + (p.w - m_Paint.Width(title, a)) / 2, mid);
        m_Paint.DrawText(text, b, TEXT_300, p.x + (p.w - m_Paint.Width(text, b)) / 2, mid + kit_px(26));
        return;
    }
    {
        cKitClip clip(SDL_Rect{p.x, top, p.w, bottom - top});
        for (int i = 0; i < count; ++i) {
            const SDL_Rect r = AlertRect(i);
            if (r.y + r.h < top || r.y > bottom) continue;
            draw_alert(i, r);
        }
    }
    if (max_alert_scroll() > 0) {
        draw_scrollbar(SDL_Rect{p.x + p.w - kit_px(PAD) - kit_px(6), top, kit_px(6), bottom - top}, m_AlertScroll,
                       max_alert_scroll(), alerts_height());
    }
}

void cOfficeView::draw_alert(int index, const SDL_Rect& r) {
    const sOfficeAlert& alert = m_Content.alerts[index];
    const sColor tone = office_tone_color(alert.tone);
    const bool current = index == m_Current;
    m_Paint.Fill(r, current || index == m_HoverAlert ? ROW_HOVER_BG : ROW_BG);
    m_Paint.Outline(r, current ? sColor{0x4A, 0x3F, 0x55} : RULE, std::max(1, kit_px(1)));
    m_Paint.Fill(SDL_Rect{r.x, r.y, kit_px(3), r.h}, tone);

    const int mid = r.y + r.h / 2;
    const int size = kit_px(20);
    m_Paint.Icon(alert.icon.empty() ? "warning" : alert.icon, r.x + kit_px(18), mid - size / 2, size, tone);

    // the buttons, the first one on the right
    int text_right = r.x + r.w - kit_px(14);
    for (int a = 0; a < (int)alert.actions.size(); ++a) {
        const SDL_Rect b = ActionRect(index, a);
        const bool hover = m_Hover.what == EHit::ACTION && m_Hover.index == index && m_Hover.sub == a;
        const bool pressed = m_Pressed.what == EHit::ACTION && m_Pressed.index == index && m_Pressed.sub == a;
        const EKitButton look = current && a == 0 ? EKitButton::PRIMARY : EKitButton::SECONDARY;
        m_Paint.DrawButton(b, alert.actions[a].label, alert.actions[a].icon, look, hover, pressed && hover);
        text_right = std::min(text_right, b.x);
    }

    const int text_x = r.x + kit_px(52);
    const int width = std::max(0, text_right - kit_px(16) - text_x);
    cFont& title = m_Paint.Font(EFontWeight::SEMIBOLD, 15);
    cFont& detail = m_Paint.Font(EFontWeight::REGULAR, 13);
    m_Paint.DrawText(m_Paint.Fit(alert.title, title, width), title, TEXT_100, text_x, r.y + kit_px(11));
    m_Paint.DrawText(m_Paint.Fit(alert.detail, detail, width), detail, TEXT_300, text_x, r.y + kit_px(35));
}

void cOfficeView::draw_buildings() {
    const SDL_Rect& p = m_Buildings;
    if (p.h <= 0) return;
    m_Paint.Panel(p);
    draw_panel_header(p, "buildings", "Your buildings", -1, "Click a row to manage it", false);

    const int x = p.x + kit_px(PAD);
    const int w = p.w - 2 * kit_px(PAD) - (max_building_scroll() > 0 ? kit_px(14) : 0);
    const bool wide = w >= kit_px(WIDE_TABLE);
    // the columns, from the right: badges, profit, security, filth, girls
    const int badges_w = kit_px(wide ? 76 : 48);
    const int profit_w = kit_px(wide ? 96 : 80);
    const int number_w = kit_px(wide ? 120 : 64);
    const int girls_w = kit_px(wide ? 100 : 72);
    const int badges_x = x + w - badges_w;
    const int profit_right = badges_x - kit_px(16);
    const int security_x = profit_right - profit_w - number_w;
    const int filth_x = security_x - number_w;
    const int girls_x = filth_x - girls_w;
    const int name_w = girls_x - x - kit_px(12);

    cFont& head = m_Paint.Font(EFontWeight::BOLD, 11);
    const int head_y = p.y + kit_px(PANEL_HEADER_H) + kit_px(8) + kit_px(TABLE_HEAD_H) / 2;
    m_Paint.DrawTextMid("BUILDING", head, TEXT_300, x + kit_px(28), head_y);
    m_Paint.DrawTextMid(wide ? "GIRLS / ROOMS" : "GIRLS", head, TEXT_300, girls_x, head_y);
    m_Paint.DrawTextMid("FILTH", head, TEXT_300, filth_x, head_y);
    m_Paint.DrawTextMid(wide ? "SECURITY" : "SEC.", head, TEXT_300, security_x, head_y);
    m_Paint.DrawTextRightMid("PROFIT", head, TEXT_300, profit_right, head_y);

    const int top = table_rows_top();
    const int bottom = table_rows_bottom();
    cFont& name = m_Paint.Font(EFontWeight::SEMIBOLD, 15);
    cFont& number = m_Paint.Font(EFontWeight::MEDIUM, 15);
    cFont& pill = m_Paint.Font(EFontWeight::SEMIBOLD, 11);
    // a number, and a bar after it on wide screens
    auto number_with_bar = [&](int value, bool warn, int col_x, int mid) {
        m_Paint.DrawTextMid(std::to_string(value), number, warn ? WARN : TEXT_100, col_x, mid);
        if (wide) m_Paint.Bar(SDL_Rect{col_x + kit_px(36), mid - kit_px(2), kit_px(56), kit_px(4)}, (float)value / 100.f,
                              warn ? WARN : GAIN);
    };
    {
        cKitClip clip(SDL_Rect{p.x, top, p.w, bottom - top});
        for (int i = 0; i < (int)m_Content.buildings.size(); ++i) {
            const sOfficeBuilding& b = m_Content.buildings[i];
            const SDL_Rect r = BuildingRect(i);
            if (r.y + r.h < top || r.y > bottom) continue;
            const bool hover = m_Hover.what == EHit::BUILDING && m_Hover.index == i;
            if (hover) {
                if (const cNineSlice& image = window_manager().GetUIKit().get("row_hover")) {
                    image.Draw(r.x, r.y, r.w, r.h, kit_theme().ui_scale());
                } else {
                    m_Paint.Fill(r, ROW_HOVER_BG);
                }
            } else if (i % 2 == 1) {
                m_Paint.FillAlpha(r, ROW_BG, 160);
            }
            const int mid = r.y + r.h / 2;
            const int size = kit_px(18);
            m_Paint.Icon(b.icon.empty() ? "buildings" : b.icon, x + kit_px(2), mid - size / 2, size, b.active ? BRASS : TEXT_300);

            // the name, and "Active" after it for the building the other screens show
            const int pill_w = b.active ? m_Paint.Width("Active", pill) + kit_px(16) : 0;
            const int room = name_w - kit_px(28) - (pill_w > 0 ? pill_w + kit_px(10) : 0);
            const int nw = m_Paint.DrawTextMid(m_Paint.Fit(b.name, name, std::max(0, room)), name, TEXT_100, x + kit_px(28), mid);
            if (b.active) {
                SDL_Rect pr{x + kit_px(28) + nw + kit_px(10), mid - kit_px(10), pill_w, kit_px(20)};
                m_Paint.FillAlpha(pr, BRASS, 40);
                m_Paint.Outline(pr, BRASS, std::max(1, kit_px(1)));
                m_Paint.DrawTextMid("Active", pill, BRASS, pr.x + kit_px(8), mid);
            }

            m_Paint.DrawTextMid(std::to_string(b.girls) + " / " + std::to_string(b.rooms), number,
                                b.girls >= b.rooms && b.rooms > 0 ? TEXT_100 : TEXT_200, girls_x, mid);
            number_with_bar(b.filth, b.dirty, filth_x, mid);
            number_with_bar(b.security, b.unsafe, security_x, mid);
            const std::string profit = signed_gold(b.profit);
            m_Paint.DrawTextRightMid(profit, number, profit_color(b.profit), profit_right, mid);

            const int bsize = kit_px(16);
            auto badges = badges_of(b);
            int bx = r.x + r.w - kit_px(8) - bsize;
            for (int k = (int)badges.size() - 1; k >= 0; --k) {
                m_Paint.Icon(badges[k].icon, bx, mid - bsize / 2, bsize, badges[k].color);
                bx -= bsize + kit_px(6);
            }
        }
    }
    if (m_Content.buildings.empty()) {
        cFont& font = m_Paint.Font(EFontWeight::REGULAR, 13);
        m_Paint.DrawText("You own no buildings yet. The town has some for sale.", font, TEXT_300, x, top + kit_px(12));
    }
    if (max_building_scroll() > 0) {
        draw_scrollbar(SDL_Rect{p.x + p.w - kit_px(PAD) - kit_px(6), top, kit_px(6), bottom - top}, m_BuildingScroll,
                       max_building_scroll(), (int)m_Content.buildings.size() * kit_px(ROW_H));
    }

    // the totals
    int girls = 0, rooms = 0;
    long profit = 0;
    for (const auto& b : m_Content.buildings) {
        girls += b.girls;
        rooms += b.rooms;
        profit += b.profit;
    }
    const int total_y = bottom + kit_px(4);
    m_Paint.Fill(SDL_Rect{x, total_y, p.w - 2 * kit_px(PAD), std::max(1, kit_px(1))}, RULE);
    const int mid = total_y + kit_px(TOTAL_H) / 2;
    const int n = (int)m_Content.buildings.size();
    cFont& total = m_Paint.Font(EFontWeight::SEMIBOLD, 15);
    m_Paint.DrawTextMid(std::to_string(n) + (n == 1 ? " building" : " buildings"), total, TEXT_200, x + kit_px(2), mid);
    m_Paint.DrawTextMid(std::to_string(girls) + " / " + std::to_string(rooms), total, TEXT_200, girls_x, mid);
    const std::string sum = signed_gold(profit);
    m_Paint.DrawTextRightMid(sum, total, profit_color(profit), profit_right, mid);
}

void cOfficeView::draw_money_column(const std::vector<sOfficeMoney>& lines, const std::string& title, const SDL_Rect& r,
                                    long scale, const sColor& color) {
    cFont& head = m_Paint.Font(EFontWeight::BOLD, 11);
    cFont& label = m_Paint.Font(EFontWeight::REGULAR, 13);
    cFont& value = m_Paint.Font(EFontWeight::MEDIUM, 14);
    m_Paint.DrawText(upper(title), head, TEXT_300, r.x, r.y);
    const int line_h = kit_px(26);
    int y = r.y + kit_px(24);
    const int label_w = r.w * 40 / 100;
    const int value_w = kit_px(64);
    const int bar_x = r.x + label_w + kit_px(8);
    const int bar_w = std::max(0, r.x + r.w - value_w - kit_px(12) - bar_x);
    if (lines.empty()) {
        m_Paint.DrawText("Nothing", label, TEXT_500, r.x, y + kit_px(4));
        return;
    }
    for (const auto& line : lines) {
        if (y + line_h > r.y + r.h) break;
        const int mid = y + line_h / 2;
        m_Paint.DrawTextMid(m_Paint.Fit(line.label, label, label_w), label, TEXT_200, r.x, mid);
        m_Paint.Bar(SDL_Rect{bar_x, mid - kit_px(3), bar_w, kit_px(6)},
                    scale > 0 ? (float)line.value / (float)scale : 0.f, color);
        const std::string amount = with_thousands(line.value);
        m_Paint.DrawTextRightMid(amount, value, TEXT_100, r.x + r.w, mid);
        y += line_h;
    }
}

void cOfficeView::draw_finance() {
    const SDL_Rect& p = m_Finance;
    if (p.h <= 0) return;
    const sOfficeFinance& f = m_Content.finance;
    m_Paint.Panel(p);
    draw_panel_header(p, "coins", "Last week", -1, f.note, false);

    const int x = p.x + kit_px(PAD);
    const int w = p.w - 2 * kit_px(PAD);
    int y = p.y + kit_px(PANEL_HEADER_H) + kit_px(16);
    cFont& label = m_Paint.Font(EFontWeight::MEDIUM, 13);
    cFont& big = m_Paint.Font(EFontWeight::SEMIBOLD, 28);
    struct sBig { const char* icon; const char* label; std::string value; sColor color; };
    const sBig numbers[] = {
            {"arrow-down", "Income", with_thousands(f.income), TEXT_100},
            {"arrow-up", "Expenses", with_thousands(f.expenses), TEXT_100},
            {"profit", "Profit", signed_gold(f.profit), profit_color(f.profit)},
    };
    const int col = std::min(kit_px(190), w / 3);
    for (int i = 0; i < 3; ++i) {
        const int cx = x + i * col;
        const int size = kit_px(14);
        m_Paint.Icon(numbers[i].icon, cx, y + kit_px(2), size, TEXT_300);
        m_Paint.DrawText(numbers[i].label, label, TEXT_300, cx + size + kit_px(6), y);
        m_Paint.DrawText(numbers[i].value, big, numbers[i].color, cx, y + kit_px(20));
    }
    y += kit_px(76);

    cFont& small = m_Paint.Font(EFontWeight::REGULAR, 12);
    const int note_h = kit_px(22);
    const int columns_bottom = p.y + p.h - kit_px(16) - note_h;
    if (f.income == 0 && f.expenses == 0 && f.income_by.empty() && f.expenses_by.empty()) {
        m_Paint.DrawText("Nothing was earned or spent in your buildings last week.", small, TEXT_300, x, y + kit_px(8));
    } else {
        long scale = 0;
        for (const auto& line : f.income_by) scale = std::max(scale, line.value);
        for (const auto& line : f.expenses_by) scale = std::max(scale, line.value);
        const int gap = kit_px(32);
        const int cw = (w - gap) / 2;
        draw_money_column(f.income_by, "Where the money came from", SDL_Rect{x, y, cw, columns_bottom - y}, scale, GAIN);
        draw_money_column(f.expenses_by, "Where it went", SDL_Rect{x + cw + gap, y, cw, columns_bottom - y}, scale, LOSS);
    }
    std::string note = "Gangs, bribes and taxes are paid from your gold and are not counted here.";
    if (f.goods > 0) note = "With goods for your store worth " + with_thousands(f.goods) + ". " + note;
    m_Paint.DrawText(m_Paint.Fit(note, small, w),
                     small, TEXT_500, x, p.y + p.h - kit_px(14) - note_h + kit_px(4));
}

void cOfficeView::draw_guide() {
    const SDL_Rect& p = m_Finance;
    if (p.h <= 0) return;
    const auto& steps = m_Content.guide;
    int done = 0;
    for (const auto& step : steps) done += step.done ? 1 : 0;
    m_Paint.Panel(p);
    draw_panel_header(p, "flag", "Getting started", -1,
                      std::to_string(done) + " of " + std::to_string(steps.size()) + " done \xC2\xB7 they tick themselves",
                      false);

    // the first step that is not done yet is the one to do now
    int now = -1;
    for (int i = 0; i < (int)steps.size(); ++i) {
        if (!steps[i].done) {
            now = i;
            break;
        }
    }
    const bool roomy = guide_row_h() >= kit_px(52);
    cFont& title = m_Paint.Font(EFontWeight::SEMIBOLD, 14);
    cFont& text = m_Paint.Font(EFontWeight::REGULAR, 12);
    cFont& number = m_Paint.Font(EFontWeight::BOLD, 12);
    for (int i = 0; i < (int)steps.size(); ++i) {
        const sOfficeGuideStep& step = steps[i];
        const SDL_Rect r = GuideStepRect(i);
        const bool current = i == now;
        if (current) {
            m_Paint.Fill(r, ROW_HOVER_BG);
            m_Paint.Fill(SDL_Rect{r.x, r.y, kit_px(3), r.h}, BRASS);
        }
        const int mid = r.y + r.h / 2;
        // a tick, or the step's number in a ring
        const int size = kit_px(22);
        const int cx = r.x + kit_px(16);
        SDL_Rect ring{cx, mid - size / 2, size, size};
        if (step.done) {
            m_Paint.Icon("check", cx + kit_px(2), mid - kit_px(9), kit_px(18), GAIN);
        } else {
            m_Paint.Outline(ring, current ? BRASS : TEXT_500, std::max(1, kit_px(1)));
            const std::string n = std::to_string(i + 1);
            m_Paint.DrawTextMid(n, number, current ? BRASS : TEXT_300, cx + (size - m_Paint.Width(n, number)) / 2, mid);
        }

        int text_right = r.x + r.w - kit_px(10);
        for (int a = 0; a < (int)step.actions.size(); ++a) {
            const SDL_Rect b = GuideActionRect(i, a);
            if (b.w <= 0) continue;
            const bool hover = m_Hover.what == EHit::GUIDE_ACTION && m_Hover.index == i && m_Hover.sub == a;
            const bool pressed = m_Pressed.what == EHit::GUIDE_ACTION && m_Pressed.index == i && m_Pressed.sub == a;
            const EKitButton look = current && a == 0 ? EKitButton::PRIMARY : EKitButton::SECONDARY;
            m_Paint.DrawButton(b, step.actions[a].label, step.actions[a].icon, look, hover, pressed && hover);
            text_right = std::min(text_right, b.x);
        }
        const int tx = cx + size + kit_px(14);
        const int width = std::max(0, text_right - kit_px(12) - tx);
        const sColor title_color = step.done ? TEXT_300 : TEXT_100;
        if (roomy && !step.done) {
            m_Paint.DrawText(m_Paint.Fit(step.title, title, width), title, title_color, tx, mid - kit_px(18));
            m_Paint.DrawText(m_Paint.Fit(step.text, text, width), text, TEXT_300, tx, mid + kit_px(2));
        } else {
            m_Paint.DrawTextMid(m_Paint.Fit(step.title, title, width), title, title_color, tx, mid);
        }
    }
}

void cOfficeView::draw_card(int index, const sOfficeCard& card, const SDL_Rect& r) {
    m_Paint.Panel(r, "card");
    const int pad = kit_px(CARD_PAD);
    const int x = r.x + pad;
    const int w = r.w - 2 * pad;
    int y = r.y + pad;

    // kicker, title, subtitle
    const int size = kit_px(14);
    m_Paint.Icon(card.icon, x, y + kit_px(1), size, BRASS);
    cFont& kicker = m_Paint.Font(EFontWeight::BOLD, 11);
    m_Paint.DrawText(m_Paint.Fit(upper(card.kicker), kicker, w - size - kit_px(8)), kicker, TEXT_300,
                     x + size + kit_px(8), y + kit_px(1));
    y += kit_px(24);
    cFont& title = m_Paint.Font(EFontWeight::SEMIBOLD, 20);
    m_Paint.DrawText(m_Paint.Fit(card.title, title, w), title, card.title_color, x, y);
    y += kit_px(26);
    cFont& sub = m_Paint.Font(EFontWeight::REGULAR, 12);
    if (!card.subtitle.empty()) {
        m_Paint.DrawText(m_Paint.Fit(card.subtitle, sub, w), sub, TEXT_300, x, y + kit_px(2));
        y += kit_px(18);
    }
    y += kit_px(10);
    m_Paint.Fill(SDL_Rect{x, y, w, std::max(1, kit_px(1))}, RULE);
    y += kit_px(10);

    // the bottom: widgets of the screen, buttons, a progress bar
    int footer = r.y + r.h - pad;
    if (card.widget_rows > 0) footer = CardWidgets(index).y - kit_px(8);
    for (int a = 0; a < (int)card.actions.size(); ++a) {
        const SDL_Rect b = CardActionRect(index, a);
        const bool hover = m_Hover.what == EHit::CARD_ACTION && m_Hover.index == index && m_Hover.sub == a;
        const bool pressed = m_Pressed.what == EHit::CARD_ACTION && m_Pressed.index == index && m_Pressed.sub == a;
        m_Paint.DrawButton(b, card.actions[a].label, card.actions[a].icon, EKitButton::SECONDARY, hover, pressed && hover);
        footer = std::min(footer, b.y - kit_px(8));
    }
    if (card.progress >= 0.f) {
        const int bar_y = footer - kit_px(28);
        m_Paint.Bar(SDL_Rect{x, bar_y, w, kit_px(6)}, card.progress, card.progress >= 1.f ? GAIN : BRASS);
        cFont& small = m_Paint.Font(EFontWeight::REGULAR, 12);
        m_Paint.DrawText(card.progress_left, small, TEXT_300, x, bar_y + kit_px(10));
        m_Paint.DrawTextRight(card.progress_right, small, TEXT_300, x + w, bar_y + kit_px(10));
        footer = bar_y - kit_px(10);
    }

    // the lines, as many as fit
    cFont& label = m_Paint.Font(EFontWeight::REGULAR, 13);
    const int line_h = kit_px(CARD_LINE_H);
    const int fits = std::max(0, (footer - y) / line_h);
    const int n = (int)card.lines.size();
    const int shown = n > fits ? std::max(0, fits - 1) : n;
    for (int i = 0; i < shown; ++i) {
        const sOfficeLine& line = card.lines[i];
        const int mid = y + line_h / 2;
        const int dot = kit_px(6);
        m_Paint.Fill(SDL_Rect{x, mid - dot / 2, dot, dot}, line.dot);
        const int vw = m_Paint.Width(line.value, label);
        const int lw = std::max(0, w - kit_px(14) - std::min(vw, w / 2) - kit_px(8));
        m_Paint.DrawTextMid(m_Paint.Fit(line.label, label, lw), label, TEXT_200, x + kit_px(14), mid);
        const std::string& value = m_Paint.Fit(line.value, label, w / 2);
        m_Paint.DrawTextRightMid(value, label, line.value_color, x + w, mid);
        y += line_h;
    }
    if (shown < n && fits > 0) {
        m_Paint.DrawTextMid("+" + std::to_string(n - shown) + " more", label, TEXT_500, x + kit_px(14), y + line_h / 2);
    }
}
