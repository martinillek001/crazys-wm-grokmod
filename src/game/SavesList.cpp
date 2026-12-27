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

#include "SavesList.h"
#include "IGame.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/IBuilding.h"
#include <ctime>
#include <fstream>
#include <chrono>
#include <algorithm>
#include <tinyxml2.h>
#include "xml/util.h"
#include "xml/getattr.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include <boost/numeric/conversion/cast.hpp>
#include "SaveFormat.h"
#include "interface/constants.h"
#include <cstdio>
#include <sys/stat.h>

void SavesList::NotifySaveGame(const std::string& file_name, IGame& game) {
    auto& target = m_SaveData[file_name];
    target.Money = game.gold().ival();
    target.WeeksPlayed = game.get_weeks_played();
    target.Buildings = game.buildings().num_buildings();
    target.Girls = game.buildings().total_girls();
    target.Name = target.Buildings > 0 ? game.buildings().get_building(0).name() : std::string();

    auto now_time = std::chrono::system_clock::now().time_since_epoch();
    long sec_since_epoch = std::chrono::duration_cast<std::chrono::seconds>(now_time).count();
    target.LastSaveTime = boost::numeric_cast<int>(sec_since_epoch);
}

void SavesList::SaveXML(const std::string& target_file) {
    tinyxml2::XMLDocument doc;
    doc.LinkEndChild(doc.NewDeclaration());
    auto* root = doc.NewElement("SavesList");
    doc.LinkEndChild(root);

    for(auto& entry : m_SaveData) {
        auto& entry_tag = PushNewElement(*root, "SaveGame");
        entry_tag.SetAttribute("File", entry.first.c_str());
        entry_tag.SetAttribute("Money", entry.second.Money);
        entry_tag.SetAttribute("WeeksPlayed", entry.second.WeeksPlayed);
        entry_tag.SetAttribute("LastSaveTime", entry.second.LastSaveTime);
        if(entry.second.Buildings >= 0) entry_tag.SetAttribute("Buildings", entry.second.Buildings);
        if(entry.second.Girls >= 0) entry_tag.SetAttribute("Girls", entry.second.Girls);
        if(!entry.second.Name.empty()) entry_tag.SetAttribute("Name", entry.second.Name.c_str());
    }

    doc.SaveFile(target_file.c_str());
}

void SavesList::LoadXML(const std::string& source_file) {
    auto doc = LoadXMLDocument(source_file);
    auto root = doc->RootElement();
    if(!root) {
        throw std::runtime_error("Could not find root element in saves list");
    }
    for(auto& entry : IterateChildElements(*root)) {
        std::string file = GetStringAttribute(entry, "File");
        sSaveData data;
        data.Money = GetIntAttribute(entry, "Money");
        data.WeeksPlayed = GetIntAttribute(entry, "WeeksPlayed");
        data.LastSaveTime = GetIntAttribute(entry, "LastSaveTime");
        // written since the load screens show more
        data.Buildings = entry.IntAttribute("Buildings", -1);
        data.Girls = entry.IntAttribute("Girls", -1);
        if(const char* name = entry.Attribute("Name")) data.Name = name;
        m_SaveData[file] = data;
    }
}

void SavesList::BuildSaveGameList(const std::string& saves_path) {
    const char* pattern = "*.gam";
    FileList fl = FileList(saves_path.c_str(), pattern);

    DirPath list_file;
    list_file << saves_path << ".saves.xml";
    if(std::ifstream(list_file.c_str()).good()) {
        try {
            LoadXML(list_file.c_str());
        } catch (std::runtime_error& rte) {
            // can ignore, we are going to build it anyway
        }
    }

    bool built = false;
    for (int i = 0; i < fl.size(); i++)
    {
        // ignore the save games for which we have data
        if(m_SaveData.count(fl[i].leaf()) > 0) continue;

        auto temp_game = IGame::CreateGame();
        try {
            read_save(fl[i].full(), [](const std::string&) {}, *temp_game, false);
            NotifySaveGame(fl[i].leaf(), *temp_game);
            // it was saved when its file was written, not now that it is found
            struct stat info{};
            if (stat(fl[i].full().c_str(), &info) == 0) {
                m_SaveData[fl[i].leaf()].LastSaveTime = static_cast<int>(info.st_mtime);
            }
            built = true;
        } catch (const std::runtime_error& rte) {
            // print error, but otherwise ignore
        }
    }

    if(built) {
        SaveXML(list_file.c_str());
    }
}

