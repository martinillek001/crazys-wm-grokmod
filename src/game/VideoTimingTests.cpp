#include "doctest.h"
#include "interface/AnimationTiming.h"
#include "interface/cAnimatedSurface.h"
#include "interface/cImageCache.h"
#include <cmath>
#include <numeric>
#include <string>
#include <vector>

using namespace animation;

namespace {
    int sum(const std::vector<int>& v) { return std::accumulate(v.begin(), v.end(), 0); }

    /// Loads a (tiny) test video through the same code that is used for the game.
    cAnimatedSurface load_video(const std::string& name) {
        cImageCache cache(nullptr);
        sLoadImageParams params;
        params.KeepRatio = true;
        params.Transparency = false;
        params.MinWidth = 0;
        params.MinHeight = 0;
        params.MaxWidth = 64;
        params.MaxHeight = 48;
        return cache.LoadFfmpeg("src/game/test_data/" + name, params);
    }

    /// Checks that the animation plays at the frame rate rate_num/rate_den: The time at which every frame starts
    /// may not be more than 1ms away from where it should be, and so is the length of the whole loop.
    void check_frame_rate(const std::string& name, int frames, int rate_num, int rate_den) {
        CAPTURE(name);
        auto video = load_video(name);
        REQUIRE(static_cast<bool>(video));
        auto delays = video.GetFrameDelays();
        REQUIRE(video.GetNumFrames() == std::size_t(frames));
        REQUIRE(delays.size() == std::size_t(frames));

        double frame_ms = 1000.0 * rate_den / rate_num;
        long start = 0;
        for(int i = 0; i < frames; ++i) {
            CAPTURE(i);
            CHECK(std::abs(start - i * frame_ms) <= 1.0);
            // no frame is shown for much longer or shorter than it should
            CHECK(std::abs(delays[i] - frame_ms) <= 1.0);
            start += delays[i];
        }
        CHECK(std::abs(start - frames * frame_ms) <= 1.0);
    }
}

TEST_CASE("estimating the duration of a frame from the timestamps") {
    // 24 FPS in whole milliseconds
    CHECK(estimate_frame_step({0, 42, 83, 125, 167, 208}) == doctest::Approx(41.6));
    // start offsets do not matter
    CHECK(estimate_frame_step({1000, 1042, 1083, 1125}) == doctest::Approx(125.0 / 3));
    // nothing to estimate from
    CHECK(estimate_frame_step({}) == 0.0);
    CHECK(estimate_frame_step({100}) == 0.0);
    CHECK(estimate_frame_step({UNKNOWN_TIME, UNKNOWN_TIME, UNKNOWN_TIME}) == 0.0);
    CHECK(estimate_frame_step({50, 50, 40}) == 0.0);
    // steps over missing or broken timestamps are not used
    CHECK(estimate_frame_step({0, 40, UNKNOWN_TIME, 120, 160}) == doctest::Approx(40.0));
    // a pause in a video with variable frame rate is not a typical frame
    CHECK(estimate_frame_step({0, 40, 80, 2080, 2120, 2160}) == doctest::Approx(40.0));
}

