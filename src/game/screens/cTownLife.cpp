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
#include "cTownLife.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <SDL3/SDL_surface.h>
#include "cTownMap.h"
#include "interface/cImageCache.h"
#include "interface/cSurface.h"

namespace {
    constexpr float PI = 3.14159265f;

    float smooth(float from, float to, float value) {
        const float t = std::clamp((value - from) / (to - from), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }

    float mix(float a, float b, float t) { return a + (b - a) * t; }

    /// A number from 0 to 1 that looks random, always the same for the same n.
    float random(std::uint32_t n) {
        n = (n ^ 61u) ^ (n >> 16u);
        n *= 9u;
        n ^= n >> 4u;
        n *= 0x27d4eb2du;
        n ^= n >> 15u;
        return (float)(n & 0xFFFFFFu) / (float)0x1000000;
    }

    float fraction(float value) { return value - std::floor(value); }

    /// Soft random hills from 0 to 1, which repeat after `period` in both directions.
    float noise(float x, float y, int period, std::uint32_t seed) {
        const int ix = (int)std::floor(x);
        const int iy = (int)std::floor(y);
        const float fx = smooth(0, 1, x - (float)ix);
        const float fy = smooth(0, 1, y - (float)iy);
        auto at = [&](int cx, int cy) {
            cx = ((cx % period) + period) % period;
            cy = ((cy % period) + period) % period;
            return random((std::uint32_t)(cx + cy * 4099) + seed * 7919u);
        };
        return mix(mix(at(ix, iy), at(ix + 1, iy), fx), mix(at(ix, iy + 1), at(ix + 1, iy + 1), fx), fy);
    }

    float hills(float x, float y, int period, std::uint32_t seed) {
        float sum = 0;
        float weight = 0.5f;
        for (std::uint32_t i = 0; i < 4; ++i) {
            sum += weight * noise(x, y, period, seed + i);
            x *= 2;
            y *= 2;
            period *= 2;
            weight *= 0.5f;
        }
        return sum / 0.9375f;
    }

    std::uint32_t argb(float a, float r, float g, float b) {
        auto byte = [](float v) { return (std::uint32_t)std::lround(std::clamp(v, 0.f, 1.f) * 255.f); };
        return byte(a) << 24u | byte(r) << 16u | byte(g) << 8u | byte(b);
    }

    /// How much a colour is water: blue, and not the grey blue of slate.
    float watery(float r, float g, float b) { return smooth(0.06f, 0.16f, b - r) * smooth(0.f, 0.05f, b - g); }

    /// How much a colour is the light of a window or a lantern.
    float glowing(float r, float g, float b) {
        return smooth(0.74f, 0.92f, r) * smooth(0.07f, 0.20f, g - b) * smooth(0.50f, 0.68f, g) *
               smooth(-0.02f, 0.05f, r - g);
    }

    SDL_Texture* make_texture(SDL_Renderer* renderer, int w, int h, const std::vector<std::uint32_t>& pixels,
                              SDL_BlendMode mode) {
        // (streaming: see create_software_texture in cImageCache.cpp)
        SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (!texture) return nullptr;
        SDL_UpdateTexture(texture, nullptr, pixels.data(), w * 4);
        SDL_SetTextureBlendMode(texture, mode);
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        return texture;
    }

    /// A small picture from a function of its place, from -1 to 1 in both directions, that says how opaque it is.
    template<class fn>
    SDL_Texture* make_spot(SDL_Renderer* renderer, int w, int h, fn opacity) {
        std::vector<std::uint32_t> pixels((std::size_t)w * h);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const float u = ((float)x + 0.5f) / (float)w * 2 - 1;
                const float v = ((float)y + 0.5f) / (float)h * 2 - 1;
                pixels[(std::size_t)y * w + x] = argb(opacity(u, v), 1, 1, 1);
            }
        }
        return make_texture(renderer, w, h, pixels, SDL_BLENDMODE_BLEND);
    }

    /// A picture as 32 bit ARGB, for as long as this exists.
    class cPixels {
    public:
        explicit cPixels(SDL_Surface* surface) : m_Surface(SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888)) {}
        ~cPixels() { SDL_DestroySurface(m_Surface); }
        cPixels(const cPixels&) = delete;
        cPixels& operator=(const cPixels&) = delete;
        explicit operator bool() const { return m_Surface != nullptr; }
        int w() const { return m_Surface->w; }
        int h() const { return m_Surface->h; }
        const std::uint32_t* row(int y) const {
            return reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(m_Surface->pixels) +
                                                          (std::size_t)y * m_Surface->pitch);
        }
    private:
        SDL_Surface* m_Surface;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
//  The weather
// ---------------------------------------------------------------------------------------------------------------------

void set_town_light(std::uint32_t time, sTownWeather& weather) {
    // the day is the longest; the evening and the morning are warm, and the night is between them
    const float at = (float)(time % TOWN_DAY) / (float)TOWN_DAY;
    weather.night = smooth(0.60f, 0.68f, at) * (1 - smooth(0.90f, 0.97f, at));
    weather.dusk = smooth(0.50f, 0.58f, at) * (1 - smooth(0.62f, 0.70f, at)) +
                   0.7f * smooth(0.88f, 0.94f, at) * (1 - smooth(0.95f, 1.f, at));
}