bool SavesList::LoadGame(const std::string& source_file, const std::function<void(std::string)>& callback, IGame& target) {
    return read_save(source_file, callback, target, true);
}

bool SavesList::read_save(const std::string& source_file, const std::function<void(std::string)>& callback, IGame& target,
                          bool tell_player) {
    tinyxml2::XMLDocument doc;
    if (doc.LoadFile(source_file.c_str()) != tinyxml2::XML_SUCCESS) {
        callback(doc.ErrorStr());
        return false;
    }
    auto pRoot = doc.FirstChildElement("Root");
    if (pRoot == nullptr) {
        return false;
    }

    // bring an older save up to the current format; a save of a newer version or of another game is refused
    save_format::sReport conversion;
    try {
        conversion = save_format::upgrade(*pRoot);
    } catch (const std::runtime_error& error) {
        callback(error.what());
        return false;
    }
    if (conversion.converted()) {
        callback("Converted a save of an older version");
    }
    std::string version("<blank>");
    if (pRoot->Attribute("ExeVersion")) { version = pRoot->Attribute("ExeVersion"); }
    if (version != "official") {
        callback("Warning, the exe was not detected as official, it was detected as " + version + ".  Attempting to load anyways.");
    }

    std::unique_ptr<IGame> cache = std::move(g_Game);
    g_Game.reset(&target);
    try {
        target.LoadGame(*pRoot, callback);
        // what the converter changed, so that the player sees it in the first turn
        if (tell_player) {
            for (const auto& note : conversion.Notes) target.push_message(note, COLOR_WARNING);
        }
    } catch(...) {
        g_Game.release();
        g_Game = std::move(cache);
        throw;
    }
    g_Game.release();
    g_Game = std::move(cache);
    return true;
}

std::vector<SavesList::sSaveEntry> SavesList::get_saves(const DirPath& saves_dir) const {
    std::vector<sSaveEntry> target;
    for(auto& entry : m_SaveData) {
        DirPath file = saves_dir;
        file << entry.first;
        std::ifstream in(file.str());
        if (!in.good()) continue; // don't show deleted saves
        target.emplace_back(sSaveEntry{entry.first, entry.second});
    }
    std::sort(begin(target), end(target), [](const sSaveEntry& a, const sSaveEntry& b) -> bool {
        return a.Data.LastSaveTime > b.Data.LastSaveTime; });
    return target;
}

bool SavesList::DeleteSave(const DirPath& saves_dir, const std::string& file_name) {
    // only plain file names inside the saves folder may be deleted
    if(file_name.empty() || file_name == "." || file_name == ".." ||
       file_name.find('/') != std::string::npos || file_name.find('\\') != std::string::npos) {
        return false;
    }

    DirPath file = saves_dir;
    file << file_name;
    if(std::remove(file.c_str()) != 0) {
        return false;
    }
    m_SaveData.erase(file_name);
    return true;
}

std::string describe_save_time(long long saved, long long now) {
    if(saved <= 0) return "";
    const long long ago = now - saved;
    if(ago >= 0 && ago < 60) return "just now";
    if(ago >= 0 && ago < 3600) {
        long long minutes = ago / 60;
        return std::to_string(minutes) + (minutes == 1 ? " minute ago" : " minutes ago");
    }
    std::time_t saved_t = static_cast<std::time_t>(saved);
    std::time_t now_t = static_cast<std::time_t>(now);
    std::tm saved_tm = *std::localtime(&saved_t);
    std::tm now_tm = *std::localtime(&now_t);
    char clock[16];
    std::snprintf(clock, sizeof(clock), "%d:%02d", saved_tm.tm_hour, saved_tm.tm_min);
    if(saved_tm.tm_year == now_tm.tm_year && saved_tm.tm_yday == now_tm.tm_yday) return std::string("today at ") + clock;
    std::time_t yesterday_t = now_t - 24 * 3600;
    std::tm yesterday_tm = *std::localtime(&yesterday_t);
    if(saved_tm.tm_year == yesterday_tm.tm_year && saved_tm.tm_yday == yesterday_tm.tm_yday) {
        return std::string("yesterday at ") + clock;
    }
    static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    return std::to_string(saved_tm.tm_mday) + " " + months[saved_tm.tm_mon] + " " + std::to_string(saved_tm.tm_year + 1900);
}
