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

#include <optional>
#include <string>
#include "SavesList.h"
#include "cRmlScreen.h"

class cScreenMainMenu : public cRmlScreen
{
public:
    explicit cScreenMainMenu(const std::string& saves_path);
    void init(bool back) override;

    /// The file that Continue loads: the newest save, whether the game or the player saved it; empty without any.
    std::string continue_file() const { return m_Latest ? m_Latest->File : std::string(); }
    /// What the card with Continue says: a title and up to two lines.
    struct sContinueCard {
        std::string title;
        std::string facts;
        std::string saved;
    };
    sContinueCard continue_card() const;

private:
    void setup() override;
    std::string backdrop() const override { return "main_menu"; }
    void continue_game();
    void load_game();

    std::string m_SaveGamesPath;
    std::optional<SavesList::sSaveEntry> m_Latest;
    long long m_Now = 0;
    /// What the document shows.
    struct sView {
        Rml::String version, name, facts, saved, saves;
        bool can_continue = false;
    } m_View;
};
