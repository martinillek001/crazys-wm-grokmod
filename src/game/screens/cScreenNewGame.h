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

#include "ScreenBase.h"
#include "utils/DirPath.h"

class cScreenNewGame : public screens::cNewGameBase
{
public:
    cScreenNewGame();

    void init(bool back) override;
    void Draw(const CGraphics& gfx) override;

    void update_ui();

    void start_game();

    void update_birthday();

    /// Stage 3c: the character of a starting rival goes round: chance, predatory, vengeful, cautious.
    void next_rival_character(int index);
    void update_rivals();

private:
    int currentbox = 0;
    int rival_button(int index) const;

    void setup_callbacks() override;
    void OnKeyPress(SDL_Keysym keysym) override;
};