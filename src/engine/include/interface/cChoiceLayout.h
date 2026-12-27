/*
 * Copyright 2019-2023, The Pink Petal Development Team.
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
#pragma once

#include <algorithm>

/// The geometry of the list of choices (cChoice). It does not depend on SDL, so that it can be tested.
///
///   +-----------------------------+   <- header (the question)
///   +-------------------+---------+
///   | list entries      | up      |   <- 1 pixel border all around
///   |                   |         |
///   |                   | down    |
///   +-------------------+---------+
///
/// If the list does not fit on the screen, the scroll column (with the up/down buttons) is added to the right of the
/// entries; the entries themselves are as wide as without a scroll bar.
namespace choice_layout {
    constexpr int BORDER = 1;
    constexpr int BUTTON_SIZE = 16;
    constexpr int SCROLL_WIDTH = BUTTON_SIZE + 2;     // the buttons plus one pixel of space on each side
    constexpr int SCREEN_MARGIN = 8;                  // the whole list keeps this distance to the screen edges

    struct sRect {
        int x = 0, y = 0, w = 0, h = 0;
        bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    };

    struct sLayout {
        int num_options = 0;
        int line_height = 1;
        int text_width = 0;       // width of the entries
        int scroll_width = 0;     // width of the scroll column, 0 if all entries fit
        int list_width = 0;       // inside the border
        int list_height = 0;      // inside the border
        int num_visible = 0;      // number of entries that are visible at once
        int header_height = 0;
        sRect border;             // the whole list, including the border
        sRect header;             // the question, directly above the border
        sRect list;               // the entries (and the scroll column), inside the border

        bool scrollable() const { return scroll_width > 0; }
        int max_position() const { return std::max(0, num_options - num_visible); }

        sRect entry(int slot) const { return {list.x, list.y + slot * line_height, text_width, line_height}; }
        sRect up_button() const { return {list.x + text_width + 1, list.y, BUTTON_SIZE, BUTTON_SIZE}; }
        sRect down_button() const {
            return {list.x + text_width + 1, list.y + list_height - BUTTON_SIZE, BUTTON_SIZE, BUTTON_SIZE};
        }
    };

    /// The width of the entries. They are as wide as the widest option or question, as far as the screen allows
    /// (the room for the scroll column is always kept free).
    constexpr int QUESTION_PERCENT = 40;    ///< of the width of the screen, at most, for the question
    inline int text_width(int widest_option, int question_width, int screen_width) {
        int available = std::max(1, screen_width - 2 * BORDER - SCROLL_WIDTH);
        // a long question is wrapped, so that it can be read and leaves room for a picture beside it
        const int question = std::min(question_width, std::max(1, screen_width * QUESTION_PERCENT / 100));
        return std::clamp(std::max(widest_option, question), 1, available);
    }

    /// Computes the whole layout. The header (the question) is placed above the list, and the two together are
    /// centered on the screen.
    inline sLayout compute(int num_options, int line_height, int text_width, int header_height, int screen_width,
                           int screen_height) {
        sLayout l;
        l.num_options = num_options;
        l.line_height = std::max(1, line_height);
        l.text_width = std::max(1, text_width);
        l.header_height = std::max(0, header_height);

        // the room that is left for the entries
        int available = screen_height - 2 * SCREEN_MARGIN - 2 * BORDER - l.header_height;
        int needed = std::max(1, num_options) * l.line_height;
        if (needed <= available) {
            l.num_visible = std::max(1, num_options);
            l.list_height = needed;
        } else {
            // the two buttons need to fit in the scroll column, even if the screen is tiny
            int min_visible = (2 * BUTTON_SIZE + l.line_height - 1) / l.line_height;
            l.num_visible = std::max(min_visible, available / l.line_height);
            l.list_height = l.num_visible * l.line_height;
            l.scroll_width = SCROLL_WIDTH;
        }
        l.list_width = l.text_width + l.scroll_width;

        int border_w = l.list_width + 2 * BORDER;
        int border_h = l.list_height + 2 * BORDER;
        int x = (screen_width - border_w) / 2;
        int y = (screen_height - (l.header_height + border_h)) / 2;
        l.header = {x, y, border_w, l.header_height};
        l.border = {x, y + l.header_height, border_w, border_h};
        l.list = {l.border.x + BORDER, l.border.y + BORDER, l.list_width, l.list_height};
        return l;
    }

    /// Keeps the position of the first visible entry in the range of valid values.
    inline int clamp_position(int position, int num_options, int num_visible) {
        return std::clamp(position, 0, std::max(0, num_options - num_visible));
    }

    /// Moves the position of the first visible entry by the least amount necessary to make `index` visible.
    inline int scroll_to_show(int position, int index, int num_options, int num_visible) {
        if (index < position)
            position = index;
        else if (index >= position + num_visible)
            position = index - num_visible + 1;
        return clamp_position(position, num_options, num_visible);
    }
}
