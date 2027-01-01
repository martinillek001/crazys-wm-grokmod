// Path 0: the same windows with what the game has today (SDL2, cKitPainter and the pictures of the kit).
// Every position is worked out by hand.
#include "demo.h"
#include <algorithm>
#include <sstream>
#include "interface/CGraphics.h"
#include "interface/cNineSlice.h"
#include "interface/cWindowManager.h"
#include "screens/cKitPainter.h"

namespace {
    using namespace kit_color;

    class cKitUi : public iDemoUi {
        enum { NOTHING, MESSAGE, CHOICE, CONFIRM } m_State = NOTHING;
        cKitPainter m_P;
        std::string m_Before, m_Text, m_Question;
        std::vector<std::string> m_Options, m_Prices;
        sConfirm m_Confirm;
        std::function<void()> m_OnClosed;
        std::function<void(int)> m_OnChoice;
        std::function<void(bool)> m_OnAnswer;
        std::vector<SDL_Rect> m_Hits;           // the options or buttons of the last frame
        int m_Active = 0;
        cSurface m_Picture;
        std::string m_PictureFile;

        void ShowMessage(std::string text, std::function<void()> cb) override {
            m_Before = std::move(m_Text);
            m_Text = std::move(text);
            m_OnClosed = std::move(cb);
            m_Active = 0;
            m_State = MESSAGE;
        }
        void ShowChoice(std::string q, std::vector<std::string> o, std::function<void(int)> cb) override {
            m_Question = q.empty() ? "What do you do?" : std::move(q);
            m_Options = std::move(o);
            m_Prices.clear();
            for (auto& option : m_Options) m_Prices.push_back(take_price(option));
            m_OnChoice = std::move(cb);
            m_Active = 0;
            m_State = CHOICE;
        }
        void ShowConfirm(const sConfirm& c, std::function<void(bool)> cb) override {
            m_Confirm = c;
            m_OnAnswer = std::move(cb);
            m_Active = 0;
            m_State = CONFIRM;
        }
        void Answer(int i) {
            const auto state = m_State;
            m_State = NOTHING;
            if (state == MESSAGE) { auto cb = std::move(m_OnClosed); cb(); }
            else if (state == CHOICE) { auto cb = std::move(m_OnChoice); cb(i); }
            else if (state == CONFIRM) { auto cb = std::move(m_OnAnswer); cb(i == 1); }
        }
        void Key(SDL_Keycode key) override {
            const int n = m_State == CHOICE ? (int)m_Options.size() : m_State == CONFIRM ? 2 : 1;
            if (key == SDLK_RETURN) Answer(m_Active);
            else if (key == SDLK_DOWN || key == SDLK_RIGHT || key == SDLK_TAB) m_Active = (m_Active + 1) % n;
            else if (key == SDLK_UP || key == SDLK_LEFT) m_Active = (m_Active + n - 1) % n;
            else if (key == SDLK_ESCAPE && m_State == CONFIRM) Answer(0);
            else if (m_State == CHOICE && key >= SDLK_1 && key < SDLK_1 + n) Answer(key - SDLK_1);
        }
        int Hit(int x, int y) const {
            SDL_Point p{x, y};
            for (std::size_t i = 0; i < m_Hits.size(); ++i) if (SDL_PointInRect(&p, &m_Hits[i])) return (int)i;
            return -1;
        }
        void Mouse(int x, int y) override { if (const int i = Hit(x, y); i >= 0) m_Active = i; }
        void Click(int x, int y) override { if (const int i = Hit(x, y); i >= 0) Answer(i); }

