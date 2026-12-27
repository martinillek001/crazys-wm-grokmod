/*
 * Copyright 2021-2023, The Pink Petal Development Team.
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

#ifndef WM_SAVESLIST_H
#define WM_SAVESLIST_H

#include <string>
#include <functional>
#include <vector>
#include "utils/lookup.h"

class IGame;
class DirPath;

struct sSaveData {
    int WeeksPlayed = 0;
    int Money = 0;
    int LastSaveTime = 0;
    /// What the load screens show of a save; -1 or empty if it was saved by an older version.
    int Buildings = -1;
    int Girls = -1;
    std::string Name;       ///< the name of the first building
};

/// When a game was saved, for the load screens: "just now", "5 minutes ago", "today at 14:02", "yesterday at 9:15",
/// or the date, e.g. "3 Dec 2026". `saved` and `now` are seconds since the epoch.
std::string describe_save_time(long long saved, long long now);


class SavesList {
public:
    void NotifySaveGame(const std::string& file_name, IGame& game);
    void BuildSaveGameList(const std::string& directory);

    void SaveXML(const std::string& target_file);
    void LoadXML(const std::string& source_file);

    /// Loads the save `source_file` into `target`. What the converter changed in an older save is shown to the player.
    static bool LoadGame(const std::string& source_file, const std::function<void(std::string)>& callback, IGame& target);

    struct sSaveEntry {
        std::string File;
        sSaveData Data;
    };
    /// The saves that still exist, the newest first. The autosave is one of them.
    std::vector<sSaveEntry> get_saves(const DirPath& saves_dir) const;

    /// Deletes the save game `file_name` (a file name, not a path) in the folder `saves_dir`, and removes it from the
    /// list of saves. Returns false if the file could not be deleted, or if the name is not a plain file name.
    bool DeleteSave(const DirPath& saves_dir, const std::string& file_name);
private:
    /// Loads a save; `tell_player`: whether the player is told what the converter changed. The list of saves only looks
    /// into the file, so it stays silent.
    static bool read_save(const std::string& source_file, const std::function<void(std::string)>& callback, IGame& target,
                          bool tell_player);

    id_lookup_t<sSaveData> m_SaveData;
};

#endif //WM_SAVESLIST_H
