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
#include <vector>
#include "cRmlScreen.h"

/// The names and the birthday of the player, and the characters of the first rivals.
class cScreenNewGame : public cRmlScreen
{
public:
    cScreenNewGame();
    void init(bool back) override;

private:
    struct sRival { Rml::String name, about; int character = -1; };     // -1: left to chance
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String first, last, brothel, birthday, sign, difficulty, note;
        bool no_first = false, no_last = false, no_brothel = false;
        int month = 1, day = 1;
        std::vector<Rml::String> months;
        std::vector<sRival> rivals;
    };

    void setup() override;
    std::string backdrop() const override { return "menu_soft"; }
    void bind(Rml::DataModelConstructor& model);
    void random_name();
    void set_birthday(int month, int day);
    void set_rival(int index, int character);
    void start_game();
    void refresh();

    sView m_View;
};