sTownWeather town_weather(int year, int month, int day) {
    sTownWeather weather;
    const std::uint32_t week = (std::uint32_t)(year * 372 + month * 31 + day);
    const float roll = random(week * 2 + 1);
    const float clouds = random(week * 2 + 2);
    weather.clouds = 0.35f + 0.65f * clouds;
    const bool winter = month == 12 || month <= 2;
    if (winter) {
        weather.snow = 0.8f + 0.2f * clouds;
        if (roll < 0.45f) weather.snowfall = 0.5f + 0.5f * clouds;
    } else if (month == 3 || month == 11) {
        // the first and the last snow
        if (roll < 0.25f) {
            weather.snow = 0.45f;
            weather.snowfall = 0.5f;
        } else if (roll < 0.55f) {
            weather.rain = 0.6f + 0.4f * clouds;
        }
    } else {
        const bool summer = month >= 6 && month <= 8;
        if (roll < (summer ? 0.15f : 0.3f)) weather.rain = 0.5f + 0.5f * clouds;
    }
    return weather;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Many small pictures at once
// ---------------------------------------------------------------------------------------------------------------------

struct cTownLife::sSprites {
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;

    /// (x, y) is the middle; `lean` moves the top against the bottom.
    void add(float x, float y, float half_w, float half_h, const SDL_FColor& color, float lean = 0) {
        const int first = (int)vertices.size();
        vertices.push_back(SDL_Vertex{{x - half_w + lean, y - half_h}, color, {0, 0}});
        vertices.push_back(SDL_Vertex{{x + half_w + lean, y - half_h}, color, {1, 0}});
        vertices.push_back(SDL_Vertex{{x + half_w - lean, y + half_h}, color, {1, 1}});
        vertices.push_back(SDL_Vertex{{x - half_w - lean, y + half_h}, color, {0, 1}});
        for (int i : {0, 1, 2, 0, 2, 3}) indices.push_back(first + i);
    }

    void draw(SDL_Renderer* renderer, SDL_Texture* texture, SDL_BlendMode mode) {
        if (indices.empty() || !texture) return;
        SDL_SetTextureBlendMode(texture, mode);
        SDL_RenderGeometry(renderer, texture, vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size());
    }
};

// ---------------------------------------------------------------------------------------------------------------------
//  Setting up
// ---------------------------------------------------------------------------------------------------------------------

cTownLife::cTownLife(SDL_Renderer* renderer) : m_Renderer(renderer) {
    m_Disc.reset(make_spot(renderer, 64, 64, [](float x, float y) {
        const float a = smooth(1.f, 0.f, std::sqrt(x * x + y * y));
        return a * a;
    }));
    m_Glint.reset(make_spot(renderer, 64, 16, [](float x, float y) {
        const float a = smooth(1.f, 0.f, std::abs(y)) * smooth(1.f, 0.2f, std::abs(x));
        return a * a;
    }));
    m_Drop.reset(make_spot(renderer, 8, 64, [](float x, float y) {
        return smooth(1.f, 0.f, std::abs(x)) * smooth(-1.f, 0.9f, y);
    }));
    m_Lamp.reset(make_spot(renderer, 32, 32, [](float x, float y) { return smooth(1.f, 0.72f, std::sqrt(x * x + y * y)); }));
    constexpr int SIZE = 256;
    std::vector<std::uint32_t> cloud(SIZE * SIZE);
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            const float h = hills((float)x / SIZE * 4, (float)y / SIZE * 4, 4, 11);
            cloud[(std::size_t)y * SIZE + x] = argb(smooth(0.48f, 0.72f, h), 0.02f, 0.03f, 0.10f);
        }
    }
    m_Cloud.reset(make_texture(renderer, SIZE, SIZE, cloud, SDL_BLENDMODE_BLEND));
}

cTownLife::~cTownLife() = default;

void cTownLife::SetMap(const cSurface& overview, float width, float height, in_town_fn in_town) {
    m_Width = std::max(1.f, width);
    m_Height = std::max(1.f, height);
    m_InTown = std::move(in_town);
    find_water(overview);
}