        // A text with the name of the speaker in bold, wrapped by hand, because cFont knows only one style for a
        // text. Returns the height.
        int Paragraph(const std::string& text, int size, const sColor& color, int x, int y, int width, bool draw = true) {
            cFont& plain = m_P.Font(EFontWeight::REGULAR, size);
            cFont& bold = m_P.Font(EFontWeight::SEMIBOLD, size);
            const int line = plain.GetFontLineSkip() * 5 / 4;
            const int space = m_P.Width(" ", plain);
            std::size_t bold_left = speaker(text).size();
            int cx = x, cy = y;
            std::istringstream words(text);
            for (std::string word; words >> word;) {
                cFont& font = bold_left > 0 ? bold : plain;
                bold_left -= std::min(bold_left, word.size() + 1);
                const int w = m_P.Width(word, font);
                if (cx > x && cx + w > x + width) { cx = x; cy += line; }
                if (draw) m_P.DrawText(word, font, color, cx, cy);
                cx += w + space;
            }
            return cy + line - y;
        }
        void Box(const SDL_Rect& r, const char* look) {
            m_P.Panel(r, "shadow_e3_r12");
            m_P.Panel(r, look);
        }
        void DangerButton(const SDL_Rect& r, const std::string& label) {    // the painter has no red button yet
            m_P.Panel(r, "btn_danger_normal_m");
            cFont& font = m_P.Font(EFontWeight::SEMIBOLD, 15);
            const int w = kit_px(26) + m_P.Width(label, font), x = r.x + (r.w - w) / 2, mid = r.y + r.h / 2;
            m_P.Icon("sell", x, mid - kit_px(10), kit_px(20), TEXT_100);
            m_P.DrawTextMid(label, font, TEXT_100, x + kit_px(26), mid);
        }

        void DrawEvent() {
            auto& gfx = window_manager().GetGraphics();
            const int W = std::min(kit_px(1600), gfx.GetWidth() * 94 / 100), pad = kit_px(24), pic_w = kit_px(300);
            const int x = (gfx.GetWidth() - W) / 2, tx = x + pad + pic_w + pad, tw = W - pic_w - 3 * pad;
            const int row = kit_px(52), gap = kit_px(8);
            const int before = m_Before.empty() ? 0 : Paragraph(m_Before, 15, TEXT_300, 0, 0, tw, false) + kit_px(8);
            const int text = Paragraph(m_Text, 19, TEXT_100, 0, 0, tw, false);
            const int lower = m_State == CHOICE ? kit_px(40) + (int)m_Options.size() * (row + gap) : kit_px(64);
            const int H = std::max(kit_px(430), 2 * pad + kit_px(32) + before + text + kit_px(12) + lower);
            const SDL_Rect box{x, gfx.GetHeight() - kit_px(36) - H, W, H};
            Box(box, "card");

            // the picture, cut to its frame, with the name on a dark strip
            const SDL_Rect frame{x + pad, box.y + pad, pic_w, H - 2 * pad};
            if (m_PictureFile != picture) {
                sLoadImageParams params;
                m_Picture = gfx.LoadImage(picture, params);
                m_PictureFile = picture;
            }
            if (m_Picture) {
                const float scale = std::max((float)frame.w / m_Picture.GetWidth(), (float)frame.h / m_Picture.GetHeight());
                SDL_Rect src{0, 0, (int)(frame.w / scale), (int)(frame.h / scale)};
                src.x = (m_Picture.GetWidth() - src.w) / 2;
                src.y = (m_Picture.GetHeight() - src.h) / 2;
                m_Picture.DrawScaled(frame.x, frame.y, frame.w, frame.h, &src);
            }
            const int strip = kit_px(110);
            for (int i = 0; i < strip; ++i) {       // a gradient, line by line
                m_P.FillAlpha({frame.x, frame.y + frame.h - 1 - i, frame.w, 1}, BG_900, (Uint8)(235 - 235 * i / strip));
            }
            m_P.DrawText(who, m_P.Font(EFontWeight::SEMIBOLD, 17), TEXT_100, frame.x + kit_px(14), frame.y + frame.h - kit_px(54));
            m_P.DrawText(about, m_P.Font(EFontWeight::REGULAR, 14), TEXT_300, frame.x + kit_px(14), frame.y + frame.h - kit_px(30));
            m_P.Outline(frame, RULE);

            int y = box.y + pad;
            m_P.DrawText(place, m_P.Font(EFontWeight::SEMIBOLD, 13), BRASS, tx, y);
            y += kit_px(32);
            if (before) y += Paragraph(m_Before, 15, TEXT_300, tx, y, tw) + kit_px(8);
            y += Paragraph(m_Text, 19, TEXT_100, tx, y, tw) + kit_px(12);
            m_Hits.clear();
            if (m_State == MESSAGE) {
                const SDL_Rect r{x + W - pad - kit_px(160), box.y + H - pad - kit_px(40), kit_px(160), kit_px(40)};
                m_P.DrawButton(r, "Continue", "arrow-right", EKitButton::PRIMARY, false, false);
                m_Hits.push_back(r);
                return;
            }
            cFont& semi = m_P.Font(EFontWeight::SEMIBOLD, 16);
            const int qw = m_P.DrawText(m_Question, semi, TEXT_100, tx, y);
            m_P.Fill({tx + qw + kit_px(12), y + kit_px(11), tw - qw - kit_px(12), 1}, RULE);
            y += kit_px(36);
            for (int i = 0; i < (int)m_Options.size(); ++i) {
                const SDL_Rect r{tx, y, tw, row};
                m_P.Fill(r, ROW_BG);
                m_P.Outline(r, RULE);
                if (i == m_Active) m_P.Panel(r, "row_selected");
                const int mid = r.y + r.h / 2;
                m_P.DrawKey(std::to_string(i + 1), r.x + kit_px(14), mid - kit_px(10));
                int right = r.x + r.w - kit_px(14);
                if (!m_Prices[i].empty()) {
                    right -= m_P.DrawTextRightMid(m_Prices[i], m_P.Font(EFontWeight::SEMIBOLD, 15), BRASS, right, mid) + kit_px(26);
                    m_P.Icon("gold", right, mid - kit_px(10), kit_px(20), BRASS);
                    right -= kit_px(12);
                }
                cFont& font = m_P.Font(i == m_Active ? EFontWeight::SEMIBOLD : EFontWeight::REGULAR, 16);
                const int left = r.x + kit_px(50);
                m_P.DrawTextMid(m_P.Fit(m_Options[i], font, right - left), font, TEXT_100, left, mid);
                m_Hits.push_back(r);
                y += row + gap;
            }
        }

