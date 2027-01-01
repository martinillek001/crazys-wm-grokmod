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

#include "interface/cImageCache.h"
#include "interface/cSurface.h"
#include "interface/sColor.h"
#include "interface/CGraphics.h"
#include "CLog.h"
#include "ffmpeg.h"
#include "interface/AnimationTiming.h"
#include "interface/WebpAnimation.h"
#include <fstream>
#include <iterator>

#include <string>
#include <stdexcept>
#include <memory>
#include <cassert>
#include <utility>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

// hashing (https://www.boost.org/doc/libs/1_55_0/doc/html/hash/reference.html#boost.hash_combine)
std::size_t combine() { return 0; }

template<class T, class... Args>
std::size_t combine(const T& b, const Args&... args)
{
    std::size_t seed = combine(args...);
    return seed ^ std::hash<T>{}(b) + 0x9e3779b9 + (seed << 6u) + (seed >> 2u);
}


std::size_t std::hash<sImageCacheKey>::operator()(sImageCacheKey const& s) const noexcept
{
    return combine(s.file_name, s.transparency, s.width, s.height);
}

bool sImageCacheKey::operator==(const sImageCacheKey& o) const
{
    return std::tie(file_name, transparency, width, height) == std::tie(
            o.file_name, o.transparency, o.width, o.height);
}

cSurface cImageCache::CreateSurface(int width, int height, sColor color, bool transparent)
{
    std::string    fake_name = color.to_hex();
    sImageCacheKey key{fake_name, width, height, transparent};
    auto           lookup = m_SurfaceCache.find(key);
    if(lookup != m_SurfaceCache.end()) {
        // otherwise, return from cache
        m_ImageFoundCount++;
        return cSurface{lookup->second, m_GFX};
    }

    // CreateSDLSurface guarantees that sf is not nullptr, so we don't need to do any additional
    // checking here.
    auto sf = CreateSDLSurface(width, height, transparent);
    if(transparent)
        SDL_FillSurfaceRect(sf.get(), nullptr, SDL_MapSurfaceRGBA(sf.get(), color.r, color.g, color.b, SDL_ALPHA_TRANSPARENT));
    else
        SDL_FillSurfaceRect(sf.get(), nullptr, SDL_MapSurfaceRGB(sf.get(), color.r, color.g, color.b));

    return AddToCache(std::move(key), std::move(sf), std::move(fake_name));
}

cSurface cImageCache::LoadDefaultSize(std::string filename, bool transparent) {
    sImageCacheKey key{filename, -1, -1, transparent};
    auto lookup = m_SurfaceCache.find(key);
    if(lookup != m_SurfaceCache.end()) {
        // OK, we have found the original image in the cache
        return cSurface{lookup->second, m_GFX};
    } else {
        auto loaded = surface_ptr_t{IMG_Load(filename.c_str())};
        if (!loaded) {
            throw std::runtime_error("Could not load image '" + filename + "': " + SDL_GetError());
        }

        // convert everything to 32 bit pixel format
        if(SDL_BITSPERPIXEL(loaded->format) != 32) {
            loaded.reset(SDL_ConvertSurface(loaded.get(), SDL_PIXELFORMAT_ARGB8888));
        }
        ++m_ImageLoadCount;

        // set blend mode based on transparency
        SDL_SetSurfaceBlendMode(loaded.get(), transparent ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);

        return AddToCache(std::move(key), std::move(loaded), std::move(filename));
    }
}

namespace {
    void keep_ratio_rescaling(int width, int height, int& target_width, int& target_height, bool use_minimum=true) {
        double scale_x = (double) target_width / (double) width;
        double scale_y = (double) target_height / (double) height;
        double s = use_minimum ? std::min(scale_x, scale_y) : std::max(scale_x, scale_y);
        target_width = width * s;
        target_height = height * s;
    }

    struct sImageSize {
        int Width;
        int Height;
    };

    sImageSize ensure_minimum_dimensions(int width, int height, int min_width, int min_height, bool keep_ratio) {
        int target_width = width;
        int target_height = height;
        if(min_width > 0 && width < min_width) {
            target_width = min_width;
        }

        if(min_height > 0 && height < min_height) {
            target_height = min_height;
        }

        if(keep_ratio) {
            keep_ratio_rescaling(width, height, target_width, target_height, false);
        }

        return {target_width, target_height};
    }

