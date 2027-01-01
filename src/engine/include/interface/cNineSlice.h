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

#ifndef WM_CNINESLICE_H
#define WM_CNINESLICE_H

#include <string>
#include <unordered_map>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "interface/cSurface.h"
#include "interface/fwd.hpp"

/// Distances from the four edges of a rectangle, in pixels.
struct sInsets {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

/// One of the nine pieces of a 9-slice image: the part of the image (`src`) and where it is drawn (`dst`).
struct sSlicePiece {
    SDL_Rect src;
    SDL_Rect dst;
};

/*!
 * \brief Splits an image into the nine pieces that cover `target`.
 * \details The corners keep their size, the edges stretch along one axis and the centre along both. If the target
 * is smaller than two corners together, the corners shrink in proportion. Pieces without area are left out.
 * \param image_w, image_h Size of the image.
 * \param slice   Size of the corners in the image.
 * \param target  The rectangle on the screen.
 * \param corners Size of the corners on the screen.
 */
std::vector<sSlicePiece> nine_slice_pieces(int image_w, int image_h, const sInsets& slice,
                                           const SDL_Rect& target, sInsets corners);

/// An image of the UI kit that can be drawn at any size (9-slice scaling).
class cNineSlice {
public:
    cNineSlice() = default;
    /// `slice` and `outset` are in layout pixels. `pixel_ratio` is 2 for an image made at double resolution (@2x).
    cNineSlice(cSurface image, sInsets slice, sInsets outset, int pixel_ratio);

    explicit operator bool() const { return static_cast<bool>(m_Image); }

    /// Draws the image over the rectangle (x, y, width, height), which is given in screen pixels. `scale` is the
    /// number of screen pixels in one layout pixel. Images with an outset, such as shadows and focus rings, reach
    /// beyond the rectangle by that outset.
    void Draw(int x, int y, int width, int height, float scale) const;

    const sInsets& slice() const { return m_Slice; }
    const sInsets& outset() const { return m_Outset; }
    int pixel_ratio() const { return m_PixelRatio; }

private:
    cSurface m_Image;
    sInsets m_Slice;
    sInsets m_Outset;
    int m_PixelRatio = 1;
};

/*!
 * \brief The images of the UI kit (panels, tooltips, toasts, buttons, focus rings), drawn with 9-slice scaling.
 * \details The kit lives in the theme's `Kit` image folder. `kit.xml` lists every image with the size of its corners
 * and its outset. Each image exists as `name.png` and at double resolution as `name@2x.png`; the sharper one is used
 * when one layout pixel is drawn larger than 1.25 screen pixels. Icons work the same way, in `KitIcons`.
 */
class cUIKit {
public:
    cUIKit(CGraphics& gfx, const cTheme& theme);

    /// Returns the image `name`, or an empty cNineSlice if the kit has no such image.
    const cNineSlice& get(const std::string& name);

    /// Whether the kit lists an image called `name`.
    bool has(const std::string& name);

    /// A white icon (24 layout pixels, from the theme's `KitIcons` folder) to be drawn with cSurface::DrawTinted.
    /// Returns an empty surface if there is no such icon.
    const cSurface& icon(const std::string& name);

private:
    void load_index();

    struct sEntry {
        sInsets slice;
        sInsets outset;
    };

    CGraphics* m_GFX;
    const cTheme* m_Theme;
    bool m_IndexLoaded = false;
    std::unordered_map<std::string, sEntry> m_Index;
    std::unordered_map<std::string, cNineSlice> m_Loaded;
    std::unordered_map<std::string, cSurface> m_Icons;
};

#endif //WM_CNINESLICE_H
