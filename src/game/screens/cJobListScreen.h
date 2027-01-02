/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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
#ifndef WM_CJOBLISTSCREEN_H
#define WM_CJOBLISTSCREEN_H

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Constants.h"
#include "cRmlScreen.h"

class cBuilding;
class cJobPicker;
struct sGirl;

/// The groups of jobs that a building has.
std::vector<EJobFilter> job_groups(BuildingType type);
/// The jobs of the theatre take the whole day, so that there is one for both shifts.
bool has_shifts(BuildingType type);

/// A screen with the list of jobs (cJobPicker), which opens above the page and takes the mouse and the keys.
class cJobListScreen : public cRmlScreen {
public:
    cJobListScreen(const char* name, std::string file);
    ~cJobListScreen() override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(sKeyPress key) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    cJobPicker& job_picker() { return *m_JobPicker; }

protected:
    /// Opens the jobs of this building at a place on the screen. `on_pick` gets the job, and whether it is for both shifts.
    void open_job_list(std::vector<sGirl*> girls, cBuilding& building, bool night, const SDL_Rect& place,
                       std::function<void(JOBS, bool)> on_pick);

private:
    std::unique_ptr<cJobPicker> m_JobPicker;
};

#endif
