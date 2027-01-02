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

#include "interface/cRmlUi.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "CLog.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>
#include <RmlUi/Core.h>
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

namespace {
    bool g_Animated = true;
    const std::string PICTURE = "picture-";

    struct sSurfaceDeleter { void operator()(SDL_Surface* s) const { SDL_DestroySurface(s); } };
    using surface_t = std::unique_ptr<SDL_Surface, sSurfaceDeleter>;

    surface_t load_rgba(const std::string& file) {
        surface_t loaded{IMG_Load(file.c_str())};
        if(loaded && loaded->format != SDL_PIXELFORMAT_RGBA32) {
            loaded.reset(SDL_ConvertSurface(loaded.get(), SDL_PIXELFORMAT_RGBA32));
        }
        if(loaded) SDL_SetSurfaceBlendMode(loaded.get(), SDL_BLENDMODE_NONE);
        return loaded;
    }

    /// Cuts the picture to the shape of width x height and scales it to that size. Of a tall picture the upper part is
    /// kept, since that is where the face is.
    surface_t fill(surface_t image, int width, int height) {
        const double scale = std::max(width / double(image->w), height / double(image->h));
        SDL_Rect part;
        part.w = std::clamp(int(std::lround(width / scale)), 1, image->w);
        part.h = std::clamp(int(std::lround(height / scale)), 1, image->h);
        part.x = (image->w - part.w) / 2;
        part.y = (image->h - part.h) / 8;
        // halved as often as possible first, so that every pixel of a large picture counts
        while(part.w >= 2 * width && part.h >= 2 * height) {
            surface_t half{SDL_CreateSurface(part.w / 2, part.h / 2, SDL_PIXELFORMAT_RGBA32)};
            if(!half) return nullptr;
            SDL_BlitSurfaceScaled(image.get(), &part, half.get(), nullptr, SDL_SCALEMODE_LINEAR);
            SDL_SetSurfaceBlendMode(half.get(), SDL_BLENDMODE_NONE);
            part = {0, 0, half->w, half->h};
            image = std::move(half);
        }
        surface_t result{SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32)};
        if(result) SDL_BlitSurfaceScaled(image.get(), &part, result.get(), nullptr, SDL_SCALEMODE_LINEAR);
        return result;
    }

    class cSystem : public Rml::SystemInterface {
    public:
        double GetElapsedTime() override { return SDL_GetTicks() / 1000.0; }
        bool LogMessage(Rml::Log::Type type, const Rml::String& message) override {
            switch(type) {
                case Rml::Log::LT_ERROR:
                case Rml::Log::LT_ASSERT:  g_LogFile.error("rmlui", message); break;
                case Rml::Log::LT_WARNING: g_LogFile.warning("rmlui", message); break;
                default:                   g_LogFile.debug("rmlui", message); break;
            }
            return true;
        }
        void SetClipboardText(const Rml::String& text) override { SDL_SetClipboardText(text.c_str()); }
        void GetClipboardText(Rml::String& text) override {
            char* clipboard = SDL_GetClipboardText();
            text = clipboard ? clipboard : "";
            SDL_free(clipboard);
        }
    };

    class cRender : public Rml::RenderInterface {
    public:
        explicit cRender(SDL_Renderer* renderer) : m_Renderer(renderer) {}

        Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) override {
            auto geometry = new sGeometry;
            geometry->vertices.reserve(vertices.size());
            for(const auto& v : vertices) {
                geometry->vertices.push_back({{v.position.x, v.position.y},
                                              {v.colour.red / 255.f, v.colour.green / 255.f, v.colour.blue / 255.f, v.colour.alpha / 255.f},
                                              {v.tex_coord.x, v.tex_coord.y}});
            }
            geometry->indices.assign(indices.begin(), indices.end());
            return reinterpret_cast<Rml::CompiledGeometryHandle>(geometry);
        }

        void ReleaseGeometry(Rml::CompiledGeometryHandle handle) override { delete reinterpret_cast<sGeometry*>(handle); }

        void RenderGeometry(Rml::CompiledGeometryHandle handle, Rml::Vector2f translation, Rml::TextureHandle texture) override {
            auto& geometry = *reinterpret_cast<sGeometry*>(handle);
            const Rml::Vector2f move = translation - geometry.offset;
            if(move.x != 0.f || move.y != 0.f) {
                for(auto& v : geometry.vertices) {
                    v.position.x += move.x;
                    v.position.y += move.y;
                }
                geometry.offset = translation;
            }
            SDL_RenderGeometry(m_Renderer, reinterpret_cast<SDL_Texture*>(texture), geometry.vertices.data(),
                               int(geometry.vertices.size()), geometry.indices.data(), int(geometry.indices.size()));
        }

        Rml::TextureHandle LoadTexture(Rml::Vector2i& size, const Rml::String& source) override {
            surface_t image;
            // pictures of the game are in no folder; RmlUi puts the one of the document before their name
            const auto picture = m_Pictures.find(source.substr(source.find_last_of('/') + 1));
            if(picture != m_Pictures.end()) {
                picture->second.source = source;
                image = std::move(picture->second.image);
            } else {
                // what is dragged is drawn in a document without a folder, so "../../Themes" becomes "Themes" there
                image = load_rgba(source.rfind("Themes/", 0) == 0 ? "./Resources/" + source : source);
            }
            if(!image) return {};
            // RmlUi works with colours that are multiplied with their alpha
            SDL_PremultiplySurfaceAlpha(image.get(), false);
            size = {image->w, image->h};
            return make_texture(static_cast<const Rml::byte*>(image->pixels), image->pitch, size);
        }

        Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> pixels, Rml::Vector2i size) override {
            return make_texture(pixels.data(), size.x * 4, size);
        }

        void ReleaseTexture(Rml::TextureHandle texture) override { SDL_DestroyTexture(reinterpret_cast<SDL_Texture*>(texture)); }

        void EnableScissorRegion(bool enable) override {
            m_Clipping = enable;
            SDL_SetRenderClipRect(m_Renderer, enable ? &m_Clip : nullptr);
        }

        void SetScissorRegion(Rml::Rectanglei region) override {
            m_Clip = {region.Left(), region.Top(), region.Width(), region.Height()};
            if(m_Clipping) SDL_SetRenderClipRect(m_Renderer, &m_Clip);
        }

        struct sPicture {
            surface_t image;        // until RmlUi asks for it
            std::string source;     // what RmlUi calls it
        };
        std::map<std::string, sPicture> m_Pictures;
    private:
        struct sGeometry {
            std::vector<SDL_Vertex> vertices;
            std::vector<int> indices;
            Rml::Vector2f offset{0.f, 0.f};     // where the vertices have been moved to
        };

        Rml::TextureHandle make_texture(const Rml::byte* pixels, int pitch, Rml::Vector2i size) {
            // streaming, because SDL's software renderer may compress the pixels of other textures and then loses some
            SDL_Texture* texture = SDL_CreateTexture(m_Renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, size.x, size.y);
            if(!texture) {
                g_LogFile.error("rmlui", "Could not create a texture: ", SDL_GetError());
                return {};
            }
            SDL_UpdateTexture(texture, nullptr, pixels, pitch);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
            return reinterpret_cast<Rml::TextureHandle>(texture);
        }

        SDL_Renderer* m_Renderer;
        SDL_Rect m_Clip{};
        bool m_Clipping = false;
    };
}