void cTownLife::find_water(const cSurface& overview) {
    m_Water.clear();
    if (!overview || !overview.RawSurface()) return;
    const cPixels pixels(overview.RawSurface()->surface());
    if (!pixels) return;
    // the blue parts that reach the edge of the map: a roof can be as blue as the river, but it does not
    constexpr int CELL = 4;
    const int cols = pixels.w() / CELL;
    const int rows = pixels.h() / CELL;
    if (cols < 2 || rows < 2) return;
    std::vector<std::uint8_t> blue((std::size_t)cols * rows, 0);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            float sum = 0;
            for (int y = 0; y < CELL; ++y) {
                const std::uint32_t* row = pixels.row(r * CELL + y) + c * CELL;
                for (int x = 0; x < CELL; ++x) {
                    sum += watery((float)(row[x] >> 16u & 255u) / 255.f, (float)(row[x] >> 8u & 255u) / 255.f,
                                  (float)(row[x] & 255u) / 255.f);
                }
            }
            blue[(std::size_t)r * cols + c] = sum > 0.5f * CELL * CELL;
        }
    }
    std::vector<std::uint8_t> river(blue.size(), 0);
    std::vector<int> todo;
    for (int i = 0; i < (int)blue.size(); ++i) {
        const int r = i / cols;
        const int c = i % cols;
        if (blue[i] && (r == 0 || c == 0 || r == rows - 1 || c == cols - 1)) {
            river[i] = 1;
            todo.push_back(i);
        }
    }
    while (!todo.empty()) {
        const int i = todo.back();
        todo.pop_back();
        // (two cells far: a boat or a rope does not end the river)
        for (int dr = -2; dr <= 2; ++dr) {
            for (int dc = -2; dc <= 2; ++dc) {
                const int r = i / cols + dr;
                const int c = i % cols + dc;
                if (r < 0 || c < 0 || r >= rows || c >= cols) continue;
                const int next = r * cols + c;
                if (blue[next] && !river[next]) {
                    river[next] = 1;
                    todo.push_back(next);
                }
            }
        }
    }
    const float sx = m_Width / (float)pixels.w();
    const float sy = m_Height / (float)pixels.h();
    int c0 = cols, r0 = rows, c1 = -1, r1 = -1;
    for (int i = 0; i < (int)river.size(); ++i) {
        if (!river[i]) continue;
        const int r = i / cols;
        const int c = i % cols;
        c0 = std::min(c0, c);
        c1 = std::max(c1, c);
        r0 = std::min(r0, r);
        r1 = std::max(r1, r);
        m_Water.push_back(SDL_FPoint{((float)c + random(i * 3)) * CELL * sx, ((float)r + random(i * 3 + 1)) * CELL * sy});
    }
    if (c1 < 0) return;

    // two pictures of waves, which take turns
    const int x0 = c0 * CELL;
    const int y0 = r0 * CELL;
    const int w = (c1 - c0 + 1) * CELL;
    const int h = (r1 - r0 + 1) * CELL;
    m_WavesAt = SDL_FRect{(float)x0 * sx, (float)y0 * sy, (float)w * sx, (float)h * sy};
    for (std::uint32_t k = 0; k < 2; ++k) {
        std::vector<std::uint32_t> waves((std::size_t)w * h, 0);
        for (int y = 0; y < h; ++y) {
            const std::uint32_t* row = pixels.row(y0 + y) + x0;
            for (int x = 0; x < w; ++x) {
                if (!river[(std::size_t)((y0 + y) / CELL) * cols + (x0 + x) / CELL]) continue;
                const float wet = watery((float)(row[x] >> 16u & 255u) / 255.f, (float)(row[x] >> 8u & 255u) / 255.f,
                                         (float)(row[x] & 255u) / 255.f);
                if (wet <= 0) continue;
                const float crest = noise((float)x / 9.f, (float)y / 3.2f, 1 << 12, 31 + k) * 0.6f +
                                    noise((float)x / 4.f, (float)y / 1.7f, 1 << 12, 41 + k) * 0.4f;
                waves[(std::size_t)y * w + x] = argb(wet * smooth(0.52f, 0.85f, crest), 1, 1, 1);
            }
        }
        m_Waves[k].reset(make_texture(m_Renderer, w, h, waves, SDL_BLENDMODE_ADD));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  What is taken from the pictures
// ---------------------------------------------------------------------------------------------------------------------

void cTownLife::find_lights(sLayers& layers, const cCachedSurface& surface, const SDL_FRect* map) {
    layers.has_light = true;
    const cPixels pixels(surface.surface());
    if (!pixels) return;
    const int step = layers.scale < 1 ? 2 : 1;
    const int w = pixels.w() / step;
    const int h = pixels.h() / step;
    if (w < 1 || h < 1) return;
    std::vector<std::uint32_t> light((std::size_t)w * h, 0xFF000000u);
    bool any = false;
    constexpr int BLOCK = 8;
    std::vector<std::uint8_t> town((std::size_t)(w / BLOCK + 1), 1);
    for (int y = 0; y < h; ++y) {
        if (map && m_InTown && y % BLOCK == 0) {
            for (int b = 0; b < (int)town.size(); ++b) {
                town[b] = m_InTown(map->x + ((float)(b * BLOCK) + BLOCK / 2.f) / (float)w * map->w,
                                   map->y + ((float)y + BLOCK / 2.f) / (float)h * map->h);
            }
        }
        for (int x = 0; x < w; ++x) {
            if (!town[x / BLOCK]) continue;
            float r = 0, g = 0, b = 0;
            for (int dy = 0; dy < step; ++dy) {
                const std::uint32_t* row = pixels.row(y * step + dy) + x * step;
                for (int dx = 0; dx < step; ++dx) {
                    const std::uint32_t p = row[dx];
                    const int pr = (int)(p >> 16u & 255u);
                    if (pr < 185) continue;     // most of the picture: too dark to be a light
                    const float fr = (float)pr / 255.f;
                    const float fg = (float)(p >> 8u & 255u) / 255.f;
                    const float fb = (float)(p & 255u) / 255.f;
                    const float glow = glowing(fr, fg, fb) * (float)(p >> 24u) / 255.f;
                    r += fr * glow;
                    g += fg * glow;
                    b += fb * glow;
                }
            }
            if (r <= 0) continue;
            any = true;
            const float n = 1.f / (float)(step * step);
            light[(std::size_t)y * w + x] = argb(1, r * n, g * n, b * n);
        }
    }
    if (any) layers.light.reset(make_texture(m_Renderer, w, h, light, SDL_BLENDMODE_ADD));
}

void cTownLife::find_snow(sLayers& layers, const cCachedSurface& surface) {
    layers.has_snow = true;
    const cPixels pixels(surface.surface());
    if (!pixels) return;
    const int step = layers.scale < 1 ? 2 : 1;
    const int w = pixels.w() / step;
    const int h = pixels.h() / step;
    if (w < 1 || h < 1) return;
    std::vector<std::uint32_t> snow((std::size_t)w * h, 0);
    // it lies thinner in some places; a value for every four points is enough
    std::vector<float> thick((std::size_t)(w / 4 + 1));
    for (int y = 0; y < h; ++y) {
        if (y % 4 == 0) {
            for (int i = 0; i < (int)thick.size(); ++i) {
                thick[i] = 0.66f + 0.34f * smooth(0.2f, 0.5f, noise((float)i * 4 / 14.f, (float)y / 9.f, 1 << 12, 5));
            }
        }
        for (int x = 0; x < w; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int dy = 0; dy < step; ++dy) {
                const std::uint32_t* row = pixels.row(y * step + dy) + x * step;
                for (int dx = 0; dx < step; ++dx) {
                    r += (float)(row[dx] >> 16u & 255u);
                    g += (float)(row[dx] >> 8u & 255u);
                    b += (float)(row[dx] & 255u);
                    a += (float)(row[dx] >> 24u);
                }
            }
            const float n = 1.f / (255.f * (float)(step * step));
            if (a <= 0) continue;
            r *= n;
            g *= n;
            b *= n;
            a *= n;
            // on what is green, and on the red and the blue roofs
            const float green = smooth(0.f, 0.10f, g - std::max(b, r * 0.86f));
            const float red = smooth(0.14f, 0.30f, r - std::max(g, b)) * smooth(0.25f, 0.5f, r) * (1 - glowing(r, g, b));
            const float blue = smooth(0.05f, 0.16f, b - r) * smooth(0.02f, 0.08f, b - g) * (layers.scale < 1 ? 0.f : 1.f);
            const float lies = std::clamp(green * 0.95f + red * 0.94f + blue * 0.9f, 0.f, 1.f) *
                               thick[x / 4];
            if (lies <= 0) continue;
            const float light = 0.52f + 1.0f * (r * 0.35f + g * 0.5f + b * 0.15f);
            snow[(std::size_t)y * w + x] = argb(lies * a, 0.80f * light, 0.87f * light, 0.98f * light);
        }
    }
    layers.snow.reset(make_texture(m_Renderer, w, h, snow, SDL_BLENDMODE_BLEND));
}

