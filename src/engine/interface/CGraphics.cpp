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
#include "interface/CGraphics.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#include "CLog.h"
#include "utils/DirPath.h"
#include "interface/sColor.h"
#include "interface/cFramePacer.h"
#include <chrono>
#include <SDL3/SDL_timer.h>
#include "interface/cFont.h"
#include "interface/cTheme.h"

CGraphics::CGraphics() : m_ImageCache(this)
{
    m_FramePacer = std::make_unique<cFramePacer>(FRAMES_PER_SECOND);
}

CGraphics::~CGraphics()
{
    // the images have to go before the renderer and SDL do
    m_BackgroundImage = cSurface();
    m_ImageCache.Clear();
    SDL_DestroyRenderer(m_Renderer);
    SDL_DestroyWindow(m_Window);
    TTF_Quit();
    SDL_Quit();
}

void CGraphics::Begin()
{
    if(!SDL_RenderClear(m_Renderer)) {
        g_LogFile.error("interface", "Could not clear render: ", SDL_GetError());
    }
    if(m_BackgroundImage) {
        m_BackgroundImage.DrawSurface(0, 0);
    }
}

bool CGraphics::End()
{
    SDL_RenderPresent(m_Renderer);

    // Keep a steady frame rate. Animations and timers use the clock, not the number of frames, so they run at the
    // same speed at any rate. A minimized window is drawn less often.
    bool hidden = m_Window && (SDL_GetWindowFlags(m_Window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
    m_FramePacer->SetFramesPerSecond(hidden ? HIDDEN_FRAMES_PER_SECOND : FRAMES_PER_SECOND);
    auto now_us = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    auto wait_us = m_FramePacer->WaitAfterFrame(now_us);
    // SDL_Delay sleeps whole milliseconds; the pacer makes up for the rest with the next frame
    if (wait_us >= 1000) {
        SDL_Delay(static_cast<Uint32>(wait_us / 1000));
    }

    return true;
}

bool CGraphics::InitGraphics(const std::string& caption, int WindowWidth, int WindowHeight, bool Fullscreen)
{
    m_ScreenWidth = WindowWidth;
    m_ScreenHeight = WindowHeight;
    m_Fullscreen = Fullscreen;

    // init SDL
    g_LogFile.info("interface", "Initializing SDL");
#ifdef _WIN32
    // With a scaled desktop, Windows enlarges the window like the rest of the desktop. SDL3 would otherwise ask for the
    // real pixels, and the same window size would look smaller than it did before.
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "unaware");
#endif
    if(!SDL_Init(SDL_INIT_VIDEO))
    {
        g_LogFile.error("interface", "Could not initialize SDL");
        g_LogFile.error("interface", SDL_GetError());
        return false;
    }

    // Setup the screen
    g_LogFile.info("interface", "Determining Fullscreen or Windowed Mode");
    SDL_WindowFlags flags = 0;
    if (m_Fullscreen) {
        // Get Desktop Mode
        if (const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) {
            g_LogFile.info("interface", "Desktop Display Mode = ", desktop->w, " x ", desktop->h);
            m_ScreenWidth  = desktop->w;
            m_ScreenHeight = desktop->h;
        }
        flags = SDL_WINDOW_FULLSCREEN;
    }
    if(!SDL_CreateWindowAndRenderer(caption.c_str(), m_ScreenWidth, m_ScreenHeight, flags, &m_Window, &m_Renderer))
    {
        g_LogFile.error("interface", "Could not SDL_CreateWindowAndRenderer");
        g_LogFile.error("interface", SDL_GetError());
        return false;
    }
    g_LogFile.info("interface", "Renderer: ", SDL_GetRendererName(m_Renderer));
    SDL_SetRenderLogicalPresentation(m_Renderer, m_ScreenWidth, m_ScreenHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    // Init TTF
    g_LogFile.info("interface","Initializing TTF");
    if(!TTF_Init())
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SDL Error",
                                 "Could not initialize SDL_TTF", m_Window);
        g_LogFile.error("interface", "Could not initialize SDL_TTF");
        g_LogFile.error("interface", SDL_GetError());
        return false;
    }

    return true;
}

cSurface CGraphics::LoadImage(std::string filename, sLoadImageParams params)
{
    return m_ImageCache.LoadImage(std::move(filename), params);
}

cSurface CGraphics::CreateSurface(int width, int height, sColor color, bool transparent)
{
    return m_ImageCache.CreateSurface(width, height, color, transparent);
}

cFont CGraphics::LoadFont(const std::string& font, int size)
{
    cFont f{this};
    f.LoadFont(font, size);
    return f;
}

cSurface CGraphics::LoadImage(std::string filename, int width, int height, bool transparent) {
    sLoadImageParams params;
    params.MinWidth = width;
    params.MinHeight = height;
    params.MaxWidth = width;
    params.MaxHeight = height;
    params.Transparency = transparent;
    params.KeepRatio = true;
    return LoadImage(std::move(filename), params);
}

void CGraphics::SetTheme(cTheme& theme) {
    theme.set_screen_size(GetWidth(), GetHeight());

    // set window icon
    g_LogFile.info("interface", "Setting Window Icon");
    SDL_Surface* loadIcon = IMG_Load(theme.get_image("Icons", "window_icon.png").c_str());
    if(loadIcon) {
        SDL_SetWindowIcon(m_Window, loadIcon);
        SDL_DestroySurface(loadIcon);
    } else {
        g_LogFile.error("interface", "Error setting window icon (window_icon.png)");
        g_LogFile.error("interface", SDL_GetError());
    }

    // Load the universal background image
    sLoadImageParams lip;
    lip.Transparency = false;
    lip.KeepRatio = false;
    lip.MinWidth = GetWidth();
    lip.MinHeight = GetHeight();
    m_BackgroundImage = LoadImage(theme.get_image("Backdrops", "background.jpg"), lip);
    g_LogFile.info("interface", "Background Image Set");
}

void CGraphics::RenderTexture(SDL_Texture* texture, const SDL_Rect* src, const SDL_Rect* dst) {
    SDL_FRect from, to;
    if(src) SDL_RectToFRect(src, &from);
    if(dst) SDL_RectToFRect(dst, &to);
    SDL_RenderTexture(m_Renderer, texture, src ? &from : nullptr, dst ? &to : nullptr);
}

void CGraphics::FillRect(const SDL_Rect& rect, const sColor& color, std::uint8_t alpha) {
    if(rect.w <= 0 || rect.h <= 0) return;
    Uint8 r, g, b, a;
    SDL_BlendMode mode = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawColor(m_Renderer, &r, &g, &b, &a);
    SDL_GetRenderDrawBlendMode(m_Renderer, &mode);
    SDL_SetRenderDrawBlendMode(m_Renderer, alpha == 255 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_Renderer, color.r, color.g, color.b, alpha);
    SDL_FRect area;
    SDL_RectToFRect(&rect, &area);
    SDL_RenderFillRect(m_Renderer, &area);
    SDL_SetRenderDrawColor(m_Renderer, r, g, b, a);
    SDL_SetRenderDrawBlendMode(m_Renderer, mode);
}

SDL_Renderer* CGraphics::GetRenderer() {
    return m_Renderer;
}

SDL_Window* CGraphics::GetSdlWindow() {
    return m_Window;
}
