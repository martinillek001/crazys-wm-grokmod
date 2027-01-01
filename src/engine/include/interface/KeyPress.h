#ifndef WM_KEYPRESS_H
#define WM_KEYPRESS_H

#include <SDL3/SDL_keyboard.h>

/// A key that was pressed or released, with the modifier keys that were held.
struct sKeyPress {
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    SDL_Keycode sym = SDLK_UNKNOWN;
    SDL_Keymod mod = SDL_KMOD_NONE;
};

#endif
