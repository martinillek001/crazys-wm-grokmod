#include "doctest.h"
#include "interface/AnimationTiming.h"

using namespace animation;

namespace {
    constexpr std::int64_t NOPTS = INT64_MIN;
}

TEST_CASE("animation timestamps are converted to milliseconds") {
    // typical time bases: 1/1000 (webm), 1/12800 (mp4 at 25fps), 1/90000 (mpeg-ts), 1/100 (gif)
    CHECK(timestamp_to_ms(0, NOPTS, 1, 1000) == 0);
    CHECK(timestamp_to_ms(1500, NOPTS, 1, 1000) == 1500);
    CHECK(timestamp_to_ms(512, NOPTS, 1, 12800) == 40);
    CHECK(timestamp_to_ms(90000, NOPTS, 1, 90000) == 1000);
    CHECK(timestamp_to_ms(4, NOPTS, 1, 100) == 40);
    // 24 fps with a time base of 1/24: frame 1 is at 41.67ms. It is rounded, not truncated.
    CHECK(timestamp_to_ms(1, NOPTS, 1, 24) == 42);
    CHECK(timestamp_to_ms(2, NOPTS, 1, 24) == 83);
    // no overflow with large timestamps
    CHECK(timestamp_to_ms(std::int64_t(3600) * 90000, NOPTS, 1, 90000) == 3600000);
    // missing timestamps and invalid time bases
    CHECK(timestamp_to_ms(NOPTS, NOPTS, 1, 1000) == UNKNOWN_TIME);
    CHECK(timestamp_to_ms(10, NOPTS, 1, 0) == UNKNOWN_TIME);
    CHECK(timestamp_to_ms(10, NOPTS, 0, 1000) == UNKNOWN_TIME);
}

TEST_CASE("animation frame duration from the frame rate") {
    CHECK(frame_duration_ms(25, 1) == 40);
    CHECK(frame_duration_ms(10, 1) == 100);
    CHECK(frame_duration_ms(24, 1) == 42);
    CHECK(frame_duration_ms(30000, 1001) == 33);
    CHECK(frame_duration_ms(1000, 1) == 1);
    // never zero for valid frame rates
    CHECK(frame_duration_ms(100000, 1) == 1);
    // unknown frame rates
    CHECK(frame_duration_ms(0, 0) == 0);
    CHECK(frame_duration_ms(0, 1) == 0);
    CHECK(frame_duration_ms(25, 0) == 0);
}

TEST_CASE("animation frames are shown until the next frame starts") {
    SUBCASE("every frame gets the time until the next one") {
        // frames at 0ms, 100ms, 300ms, 350ms, the last one is shown for 50ms.
        auto delays = calc_frame_delays({0, 100, 300, 350}, 50);
        REQUIRE(delays.size() == 4);
        CHECK(delays[0] == 100);
        CHECK(delays[1] == 200);
        CHECK(delays[2] == 50);
        CHECK(delays[3] == 50);
    }

    SUBCASE("constant frame rate") {
        auto delays = calc_frame_delays({0, 40, 80, 120, 160}, 40);
        CHECK(delays == std::vector<int>{40, 40, 40, 40, 40});
    }

    SUBCASE("the first frame is not shown for zero time") {
        auto delays = calc_frame_delays({0, 40, 80}, 40);
        CHECK(delays[0] == 40);
    }

    SUBCASE("a start offset does not change the delays") {
        auto delays = calc_frame_delays({1000, 1040, 1080}, 40);
        CHECK(delays == std::vector<int>{40, 40, 40});
    }

    SUBCASE("the total duration is the end of the last frame") {
        std::vector<long> times{0, 41, 83, 125, 166};
        auto delays = calc_frame_delays(times, 42);
        long sum = 0;
        for(int d : delays) sum += d;
        CHECK(sum == times.back() + 42);
    }

    SUBCASE("single frame") {
        CHECK(calc_frame_delays({0}, 40) == std::vector<int>{40});
        CHECK(calc_frame_delays({500}, 40) == std::vector<int>{40});
        CHECK(calc_frame_delays({0}, 0) == std::vector<int>{DEFAULT_FRAME_DELAY_MS});
    }

    SUBCASE("no frames") {
        CHECK(calc_frame_delays({}, 40).empty());
    }

    SUBCASE("unknown frame rate: use the first delay") {
        auto delays = calc_frame_delays({0, 30, 60, 90}, 0);
        CHECK(delays == std::vector<int>{30, 30, 30, 30});
        // ... or the default if nothing is known
        CHECK(calc_frame_delays({UNKNOWN_TIME, UNKNOWN_TIME}, 0) ==
              std::vector<int>{DEFAULT_FRAME_DELAY_MS, DEFAULT_FRAME_DELAY_MS});
    }

    SUBCASE("missing or non-increasing timestamps get the nominal delay") {
        auto delays = calc_frame_delays({0, UNKNOWN_TIME, 80, 80, 60, 100}, 40);
        CHECK(delays == std::vector<int>{40, 40, 40, 40, 40, 40});
    }
}