cTownLife::sLayers& cTownLife::layers(const cSurface& surface, EPiece piece, const SDL_FRect& map, const SDL_Rect* src) {
    const auto& raw = surface.RawSurface();
    sLayers& result = m_Layers[raw.get()];
    if (result.of.lock() != raw) {
        result = sLayers{};
        result.of = raw;
        // half the size is enough for a large piece of ground
        if (piece == EPiece::GROUND && !src) result.scale = 0.5f;
    }
    if (piece == EPiece::AURA) return result;
    const bool lights = !result.has_light;
    const bool snow = !result.has_snow && m_Weather.snow > 0;
    if (!lights && !snow) return result;
    // it takes some milliseconds, so not too many in a frame
    if (m_Taken > 1 << 20 && !m_FirstFrame) return result;
    m_Taken += surface.GetWidth() * surface.GetHeight();
    if (lights) {
        SDL_FRect whole = map;
        if (src && src->w > 0 && src->h > 0) whole = SDL_FRect{0, 0, m_Width, m_Height};
        find_lights(result, *raw, piece == EPiece::GROUND ? &whole : nullptr);
    }
    if (snow) find_snow(result, *raw);
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
//  A frame
// ---------------------------------------------------------------------------------------------------------------------

void cTownLife::Begin(const cTownCamera&) {
    m_Pieces.clear();
    m_Taken = 0;
    // the first snow is everywhere at once
    if (m_Weather.snow > 0 && !m_Snowed) m_FirstFrame = true;
    m_Snowed = m_Weather.snow > 0;
    // the pictures that the map let go of
    for (auto it = m_Layers.begin(); it != m_Layers.end();) {
        if (it->second.of.expired()) it = m_Layers.erase(it);
        else ++it;
    }
}

void cTownLife::draw_layer(SDL_Texture* layer, float scale, const SDL_FRect& src, const SDL_FRect& dst) {
    const SDL_FRect from{src.x * scale, src.y * scale, src.w * scale, src.h * scale};
    SDL_RenderTexture(m_Renderer, layer, &from, &dst);
}

void cTownLife::Drawn(const cSurface& surface, const SDL_Rect* src, const SDL_Rect& dst, EPiece piece,
                      const SDL_FRect& map, std::uint8_t alpha) {
    if (!surface || !surface.RawSurface()) return;
    sPiece drawn{surface.RawSurface(), &layers(surface, piece, map, src),
                 SDL_FRect{0, 0, (float)surface.GetWidth(), (float)surface.GetHeight()}, SDL_FRect{}, piece, alpha};
    if (src) SDL_RectToFRect(src, &drawn.src);
    SDL_RectToFRect(&dst, &drawn.dst);
    if (piece != EPiece::AURA && m_Weather.snow > 0 && drawn.layers->snow) {
        SDL_SetTextureAlphaMod(drawn.layers->snow.get(), (std::uint8_t)std::lround(m_Weather.snow * 255));
        draw_layer(drawn.layers->snow.get(), drawn.layers->scale, drawn.src, drawn.dst);
    }
    m_Pieces.push_back(std::move(drawn));
}

void cTownLife::End(const cTownCamera& camera, std::uint32_t now) {
    m_FirstFrame = false;
    const SDL_Rect& vp = camera.viewport();
    const float time = (float)(now % 36000000u) / 1000.f;
    const sTownWeather& w = m_Weather;
    const float lit = std::max({w.night, w.dusk * 0.4f, w.rain * 0.5f});

    Uint8 r, g, b, a;
    SDL_BlendMode mode = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawColor(m_Renderer, &r, &g, &b, &a);
    SDL_GetRenderDrawBlendMode(m_Renderer, &mode);

    draw_water(camera, time, lit);
    draw_clouds(camera, time);

    // the colour of the light
    float red = mix(1.f, 0.24f, w.night) * mix(1.f, 0.60f, w.rain * (1 - w.night)) * mix(1.f, 0.90f, w.snow * (1 - w.dusk));
    float green = mix(1.f, 0.31f, w.night) * mix(1.f, 0.84f, w.dusk * (1 - w.night)) * mix(1.f, 0.66f, w.rain * (1 - w.night)) * mix(1.f, 0.96f, w.snow);
    float blue = mix(1.f, 0.52f, w.night) * mix(1.f, 0.76f, w.dusk * (1 - w.night)) * mix(1.f, 0.74f, w.rain * (1 - w.night));
    SDL_FRect all;
    SDL_RectToFRect(&vp, &all);
    if (w.rain > 0) {
        // the haze of the rain takes the colours away
        SDL_SetRenderDrawBlendMode(m_Renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColorFloat(m_Renderer, 0.50f, 0.55f, 0.62f, 0.26f * w.rain);
        SDL_RenderFillRect(m_Renderer, &all);
    }
    if (red < 1 || green < 1 || blue < 1) {
        SDL_SetRenderDrawBlendMode(m_Renderer, SDL_BLENDMODE_MOD);
        SDL_SetRenderDrawColorFloat(m_Renderer, red, green, blue, 1);
        SDL_RenderFillRect(m_Renderer, &all);
    }

    if (w.night > 0.02f) {
        // who owns a building can be seen at night, too
        for (const sPiece& piece : m_Pieces) {
            if (piece.piece != EPiece::AURA) continue;
            SDL_Texture* texture = piece.surface->texture(m_Renderer);
            SDL_SetTextureAlphaMod(texture, (std::uint8_t)std::lround((float)piece.alpha * 0.7f * w.night));
            SDL_RenderTexture(m_Renderer, texture, &piece.src, &piece.dst);
            SDL_SetTextureAlphaMod(texture, 255);
        }
    }
    if (lit > 0.02f) draw_lights(camera, now, lit);
    draw_lanterns(camera, time, lit);
    draw_smoke(camera, time);
    if (w.night > 0.35f && w.rain < 0.1f) draw_fireworks(camera, time);
    if (w.night > 0.3f && w.rain < 0.1f && w.snow <= 0) draw_fireflies(camera, time);
    if (w.rain > 0) draw_rain(vp, time);
    if (w.snowfall > 0) draw_snowfall(vp, time);

    SDL_SetRenderDrawColor(m_Renderer, r, g, b, a);
    SDL_SetRenderDrawBlendMode(m_Renderer, mode);
}

void cTownLife::draw_clouds(const cTownCamera& camera, float time) {
    const float strength = 0.40f * m_Weather.clouds * (1 - 0.7f * m_Weather.night);
    if (strength <= 0.01f || !m_Cloud) return;
    constexpr float SIZE = 4400;        // map pixels
    const float zoom = camera.zoom();
    const SDL_Rect& vp = camera.viewport();
    const float dx = std::fmod(time * 55.f, SIZE);
    const float dy = std::fmod(time * 20.f, SIZE);
    SDL_SetTextureAlphaMod(m_Cloud.get(), (std::uint8_t)std::lround(strength * 255));
    const SDL_FPoint first = camera.ToMap((float)vp.x, (float)vp.y);
    const SDL_FPoint last = camera.ToMap((float)(vp.x + vp.w), (float)(vp.y + vp.h));
    for (float y = std::floor((first.y - dy) / SIZE) * SIZE + dy; y < last.y; y += SIZE) {
        for (float x = std::floor((first.x - dx) / SIZE) * SIZE + dx; x < last.x; x += SIZE) {
            const SDL_FPoint at = camera.ToScreen(x, y);
            const SDL_FRect dst{at.x, at.y, SIZE * zoom, SIZE * zoom};
            SDL_RenderTexture(m_Renderer, m_Cloud.get(), nullptr, &dst);
        }
    }
}

void cTownLife::draw_water(const cTownCamera& camera, float time, float lit) {
    if (m_Water.empty()) return;
    const float zoom = camera.zoom();
    const float calm = 1 - 0.4f * m_Weather.rain;
    for (int k = 0; k < 2; ++k) {
        if (!m_Waves[k]) continue;
        // one rises while the other falls, and each drifts a little
        const float turn = time / 2.6f + (float)k * 0.5f;
        const float strength = 0.5f - 0.5f * std::cos(fraction(turn) * 2 * PI);
        const float drift = (fraction(turn) - 0.5f) * 26.f;
        const SDL_FPoint at = camera.ToScreen(m_WavesAt.x + drift, m_WavesAt.y + drift * 0.3f);
        const SDL_FRect dst{at.x, at.y, m_WavesAt.w * zoom, m_WavesAt.h * zoom};
        SDL_SetTextureAlphaMod(m_Waves[k].get(), (std::uint8_t)std::lround(strength * 62 * calm));
        SDL_RenderTexture(m_Renderer, m_Waves[k].get(), nullptr, &dst);
    }
    // glints of the sun, or of the moon; they are drawn before the night, so they have to be brighter then
    const SDL_Rect& vp = camera.viewport();
    sSprites glints;
    const float size = std::max(zoom, 0.34f);
    const float strength = calm * mix(0.75f, 1.f, lit);
    for (std::size_t i = 0; i < m_Water.size(); ++i) {
        const float turn = time * (0.25f + 0.2f * random((std::uint32_t)i * 5)) + random((std::uint32_t)i * 5 + 1) * 9;
        const float shine = std::sin(fraction(turn) * PI);
        const float bright = smooth(0.55f, 1.f, shine) * smooth(0.35f, 1.f, random((std::uint32_t)i * 5 + 2 + 97u * (std::uint32_t)std::floor(turn)));
        if (bright < 0.05f) continue;
        const SDL_FPoint at = camera.ToScreen(m_Water[i].x, m_Water[i].y);
        if (at.x < (float)vp.x - 20 || at.y < (float)vp.y - 20 || at.x > (float)(vp.x + vp.w) + 20 ||
            at.y > (float)(vp.y + vp.h) + 20) continue;
        glints.add(at.x, at.y, 15 * size, 3.4f * size,
                   SDL_FColor{1.f, mix(1.f, 0.80f, m_Weather.dusk), mix(1.f, 0.62f, m_Weather.dusk), bright * strength});
    }
    glints.draw(m_Renderer, m_Glint.get(), SDL_BLENDMODE_ADD);
}

void cTownLife::draw_lights(const cTownCamera& camera, std::uint32_t now, float lit) {
    const SDL_Rect& vp = camera.viewport();
    constexpr int LEVELS = 6;
    const int w = std::max(1, vp.w);
    const int h = std::max(1, vp.h);
    if (m_Glow.empty() || m_GlowW != w || m_GlowH != h) {
        m_Glow.clear();
        m_GlowW = w;
        m_GlowH = h;
        m_GlowOf = 0;
        for (int i = 0; i < LEVELS; ++i) {
            texture_t level{SDL_CreateTexture(m_Renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                              std::max(1, w >> i), std::max(1, h >> i))};
            if (!level) {
                m_Glow.clear();
                return;
            }
            SDL_SetTextureBlendMode(level.get(), SDL_BLENDMODE_ADD);
            SDL_SetTextureScaleMode(level.get(), SDL_SCALEMODE_LINEAR);
            m_Glow.push_back(std::move(level));
        }
    }

    // the lights only change when the map moves or another building is shown
    std::size_t of = 1469598103934665603ull;
    auto add = [&of](std::size_t value) { of = (of ^ value) * 1099511628211ull; };
    for (const sPiece& piece : m_Pieces) {
        if (piece.piece == EPiece::AURA) continue;
        add((std::size_t)piece.layers->light.get());
        for (float v : {piece.dst.x, piece.dst.y, piece.dst.w, piece.dst.h, piece.src.x, piece.src.y}) {
            add((std::size_t)(std::int64_t)v);
        }
    }
    if (of != m_GlowOf || now - m_GlowTime > 3000) {
        // (now and then anyway: a graphics card can lose what was drawn into a texture)
        m_GlowOf = of;
        m_GlowTime = now;
        SDL_Texture* screen = SDL_GetRenderTarget(m_Renderer);
        auto into = [&](int level) {
            SDL_SetRenderTarget(m_Renderer, m_Glow[level].get());
            SDL_SetRenderDrawColor(m_Renderer, 0, 0, 0, 255);
            SDL_RenderClear(m_Renderer);
        };
        into(0);
        for (const sPiece& piece : m_Pieces) {
            if (piece.piece == EPiece::AURA) continue;
            const SDL_FRect dst{piece.dst.x - (float)vp.x, piece.dst.y - (float)vp.y, piece.dst.w, piece.dst.h};
            // what stands in front hides the lights behind it
            SDL_Texture* texture = piece.surface->texture(m_Renderer);
            SDL_SetTextureColorMod(texture, 0, 0, 0);
            SDL_RenderTexture(m_Renderer, texture, &piece.src, &dst);
            SDL_SetTextureColorMod(texture, 255, 255, 255);
            if (piece.layers->light) {
                SDL_SetTextureColorMod(piece.layers->light.get(), 255, 255, 255);
                draw_layer(piece.layers->light.get(), piece.layers->scale, piece.src, dst);
            }
        }
        // smaller and smaller, then back: that spreads the light
        for (int i = 1; i < LEVELS; ++i) {
            into(i);
            SDL_SetTextureColorMod(m_Glow[i - 1].get(), 255, 255, 255);
            // (twice: a window is small, and would be lost in the average)
            for (int k = 0; k < (i < 4 ? 2 : 1); ++k) SDL_RenderTexture(m_Renderer, m_Glow[i - 1].get(), nullptr, nullptr);
        }
        for (int i = LEVELS - 1; i > 1; --i) {
            SDL_SetRenderTarget(m_Renderer, m_Glow[i - 1].get());
            SDL_SetTextureColorMod(m_Glow[i].get(), 200, 200, 200);
            SDL_RenderTexture(m_Renderer, m_Glow[i].get(), nullptr, nullptr);
        }
        SDL_SetRenderTarget(m_Renderer, screen);
    }

    const float time = (float)(now % 3600000u) / 1000.f;
    const float flicker = 0.95f + 0.05f * std::sin(time * 6.1f) * std::sin(time * 2.3f);
    SDL_FRect dst;
    SDL_RectToFRect(&vp, &dst);
    auto shine = [&](int level, float red, float green, float blue) {
        SDL_SetTextureColorModFloat(m_Glow[level].get(), red, green, blue);
        SDL_RenderTexture(m_Renderer, m_Glow[level].get(), nullptr, &dst);
    };
    // seen from far, the windows are only dots, so they shine more
    const float far = smooth(0.5f, 0.25f, camera.zoom());
    shine(0, lit * 0.9f, lit * 0.66f, lit * 0.28f);
    const float glow = lit * flicker * (0.55f + 0.35f * far);
    shine(1, glow, glow * 0.52f, glow * 0.18f);
}

void cTownLife::draw_smoke(const cTownCamera& camera, float time) {
    const float zoom = camera.zoom();
    const SDL_Rect& vp = camera.viewport();
    const float grey = 1.f - 0.66f * m_Weather.night;
    constexpr int PUFFS = 9;
    sSprites puffs;
    for (std::size_t i = 0; i < m_Chimneys.size(); ++i) {
        const SDL_FPoint foot = camera.ToScreen(m_Chimneys[i].x, m_Chimneys[i].y);
        if (foot.x < (float)vp.x - 120 || foot.x > (float)(vp.x + vp.w) + 120 || foot.y < (float)vp.y - 60 ||
            foot.y > (float)(vp.y + vp.h) + 220) continue;
        for (int k = 0; k < PUFFS; ++k) {
            const float age = fraction(time / 7.f + random((std::uint32_t)i) + (float)k / PUFFS);
            const float side = (10 + 60 * age) * age + 7.f * std::sin(time * 0.8f + (float)i + (float)k) * age;
            const SDL_FPoint p = camera.ToScreen(m_Chimneys[i].x + side, m_Chimneys[i].y - 150.f * age);
            const float half = (6.f + 30.f * age) * zoom;
            puffs.add(p.x, p.y, half, half,
                      SDL_FColor{0.80f * grey, 0.80f * grey, 0.86f * grey,
                                 0.34f * std::sin(PI * std::sqrt(age)) * (1 - age * 0.5f)});
        }
    }
    puffs.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_BLEND);
}

namespace {
    /// The colours of lanterns and rockets.
    SDL_FColor feast_color(std::uint32_t n) {
        static const SDL_FColor colors[] = {{1.f, 0.36f, 0.22f, 1}, {1.f, 0.78f, 0.28f, 1}, {0.45f, 0.95f, 0.50f, 1}, {0.45f, 0.70f, 1.f, 1}, {0.95f, 0.50f, 1.f, 1}};
        return colors[n % std::size(colors)];
    }
}

void cTownLife::draw_lanterns(const cTownCamera& camera, float time, float lit) {
    const float zoom = camera.zoom();
    const SDL_Rect& vp = camera.viewport();
    sSprites cords, lamps, halos;
    // by day there is no halo that shows where it is
    const float lamp = mix(1.05f, 0.75f, lit);
    std::uint32_t n = 0;
    for (const sFeast& feast : m_Feasts) {
        for (const auto& string : feast.strings) {
            ++n;
            const float dx = string.to.x - string.from.x;
            const float dy = string.to.y - string.from.y;
            const float length = std::sqrt(dx * dx + dy * dy);
            const SDL_FPoint middle = camera.ToScreen(string.from.x + dx / 2, string.from.y + dy / 2);
            const float reach = length * zoom;
            if (middle.x < (float)vp.x - reach || middle.x > (float)(vp.x + vp.w) + reach || middle.y < (float)vp.y - reach ||
                middle.y > (float)(vp.y + vp.h) + reach) continue;
            // seen from far there are fewer and larger ones
            const int count = std::max(2, (int)(length / std::max(34.f, 10.f / zoom)));
            const auto at = [&](float t) {
                const float swing = 3.f * std::sin(time * 1.1f + (float)n) * std::sin(t * PI);
                return camera.ToScreen(string.from.x + dx * t + swing, string.from.y + dy * t + length * 0.16f * 4 * t * (1 - t));
            };
            for (int i = 1; i < count; ++i) {
                const SDL_FPoint p = at((float)i / (float)count);
                // most of them red and gold, as paper lanterns are
                const std::uint32_t kind = (n * 3 + (std::uint32_t)i) % 7;
                const SDL_FColor color = feast_color(kind < 5 ? kind % 2 : kind - 3);
                const float half = std::max(7.5f * zoom, 1.6f);
                lamps.add(p.x, p.y + half, half * lamp, half * lamp * 1.25f, SDL_FColor{mix(color.r * 0.9f, 1.f, lit * 0.6f), mix(color.g * 0.9f, 1.f, lit * 0.45f), mix(color.b * 0.9f, 1.f, lit * 0.3f), 1});
                const float shine = lit * (0.50f + 0.10f * std::sin(time * 3.f + (float)(n * 7 + (std::uint32_t)i)));
                if (shine > 0.02f) halos.add(p.x, p.y + half, half * 5.f, half * 5.f, SDL_FColor{color.r, color.g, color.b, shine});
            }
            const int parts = std::max(6, count);
            for (int i = 0; i < parts && zoom > 0.3f; ++i) {
                // the cord, as a chain of small dark dots
                for (int k = 0; k < 4; ++k) {
                    const SDL_FPoint p = at(((float)i + (float)k / 4) / (float)parts);
                    cords.add(p.x, p.y, 2.2f * zoom, 2.2f * zoom, SDL_FColor{0.10f, 0.07f, 0.08f, 0.8f});
                }
            }
        }
    }
    cords.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_BLEND);
    halos.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_ADD);
    lamps.draw(m_Renderer, m_Lamp.get(), SDL_BLENDMODE_BLEND);
}