    sImageSize ensure_maximum_dimensions(int width, int height, int max_width, int max_height, bool keep_ratio) {
        int target_width = width;
        int target_height = height;
        if(max_width > 0 && width > max_width) {
            target_width = max_width;
        }

        if(max_height > 0 && height > max_height) {
            target_height = max_height;
        }

        if(keep_ratio) {
            keep_ratio_rescaling(width, height, target_width, target_height, true);
        }

        return {target_width, target_height};
    }
}

cSurface cImageCache::LoadImage(std::string filename, sLoadImageParams params)
{
    auto def_image = LoadDefaultSize(filename, params.Transparency);
    auto& surface = def_image.RawSurface();

    // now, we need to check whether the original image is compatible with the size constraints
    // is it too small?
    sImageSize target = ensure_minimum_dimensions(surface->width(), surface->height(), params.MinWidth, params.MinHeight, params.KeepRatio);
    target = ensure_maximum_dimensions(target.Width, target.Height, params.MaxWidth, params.MaxHeight, params.KeepRatio);

    // If everything fits, we are done here and can return the surface as is
    if(surface->width() == target.Width && surface->height() == target.Height) {
        m_ImageFoundCount++;
        return std::move(def_image);
    }

    // otherwise, we can look up whether we already have the correctly sized image
    sImageCacheKey key{filename, target.Width, target.Height, params.Transparency};
    auto lookup = m_SurfaceCache.find(key);
    if(lookup != m_SurfaceCache.end()) {
        m_ImageFoundCount++;
        return cSurface{lookup->second, m_GFX};
    }

    // not cached, need to resize
    auto resized = RawResize(surface->surface(), target.Width, target.Height);

    // set blend mode based on transparency
    SDL_SetSurfaceBlendMode(resized.get(), params.Transparency ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);

    return AddToCache(std::move(key), std::move(resized), std::move(filename));
}

surface_ptr_t cImageCache::RawResize(SDL_Surface* source, int width, int height) {
    auto target = CreateSDLSurface(width, height, true);
    SDL_Rect inp{0, 0, source->w, source->h};
    SDL_Rect tgt{0, 0, target->w, target->h};
    if (source->format != target->format) {
        // First adapt pixel format, then scale
        auto intermed = CreateSDLSurface(source->w, source->h, true);
        if (!SDL_BlitSurface(source, &inp, intermed.get(), nullptr)) {
            g_LogFile.error("interface", "Could not adapt pixel format: ", SDL_GetError());
        };

        if (!SDL_BlitSurfaceScaled(intermed.get(), &inp, target.get(), &tgt, SDL_SCALEMODE_NEAREST)) {
            g_LogFile.error("interface", "Could not scale surface: ", SDL_GetError());
        }
    } else {
        // Scale directly
        if (!SDL_BlitSurfaceScaled(source, &inp, target.get(), &tgt, SDL_SCALEMODE_NEAREST)) {
            g_LogFile.error("interface", "Could not scale surface: ", SDL_GetError());
        }
    }
    SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
    SDL_GetSurfaceBlendMode(source, &mode);
    SDL_SetSurfaceBlendMode(target.get(), mode);
    m_ImageResizeCount++;
    return target;
}

surface_ptr_t cImageCache::ResizeImage(surface_ptr_t input, int width, int height, bool keep_ratio)
{
    if (width != input->w || height != input->h)
    {
        if(width  == -1) { width = input->w; }
        if(height == -1) { height = input->h; }
        if (keep_ratio)  {
            keep_ratio_rescaling(input->w, input->h, width, height);
        }

        return RawResize(input.get(), width, height);
    }

    return input;
}

cImageCache::~cImageCache()
{
    PrintStats();
}

void cImageCache::PrintStats() const
{
    g_LogFile.debug_table("interface", "ImageCache Stats",
            "Current", m_SurfaceCache.size(),
            "Loaded", m_ImageLoadCount,
            "Found", m_ImageFoundCount,
            "Resized", m_ImageResizeCount,
            "Created", m_ImageCreateCount,
            "Culled", m_ImageCullCount
            );
}

void cImageCache::Cull()
{
    std::size_t freeable_size = 0;
    std::size_t total = 0;
    for(auto& entry : m_SurfaceCache) {
        if(entry.second.use_count() == 1) {
            freeable_size += entry.second->bytes();
        }
        total += entry.second->bytes();
    }

    // if we cannot free more than 50MB, leave stuff in cache.
    if(freeable_size < 1024*1024*50)
        return;

    g_LogFile.info("interface", "Culling ", freeable_size / 1024 / 1024, "MB of ", total / 1024 / 1024);

    // TODO keep some cullable surfaces in cache based on usage
    for(auto entry = m_SurfaceCache.begin(); entry != m_SurfaceCache.end();) {
        if(entry->second.use_count() == 1) {
            entry = m_SurfaceCache.erase(entry);
            m_ImageCullCount++;
        } else {
            ++entry;
        }
    }
}