TEST_CASE("looping animations advance by the time that has passed") {
    using animation::advance_frames;
    using animation::sFramePosition;
    std::vector<int> delays = {100, 200, 100};

    SUBCASE("not enough time for the next frame") {
        auto pos = advance_frames(delays, {0, 0}, 99'000);
        CHECK(pos.Frame == 0);
        CHECK(pos.TimeInFrameUs == 99'000);
    }
    SUBCASE("left over time is kept") {
        // the old UpdateFrame restarted the timer, so the 30 ms were lost
        auto pos = advance_frames(delays, {0, 0}, 130'000);
        CHECK(pos.Frame == 1);
        CHECK(pos.TimeInFrameUs == 30'000);
    }
    SUBCASE("several frames at once") {
        // the old UpdateFrame advanced by one frame per call, no matter how much time had passed
        auto pos = advance_frames(delays, {0, 0}, 350'000);
        CHECK(pos.Frame == 2);
        CHECK(pos.TimeInFrameUs == 50'000);
    }
    SUBCASE("wrapping around") {
        auto pos = advance_frames(delays, {2, 50'000}, 60'000);
        CHECK(pos.Frame == 0);
        CHECK(pos.TimeInFrameUs == 10'000);
    }
    SUBCASE("the loop duration can be precomputed") {
        // cAnimatedSurface computes it once instead of on every frame
        CHECK(animation::loop_duration_us(delays) == 400'000);
        CHECK(animation::loop_duration_us({0, -5, 2}) == 4'000);   // non-positive delays count as 1 ms
        auto pos = advance_frames(delays, animation::loop_duration_us(delays), {0, 0}, 400'150'000);
        CHECK(pos.Frame == 1);
        CHECK(pos.TimeInFrameUs == 50'000);
    }
    SUBCASE("long pauses skip whole loops") {
        // 1000 loops of 400 ms plus 150 ms
        auto pos = advance_frames(delays, {0, 0}, 400'150'000);
        CHECK(pos.Frame == 1);
        CHECK(pos.TimeInFrameUs == 50'000);
    }
    SUBCASE("time accumulates over many small steps") {
        sFramePosition pos{0, 0};
        for(int i = 0; i < 400; ++i) pos = advance_frames(delays, pos, 1'000);
        CHECK(pos.Frame == 0);
        CHECK(pos.TimeInFrameUs == 0);
    }
    SUBCASE("odd input") {
        CHECK(advance_frames({}, {3, 5}, 1000).Frame == 0);
        CHECK(advance_frames({0, 0}, {0, 0}, 1500).Frame == 1);
        CHECK(advance_frames(delays, {7, 0}, 0).Frame == 0);
        CHECK(advance_frames(delays, {0, 0}, -5).TimeInFrameUs == 0);
    }
}

TEST_CASE("animations with a loop count stop on their last frame") {
    using animation::advance_frames;
    using animation::sFramePosition;
    std::vector<int> delays = {100, 200, 100};     // 400 ms per loop

    SUBCASE("a loop count of zero means forever") {
        sFramePosition pos{0, 0};
        for(int i = 0; i < 1000; ++i) pos = advance_frames(delays, pos, 90'000, 0);
        CHECK(pos.Loops == 225);
        CHECK(pos.Frame == 0);
        CHECK(pos.TimeInFrameUs == 0);
    }
    SUBCASE("before the end it plays as usual") {
        auto pos = advance_frames(delays, {0, 0}, 350'000, 2);
        CHECK(pos.Frame == 2);
        CHECK(pos.TimeInFrameUs == 50'000);
        CHECK(pos.Loops == 0);
        pos = advance_frames(delays, pos, 100'000, 2);      // wraps around to the second round
        CHECK(pos.Frame == 0);
        CHECK(pos.TimeInFrameUs == 50'000);
        CHECK(pos.Loops == 1);
    }
    SUBCASE("it stops after the last loop") {
        auto pos = advance_frames(delays, {0, 0}, 399'000, 1);
        CHECK(pos.Frame == 2);
        pos = advance_frames(delays, pos, 1'000, 1);
        CHECK(pos.Frame == 2);                               // does not go back to the first frame
        CHECK(pos.Loops == 1);
        pos = advance_frames(delays, pos, 10'000'000, 1);
        CHECK(pos.Frame == 2);
        CHECK(pos.Loops == 1);
    }
    SUBCASE("it plays exactly as often as asked") {
        sFramePosition pos{0, 0};
        int first_frames = 0;                                // how often the animation starts again
        std::size_t last = 0;
        for(int i = 0; i < 2000; ++i) {
            pos = advance_frames(delays, pos, 10'000, 3);
            if(pos.Frame == 0 && last != 0) ++first_frames;
            last = pos.Frame;
        }
        CHECK(first_frames == 2);                            // 3 plays, i.e. 2 restarts
        CHECK(pos.Frame == 2);
        CHECK(pos.Loops == 3);
    }
    SUBCASE("a long pause skips the loops, but not past the end") {
        auto pos = advance_frames(delays, {0, 0}, 1'150'000, 5);   // 2 loops and 350 ms
        CHECK(pos.Frame == 2);
        CHECK(pos.TimeInFrameUs == 50'000);
        CHECK(pos.Loops == 2);
        pos = advance_frames(delays, {0, 0}, 3'000'000, 5);        // more than five loops
        CHECK(pos.Frame == 2);
        CHECK(pos.Loops == 5);
    }
    SUBCASE("a single frame") {
        auto pos = advance_frames({100}, {0, 0}, 250'000, 1);
        CHECK(pos.Frame == 0);
        CHECK(pos.Loops == 1);
        pos = advance_frames({100}, {0, 0}, 250'000, 0);
        CHECK(pos.Frame == 0);
        CHECK(pos.Loops == 2);
        CHECK(pos.TimeInFrameUs == 50'000);
    }
}