        void DrawConfirm() {
            auto& gfx = window_manager().GetGraphics();
            const int W = kit_px(520), pad = kit_px(24), head = kit_px(48), row = kit_px(30);
            const int H = head + pad + kit_px(64) + (int)m_Confirm.lines.size() * row + kit_px(28) + kit_px(40) + pad;
            const SDL_Rect box{(gfx.GetWidth() - W) / 2, (gfx.GetHeight() - H) / 2, W, H};
            Box(box, "panel_header");
            m_P.Icon(m_Confirm.icon, box.x + pad, box.y + (head - kit_px(20)) / 2, kit_px(20), LOSS);
            m_P.DrawTextMid(m_Confirm.title, m_P.Heading(20), TEXT_100, box.x + pad + kit_px(32), box.y + head / 2);
            int y = box.y + head + pad;
            m_P.Icon("girls", box.x + pad + kit_px(6), y + kit_px(6), kit_px(36), BRASS);
            m_P.DrawText(m_Confirm.name, m_P.Font(EFontWeight::SEMIBOLD, 18), TEXT_100, box.x + pad + kit_px(64), y);
            m_P.DrawText(m_Confirm.subtitle, m_P.Font(EFontWeight::REGULAR, 14), TEXT_300, box.x + pad + kit_px(64), y + kit_px(26));
            y += kit_px(64);
            for (auto& line : m_Confirm.lines) {
                const sColor& color = line.mood == sConfirm::sLine::GOOD ? GAIN : line.mood == sConfirm::sLine::BAD ? LOSS : WARN;
                m_P.Icon(line.icon, box.x + pad, y + kit_px(4), kit_px(20), color);
                m_P.DrawTextMid(line.text, m_P.Font(EFontWeight::REGULAR, 16), TEXT_100, box.x + pad + kit_px(32), y + row / 2);
                y += row;
            }
            const int by = box.y + H - pad - kit_px(40), bw = kit_px(130), dw = kit_px(180);
            const SDL_Rect safe{box.x + pad, by, bw, kit_px(40)}, danger{box.x + W - pad - dw, by, dw, kit_px(40)};
            m_P.DrawButton(safe, m_Confirm.safe, "", EKitButton::SECONDARY, m_Active == 0, false);
            m_P.DrawKey("Esc", safe.x + safe.w + kit_px(12), by + kit_px(10));
            DangerButton(danger, m_Confirm.danger);
            m_P.Panel(m_Active == 0 ? safe : danger, "focus_ring_r4");
            m_Hits = {safe, danger};
        }

        void Draw() override {
            if (m_State == NOTHING) return;
            m_P.BeginFrame();
            auto& gfx = window_manager().GetGraphics();
            m_P.FillAlpha({0, 0, gfx.GetWidth(), gfx.GetHeight()}, BG_900, 130);
            if (m_State == CONFIRM) DrawConfirm(); else DrawEvent();
        }
    };
}
std::unique_ptr<iDemoUi> make_kit_ui() { return std::make_unique<cKitUi>(); }
