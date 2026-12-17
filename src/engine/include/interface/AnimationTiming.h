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

#ifndef WM_ANIMATIONTIMING_H
#define WM_ANIMATIONTIMING_H

/// Pure helper functions to convert the timestamps of decoded video frames to the delays between animation frames.
/// They do not depend on ffmpeg or SDL, so they can be tested on their own.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace animation {
    /// Used if nothing is known about how long a frame is supposed to be shown.
    constexpr int DEFAULT_FRAME_DELAY_MS = 100;
    /// Marks frames for which the decoder did not provide a timestamp.
    constexpr long UNKNOWN_TIME = -1;

    /// Converts a timestamp given in units of the time base 'tb_num / tb_den' seconds to milliseconds, rounded to the
    /// nearest one. Returns UNKNOWN_TIME if the timestamp is 'no_ts_value' (AV_NOPTS_VALUE) or the time base is invalid.
    inline long timestamp_to_ms(std::int64_t timestamp, std::int64_t no_ts_value, int tb_num, int tb_den) {
        if(timestamp == no_ts_value || tb_num <= 0 || tb_den <= 0)
            return UNKNOWN_TIME;
        return std::lround(static_cast<double>(timestamp) * 1000.0 * tb_num / tb_den);
    }

    /// The duration of one frame in milliseconds for a frame rate of 'rate_num / rate_den' frames per second,
    /// rounded to the nearest millisecond. Returns 0 if the frame rate is not valid (e.g. unknown).
    inline int frame_duration_ms(int rate_num, int rate_den) {
        if(rate_num <= 0 || rate_den <= 0)
            return 0;
        return std::max(1, static_cast<int>(std::lround(1000.0 * rate_den / rate_num)));
    }

    /// Calculates for each frame how long it has to be shown, given the times (in ms) at which the frames start.
    /// A frame is shown until the next one starts, so the delay of frame i is times[i+1] - times[i]. (And not the
    /// difference to the previous frame: that is how long the previous frame was shown.)
    /// The last frame has no successor, so it is shown for 'last_frame_delay'. If that is not positive, the first
    /// plausible delay of the video is used instead. The same delay replaces timestamps that are missing or not
    /// increasing.
    inline std::vector<int> calc_frame_delays(const std::vector<long>& times, int last_frame_delay) {
        auto step = [&](std::size_t i) -> long {
            if(times[i] == UNKNOWN_TIME || times[i + 1] == UNKNOWN_TIME)
                return 0;
            return times[i + 1] - times[i];
        };

        int nominal = last_frame_delay;
        for(std::size_t i = 0; nominal <= 0 && i + 1 < times.size(); ++i) {
            if(step(i) > 0) nominal = static_cast<int>(step(i));
        }
        if(nominal <= 0)
            nominal = DEFAULT_FRAME_DELAY_MS;

        std::vector<int> delays(times.size(), nominal);
        for(std::size_t i = 0; i + 1 < times.size(); ++i) {
            long delta = step(i);
            if(delta > 0)
                delays[i] = static_cast<int>(delta);
        }
        return delays;
    }

    /// The time (in ms) that a typical frame is shown, as given by the timestamps of the frames themselves: the mean
    /// of the plausible steps between frames with known, increasing timestamps (steps that are less than half or
    /// more than twice the median step, e.g. a pause in a video with a variable frame rate, are not counted).
    /// Returns 0 if there are no such steps. Since the timestamps are rounded to whole milliseconds, this is much
    /// more precise than the rounded duration of a single frame (e.g. 41.67ms for 24 FPS).
    inline double estimate_frame_step(const std::vector<long>& times) {
        std::vector<long> steps;
        for(std::size_t i = 0; i + 1 < times.size(); ++i) {
            if(times[i] != UNKNOWN_TIME && times[i + 1] != UNKNOWN_TIME && times[i + 1] > times[i])
                steps.push_back(times[i + 1] - times[i]);
        }
        if(steps.empty())
            return 0.0;
        std::vector<long> sorted = steps;
        std::sort(sorted.begin(), sorted.end());
        double median = sorted[sorted.size() / 2];
        double sum = 0;
        int count = 0;
        for(long step : steps) {
            if(step >= median / 2 && step <= median * 2) {
                sum += step;
                ++count;
            }
        }
        return count > 0 ? sum / count : median;
    }

    /// Like calc_frame_delays, but for video files: There the duration of the last frame is not given, and it is not
    /// known exactly how long frames are shown if there are no timestamps. Rather than rounding the duration of a
    /// frame once and using it for every frame that has no timestamp (24 FPS: 41.67ms, rounded to 42ms, makes the
    /// video play 0.8% too slow), the missing frames are put at their exact place on the timeline of the video, and
    /// the delays are the differences of the rounded times, so that the rounding errors do not add up.
    ///
    /// The duration of a frame is taken from the timestamps if there are enough of them (the frame rate
    /// reported for the stream can be wrong, e.g. 25 FPS for raw streams, or an average that is skewed by a start
    /// offset). Otherwise 'nominal_step_ms' (e.g. 1000 / frame rate) is used, and the default delay if that is not
    /// positive either. The last frame is shown for one step.
    inline std::vector<int> calc_video_frame_delays(const std::vector<long>& times, double nominal_step_ms) {
        std::vector<int> delays(times.size(), DEFAULT_FRAME_DELAY_MS);
        if(times.empty())
            return delays;

        double step = estimate_frame_step(times);
        if(step <= 0) step = nominal_step_ms;
        if(step <= 0) step = DEFAULT_FRAME_DELAY_MS;

        // The timeline: frames with usable timestamps keep them, all others follow their predecessor by one step.
        std::vector<double> timeline(times.size());
        bool have_previous = false;
        for(std::size_t i = 0; i < times.size(); ++i) {
            bool usable = times[i] != UNKNOWN_TIME && (!have_previous || times[i] > timeline[i - 1]);
            if(usable) {
                timeline[i] = static_cast<double>(times[i]);
            } else if(have_previous) {
                timeline[i] = timeline[i - 1] + step;
            } else {
                timeline[i] = 0.0;
            }
            have_previous = true;
        }

        auto rounded = [&](double t) { return std::lround(t); };
        for(std::size_t i = 0; i < times.size(); ++i) {
            double end = i + 1 < times.size() ? timeline[i + 1] : timeline[i] + step;
            delays[i] = static_cast<int>(std::max(1L, rounded(end) - rounded(timeline[i])));
        }
        return delays;
    }

    struct sFramePosition {
        std::size_t Frame = 0;          ///< the frame that is shown
        std::int64_t TimeInFrameUs = 0; ///< how long it has been shown already, in microseconds
        std::int64_t Loops = 0;         ///< how often the animation has been played completely
    };

    /// Advances a looping animation by 'elapsed_us' microseconds: Skips as many frames as needed (frames
    /// whose time is over are skipped even if nobody saw them), and keeps the time that is left over for the new
    /// frame. Delays are in ms; delays that are not positive count as 1 ms.
    /// The animation is played 'loop_count' times and then stays on its last frame. 0 means that it plays forever
    /// (as for the loop count in animated WebP files).
    /// Duration of one loop of the animation in microseconds, with the same rules for the delays as advance_frames.
    inline std::int64_t loop_duration_us(const std::vector<int>& delays) {
        std::int64_t loop_us = 0;
        for(int d : delays) loop_us += std::int64_t(std::max(1, d)) * 1000;
        return loop_us;
    }

    /// Same as advance_frames below, but with the loop duration ('loop_duration_us(delays)') precomputed, so that
    /// callers that advance the same animation every frame do not have to sum up all delays each time.
    inline sFramePosition advance_frames(const std::vector<int>& delays, std::int64_t loop_us, sFramePosition pos,
                                         std::int64_t elapsed_us, std::int64_t loop_count = 0) {
        if(delays.empty())
            return {};
        const std::size_t last = delays.size() - 1;
        auto finish = [&]() {
            pos.Frame = last;
            pos.TimeInFrameUs = 0;
            pos.Loops = loop_count;
            return pos;
        };
        if(pos.Frame >= delays.size())
            pos.Frame = 0;
        if(loop_count > 0 && pos.Loops >= loop_count)
            return finish();
        auto delay_us = [&](std::size_t i) -> std::int64_t { return std::int64_t(std::max(1, delays[i])) * 1000; };
        pos.TimeInFrameUs += std::max<std::int64_t>(0, elapsed_us);

        // after a long pause, skip whole loops at once
        if(pos.TimeInFrameUs >= delay_us(pos.Frame) + loop_us) {
            std::int64_t whole_loops = (pos.TimeInFrameUs - delay_us(pos.Frame)) / loop_us;
            pos.Loops += whole_loops;
            pos.TimeInFrameUs -= whole_loops * loop_us;
            if(loop_count > 0 && pos.Loops >= loop_count)
                return finish();
        }

        while(pos.TimeInFrameUs >= delay_us(pos.Frame)) {
            pos.TimeInFrameUs -= delay_us(pos.Frame);
            if(pos.Frame == last) {
                ++pos.Loops;
                if(loop_count > 0 && pos.Loops >= loop_count)
                    return finish();
                pos.Frame = 0;
            } else {
                ++pos.Frame;
            }
        }
        return pos;
    }

    inline sFramePosition advance_frames(const std::vector<int>& delays, sFramePosition pos, std::int64_t elapsed_us,
                                         std::int64_t loop_count = 0) {
        return advance_frames(delays, loop_duration_us(delays), pos, elapsed_us, loop_count);
    }
}

#endif //WM_ANIMATIONTIMING_H
