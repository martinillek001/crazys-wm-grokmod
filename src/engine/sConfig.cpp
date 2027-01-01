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
#include <cctype>
#include <tinyxml2.h>
#include "Revision.h"
#include "xml/util.h"
#include "../game/images/ids.h"


struct sConfigData : public cSimpleKeyValue
{
    explicit sConfigData(const char *filename);
    void load(const std::string& source);
    void validate();
    void validate_folder(const char* key, const std::string& default_value);
    std::string FileName;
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
    if(doc.SaveFile(data->FileName.c_str()) != tinyxml2::XML_SUCCESS) {
        g_LogFile.error("engine", "Could not save config file ", data->FileName);
    }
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

    add_setting("interface.theme", "Interface Theme", DEFAULT_THEME);
    add_setting("interface.fullscreen", "Fullscreen", false);
    add_setting("interface.width", "Width", positive(1024));
    add_setting("interface.height", "Height", positive(768));
    add_setting("interface.image-styles", "ImageStyles", unbounded((int)EImageStyle::UNKNOWN));

    add_setting("interface.town-names", "Building names on the town map", true);
    add_setting("interface.living-town", "Day, night and weather on the town map", true);

    FileName = config_file_path(a_filename);
    load(FileName);
    validate();
}

namespace {
    /// The value of an entry of a theme file, or `fallback` if the file or the entry is missing.
    std::string theme_entry(const std::string& theme, const std::string& entry, std::string fallback) {
        try {
            auto doc = LoadXMLDocument((DirPath() << "Resources" << "Interface" << theme + ".xml").c_str());
            for(auto& el : IterateChildElements(*doc->RootElement(), "Entry")) {
                const char* key = el.Attribute("Key");
                const char* value = el.Attribute("Value");
                if(key && value && entry == key) {
                    fallback = value;
                }
            }
        } catch(std::runtime_error&) {
            // no theme file
        }
        return fallback;
    }

    bool has_screens(const std::string& directory) {
        if(directory.empty() || directory.find("..") != std::string::npos) {
            return false;
        }
        return (DirPath() << "Resources" << "Interface" << directory << "preparing_game_screen.xml").exists();
    }
}

bool is_theme_available(const std::string& theme) {
    if(theme.empty() || theme.find('/') != std::string::npos || theme.find('\\') != std::string::npos) {
        return false;
    }
    if(!(DirPath() << "Resources" << "Interface" << theme + ".xml").exists()) {
        return false;
    }
    // The theme file says in which directory the screens are. If it does not say, the theme loader uses its
    // default. A theme may take the screens it does not have yet from a fallback directory.
    std::string directory = theme_entry(theme, "directory", "Screens-16-9");
    if(directory.empty() || directory.find("..") != std::string::npos) {
        return false;
    }
    return has_screens(directory) || has_screens(theme_entry(theme, "fallback-directory", ""));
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

std::string config_file_path(const std::string& name) {
    bool absolute = !name.empty() && (name[0] == '/' || name[0] == '\\' ||
            (name.size() > 2 && std::isalpha(static_cast<unsigned char>(name[0])) && name[1] == ':' &&
             (name[2] == '\\' || name[2] == '/')));
    if(absolute)
        return name;
    return (DirPath() << name).str();
}

int parse_window_dimension(const std::string& text, int current, int min_value, int max_value) {
    std::size_t pos = 0;
    long value = 0;
    try {
        value = std::stol(text, &pos);
    } catch (std::exception&) {
        return current;
    }
    // allow surrounding white space, but nothing else
    while(pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
    if(pos != text.size())
        return current;
    return static_cast<int>(std::min<long>(std::max<long>(value, min_value), max_value));
}

void sConfigData::validate_folder(const char* key, const std::string& default_value) {
    // the setting may contain several folders, separated like PATH. One that exists is enough.
    const std::string& value = get_str(key);
    for(const auto& path : DirPath::split_search_path(value)) {
        if(DirPath(DirPath::expand_path(path).c_str()).is_directory())
            return;
    }
    if(value == default_value)
        return;
    g_LogFile.error("engine", "Config value ", key, " = '", value, "' does not name an existing folder, using '",
                    default_value, "' instead.");
    set_value(key, default_value);
}

const std::string& cConfig::file_name() const { return data->FileName; }

void sConfigData::validate() {
    validate_folder("folders.characters", (DirPath() << "Resources" << "Characters").str());
    validate_folder("folders.items", (DirPath() << "Resources" << "Items").str());
    validate_folder("folders.default_images", (DirPath() << "Resources" << "DefaultImages").str());

    // Values that are syntactically fine, but that the game cannot work with, are replaced by defaults.
    if(!is_theme_available(get_str("interface.theme"))) {
        // e.g. one of the old Light and Dark themes, which were removed: there is only one interface now
        g_LogFile.warning("engine", "The interface theme '", get_str("interface.theme"),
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

void sConfigData::load(const std::string& source) {
    const std::string& filenamedef = source;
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
bool cConfig::town_names() const { return data->get_bool("interface.town-names"); }
bool cConfig::living_town() const { return data->get_bool("interface.living-town"); }
