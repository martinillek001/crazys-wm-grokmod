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
#include "ScreenBase.h"
#include "cTownMap.h"
#include "HouseBets.h"

struct static_brothel_data;
class cBuilding;

/*!
 * \brief The town: an illustrated map with the player's buildings, the ones for sale and the places of the town.
 * \details A click on a building opens a card with its numbers and what can be done there; a double click does the
 * first of these directly. The actions are the ones the old building buttons had: buying a building, opening it, or
 * opening the bank, the shop and so on. Nothing about them changed.
 */
class cScreenTown : public screens::cTownScreenBase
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
    void OnKeyPress(SDL_Keysym keysym) override;
    /// Tab and Shift+Tab go through the player's buildings.
    bool OnTabKey(bool backwards) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    /// Shows a place of the town with its card open, e.g. "bank" or "town_hall".
    void open_place(const std::string& name);

    /// What the map shows for a lot: whose it is, its numbers and what can be done there.
    sTownLotInfo lot_info(const sTownLot& lot) const;
    /// Stage 6b: the key of the Districts overlay: the player, each rival and nobody, in their colours.
    std::vector<sTownKeyEntry> district_key() const;

    // for tests
    cTownMap& town_map() { return *m_Map; }

private:
    bool m_first_walk;
    std::shared_ptr<sGirl> m_MeetingGirl;
    std::unique_ptr<cTownMap> m_Map;
    std::uint32_t m_LastFrame = 0;
    bool m_ClickOnWidget = false;

    void setup_callbacks() override;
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
    bool widget_at(int x, int y) const;
    void update_viewport();
    // fresh numbers on the map and the walk button, without closing the card
    void refresh();
};

/// Opens the town map over the office with the card of one of its places open, e.g. "bank" or "town_hall".
void open_town_place(const std::string& name);

