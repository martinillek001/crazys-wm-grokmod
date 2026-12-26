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
#ifndef __INTERFACEPROCESSES_H
#define __INTERFACEPROCESSES_H

#include <string>

class cConfig;

/// Saves the game as the autosave. If that fails, the player is told, and the old autosave stays.
bool AutoSaveGame();
/// Saves the game under its own name (IGame::save_name, or the name of the first building). The same as above.
bool SaveGame();
/// Saves the game under the name the player gives, and from then on SaveGame() saves it there too. The save it had
/// before stays as it was. False if it could not be written; the game then keeps its old name.
bool SaveGameAs(const std::string& name);
/// Whether there is a save with this name already.
bool save_exists(const std::string& name);
/// Writes the save next to `filename` first and puts it in its place only when all of it is on the disk, so that a
/// failed save never destroys the one before. False if it could not be written.
bool SaveGameXML(const std::string& filename);

/// The name of a save file (without ".gam") for a game whose first building is called `name`: without the characters
/// that a file name cannot have on Windows or Linux.
std::string save_file_name(const std::string& name);
/// The same for a new game: with a number after it if the folder has a save of that name, so that a new game does not
/// overwrite another one.
std::string new_save_name(const std::string& saves_dir, const std::string& name);
void LoadNames();

void LoadInterface(const cConfig& cfg);

#endif
