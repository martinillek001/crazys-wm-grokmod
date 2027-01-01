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

#ifndef WM_CRMLUI_H
#define WM_CRMLUI_H

#include <memory>
#include <string>
#include "interface/KeyPress.h"

class CGraphics;
class cTheme;
struct SDL_Surface;
namespace Rml { class Context; }

/*!
 * \brief Connects RmlUi, which lays out and draws windows described by RML and RCSS files, to the game.
 *
 * It sets up RmlUi with the game's renderer, log, clipboard and fonts, and keeps what all its windows share. There can
 * only be one at a time. The files are in Resources/Interface/Rml, and their sizes are in dp: one dp is one pixel of a
 * 1080 pixel high screen (see cTheme::ui_scale). Everything made with it has to be gone before the graphics are.
 */
class cRmlUi {
public:
    cRmlUi(CGraphics& gfx, const cTheme& theme);
    ~cRmlUi();
    cRmlUi(const cRmlUi&) = delete;
    cRmlUi& operator=(const cRmlUi&) = delete;

    /// The path of a file in Resources/Interface/Rml.
    static std::string file(const std::string& name);

    /// A new context as large as the screen. Each window has its own, so that it does not get the mouse or the keys of
    /// another one.
    Rml::Context* CreateContext();
    void RemoveContext(Rml::Context* context);
    void Draw(Rml::Context& context);

    /// Loads a picture that fills width x height pixels; what sticks out is cut off. Returns the name to use for it
    /// in RML, or an empty string if the file has no picture that can be shown this way.
    std::string AddPicture(const std::string& file, int width, int height);
    void RemovePicture(const std::string& name);

    // RmlUi's names for keys
    static int key_identifier(const sKeyPress& key);
    static int key_modifiers(const sKeyPress& key);

    /// Whether windows slide and fade in. Off for screenshots.
    static void set_animated(bool animated);
    static bool is_animated();
private:
    struct sImpl;
    std::unique_ptr<sImpl> m_Impl;
};

#endif
