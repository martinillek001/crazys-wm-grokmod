/*
 * Tests for the frame pacer: the interface runs at 60 frames per second, at a steady rate, and slows down while the
 * window is minimized. Times are given in microseconds, so no test has to wait.
 */

#include <cstdint>
#include <vector>
#include "doctest.h"
#include "interface/cFramePacer.h"

namespace {
    /// Runs `frames` frames that each take `work_us` to draw, and returns the times at which they start.
    std::vector<std::int64_t> run(cFramePacer& pacer, int frames, std::int64_t work_us, std::int64_t start = 1000000) {
        std::vector<std::int64_t> starts;
        std::int64_t now = start;
        for (int i = 0; i < frames; ++i) {
            starts.push_back(now);
            now += work_us;
            auto wait = pacer.WaitAfterFrame(now);
            // like SDL_Delay: whole milliseconds only
            now += (wait / 1000) * 1000;
        }
        return starts;
    }
}

TEST_CASE("the interface runs at 60 frames per second") {
    CHECK(FRAMES_PER_SECOND == 60);
    CHECK(HIDDEN_FRAMES_PER_SECOND < FRAMES_PER_SECOND);
    cFramePacer pacer(FRAMES_PER_SECOND);
    CHECK(pacer.GetFramesPerSecond() == 60);
    CHECK(pacer.GetPeriodUs() == 16666);
}

TEST_CASE("frames start at a steady rate") {
    cFramePacer pacer(60);

    SUBCASE("sleeping whole milliseconds still gives 60 frames per second on average") {
        // The first frame only starts the schedule. The 601 frame starts after it span 600 frames: 10 seconds at
        // 60 FPS, give or take the rounding of one wait.
        auto starts = run(pacer, 602, 3000);
        auto span = starts.back() - starts[1];
        CHECK(span >= 10000000 - 1000);
        CHECK(span <= 10000000 + 1000);
        // and no frame is much shorter or longer than the others
        for (std::size_t i = 2; i < starts.size(); ++i) {
            auto step = starts[i] - starts[i - 1];
            CHECK(step >= 16000);
            CHECK(step <= 17000);
        }
    }

    SUBCASE("a frame that takes longer than the period is not followed by a wait") {
        pacer.WaitAfterFrame(0);
        CHECK(pacer.WaitAfterFrame(16666 + 20000) == 0);
    }

    SUBCASE("a slightly late frame is made up by the next one") {
        CHECK(pacer.WaitAfterFrame(1000) == 16666);   // the schedule starts with the first frame
        // the second frame starts at 17666 and ends at 35000, after the third frame was due at 34332
        CHECK(pacer.WaitAfterFrame(35000) == 0);
        // the schedule stays: the third frame was due at 34332, the fourth at 50998
        CHECK(pacer.WaitAfterFrame(40000) == 50998 - 40000);
    }

    SUBCASE("after a long stall there is no burst of short frames") {
        pacer.WaitAfterFrame(0);
        // e.g. loading a save: half a second without frames
        CHECK(pacer.WaitAfterFrame(500000) == 0);
        // the schedule starts again from there, so the next frame gets the full period
        CHECK(pacer.WaitAfterFrame(500000 + 1000) == 16666 - 1000);
    }
}

TEST_CASE("a minimized window is drawn less often") {
    cFramePacer pacer(FRAMES_PER_SECOND);
    run(pacer, 10, 2000);
    pacer.SetFramesPerSecond(HIDDEN_FRAMES_PER_SECOND);
    CHECK(pacer.GetPeriodUs() == 100000);
    // the new rate starts with the next frame, without waiting for the old schedule
    CHECK(pacer.WaitAfterFrame(5000000) == 100000);
    CHECK(pacer.WaitAfterFrame(5100000 + 3000) == 100000 - 3000);

    // back to the normal rate
    pacer.SetFramesPerSecond(FRAMES_PER_SECOND);
    CHECK(pacer.WaitAfterFrame(6000000) == 16666);
    // setting the same rate again does not restart the schedule
    pacer.SetFramesPerSecond(FRAMES_PER_SECOND);
    CHECK(pacer.WaitAfterFrame(6016666 + 1000) == 16666 - 1000);
}

TEST_CASE("the frame pacer refuses nonsense rates") {
    cFramePacer pacer(0);
    CHECK(pacer.GetFramesPerSecond() == 1);
    pacer.SetFramesPerSecond(-5);
    CHECK(pacer.GetFramesPerSecond() == 1);
    CHECK(pacer.WaitAfterFrame(0) == 1000000);
}

#include <chrono>
#include <SDL3/SDL.h>
#include "interface/CGraphics.h"

TEST_CASE("the game loop draws 60 frames per second") {
    SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    CGraphics gfx;
    if (!gfx.InitGraphics("test", 640, 360, false)) return;
    // 31 frames: the first one starts the schedule, then 30 frames take half a second
    gfx.Begin();
    gfx.End();
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 30; ++i) {
        gfx.Begin();
        gfx.End();
    }
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    // never faster than 60 FPS; a busy machine may be slower, but not as slow as the old 25 FPS (1200 ms)
    CHECK(ms >= 490);
    CHECK(ms < 1000);
}
