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

namespace traits { class ITraitSpec; }

/// All traits a girl can have: what each does, which others it excludes, where it comes from, and who of the player's
/// girls has it. The search also finds what a trait changes.
class cScreenInfoTraits : public cRmlScreen
{
public:
    cScreenInfoTraits();
    void init(bool back) override;

private:
    struct sRow { int id = 0; Rml::String name, category; bool hers = false, chosen = false; };
    struct sEffect { Rml::String label, value, tone; };
    /// Effects of one kind, e.g. on her skills.
    struct sGroup { Rml::String title, tip; std::vector<sEffect> effects; };
    struct sFact { Rml::String label, value, tip; };
    struct sLink { int id = 0; Rml::String name, place; };
    struct sChoice { Rml::String name; int count = 0; bool on = false; };
    /// A trait with all that the page says about it; made when the page opens.
    struct sTrait {
        const traits::ITraitSpec* spec = nullptr;
        std::vector<sGroup> groups;
        std::vector<Rml::String> tags;
        bool hidden = false;            ///< it has effects that are not shown
        std::string words;              ///< what the search looks at
    };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String search, category = "All kinds";
        std::vector<sChoice> categories;
        bool categories_open = false;
        int tab = 0, all = 0, hers = 0;     ///< tab 1: only those of the girl
        Rml::String girl;
        std::vector<sRow> rows;

        bool help = false, any = false;
        Rml::String name, kind, text, nothing;
        std::vector<Rml::String> tags;
        std::vector<sGroup> left, right;
        std::vector<sLink> excludes, owners;
        std::vector<sFact> origin;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void read_traits();
    void refresh();
    void show_trait();
    void choose(int id);
    void step(int direction);
    void open_girl(int id);

    std::vector<sTrait> m_Traits;       // by name
    int m_Chosen = -1;                  // a place in m_Traits
    sView m_View;
};
