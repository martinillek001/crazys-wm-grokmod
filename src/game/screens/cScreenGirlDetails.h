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
#pragma once

#include <memory>
#include <string>
#include <vector>
#include "RmlGirlSheet.h"
#include "cJobListScreen.h"

/// One girl: her sheet, her picture, and her work, her living and what the player can do with her.
class cScreenGirlDetails : public cJobListScreen
{
public:
    cScreenGirlDetails();
    ~cScreenGirlDetails() override;

    void init(bool back) override;
    void process() override;
    sGirl* get_image_girl() override;

    /// Her condition, skills, stats and job ratings, and which page of them is open.
    const sGirlSheet& sheet() const { return m_Sheet; }
    int sheet_page() const { return m_View.page; }

private:
    struct sPage { Rml::String label; };
    /// What she does in a shift. `note`: how likely she refuses it, or wins the fight.
    struct sJob { Rml::String id, label, text, letter, tip, note, tone; int night = 0; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String name;
        std::vector<sPage> pages;
        int page = 0;
        std::vector<screen_parts::sSection> sections;

        Rml::String busy;               ///< why she does no work: the dungeon, a treatment
        std::vector<sJob> jobs;
        bool forced = false, can_force = false, pills = false;
        int room = 0, room_likes = 0;   ///< the level, and where the mark of what she expects is, in percent
        Rml::String room_text, room_tip;
        int share = 0, promise = -1;    ///< the share of the house, and the most he promised her
        Rml::String share_text;
        std::vector<screen_parts::sChip> traits;

        Rml::String talks;
        bool can_talk = false, has_building = false, has_gold = false, arena = false, locked = false;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    /// Shows her as she is now.
    void refresh();
    void fill_work();
    void fill_living();
    void fill_traits();
    sJob read_job(bool night) const;
    void show_page(int page);

    void cycle(int direction);
    void open_jobs(bool night);
    void assign(JOBS job, bool night, bool both_shifts);
    void set_room(int level);
    void set_share(int percent);

    void interact();
    void show_items();
    void take_gold();
    void send_to_dungeon();
    void release_from_dungeon();
    /// The list of what the clinic can do for her, or the way out of a treatment.
    void choose_treatment();
    /// Her style and her tactics in the arena.
    void choose_fight();
    void choose_style();
    void choose_second_style();
    void choose_tactics();

    std::shared_ptr<sGirl> m_SelectedGirl;
    const sGirl* m_Shown = nullptr;         ///< whose picture and sheet the page has
    sGirlSheet m_Sheet;
    sView m_View;
    /// After a deed: everything again in the next frame, so that no other button is under the pressed mouse.
    bool m_Refresh = false;
};
