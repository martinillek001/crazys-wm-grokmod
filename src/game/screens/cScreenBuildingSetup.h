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

#include <functional>
#include <string>
#include <vector>
#include "Constants.h"
#include "cRmlScreen.h"
#include "cScreenBuilding.h"

class cBuilding;

/// What the player decides about a building: its rooms and class, what is bought for it, and what its girls offer. Each
/// kind of building has cards of its own.
class cScreenBuildingSetup : public cRmlScreen
{
public:
    cScreenBuildingSetup();
    void init(bool back) override;

    /// Something a guest may want. `Pregnancy`: it can make a girl pregnant.
    struct sOffer { SKILLS Skill; const char* Name; bool Pregnancy; };
    static const std::vector<sOffer>& offers();

private:
    /// A line of a card that does something: to buy, to choose, or to turn on and off.
    struct sLine {
        Rml::String id, label, text;
        Rml::String button, icon;           ///< of what is bought; no button if it is here already
        bool on = false, disabled = false;
        std::function<void()> run;
    };
    struct sCard {
        Rml::String id, title, icon, text;
        std::vector<sLine> things;          ///< to buy or to do
        std::vector<sLine> choices;         ///< one of them
        std::vector<sLine> switches;
    };
    struct sOfferRow { int id = 0; Rml::String label; bool on = false, pregnancy = false; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about;
        std::vector<sBuildingRow> rows;
        Rml::String name, kind;
        std::vector<sCard> left, right;

        bool advertises = false, can_advertise = false;
        Rml::String posters, advert_text, advert_result;
        int advert = 0;

        bool rests = false;
        int rest_from = 0, rest_to = 0;

        std::vector<sOfferRow> offers;
        int offered = 0;
        Rml::String refused;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void refresh();
    void run(const std::string& id);
    void choose(int id);
    void step(int direction);

    sCard& card(std::vector<sCard>& column, const char* id, const char* title, const char* icon, std::string text = "");
    void rooms_card();
    void potions_card();
    void supplies_card();
    void brothel_cards();
    void arena_cards();
    void casino_cards();
    void clinic_cards();
    void school_cards();
    void farm_cards();
    void house_cards();
    void residence_card();

    void offer(int id);
    void offer_all();
    void advertise(int gold);
    void rest(bool from, int percent);
    void rebuild_house();
    void add_wing(unsigned wing);
    void write_letter();
    void choose_scholar();
    void step_down();
    /// Says what came of it, and shows the building as it is now.
    void tell(bool done, const std::string& success, const std::string& failure);

    sView m_View;
};
