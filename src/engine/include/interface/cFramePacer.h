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
#ifndef WM_CFRAMEPACER_H
#define WM_CFRAMEPACER_H

#include <cstdint>

/// Frames per second of the interface while the window can be seen.
constexpr int FRAMES_PER_SECOND = 60;
/// Frames per second while the window is minimized or hidden, so that the game does not use the CPU for nothing.
constexpr int HIDDEN_FRAMES_PER_SECOND = 10;

/*!
 * \brief Decides how long to wait after a frame, so that frames start at a steady rate.
 * \details Frames are planned on a fixed schedule: frame n starts n periods after the first one. Sleeping in whole
 * milliseconds would give 62.5 frames per second at a period of 16.7 ms; because the next wait makes up for an early
 * or late wake-up, the average stays at the requested rate. A frame that runs late is not followed by a burst of
 * short frames: if the game falls more than one period behind, the schedule starts again from the current time.
 * Times are in microseconds and only need to increase; their origin does not matter.
 */
class cFramePacer
{
public:
    explicit cFramePacer(int fps);

    /// Changes the rate, e.g. while the window is minimized. The schedule starts again with the next frame.
    void SetFramesPerSecond(int fps);
    int GetFramesPerSecond() const { return m_FPS; }
    std::int64_t GetPeriodUs() const { return m_PeriodUs; }

    /// Returns how many microseconds to wait after a frame that ended at `now_us`. Never negative.
    std::int64_t WaitAfterFrame(std::int64_t now_us);

private:
    int m_FPS;
    std::int64_t m_PeriodUs;
    bool m_Started = false;
    std::int64_t m_NextFrameUs = 0;   // when the next frame should start
};

#endif //WM_CFRAMEPACER_H
