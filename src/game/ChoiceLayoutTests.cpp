/*
 * Tests for the geometry of the list of choices (see cChoice). The list needs a scroll bar if it does not fit on the
 * screen; text, scroll buttons, border and question must never overlap or leave the screen.
 */

#include <cstdlib>
#include "doctest.h"
#include "interface/cChoiceLayout.h"

using namespace choice_layout;

namespace {
    constexpr int SCREEN_W = 1280;
    constexpr int SCREEN_H = 720;

    bool overlap(const sRect& a, const sRect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }

    bool inside(const sRect& inner, const sRect& outer) {
        return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
               inner.y + inner.h <= outer.y + outer.h;
    }

    // everything that has to hold for any list
    void check_invariants(const sLayout& l, int screen_w, int screen_h) {
        CAPTURE(l.num_options); CAPTURE(l.line_height); CAPTURE(l.text_width); CAPTURE(l.header_height);
        CAPTURE(screen_w); CAPTURE(screen_h);
        sRect screen{0, 0, screen_w, screen_h};
        // the border has one pixel on every side, the header is directly above it
        CHECK(l.border.w == l.list.w + 2 * BORDER);
        CHECK(l.border.h == l.list.h + 2 * BORDER);
        CHECK(l.list.x == l.border.x + BORDER);
        CHECK(l.list.y == l.border.y + BORDER);
        CHECK(l.header.x == l.border.x);
        CHECK(l.header.w == l.border.w);
        CHECK(l.header.y + l.header.h == l.border.y);
        CHECK(inside(l.list, l.border));

        // the entries are as wide as without the scroll bar, the scroll column is next to them
        CHECK(l.list_width == l.text_width + l.scroll_width);
        CHECK(l.scroll_width == (l.scrollable() ? SCROLL_WIDTH : 0));
        CHECK(l.list_height == l.num_visible * l.line_height);

        if (l.scrollable()) {
            // the buttons are inside the scroll column, they do not touch the text, and not each other
            sRect column{l.list.x + l.text_width, l.list.y, l.scroll_width, l.list_height};
            CHECK(inside(l.up_button(), column));
            CHECK(inside(l.down_button(), column));
            CHECK_FALSE(overlap(l.up_button(), l.down_button()));
            for (int i = 0; i < l.num_visible; ++i) {
                CHECK_FALSE(overlap(l.entry(i), l.up_button()));
                CHECK_FALSE(overlap(l.entry(i), l.down_button()));
            }
            CHECK(l.num_visible < l.num_options);
        } else {
            CHECK(l.num_visible >= l.num_options);
        }
        for (int i = 0; i < l.num_visible; ++i) {
            CHECK(inside(l.entry(i), l.list));
            if (i > 0)
                CHECK_FALSE(overlap(l.entry(i), l.entry(i - 1)));
        }

        // the whole thing (including the question) is on the screen, as long as the screen is not tiny
        if (screen_h >= 2 * SCREEN_MARGIN + 2 * BORDER + l.header_height + 2 * BUTTON_SIZE + l.line_height) {
            CHECK(inside(l.header, screen));
            CHECK(inside(l.border, screen));
        }
        // and centered
        CHECK(std::abs(l.border.x - (screen_w - l.border.x - l.border.w)) <= 1);
        CHECK(std::abs(l.header.y - (screen_h - l.border.y - l.border.h)) <= 1);
    }
}

TEST_CASE("a short list of choices does not get a scroll bar") {
    auto l = compute(5, 22, 200, 22, SCREEN_W, SCREEN_H);
    CHECK_FALSE(l.scrollable());
    CHECK(l.num_visible == 5);
    CHECK(l.list_width == 200);
    CHECK(l.list_height == 5 * 22);
    CHECK(l.border.w == 202);
    CHECK(l.max_position() == 0);
    check_invariants(l, SCREEN_W, SCREEN_H);
}

TEST_CASE("a long list of choices gets a scroll bar next to the text") {
    auto l = compute(100, 22, 200, 22, SCREEN_W, SCREEN_H);
    REQUIRE(l.scrollable());
    // the text is exactly as wide as without scroll bar, the scroll column is added
    CHECK(l.text_width == 200);
    CHECK(l.list_width == 200 + SCROLL_WIDTH);
    CHECK(l.border.w == 200 + SCROLL_WIDTH + 2);
    // the buttons are in the top and bottom corner of the scroll column
    CHECK(l.up_button().x == l.list.x + 201);
    CHECK(l.up_button().y == l.list.y);
    CHECK(l.down_button().y + BUTTON_SIZE == l.list.y + l.list_height);
    CHECK(l.max_position() == 100 - l.num_visible);
    check_invariants(l, SCREEN_W, SCREEN_H);
}

