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

#include "cTownMap.h"
#include "cTownLife.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_surface.h>
#include <tinyxml2.h>
#include "CLog.h"
#include "xml/util.h"
#include "interface/CGraphics.h"
#include "interface/cImageCache.h"
#include "interface/cNineSlice.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"

namespace {
    // sizes in kit layout pixels (1920 x 1080)
    constexpr int CARD_W = 360;
    constexpr int CARD_PAD = 20;
    constexpr int CARD_GAP = 18;            // between the building and the card
    constexpr int EDGE = 12;                // space to the edges of the map
    constexpr int MEDALLION = 48;
    constexpr int CARD_MEDALLION = 52;
    constexpr int PLATE_H = 28;
    constexpr int PLATE_PAD = 12;
    constexpr int PLATE_ICON = 16;
    constexpr int PLATE_TEXT_MAX = 190;
    constexpr int CAPTION_H = 18;           // the name under a medallion
    constexpr int CAPTION_PAD = 7;
    constexpr int CAPTION_TEXT_MAX = 130;
    constexpr int TAG_H = 24;
    constexpr int LEGEND_SIDE = 290;        // kept free on each side of the bar at the bottom, for the buttons there
    constexpr int BADGE = 24;
    constexpr int BUTTON_H = 40;
    constexpr int DESCRIPTION_LINES = 4;
    constexpr int NOTE_LINES = 4;           // for each of the two notes of a building for sale,
    constexpr int OWN_NOTE_LINES = 7;       // and for the only one of a building of the player
    constexpr int MASK_STEP = 2;            // the hit mask has one point per 2 x 2 pixels of the sprite
    constexpr std::uint8_t OPAQUE = 250;    // the building itself; its baked shadow is far below this

    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor TEXT_300{0xB9, 0xAF, 0xC2};
    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor BG_900{0x14, 0x11, 0x1A};
    const sColor RULE{0x2E, 0x27, 0x36};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor WARNING{0xEE, 0x8A, 0x3C};
    const sColor WHITE{0xFF, 0xFF, 0xFF};

    struct sOverlayText {
        const char* label;      ///< on the bar
        const char* icon;
        const char* caption;    ///< under the bar while the overlay is shown
        const char* tooltip;
    };
    const sOverlayText OVERLAYS[TOWN_OVERLAY_COUNT] = {
            {"Names", nullptr, "",
             "Only the names of the buildings."},
            {"Profit", "profit", "Profit of your buildings last week",
             "What each of your buildings earned last week, after its costs. Red is a loss."},
            {"Filth", "filth", "Filth of your buildings \u00B7 orange from 50",
             "How dirty each of your buildings is. Customers and girls dislike filth; cleaners keep it down."},
            {"Security", "security", "Security of your buildings \u00B7 orange when too low",
             "How well each of your buildings is guarded. Orange: a brothel with girls and almost no security."},
            {"Girls", "girls", "Girls and rooms of your buildings",
             "How many girls live in each of your buildings, and how many rooms it has."},
            {"Districts", "flag", "Who holds most of the businesses of each district",
             "Each district in the colour of whoever holds most of its businesses: you, a rival, or nobody yet."},
    };

    /// Whether the overlay shows a number under the player's buildings.
    bool building_overlay(ETownOverlay overlay) {
        return overlay != ETownOverlay::NAMES && overlay != ETownOverlay::DISTRICTS;
    }

