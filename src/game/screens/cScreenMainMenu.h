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

#include "interface/cInterfaceWindowXML.h"
#include "SavesList.h"
#include <optional>

class cScreenMainMenu : public cInterfaceWindowXML
{
public:
    void set_ids() override;

    cScreenMainMenu(std::string saves_path);
    void init(bool back) override;
    void process() override {};
    void Draw(const CGraphics& gfx) override;

    /// The file that Continue loads: the newest save, whether the game or the player saved it; empty without any.
    std::string continue_file() const { return m_Latest ? m_Latest->File : std::string(); }
    /// What the card under Continue says: a title and up to two lines.
    struct sContinueCard {
        std::string title;
        std::string facts;
        std::string saved;
    };
    sContinueCard continue_card() const;
    int continue_button() const { return continue_id; }
    int load_button() const { return load_id; }

private:
    int continue_id;
    int load_id;
    int version_id;
    int continue_info_id = -1;

    std::string m_SaveGamesPath;
    std::optional<SavesList::sSaveEntry> m_Latest;
    long long m_Now = 0;
};
