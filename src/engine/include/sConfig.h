/*
* Copyright 2009, 2010, The Pink Petal Development Team.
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
#include <memory>
#include "utils/cKeyValueStore.h"

struct sConfigData;

class cConfig
{
    std::unique_ptr<sConfigData> data;
    cConfig(const std::string&);

public:
    ~cConfig();
    cConfig(cConfig&& other) noexcept;
    cConfig& operator=(cConfig&& other) noexcept;

    const std::string&  characters() const;
    /// Where pictures of the famous fighters and racers are, if the game itself has none (see transfers::star_pictures).
    const std::string&  arena() const;
    const std::string&  saves() const;
    const std::string&  items() const;
    const std::string&  defaultimageloc() const;
    bool                preferdefault() const;

    const std::string&  theme() const;
    int                 width() const;
    int                 height() const;
    bool                fullscreen() const;
    int                 image_style() const;
    /// Whether the town map writes the names of the buildings next to their icons.
    bool                town_names() const;
    bool                living_town() const;
    /// The light of the living town: 0 day and night take turns, 1 always day, 2 always night.
    int                 town_light() const;

    template <typename T>
    void set_value(const char* id, T value);
    void set_value(const char* id, std::string value);

    /// Saves the config to the file it was loaded from.
    void save();
    /// The file the config was loaded from (and is saved to).
    const std::string& file_name() const;
    static cConfig load(std::string const& filename = "config.xml");
};

/// Smallest window sizes with which the interface can be drawn. Smaller windows crash while the interface is
/// loaded (scaled images get a size of zero, or memory is read out of bounds).
constexpr int MIN_WINDOW_WIDTH  = 320;
constexpr int MIN_WINDOW_HEIGHT = 240;
/// Largest window sizes that are accepted. Larger windows need so much memory for the scaled images that the
/// game is killed, or creating the image fails.
constexpr int MAX_WINDOW_WIDTH  = 8192;
constexpr int MAX_WINDOW_HEIGHT = 8192;
constexpr const char* DEFAULT_THEME = "Default";

/// Checks whether 'theme' names an interface theme that can be loaded: there is a
/// theme file Resources/Interface/<theme>.xml.
bool is_theme_available(const std::string& theme);

/// The theme that is used when the configured one is not available.
std::string fallback_theme();

/// Path of a config file given on the command line or by default: relative paths are relative to the working
/// directory, absolute ones (/x, \x, C:\x, C:/x) are used as they are.
std::string config_file_path(const std::string& name);

/// Parses a window size typed by the player. Returns 'current' if the text is not a number, otherwise the value
/// clamped to the allowed range [min_value, max_value].
int parse_window_dimension(const std::string& text, int current, int min_value, int max_value);

