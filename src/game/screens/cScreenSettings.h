/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#pragma once

#include <string>
#include <vector>
#include "ScreenBase.h"

/// A window size that the settings offer.
struct sWindowSize {
    int width;
    int height;
    bool operator==(const sWindowSize& o) const { return width == o.width && height == o.height; }
};

class cScreenSettings : public screens::cSettingsBase
{
public:
    cScreenSettings();
    void init(bool back) override;
    void process() override { };
    void Draw(const CGraphics& gfx) override;

    void update_settings();

    /// The sizes in the list: common sizes that fit on the screen, the screen's own size and the current one, the
    /// smallest first. A screen size of 0 means it is not known, and then every common size is offered.
    static std::vector<sWindowSize> offered_sizes(sWindowSize screen, sWindowSize current);
    /// "16:9", "16:10", "4:3", "5:4", "21:9", or "" for other shapes.
    static std::string shape_of(sWindowSize size);

    int size_list() const { return m_SizeList_id; }
    const std::vector<sWindowSize>& sizes() const { return m_Sizes; }

private:
    void setup_callbacks() override;
    void fill_sizes();
    void select_size_of_fields();
    void update_fullscreen();

    std::vector<sWindowSize> m_Sizes;
    sWindowSize m_Screen{0, 0};
};