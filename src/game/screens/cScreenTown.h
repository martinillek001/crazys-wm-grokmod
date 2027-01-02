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

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"
#include "cTownMap.h"
#include "HouseBets.h"

struct static_brothel_data;
class cBuilding;

/*!
 * \brief The town: an illustrated map with the player's buildings, the ones for sale and the places of the town.
 * \details The map (cTownMap) is drawn by itself, and the document (town.rml) is over it: the card of the building that was
 * clicked with its numbers and what can be done there, what the map shows, and the buttons. A double click does the
 * first thing that can be done directly. The actions are the ones the old building buttons had: buying a building, opening it, or
 * opening the bank, the shop and so on. Nothing about them changed.
 */
class cScreenTown : public cRmlScreen
{
public:
    cScreenTown();
    ~cScreenTown() override;

    void init(bool back) override;
    void process() override;
    void do_walk();
    std::string walk_no_luck();

    sGirl* get_image_girl() override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(sKeyPress keysym) override;
    /// Tab and Shift+Tab go through the player's buildings.
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    /// Shows a place of the town with its card open, e.g. "bank" or "town_hall".
    void open_place(const std::string& name);

    /// What the map shows for a lot: whose it is, its numbers and what can be done there.
    sTownLotInfo lot_info(const sTownLot& lot) const;
    /// Stage 6b: the key of the Districts overlay: the player, each rival and nobody, in their colours.
    std::vector<sTownKeyEntry> district_key() const;

    static constexpr int LIGHT_OFF = 3;

    // for tests
    static inline bool LivesAnywhere = false;      ///< the effects also without a graphics card
    cTownMap& town_map() { return *m_Map; }

private:
    struct sFact { Rml::String label, value, color; };
    struct sNote { Rml::String title, text; };
    struct sBadge { Rml::String icon, text; };
    struct sAction { Rml::String label, key; bool off = false; };
    struct sOverlay { Rml::String label, icon, title, tip; };
    struct sKeyEntry { Rml::String label, color; };
    /// What the document shows; the names are the same there.
    struct sView {
        bool open = false;          ///< the card
        bool left = false;          ///< it is at the left, because the building is where it would be at the right
        bool mine = false;
        Rml::String title, about, medal, description, list_title, need, requirement;
        std::vector<sFact> facts, list;
        std::vector<sNote> notes;
        std::vector<sBadge> badges;
        std::vector<sAction> actions;

        std::vector<sOverlay> overlays;
        int overlay = 0;
        Rml::String caption;
        std::vector<sKeyEntry> owners;      ///< the colours of the districts while they are shown
        bool names = true;
        bool can_walk = true;
        int light = 0;              ///< of the living town, as ETownLight; LIGHT_OFF without the effects
        bool no_life = false;       ///< the effects need a graphics card
        bool girl = false;          ///< a script shows a woman
    };

    std::shared_ptr<sGirl> m_MeetingGirl;
    std::unique_ptr<cTownMap> m_Map;
    std::uint32_t m_LastFrame = 0;
    bool m_first_walk = true;
    bool m_ClickOnPage = false;
    int m_Shown = -1;               ///< the lot whose card was shown last
    sView m_View;

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    void walk();
    void zoom(int steps);
    /// The living town: an ETownLight, or LIGHT_OFF for the plain map. The choice is kept with the settings.
    void choose_light(int light);
    void show_active();
    /// Shows what the map has chosen.
    void show();
    /// Whether the card would cover the building, at the right or at the left.
    bool card_covers(bool left);
    void buy_building(int slot, const std::string& lot);
    /// Stage 2c: papers for the slaves without them, at the slave market.
    void buy_papers();
    void deposit(long amount);
    void withdraw(long amount);
    /// Stage 2c: the moneylender's loan, and what he takes against it.
    void borrow(long amount);
    void repay(long amount);
    void give_slaves();
    void give_building();
    /// The recruiter at the city gate, one of the player's free girls.
    void send_recruiter();
    /// Stage 8 of the arena: the two questions of a bet of the houses with the rival on this lot (HouseBets.h).
    void choose_bet_fighter(const std::string& lot);
    void choose_bet_stake(const std::string& lot, const houses::sPair& pair);
    void on_lot_action(const sTownLot& lot, int action);
    /// The card of a building, a rival's brothel or a place of the town (lot_info adds its district).
    sTownLotInfo building_info(const sTownLot& lot) const;
    void update_viewport();
    // fresh numbers on the map and the walk button, without closing the card
    void refresh();
};

/// Opens the town map over the office with the card of one of its places open, e.g. "bank" or "town_hall".
void open_town_place(const std::string& name);

