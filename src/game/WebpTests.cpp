#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "doctest.h"
#include "interface/AnimationTiming.h"
#include "interface/WebpAnimation.h"
#include "interface/cImageCache.h"
#include "interface/cAnimatedSurface.h"

namespace {
    // An animated, lossless WebP with an alpha channel: 64x48 pixels, 5 frames that last 100, 200, 100, 300
    // and 100 ms. In frame i, a rectangle at x = 10*i .. 10*i+15, y = 5 .. 40 has the color (255-50*i, 50*i, 100),
    // everything else is transparent. Looping forever.
    const std::vector<std::uint8_t> ANIMATED_WEBP = {
    0x52, 0x49, 0x46, 0x46, 0x50, 0x01, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50, 0x56, 0x50, 0x38, 0x58,
    0x0a, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x3f, 0x00, 0x00, 0x2f, 0x00, 0x00, 0x41, 0x4e,
    0x49, 0x4d, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41, 0x4e, 0x4d, 0x46,
    0x34, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x24, 0x00, 0x00,
    0x64, 0x00, 0x00, 0x03, 0x56, 0x50, 0x38, 0x4c, 0x1b, 0x00, 0x00, 0x00, 0x2f, 0x0f, 0x00, 0x09,
    0x10, 0x0f, 0x10, 0xf3, 0x3f, 0x64, 0xf3, 0x1f, 0x38, 0xe6, 0x3f, 0xa2, 0xff, 0xc1, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x3f, 0x00, 0x41, 0x4e, 0x4d, 0x46, 0x34, 0x00, 0x00, 0x00,
    0x05, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x24, 0x00, 0x00, 0xc8, 0x00, 0x00, 0x01,
    0x56, 0x50, 0x38, 0x4c, 0x1c, 0x00, 0x00, 0x00, 0x2f, 0x0f, 0x00, 0x09, 0x10, 0x0f, 0x30, 0x32,
    0xd3, 0x3c, 0x64, 0xf3, 0x1f, 0xf0, 0x98, 0xff, 0x88, 0xfe, 0x07, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0x41, 0x4e, 0x4d, 0x46, 0x34, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x02,
    0x00, 0x00, 0x0f, 0x00, 0x00, 0x24, 0x00, 0x00, 0x64, 0x00, 0x00, 0x01, 0x56, 0x50, 0x38, 0x4c,
    0x1c, 0x00, 0x00, 0x00, 0x2f, 0x0f, 0x00, 0x09, 0x10, 0x0f, 0x30, 0x64, 0xb3, 0x39, 0x64, 0xf3,
    0x1f, 0xf0, 0x98, 0xff, 0x88, 0xfe, 0x07, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0x41, 0x4e, 0x4d, 0x46, 0x34, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0f, 0x00,
    0x00, 0x24, 0x00, 0x00, 0x2c, 0x01, 0x00, 0x01, 0x56, 0x50, 0x38, 0x4c, 0x1c, 0x00, 0x00, 0x00,
    0x2f, 0x0f, 0x00, 0x09, 0x10, 0x0f, 0x30, 0x96, 0x93, 0x36, 0x64, 0xf3, 0x1f, 0xf0, 0x98, 0xff,
    0x88, 0xfe, 0x07, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x41, 0x4e, 0x4d, 0x46,
    0x34, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x24, 0x00, 0x00,
    0x64, 0x00, 0x00, 0x00, 0x56, 0x50, 0x38, 0x4c, 0x1c, 0x00, 0x00, 0x00, 0x2f, 0x0f, 0x00, 0x09,
    0x10, 0x0f, 0x30, 0xc8, 0x73, 0x33, 0x64, 0xf3, 0x1f, 0xf0, 0x98, 0xff, 0x88, 0xfe, 0x07, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    };

    struct sPixel { int r, g, b, a; };

    sPixel pixel(const webp::sAnimation& anim, int frame, int x, int y) {
        const auto& data = anim.Frames.at(frame).RGBA;
        std::size_t idx = (static_cast<std::size_t>(y) * anim.Width + x) * 4;
        return {data[idx], data[idx + 1], data[idx + 2], data[idx + 3]};
    }
}

TEST_CASE("WebP files are recognized") {
    CHECK(webp::is_webp(ANIMATED_WEBP.data(), ANIMATED_WEBP.size()));
    CHECK(!webp::is_webp(ANIMATED_WEBP.data(), 8));
    CHECK(!webp::is_webp(nullptr, 0));
    const std::string png = "\x89PNG\r\n\x1a\n_______________";
    CHECK(!webp::is_webp(reinterpret_cast<const std::uint8_t*>(png.data()), png.size()));
}

