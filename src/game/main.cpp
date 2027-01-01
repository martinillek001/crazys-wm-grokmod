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

#include "InterfaceProcesses.h"
#include "sConfig.h"
#include "interface/CGraphics.h"
#include "Revision.h"
#include "IGame.h"
#include "CLog.h"
#include "cRng.h"
#include "cNameList.h"
#include "interface/cWindowManager.h"
#include "interface/cTheme.h"

#include <sstream>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_main.h>

#include "utils/DirPath.h"

#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"
// on mingw, doctest includes windows.h which pollutes with this macro
#ifdef ERROR
#undef ERROR
#endif

// Function Defs
void Shutdown();
bool Init(CGraphics& gfx);

std::string monthnames[13]
{
    "No Month", "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"
};

bool g_AltKeys = true;          // Toggles the alternate hotkeys --PP
bool playershopinventory = false;


// logfile
CLog g_LogFile;

cConfig cfg = cConfig::load();

cRng g_Dice;

// Game manager
std::unique_ptr<IGame> g_Game;

cNameList g_GirlNameList;
cNameList g_BoysNameList;
cNameList g_SurnameList;

int main(int ac, char* av[])    // `J` Bookmark - #1 - Entering the game
{
    // Primitive option parsing goes here.
    //
    // TODO: Switch to something less painful, like
    // Boost.Program_options or GNU getopt.
    {
       if(ac == 3 && strcmp("--config", av[1]) == 0)
          cfg = cConfig::load(DirPath::expand_path(av[2]));    // absolute paths are kept as they are
    }

    bool running = true;

    // Init the program
    // SDL Graphics interface
    CGraphics graphics;
    g_LogFile.disable_verbose();

    if (!Init(graphics))
        return 1;

    window_manager().push("Main Menu");
    while (running)
    {
        SDL_Event vent;
        while (SDL_PollEvent(&vent))
        {
            // from the pixels of the window to the ones of the game
            SDL_ConvertEventToRenderCoordinates(graphics.GetRenderer(), &vent);
            if (vent.type == SDL_EVENT_QUIT)
            {
                running = false;
            }
            else if (vent.type == SDL_EVENT_MOUSE_BUTTON_UP)
            {
                if (vent.button.button == SDL_BUTTON_LEFT)
                    window_manager().OnMouseClick((int)vent.button.x, (int)vent.button.y, false);
            }
            else if (vent.type == SDL_EVENT_MOUSE_WHEEL) {
                // whole notches only: touchpads and smooth wheels also send the steps between them
                if (vent.wheel.integer_y != 0)
                    window_manager().OnMouseWheel((int)vent.wheel.mouse_x, (int)vent.wheel.mouse_y, vent.wheel.integer_y < 0);
            }
            else if (vent.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            {
                if (vent.button.button == SDL_BUTTON_LEFT)
                {
                    //srand(SDL_GetTicks());
                    window_manager().OnMouseClick((int)vent.button.x, (int)vent.button.y, true);
                }
                else {
                    // do nothing ...
                }
            }
            else if (vent.type == SDL_EVENT_KEY_UP)
            {
                window_manager().OnKeyEvent(sKeyPress{vent.key.scancode, vent.key.key, vent.key.mod}, false);
            }
            else if (vent.type == SDL_EVENT_KEY_DOWN)
            {
                window_manager().OnKeyEvent(sKeyPress{vent.key.scancode, vent.key.key, vent.key.mod}, true);
            }
            else if (vent.type == SDL_EVENT_MOUSE_MOTION)
            {
                // if dragging a scrollbar, send movements to it exclusively until mouseup
                window_manager().UpdateMouseMovement((int)vent.motion.x, (int)vent.motion.y);
            }
            else if(vent.type == SDL_EVENT_TEXT_INPUT) {
                window_manager().OnTextInput(vent.text.text);
            }
            else if (vent.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
            {
                window_manager().OnMouseLeave();
            }
        }

        // Clear the screen
        graphics.Begin();

        // Draw the interface
        window_manager().Draw();

        // Run the interface
        window_manager().UpdateCurrent();

        graphics.End();
    }

    Shutdown();
    return 0;
}

void Shutdown()
{
    g_LogFile.log(ELogLevel::NOTIFY, "*** Shutting Down ***");

    // Destroy the game while the log and the interface still exist, instead of during static destruction.
    g_Game.reset();

    ShutdownInterface();

    g_LogFile.log(ELogLevel::NOTIFY,"Shutdown Complete");
}

bool Init(CGraphics& gfx)        // `J` Bookmark    - Initializing the game
{
    g_LogFile.log(ELogLevel::NOTIFY, "*** Initializing ***");

    /*
    *       init the graphics, with the caption on the titlebar
    */

    if (!gfx.InitGraphics(VERSION_STRING,
                          cfg.width(), cfg.height(),
                          cfg.fullscreen()))
    {
        g_LogFile.log(ELogLevel::ERROR,"Initializing Graphics");
        return false;
    }

    g_LogFile.log(ELogLevel::NOTIFY,"Graphics Initialized");

    g_LogFile.log(ELogLevel::NOTIFY, "Loading Interface");
    auto theme = std::make_unique<cTheme>();
    theme->load(cfg.theme());
    gfx.SetTheme(*theme);
    InitInterface(&gfx, std::move(theme));
    LoadInterface(cfg);        // Load the interface
    gfx.GetImageCache().PrintStats();

    g_LogFile.log(ELogLevel::NOTIFY, "Interface Loaded");

    return true;
}

