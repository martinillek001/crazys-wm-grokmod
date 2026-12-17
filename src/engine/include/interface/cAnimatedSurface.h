/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders 
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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

#include <string>
#include <vector>
#include <chrono>
#include <cstdint>
#include "interface/fwd.hpp"
#include "interface/cSurface.h"

struct sAnimationFrame {
    cSurface surface;
    int delay;
};

// Class to hold the data for a single animation within an image
class cAnimatedSurface
{
public:
    cAnimatedSurface() = default;
    /// 'loop_count' is how often the animation is played. 0 means forever.
    cAnimatedSurface(std::string file_name, std::vector<sAnimationFrame>, int loop_count = 0);

    explicit operator bool() const { return !m_Frames.empty(); }

    // Drawing functions
    void DrawSurface(int x, int y, SDL_Rect* clip = nullptr) const;
    void UpdateFrame();

    int GetWidth() const;
    int GetHeight() const;

    std::string GetFileName() const { return m_FileName; }

    /// The number of frames and for how long each of them is shown (in ms). The playback time of one loop is their sum.
    std::size_t GetNumFrames() const { return m_Frames.size(); }
    const std::vector<int>& GetFrameDelays() const { return m_Delays; }
private:
    std::chrono::high_resolution_clock::time_point m_LastTime {};
    std::vector<sAnimationFrame> m_Frames;
    /// The frame delays (ms) and the duration of one loop (us), computed once in the constructor, because
    /// UpdateFrame runs on every draw of the widget.
    std::vector<int> m_Delays;
    std::int64_t m_LoopDurationUs = 0;

    int m_CurrentFrame = 0;
    /// how long the current frame has been shown, in microseconds
    std::int64_t m_TimeInFrameUs = 0;                // Current frame in a playing animation
    std::int64_t m_Loops = 0;                        // how often the animation has been played completely
    int m_LoopCount = 0;                             // how often it is to be played in total, 0 means forever

    std::string m_FileName;
};
