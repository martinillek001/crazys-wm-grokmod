/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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

#ifndef WM_CTOAST_H
#define WM_CTOAST_H

#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/fwd.hpp"

class cUIKit;

/// How a toast looks and how long it stays.
enum class EToastKind {
    INFO,       ///< news; goes away after 4 seconds
    SUCCESS,    ///< something worked; goes away after 4 seconds
    WARNING,    ///< something did not work; goes away after 6 seconds
    DANGER      ///< an error; stays until it is closed
};

/// The name of the kit icon that shows a toast's kind.
const char* toast_icon(EToastKind kind);
/// The colour of a toast's icon.
sColor toast_color(EToastKind kind);

/// Maps the colours of message boxes (COLOR_WARNING, COLOR_POSITIVE, ...) to toast kinds.
EToastKind toast_kind_from_color(int color);

/// A short message that does not block the game.
struct sToast {
    EToastKind kind;
    std::string title;
    std::string text;

    bool operator==(const sToast& other) const {
        return kind == other.kind && title == other.title && text == other.text;
    }
};

/// Splits a message into a toast: the first line becomes the title, the rest the text.
sToast make_toast(EToastKind kind, const std::string& message);

/*!
 * \brief Decides which toasts show and for how long. It does not draw anything, so it can be tested on its own.
 * \details At most four toasts show at once; more wait in line. A toast that is already showing is not added
 * again, its time starts over instead. A toast does not run out while the mouse is on it.
 */
class cToastQueue {
public:
    static constexpr std::size_t MAX_VISIBLE = 4;

    /// Milliseconds a toast of this kind stays, or 0 if it stays until closed.
    static std::uint32_t duration(EToastKind kind);

    void Push(sToast toast, std::uint32_t now);
    /// Removes the toasts whose time is up. The toast at index `hovered` (-1 for none) does not run out.
    void Update(std::uint32_t now, int hovered = -1);
    /// Closes the visible toast at `index`.
    void Close(std::size_t index, std::uint32_t now);
    void Clear();

    /// The visible toasts, oldest first.
    std::vector<sToast> visible() const;
    std::size_t num_visible() const { return m_Visible.size(); }
    std::size_t num_waiting() const { return m_Waiting.size(); }

private:
    struct sEntry {
        sToast toast;
        std::uint32_t since;
    };
    void fill(std::uint32_t now);

    std::vector<sEntry> m_Visible;
    std::deque<sToast> m_Waiting;
};

/// A toast in the message log.
struct sToastLogEntry {
    sToast toast;
    std::string stamp;      ///< when it came, in the game's words ("Week 3"); may be empty
    int count = 1;          ///< how often it came in a row
};

/*!
 * \brief Keeps the latest toasts, so that they can be read again after they are gone from the screen.
 * \details The same toast twice in a row (with the same stamp) is kept once, with a count. The oldest entries go
 * when there are more than MAX_ENTRIES.
 */
class cToastLog {
public:
    static constexpr std::size_t MAX_ENTRIES = 50;

    void Add(sToast toast, std::string stamp = {});
    /// The entries, newest first.
    const std::deque<sToastLogEntry>& entries() const { return m_Entries; }
    /// How many of the newest entries came since MarkRead().
    std::size_t unread() const { return m_Unread; }
    void MarkRead();
    void Clear();
    /// Goes up whenever the log changes, so that a view knows when to draw it again.
    std::size_t version() const { return m_Version; }

private:
    std::deque<sToastLogEntry> m_Entries;
    std::size_t m_Unread = 0;
    std::size_t m_Version = 0;
};

/// Places toasts of the given heights in the bottom right corner of the screen, the newest (last) at the bottom.
/// All values are in screen pixels.
std::vector<SDL_Rect> layout_toasts(const std::vector<int>& heights, int width, int gap, int margin,
                                    int screen_w, int screen_h);

/*!
 * \brief Draws toasts with the UI kit: a coloured box, an icon, a bold title, an optional text and a close mark.
 */
class cToastView {
public:
    cToastView(CGraphics& gfx, const cTheme& theme, cUIKit& kit);

    /// Draws `toasts` (oldest first) and returns where each one went. They are at the bottom right, or at the top
    /// right, below the HUD, while a dialog is at the bottom.
    std::vector<SDL_Rect> Draw(const std::vector<sToast>& toasts, bool at_top = false);

    /// Where `toasts` would go, without drawing them.
    std::vector<SDL_Rect> Layout(const std::vector<sToast>& toasts, bool at_top = false);

private:
    struct sPiece {
        cSurface surface;
        int x;
        int y;
    };
    struct sPrepared {
        sToast toast;
        std::vector<sPiece> pieces;
        int height;
    };
    const sPrepared& prepare(const sToast& toast);

    CGraphics* m_GFX;
    const cTheme* m_Theme;
    cUIKit* m_Kit;
    cFont m_TitleFont;
    cFont m_TextFont;
    std::vector<sPrepared> m_Cache;
};

#endif //WM_CTOAST_H