struct cRmlUi::sImpl {
    sImpl(CGraphics& graphics, float ui_scale) : gfx(graphics), scale(ui_scale), render(graphics.GetRenderer()) {}
    CGraphics& gfx;
    float scale;
    cSystem system;
    cRender render;
    int num_contexts = 0;
    int num_pictures = 0;
};

cRmlUi::cRmlUi(CGraphics& gfx, const cTheme& theme) : m_Impl(std::make_unique<sImpl>(gfx, theme.ui_scale())) {
    Rml::SetSystemInterface(&m_Impl->system);
    Rml::SetRenderInterface(&m_Impl->render);
    Rml::Initialise();
    // the style sheet calls them "text" and "heading", so that the fonts are those of the theme
    auto load = [](const std::string& font, const char* family, Rml::Style::FontWeight weight) {
        if(!Rml::LoadFontFace(font, family, Rml::Style::FontStyle::Normal, weight)) {
            g_LogFile.error("rmlui", "Could not load the font ", font);
        }
    };
    load(theme.ui_font(EFontWeight::REGULAR), "text", Rml::Style::FontWeight::Normal);
    load(theme.ui_font(EFontWeight::SEMIBOLD), "text", static_cast<Rml::Style::FontWeight>(600));
    load(theme.heading_font(), "heading", Rml::Style::FontWeight::Normal);
}