cSurface cImageCache::AddToCache(sImageCacheKey key, surface_ptr_t surface, std::string name)
{
    auto cached = std::make_shared<cCachedSurface>(std::move(surface), std::move(name));

    if(m_AddedSize > 10'000'000) {
        Cull();
        m_AddedSize = 0;
    }
    m_AddedSize += cached->bytes();
    m_SurfaceCache.emplace(std::move(key), cached);
    return cSurface(std::move(cached), m_GFX);
}

surface_ptr_t cImageCache::CreateSDLSurface(int width, int height, bool transparent)
{
    assert(width > 0);
    assert(height > 0);
    if(width <= 0 || height <= 0) {
        throw std::logic_error("Invalid size specified for SDLSurface");
    }
    m_ImageCreateCount++;
    auto sf = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA8888);
    if(!sf) {
        throw std::runtime_error("Could not create SDL surface");
    }
    if(transparent) {
        SDL_SetSurfaceBlendMode(sf, SDL_BLENDMODE_BLEND);
    }
    return surface_ptr_t{sf};
}

surface_ptr_t cImageCache::CloneSDLSurface(SDL_Surface * sf)
{
    m_ImageCreateCount++;
    return surface_ptr_t{SDL_DuplicateSurface(sf)};
}

cSurface cImageCache::FillRect(const cSurface& source, SDL_Rect area, sColor color)
{
    surface_ptr_t surface;
    const auto& raw = *source.RawSurface();
    // make a copy of the old surface
    auto target = CloneSDLSurface(raw.surface());
    // draw the rect
    SDL_FillSurfaceRect(target.get(), &area, SDL_MapSurfaceRGB(target.get(), color.r, color.g, color.b));

    // and create a new cache entry
    std::stringstream name;
    name << "CustomSurface#";
    name << m_ImageCreateCount;
    name << "@FillRect";
    return AddToCache(sImageCacheKey{std::move(name.str()), (int)raw.width(), (int)raw.height(), false}, std::move(target), source.GetFileName());
}

cSurface cImageCache::BlitSurface(const cSurface& target, SDL_Rect* target_area, const cSurface& source, SDL_Rect* src_area)
{
    surface_ptr_t surface;
    const auto& raw = *target.RawSurface();
    // make a copy of the old surface
    auto new_surface = CloneSDLSurface(raw.surface());
    // blit the other surface
    SDL_BlitSurface(source.RawSurface()->surface(), src_area, new_surface.get(), target_area);
    auto ccs =  std::make_shared<cCachedSurface>(std::move(new_surface), target.GetFileName());
    return cSurface(std::move(ccs), m_GFX);
}

struct sFrameData {
    unsigned char* Data;
    int Wrap;
    int Width;
    int Height;
    long Time;
};

// https://github.com/FFmpeg/FFmpeg/blob/master/doc/examples/decode_video.c
// https://ffmpeg.org/doxygen/trunk/group__lavc__core.html#gae80afec6f26df6607eaacf39b561c315

class sConverter {
public:
    sConverter(int src_w, int src_h, AVPixelFormat src_fmt, int dst_w, int dst_h, AVPixelFormat dst_fmt) :
            m_Context(sws_getContext(src_w, src_h, src_fmt,
                                     dst_w, dst_h, dst_fmt,
                                     SWS_BILINEAR | SWS_ACCURATE_RND, nullptr, nullptr, nullptr)) {
        if (!m_Context) {
            g_LogFile.error("ffmpeg", "Impossible to create scale context for the conversion fmt: ",
                            ffmpeg::pixel_format_name(src_fmt), " s: ", src_w, "x", src_h, " ->  fmt: ",
                            ffmpeg::pixel_format_name(dst_fmt), " s: ", dst_w, "x", dst_h);
        }
    }
    ~sConverter() {
        sws_freeContext(m_Context);
    }

    void scale(const AVFrame* src, ffmpeg::sImageBuffer& target) {
        sws_scale(m_Context, src->data, src->linesize, 0, src->height, target.Data, target.Linesize);
    }

