/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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

#include <deque>
#include <memory>
#include <string>
#include <vector>
#include "cRmlScreen.h"
#include "cEvents.h"
#include "cSummaryFeed.h"
#include "images/sImageSpec.h"

class cBuilding;

/*!
 * \brief The week summary: everything that happened in the last week, as one feed.
 * \details What needs the player's attention (warnings and dangers) comes first, then the reports of each building
 * with its girls, the gangs, the dungeon, the rivals and the town. Filters on the left narrow it down; the selected
 * entry is shown in full on the right, with its picture and buttons that open the girl, the building or the gangs.
 */
class cScreenTurnSummary : public cRmlScreen
{
public:
    cScreenTurnSummary();

    void init(bool back) override;
    void process() override;
    void Draw(const CGraphics& gfx) override;
    void OnKeyPress(sKeyPress keysym) override;

    /// Reads the events of the week again. With `reset`, the filter and the selection start over.
    void rebuild(bool reset);

    cSummaryFeed& feed() { return m_Feed; }
    /// The kind of picture a report asks for; null if there is none.
    const sImageSpec* report_image(int entry, int report) const {
        if (entry < 0 || entry >= (int)m_Subjects.size()) return nullptr;
        const auto& images = m_Subjects[entry].images;
        return report >= 0 && report < (int)images.size() ? &images[report] : nullptr;
    }

private:
    /// What a feed entry is about, for the pictures and the buttons.
    struct sSubject {
        cBuilding* building = nullptr;
        std::shared_ptr<sGirl> girl;
        std::vector<sImageSpec> images;                             ///< one per report
        std::vector<std::shared_ptr<const CombatReport>> fights;    ///< one per report; null if it was no fight
    };
    struct sNumber { Rml::String label, value, tone, tip; };
    struct sFilterLine { Rml::String head, text, icon, key, tip; int count = 0; bool on = false; };
    struct sRow { int id = 0; Rml::String title, tag, text, reports, go, icon, tone; bool chosen = false; };
    struct sRows { Rml::String title, icon, sort; bool important = false; std::vector<sRow> rows; };
    struct sTab { Rml::String text, count, tone; bool on = false; };
    struct sButton { Rml::String label, icon, tip; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String heading, note, none, none_tip;
        std::vector<sNumber> numbers;
        std::vector<sFilterLine> filters;
        std::vector<sRows> groups;

        bool any = false, important = false, picture = false, full = false, fight = false;
        Rml::String kicker, tone, title, tag, text, picture_note, full_title;
        std::vector<sTab> tabs;
        Rml::String page, page_name, page_tone;     ///< "2 of 7" and what this one is; empty if there is only one
        bool first = false, last = false;
        sButton open, place;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void show(bool chosen);
    void show_list();
    void show_entry();
    void show_picture(bool chosen);
    void toggle_sort();
    /// Opens what an entry is about: the girl, the building or the gangs.
    void go_to(int entry);
    void go_to_place(int entry);
    void show_fight();
    std::string pick_image(const sSubject& subject, std::uint64_t key, int report);

    std::vector<sSubject> m_Subjects;
    cSummaryFeed m_Feed;
    sView m_View;
    int m_Week = -1;
    int m_ScrolledTo = -1;      ///< the entry that the list was scrolled to last
    std::string m_ImageFile;

    // Tracking recently presented images
    struct sRecent {
        std::uint64_t Key;
        int Report;
        int Week;
        std::string Image;
    };
    std::deque<sRecent> m_RecentImages;
};