void cTownLife::draw_fireworks(const cTownCamera& camera, float time) {
    const float dark = smooth(0.35f, 0.8f, m_Weather.night);
    const float size = std::max(camera.zoom(), 0.3f);
    sSprites sparks, flashes;
    std::uint32_t place = 0;
    for (const sFeast& feast : m_Feasts) {
        for (const SDL_FPoint& start : feast.rockets) {
            constexpr float PERIOD = 3.2f;
            // one rocket after the other, each to another place and with other colours
            const float turn = time / PERIOD + random(++place * 31);
            const std::uint32_t shot = place * 7919u + (std::uint32_t)std::floor(turn) * 104729u;
            if (random(shot) < 0.15f) continue;             // a pause now and then
            const float age = fraction(turn) * PERIOD;      // in seconds
            constexpr float RISE = 0.9f;
            const float top_x = start.x + 420 * (random(shot + 1) - 0.5f);
            const float top_y = start.y - 380 - 260 * random(shot + 2);
            if (age < RISE) {
                const float way = 1 - (1 - age / RISE) * (1 - age / RISE);
                for (int i = 0; i < 9; ++i) {
                    const float t = std::max(0.f, way - 0.018f * (float)i);
                    const SDL_FPoint p = camera.ToScreen(mix(start.x, top_x, t), mix(start.y, top_y, t));
                    const float half = (16.f - 1.3f * (float)i) * size;
                    sparks.add(p.x, p.y, half, half, SDL_FColor{1.f, 0.80f, 0.45f, dark * (0.9f - 0.09f * (float)i)});
                }
                continue;
            }
            const float since = age - RISE;
            const float fade = 1 - smooth(0.9f, 2.3f, since);
            if (fade <= 0) continue;
            const SDL_FColor first = feast_color(shot), second = feast_color(shot + 1 + (std::uint32_t)(3 * random(shot + 3)));
            const float wide = 190 + 130 * random(shot + 4);
            const float open = 1 - std::exp(-3.2f * since);
            const SDL_FPoint centre = camera.ToScreen(top_x, top_y);
            const float flash = std::exp(-5.f * since);
            flashes.add(centre.x, centre.y, 520 * size, 520 * size, SDL_FColor{first.r, first.g, first.b, dark * (0.60f * flash + 0.14f * fade)});
            constexpr int SPARKS = 96;
            for (std::uint32_t i = 0; i < SPARKS; ++i) {
                // on a ball, seen from the side
                const float up = 1 - 2 * ((float)i + 0.5f) / SPARKS;
                const float around = (float)i * 2.39996f;
                const float speed = wide * (0.88f + 0.12f * random(shot + 50 + i));
                const float flat = std::sqrt(1 - up * up) * std::cos(around);
                const SDL_FColor& color = i % 3 ? first : second;
                const float twinkle = since > 1.0f ? 0.55f + 0.45f * std::sin(time * 24.f + (float)i * 5) : 1.f;
                // with a short tail
                for (int k = 0; k < 4; ++k) {
                    const float before = std::max(0.f, since - 0.055f * (float)k);
                    const float out = k ? 1 - std::exp(-3.2f * before) : open;
                    const SDL_FPoint p = camera.ToScreen(top_x + flat * speed * out, top_y - up * speed * out + 46 * before * before);
                    const float half = (17.f - 3.f * (float)k) * size;
                    const float white = 0.25f + 0.55f * smooth(0.35f, 0.f, since);
                    sparks.add(p.x, p.y, half, half, SDL_FColor{mix(color.r, 1, white), mix(color.g, 1, white), mix(color.b, 1, white), dark * fade * twinkle * (1 - 0.24f * (float)k)});
                }
            }
        }
    }
    flashes.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_ADD);
    sparks.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_ADD);
}