TEST_CASE("animated WebP files are detected") {
    CHECK(webp::is_animated(ANIMATED_WEBP.data(), ANIMATED_WEBP.size()));
    CHECK(!webp::is_animated(ANIMATED_WEBP.data(), 0));
    const std::string text = "this is not an image file at all";
    CHECK(!webp::is_animated(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

TEST_CASE("animated WebP files are detected from their header alone") {
    // cImageCache::LoadFfmpeg only reads the start of a file to decide whether it is an animated WebP file
    REQUIRE(ANIMATED_WEBP.size() > 64);
    CHECK(webp::is_animated(ANIMATED_WEBP.data(), 64));
    CHECK(webp::is_animated(ANIMATED_WEBP.data(), 30));
}

TEST_CASE("start times are the end times of the previous frames") {
    CHECK(webp::start_times({}).empty());
    CHECK(webp::start_times({100}) == std::vector<long>{0});
    CHECK(webp::start_times({100, 300, 400}) == std::vector<long>{0, 100, 300});
}

TEST_CASE("the duration of the last frame comes from the end times") {
    CHECK(webp::last_frame_duration({}) == 0);
    CHECK(webp::last_frame_duration({120}) == 120);
    CHECK(webp::last_frame_duration({100, 300, 350}) == 50);
}

TEST_CASE("frame delays of WebP animations") {
    // (the combination that the image loader uses)
    std::vector<long> ends = {100, 300, 400, 700, 800};
    auto delays = animation::calc_frame_delays(webp::start_times(ends), webp::last_frame_duration(ends));
    CHECK(delays == std::vector<int>{100, 200, 100, 300, 100});
}

#ifdef LINUX
// (builds without libwebpdemux cannot decode animations, these tests are skipped there)
TEST_CASE("animated WebP files can be decoded") {
    if(!webp::is_supported()) { MESSAGE("built without libwebpdemux: skipped"); return; }
    auto anim = webp::decode(ANIMATED_WEBP.data(), ANIMATED_WEBP.size());

    CHECK(anim.Width == 64);
    CHECK(anim.Height == 48);
    CHECK(anim.LoopCount == 0);
    REQUIRE(anim.Frames.size() == 5);

    SUBCASE("timing") {
        std::vector<long> ends;
        for(auto& f : anim.Frames) ends.push_back(f.EndTimeMs);
        CHECK(ends == std::vector<long>{100, 300, 400, 700, 800});
    }

    SUBCASE("every frame is a full canvas") {
        for(auto& f : anim.Frames) {
            CHECK(f.RGBA.size() == 64u * 48u * 4u);
        }
    }

    SUBCASE("pixels and transparency") {
        for(int i = 0; i < 5; ++i) {
            CAPTURE(i);
            auto inside = pixel(anim, i, i * 10 + 5, 20);
            CHECK(inside.r == 255 - 50 * i);
            CHECK(inside.g == 50 * i);
            CHECK(inside.b == 100);
            CHECK(inside.a == 255);
            // the previous rectangle is gone (frames are composed), and the background is transparent
            CHECK(pixel(anim, i, 63, 47).a == 0);
            if(i > 0) {
                CHECK(pixel(anim, i, (i - 1) * 10 + 1, 20).a == 0);
            }
        }
    }
}

TEST_CASE("the image cache loads animated WebP files") {
    if(!webp::is_supported()) { MESSAGE("built without libwebpdemux: skipped"); return; }
    const std::string file_name = "webp_test_tmp.webp";
    {
        std::ofstream out(file_name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(ANIMATED_WEBP.data()), ANIMATED_WEBP.size());
    }
    cImageCache cache(nullptr);

    sLoadImageParams params;
    params.KeepRatio = true;
    params.Transparency = false;
    params.MinWidth = 0;
    params.MinHeight = 0;
    params.MaxWidth = 128;
    params.MaxHeight = 96;
    // (this used to give an empty animation with the message "Pixel format not set")
    auto animation = cache.LoadFfmpeg(file_name, params);
    std::remove(file_name.c_str());
    REQUIRE(static_cast<bool>(animation));
    CHECK(animation.GetFileName() == file_name);
    CHECK(animation.GetWidth() <= 128);
    CHECK(animation.GetHeight() <= 96);
    CHECK(animation.GetWidth() * 48 == animation.GetHeight() * 64);
}

TEST_CASE("broken WebP data is reported, not decoded") {
    if(!webp::is_supported()) { MESSAGE("built without libwebpdemux: skipped"); return; }
    CHECK_THROWS_AS(webp::decode(nullptr, 0), std::runtime_error);
    const std::string text = "this is not an image file at all";
    CHECK_THROWS_AS(webp::decode(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()), std::runtime_error);
    // truncated file
    CHECK_THROWS_AS(webp::decode(ANIMATED_WEBP.data(), ANIMATED_WEBP.size() / 2), std::runtime_error);
}
#endif

TEST_CASE("the loop count of animated WebP files is read") {
    if(!webp::is_supported()) { MESSAGE("built without libwebpdemux: skipped"); return; }

    auto forever = webp::decode(ANIMATED_WEBP.data(), ANIMATED_WEBP.size());
    CHECK(forever.LoopCount == 0);

    // the ANIM chunk is: "ANIM", size 6, background color (4 bytes), loop count (2 bytes, little endian)
    auto data = ANIMATED_WEBP;
    std::size_t anim = 0;
    for(; anim + 4 < data.size(); ++anim) {
        if(data[anim] == 'A' && data[anim + 1] == 'N' && data[anim + 2] == 'I' && data[anim + 3] == 'M') break;
    }
    REQUIRE(anim + 14 < data.size());
    data[anim + 12] = 3;
    data[anim + 13] = 0;
    auto three = webp::decode(data.data(), data.size());
    CHECK(three.LoopCount == 3);
    CHECK(three.Frames.size() == forever.Frames.size());

    data[anim + 12] = 0x34;
    data[anim + 13] = 0x12;
    CHECK(webp::decode(data.data(), data.size()).LoopCount == 0x1234);
}

TEST_CASE("builds without libwebpdemux report that they cannot decode animations") {
    if(webp::is_supported()) { MESSAGE("built with libwebpdemux: skipped"); return; }
    // the animation flag of the file header can still be read, so the image loader can tell what is going on
    CHECK(webp::is_animated(ANIMATED_WEBP.data(), ANIMATED_WEBP.size()));
    CHECK_THROWS_AS(webp::decode(ANIMATED_WEBP.data(), ANIMATED_WEBP.size()), std::runtime_error);
}
