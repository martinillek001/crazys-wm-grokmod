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

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "RmlGirlSheet.h"
#include "cRmlScreen.h"

namespace prison { struct sGangMen; }

/// The town prison: who sits there, what is known of her, and what you can do for her, or with her.
class cScreenPrison : public cRmlScreen
{
public:
    cScreenPrison();

    void init(bool back) override;
    sGirl* get_image_girl() override { return m_Girl.get(); }

    /// Does one of the things on offer for the chosen prisoner, such as "offer", "buy" or "rig". False if it is not on
    /// offer, or not possible now.
    bool act(const std::string& kind);

    // for tests
    /// Where a girl goes who comes out; nullptr is the dungeon.
    const cBuilding* target() const { return m_Target; }
    /// The chosen girl, or nullptr for the men of a gang.
    sGirl* girl() const { return m_Girl.get(); }

private:
    using sChip = screen_parts::sChip;
    /// A girl, or the men of a gang.
    struct sRow {
        int id = 0;                 ///< her place in the prison; from MEN on, the place in the list of the gangs
        Rml::String name, letters, offence, weeks, price, chance;
        int face = 0;
        std::vector<sChip> chips;
        bool men = false;
        bool possible = false;      ///< you can get them out now
        bool chosen = false;

        bool yours = false;
        int weeks_left = 0, cost = 0;
    };
    struct sTab { Rml::String label; int count = 0; };
    /// Something you can do for the chosen prisoner. `why` says why it is not possible now.
    struct sDeed { Rml::String kind, label, price, icon, style, text, tip, why; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about, sort, nobody;
        bool down = false;
        int tab = 0, page = 0;
        std::vector<sTab> tabs;
        std::vector<sRow> rows;

        bool has_girl = false, has_men = false;
        Rml::String name, story, men_text;
        std::vector<sTab> pages;
        std::vector<screen_parts::sSection> sections;

        std::vector<screen_parts::sFact> facts;
        std::vector<sDeed> deeds;
        Rml::String nothing;        ///< why there is nothing to do
        bool moves = false;         ///< she can come to you, so you choose where
        Rml::String target, target_icon, target_free, target_tone, arrives;
        std::vector<screen_parts::sPlace> places;
        bool open = false;          ///< the list of places
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void refresh();
    void fill_rows();
    void fill_sheet();
    void fill_places();
    void fill_deeds();
    void girl_deeds(sGirl& girl);
    void men_deeds(const prison::sGangMen& men);
    /// The chosen building, or if it is full, the one with the most free rooms; nullptr is the dungeon.
    void find_target();
    void choose(int id);
    void step(int direction);
    void show_page(int page);
    void rig_trial();
    void break_out();
    const prison::sGangMen* men() const;

    sView m_View;
    std::vector<sRow> m_Rows;
    std::uint64_t m_Chosen = 0;             ///< the ID of the girl; 0 for men
    int m_Men = -1;                         ///< or the place of the men
    int m_Place = 0;                        ///< the place in the table, in case they are gone
    std::shared_ptr<sGirl> m_Girl;
    cBuilding* m_Target = nullptr;
    bool m_Picked = false;                  ///< the player has chosen the target
};