    /// Stage 6b: a polygon cut into triangles (ear clipping), as indices into it; any simple polygon, convex or not.
    std::vector<int> triangulate(const std::vector<SDL_FPoint>& polygon) {
        std::vector<int> result;
        const int n = (int)polygon.size();
        if (n < 3) return result;
        std::vector<int> left(n);
        for (int i = 0; i < n; ++i) left[i] = i;
        double area = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            area += (double)polygon[j].x * polygon[i].y - (double)polygon[i].x * polygon[j].y;
        }
        const double sign = area >= 0 ? 1 : -1;
        auto cross = [&](int a, int b, int c) {
            const SDL_FPoint &pa = polygon[a], &pb = polygon[b], &pc = polygon[c];
            return ((double)pb.x - pa.x) * ((double)pc.y - pa.y) - ((double)pb.y - pa.y) * ((double)pc.x - pa.x);
        };
        int guard = 0;
        while (left.size() > 3 && guard++ < 4 * n * n) {
            bool cut = false;
            const int m = (int)left.size();
            for (int i = 0; i < m && !cut; ++i) {
                const int a = left[(i + m - 1) % m], b = left[i], c = left[(i + 1) % m];
                if (cross(a, b, c) * sign <= 0) continue;     // a reflex corner is no ear
                bool empty = true;
                for (int k : left) {
                    if (k == a || k == b || k == c) continue;
                    if (cross(a, b, k) * sign >= 0 && cross(b, c, k) * sign >= 0 && cross(c, a, k) * sign >= 0) {
                        empty = false;
                        break;
                    }
                }
                if (!empty) continue;
                result.insert(result.end(), {a, b, c});
                left.erase(left.begin() + i);
                cut = true;
            }
            if (!cut) break;
        }
        if (left.size() == 3) result.insert(result.end(), {left[0], left[1], left[2]});
        return result;
    }

    /// Reads "x,y x,y ..." into points; false if a pair is broken.
    bool read_points(const char* text, std::vector<SDL_FPoint>& polygon) {
        std::istringstream points(text ? text : "");
        SDL_FPoint p{};
        char comma = 0;
        while (points >> p.x >> comma >> p.y) {
            if (comma != ',') return false;
            polygon.push_back(p);
        }
        return points.eof();
    }

    std::string thousands(long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        std::string result;
        for (std::size_t i = 0; i < digits.size(); ++i) {
            if (i > 0 && (digits.size() - i) % 3 == 0) result += ',';
            result += digits[i];
        }
        return value < 0 ? "-" + result : result;
    }

    const cTheme& theme() { return window_manager().GetTheme(); }
    int px(int value) { return theme().ui_px(value); }

    std::unique_ptr<cFont> make_font(const std::string& file, int size) {
        auto font = std::make_unique<cFont>(window_manager().GetGraphics().LoadFont(file, px(size)));
        font->SetColor(TEXT_100);
        return font;
    }

    ETownLotKind kind_from_string(const std::string& text) {
        if (text == "brothel") return ETownLotKind::BROTHEL;
        if (text == "ownable") return ETownLotKind::OWNABLE;
        if (text == "home") return ETownLotKind::HOME;
        if (text == "district") return ETownLotKind::DISTRICT;
        return ETownLotKind::SERVICE;
    }

    bool inside(const SDL_Rect& r, int x, int y) {
        return r.w > 0 && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    std::string lower_first(std::string text) {
        if (!text.empty()) text[0] = (char)std::tolower((unsigned char)text[0]);
        return text;
    }

    /// The extent of a convex polygon along the vertical line at x; false if the line misses it.
    bool vertical_extent(const std::vector<SDL_FPoint>& polygon, float x, float& lo, float& hi) {
        lo = std::numeric_limits<float>::max();
        hi = std::numeric_limits<float>::lowest();
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const SDL_FPoint& a = polygon[i];
            const SDL_FPoint& b = polygon[(i + 1) % polygon.size()];
            if (x < std::min(a.x, b.x) || x > std::max(a.x, b.x)) continue;
            float y = a.x == b.x ? a.y : a.y + (x - a.x) / (b.x - a.x) * (b.y - a.y);
            if (a.x == b.x) { lo = std::min({lo, a.y, b.y}); hi = std::max({hi, a.y, b.y}); continue; }
            lo = std::min(lo, y);
            hi = std::max(hi, y);
        }
        return lo <= hi;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Layout
// ---------------------------------------------------------------------------------------------------------------------

int sTownMapLayout::index_of(const std::string& name) const {
    for (std::size_t i = 0; i < lots.size(); ++i) {
        if (lots[i].name == name) return (int)i;
    }
    return -1;
}

SDL_FRect sTownMapLayout::town_box() const {
    if (lots.empty()) return SDL_FRect{0, 0, (float)width, (float)height};
    float left = std::numeric_limits<float>::max();
    float right = std::numeric_limits<float>::lowest();
    float top = left;
    float bottom = right;
    for (const auto& lot : lots) {
        for (const auto& p : lot.polygon) {
            left = std::min(left, p.x);
            right = std::max(right, p.x);
            bottom = std::max(bottom, p.y);
        }
        top = std::min(top, lot.y - lot.height);
    }
    // room for the name plates above the roofs
    top -= 90;
    left -= 40;
    right += 40;
    bottom += 30;
    return SDL_FRect{left, top, right - left, bottom - top};
}

sTownMapLayout load_town_map_layout(const std::string& file) {
    auto doc = LoadXMLDocument(file);
    const tinyxml2::XMLElement* root = doc->RootElement();
    if (!root || std::string(root->Value()) != "TownMap") throw std::runtime_error("Not a town map: " + file);
    sTownMapLayout layout;
    layout.width = root->IntAttribute("Width");
    layout.height = root->IntAttribute("Height");
    layout.tile_size = root->IntAttribute("TileSize", 1024);
    layout.rows = root->IntAttribute("Rows");
    layout.cols = root->IntAttribute("Cols");
    layout.half_rows = root->IntAttribute("HalfRows");
    layout.half_cols = root->IntAttribute("HalfCols");
    if (layout.width <= 0 || layout.height <= 0) throw std::runtime_error("The town map has no size: " + file);
    for (auto* el = root->FirstChildElement("Lot"); el; el = el->NextSiblingElement("Lot")) {
        sTownLot lot;
        lot.name = el->Attribute("Name") ? el->Attribute("Name") : "";
        lot.kind = kind_from_string(el->Attribute("Kind") ? el->Attribute("Kind") : "");
        lot.x = el->FloatAttribute("X");
        lot.y = el->FloatAttribute("Y");
        lot.sort_y = el->FloatAttribute("SortY", lot.y);
        lot.anchor_x = el->FloatAttribute("AnchorX");
        lot.anchor_y = el->FloatAttribute("AnchorY");
        lot.height = el->FloatAttribute("Height");
        lot.aura = el->BoolAttribute("Aura");
        if (!read_points(el->Attribute("Polygon"), lot.polygon) || lot.polygon.size() < 3) {
            throw std::runtime_error("The lot '" + lot.name + "' has no plot in " + file);
        }
        for (auto* child = el->FirstChildElement("Look"); child; child = child->NextSiblingElement("Look")) {
            lot.looks.push_back(sTownLook{child->FloatAttribute("AnchorX"), child->FloatAttribute("AnchorY"),
                                          child->FloatAttribute("Height")});
        }
        layout.lots.push_back(std::move(lot));
    }
    // stage 6b: the districts as areas; a district is a lot named district_<key> without a building
    for (auto* el = root->FirstChildElement("District"); el; el = el->NextSiblingElement("District")) {
        sTownLot lot;
        lot.name = std::string("district_") + (el->Attribute("Key") ? el->Attribute("Key") : "");
        lot.kind = ETownLotKind::DISTRICT;
        lot.x = el->FloatAttribute("X");
        lot.y = el->FloatAttribute("Y");
        lot.sort_y = lot.y;
        if (!read_points(el->Attribute("Polygon"), lot.polygon) || lot.polygon.size() < 3) {
            throw std::runtime_error("The district '" + lot.name + "' has no outline in " + file);
        }
        layout.lots.push_back(std::move(lot));
    }
    for (auto* el = root->FirstChildElement("Decor"); el; el = el->NextSiblingElement("Decor")) {
        sTownDecor decor;
        decor.sprite = el->Attribute("Sprite") ? el->Attribute("Sprite") : "";
        decor.x = el->FloatAttribute("X");
        decor.y = el->FloatAttribute("Y");
        decor.anchor_x = el->FloatAttribute("AnchorX");
        decor.anchor_y = el->FloatAttribute("AnchorY");
        decor.scale = el->FloatAttribute("Scale", 1.f);
        decor.sort_y = el->FloatAttribute("SortY", decor.y);
        if (decor.sprite.empty() || decor.scale <= 0) throw std::runtime_error("A decor without a sprite in " + file);
        layout.decor.push_back(std::move(decor));
    }
    std::stable_sort(layout.lots.begin(), layout.lots.end(),
                     [](const sTownLot& a, const sTownLot& b) { return a.sort_y < b.sort_y; });
    std::stable_sort(layout.decor.begin(), layout.decor.end(),
                     [](const sTownDecor& a, const sTownDecor& b) { return a.sort_y < b.sort_y; });
    return layout;
}

bool point_in_polygon(const std::vector<SDL_FPoint>& polygon, float x, float y) {
    if (polygon.size() < 3) return false;
    bool in = false;
    for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
        const SDL_FPoint& a = polygon[i];
        const SDL_FPoint& b = polygon[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in;
    }
    return in;
}

bool lot_contains(const sTownLot& lot, float x, float y) {
    if (point_in_polygon(lot.polygon, x, y)) return true;
    // the building rises from its plot: a point above the plot, up to the roof, is on it too
    float lo, hi;
    if (!vertical_extent(lot.polygon, x, lo, hi)) return false;
    return y <= hi && y >= std::min(lo, lot.y - lot.height);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Camera
// ---------------------------------------------------------------------------------------------------------------------

void cTownCamera::SetViewport(const SDL_Rect& viewport) {
    if (m_Viewport.w <= 0 || m_Viewport.h <= 0) {
        m_Viewport = viewport;
        m_Zoom = std::max(min_zoom(), std::min(m_Zoom, m_MaxZoom));
        clamp();
        return;
    }
    // keep the middle of the map where it is
    SDL_FPoint centre = ToMap(m_Viewport.x + m_Viewport.w / 2.f, m_Viewport.y + m_Viewport.h / 2.f);
    m_Viewport = viewport;
    m_Animating = false;
    m_Zoom = std::max(min_zoom(), std::min(m_Zoom, m_MaxZoom));
    CenterOn(centre.x, centre.y);
}

void cTownCamera::SetWorld(float width, float height) {
    m_WorldW = std::max(1.f, width);
    m_WorldH = std::max(1.f, height);
    clamp();
}

void cTownCamera::SetZoomLimits(float min_zoom_, float max_zoom_) {
    m_MinZoom = min_zoom_;
    m_MaxZoom = std::max(min_zoom_, max_zoom_);
    m_Zoom = std::max(min_zoom(), std::min(m_Zoom, m_MaxZoom));
    clamp();
}

float cTownCamera::min_zoom() const {
    // stage 6b: the smallest zoom shows the whole map
    float fit = 0;
    if (m_Viewport.w > 0 && m_Viewport.h > 0) {
        fit = std::min(m_Viewport.w / m_WorldW, m_Viewport.h / m_WorldH);
    }
    return std::min(m_MaxZoom, std::max(m_MinZoom, fit));
}

SDL_FPoint cTownCamera::ToScreen(float x, float y) const {
    return SDL_FPoint{m_Viewport.x + (x - m_Left) * m_Zoom, m_Viewport.y + (y - m_Top) * m_Zoom};
}

SDL_FPoint cTownCamera::ToMap(float x, float y) const {
    return SDL_FPoint{m_Left + (x - m_Viewport.x) / m_Zoom, m_Top + (y - m_Viewport.y) / m_Zoom};
}

void cTownCamera::clamp() {
    const float view_w = m_Viewport.w / m_Zoom;
    const float view_h = m_Viewport.h / m_Zoom;
    if (view_w >= m_WorldW) m_Left = (m_WorldW - view_w) / 2;
    else m_Left = std::max(0.f, std::min(m_Left, m_WorldW - view_w));
    if (view_h >= m_WorldH) m_Top = (m_WorldH - view_h) / 2;
    else m_Top = std::max(0.f, std::min(m_Top, m_WorldH - view_h));
}

void cTownCamera::PanBy(float dx, float dy) {
    m_Left -= dx / m_Zoom;
    m_Top -= dy / m_Zoom;
    clamp();
    if (m_Animating) {
        // the zoom goes on around the same screen point
        SDL_FPoint anchor = ToMap(m_AnchorSX, m_AnchorSY);
        m_AnchorMX = anchor.x;
        m_AnchorMY = anchor.y;
    }
}

void cTownCamera::CenterOn(float x, float y) {
    if (m_Animating) {
        m_Zoom = m_ToZoom;
        m_Animating = false;
    }
    m_Left = x - m_Viewport.w / m_Zoom / 2;
    m_Top = y - m_Viewport.h / m_Zoom / 2;
    clamp();
}

void cTownCamera::Fit(const SDL_FRect& box) {
    m_Animating = false;
    float zoom = m_MaxZoom;
    if (box.w > 0 && box.h > 0 && m_Viewport.w > 0 && m_Viewport.h > 0) {
        zoom = std::min(m_Viewport.w / box.w, m_Viewport.h / box.h);
    }
    m_Zoom = std::max(min_zoom(), std::min(zoom, m_MaxZoom));
    CenterOn(box.x + box.w / 2, box.y + box.h / 2);
}

void cTownCamera::set_zoom_keeping(float zoom, float sx, float sy, float mx, float my) {
    m_Zoom = zoom;
    m_Left = mx - (sx - m_Viewport.x) / m_Zoom;
    m_Top = my - (sy - m_Viewport.y) / m_Zoom;
    clamp();
}

void cTownCamera::ZoomAt(float zoom, float sx, float sy, std::uint32_t now, std::uint32_t duration) {
    zoom = std::max(min_zoom(), std::min(zoom, m_MaxZoom));
    SDL_FPoint anchor = ToMap(sx, sy);
    if (duration == 0) {
        m_Animating = false;
        set_zoom_keeping(zoom, sx, sy, anchor.x, anchor.y);
        return;
    }
    m_FromZoom = m_Zoom;
    m_ToZoom = zoom;
    m_AnchorSX = sx;
    m_AnchorSY = sy;
    m_AnchorMX = anchor.x;
    m_AnchorMY = anchor.y;
    m_Start = now;
    m_Duration = duration;
    m_Animating = true;
}

void cTownCamera::Step(int steps, float sx, float sy, std::uint32_t now, std::uint32_t duration) {
    float zoom = target_zoom() * std::pow(ZOOM_STEP, (float)steps);
    // land exactly on the limits and on 1:1
    if (std::abs(zoom - 1.f) < 0.06f) zoom = 1.f;
    ZoomAt(zoom, sx, sy, now, duration);
}

bool cTownCamera::Update(std::uint32_t now) {
    if (!m_Animating) return false;
    float t = m_Duration == 0 ? 1.f : std::min(1.f, (float)(now - m_Start) / (float)m_Duration);
    if (now < m_Start) t = 0;
    float eased = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
    set_zoom_keeping(m_FromZoom + (m_ToZoom - m_FromZoom) * eased, m_AnchorSX, m_AnchorSY, m_AnchorMX, m_AnchorMY);
    if (t >= 1.f) m_Animating = false;
    return m_Animating;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Badges
// ---------------------------------------------------------------------------------------------------------------------

const char* town_badge_image(ETownBadge badge) {
    switch (badge) {
        case ETownBadge::CRITICAL:     return "badge_critical";
        case ETownBadge::LOSS:         return "badge_loss";
        case ETownBadge::FILTH:        return "badge_filth";
        case ETownBadge::SECURITY_LOW: return "badge_security_low";
        case ETownBadge::WALK:         return "badge_walk";
    }
    return "badge_more";
}

const char* town_badge_text(ETownBadge badge) {
    switch (badge) {
        case ETownBadge::CRITICAL:     return "Something bad happened here last week.";
        case ETownBadge::LOSS:         return "It lost money last week.";
        case ETownBadge::FILTH:        return "It is getting filthy.";
        case ETownBadge::SECURITY_LOW: return "It has almost no security.";
        case ETownBadge::WALK:         return "You can walk around town this week.";
    }
    return "";
}

// ---------------------------------------------------------------------------------------------------------------------
//  The map
// ---------------------------------------------------------------------------------------------------------------------

struct cTownMap::sImages {
    /// Stage 6b: a level of background tiles, loaded when they come into view.
    struct sTiles {
        std::string prefix;                 // e.g. "bg_z1"
        int rows = 0;
        int cols = 0;
        int size = 1024;                    // map pixels per tile
        std::vector<cSurface> tiles;
        std::vector<std::uint32_t> used;    // the frame in which each tile was last in view
    };
    cSurface overview;                      // the whole map at a quarter size (stage 6b; before, at half size)
    sTiles full;                            // zoom 1
    sTiles half;                            // half size
    std::uint32_t frame = 0;
    std::map<std::string, cSurface> decor;  // per decor sprite
    std::vector<cSurface> sprites;          // per lot
    std::vector<cSurface> aura_owned;
    std::vector<cSurface> aura_free;
    std::vector<std::vector<std::uint8_t>> masks;   // per lot: 1 where the building is
    std::vector<int> mask_w;
    std::vector<int> mask_h;
};

cTownMap::cTownMap(std::string layout_file) : m_LayoutFile(std::move(layout_file)) {
    auto slash = m_LayoutFile.find_last_of("/\\");
    m_Directory = slash == std::string::npos ? std::string(".") : m_LayoutFile.substr(0, slash);
}

cTownMap::~cTownMap() = default;

void cTownMap::SetCallbacks(info_fn info, action_fn action) {
    m_InfoFn = std::move(info);
    m_ActionFn = std::move(action);
}

void cTownMap::load() {
    if (m_Loaded) return;
    m_Loaded = true;
    try {
        m_Layout = load_town_map_layout(m_LayoutFile);
    } catch (std::exception& error) {
        g_LogFile.error("interface", "Could not load the town map: ", error.what());
        m_Layout = sTownMapLayout{};
        m_Layout.width = 1920;
        m_Layout.height = 1080;
    }
    m_Camera.SetWorld((float)m_Layout.width, (float)m_Layout.height);
    // stage 6b: down to the zoom that shows the whole map
    m_Camera.SetZoomLimits(0.05f, 1.0f);

    m_Images = std::make_unique<sImages>();
    // stage 6b: only the quarter size picture now; the tiles come when they are in view
    m_Images->overview = load_image("bg_z025.jpg", false);
    auto tiles = [&](sImages::sTiles& level, const char* prefix, int rows, int cols, int size) {
        level.prefix = prefix;
        level.rows = std::max(0, rows);
        level.cols = std::max(0, cols);
        level.size = size;
        level.tiles.assign((std::size_t)level.rows * level.cols, cSurface{});
        level.used.assign(level.tiles.size(), 0);
    };
    tiles(m_Images->full, "bg_z1", m_Layout.rows, m_Layout.cols, m_Layout.tile_size);
    tiles(m_Images->half, "bg_z05", m_Layout.half_rows, m_Layout.half_cols, m_Layout.tile_size * 2);
    for (const auto& decor : m_Layout.decor) {
        if (m_Images->decor.count(decor.sprite) == 0) {
            m_Images->decor[decor.sprite] = load_image("decor_" + decor.sprite + ".png", true);
        }
    }
    for (std::size_t i = 0; i < m_Layout.lots.size(); ++i) {
        m_Images->sprites.emplace_back();
        m_Images->masks.emplace_back();
        m_Images->mask_w.push_back(0);
        m_Images->mask_h.push_back(0);
        m_Images->aura_owned.emplace_back();
        m_Images->aura_free.emplace_back();
    }
    m_Looks.assign(m_Layout.lots.size(), -1);
    for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
        // a district has only its label (stage 3c), and a brothel gets its images when its class is known (Refresh)
        const sTownLot& lot = m_Layout.lots[i];
        if (lot.kind != ETownLotKind::DISTRICT && lot.looks.empty()) load_lot_images(i, "");
    }

    const std::string medium = theme().ui_font(EFontWeight::MEDIUM);
    const std::string semibold = theme().ui_font(EFontWeight::SEMIBOLD);
    const std::string bold = theme().ui_font(EFontWeight::BOLD);
    m_PlateFont = make_font(semibold, 14);
    m_PriceFont = make_font(bold, 13);
    m_SmallFont = make_font(bold, 11);
    m_TitleFont = make_font(theme().heading_font(), 21);
    m_SubtitleFont = make_font(medium, 13);
    m_BodyFont = make_font(theme().ui_font(EFontWeight::REGULAR), 14);
    m_ValueFont = make_font(semibold, 17);
    m_ButtonFont = make_font(semibold, 14);
    m_Infos.assign(m_Layout.lots.size(), sTownLotInfo{});
}

void cTownMap::SetLiving(bool living) {
    if (living == IsLiving()) return;
    if (!living) {
        m_Life.reset();
        return;
    }
    load();
    start_life();
}

void cTownMap::start_life() {
    if (!m_Images) return;
    m_Life = std::make_unique<cTownLife>(window_manager().GetGraphics().GetRenderer());
    m_Life->SetMap(m_Images->overview, (float)m_Layout.width, (float)m_Layout.height, [this](float x, float y) {
        return std::any_of(m_Layout.lots.begin(), m_Layout.lots.end(), [&](const sTownLot& lot) {
            return lot.kind == ETownLotKind::DISTRICT && point_in_polygon(lot.polygon, x, y);
        });
    });
    // smoke from every fourth house in front; the trees of the decor are called E1 to E3
    std::vector<SDL_FPoint> chimneys;
    int houses = 0;
    for (const auto& decor : m_Layout.decor) {
        if (decor.sprite.empty() || std::string("HLMRU").find(decor.sprite[0]) == std::string::npos) continue;
        if (++houses % 4 == 0) {
            chimneys.push_back(SDL_FPoint{decor.x + 8, decor.y - decor.anchor_y * decor.scale * 0.8f});
        }
    }
    m_Life->SetChimneys(std::move(chimneys));
}

void cTownMap::SetDate(int year, int month, int day) {
    m_Date = {year, month, day};
}

void cTownMap::FixWeather(const sTownWeather& weather) {
    m_FixedWeather = std::make_unique<sTownWeather>(weather);
}

cSurface cTownMap::load_image(const std::string& file, bool transparent) {
    sLoadImageParams params;
    params.Transparency = transparent;
    return window_manager().GetGraphics().LoadImage(m_Directory + "/" + file, params);
}

void cTownMap::load_lot_images(int index, const std::string& suffix) {
    const sTownLot& lot = m_Layout.lots[index];
    const std::string name = lot.name + suffix;
    cSurface sprite = load_image("sprite_" + name + ".png", true);
    // where the building itself is, so that a click hits what is seen
    std::vector<std::uint8_t> mask;
    int mask_w = 0;
    int mask_h = 0;
    if (sprite && sprite.RawSurface() && sprite.RawSurface()->surface()) {
        SDL_Surface* rgba = SDL_ConvertSurface(sprite.RawSurface()->surface(), SDL_PIXELFORMAT_RGBA32);
        if (rgba) {
            mask_w = (rgba->w + MASK_STEP - 1) / MASK_STEP;
            mask_h = (rgba->h + MASK_STEP - 1) / MASK_STEP;
            mask.assign((std::size_t)mask_w * mask_h, 0);
            SDL_LockSurface(rgba);
            for (int y = 0; y < rgba->h; ++y) {
                const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
                for (int x = 0; x < rgba->w; ++x) {
                    if (row[x * 4 + 3] >= OPAQUE) mask[(y / MASK_STEP) * mask_w + x / MASK_STEP] = 1;
                }
            }
            SDL_UnlockSurface(rgba);
            SDL_DestroySurface(rgba);
        }
    }
    m_Images->sprites[index] = sprite;
    m_Images->masks[index] = std::move(mask);
    m_Images->mask_w[index] = mask_w;
    m_Images->mask_h[index] = mask_h;
    m_Images->aura_owned[index] = lot.aura ? load_image("aura_owned_" + name + ".png", true) : cSurface{};
    m_Images->aura_free[index] = lot.aura ? load_image("aura_free_" + name + ".png", true) : cSurface{};
}

void cTownMap::set_look(int index, int look) {
    sTownLot& lot = m_Layout.lots[index];
    if (lot.looks.empty()) return;
    look = std::clamp(look, 0, (int)lot.looks.size() - 1);
    if (m_Looks[index] == look) return;
    m_Looks[index] = look;
    lot.anchor_x = lot.looks[look].anchor_x;
    lot.anchor_y = lot.looks[look].anchor_y;
    lot.height = lot.looks[look].height;
    load_lot_images(index, "_" + std::to_string(look));
}

void cTownMap::SetViewport(const SDL_Rect& viewport) {
    load();
    m_Camera.SetViewport(viewport);
    if (!m_Placed) {
        // the first time, the whole town
        m_Camera.Fit(m_Layout.town_box());
        m_Placed = true;
    }
}

void cTownMap::Refresh() {
    load();
    m_Infos.assign(m_Layout.lots.size(), sTownLotInfo{});
    if (m_InfoFn) {
        for (std::size_t i = 0; i < m_Layout.lots.size(); ++i) m_Infos[i] = m_InfoFn(m_Layout.lots[i]);
    }
    // a brothel looks like its class
    for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
        if (m_Infos[i].state != ETownLotState::HIDDEN) set_look(i, m_Infos[i].look);
    }
    if (m_KeyFn) m_DistrictKey = m_KeyFn();
    if (m_Selected >= 0 && m_Infos[m_Selected].state == ETownLotState::HIDDEN) m_Selected = -1;
    if (m_Hovered >= 0 && m_Infos[m_Hovered].state == ETownLotState::HIDDEN) m_Hovered = -1;
    if (m_Selected >= 0) layout_card();
}

cSurface& cTownMap::text(const std::string& value, cFont& font, const sColor& color) {
    std::ostringstream key;
    key << &font << '/' << (int)color.r << ',' << (int)color.g << ',' << (int)color.b << '/' << value;
    auto found = m_TextCache.find(key.str());
    if (found != m_TextCache.end()) return found->second;
    font.SetColor(color);
    cSurface& surface = m_TextCache[key.str()];
    if (!value.empty()) surface = font.RenderText(value);
    return surface;
}

SDL_Rect cTownMap::sprite_rect(const sTownLot& lot) const {
    int index = (int)(&lot - m_Layout.lots.data());
    float w = 0;
    float h = 0;
    if (m_Images && index >= 0 && index < (int)m_Images->sprites.size() && m_Images->sprites[index]) {
        w = (float)m_Images->sprites[index].GetWidth();
        h = (float)m_Images->sprites[index].GetHeight();
    }
    SDL_FPoint a = m_Camera.ToScreen(lot.x - lot.anchor_x, lot.y - lot.anchor_y);
    SDL_FPoint b = m_Camera.ToScreen(lot.x - lot.anchor_x + w, lot.y - lot.anchor_y + h);
    int x0 = (int)std::lround(a.x);
    int y0 = (int)std::lround(a.y);
    return SDL_Rect{x0, y0, (int)std::lround(b.x) - x0, (int)std::lround(b.y) - y0};
}

SDL_Rect cTownMap::LotScreenRect(int lot) const {
    if (lot < 0 || lot >= (int)m_Layout.lots.size()) return SDL_Rect{0, 0, 0, 0};
    return sprite_rect(m_Layout.lots[lot]);
}

int cTownMap::LotAt(int x, int y) const {
    const SDL_Rect& vp = m_Camera.viewport();
    if (!inside(vp, x, y) || inside(m_LegendRect, x, y)) return -1;
    auto shown = [&](int i) { return i < (int)m_Infos.size() && m_Infos[i].state != ETownLotState::HIDDEN; };
    // the name plates are drawn above everything
    for (int i = (int)m_Layout.lots.size() - 1; i >= 0; --i) {
        if (shown(i) && i < (int)m_LabelRects.size() && inside(m_LabelRects[i], x, y)) return i;
    }
    SDL_FPoint point = m_Camera.ToMap((float)x, (float)y);
    for (int i = (int)m_Layout.lots.size() - 1; i >= 0; --i) {
        if (!shown(i)) continue;
        const sTownLot& lot = m_Layout.lots[i];
        if (lot.kind == ETownLotKind::DISTRICT) continue;
        if (point_in_polygon(lot.polygon, point.x, point.y)) return i;
        if (m_Images && i < (int)m_Images->masks.size() && !m_Images->masks[i].empty()) {
            // sprite pixels at zoom 1 are map pixels
            int u = (int)std::floor(point.x - (lot.x - lot.anchor_x)) / MASK_STEP;
            int v = (int)std::floor(point.y - (lot.y - lot.anchor_y)) / MASK_STEP;
            if (u >= 0 && v >= 0 && u < m_Images->mask_w[i] && v < m_Images->mask_h[i] &&
                m_Images->masks[i][(std::size_t)v * m_Images->mask_w[i] + u]) {
                return i;
            }
        } else if (lot_contains(lot, point.x, point.y)) {
            return i;
        }
    }
    // stage 6b: anywhere else in a district is the district
    for (int i = (int)m_Layout.lots.size() - 1; i >= 0; --i) {
        const sTownLot& lot = m_Layout.lots[i];
        if (shown(i) && lot.kind == ETownLotKind::DISTRICT && point_in_polygon(lot.polygon, point.x, point.y)) return i;
    }
    return -1;
}

int cTownMap::LoadedTiles() const {
    if (!m_Images) return 0;
    int count = 0;
    for (const auto* level : {&m_Images->full, &m_Images->half}) {
        for (const auto& tile : level->tiles) count += tile ? 1 : 0;
    }
    return count;
}

bool cTownMap::TileLoaded(bool half, int row, int col) const {
    if (!m_Images) return false;
    const auto& level = half ? m_Images->half : m_Images->full;
    if (row < 0 || col < 0 || row >= level.rows || col >= level.cols) return false;
    return (bool)level.tiles[(std::size_t)row * level.cols + col];
}

void cTownMap::CenterOnLot(int lot) {
    if (lot < 0 || lot >= (int)m_Layout.lots.size()) return;
    const sTownLot& l = m_Layout.lots[lot];
    m_Camera.CenterOn(l.x, l.y - l.height / 2);
}

bool cTownMap::SelectNextOwned(bool backwards) {
    std::vector<int> owned;
    for (int i = 0; i < (int)m_Infos.size(); ++i) {
        if (m_Infos[i].state == ETownLotState::OWNED) owned.push_back(i);
    }
    if (owned.empty()) return false;
    std::stable_sort(owned.begin(), owned.end(), [this](int a, int b) { return m_Infos[a].order < m_Infos[b].order; });
    auto current = std::find(owned.begin(), owned.end(), m_Selected);
    int next;
    if (current != owned.end()) {
        int at = (int)(current - owned.begin());
        int n = (int)owned.size();
        next = owned[(at + (backwards ? n - 1 : 1)) % n];
    } else {
        // the first press shows the active building
        auto active = std::find_if(owned.begin(), owned.end(), [this](int lot) { return m_Infos[lot].active; });
        next = active != owned.end() ? *active : (backwards ? owned.back() : owned.front());
    }
    CenterOnLot(next);
    Select(next);
    return true;
}

void cTownMap::CycleOverlay() {
    m_Overlay = (ETownOverlay)(((int)m_Overlay + 1) % TOWN_OVERLAY_COUNT);
}

SDL_Rect cTownMap::OverlayChoiceRect(ETownOverlay overlay) const {
    return m_OverlayRects.at((int)overlay);
}

int cTownMap::overlay_at(int x, int y) const {
    if (!inside(m_OverlayBar, x, y)) return -1;
    for (int i = 0; i < TOWN_OVERLAY_COUNT; ++i) {
        if (inside(m_OverlayRects[i], x, y)) return i;
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Drawing the map
// ---------------------------------------------------------------------------------------------------------------------

void cTownMap::draw_background(std::uint32_t) {
    const float zoom = m_Camera.zoom();
    ++m_Images->frame;
    m_TileLoads = 0;
    // stage 6b: the tiles of the zoom, over the quarter size picture where one is not loaded yet
    sImages::sTiles* level = nullptr;
    if (zoom >= TILE_ZOOM && !m_Images->full.tiles.empty()) level = &m_Images->full;
    else if (zoom >= HALF_ZOOM && !m_Images->half.tiles.empty()) level = &m_Images->half;
    const bool complete = level && load_tiles(level == &m_Images->half);
    m_FirstFrame = false;
    const SDL_Rect& vp = m_Camera.viewport();
    if (!complete && m_Images->overview) {
        // only the part that is seen
        SDL_FPoint a = m_Camera.ToMap((float)vp.x, (float)vp.y);
        SDL_FPoint b = m_Camera.ToMap((float)(vp.x + vp.w), (float)(vp.y + vp.h));
        a.x = std::max(0.f, a.x);
        a.y = std::max(0.f, a.y);
        b.x = std::min((float)m_Layout.width, b.x);
        b.y = std::min((float)m_Layout.height, b.y);
        if (b.x > a.x && b.y > a.y) {
            const float sx = (float)m_Images->overview.GetWidth() / (float)m_Layout.width;
            const float sy = (float)m_Images->overview.GetHeight() / (float)m_Layout.height;
            SDL_Rect src{(int)std::floor(a.x * sx), (int)std::floor(a.y * sy), 0, 0};
            src.w = std::max(1, (int)std::ceil(b.x * sx) - src.x);
            src.h = std::max(1, (int)std::ceil(b.y * sy) - src.y);
            SDL_FPoint top_left = m_Camera.ToScreen(src.x / sx, src.y / sy);
            SDL_FPoint bottom_right = m_Camera.ToScreen((src.x + src.w) / sx, (src.y + src.h) / sy);
            SDL_Rect dst{(int)std::lround(top_left.x), (int)std::lround(top_left.y), 0, 0};
            dst.w = (int)std::lround(bottom_right.x) - dst.x;
            dst.h = (int)std::lround(bottom_right.y) - dst.y;
            m_Images->overview.DrawScaled(dst.x, dst.y, dst.w, dst.h, &src);
            if (m_Life) {
                m_Life->Drawn(m_Images->overview, &src, dst, cTownLife::EPiece::GROUND,
                              SDL_FRect{src.x / sx, src.y / sy, src.w / sx, src.h / sy});
            }
        }
    }
    if (!level) return;
    // the tiles that are loaded; edges from the map coordinates, so that neighbouring tiles meet without a gap (a half
    // size tile covers twice its pixels of the map)
    const float size = (float)level->size;
    const float scale = size / (float)m_Layout.tile_size;
    int r0, c0, r1, c1;
    tiles_in_view(level == &m_Images->half, r0, c0, r1, c1);
    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) {
            const cSurface& tile = level->tiles[(std::size_t)r * level->cols + c];
            if (!tile) continue;
            SDL_FPoint p = m_Camera.ToScreen(c * size, r * size);
            SDL_FPoint q = m_Camera.ToScreen(c * size + tile.GetWidth() * scale, r * size + tile.GetHeight() * scale);
            SDL_Rect dst{(int)std::lround(p.x), (int)std::lround(p.y), 0, 0};
            dst.w = (int)std::lround(q.x) - dst.x;
            dst.h = (int)std::lround(q.y) - dst.y;
            tile.DrawScaled(dst.x, dst.y, dst.w, dst.h);
            if (m_Life) {
                m_Life->Drawn(tile, nullptr, dst, cTownLife::EPiece::GROUND,
                              SDL_FRect{c * size, r * size, tile.GetWidth() * scale, tile.GetHeight() * scale});
            }
        }
    }
}

void cTownMap::tiles_in_view(bool half, int& r0, int& c0, int& r1, int& c1) const {
    const auto& level = half ? m_Images->half : m_Images->full;
    const SDL_Rect& vp = m_Camera.viewport();
    const float size = (float)level.size;
    SDL_FPoint a = m_Camera.ToMap((float)vp.x, (float)vp.y);
    SDL_FPoint b = m_Camera.ToMap((float)(vp.x + vp.w), (float)(vp.y + vp.h));
    c0 = std::max(0, (int)std::floor(a.x / size));
    r0 = std::max(0, (int)std::floor(a.y / size));
    c1 = std::min(level.cols - 1, (int)std::floor(b.x / size));
    r1 = std::min(level.rows - 1, (int)std::floor(b.y / size));
}

bool cTownMap::load_tiles(bool half) {
    auto& level = half ? m_Images->half : m_Images->full;
    int r0, c0, r1, c1;
    tiles_in_view(half, r0, c0, r1, c1);
    const int budget = m_FirstFrame ? std::numeric_limits<int>::max() : TILE_LOADS_PER_FRAME;
    auto load = [&](int r, int c) {
        cSurface& tile = level.tiles[(std::size_t)r * level.cols + c];
        level.used[(std::size_t)r * level.cols + c] = m_Images->frame;
        if (tile || m_TileLoads >= budget) return;
        sLoadImageParams params;
        params.Transparency = false;
        tile = window_manager().GetGraphics().LoadImage(
                m_Directory + "/" + level.prefix + "_r" + std::to_string(r) + "_c" + std::to_string(c) + ".jpg",
                params);
        ++m_TileLoads;
    };
    // the middle of the view first
    std::vector<std::pair<int, int>> wanted;
    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) wanted.emplace_back(r, c);
    }
    const float mr = (r0 + r1) / 2.f;
    const float mc = (c0 + c1) / 2.f;
    std::stable_sort(wanted.begin(), wanted.end(), [&](const std::pair<int, int>& p, const std::pair<int, int>& q) {
        return std::abs(p.first - mr) + std::abs(p.second - mc) < std::abs(q.first - mr) + std::abs(q.second - mc);
    });
    bool complete = true;
    for (const auto& [r, c] : wanted) {
        load(r, c);
        if (!level.tiles[(std::size_t)r * level.cols + c]) complete = false;
    }
    // with time to spare, the ring around the view, while the cache has room
    if (complete && !m_FirstFrame) {
        for (int r = std::max(0, r0 - 1); r <= std::min(level.rows - 1, r1 + 1); ++r) {
            for (int c = std::max(0, c0 - 1); c <= std::min(level.cols - 1, c1 + 1); ++c) {
                if (m_TileLoads >= budget || LoadedTiles() >= TILE_CACHE) break;
                if (r < r0 || r > r1 || c < c0 || c > c1) load(r, c);
            }
        }
    }
    // the cache: the tiles out of view longest go first, down to its cap (the ones in view stay)
    int loaded = LoadedTiles();
    while (loaded > TILE_CACHE) {
        sImages::sTiles* oldest_level = nullptr;
        std::size_t oldest = 0;
        for (auto* l : {&m_Images->full, &m_Images->half}) {
            for (std::size_t i = 0; i < l->tiles.size(); ++i) {
                if (!l->tiles[i] || l->used[i] == m_Images->frame) continue;
                if (!oldest_level || l->used[i] < oldest_level->used[oldest]) {
                    oldest_level = l;
                    oldest = i;
                }
            }
        }
        if (!oldest_level) break;
        oldest_level->tiles[oldest] = cSurface{};
        --loaded;
    }
    return complete;
}

