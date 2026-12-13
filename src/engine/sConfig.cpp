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
#include "sConfig.h"
#include "utils/DirPath.h"
#include "CLog.h"
#include "utils/FileList.h"
#include "xml/getattr.h"
#include <algorithm>
#include <tinyxml2.h>
#include "Revision.h"
#include "xml/util.h"
#include "../game/images/ids.h"


struct sConfigData : public cSimpleKeyValue
{
    explicit sConfigData(const char *filename);
    void load(const DirPath& source);
    void validate();
};

cConfig::cConfig(const std::string& file_name) : data(std::make_unique<sConfigData>(file_name.c_str())) {
}
cConfig::~cConfig() = default;
cConfig::cConfig(cConfig&& other)  noexcept = default;
cConfig& cConfig::operator=(cConfig&& other) noexcept = default;

cConfig cConfig::load(const std::string& filename)
{
    return {filename};
}

void cConfig::set_value(const char* id, std::string value) {
    data->set_value(id, std::move(value));
}

template void cConfig::set_value(const char* id, int value);
template void cConfig::set_value(const char* id, bool value);
template <typename T>
void cConfig::set_value(const char* id, T value) {
    data->set_value(id, value);
}

void cConfig::save() {
    tinyxml2::XMLDocument doc;
    doc.LinkEndChild(doc.NewDeclaration());
    auto* pRoot = doc.NewElement("Config");
    doc.LinkEndChild(pRoot);
    data->save_xml(*pRoot);
    doc.SaveFile("config.xml");
}

/*
* changed this to take a filename so we can pass config files on the command line
* default is config.xml
*/
sConfigData::sConfigData(const char *a_filename) : cSimpleKeyValue("Entry", "Key", "Value")
{
    using namespace IntWithBoundsFactoryFunctions;

    add_setting("folders.characters", "Character Folder", (DirPath() << "Resources" << "Characters").str());
    add_setting("folders.saves", "Save Folder", std::string("Saves"));
    add_setting("folders.items", "Items Folder", (DirPath() << "Resources" << "Items").str());
    add_setting("folders.default_images", "Items Folder", (DirPath() << "Resources" << "DefaultImages").str());
    add_setting("folders.prefer_defaults", "Prefer Defaults", false);

    add_setting("interface.theme", "Interface Theme", "Light-16-9");
    add_setting("interface.fullscreen", "Fullscreen", false);
    add_setting("interface.width", "Width", positive(1024));
    add_setting("interface.height", "Height", positive(768));
    add_setting("interface.image-styles", "ImageStyles", unbounded((int)EImageStyle::UNKNOWN));

    load(DirPath() << a_filename);
    validate();
}

namespace {
    std::string theme_directory(const std::string& theme) {
        // The theme file says in which directory the screens are. If it does not say, the theme loader uses its
        // default, which is the default theme's directory.
        std::string directory = DEFAULT_THEME;
        try {
            auto doc = LoadXMLDocument((DirPath() << "Resources" << "Interface" << theme + ".xml").c_str());
            for(auto& el : IterateChildElements(*doc->RootElement(), "Entry")) {
                const char* key = el.Attribute("Key");
                const char* value = el.Attribute("Value");
                if(key && value && std::string(key) == "directory") {
                    directory = value;
                }
            }
        } catch(std::runtime_error&) {
            // no theme file
        }
        return directory;
    }
}

bool is_theme_available(const std::string& theme) {
    if(theme.empty() || theme.find('/') != std::string::npos || theme.find('\\') != std::string::npos) {
        return false;
    }
    if(!(DirPath() << "Resources" << "Interface" << theme + ".xml").exists()) {
        return false;
    }
    std::string directory = theme_directory(theme);
    if(directory.empty() || directory.find("..") != std::string::npos) {
        return false;
    }
    return (DirPath() << "Resources" << "Interface" << directory << "preparing_game_screen.xml").exists();
}

std::string fallback_theme() {
    if(is_theme_available(DEFAULT_THEME)) {
        return DEFAULT_THEME;
    }
    // the default theme is missing too: use any other theme that works
    FileList themes(DirPath() << "Resources" << "Interface", "*.xml");
    for(int i = 0; i < themes.size(); ++i) {
        std::string name = themes[i].leaf();
        name = name.substr(0, name.size() - 4);
        if(is_theme_available(name)) {
            return name;
        }
    }
    return DEFAULT_THEME;
}

void sConfigData::validate() {
    // Values that are syntactically fine, but that the game cannot work with, are replaced by defaults.
    if(!is_theme_available(get_str("interface.theme"))) {
        g_LogFile.error("engine", "The interface theme '", get_str("interface.theme"),
                        "' is not available, using '", fallback_theme(), "' instead.");
        set_value("interface.theme", fallback_theme());
    }

    auto clamp = [&](const char* key, int lo, int hi) {
        int value = get_integer(key);
        int fixed = std::min(std::max(value, lo), hi);
        if(fixed != value) {
            g_LogFile.error("engine", "Config value ", key, " = ", value, " is outside of [", lo, ", ", hi,
                            "], using ", fixed, " instead.");
            set_value(key, fixed);
        }
    };
    clamp("interface.width", MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH);
    clamp("interface.height", MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT);
}

void sConfigData::load(const DirPath& source) {
    std::string filenamedef = source.c_str();
    pXMLDocument doc;
    g_LogFile.info( "engine", "Attempting to load config file: ",filenamedef );
    try {
        doc = LoadXMLDocument(filenamedef);
        auto root = doc->RootElement();
        if(root)
            load_xml(*root);
    } catch( std::runtime_error& error ){
        g_LogFile.error("engine", "Could not load any config.xml files, using defaults.");
        return;
    }
}

const std::string& cConfig::characters() const { return data->get_str("folders.characters"); }
const std::string& cConfig::saves() const { return data->get_str("folders.saves"); }
const std::string& cConfig::items() const { return data->get_str("folders.items"); }
const std::string& cConfig::defaultimageloc() const { return data->get_str("folders.default_images");  }
bool cConfig::preferdefault() const { return data->get_bool("folders.prefer_defaults"); }

const std::string& cConfig::theme() const { return data->get_str("interface.theme"); }
int cConfig::width() const { return data->get_integer("interface.width"); }
int cConfig::height() const { return data->get_integer("interface.height"); }
bool cConfig::fullscreen() const { return data->get_bool("interface.fullscreen"); }
int cConfig::image_style() const { return data->get_integer("interface.image-styles"); }
