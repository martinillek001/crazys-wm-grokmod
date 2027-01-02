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
#include <set>
#include <string>
#include <vector>
#include "Constants.h"
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

class cBuilding;
class cJobPicker;

/// The girls of the active building, whatever its kind: a table with their jobs, and a card of those who are chosen.
class cScreenGirls : public cRmlScreen
{
public:
    cScreenGirls();
    ~cScreenGirls() override;

    void init(bool back) override;
    sGirl* get_image_girl() override { return m_Girl.get(); }

    // the open job list is above the page, and takes the mouse and the keys
    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(sKeyPress key) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    cJobPicker& job_picker() { return *m_JobPicker; }
    bool is_night_shift() const { return m_Night; }
    /// The chosen girls, in the order of the building.
    std::vector<sGirl*> chosen() const;
    /// Where the job of the girl with this number in the building is on the screen.
    SDL_Rect job_cell(int row, bool night) { return page().area(job_cell_name(row, night)); }

private:
    using sChip = screen_parts::sChip;
    using sStat = screen_parts::sStat;
    /// The job of a girl in one shift.
    struct sJob {
        Rml::String text, letter, css, tip;
        int night = 0;
    };
    struct sNumber { Rml::String text; int value = 0; Rml::String label; };
    struct sRow {
        int id = 0;                             ///< her number in the building
        Rml::String name, letters;
        int face = 0;
        std::vector<sChip> chips;
        std::vector<sJob> jobs;
        std::vector<sStat> stats;               ///< health, happiness, tiredness
        int refuse = 0;
        Rml::String refuse_tone;
        std::vector<sNumber> numbers;           ///< the columns of this kind of building
        bool chosen = false;
        // for the tabs and the order
        bool attention = false, slave = false, resting = false;
        std::uint64_t girl = 0;
    };
    struct sHead { Rml::String id, label, tip; };
    struct sTab { Rml::String label; int count = 0; };
    /// Another screen of this kind of building, e.g. the league.
    struct sLink { Rml::String label, icon, window, key, tip; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String building, about, icon, search, sort, nobody, free_rooms;
        bool down = false;
        int tab = 0, num_chosen = 0;
        std::vector<sTab> tabs;
        std::vector<sHead> job_heads, stat_heads, number_heads;
        std::vector<sLink> links;
        std::vector<sRow> rows;

        Rml::String kind = "none", name, warning, note, mood;
        std::vector<sChip> chips, traits;
        std::vector<sStat> stats;
        std::vector<sNumber> facts;
        std::vector<sJob> shifts;
        // why something cannot be done now; empty if it can
        Rml::String details_not, free_not, sell_not, fire_not, sell_text, fire_text;
    };
    enum ETab { ALL, ATTENTION, SLAVES, FREE, DAY_OFF };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    static std::string job_cell_name(int row, bool night);

    /// Looks at all girls again.
    void read_girls();
    sRow read_girl(sGirl& girl, int id) const;
    sJob read_job(const sGirl& girl, bool night) const;
    /// Shows the rows that fit the tab and the search, and the card.
    void refresh();
    void fill_rows();
    void fill_card();
    void fill_girl(sGirl& girl);
    void fill_many(const std::vector<sGirl*>& girls);
    void fill_actions(const std::vector<sGirl*>& girls);
    void update_image();

    void choose(int id, bool add = false);
    void click_row(const cRmlPage::sAction& action);
    void step(int direction);
    void view_details(int id);
    void free_girls();
    void sell_girls();
    void fire_girls();
    std::vector<sGirl*> chosen_slaves() const;
    /// The free ones who can be fired, which a wife cannot.
    std::vector<sGirl*> chosen_to_fire() const;

    /// The keyboard works on the day (Z) or the night (C) job; a click on a job picks its shift too.
    void set_shift(bool night);
    void open_job_picker(const std::string& anchor, bool night);
    /// E and Q: the previous or next job of this building in this shift, for all chosen girls.
    void step_job(int steps);
    /// W and S: the first job of the previous or next group.
    void step_job_type(int steps);
    void assign(JOBS job, bool both_shifts);
    bool fits_shift(JOBS job) const;

    sView m_View;
    std::vector<sRow> m_Rows;
    std::vector<EJobFilter> m_JobFilters;
    std::unique_ptr<cJobPicker> m_JobPicker;
    const cBuilding* m_Building = nullptr;
    std::set<std::uint64_t> m_Chosen;
    std::shared_ptr<sGirl> m_Girl;              ///< whose picture is shown
    int m_Cursor = -1;                          ///< where the arrow keys go on from
    bool m_Night = false;
};
