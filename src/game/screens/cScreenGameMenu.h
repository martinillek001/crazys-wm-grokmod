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

#pragma once

#include <string>
#include "cRmlScreen.h"

/// The menu during a game, above the screen it was opened from.
class cScreenGameMenu : public cRmlScreen
{
public:
    cScreenGameMenu();
    void init(bool back) override;
    bool IsTransparent() const override { return true; }

private:
    void setup() override;
    void save();
    void ask_name();
    void save_as(const std::string& name);
    /// Asks before the game is left.
    void leave(const std::string& question, std::function<void()> action);

    /// What the document shows.
    struct sView { Rml::String about, saved, file; } m_View;
};