    /// scale a single plane (e.g. RGBA) image
    void scale(const std::uint8_t* src, int linesize, int height, ffmpeg::sImageBuffer& target) {
        const std::uint8_t* data[4] = {src, nullptr, nullptr, nullptr};
        int lines[4] = {linesize, 0, 0, 0};
        sws_scale(m_Context, data, lines, 0, height, target.Data, target.Linesize);
    }
private:
    SwsContext* m_Context;
};

/// Decodes all frames of the movie and calls 'callback' with each of them. 'nominal_step_ms' is set to the nominal
/// duration of a single frame in ms (not rounded), or to 0 if the file does not tell us.
template<class F>
void ReadMovie(std::string& file_name, sLoadImageParams params, double& nominal_step_ms, F&& callback) {
    auto format = ffmpeg::open_format(file_name.c_str());
    find_stream_info(format);

    // since FFmpeg 5 (libavcodec 59) av_find_best_stream returns a const AVCodec
#if LIBAVCODEC_VERSION_MAJOR >= 59
    const AVCodec* dec = nullptr;
#else
    AVCodec* dec = nullptr;
#endif
    int stream_index = av_find_best_stream(format.get(), AVMEDIA_TYPE_VIDEO, -1, -1, &dec, 0);
    if (stream_index < 0) {
        throw std::runtime_error("Could not find video stream");
    }

    auto ctx = ffmpeg::alloc_context(dec);
    auto stream = format->streams[stream_index];
    load_parameters(ctx, stream->codecpar);
    open(ctx, dec);

    // how long does a frame last? Needed for the last frame, which has no successor to tell us.
    AVRational frame_rate = stream->avg_frame_rate.num > 0 ? stream->avg_frame_rate : stream->r_frame_rate;
    nominal_step_ms = (frame_rate.num > 0 && frame_rate.den > 0) ? 1000.0 * frame_rate.den / frame_rate.num : 0.0;

    // av_init_packet and packets on the stack are deprecated; av_packet_alloc exists in all FFmpeg versions we use.
    std::unique_ptr<AVPacket, void(*)(AVPacket*)> packet(av_packet_alloc(), [](AVPacket* p) { av_packet_free(&p); });
    if(!packet) {
        throw std::runtime_error("Could not allocate packet");
    }
    AVPacket* pkt = packet.get();

    sImageSize target = ensure_minimum_dimensions(ctx->width, ctx->height, params.MinWidth, params.MinHeight, params.KeepRatio);
    target = ensure_maximum_dimensions(target.Width, target.Height, params.MaxWidth, params.MaxHeight, params.KeepRatio);

    keep_ratio_rescaling(ctx->width, ctx->height, target.Width, target.Height);

    AVPixelFormat src_fmt = ctx->pix_fmt;
    if(src_fmt == AV_PIX_FMT_NONE) {
        g_LogFile.template warning("ffmpeg", "Pixel format not set for file ", file_name, ", cannot load it.");
        return;
    }
    sConverter converter{ctx->width, ctx->height, src_fmt,
                         target.Width, target.Height, AV_PIX_FMT_RGBA};

    ffmpeg::sImageBuffer converted(target.Width, target.Height, AV_PIX_FMT_RGBA);
    auto converter_callback = [&](ffmpeg::Frame& frame) {

        converter.scale(frame.get(), converted);
        sFrameData data{converted.Data[0], converted.Linesize[0],
                        target.Width, target.Height,
                        animation::timestamp_to_ms(frame->best_effort_timestamp, AV_NOPTS_VALUE,
                                                   stream->time_base.num, stream->time_base.den)};
        callback(data);
    };

    auto frame = ffmpeg::alloc_frame();
    while (av_read_frame(format.get(), pkt) >= 0) {
        // check if the packet belongs to a stream we are interested in, otherwise
        // skip it
        if (pkt->stream_index == stream_index) {
            decode_packet(ctx, frame, pkt, converter_callback);
        }
        av_packet_unref(pkt);
    }
    decode_packet(ctx, frame, nullptr, converter_callback);
}

/// Reads the whole file. Returns an empty vector if it cannot be read.
static std::vector<std::uint8_t> read_whole_file(const std::string& file_name) {
    std::ifstream file(file_name, std::ios::binary);
    if(!file)
        return {};
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// Reads at most 'max_bytes' from the start of the file (fewer if the file is shorter).
static std::vector<std::uint8_t> read_file_header(const std::string& file_name, std::size_t max_bytes) {
    std::ifstream file(file_name, std::ios::binary);
    if(!file)
        return {};
    std::vector<std::uint8_t> data(max_bytes);
    file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(max_bytes));
    data.resize(static_cast<std::size_t>(file.gcount()));
    return data;
}

