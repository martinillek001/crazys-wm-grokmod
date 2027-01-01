/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders 
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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
#ifndef __CGRAPHICS_H
#define __CGRAPHICS_H

#include <cstdint>
#include <string>
#include <memory>
#include <vector>
#include <map>
#include "interface/cImageCache.h"

struct SDL_Surface;
struct SDL_Texture;
struct SDL_Window;
struct SDL_Renderer;
class sColor;
class cFramePacer;

class CGraphics
{
public:
    CGraphics();
    ~CGraphics();

    bool InitGraphics(const std::string& caption, int WindowWidth, int WindowHeight, bool Fullscreen);
    void SetTheme(cTheme& theme);
    bool End();        // End Drawing Stuff
    void Begin();      // begins drawing stuff

    // pass through to image cache
    cImageCache& GetImageCache() { return m_ImageCache; }
    cSurface CreateSurface(int width, int height, sColor color, bool transparent=false);

    /*!
     * Loads an image from the given filename
     */
    cSurface LoadImage(std::string filename, sLoadImageParams params);
    cSurface LoadImage(std::string filename, int width, int height, bool transparent);

    // absolute screen size
    int GetWidth() const {return m_ScreenWidth;}
    int GetHeight() const {return m_ScreenHeight;}

    cFont LoadFont(const std::string& font, int size);

    SDL_Renderer* GetRenderer();
    SDL_Window* GetSdlWindow();
    void RenderTexture(SDL_Texture* texture, const SDL_Rect* src, const SDL_Rect* dst);
    /// Fills a rectangle of the screen with a colour; with an alpha below 255 what is under it shows through.
    void FillRect(const SDL_Rect& rect, const sColor& color, std::uint8_t alpha = 255);

private:
    // scaling
    bool m_Fullscreen = false;

    // Screen
    SDL_Window* m_Window = nullptr;
    SDL_Renderer* m_Renderer = nullptr;


    // Images
    cSurface m_BackgroundImage;
    cImageCache m_ImageCache;

    // screen attributes
    int m_ScreenWidth;
    int m_ScreenHeight;

    // Time: frames start at a steady rate, see cFramePacer
    std::unique_ptr<cFramePacer> m_FramePacer;
};

#endif