void cTownMap::draw_decor(const sTownDecor& decor) {
    auto found = m_Images->decor.find(decor.sprite);
    if (found == m_Images->decor.end() || !found->second) return;
    const cSurface& sprite = found->second;
    const float w = sprite.GetWidth() * decor.scale;
    const float h = sprite.GetHeight() * decor.scale;
    SDL_FPoint a = m_Camera.ToScreen(decor.x - decor.anchor_x * decor.scale, decor.y - decor.anchor_y * decor.scale);
    SDL_FPoint b = m_Camera.ToScreen(decor.x - decor.anchor_x * decor.scale + w, decor.y - decor.anchor_y * decor.scale + h);
    SDL_Rect dst{(int)std::lround(a.x), (int)std::lround(a.y), 0, 0};
    dst.w = (int)std::lround(b.x) - dst.x;
    dst.h = (int)std::lround(b.y) - dst.y;
    const SDL_Rect& vp = m_Camera.viewport();
    if (dst.x >= vp.x + vp.w || dst.y >= vp.y + vp.h || dst.x + dst.w <= vp.x || dst.y + dst.h <= vp.y) return;
    sprite.DrawScaled(dst.x, dst.y, dst.w, dst.h);
    if (m_Life) m_Life->Drawn(sprite, nullptr, dst, cTownLife::EPiece::THING, SDL_FRect{});
}

