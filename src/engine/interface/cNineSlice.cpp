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

#include "interface/cNineSlice.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "utils/DirPath.h"
#include "xml/util.h"
#include "xml/getattr.h"
#include "CLog.h"
#include <tinyxml2.h>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
    /// Makes `a + b` fit into `size`, keeping their ratio.
    void fit_corners(int& a, int& b, int size) {
        int total = a + b;
        if(total > size && total > 0) {
            a = (a * size) / total;
            b = size - a;
        }
    }

    /// Reads "left top right bottom" from an attribute.
    sInsets read_insets(const tinyxml2::XMLElement& el, const char* attribute) {
        sInsets result;
        if(const char* text = el.Attribute(attribute)) {
            std::istringstream stream(text);
            stream >> result.left >> result.top >> result.right >> result.bottom;
            if(stream.fail()) {
                throw std::runtime_error(std::string("Expected four numbers in attribute ") + attribute);
            }
        }
        return result;
    }
}

std::vector<sSlicePiece> nine_slice_pieces(int image_w, int image_h, const sInsets& slice,
                                           const SDL_Rect& target, sInsets corners) {
    fit_corners(corners.left, corners.right, std::max(0, target.w));
    fit_corners(corners.top, corners.bottom, std::max(0, target.h));

    const int sx[4] = {0, slice.left, image_w - slice.right, image_w};
    const int sy[4] = {0, slice.top, image_h - slice.bottom, image_h};
    const int dx[4] = {target.x, target.x + corners.left, target.x + target.w - corners.right, target.x + target.w};
    const int dy[4] = {target.y, target.y + corners.top, target.y + target.h - corners.bottom, target.y + target.h};

    std::vector<sSlicePiece> pieces;
    pieces.reserve(9);
    for(int row = 0; row < 3; ++row) {
        for(int col = 0; col < 3; ++col) {
            SDL_Rect src{sx[col], sy[row], sx[col + 1] - sx[col], sy[row + 1] - sy[row]};
            SDL_Rect dst{dx[col], dy[row], dx[col + 1] - dx[col], dy[row + 1] - dy[row]};
            if(src.w <= 0 || src.h <= 0 || dst.w <= 0 || dst.h <= 0)
                continue;
            pieces.push_back({src, dst});
        }
    }
    return pieces;
}

cNineSlice::cNineSlice(cSurface image, sInsets slice, sInsets outset, int pixel_ratio) :
    m_Image(std::move(image)), m_Slice(slice), m_Outset(outset), m_PixelRatio(pixel_ratio) {
}

void cNineSlice::Draw(int x, int y, int width, int height, float scale) const {
    if(!m_Image) return;
    auto px = [scale](int layout) { return static_cast<int>(std::lround(layout * scale)); };

    SDL_Rect target{x - px(m_Outset.left), y - px(m_Outset.top),
                    width + px(m_Outset.left) + px(m_Outset.right),
                    height + px(m_Outset.top) + px(m_Outset.bottom)};
    sInsets source{m_Slice.left * m_PixelRatio, m_Slice.top * m_PixelRatio,
                   m_Slice.right * m_PixelRatio, m_Slice.bottom * m_PixelRatio};
    sInsets corners{px(m_Slice.left), px(m_Slice.top), px(m_Slice.right), px(m_Slice.bottom)};

    for(auto& piece : nine_slice_pieces(m_Image.GetWidth(), m_Image.GetHeight(), source, target, corners)) {
        SDL_Rect clip = piece.src;
        m_Image.DrawScaled(piece.dst.x, piece.dst.y, piece.dst.w, piece.dst.h, &clip);
    }
}

// ---------------------------------------------------------------------------------------------------------------------

cUIKit::cUIKit(CGraphics& gfx, const cTheme& theme) : m_GFX(&gfx), m_Theme(&theme) {
}

void cUIKit::load_index() {
    m_IndexLoaded = true;
    std::string index_file = m_Theme->get_image("Kit", "kit.xml");
    try {
        auto doc = LoadXMLDocument(index_file);
        for(auto& el : IterateChildElements(*doc->RootElement(), "Image")) {
            try {
                std::string name = GetStringAttribute(el, "Name");
                m_Index[name] = sEntry{read_insets(el, "Slice"), read_insets(el, "Outset")};
            } catch (std::runtime_error& error) {
                g_LogFile.error("interface", "Bad entry in ", index_file, " (line ", el.GetLineNum(), "): ",
                                error.what());
            }
        }
    } catch (std::runtime_error& error) {
        g_LogFile.error("interface", "Could not load the UI kit from ", index_file, ": ", error.what());
    }
}

bool cUIKit::has(const std::string& name) {
    if(!m_IndexLoaded) load_index();
    return m_Index.count(name) != 0;
}

const cNineSlice& cUIKit::get(const std::string& name) {
    auto found = m_Loaded.find(name);
    if(found != m_Loaded.end())
        return found->second;

    if(!m_IndexLoaded) load_index();
    cNineSlice& result = m_Loaded[name];
    auto entry = m_Index.find(name);
    if(entry == m_Index.end()) {
        g_LogFile.error("interface", "The UI kit has no image called '", name, "'");
        return result;
    }

    int ratio = m_Theme->ui_scale() > 1.25f ? 2 : 1;
    std::string file = name + (ratio == 2 ? "@2x.png" : ".png");
    try {
        sLoadImageParams params;
        params.Transparency = true;
        auto image = m_GFX->LoadImage(m_Theme->get_image("Kit", file), params);
        result = cNineSlice(std::move(image), entry->second.slice, entry->second.outset, ratio);
    } catch (std::exception& error) {
        g_LogFile.error("interface", "Could not load UI kit image ", file, ": ", error.what());
    }
    return result;
}

const cSurface& cUIKit::icon(const std::string& name) {
    auto found = m_Icons.find(name);
    if(found != m_Icons.end())
        return found->second;

    cSurface& result = m_Icons[name];
    std::string file = name + (m_Theme->ui_scale() > 1.25f ? "@2x.png" : ".png");
    try {
        sLoadImageParams params;
        params.Transparency = true;
        result = m_GFX->LoadImage(m_Theme->get_image("KitIcons", file), params);
    } catch (std::exception& error) {
        g_LogFile.error("interface", "Could not load UI kit icon ", file, ": ", error.what());
    }
    return result;
}