TEST_CASE("the list needs a scroll bar exactly if it does not fit on the screen") {
    int line = 20, header = 30;
    int available = SCREEN_H - 2 * SCREEN_MARGIN - 2 * BORDER - header;
    int fitting = available / line;

    auto fits = compute(fitting, line, 100, header, SCREEN_W, SCREEN_H);
    CHECK_FALSE(fits.scrollable());
    check_invariants(fits, SCREEN_W, SCREEN_H);

    auto too_long = compute(fitting + 1, line, 100, header, SCREEN_W, SCREEN_H);
    CHECK(too_long.scrollable());
    CHECK(too_long.num_visible == fitting);
    check_invariants(too_long, SCREEN_W, SCREEN_H);
}

TEST_CASE("the question stays on the screen, even if the list needs the whole screen") {
    // this used to cut off the top of the question
    for (int header : {0, 22, 44, 66, 150}) {
        auto l = compute(500, 22, 300, header, SCREEN_W, SCREEN_H);
        CAPTURE(header);
        REQUIRE(l.scrollable());
        CHECK(l.header.y >= SCREEN_MARGIN);
        CHECK(l.border.y + l.border.h <= SCREEN_H - SCREEN_MARGIN);
        check_invariants(l, SCREEN_W, SCREEN_H);
    }
}

TEST_CASE("the entries are not wider than the screen") {
    CHECK(text_width(50, 80, SCREEN_W) == 80);
    CHECK(text_width(120, 80, SCREEN_W) == 120);
    // a long question is wrapped, unless an option is as long
    CHECK(text_width(120, 5000, SCREEN_W) == SCREEN_W * QUESTION_PERCENT / 100);
    CHECK(text_width(SCREEN_W / 2, 5000, SCREEN_W) == SCREEN_W / 2);
    CHECK(text_width(0, 0, SCREEN_W) == 1);
    int cap = text_width(5000, 10, SCREEN_W);
    // there is still room for the scroll column and the border
    CHECK(cap + SCROLL_WIDTH + 2 * BORDER <= SCREEN_W);

    auto l = compute(300, 22, cap, 22, SCREEN_W, SCREEN_H);
    REQUIRE(l.scrollable());
    CHECK(l.border.x >= 0);
    CHECK(l.border.x + l.border.w <= SCREEN_W);
    check_invariants(l, SCREEN_W, SCREEN_H);
}

TEST_CASE("both scroll buttons fit even on a tiny screen") {
    auto l = compute(50, 10, 100, 10, 300, 100);
    REQUIRE(l.scrollable());
    CHECK(l.list_height >= 2 * BUTTON_SIZE);
    CHECK_FALSE(overlap(l.up_button(), l.down_button()));
}

TEST_CASE("empty lists and strange input do not break the layout") {
    auto empty = compute(0, 22, 100, 22, SCREEN_W, SCREEN_H);
    CHECK_FALSE(empty.scrollable());
    CHECK(empty.num_visible == 1);
    check_invariants(empty, SCREEN_W, SCREEN_H);

    auto zero_height = compute(10, 0, 0, 0, SCREEN_W, SCREEN_H);
    CHECK(zero_height.line_height >= 1);
    CHECK(zero_height.text_width >= 1);
}

TEST_CASE("the layout is consistent for many different lists") {
    for (int screen_h : {480, 600, 720, 1080}) {
        for (int line : {12, 16, 22, 30}) {
            for (int header : {0, line, 2 * line, 3 * line}) {
                for (int n : {0, 1, 2, 5, 9, 17, 25, 26, 27, 30, 31, 32, 33, 34, 50, 100, 1000}) {
                    for (int width : {10, 120, 400, 1200}) {
                        auto l = compute(n, line, text_width(width, 0, SCREEN_W), header, SCREEN_W, screen_h);
                        check_invariants(l, SCREEN_W, screen_h);
                    }
                }
            }
        }
    }
}

TEST_CASE("the scroll position stays in range and follows the selection") {
    // 10 entries, 4 of which can be seen
    CHECK(clamp_position(-3, 10, 4) == 0);
    CHECK(clamp_position(0, 10, 4) == 0);
    CHECK(clamp_position(6, 10, 4) == 6);
    CHECK(clamp_position(7, 10, 4) == 6);
    CHECK(clamp_position(5, 3, 4) == 0);        // everything is visible

    CHECK(scroll_to_show(0, 2, 10, 4) == 0);    // already visible
    CHECK(scroll_to_show(0, 3, 10, 4) == 0);
    CHECK(scroll_to_show(0, 4, 10, 4) == 1);    // one below the last visible entry
    CHECK(scroll_to_show(0, 9, 10, 4) == 6);    // jump to the end
    CHECK(scroll_to_show(6, 5, 10, 4) == 5);    // one above the first visible entry
    CHECK(scroll_to_show(6, 0, 10, 4) == 0);    // jump to the start
    CHECK(scroll_to_show(3, 5, 10, 4) == 3);
}