void cTownMap::draw_district_tints() {
    SDL_Renderer* renderer = window_manager().GetGraphics().GetRenderer();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
        const sTownLot& lot = m_Layout.lots[i];
        if (lot.kind != ETownLotKind::DISTRICT || i >= (int)m_Infos.size()) continue;
        if (m_Infos[i].state == ETownLotState::HIDDEN) continue;
        const sColor& tint = m_Infos[i].tint;
        std::vector<SDL_Vertex> vertices;
        for (const auto& p : lot.polygon) {
            SDL_FPoint at = m_Camera.ToScreen(p.x, p.y);
            vertices.push_back(SDL_Vertex{at, SDL_FColor{tint.r / 255.f, tint.g / 255.f, tint.b / 255.f, DISTRICT_TINT_ALPHA / 255.f},
                                          SDL_FPoint{0, 0}});
        }
        const std::vector<int> triangles = triangulate(lot.polygon);
        if (!triangles.empty()) {
            SDL_RenderGeometry(renderer, nullptr, vertices.data(), (int)vertices.size(), triangles.data(),
                               (int)triangles.size());
        }
        draw_district_outline(i, tint, 230);
    }
}

void cTownMap::draw_district_outline(int index, const sColor& color, int alpha) {
    const sTownLot& lot = m_Layout.lots[index];
    if (lot.polygon.size() < 2) return;
    SDL_Renderer* renderer = window_manager().GetGraphics().GetRenderer();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, (std::uint8_t)std::clamp(alpha, 0, 255));
    // a line two to three pixels wide: the outline drawn a few times, a pixel apart
    std::vector<SDL_FPoint> points;
    for (const auto& p : lot.polygon) points.push_back(m_Camera.ToScreen(p.x, p.y));
    points.push_back(points.front());
    const float width = std::max(2.f, (float)px(2));
    for (float d = -width / 2; d <= width / 2; d += 1.f) {
        std::vector<SDL_FPoint> shifted = points;
        for (auto& p : shifted) p.y += d;
        SDL_RenderLines(renderer, shifted.data(), (int)shifted.size());
    }
}

void cTownMap::draw_lot(int index, std::uint32_t now) {
    const sTownLot& lot = m_Layout.lots[index];
    const sTownLotInfo& info = m_Infos[index];
    const cSurface& sprite = m_Images->sprites[index];
    if (!sprite) return;
    SDL_Rect dst = sprite_rect(lot);
    const SDL_Rect& vp = m_Camera.viewport();
    if (dst.x >= vp.x + vp.w || dst.y >= vp.y + vp.h || dst.x + dst.w <= vp.x || dst.y + dst.h <= vp.y) return;

    const bool focus = index == m_Hovered || index == m_Selected;
    const bool locked = info.state == ETownLotState::LOCKED;
    // a building that cannot be bought yet is a little darker
    sprite.DrawBlended(dst, 255, locked ? sColor{0xB4, 0xAE, 0xBE} : WHITE);
    if (m_Life) m_Life->Drawn(sprite, nullptr, dst, cTownLife::EPiece::THING, SDL_FRect{});
    if (focus) sprite.DrawBlended(dst, index == m_Selected ? 44 : 34, WHITE, true);

    // gold: yours, blue: for sale; it breathes slowly
    const cSurface* aura = nullptr;
    if (info.state == ETownLotState::OWNED) aura = &m_Images->aura_owned[index];
    else if (info.state == ETownLotState::FOR_SALE || locked) aura = &m_Images->aura_free[index];
    if (aura && *aura) {
        float pulse = 0.875f + 0.125f * std::sin((float)(now % 2000) / 2000.f * 6.2831853f);
        float alpha = focus ? 1.f : pulse * (locked ? 0.5f : 1.f);
        aura->DrawBlended(dst, (std::uint8_t)std::lround(alpha * 255), WHITE);
        if (m_Life) {
            m_Life->Drawn(*aura, nullptr, dst, cTownLife::EPiece::AURA, SDL_FRect{}, (std::uint8_t)std::lround(alpha * 255));
        }
        if (focus) aura->DrawBlended(dst, 110, WHITE, true);
    }
}

