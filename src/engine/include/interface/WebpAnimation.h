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

#ifndef WM_WEBPANIMATION_H
#define WM_WEBPANIMATION_H

/// Decoding of animated WebP files. FFmpeg (at least up to version 7) cannot decode them: the demuxer skips all
/// animation chunks ("skipping unsupported chunk: ANMF") and finds no image data, so no frames were loaded at all.
/// These functions use libwebp's animation decoder instead. They do not depend on SDL or ffmpeg.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace webp {
    /// A fully composed frame of an animation, i.e. what is shown on the canvas at that time.
    struct sFrame {
        std::vector<std::uint8_t> RGBA;     ///< Width * Height * 4 bytes, non-premultiplied alpha
        long EndTimeMs = 0;                 ///< time at which the frame ends (and the next one starts), in ms
    };

    struct sAnimation {
        int Width = 0;
        int Height = 0;
        int LoopCount = 0;                  ///< 0 means forever
        std::vector<sFrame> Frames;
    };

    /// Whether the program was built with support for decoding animated WebP files.
    bool is_supported();

    /// Checks the RIFF header: Is this data a WebP file (animated or not)?
    bool is_webp(const std::uint8_t* data, std::size_t size);

    /// Is this a WebP file that contains an animation? (And not just a single image.)
    bool is_animated(const std::uint8_t* data, std::size_t size);

    /// Decodes all frames of an animated WebP. Throws std::runtime_error if the data cannot be decoded, or if
    /// decoding animated WebP is not supported by this build.
    sAnimation decode(const std::uint8_t* data, std::size_t size);

    /// WebP gives us the time at which each frame ends. The animation code wants the time at which each frame
    /// starts, i.e. the end of the frame before (and 0 for the first one).
    std::vector<long> start_times(const std::vector<long>& end_times);

    /// The duration of the last frame in ms, as given by the end times. 0 if there is no frame.
    int last_frame_duration(const std::vector<long>& end_times);
}

#endif //WM_WEBPANIMATION_H
