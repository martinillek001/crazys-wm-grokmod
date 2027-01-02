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
#include "Constants.h"
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

class cBuilding;

/// Another screen that only one kind of building has, such as the league of the arena.
struct sBuildingLink { Rml::String label, icon, window, key, tip; };
std::vector<sBuildingLink> building_links(BuildingType type);
/// Makes it known to a document, and lists of it.
void register_building_links(Rml::DataModelConstructor& model);

/// A line of the list of the player's buildings.
struct sBuildingRow {
    int id = 0;                 ///< the place of the building in the player's list
    Rml::String name, icon, about, profit, tone;
    bool warning = false;       ///< it lacks something
    bool chosen = false;
};
std::vector<sBuildingRow> building_rows(const cBuilding& chosen);
/// "5 buildings · 12 girls"
std::string buildings_text();
void register_building_rows(Rml::DataModelConstructor& model);

/// All buildings of the player, and how the active one is doing: its last week, who works there and what it lacks.
class cScreenBuilding : public cRmlScreen
{
public:
    cScreenBuilding();
    void init(bool back) override;

private:
    struct sFact { Rml::String label, value, tone, tip; };
    /// A job, and who does it.
    struct sJob { Rml::String name, day, night, who, tip; };
    /// What it lacks; a click opens `window`.
    struct sNeed { Rml::String title, text, tone, window; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about;
        std::vector<sBuildingRow> rows;

        Rml::String name, kind, picture, closed;
        std::vector<sFact> week, state, you;
        Rml::String given_title, given, applicants;
        bool shifts = true;
        std::vector<sJob> jobs;
        std::vector<sNeed> needs;

        std::vector<sBuildingLink> links;
        Rml::String meet, meet_tip, meet_not;       ///< the walk or the casting; empty if there is none
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void refresh();
    void show_picture(const cBuilding& building);
    void fill_week(const cBuilding& building);
    void fill_state(const cBuilding& building);
    void fill_jobs(const cBuilding& building);
    void fill_needs(const cBuilding& building);
    void choose(int id);
    void step(int direction);
    void meet();

    sView m_View;
    std::string m_PictureFile;      ///< the one that is loaded as m_View.picture
};
