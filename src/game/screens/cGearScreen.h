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

#include <string>
#include <vector>
#include "cRmlScreen.h"

struct sGirl;

/**
 * What the women of the arena need for their work: the kit of the fighters (cScreenKit) and the stables of the racers
 * (cScreenStable). Both show gear.rml: on the left the women, in the middle what the chosen one has and what there is for
 * her, and on the right what the player wants for all of them without being asked.
 */
class cGearScreen : public cRmlScreen
{
public:
    void init(bool back) override;

    /// The chosen woman, or nullptr if there is none.
    sGirl* girl() const;

protected:
    /// A woman; `orders` is how many things are ordered for her.
    struct sPerson { Rml::String name, letters, kind, has, value; int face = 0, orders = 0; bool chosen = false; };
    /// One of her places, with what is in it and what is ordered for it.
    struct sPlace { int id = 0; Rml::String label, what, note, order, tone; };
    /// What there is for her. `id` is the number the screen knows it by.
    struct sWares { int id = 0; Rml::String name, does, workshop, town, store, state; bool on = false, off = false, chosen = false; };
    /// A button for the chosen thing. `why_not` disables it.
    struct sDeed { Rml::String id, label, tip, why_not; bool main = false; };
    struct sOption { Rml::String label, tip; bool on = false; };
    struct sSwitch { Rml::String label, text; bool on = false; };
    struct sFact { Rml::String label, value, tip; };
    struct sText { Rml::String text, tone; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String title, people_title, value_title, has_tip, nobody;
        std::vector<sPerson> people;

        bool has_girl = false, can_strip = false, has_store = false;
        Rml::String name, strength, strip, strip_tip;
        std::vector<sText> notes;
        std::vector<sPlace> places;
        Rml::String habit_title, habit_tip;
        std::vector<sOption> habits;
        std::vector<sWares> wares;
        Rml::String ware, about;
        std::vector<sText> ware_notes;
        std::vector<sDeed> deeds;

        std::vector<sFact> facts;
        Rml::String store_title, store_note, wishes_title, grade_title, grade_note, more;
        std::vector<sOption> grades;
        std::vector<sSwitch> switches;
    };

    explicit cGearScreen(const char* name);

    /// The women who belong here, in their order.
    virtual std::vector<sGirl*> find_people() const = 0;
    /// Fills m_View. The lists are empty before.
    virtual void fill() = 0;
    virtual void strip() = 0;                       ///< all of hers goes back
    virtual void cancel(int place) = 0;             ///< an order
    virtual void choose_habit(int) {}
    virtual void choose_grade(int grade) = 0;
    virtual void toggle(int index) = 0;
    virtual void run(const std::string& deed) = 0;  ///< a button for the chosen thing

    const std::vector<sGirl*>& people() const { return m_People; }
    /// A woman for the list, without what she has.
    sPerson person(const sGirl& girl) const;
    void refresh();

    int m_Ware = 0;                                 ///< the id of the chosen thing
    sView m_View;

private:
    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void choose_person(int index);
    void choose_ware(int id);
    void step_person(int direction);
    void step_ware(int direction);

    std::vector<sGirl*> m_People;                   ///< as long as the screen is open
    int m_Girl = 0;                                 ///< in m_People
};
