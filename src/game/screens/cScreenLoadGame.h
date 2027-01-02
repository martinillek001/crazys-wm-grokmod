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

#ifndef CRAZYS_WM_MOD_CSCREENLOADGAME_H
#define CRAZYS_WM_MOD_CSCREENLOADGAME_H

#include <string>
#include <vector>
#include "SavesList.h"
#include "cRmlScreen.h"
#include "utils/DirPath.h"

/// The saved games, to load or delete one.
class cScreenLoadGame : public cRmlScreen
{
public:
    explicit cScreenLoadGame(const std::string& save_folder);
    void init(bool back) override;

    /// How a save is named in the list: the file without ".gam", the autosave as "Autosave" with its building.
    static std::string save_title(const std::string& file, const std::string& name);
    /// The file of the selected save, empty if none.
    std::string selected_file() const;
    const std::vector<SavesList::sSaveEntry>& saves() const { return m_Saves; }

private:
    enum EColumn { NAME, WEEK, GOLD, BUILDINGS, GIRLS, SAVED, NUM_COLUMNS };
    struct sHead { Rml::String id, name, icon; bool sorted = false; };
    struct sRow { Rml::String name, week, gold, buildings, girls, saved; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about;
        std::vector<sHead> heads;
        std::vector<sRow> rows;
        int chosen = 0;
    };

    void setup() override;
    std::string backdrop() const override { return "menu_soft"; }
    void read_saves();
    void refresh();
    void sort();
    void choose(int row);
    void load_game();
    void ask_delete();
    void delete_save(const std::string& file_name);

    DirPath m_SavesPath;
    std::vector<SavesList::sSaveEntry> m_Saves;
    int m_Column = SAVED;
    bool m_Descending = true;
    sView m_View;
};

#endif //CRAZYS_WM_MOD_CSCREENLOADGAME_H
