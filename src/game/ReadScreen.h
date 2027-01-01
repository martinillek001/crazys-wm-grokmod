#ifndef WM_READ_SCREEN_H
#define WM_READ_SCREEN_H

#include <SDL3/SDL.h>

/// What the renderer has drawn, as 32 bit ARGB. To be freed with SDL_DestroySurface. For tests.
inline SDL_Surface* read_screen(SDL_Renderer* renderer) {
    SDL_Surface* raw = SDL_RenderReadPixels(renderer, nullptr);
    SDL_Surface* shot = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw);
    return shot;
}

#endif
