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
#include "interface/cSurface.h"
#include "CLog.h"
#include "interface/CGraphics.h"
#include "interface/sColor.h"
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>

cSurface::cSurface(std::shared_ptr<cCachedSurface> surface, CGraphics* gfx) :
        m_Surface(std::move(surface)),
        m_GFX(gfx)
{
}


void cSurface::DrawSurface(int x, int y, SDL_Rect * clip) const
{
    if(!m_Surface) {
        g_LogFile.error("gfx", "Trying to draw non-existent surface");
        return;
    }
    SDL_Rect dst;
    dst.x = x;
    dst.y = y;
    dst.w = GetWidth();
    dst.h = GetHeight();
    if(clip) {
        dst.h = clip->h;
        dst.w = clip->w;
    }
    m_GFX->RenderTexture(m_Surface->texture(m_GFX->GetRenderer()), clip, &dst);
}

int cSurface::GetWidth() const
{
    return m_Surface->width();
}

int cSurface::GetHeight() const
{
    return m_Surface->height();
}

const std::shared_ptr<cCachedSurface>& cSurface::RawSurface() const
{
    return m_Surface;
}

cSurface cSurface::BlitOther(const cSurface& source, SDL_Rect * src_rect, SDL_Rect * dst_rect) const
{
    return m_GFX->GetImageCache().BlitSurface(*this, dst_rect, source, src_rect);
}

cSurface cSurface::FillRect(SDL_Rect area, sColor color) const
{
    return m_GFX->GetImageCache().FillRect(*this, area, color);
}

const std::string& cSurface::GetFileName() const
{
    return m_Surface->name();
}

void cSurface::DrawTinted(int x, int y, int width, int height, const sColor& tint, const SDL_Rect* clip) const {
    if(!m_Surface) {
        g_LogFile.error("gfx", "Trying to draw non-existent surface");
        return;
    }
    SDL_Texture* texture = m_Surface->texture(m_GFX->GetRenderer());
    SDL_Rect dst{x, y, width, height};
    // the texture is shared through the image cache, so the tint is only applied for this one draw call
    SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b);
    SDL_Rect src = clip ? *clip : SDL_Rect{0, 0, GetWidth(), GetHeight()};
    m_GFX->RenderTexture(texture, &src, &dst);
    SDL_SetTextureColorMod(texture, 255, 255, 255);
}

void cSurface::DrawBlended(const SDL_Rect& dst, std::uint8_t alpha, const sColor& tint, bool additive,
                           const SDL_Rect* clip) const {
    if(!m_Surface) {
        g_LogFile.error("gfx", "Trying to draw non-existent surface");
        return;
    }
    SDL_Texture* texture = m_Surface->texture(m_GFX->GetRenderer());
    // the texture is shared through the image cache, so everything is put back after this draw call
    SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
    SDL_GetTextureBlendMode(texture, &mode);
    SDL_SetTextureAlphaMod(texture, alpha);
    SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b);
    if(additive) SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_ADD);
    SDL_Rect src = clip ? *clip : SDL_Rect{0, 0, GetWidth(), GetHeight()};
    SDL_Rect target = dst;
    m_GFX->RenderTexture(texture, &src, &target);
    SDL_SetTextureBlendMode(texture, mode);
    SDL_SetTextureColorMod(texture, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture, 255);
}

void cSurface::DrawScaled(int x, int y, int width, int height, SDL_Rect* clip) const {
    if(!m_Surface) {
        g_LogFile.error("gfx", "Trying to draw non-existent surface");
        return;
    }
    SDL_Rect dst;
    dst.x = x;
    dst.y = y;
    dst.w = width;
    dst.h = height;
    m_GFX->RenderTexture(m_Surface->texture(m_GFX->GetRenderer()), clip, &dst);
}