void cTownMap::draw_badges(const std::vector<ETownBadge>& badges, int cx, int bottom) {
    if (badges.empty()) return;
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    const int size = px(BADGE);
    const int gap = px(4);
    const int shown = std::min<int>((int)badges.size(), badges.size() > 3 ? 2 : 3);
    const int count = shown + (badges.size() > (std::size_t)shown ? 1 : 0);
    int x = cx - (count * size + (count - 1) * gap) / 2;
    const int y = bottom - size;
    for (int i = 0; i < shown; ++i) {
        if (const cNineSlice& image = kit.get(town_badge_image(badges[i]))) image.Draw(x, y, size, size, scale);
        x += size + gap;
    }
    if (count > shown) {
        if (const cNineSlice& more = kit.get("badge_more")) more.Draw(x, y, size, size, scale);
        cSurface& label = text("+" + std::to_string(badges.size() - shown), *m_SmallFont, TEXT_100);
        if (label) label.DrawSurface(x + (size - label.GetWidth()) / 2, y + (size - label.GetHeight()) / 2);
    }
}

void cTownMap::draw_district_label(int index) {
    const sTownLot& lot = m_Layout.lots[index];
    const sTownLotInfo& info = m_Infos[index];
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    const bool focus = index == m_Hovered || index == m_Selected;
    // the name on a plate, and under it a tag with who holds the district
    cSurface& name = text(info.title, *m_PlateFont, focus ? WHITE : TEXT_100);
    cSurface& holder = text(info.lock_text, *m_SmallFont, TEXT_300);
    const int icon = px(PLATE_ICON);
    const int pad = px(PLATE_PAD);
    const int width = pad + icon + px(6) + (name ? name.GetWidth() : 0) + pad;
    const int height = px(PLATE_H);
    SDL_FPoint at = m_Camera.ToScreen(lot.x, lot.y);
    const int x = (int)std::lround(at.x) - width / 2;
    const int y = (int)std::lround(at.y) - height;
    if (const cNineSlice& plate = kit.get("nameplate_civic")) plate.Draw(x, y, width, height, scale);
    const int mid = y + height / 2;
    if (const cSurface& flag = kit.icon("flag")) {
        flag.DrawTinted(x + pad, mid - icon / 2, icon, icon, info.marked ? BRASS : TEXT_300);
    }
    if (name) name.DrawSurface(x + pad + icon + px(6), mid - name.GetHeight() / 2);
    SDL_Rect area{x, y, width, height};
    if (holder) {
        const int tag_w = px(10) + holder.GetWidth() + px(10);
        const int tag_x = x + width / 2 - tag_w / 2;
        const int tag_y = y + height - px(4);
        if (const cNineSlice& tag = kit.get("lock_tag")) tag.Draw(tag_x, tag_y, tag_w, px(TAG_H), scale);
        holder.DrawSurface(tag_x + px(10), tag_y + (px(TAG_H) - holder.GetHeight()) / 2);
        SDL_Rect tag{tag_x, tag_y, tag_w, px(TAG_H)};
        SDL_GetRectUnion(&area, &tag, &area);
    }
    m_LabelRects[index] = area;
}

cSurface& cTownMap::name_text(const sTownLotInfo& info, cFont& font, const sColor& color, int max_width) {
    const bool for_sale = info.state == ETownLotState::FOR_SALE || info.state == ETownLotState::LOCKED;
    std::string name = for_sale ? info.type : info.title;
    cSurface* label = &text(name, font, color);
    if (*label && label->GetWidth() > px(max_width)) {
        // a long name is cut
        while (name.size() > 3) {
            name.pop_back();
            label = &text(name + "\u2026", font, color);
            if (label->GetWidth() <= px(max_width)) break;
        }
    }
    return *label;
}

void cTownMap::draw_medallion_name(int index) {
    const sTownLotInfo& info = m_Infos[index];
    cSurface& name = name_text(info, *m_SmallFont, info.state == ETownLotState::OWNED ? BRASS : TEXT_100, CAPTION_TEXT_MAX);
    if (!name) return;
    // under the medallion, or under its value in an overlay; both are centred on the building
    SDL_Rect& area = m_LabelRects[index];
    const int width = name.GetWidth() + 2 * px(CAPTION_PAD);
    SDL_Rect tag{area.x + (area.w - width) / 2, area.y + area.h - px(2), width, px(CAPTION_H)};
    if (const cNineSlice& image = window_manager().GetUIKit().get("lock_tag")) {
        image.Draw(tag.x, tag.y, tag.w, tag.h, theme().ui_scale());
    }
    name.DrawSurface(tag.x + px(CAPTION_PAD), tag.y + (tag.h - name.GetHeight()) / 2);
    SDL_GetRectUnion(&area, &tag, &area);
}

void cTownMap::draw_label(int index) {
    const sTownLot& lot = m_Layout.lots[index];
    const sTownLotInfo& info = m_Infos[index];
    if (lot.kind == ETownLotKind::DISTRICT) {
        draw_district_label(index);
        return;
    }
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    const bool locked = info.state == ETownLotState::LOCKED;
    const bool for_sale = info.state == ETownLotState::FOR_SALE || locked;
    SDL_Rect& area = m_LabelRects[index];

    if (m_Camera.zoom() < MEDALLION_ZOOM) {
        // zoomed out: a round medallion in the middle of the building
        const char* state = info.state == ETownLotState::OWNED ? "owned" : (for_sale ? "free" : "neutral");
        const int size = px(MEDALLION);
        SDL_FPoint centre = m_Camera.ToScreen(lot.x, lot.y - lot.height * 0.55f);
        int x = (int)std::lround(centre.x) - size / 2;
        int y = (int)std::lround(centre.y) - size / 2;
        if (const cNineSlice& medal = kit.get("medallion_" + info.medallion + "_" + state)) {
            medal.Draw(x, y, size, size, scale);
            if (locked) {
                // a small lock in the corner
                if (const cSurface& lock = kit.icon("lock")) {
                    int lock_size = px(16);
                    window_manager().GetGraphics().FillRect(
                            SDL_Rect{x + size - lock_size - px(2), y + size - lock_size - px(2), lock_size + px(4), lock_size + px(4)}, BG_900);
                    lock.DrawTinted(x + size - lock_size, y + size - lock_size, lock_size, lock_size, TEXT_300);
                }
            }
        }
        area = SDL_Rect{x, y, size, size};
        draw_overlay_value(index, x + size / 2, y + size - px(2));
        draw_badges(info.badges, x + size, y + px(6));
        return;
    }

    // the name plate above the roof
    const sColor icon_color = info.state == ETownLotState::OWNED ? BRASS : TEXT_300;
    // without the names, the plate has only the icon
    cSurface* label = m_ShowNames ? &name_text(info, *m_PlateFont, TEXT_100, PLATE_TEXT_MAX) : nullptr;
    const int label_w = label && *label ? px(6) + label->GetWidth() : 0;
    const int icon = px(PLATE_ICON);
    const int pad = px(PLATE_PAD);
    const int flag = info.active ? px(14) + px(6) : 0;
    const int width = pad + icon + label_w + flag + pad;
    const int height = px(PLATE_H);
    SDL_FPoint roof = m_Camera.ToScreen(lot.x, lot.y - lot.height);
    const int x = (int)std::lround(roof.x) - width / 2;
    const bool value_tag = building_overlay(m_Overlay) && info.stats.known;
    int tag_h = for_sale || value_tag ? px(TAG_H) - px(4) : 0;
    const int y = (int)std::lround(roof.y) - px(10) - height - tag_h;

    const char* plate = info.state == ETownLotState::OWNED ? "nameplate_owned"
                        : (for_sale ? "nameplate_free" : "nameplate_civic");
    if (const cNineSlice& image = kit.get(plate)) image.Draw(x, y, width, height, scale);
    const int mid = y + height / 2;
    if (const cSurface& symbol = kit.icon(info.icon)) symbol.DrawTinted(x + pad, mid - icon / 2, icon, icon, icon_color);
    if (label_w > 0) label->DrawSurface(x + pad + icon + px(6), mid - label->GetHeight() / 2);
    if (info.active) {
        if (const cSurface& pin = kit.icon("flag")) {
            int size = px(14);
            pin.DrawTinted(x + pad + icon + label_w + px(6), mid - size / 2, size, size, BRASS);
        }
    }
    area = SDL_Rect{x, y, width, height};

    if (for_sale) {
        // the price, or what is missing
        const bool show_price = !locked || info.lock_text.empty();
        const sColor tag_color = locked ? TEXT_300 : BG_900;
        cSurface& tag_text = text(show_price ? info.price : info.lock_text, locked ? *m_PlateFont : *m_PriceFont, tag_color);
        const int tag_icon = px(14);
        const int tag_w = px(10) + tag_icon + px(5) + (tag_text ? tag_text.GetWidth() : 0) + px(12);
        const int tag_y = y + height - px(4);
        const int tag_x = x + width / 2 - tag_w / 2;
        if (const cNineSlice& image = kit.get(locked ? "lock_tag" : "price_tag")) image.Draw(tag_x, tag_y, tag_w, px(TAG_H), scale);
        const int tag_mid = tag_y + px(TAG_H) / 2;
        if (const cSurface& symbol = kit.icon(locked ? "lock" : "coins")) {
            symbol.DrawTinted(tag_x + px(10), tag_mid - tag_icon / 2, tag_icon, tag_icon, locked ? TEXT_300 : BG_900);
        }
        if (tag_text) tag_text.DrawSurface(tag_x + px(10) + tag_icon + px(5), tag_mid - tag_text.GetHeight() / 2);
        SDL_Rect tag{tag_x, tag_y, tag_w, px(TAG_H)};
        SDL_GetRectUnion(&area, &tag, &area);
    }
    if (value_tag) draw_overlay_value(index, x + width / 2, y + height - px(4));
    draw_badges(info.badges, x + width / 2, y - px(4));
}

void cTownMap::draw_overlay_value(int index, int cx, int top) {
    const sTownLotInfo& info = m_Infos[index];
    const sTownLotStats& stats = info.stats;
    if (!building_overlay(m_Overlay) || !stats.known) return;
    std::string value;
    std::string icon = OVERLAYS[(int)m_Overlay].icon;
    sColor color = TEXT_100;
    float fraction = -1;
    switch (m_Overlay) {
        case ETownOverlay::PROFIT:
            value = (stats.profit > 0 ? "+" : "") + thousands(stats.profit);
            icon = stats.profit < 0 ? "loss" : "profit";
            color = stats.profit > 0 ? GAIN : (stats.profit < 0 ? LOSS : TEXT_300);
            break;
        case ETownOverlay::FILTH:
            value = std::to_string(stats.filth);
            color = stats.filth_high ? WARNING : TEXT_100;
            break;
        case ETownOverlay::SECURITY:
            value = std::to_string(stats.security);
            if (stats.security_low) {
                icon = "shield-low";
                color = WARNING;
            }
            break;
        case ETownOverlay::GIRLS:
            value = std::to_string(stats.girls) + " / " + std::to_string(stats.rooms);
            color = stats.girls > 0 ? TEXT_100 : TEXT_300;
            fraction = stats.rooms > 0 ? std::min(1.f, (float)stats.girls / (float)stats.rooms) : 0.f;
            break;
        default:
            return;
    }
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    cSurface& label = text(value, *m_PriceFont, color);
    const int icon_size = px(14);
    const int bar_w = fraction >= 0 ? px(26) : 0;
    const int width = px(10) + icon_size + px(5) + (label ? label.GetWidth() : 0) + (bar_w ? px(7) + bar_w : 0) + px(12);
    const int height = px(TAG_H);
    const int x = cx - width / 2;
    if (const cNineSlice& image = kit.get("lock_tag")) image.Draw(x, top, width, height, theme().ui_scale());
    const int mid = top + height / 2;
    if (const cSurface& symbol = kit.icon(icon)) symbol.DrawTinted(x + px(10), mid - icon_size / 2, icon_size, icon_size, color);
    int tx = x + px(10) + icon_size + px(5);
    if (label) label.DrawSurface(tx, mid - label.GetHeight() / 2);
    if (bar_w) {
        // how full the building is
        int bx = tx + (label ? label.GetWidth() : 0) + px(7);
        int bh = std::max(2, px(4));
        gfx.FillRect(SDL_Rect{bx, mid - bh / 2, bar_w, bh}, sColor{0x4A, 0x41, 0x55});
        int filled = (int)std::lround(bar_w * fraction);
        if (filled > 0) gfx.FillRect(SDL_Rect{bx, mid - bh / 2, filled, bh}, BRASS);
    }
    SDL_Rect tag{x, top, width, height};
    SDL_GetRectUnion(&m_LabelRects[index], &tag, &m_LabelRects[index]);
}

