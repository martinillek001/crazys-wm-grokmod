/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
* who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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

#ifndef WM_CGAMEWINDOW_H
#define WM_CGAMEWINDOW_H

#include <cstdint>
#include "interface/cInterfaceWindowXML.h"
#include "images/sImageSpec.h"

class cBuilding;
class sGirl;
struct sAntiPregStock;

class cGameWindow : public cInterfaceWindowXML {
public:
    using cInterfaceWindowXML::cInterfaceWindowXML;

    /// This function should be overwriden by screens that expect scripts to change an image.
    /// This is not a perfect solution, but will do for now.
    void UpdateImage(sImagePreset imagetype, std::uint64_t seed=0);
    void UpdateImage(const sImageSpec& spec, std::uint64_t seed=0);
    void UpdateImage(const std::string& file_name);
    void PrepareImage(int id, const std::string& file_name);
    void PrepareImage(int id, const sGirl& girl, const sImageSpec& spec, std::uint64_t seed=0);
    void PrepareImage(int id, const sGirl& girl, sImagePreset image, std::uint64_t seed=0);
    virtual sGirl* get_image_girl() { return nullptr; };
    /// Shows the picture of a woman a script is about who is in none of the player's buildings, where there is room;
    /// nullptr when the script is done with her.
    virtual void ShowVisitor(const sGirl* girl) {}
    /// Whether the screen shows this girl itself, or will when the script wants it. Then the dialogs of a script
    /// about her do not show her, too.
    virtual bool ShowsGirl(const sGirl& girl) { return get_image_girl() == &girl; }
    /// Her picture can be seen now. In the town, a story about a girl begins before she does.
    virtual bool IsGirlVisible(const sGirl& girl) {
        const auto picture = GetWidget(m_MainImageId);
        return ShowsGirl(girl) && picture && !picture->IsHidden();
    }

protected:
    // active building
    cBuilding& active_building() const;
    void set_active_building(cBuilding* building);
    cBuilding& cycle_building(int direction);

    // active girls
    sGirl& active_girl() const;
    std::shared_ptr<sGirl> selected_girl() const;
    void set_active_girl(std::shared_ptr<sGirl> girl);

    void reset_cycle_list();
    void cycle_girl_forward();
    void cycle_girl_backward();
    bool cycle_to(const sGirl* target);
    bool remove_from_cycle();

    void add_to_cycle_list(std::shared_ptr<sGirl> girl);

    /// Buys anti-pregnancy potions for a building or the dungeon, as many as fit in; tells the player if it cannot.
    void buy_anti_preg_potions(sAntiPregStock& stock, int amount);

    int m_MainImageId = -1;
private:

};

#endif //WM_CGAMEWINDOW_H
