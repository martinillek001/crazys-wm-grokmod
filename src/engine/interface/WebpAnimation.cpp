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

#include "interface/WebpAnimation.h"
#include <cstring>
#include <stdexcept>

#ifdef WM_HAVE_WEBP_DEMUX
#include <webp/decode.h>
#include <webp/demux.h>
#endif

bool webp::is_webp(const std::uint8_t* data, std::size_t size) {
    // "RIFF", 4 bytes size, "WEBP"
    return data && size >= 12 && std::memcmp(data, "RIFF", 4) == 0 && std::memcmp(data + 8, "WEBP", 4) == 0;
}

std::vector<long> webp::start_times(const std::vector<long>& end_times) {
    std::vector<long> result;
    result.reserve(end_times.size());
    long previous_end = 0;
    for(long end : end_times) {
        result.push_back(previous_end);
        previous_end = end;
    }
    return result;
}

int webp::last_frame_duration(const std::vector<long>& end_times) {
    if(end_times.empty())
        return 0;
    long previous_end = end_times.size() > 1 ? end_times[end_times.size() - 2] : 0;
    return static_cast<int>(end_times.back() - previous_end);
}

#ifdef WM_HAVE_WEBP_DEMUX

bool webp::is_supported() { return true; }

bool webp::is_animated(const std::uint8_t* data, std::size_t size) {
    if(!is_webp(data, size))
        return false;
    WebPBitstreamFeatures features;
    if(WebPGetFeatures(data, size, &features) != VP8_STATUS_OK)
        return false;
    return features.has_animation != 0;
}

webp::sAnimation webp::decode(const std::uint8_t* data, std::size_t size) {
    if(!is_webp(data, size))
        throw std::runtime_error("Not a WebP file");

    WebPAnimDecoderOptions options;
    if(!WebPAnimDecoderOptionsInit(&options))
        throw std::runtime_error("Could not initialize the WebP animation decoder");
    options.color_mode = MODE_RGBA;
    options.use_threads = 0;

    WebPData webp_data;
    webp_data.bytes = data;
    webp_data.size = size;
    WebPAnimDecoder* decoder = WebPAnimDecoderNew(&webp_data, &options);
    if(!decoder)
        throw std::runtime_error("Could not decode WebP animation (corrupt file?)");

    sAnimation result;
    try {
        WebPAnimInfo info;
        if(!WebPAnimDecoderGetInfo(decoder, &info))
            throw std::runtime_error("Could not read WebP animation info");
        result.Width = static_cast<int>(info.canvas_width);
        result.Height = static_cast<int>(info.canvas_height);
        result.LoopCount = static_cast<int>(info.loop_count);

        const std::size_t frame_bytes = static_cast<std::size_t>(result.Width) * result.Height * 4;
        while(WebPAnimDecoderHasMoreFrames(decoder)) {
            std::uint8_t* buffer = nullptr;
            int timestamp = 0;
            if(!WebPAnimDecoderGetNext(decoder, &buffer, &timestamp))
                throw std::runtime_error("Could not decode frame " + std::to_string(result.Frames.size()) +
                                         " of WebP animation");
            sFrame frame;
            frame.RGBA.assign(buffer, buffer + frame_bytes);
            frame.EndTimeMs = timestamp;
            result.Frames.push_back(std::move(frame));
        }
    } catch(...) {
        WebPAnimDecoderDelete(decoder);
        throw;
    }
    WebPAnimDecoderDelete(decoder);
    return result;
}

#else

bool webp::is_supported() { return false; }

bool webp::is_animated(const std::uint8_t* data, std::size_t size) {
    // without libwebp, we only look for the animation flag in the VP8X chunk
    if(!is_webp(data, size) || size < 21 || std::memcmp(data + 12, "VP8X", 4) != 0)
        return false;
    return (data[20] & 0x02) != 0;
}

webp::sAnimation webp::decode(const std::uint8_t*, std::size_t) {
    throw std::runtime_error("This build does not support animated WebP files");
}

#endif