void cTownMap::draw_overlay_bar() {
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const SDL_Rect& vp = m_Camera.viewport();
    const int height = px(40);
    const int inner = px(32);
    const int pad = px(4);
    const int icon_size = px(16);

    cSurface& show = text("Show", *m_SubtitleFont, TEXT_300);
    cSurface& key = text("V", *m_SmallFont, TEXT_300);
    std::array<int, TOWN_OVERLAY_COUNT> widths{};
    int width = px(14) + show.GetWidth() + px(8);
    for (int i = 0; i < TOWN_OVERLAY_COUNT; ++i) {
        const bool current = i == (int)m_Overlay;
        cSurface& label = text(OVERLAYS[i].label, *m_PlateFont, current ? BRASS : TEXT_100);
        widths[i] = px(12) + (OVERLAYS[i].icon ? icon_size + px(6) : 0) + label.GetWidth() + px(12);
        width += widths[i];
    }
    const int key_w = std::max(px(20), key.GetWidth() + px(10));
    width += px(10) + key_w + px(10);
    const int x = vp.x + px(EDGE) + px(12);
    const int y = vp.y + px(EDGE);
    m_OverlayBar = SDL_Rect{x, y, width, height};
    if (const cNineSlice& track = kit.get("segment_track")) track.Draw(x, y, width, height, scale);
    const int mid = y + height / 2;
    show.DrawSurface(x + px(14), mid - show.GetHeight() / 2);
    int cx = x + px(14) + show.GetWidth() + px(8);
    for (int i = 0; i < TOWN_OVERLAY_COUNT; ++i) {
        const bool current = i == (int)m_Overlay;
        const bool hovered = i == m_HoveredOverlay || i == m_PressedOverlay;
        SDL_Rect r{cx, y + pad, widths[i], inner};
        m_OverlayRects[i] = r;
        const char* look = current ? "segment_active" : (hovered ? "segment_hover" : nullptr);
        if (look) {
            if (const cNineSlice& image = kit.get(look)) image.Draw(r.x, r.y, r.w, r.h, scale);
        }
        const sColor color = current ? BRASS : TEXT_100;
        int lx = r.x + px(12);
        if (OVERLAYS[i].icon) {
            if (const cSurface& symbol = kit.icon(OVERLAYS[i].icon)) symbol.DrawTinted(lx, mid - icon_size / 2, icon_size, icon_size, color);
            lx += icon_size + px(6);
        }
        cSurface& label = text(OVERLAYS[i].label, *m_PlateFont, color);
        label.DrawSurface(lx, mid - label.GetHeight() / 2);
        cx += widths[i];
    }
    // the key that goes through them
    gfx.FillRect(SDL_Rect{cx + px(5), mid - px(9), std::max(1, px(1)), px(18)}, RULE);
    SDL_Rect cap{cx + px(10), mid - px(10), key_w, px(20)};
    gfx.FillRect(cap, RULE);
    key.DrawSurface(cap.x + (cap.w - key.GetWidth()) / 2, mid - key.GetHeight() / 2);

    // what the numbers mean
    const char* caption = OVERLAYS[(int)m_Overlay].caption;
    if (caption && *caption) {
        cSurface& line = text(caption, *m_SubtitleFont, TEXT_100);
        const int ch = px(30);
        SDL_Rect pill{x, y + height + px(6), line.GetWidth() + px(28), ch};
        if (const cNineSlice& image = kit.get("field_pill")) image.Draw(pill.x, pill.y, pill.w, pill.h, scale);
        line.DrawSurface(pill.x + px(14), pill.y + (ch - line.GetHeight()) / 2);
        SDL_GetRectUnion(&m_OverlayBar, &pill, &m_OverlayBar);
    }
}

void cTownMap::draw_legend() {
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme().ui_scale();
    const SDL_Rect& vp = m_Camera.viewport();
    struct sEntry { const char* plate; const char* icon; std::string label; const sColor* color; };
    std::vector<sEntry> entries;
    if (m_Overlay == ETownOverlay::DISTRICTS && !m_DistrictKey.empty()) {
        // stage 6b: who holds the districts, in their colours
        for (const auto& entry : m_DistrictKey) entries.push_back({nullptr, nullptr, entry.label, &entry.color});
    } else {
        entries = {
                {"nameplate_owned", nullptr, "Yours", nullptr},
                {"nameplate_free", nullptr, "For sale", nullptr},
                {"lock_tag", "lock", "Not yet affordable", nullptr},
                {"nameplate_civic", nullptr, "Town", nullptr},
        };
    }
    const int swatch_w = px(24);
    const int swatch_h = px(18);
    const int gap = px(16);
    std::vector<cSurface*> labels;
    int width = px(18);
    for (const auto& entry : entries) {
        labels.push_back(&text(entry.label, *m_SubtitleFont, TEXT_300));
        width += swatch_w + px(8) + labels.back()->GetWidth() + gap;
    }
    cSurface& help = text("Drag to move \u00B7 Wheel to zoom \u00B7 Click a building", *m_SubtitleFont, TEXT_300);
    // the checkbox for the names, between the colours and the help
    cSurface& names = text("Building names", *m_SubtitleFont, m_ShowNames ? TEXT_100 : TEXT_300);
    const int box = px(20);
    const int names_w = box + px(8) + names.GetWidth();
    width += px(4) + names_w + gap;
    // the help gives way if the buttons beside the bar leave no room for it, e.g. for a long list of rivals
    const int help_w = px(4) + help.GetWidth();
    const bool show_help = width + help_w + px(18) <= vp.w - 2 * px(LEGEND_SIDE);
    width += show_help ? help_w + px(18) : px(2);
    const int height = px(36);
    const int x = vp.x + (vp.w - width) / 2;
    const int y = vp.y + vp.h - px(EDGE) - height - px(6);
    m_LegendRect = SDL_Rect{x, y, width, height};
    if (const cNineSlice& pill = kit.get("field_pill")) pill.Draw(x, y, width, height, scale);
    const int mid = y + height / 2;
    int cx = x + px(18);
    for (std::size_t i = 0; i < labels.size(); ++i) {
        if (entries[i].color) {
            window_manager().GetGraphics().FillRect(SDL_Rect{cx, mid - swatch_h / 2, swatch_w, swatch_h}, *entries[i].color);
        } else if (const cNineSlice& plate = kit.get(entries[i].plate)) {
            plate.Draw(cx, mid - swatch_h / 2, swatch_w, swatch_h, scale);
        }
        if (entries[i].icon) {
            if (const cSurface& icon = kit.icon(entries[i].icon)) {
                int size = px(11);
                icon.DrawTinted(cx + (swatch_w - size) / 2, mid - size / 2, size, size, TEXT_300);
            }
        }
        cx += swatch_w + px(8);
        labels[i]->DrawSurface(cx, mid - labels[i]->GetHeight() / 2);
        cx += labels[i]->GetWidth() + gap;
    }
    auto rule = [&](int at) {
        window_manager().GetGraphics().FillRect(SDL_Rect{at, mid - px(9), std::max(1, px(1)), px(18)}, RULE);
    };
    rule(cx - gap / 2);
    cx += px(4);
    m_NamesRect = SDL_Rect{cx - px(6), y, names_w + px(12), height};
    const bool hovered = m_PressedNames || inside(m_NamesRect, m_MouseX, m_MouseY);
    if (const cNineSlice& image = kit.get(m_ShowNames ? "checkbox_on" : (hovered ? "checkbox_off_hover" : "checkbox_off"))) {
        image.Draw(cx, mid - box / 2, box, box, scale);
    }
    names.DrawSurface(cx + box + px(8), mid - names.GetHeight() / 2);
    cx += names_w + gap;
    if (show_help) {
        rule(cx - gap / 2);
        help.DrawSurface(cx + px(4), mid - help.GetHeight() / 2);
    }
}

