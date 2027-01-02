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

#ifndef WM_PLAINOFFICE_H
#define WM_PLAINOFFICE_H

namespace test_game {
    /// A screen with the name of the office for cInterfaceWindowXML, seen from the folder of the theme (cTheme::screen_file).
    /// Only for tests of what all windows share.
    constexpr const char* PLAIN_OFFICE = "../../../src/game/testdata/plain_office.xml";
    /// The same with the buttons of the old town: a tooltip for each, and N for the next week.
    constexpr const char* PLAIN_TOWN = "../../../src/game/testdata/plain_town.xml";
    /// The same with a list, a picture, texts and the buttons of the old girls of a rival.
    constexpr const char* PLAIN_GIRLS = "../../../src/game/testdata/plain_girls.xml";
}

#endif