/// Like ReadMovie, but for animated WebP files, which ffmpeg cannot decode.
template<class F>
void ReadWebpAnimation(const std::vector<std::uint8_t>& file_data, sLoadImageParams params, int& last_frame_delay,
                       int& loop_count, F&& callback) {
    auto animation = webp::decode(file_data.data(), file_data.size());
    if(animation.Frames.empty() || animation.Width <= 0 || animation.Height <= 0) {
        throw std::runtime_error("WebP animation does not contain any frames");
    }

    std::vector<long> end_times;
    for(const auto& frame : animation.Frames) {
        end_times.push_back(frame.EndTimeMs);
    }
    auto start_times = webp::start_times(end_times);
    last_frame_delay = webp::last_frame_duration(end_times);
    loop_count = animation.LoopCount;

    sImageSize target = ensure_minimum_dimensions(animation.Width, animation.Height, params.MinWidth, params.MinHeight, params.KeepRatio);
    target = ensure_maximum_dimensions(target.Width, target.Height, params.MaxWidth, params.MaxHeight, params.KeepRatio);
    keep_ratio_rescaling(animation.Width, animation.Height, target.Width, target.Height);

    sConverter converter{animation.Width, animation.Height, AV_PIX_FMT_RGBA,
                         target.Width, target.Height, AV_PIX_FMT_RGBA};
    ffmpeg::sImageBuffer converted(target.Width, target.Height, AV_PIX_FMT_RGBA);
    for(std::size_t i = 0; i < animation.Frames.size(); ++i) {
        converter.scale(animation.Frames[i].RGBA.data(), animation.Width * 4, animation.Height, converted);
        sFrameData data{converted.Data[0], converted.Linesize[0], target.Width, target.Height, start_times[i]};
        callback(data);
    }
}

cAnimatedSurface cImageCache::LoadFfmpeg(std::string movie, sLoadImageParams params) {
    std::vector<sAnimationFrame> surfaces;
    auto start = std::chrono::steady_clock::now();
    // the surfaces of all frames, and the times at which they start. The delays are calculated when all are known.
    std::vector<cSurface> frame_surfaces;
    std::vector<long> frame_times;
    int frame_num = 0;

    auto frame_handler = [&](const sFrameData& frame) {
        std::stringstream name;

        // create SDL surface from image data
        m_ImageCreateCount++;
        // this does not create a copy of the data!
        auto sf = SDL_CreateSurfaceFrom(frame.Width, frame.Height, SDL_PIXELFORMAT_RGBA32, frame.Data, frame.Wrap);
        if(!sf) {
            throw std::runtime_error("Could not create SDL surface");
        }
        // but this does
        auto surface_ptr = surface_ptr_t(SDL_ConvertSurface(sf, SDL_PIXELFORMAT_ARGB8888));
        SDL_SetSurfaceBlendMode(surface_ptr.get(), SDL_BLENDMODE_BLEND);
        SDL_DestroySurface(sf);

        name << movie << "@" << frame_num;
        auto surface = AddToCache(sImageCacheKey{std::move(name.str()), frame.Width, frame.Height, false},
                                  std::move(surface_ptr), movie);
        frame_surfaces.push_back(std::move(surface));
        frame_times.push_back(frame.Time);
        ++frame_num;
    };
    int last_frame_delay = 0;
    double nominal_step_ms = 0.0;
    bool is_video = false;
    int loop_count = 0;     // 0 is forever; only animated WebP files tell us how often to play them
    try {
        // FFmpeg cannot read animated WebP files
        std::vector<std::uint8_t> file_data;
        bool use_webp = false;
        if(webp::is_supported()) {
            // Only the header is needed to decide whether this is an animated WebP file (RIFF header + VP8X chunk
            // are 30 bytes). Reading the whole file here meant loading every video completely into memory once
            // more, just to find out that it is not a WebP file.
            auto header = read_file_header(movie, 4096);
            use_webp = webp::is_animated(header.data(), header.size());
            if(use_webp) {
                file_data = read_whole_file(movie);
            }
        }
        if(use_webp) {
            ReadWebpAnimation(file_data, params, last_frame_delay, loop_count, frame_handler);
        } else {
            is_video = true;
            ReadMovie(movie, params, nominal_step_ms, frame_handler);
        }
    } catch (std::exception& error) {
        g_LogFile.error("ffmpeg", "Error when trying to load image/video from '", movie, "': ", error.what());
        return {};
    }

    // A frame is shown until the next one starts, i.e. its delay is the time to the *next* frame. (Using the time since
    // the previous frame gave every frame the duration of its predecessor, and the first one no duration at all.)
    // For videos, the delays are calculated from the timeline of the video (see calc_video_frame_delays).
    auto delays = is_video ? animation::calc_video_frame_delays(frame_times, nominal_step_ms)
                           : animation::calc_frame_delays(frame_times, last_frame_delay);
    for(std::size_t i = 0; i < frame_surfaces.size(); ++i) {
        surfaces.push_back({std::move(frame_surfaces[i]), delays[i]});
    }

    long dur = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    g_LogFile.info("ffmpeg", "Loaded ", movie, " with ", surfaces.size(), " frames in ", dur, "ms");
    return cAnimatedSurface{std::move(movie), std::move(surfaces), loop_count};
}
#include <iostream>
cSurface cImageCache::CreateTextSurface(TTF_Font* font, std::string text, sColor color, bool antialias)
{
    assert(font);
    // the face names keep texts in different fonts of the same height apart
    const char* family = TTF_GetFontFamilyName(font);
    const char* style = TTF_GetFontStyleName(font);
    std::string id = text + color.to_hex() + std::to_string(TTF_GetFontStyle(font)) +
                     (family ? family : "") + (style ? style : "");
    sImageCacheKey key{id, -1, TTF_GetFontHeight(font), antialias};
    auto           lookup = m_SurfaceCache.find(key);
    if(lookup != m_SurfaceCache.end()) {
        // otherwise, return from cache
        m_ImageFoundCount++;
        return cSurface{lookup->second, m_GFX};
    }

    auto sdlColor = SDL_Color{color.r, color.g, color.b, 255};
    auto new_image = antialias ? TTF_RenderText_Blended(font, text.c_str(), text.size(), sdlColor)
                               : TTF_RenderText_Solid(font, text.c_str(), text.size(), sdlColor);
    if(new_image)
        return AddToCache(std::move(key), surface_ptr_t{new_image}, std::move(text));
    else
        return cSurface();
}

