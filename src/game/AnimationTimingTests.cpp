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
