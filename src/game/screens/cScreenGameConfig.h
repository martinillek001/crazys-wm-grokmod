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
#include <utility>
#include "cGameSettings.h"
#include "cSettingsPage.h"

/// The rules of the game, see cGameSettings. Before a new game all of them can be changed, during a game only the
/// house rules and the chances to meet unique girls.
class cScreenGameConfig : public cSettingsPage
{
public:
    explicit cScreenGameConfig(bool use_in_game_mode);
    /// The name of a group of rules (the first part of their keys) and what it is about; empty if it has none.
    static std::pair<std::string, std::string> heading_of(const std::string& group);

private:
    std::string title() const override { return "Game rules"; }
    std::vector<sGroup> groups() const override;
    std::vector<sSetting> read() override;
    void save() override;
    void changed(const sSetting& setting) override;
    std::string load_label() const override { return "Load ready-made rules"; }
    void load_ready_made() override;
    /// Reads the rules of m_Rules that are shown.
    std::vector<sSetting> shown() const;

    cGameSettings m_Rules;      // also those that are not shown
    bool m_InGameMode;
};