void cTownMap::Draw(std::uint32_t now) {
    load();
    if (!m_Images) return;
    m_Camera.Update(now);
    // the cache is only emptied here, while nobody holds on to its text
    if (m_TextCache.size() > 600) m_TextCache.clear();
    CGraphics& gfx = window_manager().GetGraphics();
    SDL_Renderer* renderer = gfx.GetRenderer();
    const SDL_Rect& vp = m_Camera.viewport();
    if (vp.w <= 0 || vp.h <= 0) return;

    SDL_Rect previous_clip;
    SDL_GetRenderClipRect(renderer, &previous_clip);
    const bool had_clip = SDL_RenderClipEnabled(renderer);
    SDL_SetRenderClipRect(renderer, &vp);

    if (m_Life) {
        // (the day does not begin again with a new week: a player who is quick would never see the night)
        if (m_Morning == 0) m_Morning = std::max(1u, now);
        sTownWeather weather = town_weather(m_Date[0], m_Date[1], m_Date[2]);
        set_town_light(now - m_Morning, weather);
        m_Life->SetWeather(m_FixedWeather ? *m_FixedWeather : weather);
        m_Life->Begin(m_Camera);
    }
    gfx.FillRect(vp, BG_900);
    draw_background(now);
    // stage 6b: the buildings and the decor in one order, from the back to the front
    std::size_t next_decor = 0;
    for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
        const sTownLot& lot = m_Layout.lots[i];
        if (lot.kind == ETownLotKind::DISTRICT) continue;
        while (next_decor < m_Layout.decor.size() && m_Layout.decor[next_decor].sort_y < lot.sort_y) {
            draw_decor(m_Layout.decor[next_decor++]);
        }
        if (i < (int)m_Infos.size() && m_Infos[i].state != ETownLotState::HIDDEN) draw_lot(i, now);
    }
    while (next_decor < m_Layout.decor.size()) draw_decor(m_Layout.decor[next_decor++]);
    if (m_Life) m_Life->End(m_Camera, now);
    // stage 6b: the districts: their colours in the Districts overlay, the outline of the one in focus
    if (m_Overlay == ETownOverlay::DISTRICTS) draw_district_tints();
    for (int i : {m_Hovered, m_Selected}) {
        if (i >= 0 && i < (int)m_Layout.lots.size() && m_Layout.lots[i].kind == ETownLotKind::DISTRICT) {
            draw_district_outline(i, sColor{0xFF, 0xE2, 0xA0}, i == m_Selected ? 230 : 170);
        }
    }
    m_LabelRects.assign(m_Layout.lots.size(), SDL_Rect{0, 0, 0, 0});
    for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
        if (i < (int)m_Infos.size() && m_Infos[i].state != ETownLotState::HIDDEN) draw_label(i);
    }
    if (m_ShowNames && m_Camera.zoom() < MEDALLION_ZOOM) {
        // after all medallions, so that none of them covers a name
        for (int i = 0; i < (int)m_Layout.lots.size(); ++i) {
            if (m_Layout.lots[i].kind == ETownLotKind::DISTRICT) continue;
            if (i < (int)m_Infos.size() && m_Infos[i].state != ETownLotState::HIDDEN) draw_medallion_name(i);
        }
    }
    draw_legend();
    draw_overlay_bar();

    SDL_SetRenderClipRect(renderer, had_clip ? &previous_clip : nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The card
// ---------------------------------------------------------------------------------------------------------------------

void cTownMap::Select(int lot) {
    if (lot < 0 || lot >= (int)m_Infos.size() || m_Infos[lot].state == ETownLotState::HIDDEN) {
        CloseCard();
        return;
    }
    m_Selected = lot;
    m_HoveredAction = -1;
    m_HoveredClose = false;
    m_PressedAction = -1;
    m_PressedClose = false;
    layout_card();
}

void cTownMap::CloseCard() {
    m_Selected = -1;
    m_CardPieces.clear();
    m_ActionRects.clear();
    m_ActionLabels.clear();
    m_ActionKeys.clear();
    m_HoveredAction = -1;
    m_PressedAction = -1;
    m_HoveredClose = false;
    m_PressedClose = false;
}

void cTownMap::layout_card() {
    m_CardPieces.clear();
    m_ActionRects.clear();
    m_ActionLabels.clear();
    m_ActionKeys.clear();
    m_FactRects.clear();
    m_CardBadges.clear();
    m_CardBadgeAt.clear();
    if (m_Selected < 0) return;
    const sTownLotInfo& info = m_Infos[m_Selected];
    const int pad = px(CARD_PAD);
    const int width = px(CARD_W);
    const int inner = width - 2 * pad;

    auto add = [&](cSurface surface, int x, int y) {
        int h = surface ? surface.GetHeight() : 0;
        if (surface) m_CardPieces.push_back({std::move(surface), x, y});
        return h;
    };
    auto render = [&](cFont& font, const std::string& value, const sColor& color) {
        font.SetColor(color);
        return value.empty() ? cSurface{} : font.RenderText(value);
    };
    auto add_lines = [&](cFont& font, const std::string& value, const sColor& color, int x, int y, int max_width,
                         std::size_t max_lines) {
        auto lines = font.break_lines(value, max_width);
        for (std::size_t i = 0; i < lines.size() && i < max_lines; ++i) {
            std::string shown = lines[i];
            if (i + 1 == max_lines && lines.size() > max_lines) shown += "\u2026";
            add(render(font, shown, color), x, y);
            y += font.GetFontLineSkip();
        }
        return y;
    };

    // the building, what it is and whose
    const int medal = px(CARD_MEDALLION);
    const int title_x = pad + medal + px(14);
    const int title_w = width - title_x - pad - px(28);
    int y = pad;
    int text_y = y + px(2);
    text_y = add_lines(*m_TitleFont, info.title, TEXT_100, title_x, text_y, title_w, 2);
    // e.g. "Brothel · Active building"; a building for sale is called by its type already
    std::string subtitle = info.type == info.title ? std::string() : info.type;
    if (!info.status.empty()) subtitle += (subtitle.empty() ? "" : " \u00B7 ") + info.status;
    text_y = add_lines(*m_SubtitleFont, subtitle, info.state == ETownLotState::OWNED ? BRASS : TEXT_300,
                       title_x, text_y + px(2), title_w, 2);
    y = std::max(y + medal, text_y) + px(14);

    // what it is for
    if (!info.description.empty()) {
        y = add_lines(*m_BodyFont, info.description, TEXT_100, pad, y, inner, DESCRIPTION_LINES) + px(12);
    }

    // the numbers
    if (!info.facts.empty()) {
        const int column = (inner - px(12)) / 2;
        int row_y = y;
        for (std::size_t i = 0; i < info.facts.size(); ++i) {
            const sTownFact& fact = info.facts[i];
            int x = pad + (int)(i % 2) * (column + px(12));
            if (i % 2 == 0 && i > 0) row_y += m_SubtitleFont->GetFontLineSkip() + m_ValueFont->GetFontLineSkip() + px(10);
            add(render(*m_SubtitleFont, fact.label, TEXT_300), x, row_y);
            // a long value, such as a rival's name, is cut so it does not run into the next column
            std::string value = fact.value;
            int w = 0, h = 0;
            m_ValueFont->GetSize(value, w, h);
            if (w > column) {
                while (!value.empty()) {
                    // the last whole UTF-8 character: its continuation bytes, then its first byte
                    while (!value.empty() && (static_cast<unsigned char>(value.back()) & 0xC0) == 0x80) value.pop_back();
                    if (!value.empty()) value.pop_back();
                    while (!value.empty() && value.back() == ' ') value.pop_back();
                    m_ValueFont->GetSize(value + "\u2026", w, h);
                    if (w <= column) break;
                }
                value += "\u2026";
            }
            add(render(*m_ValueFont, value, fact.color), x, row_y + m_SubtitleFont->GetFontLineSkip());
            m_FactRects.push_back(SDL_Rect{x, row_y, column, 0});
        }
        y = row_y + m_SubtitleFont->GetFontLineSkip() + m_ValueFont->GetFontLineSkip() + px(14);
    }

    // stage 5b: a short list, e.g. a rival's best girls: the name left, cut to fit, the value right
    if (!info.list.empty()) {
        if (!info.list_title.empty()) {
            add(render(*m_SubtitleFont, info.list_title, TEXT_300), pad, y);
            y += m_SubtitleFont->GetFontLineSkip() + px(2);
        }
        for (const sTownFact& line : info.list) {
            int value_w = 0, h = 0;
            m_SubtitleFont->GetSize(line.value, value_w, h);
            const int name_w = inner - value_w - px(10);
            std::string name = line.label;
            int w = 0;
            m_BodyFont->GetSize(name, w, h);
            if (w > name_w) {
                while (!name.empty()) {
                    while (!name.empty() && (static_cast<unsigned char>(name.back()) & 0xC0) == 0x80) name.pop_back();
                    if (!name.empty()) name.pop_back();
                    m_BodyFont->GetSize(name + "\u2026", w, h);
                    if (w <= name_w) break;
                }
                name += "\u2026";
            }
            const int skip = std::max(m_BodyFont->GetFontLineSkip(), m_SubtitleFont->GetFontLineSkip());
            add(render(*m_BodyFont, name, line.color), pad, y);
            add(render(*m_SubtitleFont, line.value, TEXT_300), pad + inner - value_w,
                y + (skip - m_SubtitleFont->GetFontLineSkip()) / 2);
            y += skip + px(2);
        }
        y += px(10);
    }

    // what it gives the other buildings, who works there
    for (const auto& note : info.notes) {
        add(render(*m_SubtitleFont, note.title, TEXT_300), pad, y);
        y += m_SubtitleFont->GetFontLineSkip() + px(2);
        y = add_lines(*m_BodyFont, note.text, TEXT_100, pad, y, inner, info.notes.size() == 1 ? OWN_NOTE_LINES : NOTE_LINES) + px(10);
    }

    // what needs attention
    for (ETownBadge badge : info.badges) {
        m_CardBadges.push_back(badge);
        m_CardBadgeAt.push_back(SDL_Point{pad, y});
        int line = add_lines(*m_BodyFont, town_badge_text(badge), TEXT_100, pad + px(BADGE) + px(10),
                             y + (px(BADGE) - m_BodyFont->GetFontLineSkip()) / 2, inner - px(BADGE) - px(10), 2);
        y = std::max(y + px(BADGE), line) + px(6);
    }
    if (!info.badges.empty()) y += px(6);

    // what it lacks
    if (!info.need.empty()) y = add_lines(*m_BodyFont, info.need, WARNING, pad, y, inner, 3) + px(10);

    // why it cannot be bought
    if (!info.requirement.empty()) {
        m_CardBadges.push_back(ETownBadge::CRITICAL);
        m_CardBadgeAt.push_back(SDL_Point{-1, y});   // a lock, see DrawCard
        y = add_lines(*m_BodyFont, info.requirement, LOSS, pad + px(16) + px(10), y, inner - px(26), 4) + px(14);
    }

    // the buttons: the first one across, the others below it side by side, as many in a row as their words leave room for
    const int button_h = px(BUTTON_H);
    const int gap = px(8);
    const int count = (int)info.actions.size();
    auto width_in_row = [&](int in_row) { return (inner - (in_row - 1) * gap) / in_row; };
    auto fits = [&](int first, int in_row) {
        for (int i = first; i < first + in_row; ++i) {
            int label_w = 0, key_w = 0, h = 0;
            m_ButtonFont->GetSize(info.actions[i].label, label_w, h);
            m_SubtitleFont->GetSize(info.actions[i].key, key_w, h);
            if (label_w + px(8) + key_w + px(24) > width_in_row(in_row)) return false;
        }
        return true;
    };
    int row_start = 0, in_row = 1;
    for (int i = 0; i < count; ++i) {
        const sTownLotAction& action = info.actions[i];
        if (i == row_start + in_row) {
            row_start = i;
            in_row = count - i;
            while (in_row > 1 && !fits(i, in_row)) --in_row;
        }
        const int w = width_in_row(in_row);
        const SDL_Rect r{pad + (i - row_start) * (w + gap), y, w, button_h};
        if (i + 1 == row_start + in_row) y += button_h + px(8);
        m_ActionRects.push_back(r);
        const sColor label_color = i == 0 ? (action.enabled ? BG_900 : TEXT_300) : (action.enabled ? TEXT_100 : TEXT_300);
        cSurface label = render(*m_ButtonFont, action.label, label_color);
        cSurface key = render(*m_SubtitleFont, action.key, i == 0 && action.enabled ? sColor{0x4A, 0x3A, 0x1E} : TEXT_300);
        int label_w = label ? label.GetWidth() : 0;
        int key_w = key ? key.GetWidth() + px(8) : 0;
        int start = r.x + (r.w - label_w - key_w) / 2;
        if (label) m_ActionLabels.push_back({std::move(label), start, r.y + (r.h - m_ButtonFont->GetFontLineSkip()) / 2});
        else m_ActionLabels.push_back({cSurface{}, 0, 0});
        if (key) m_ActionKeys.push_back({std::move(key), start + label_w + px(8), r.y + (r.h - m_SubtitleFont->GetFontLineSkip()) / 2});
        else m_ActionKeys.push_back({cSurface{}, 0, 0});
    }
    y += px(2);
    if (info.actions.empty()) y += px(6);
    m_CardRect = SDL_Rect{0, 0, width, y + pad - px(10)};
}

SDL_Rect cTownMap::CloseRect() const {
    SDL_Rect card = CardRect();
    if (card.w == 0) return card;
    const int size = px(28);
    return SDL_Rect{card.x + card.w - px(CARD_PAD) - size + px(8), card.y + px(CARD_PAD) - px(8), size, size};
}

SDL_Rect cTownMap::ActionRect(int index) const {
    SDL_Rect card = CardRect();
    if (card.w == 0 || index < 0 || index >= (int)m_ActionRects.size()) return SDL_Rect{0, 0, 0, 0};
    SDL_Rect r = m_ActionRects[index];
    r.x += card.x;
    r.y += card.y;
    return r;
}

SDL_Rect cTownMap::CardRect() const {
    if (m_Selected < 0 || m_CardRect.w == 0) return SDL_Rect{0, 0, 0, 0};
    const sTownLot& lot = m_Layout.lots[m_Selected];
    const SDL_Rect& vp = m_Camera.viewport();
    const int w = m_CardRect.w;
    const int h = m_CardRect.h;
    float left = lot.polygon[0].x;
    float right = lot.polygon[0].x;
    for (const auto& p : lot.polygon) {
        left = std::min(left, p.x);
        right = std::max(right, p.x);
    }
    // next to the building, on the side where it fits
    SDL_FPoint a = m_Camera.ToScreen(left, lot.y - lot.height / 2);
    SDL_FPoint b = m_Camera.ToScreen(right, lot.y - lot.height / 2);
    const int edge = px(EDGE);
    int x = (int)std::lround(b.x) - px(CARD_GAP) / 2;
    if (x + w > vp.x + vp.w - edge) x = (int)std::lround(a.x) + px(CARD_GAP) / 2 - w;
    if (x < vp.x + edge) x = vp.x + vp.w - edge - w;
    x = std::max(vp.x + edge, x);
    int y = (int)std::lround(a.y) - h / 2;
    y = std::max(vp.y + edge, std::min(y, vp.y + vp.h - edge - h));
    return SDL_Rect{x, y, w, h};
}

bool cTownMap::CardContains(int x, int y) const {
    return inside(CardRect(), x, y);
}

void cTownMap::DrawCard() {
    if (m_Selected < 0 || !m_Images) return;
    const sTownLotInfo& info = m_Infos[m_Selected];
    cUIKit& kit = window_manager().GetUIKit();
    CGraphics& gfx = window_manager().GetGraphics();
    const float scale = theme().ui_scale();
    const SDL_Rect r = CardRect();
    if (r.w == 0) return;

    if (const cNineSlice& shadow = kit.get("shadow_e2_r12")) shadow.Draw(r.x, r.y, r.w, r.h, scale);
    if (const cNineSlice& card = kit.get("card")) card.Draw(r.x, r.y, r.w, r.h, scale);
    else gfx.FillRect(r, BG_900);

    const char* state = info.state == ETownLotState::OWNED ? "owned"
                        : (info.state == ETownLotState::FOR_SALE || info.state == ETownLotState::LOCKED ? "free" : "neutral");
    if (const cNineSlice& medal = kit.get("medallion_" + info.medallion + "_" + state)) {
        medal.Draw(r.x + px(CARD_PAD), r.y + px(CARD_PAD), px(CARD_MEDALLION), px(CARD_MEDALLION), scale);
    }
    for (const auto& piece : m_CardPieces) {
        if (piece.surface) piece.surface.DrawSurface(r.x + piece.x, r.y + piece.y);
    }
    for (std::size_t i = 0; i < m_CardBadges.size(); ++i) {
        const SDL_Point& at = m_CardBadgeAt[i];
        if (at.x < 0) {
            if (const cSurface& lock = kit.icon("lock")) {
                int size = px(16);
                lock.DrawTinted(r.x + px(CARD_PAD), r.y + at.y + px(2), size, size, LOSS);
            }
            continue;
        }
        if (const cNineSlice& badge = kit.get(town_badge_image(m_CardBadges[i]))) {
            badge.Draw(r.x + at.x, r.y + at.y, px(BADGE), px(BADGE), scale);
        }
    }

    // close
    SDL_Rect close = CloseRect();
    if (m_HoveredClose) {
        if (const cNineSlice& hover = kit.get("btn_ghost_hover_s")) hover.Draw(close.x, close.y, close.w, close.h, scale);
    }
    if (const cSurface& cross = kit.icon("close")) {
        int size = px(16);
        cross.DrawTinted(close.x + (close.w - size) / 2, close.y + (close.h - size) / 2, size, size,
                         m_HoveredClose ? TEXT_100 : TEXT_300);
    }

    // buttons
    for (std::size_t i = 0; i < info.actions.size() && i < m_ActionRects.size(); ++i) {
        const sTownLotAction& action = info.actions[i];
        SDL_Rect b = ActionRect((int)i);
        std::string style = i == 0 ? "btn_primary_" : "btn_secondary_";
        std::string look = !action.enabled ? "disabled"
                           : ((int)i == m_PressedAction && (int)i == m_HoveredAction ? "pressed"
                              : ((int)i == m_HoveredAction ? "hover" : "normal"));
        if (const cNineSlice& image = kit.get(style + look + "_m")) image.Draw(b.x, b.y, b.w, b.h, scale);
        const sPiece& label = m_ActionLabels[i];
        if (label.surface) label.surface.DrawSurface(r.x + label.x, r.y + label.y);
        const sPiece& key = m_ActionKeys[i];
        if (key.surface && action.enabled) key.surface.DrawSurface(r.x + key.x, r.y + key.y);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------------------------------------------------

void cTownMap::run_action(int index) {
    if (m_Selected < 0 || index < 0 || index >= (int)m_Infos[m_Selected].actions.size()) return;
    const sTownLotAction action = m_Infos[m_Selected].actions[index];
    if (!action.enabled || !m_ActionFn) return;
    const int lot = m_Selected;
    m_ActionFn(m_Layout.lots[lot], action.id);
}

bool cTownMap::MouseDown(int x, int y, std::uint32_t now) {
    m_MouseX = x;
    m_MouseY = y;
    if (CardContains(x, y)) {
        m_PressedClose = inside(CloseRect(), x, y);
        m_PressedAction = -1;
        for (int i = 0; i < (int)m_ActionRects.size(); ++i) {
            if (inside(ActionRect(i), x, y)) m_PressedAction = i;
        }
        return true;
    }
    if (inside(m_OverlayBar, x, y)) {
        m_PressedOverlay = overlay_at(x, y);
        return true;
    }
    if (inside(m_NamesRect, x, y)) {
        m_PressedNames = true;
        return true;
    }
    if (!inside(m_Camera.viewport(), x, y)) return false;
    m_Pressed = true;
    m_Dragging = false;
    m_PressX = m_LastX = x;
    m_PressY = m_LastY = y;
    return true;
}

bool cTownMap::MouseUp(int x, int y, std::uint32_t now) {
    m_MouseX = x;
    m_MouseY = y;
    if (m_PressedClose || m_PressedAction >= 0) {
        bool close = m_PressedClose && inside(CloseRect(), x, y);
        int action = m_PressedAction >= 0 && inside(ActionRect(m_PressedAction), x, y) ? m_PressedAction : -1;
        m_PressedClose = false;
        m_PressedAction = -1;
        if (close) CloseCard();
        else if (action >= 0) run_action(action);
        return true;
    }
    if (m_PressedNames) {
        m_PressedNames = false;
        if (inside(m_NamesRect, x, y)) {
            m_ShowNames = !m_ShowNames;
            if (m_NamesFn) m_NamesFn(m_ShowNames);
        }
        return true;
    }
    if (m_PressedOverlay >= 0 || (!m_Pressed && inside(m_OverlayBar, x, y))) {
        if (m_PressedOverlay >= 0 && overlay_at(x, y) == m_PressedOverlay) m_Overlay = (ETownOverlay)m_PressedOverlay;
        m_PressedOverlay = -1;
        return true;
    }
    if (!m_Pressed) return CardContains(x, y);
    m_Pressed = false;
    if (m_Dragging) {
        m_Dragging = false;
        return true;
    }
    int lot = LotAt(x, y);
    if (lot < 0) {
        CloseCard();
        m_LastClickLot = -1;
        return true;
    }
    const sTownLotInfo& info = m_Infos[lot];
    // a double click does what the card's first button does; buying always goes through the card
    const bool quick = info.state == ETownLotState::OWNED || info.state == ETownLotState::SERVICE;
    if (lot == m_LastClickLot && now - m_LastClickTime <= DOUBLE_CLICK && quick && !info.actions.empty()) {
        m_LastClickLot = -1;
        Select(lot);
        run_action(0);
        return true;
    }
    Select(lot);
    m_LastClickLot = lot;
    m_LastClickTime = now;
    return true;
}

void cTownMap::MouseMove(int x, int y) {
    m_MouseX = x;
    m_MouseY = y;
    if (m_Pressed) {
        if (!m_Dragging && (std::abs(x - m_PressX) > px(DRAG_START) || std::abs(y - m_PressY) > px(DRAG_START))) {
            m_Dragging = true;
            m_LastX = m_PressX;
            m_LastY = m_PressY;
        }
        if (m_Dragging) {
            m_Camera.PanBy((float)(x - m_LastX), (float)(y - m_LastY));
            m_LastX = x;
            m_LastY = y;
            m_Hovered = -1;
            return;
        }
    }
    m_HoveredClose = false;
    m_HoveredAction = -1;
    m_HoveredOverlay = -1;
    if (CardContains(x, y)) {
        m_Hovered = -1;
        m_HoveredClose = inside(CloseRect(), x, y);
        for (int i = 0; i < (int)m_ActionRects.size(); ++i) {
            if (inside(ActionRect(i), x, y) && m_Infos[m_Selected].actions[i].enabled) m_HoveredAction = i;
        }
        return;
    }
    if (inside(m_OverlayBar, x, y)) {
        m_Hovered = -1;
        m_HoveredOverlay = overlay_at(x, y);
        return;
    }
    m_Hovered = LotAt(x, y);
}

bool cTownMap::Wheel(int x, int y, bool down, std::uint32_t now) {
    if (CardContains(x, y) || inside(m_OverlayBar, x, y)) return true;
    if (!inside(m_Camera.viewport(), x, y)) return false;
    m_Camera.Step(down ? -1 : 1, (float)x, (float)y, now);
    return true;
}

bool cTownMap::Key(const sKeyPress& key, std::uint32_t now) {
    const SDL_Rect& vp = m_Camera.viewport();
    const float cx = vp.x + vp.w / 2.f;
    const float cy = vp.y + vp.h / 2.f;
    if (m_Selected >= 0) {
        const auto& actions = m_Infos[m_Selected].actions;
        if (key.sym == SDLK_ESCAPE) {
            CloseCard();
            return true;
        }
        if ((key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER) && !actions.empty()) {
            if (!actions[0].careful) run_action(0);
            return true;
        }
        for (int i = 0; i < (int)actions.size(); ++i) {
            if (actions[i].keycode != SDLK_UNKNOWN && actions[i].keycode == key.sym) {
                run_action(i);
                return true;
            }
        }
    }
    switch (key.sym) {
        case SDLK_PLUS:
        case SDLK_EQUALS:
        case SDLK_KP_PLUS:
            m_Camera.Step(1, cx, cy, now);
            return true;
        case SDLK_MINUS:
        case SDLK_KP_MINUS:
            m_Camera.Step(-1, cx, cy, now);
            return true;
        case SDLK_HOME:
        case SDLK_SPACE:
            for (int i = 0; i < (int)m_Infos.size(); ++i) {
                if (m_Infos[i].active) {
                    CenterOnLot(i);
                    break;
                }
            }
            return true;
        case SDLK_V:
            if (key.mod & SDL_KMOD_SHIFT) m_Overlay = ETownOverlay::NAMES;
            else CycleOverlay();
            return true;
        // these pan while they are held, see PanHeld
        case SDLK_LEFT: case SDLK_RIGHT: case SDLK_UP: case SDLK_DOWN:
        case SDLK_A: case SDLK_D: case SDLK_W: case SDLK_S:
            return true;
        default:
            return false;
    }
}

void cTownMap::PanHeld(float dx, float dy, float seconds, bool fast) {
    if (dx == 0 && dy == 0) return;
    const float distance = KEY_PAN_SPEED * (fast ? 2.f : 1.f) * std::min(seconds, 0.1f);
    // the keys move the view, so the map goes the other way
    m_Camera.PanBy(-dx * distance, -dy * distance);
}

bool cTownMap::TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const {
    if (m_Dragging || CardContains(x, y)) return false;
    if (inside(m_OverlayBar, x, y)) {
        int choice = overlay_at(x, y);
        if (choice < 0) return false;
        key = &m_OverlayRects[choice];
        content.title = choice == 0 ? "Names only" : OVERLAYS[choice].label;
        content.body = std::string(OVERLAYS[choice].tooltip) + "\nV shows the next one, Shift+V only the names.";
        content.shortcut.clear();
        return true;
    }
    if (inside(m_NamesRect, x, y)) {
        key = &m_NamesRect;
        content.title = "Building names";
        content.body = "Writes the names of the buildings on the map. Without them, only the icons show; rest the mouse "
                       "on a building to see its name.";
        content.shortcut.clear();
        return true;
    }
    int lot = LotAt(x, y);
    if (lot < 0 || lot == m_Selected) return false;
    const sTownLotInfo& info = m_Infos[lot];
    key = &m_Layout.lots[lot];
    content.title = info.title;
    std::string body = info.type;
    if (!info.status.empty()) body += (body.empty() ? "" : " \u00B7 ") + info.status;
    if (!info.price.empty()) body += " \u00B7 " + info.price + " gold";
    if (!info.lock_text.empty()) body += "\n" + info.lock_text + ".";
    body += "\nClick for details";
    const bool quick = info.state == ETownLotState::OWNED || info.state == ETownLotState::SERVICE;
    if (quick && !info.actions.empty() && info.actions.front().enabled) {
        body += ", double-click to " + lower_first(info.actions.front().label);
    }
    body += ".";
    content.body = body;
    content.shortcut.clear();
    return true;
}