cImageCache::cImageCache(CGraphics* gfx) : m_GFX(gfx) {
}

void SDLDeleter::operator()(SDL_Surface * surface) const {
    SDL_DestroySurface(surface);
}

void SDLDeleter::operator()(SDL_Texture* texture) const {
    SDL_DestroyTexture(texture);
}


std::size_t cCachedSurface::width() const
{
    return surface()->w;
}

std::size_t cCachedSurface::height() const
{
    return surface()->h;
}

cCachedSurface::cCachedSurface(surface_ptr_t surface, std::string name) :
    m_Name(std::move(name)),
    m_Surface(std::move(surface))
{

}

size_t cCachedSurface::bytes() const
{
    return m_Surface->w * m_Surface->h * SDL_BYTESPERPIXEL(m_Surface->format);
}

SDL_Surface* cCachedSurface::surface() const
{
    return m_Surface.get();
}

namespace {
    /// SDL 3.4 keeps the static textures of its software renderer run-length encoded, and one that is drawn in its own
    /// size, scaled and cut off by a clip rectangle can lose its pixels: from then on, nothing is drawn at all.
    /// Streaming textures are kept as they are. The software renderer is used where there is no graphics card, and in the tests.
    SDL_Texture* create_software_texture(SDL_Renderer* renderer, SDL_Surface* surface) {
        surface_ptr_t pixels{SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888)};
        if(!pixels) return nullptr;
        SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                                 pixels->w, pixels->h);
        if(!texture) return nullptr;
        SDL_UpdateTexture(texture, nullptr, pixels->pixels, pixels->pitch);
        SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
        SDL_GetSurfaceBlendMode(surface, &mode);
        SDL_SetTextureBlendMode(texture, mode);
        return texture;
    }
}

SDL_Texture* cCachedSurface::texture(SDL_Renderer* renderer) const {
    if(!m_Texture) {
        const char* name = SDL_GetRendererName(renderer);
        const bool software = name && std::string(name) == SDL_SOFTWARE_RENDERER;
        const_cast<texture_ptr_t&>(m_Texture).reset(software ? create_software_texture(renderer, m_Surface.get())
                                                             : SDL_CreateTextureFromSurface(renderer, m_Surface.get()));
    }
    return m_Texture.get();
}
