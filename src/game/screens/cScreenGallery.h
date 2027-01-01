/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#pragma once

#include "images/cImageList.h"
#include "ScreenBase.h"
#include <thread>
#include <atomic>
#include <mutex>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "interface/cSurface.h"

/// The pictures of a girl: the kinds of pictures on the left, the pictures of the chosen kind as a grid of thumbnails,
/// or one of them large. Left and Right choose a picture, Up and Down a kind, Space (or a double click) shows the chosen
/// picture large and the grid again.
class cScreenGallery : public screens::cGalleryScreenBase
{
private:
    std::vector<std::vector<std::pair<sImageRecord, int>>> m_ImageFiles;
    int m_CurrentImageID = 0;
    EImageBaseType m_CurrentType = EImageBaseType::PROFILE;
    bool m_Large = false;
    int m_FirstRow = 0;
    bool m_TypeChosen = false;
    /// thumbnails by file; an empty surface for a file that could not be read
    std::map<std::string, cSurface> m_Thumbs;
    int m_ThumbWidth = 0;

    void setup_callbacks() override;
    void determine_images();
    void update_view();
    void scroll_to(int index);
    std::string file_of(int index) const;
    bool is_still(int index) const;
    /// Whether a picture is of another kind and only stands in for the chosen one.
    bool stand_in(int index) const;
    void draw_grid();

    sGirl* m_SelectedGirl;

    std::mutex m_UpdateMutex;
    std::deque<std::function<void()>> m_ScheduledUpdates;
    std::thread m_AsyncLoad;
    std::atomic<bool> m_Cancel;
    std::atomic<bool> m_Loading{false};
public:
    cScreenGallery();
    ~cScreenGallery() override;

    void init(bool back) override;
    void process() override;
    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void OnKeyPress(sKeyPress keysym) override;

    void update_image();

    /// Whether one picture is shown large, rather than the grid.
    bool large() const { return m_Large; }
    void set_large(bool large);
    /// The chosen picture of the chosen kind.
    int current() const { return m_CurrentImageID; }
    EImageBaseType current_type() const { return m_CurrentType; }
    void select(int index);
    void select_type(EImageBaseType type);
    /// How many pictures the chosen kind has.
    int count() const;
    /// Whether the pictures are still being looked up.
    bool loading() const { return m_Loading; }

    SDL_Rect grid_area() const;
    int columns() const;
    int visible_rows() const;
    int first_row() const { return m_FirstRow; }
    /// Where the thumbnail of a picture is, with the grid scrolled as it is (it may be outside the grid).
    SDL_Rect tile_rect(int index) const;
    int tile_at(int x, int y) const;

    int type_list_id() const { return m_ImageList_id; }
    int view_button() const { return m_ViewBtn_id; }
    int image_id() const { return m_GirlImage_id; }
};
