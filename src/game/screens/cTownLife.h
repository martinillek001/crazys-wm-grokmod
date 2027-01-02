/*
 * Copyright 2026, The Pink Petal Development Team.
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
#ifndef WM_CTOWNLIFE_H
#define WM_CTOWNLIFE_H

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

class cCachedSurface;
class cSurface;
class cTownCamera;

// ---------------------------------------------------------------------------------------------------------------------
//  What the weather and the light are like. Nothing in the game depends on it; it is only seen on the town map.
// ---------------------------------------------------------------------------------------------------------------------

/// How the town looks at a moment; each goes from 0 to 1.
struct sTownWeather {
    float night = 0;
    float dusk = 0;             ///< the warm light of the evening and the morning
    float rain = 0;
    float snowfall = 0;
    float snow = 0;             ///< how much of it lies on the ground and the roofs
    float clouds = 0;
};

/// A day on the map, from one morning to the next.
constexpr std::uint32_t TOWN_DAY = 10 * 60 * 1000;
/// The light at a time (milliseconds since the morning of the first day; a day follows the other).
void set_town_light(std::uint32_t time, sTownWeather& weather);
/// Whether the light goes through the day or stays as the player wants it.
enum class ETownLight { CHANGES, DAY, NIGHT };
/// The weather of a week: always the same for the same date, with snow in the winter and rain in the other seasons.
sTownWeather town_weather(int year, int month, int day);

// ---------------------------------------------------------------------------------------------------------------------
//  The effects
// ---------------------------------------------------------------------------------------------------------------------

/*!
 * \brief Makes the picture of the town live: day and night with lit windows, water, smoke, clouds, rain and snow.
 * \details It works on the pictures of the map as they are. From each, it takes once what glows in it (the warm light
 * of windows and lanterns) and where snow would lie, and keeps that as two more pictures. All drawing goes through
 * SDL_Renderer without any shader, so that it is the same with every kind of graphics card.
 *
 * In a frame, the map calls Begin, then Drawn after each picture that it draws, and End before it draws the labels.
 */
class cTownLife {
public:
    enum class EPiece {
        GROUND,         ///< a part of the background, without holes
        THING,          ///< a building or a tree
        AURA            ///< the frame of light around a building; it is drawn by End, above the night
    };
    /// Whether a point of the map is in the town, where the lights are.
    using in_town_fn = std::function<bool(float x, float y)>;

    explicit cTownLife(SDL_Renderer* renderer);
    ~cTownLife();
    cTownLife(const cTownLife&) = delete;
    cTownLife& operator=(const cTownLife&) = delete;

    /// `overview` is the picture of the whole map: it shows where the river is.
    void SetMap(const cSurface& overview, float width, float height, in_town_fn in_town);
    /// Where smoke rises, in map pixels.
    void SetChimneys(std::vector<SDL_FPoint> chimneys) { m_Chimneys = std::move(chimneys); }
    /// A feast in the streets, in map pixels: lanterns on strings from house to house, and where rockets start in the night.
    struct sFeast {
        struct sString { SDL_FPoint from, to; };
        std::vector<sString> strings;
        std::vector<SDL_FPoint> rockets;
    };
    void SetFeasts(std::vector<sFeast> feasts) { m_Feasts = std::move(feasts); }
    const std::vector<sFeast>& Feasts() const { return m_Feasts; }
    void SetWeather(const sTownWeather& weather) { m_Weather = weather; }
    const sTownWeather& weather() const { return m_Weather; }

    void Begin(const cTownCamera& camera);
    /// `surface` was drawn: its part `src` (all of it if null) to `dst`. `map` is where that is on the map.
    void Drawn(const cSurface& surface, const SDL_Rect* src, const SDL_Rect& dst, EPiece piece, const SDL_FRect& map,
               std::uint8_t alpha = 255);
    void End(const cTownCamera& camera, std::uint32_t now);

    /// Where the river was found, in map pixels; for tests.
    const std::vector<SDL_FPoint>& Water() const { return m_Water; }

private:
    struct sTextureFree { void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); } };
    using texture_t = std::unique_ptr<SDL_Texture, sTextureFree>;
    /// What was taken from a picture of the map.
    struct sLayers {
        std::weak_ptr<cCachedSurface> of;
        texture_t light;
        texture_t snow;
        bool has_light = false;     ///< whether it was looked for; without any, `light` stays empty
        bool has_snow = false;
        float scale = 1;            ///< its size against the one of the picture
    };
    struct sPiece {
        std::shared_ptr<cCachedSurface> surface;
        sLayers* layers;
        SDL_FRect src;
        SDL_FRect dst;
        EPiece piece;
        std::uint8_t alpha;
    };
    struct sSprites;                ///< many copies of one small picture, drawn at once

    sLayers& layers(const cSurface& surface, EPiece piece, const SDL_FRect& map, const SDL_Rect* src);
    void find_lights(sLayers& layers, const cCachedSurface& surface, const SDL_FRect* map);
    void find_snow(sLayers& layers, const cCachedSurface& surface);
    void find_water(const cSurface& overview);
    void draw_layer(SDL_Texture* layer, float scale, const SDL_FRect& src, const SDL_FRect& dst);
    void draw_clouds(const cTownCamera& camera, float time);
    void draw_water(const cTownCamera& camera, float time, float lit);
    /// Collects the lights of the frame, as they are seen between the buildings, and lets them shine.
    void draw_lights(const cTownCamera& camera, std::uint32_t now, float lit);
    void draw_smoke(const cTownCamera& camera, float time);
    void draw_lanterns(const cTownCamera& camera, float time, float lit);
    void draw_fireworks(const cTownCamera& camera, float time);
    void draw_fireflies(const cTownCamera& camera, float time);
    void draw_rain(const SDL_Rect& viewport, float time);
    void draw_snowfall(const SDL_Rect& viewport, float time);

    SDL_Renderer* m_Renderer;
    sTownWeather m_Weather;
    float m_Width = 1;
    float m_Height = 1;
    in_town_fn m_InTown;
    std::vector<SDL_FPoint> m_Chimneys;
    std::vector<sFeast> m_Feasts;
    std::vector<SDL_FPoint> m_Water;
    std::unordered_map<const cCachedSurface*, sLayers> m_Layers;
    std::vector<sPiece> m_Pieces;
    int m_Taken = 0;                ///< the pixels of the pictures whose layers were made in this frame
    bool m_FirstFrame = true;       ///< all pictures in view at once
    bool m_Snowed = false;

    texture_t m_Disc;
    texture_t m_Glint;
    texture_t m_Lamp;
    texture_t m_Drop;
    texture_t m_Cloud;
    texture_t m_Waves[2];
    SDL_FRect m_WavesAt{0, 0, 0, 0};    ///< the part of the map that the pictures of the waves cover

    // the lights: full, and smaller and smaller for the glow around them
    std::vector<texture_t> m_Glow;
    int m_GlowW = 0;
    int m_GlowH = 0;
    std::size_t m_GlowOf = 0;       ///< what was drawn into it, to keep it while nothing moves
    std::uint32_t m_GlowTime = 0;
};

#endif
