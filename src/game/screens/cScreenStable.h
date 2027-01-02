/*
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

#include "Stable.h"
#include "cGearScreen.h"

/**
 * The stables: what each racer of the player drives, what there is for the one who is chosen, from the town, the workshop
 * or the stables, and what the player wants for all of them without being asked.
 */
class cScreenStable : public cGearScreen
{
public:
    cScreenStable();

private:
    std::vector<sGirl*> find_people() const override;
    void fill() override;
    void strip() override;
    void cancel(int place) override;
    void choose_grade(int grade) override;
    void toggle(int index) override;
    void run(const std::string& deed) override;

    void show_people();
    void show_woman(const sGirl& her);
    void show_wares(const sGirl& her);
    void show_piece(const sGirl& her);
    void show_wishes();
};