void cTownLife::draw_fireflies(const cTownCamera& camera, float time) {
    sSprites flies;
    const float half = 5.f * std::max(camera.zoom(), 0.6f);
    for (std::uint32_t i = 0; i < 260; ++i) {
        const float shine = std::sin(time * 1.7f + (float)i * 1.7f);
        if (shine <= 0) continue;
        const SDL_FPoint p = camera.ToScreen(m_Width * random(i * 3 + 7) + 50 * std::sin(time * 0.5f + (float)i),
                                             m_Height * random(i * 3 + 8) + 30 * std::cos(time * 0.7f + (float)i * 2));
        flies.add(p.x, p.y, half, half, SDL_FColor{0.8f, 1.f, 0.35f, 0.9f * shine * m_Weather.night});
    }
    flies.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_ADD);
}

void cTownLife::draw_rain(const SDL_Rect& vp, float time) {
    sSprites drops;
    const float scale = (float)vp.h / 1000.f;
    const int count = (int)(760 * m_Weather.rain * (float)vp.w / (float)std::max(1, vp.h) / 1.78f);
    const float bright = mix(1.f, 0.55f, m_Weather.night);
    for (int i = 0; i < count; ++i) {
        const auto n = (std::uint32_t)i;
        const float near = random(n * 4);
        const float turn = time * (0.5f + 0.4f * near) + random(n * 4 + 1);
        // each fall is at another place
        const float x = random(n * 4 + 2 + 7919u * (std::uint32_t)std::floor(turn)) * 1.25f - 0.05f;
        const float y = fraction(turn) * 1.15f - 0.08f;
        const float half_h = (12 + 18 * near) * scale;
        drops.add((float)vp.x + x * (float)vp.w - y * 0.16f * (float)vp.h, (float)vp.y + y * (float)vp.h,
                  (1.1f + 0.9f * near) * std::max(scale, 0.8f), half_h,
                  SDL_FColor{0.78f * bright, 0.86f * bright, 1.f * bright, 0.34f + 0.34f * near}, half_h * 0.16f);
    }
    drops.draw(m_Renderer, m_Drop.get(), SDL_BLENDMODE_BLEND);
}

void cTownLife::draw_snowfall(const SDL_Rect& vp, float time) {
    sSprites flakes;
    const float scale = (float)vp.h / 1000.f;
    const int count = (int)(520 * m_Weather.snowfall * (float)vp.w / (float)std::max(1, vp.h) / 1.78f);
    const float bright = mix(1.f, 0.7f, m_Weather.night);
    for (int i = 0; i < count; ++i) {
        const auto n = (std::uint32_t)i;
        const float near = random(n * 4 + 3);
        const float turn = time * (0.05f + 0.07f * near) + random(n * 4 + 1);
        const float x = random(n * 4 + 2 + 7919u * (std::uint32_t)std::floor(turn)) * 1.1f +
                        0.012f * std::sin(time * 0.9f + (float)i) - 0.1f * fraction(turn);
        const float half = (1.6f + 3.6f * near * near) * std::max(scale, 0.7f);
        flakes.add((float)vp.x + x * (float)vp.w, (float)vp.y + (fraction(turn) * 1.06f - 0.03f) * (float)vp.h, half, half,
                   SDL_FColor{bright, bright, bright, 0.55f + 0.4f * near});
    }
    flakes.draw(m_Renderer, m_Disc.get(), SDL_BLENDMODE_BLEND);
}
