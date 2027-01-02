/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#include "cScreenSettings.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
#include <cstdlib>
#include <SDL3/SDL.h>
#include "sConfig.h"
#include "images/ids.h"

extern cConfig cfg;

namespace {
    // the usual sizes of screens and windows: 16:9, 16:10, 4:3 and 5:4
    const sWindowSize COMMON_SIZES[] = {
            {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1366, 768}, {1440, 900}, {1600, 900},
            {1680, 1050}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {2560, 1440}, {2560, 1600}, {3440, 1440},
            {3840, 2160}};

    /// The styles of pictures and their settings.
    struct sStyle { const char* key; EImageStyle style; const char* name; };
    const sStyle STYLES[] = {{"drawings", EImageStyle::DRAWING, "Drawings"}, {"renderings", EImageStyle::RENDERING, "3D renderings"}, {"photos", EImageStyle::PHOTO, "Photos"}};

    /// The folders, by the last part of their keys in the config.
    struct sFolder { const char* key; const char* name; const char* text; };
    const sFolder FOLDERS[] = {{"characters", "Characters", "The girls and their pictures. Several folders are separated like in PATH."},
                               {"arena", "Fighters and racers", "Pictures of the famous women of the arena, if the game has none: a folder for each, by her name."},
                               {"saves", "Saves", "Your saved games."},
                               {"default_images", "Default images", "Pictures for girls who have none of their own."},
                               {"items", "Items", "What can be bought and found."}};

    std::string size_text(int width, int height) { return std::to_string(width) + "x" + std::to_string(height); }
}

std::string cScreenSettings::shape_of(sWindowSize size) {
    if (size.width <= 0 || size.height <= 0) return "";
    const double ratio = double(size.width) / size.height;
    struct sShape { double ratio; const char* name; };
    for (auto& shape : {sShape{16.0 / 9, "16:9"}, sShape{16.0 / 10, "16:10"}, sShape{4.0 / 3, "4:3"},
                        sShape{5.0 / 4, "5:4"}, sShape{21.0 / 9, "21:9"}}) {
        // 1366x768 is 16:9 and 2560x1080 / 3440x1440 are sold as 21:9
        if (std::abs(ratio - shape.ratio) < 0.04 * shape.ratio) return shape.name;
    }
    return "";
}

std::vector<sWindowSize> cScreenSettings::offered_sizes(sWindowSize screen, sWindowSize current) {
    std::vector<sWindowSize> sizes;
    const bool known = screen.width > 0 && screen.height > 0;
    for (auto& size : COMMON_SIZES) {
        if (!known || (size.width <= screen.width && size.height <= screen.height)) sizes.push_back(size);
    }
    for (auto& extra : {screen, current}) {
        if (extra.width > 0 && extra.height > 0 && std::find(sizes.begin(), sizes.end(), extra) == sizes.end()) {
            sizes.push_back(extra);
        }
    }
    std::sort(sizes.begin(), sizes.end(), [](const sWindowSize& a, const sWindowSize& b) {
        return a.width != b.width ? a.width < b.width : a.height < b.height;
    });
    return sizes;
}

cScreenSettings::cScreenSettings(sWindowSize screen) : cSettingsPage("Settings"), m_Screen(screen) {}

std::vector<cSettingsPage::sGroup> cScreenSettings::groups() const
{
    return {{"screen", "Screen", "The window size and fullscreen take effect the next time you start the game"},
            {"pictures", "Pictures", "Pictures in other styles are shown only when a girl has none in yours"},
            {"folders", "Folders", "Change these only if you moved the folders of the game"}};
}

std::vector<cSettingsPage::sSetting> cScreenSettings::read()
{
    if(m_Screen.width <= 0 && SDL_WasInit(SDL_INIT_VIDEO)) {
        if(const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) m_Screen = {mode->w, mode->h};
    }
    const auto flag = [](bool on) { return std::string(on ? "1" : "0"); };
    std::vector<sSetting> all;
    all.push_back({"fullscreen", "screen", "Fullscreen", "The game fills your screen and uses its size.", EKind::SWITCH, flag(cfg.fullscreen())});
    sSetting size{"size", "screen", "Window size", "Used when fullscreen is off. Sizes narrower than about 3:2 use a layout of their own.", EKind::CHOICE, size_text(cfg.width(), cfg.height())};
    for(const auto& offered : offered_sizes(m_Screen, {cfg.width(), cfg.height()})) {
        size.options.push_back({size_text(offered.width, offered.height), std::to_string(offered.width) + " \xC3\x97 " + std::to_string(offered.height),
                                offered == m_Screen ? "your screen" : shape_of(offered)});
    }
    all.push_back(std::move(size));
    for(const auto& [key, name, value, least, most] : {std::tuple{"width", "Width", cfg.width(), MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH},
                                                       {"height", "Height", cfg.height(), MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT}}) {
        sSetting number{key, "screen", name, "For a window size that is not in the list.", EKind::NUMBER, std::to_string(value)};
        number.unit = "pixels";
        number.min = least;
        number.max = most;
        number.step = 10;
        all.push_back(std::move(number));
    }
    all.push_back({"living-town", "screen", "Living town", "Day and night, weather, smoke and feasts on the town map. Turn it off if the map is slow. The town screen has it too.", EKind::SWITCH, flag(cfg.living_town())});
    for(const auto& style : STYLES) {
        all.push_back({style.key, "pictures", style.name, "", EKind::SWITCH, flag(cfg.image_style() & int(style.style))});
    }
    const std::string paths[] = {cfg.characters(), cfg.arena(), cfg.saves(), cfg.defaultimageloc(), cfg.items()};
    for(int i = 0; i < int(std::size(FOLDERS)); ++i) all.push_back({FOLDERS[i].key, "folders", FOLDERS[i].name, FOLDERS[i].text, EKind::TEXT, paths[i]});
    for(auto& one : all) one.off = cfg.fullscreen() && (one.key == "size" || one.key == "width" || one.key == "height");
    return all;
}

void cScreenSettings::changed(const sSetting& changed)
{
    const std::string key = changed.key, value = changed.value;
    if(key == "fullscreen") {
        // the game takes the size of the screen then
        for(const char* other : {"size", "width", "height"}) mine(other).off = value == "1";
    } else if(key == "size") {
        const auto x = value.find('x');
        mine("width").value = value.substr(0, x);
        mine("height").value = value.substr(x + 1);
    } else if(key == "width" || key == "height") {
        mine("size").value = setting("width").value + "x" + setting("height").value;
    }
}

void cScreenSettings::save()
{
    const auto on = [this](const char* key) { return setting(key).value == "1"; };
    for(const auto& folder : FOLDERS) cfg.set_value((std::string("folders.") + folder.key).c_str(), setting(folder.key).value);
    cfg.set_value("interface.fullscreen", on("fullscreen"));
    cfg.set_value("interface.living-town", on("living-town"));
    cfg.set_value("interface.width", std::atoi(setting("width").value.c_str()));
    cfg.set_value("interface.height", std::atoi(setting("height").value.c_str()));
    EImageStyle styles = EImageStyle(0);
    for(const auto& style : STYLES) if(on(style.key)) styles = combine(styles, style.style);
    cfg.set_value("interface.image-styles", int(styles));
    cfg.save();
}