TEST_CASE("delays of video frames") {
    SUBCASE("every frame is shown until the next one, the last one for one step") {
        auto delays = calc_video_frame_delays({0, 42, 83, 125, 167}, 0.0);
        CHECK(delays == std::vector<int>{42, 41, 42, 42, 42});
        // the video ends where the 6th frame would start at 24 FPS: 5 * 41.67 = 208
        CHECK(sum(delays) == 209);
    }

    SUBCASE("the duration of the last frame comes from the timestamps, not from the frame rate of the stream") {
        // e.g. an MPEG-2 file at 24 FPS that claims to have 25 FPS (the number that ffmpeg assumes for most raw
        // streams): the last frame was shown for 40ms instead of 42ms
        auto delays = calc_video_frame_delays({0, 42, 83, 125, 167, 208, 250, 292, 333, 375, 417, 458}, 40.0);
        CHECK(delays.back() == 42);
        CHECK(delays.front() == 42);
    }

    SUBCASE("a missing timestamp does not change the length of the video") {
        auto delays = calc_video_frame_delays({0, 42, UNKNOWN_TIME, 125, 167, 208}, 0.0);
        CHECK(sum(delays) == 250);
        CHECK(delays == std::vector<int>{42, 42, 41, 42, 41, 42});
    }

    SUBCASE("no timestamps at all: rounding errors do not add up") {
        // 48 frames of 41.67ms are 2000ms. Giving each of them the rounded 42ms made the video 0.8% too slow.
        std::vector<long> times(48, UNKNOWN_TIME);
        auto delays = calc_video_frame_delays(times, 1000.0 / 24);
        REQUIRE(delays.size() == 48u);
        CHECK(sum(delays) == 2000);
        for(int d : delays) {
            CHECK((d == 41 || d == 42));
        }
        // same for 23.976 FPS
        times.assign(24000, UNKNOWN_TIME);
        CHECK(sum(calc_video_frame_delays(times, 1000.0 * 1001 / 24000)) == 1001000);
        // and 29.97 FPS
        times.assign(300, UNKNOWN_TIME);
        CHECK(sum(calc_video_frame_delays(times, 1000.0 * 1001 / 30000)) == 10010);
    }

    SUBCASE("non-increasing timestamps are replaced") {
        auto delays = calc_video_frame_delays({0, 40, 80, 80, 60, 200, 240}, 40.0);
        CHECK(delays.size() == 7u);
        for(int d : delays) CHECK(d >= 1);
        // the frames after the broken ones are shown at the right time
        CHECK(sum(std::vector<int>(delays.begin(), delays.begin() + 5)) == 200);
    }

    SUBCASE("variable frame rate") {
        auto delays = calc_video_frame_delays({0, 40, 80, 130, 180, 200, 220}, 0.0);
        CHECK(delays[0] == 40);
        CHECK(delays[2] == 50);
        CHECK(delays[4] == 20);
        CHECK(delays[5] == 20);
    }

    SUBCASE("nothing known") {
        CHECK(calc_video_frame_delays({}, 40.0).empty());
        CHECK(calc_video_frame_delays({0}, 40.0) == std::vector<int>{40});
        CHECK(calc_video_frame_delays({0}, 0.0) == std::vector<int>{DEFAULT_FRAME_DELAY_MS});
        CHECK(calc_video_frame_delays({UNKNOWN_TIME, UNKNOWN_TIME}, 0.0) ==
              std::vector<int>{DEFAULT_FRAME_DELAY_MS, DEFAULT_FRAME_DELAY_MS});
    }

    SUBCASE("very high frame rates") {
        auto delays = calc_video_frame_delays({0, 0, 0}, 0.2);
        for(int d : delays) CHECK(d >= 1);
    }
}

TEST_CASE("video files play at their frame rate") {
    SUBCASE("24 FPS, MPEG-4 in an AVI container") {
        check_frame_rate("video_24fps_mpeg4.avi", 48, 24, 1);
    }
    SUBCASE("23.976 FPS, H.264 in an MP4 container") {
        check_frame_rate("video_23976fps_h264.mp4", 48, 24000, 1001);
    }
    SUBCASE("24 FPS, raw MPEG-2 stream whose reported frame rate is 25 FPS") {
        check_frame_rate("video_24fps_mpeg2.m2v", 48, 24, 1);
    }
}

TEST_CASE("playing a 24 FPS video does not drift") {
    auto video = load_video("video_24fps_mpeg4.avi");
    REQUIRE(static_cast<bool>(video));
    auto delays = video.GetFrameDelays();
    REQUIRE(delays.size() == 48u);

    // run it at 60 updates per second (16667us) for 100 loops: afterwards we are at the start of the loop again
    // (a frame's duration is 41.67ms, an error of 1ms per frame would be 4.8 seconds in the end)
    sFramePosition pos;
    std::int64_t total_us = 0;
    const std::int64_t loop_us = std::int64_t(sum(delays)) * 1000;
    while(total_us + 16667 <= 100 * loop_us) {
        pos = advance_frames(delays, pos, 16667);
        total_us += 16667;
    }
    pos = advance_frames(delays, pos, 100 * loop_us - total_us);
    CHECK(pos.Frame == 0u);
    CHECK(pos.TimeInFrameUs == 0);
    CHECK(loop_us == 2000 * 1000);
}
