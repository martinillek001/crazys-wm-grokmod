/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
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

#include "interface/cAnimatedSurface.h"
#include "interface/cSurface.h"
#include "CLog.h"
#include "interface/cImageCache.h"
#include <chrono>
#include <vector>
#include "interface/AnimationTiming.h"

cAnimatedSurface::cAnimatedSurface(std::string file_name, std::vector<sAnimationFrame> frames, int loop_count) :
    m_Frames(std::move(frames)),
    m_LoopCount(std::max(0, loop_count)),
    m_FileName(std::move(file_name))
{
    m_Delays.reserve(m_Frames.size());
    for(const auto& frame : m_Frames) m_Delays.push_back(frame.delay);
    m_LoopDurationUs = animation::loop_duration_us(m_Delays);
}

void cAnimatedSurface::DrawSurface(int x, int y, SDL_Rect * clip) const
{
    if(m_Frames.empty())
        return;

    m_Frames[m_CurrentFrame].surface.DrawSurface(x, y, clip);
}

void cAnimatedSurface::UpdateFrame()
{
    if(m_Frames.empty())
        return;
    auto now = std::chrono::high_resolution_clock::now();
    if (m_LastTime.time_since_epoch().count() == 0)
    {
        m_LastTime = now;
        return;
    }
    // Use the time that has actually passed: If UpdateFrame is called less often than the frames change (slow
    // frame rate of the game, long frames), we skip frames instead of slowing the animation down, and the time
    // that is left over is not lost. (This used to advance by at most one frame per call, and restart the timer.)
    auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - m_LastTime).count();
    m_LastTime = now;
    auto pos = animation::advance_frames(m_Delays, m_LoopDurationUs,
                                         {std::size_t(m_CurrentFrame), m_TimeInFrameUs, m_Loops}, elapsed, m_LoopCount);
    m_CurrentFrame = static_cast<int>(pos.Frame);
    m_TimeInFrameUs = pos.TimeInFrameUs;
    m_Loops = pos.Loops;
}

int cAnimatedSurface::GetWidth() const {
    return m_Frames.at(m_CurrentFrame).surface.GetWidth();
}

int cAnimatedSurface::GetHeight() const {
    return m_Frames.at(m_CurrentFrame).surface.GetHeight();
}