cRmlUi::~cRmlUi() {
    Rml::Shutdown();
}

std::string cRmlUi::file(const std::string& name) {
    return "Resources/Interface/Rml/" + name;
}

Rml::Context* cRmlUi::CreateContext() {
    auto context = Rml::CreateContext("window-" + std::to_string(++m_Impl->num_contexts),
                                      {m_Impl->gfx.GetWidth(), m_Impl->gfx.GetHeight()});
    if(!context) throw std::runtime_error("RmlUi could not create a window");
    context->SetDensityIndependentPixelRatio(m_Impl->scale);
    // the wheel scrolls at once, like everywhere else in the game
    context->SetDefaultScrollBehavior(Rml::ScrollBehavior::Instant, 1.f);
    return context;
}

void cRmlUi::RemoveContext(Rml::Context* context) {
    if(context) Rml::RemoveContext(context->GetName());
}

void cRmlUi::Draw(Rml::Context& context) {
    SDL_Renderer* renderer = m_Impl->gfx.GetRenderer();
    context.Update();
    // plain colours, which have no texture, are blended as the renderer says
    SDL_BlendMode before = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &before);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    context.Render();
    SDL_SetRenderDrawBlendMode(renderer, before);
    SDL_SetRenderClipRect(renderer, nullptr);
}

std::string cRmlUi::AddPicture(const std::string& file, int width, int height) {
    surface_t image = load_rgba(file);
    if(image) image = fill(std::move(image), width, height);
    if(!image) {
        g_LogFile.warning("rmlui", "Could not show the picture '", file, "': ", SDL_GetError());
        return {};
    }
    std::string name = PICTURE + std::to_string(++m_Impl->num_pictures);
    m_Impl->render.m_Pictures[name].image = std::move(image);
    return name;
}

void cRmlUi::RemovePicture(const std::string& name) {
    const auto picture = m_Impl->render.m_Pictures.find(name);
    if(picture == m_Impl->render.m_Pictures.end()) return;
    if(!picture->second.source.empty()) Rml::ReleaseTexture(picture->second.source);
    m_Impl->render.m_Pictures.erase(picture);
}

int cRmlUi::key_identifier(const sKeyPress& key) {
    using namespace Rml::Input;
    if(key.sym >= SDLK_A && key.sym <= SDLK_Z) return KI_A + int(key.sym - SDLK_A);
    switch(key.sym) {
        case SDLK_LEFT:      return KI_LEFT;
        case SDLK_RIGHT:     return KI_RIGHT;
        case SDLK_UP:        return KI_UP;
        case SDLK_DOWN:      return KI_DOWN;
        case SDLK_HOME:      return KI_HOME;
        case SDLK_END:       return KI_END;
        case SDLK_BACKSPACE: return KI_BACK;
        case SDLK_DELETE:    return KI_DELETE;
        case SDLK_INSERT:    return KI_INSERT;
        default:             return KI_UNKNOWN;
    }
}

int cRmlUi::key_modifiers(const sKeyPress& key) {
    int result = 0;
    if(key.mod & SDL_KMOD_CTRL) result |= Rml::Input::KM_CTRL;
    if(key.mod & SDL_KMOD_SHIFT) result |= Rml::Input::KM_SHIFT;
    if(key.mod & SDL_KMOD_ALT) result |= Rml::Input::KM_ALT;
    return result;
}

void cRmlUi::set_animated(bool animated) { g_Animated = animated; }
bool cRmlUi::is_animated() { return g_Animated; }
