#pragma once
#include <vector>
#include <SDL.h>
#include "screens/cTownMap.h"

/// How the town looks now, each from 0 to 1.
struct sWeather { float night = 0, dusk = 0, rain = 0, snow = 0, clouds = 1; };

/// The effects of the town; needs the "opengl" renderer of SDL.
struct sTownFx {
    sTownFx(SDL_Renderer* renderer, int width, int height);
    void Draw(const cTownCamera& camera, float time, const sWeather& now);
    std::vector<SDL_FPoint> chimneys;       ///< in map pixels
private:
    SDL_Renderer* renderer;
    int w, h;
    unsigned glow, blur, town, puff, scene, small[2], tiny[2], target = 0;
};
