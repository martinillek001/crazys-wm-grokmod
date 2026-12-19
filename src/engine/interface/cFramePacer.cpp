/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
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

#include "interface/cFramePacer.h"
#include <algorithm>

cFramePacer::cFramePacer(int fps) : m_FPS(1), m_PeriodUs(1000000) {
    SetFramesPerSecond(fps);
}

void cFramePacer::SetFramesPerSecond(int fps) {
    fps = std::max(1, fps);
    if (fps == m_FPS) return;
    m_FPS = fps;
    m_PeriodUs = 1000000 / fps;
    m_Started = false;
}

std::int64_t cFramePacer::WaitAfterFrame(std::int64_t now_us) {
    if (!m_Started) {
        // the first frame (or the first after a change of rate) defines the schedule
        m_Started = true;
        m_NextFrameUs = now_us;
    }
    m_NextFrameUs += m_PeriodUs;
    if (m_NextFrameUs > now_us) {
        return m_NextFrameUs - now_us;
    }
    // late: start the next frame right away. If we are more than a whole frame behind, do not try to catch up
    // with a burst of frames; plan from now on instead.
    if (now_us - m_NextFrameUs > m_PeriodUs) {
        m_NextFrameUs = now_us;
    }
    return 0;
}
