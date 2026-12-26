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
#pragma region //    Includes and Externs            //
#include "CLog.h"
#include "InterfaceProcesses.h"
#include "Revision.h"
#include "utils/FileList.h"
#include "utils/DirPath.h"
#include "buildings/cBuildingManager.h"
#include "cObjectiveManager.hpp"
#include "IGame.h"
#include "cGangs.h"
#include "cInventory.h"
#include "cNameList.h"
#include "sConfig.h"
#include "SavesList.h"
#include "SaveFormat.h"
#include "interface/constants.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

extern cRng g_Dice;
extern cConfig cfg;
extern cNameList g_GirlNameList;
extern cNameList g_BoysNameList;
extern cNameList g_SurnameList;

#pragma endregion

// globals used for the interface
std::string g_ReturnText;
int g_ReturnInt = -1;
bool g_AllTogle = false;    // used on screens when wishing to apply something to all items

void LoadNames()
{// `J` load names lists
    DirPath location_N = DirPath() << "Resources" << "Data" << "RandomGirlNames.txt";
    g_GirlNameList.load(location_N);
    DirPath location_SN = DirPath() << "Resources" << "Data" << "RandomLastNames.txt";
    g_SurnameList.load(location_SN);
    // `J` Added g_BoysNameList for .06.03.00
    DirPath location_B = DirPath() << "Resources" << "Data" << "RandomBoysNames.txt";
    g_BoysNameList.load(location_B);
}

namespace {
    /// Saves the game as `file` in the folder of the saves and notes it in the list of saves.
    bool save_as(const std::string& file)
    {
        const auto save_dir = DirPath::expand_path(cfg.saves());
        if (!SaveGameXML(DirPath(save_dir.c_str()) << file)) {
            g_Game->push_message("The game was NOT saved: the file \"" + file + "\" could not be written to the folder " +
                                 save_dir + ". Check that the disk is not full and that you may write there.",
                                 COLOR_WARNING);
            return false;
        }
        // what the main menu and the load screen show: the week, the gold, the buildings
        SavesList list;
        const DirPath list_file = DirPath(save_dir.c_str()) << ".saves.xml";
        if (std::ifstream(list_file.c_str()).good()) {
            try {
                list.LoadXML(list_file.c_str());
            } catch (const std::exception&) {
                // a broken list: it starts again with this save
            }
        }
        list.NotifySaveGame(file, *g_Game);
        list.SaveXML(list_file.c_str());
        return true;
    }
}

bool AutoSaveGame()
{
    return save_as("autosave.gam");
}

bool SaveGame()
{
    std::string name = g_Game->save_name();
    if (name.empty()) name = g_Game->buildings().get_building(0).name();    // a game of an older version
    return save_as(save_file_name(name) + ".gam");
}

bool SaveGameAs(const std::string& name)
{
    const std::string before = g_Game->save_name();
    g_Game->save_name(save_file_name(name));
    if (SaveGame()) return true;
    g_Game->save_name(before);
    return false;
}

bool save_exists(const std::string& name)
{
    const auto save_dir = DirPath::expand_path(cfg.saves());
    return std::ifstream((DirPath(save_dir.c_str()) << save_file_name(name) + ".gam").str()).good();
}

std::string save_file_name(const std::string& name)
{
    std::string file;
    for (const char c : name) {
        const auto code = static_cast<unsigned char>(c);
        file += code < 32 || code == 127 || std::strchr("<>:\"/\\|?*", c) ? '-' : c;
    }
    // no hidden file, and Windows drops the dots and blanks at the end
    file.erase(0, file.find_first_not_of(". "));
    file.erase(file.find_last_not_of(". ") + 1);
    if (file.empty()) return "My game";

    std::string upper = file.substr(0, file.find('.'));
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return (char)std::toupper(c); });
    const bool device = upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" ||
                        (upper.size() == 4 && (upper.compare(0, 3, "COM") == 0 || upper.compare(0, 3, "LPT") == 0) &&
                         std::isdigit((unsigned char)upper[3]));
    // the names Windows keeps for its devices, and the autosave
    if (device || upper == "AUTOSAVE") file = "My " + file;
    return file;
}

std::string new_save_name(const std::string& saves_dir, const std::string& name)
{
    const std::string base = save_file_name(name);
    std::string free_name = base;
    for (int number = 2; std::ifstream((DirPath(saves_dir.c_str()) << free_name + ".gam").str()).good(); ++number) {
        free_name = base + " " + std::to_string(number);
    }
    return free_name;
}

bool SaveGameXML(const std::string& filename)
{
    g_LogFile.info("save", "Saving game to '", filename, '\'');
    tinyxml2::XMLDocument doc;
    doc.LinkEndChild(doc.NewDeclaration());
    auto* pRoot = doc.NewElement("Root");
    doc.LinkEndChild(pRoot);

    // the version of the game and the format of the save
    save_format::stamp(*pRoot);

    //if a user mods the exe, he can tell us that here
    //by changing it to anything besides official
    pRoot->SetAttribute("ExeVersion", "official");

    g_Game->SaveGame(*pRoot);

    const std::string partial = filename + ".part";
    std::FILE* file = std::fopen(partial.c_str(), "wb");
    bool written = false;
    if (file) {
        written = doc.SaveFile(file) == tinyxml2::XML_SUCCESS && std::fflush(file) == 0 && std::ferror(file) == 0;
        written = std::fclose(file) == 0 && written;
    }
    if (written) {
        std::error_code error;
        std::filesystem::rename(partial, filename, error);
        written = !error;
    }
    if (!written) {
        std::remove(partial.c_str());
        g_LogFile.error("save", "Could not write the save '", filename, '\'');
    }
    return written;
}
