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

#include "ScreenBase.h"
#include <memory>
#include <string>
#include <vector>
#include <SDL_rect.h>

class cRowDrag;

/// Puts the scenes the studio has shot together into a movie. The scenes that are ready are on the left; the movie is
/// a timeline of up to five scene cards on the right, in the order the audience sees them. Scenes can be dragged from
/// the list into the timeline, along it to change their order, and back to the list to take them out.
class cScreenMovieMaker : public screens::cMovieMakerScreenBase
{
public:
    cScreenMovieMaker();
    ~cScreenMovieMaker() override;

    static constexpr int MAX_SCENES = 5;

    void init(bool back) override;
    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(SDL_Keysym keysym) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    /// Adds the selected scenes to the end of the movie (R).
    void movie_add_scene();
    /// Takes the selected scene out of the movie (F).
    void movie_remove_scene();

    /// The scenes of the movie, as indices into the movie manager's scenes, in their order.
    const std::vector<int>& timeline() const { return m_Timeline; }
    /// The selected scene card, -1 for none.
    int selected_slot() const { return m_SelectedSlot; }
    void select_slot(int slot);
    /// Moves the scene at `from` so that it is at `to` afterwards.
    void move_scene(int from, int to);
    /// Puts scenes into the movie at `at`, as many as there is room for. Returns how many went in.
    int insert_scenes(const std::vector<int>& scenes, int at);

    /// Where the timeline and its scene cards are drawn.
    SDL_Rect timeline_area() const;
    SDL_Rect slot_rect(int slot) const;
    /// Where a scene dropped at `x` goes in the timeline.
    int insertion_index(int x) const;
    bool dragging() const;

    int scene_list_id() const { return m_ScenesList_id; }
    int audience_list_id() const { return m_PredictedAudience_id; }
    int add_button() const { return m_AddScene_id; }
    int remove_button() const { return m_RemoveScene_id; }
    int earlier_button() const { return m_MoveEarlier_id; }
    int later_button() const { return m_MoveLater_id; }
    int release_button() const { return m_ReleaseMovieBtn_id; }
    int scrap_button() const { return m_ScrapScene_id; }
    int name_id() const { return m_MovieName_id; }
    int scenes_header() const { return m_ScenesHeader_id; }
    int movie_header() const { return m_MovieHeader_id; }

private:
    void setup_callbacks() override;

    void refresh();
    void update_buttons();
    void scenes_changed();
    void release_movie();
    void scrap_scenes();
    std::string generate_name();

    void draw_timeline();
    void draw_details();
    void draw_drag();
    int slot_at(int x, int y) const;
    /// The line that shows where a dropped scene goes.
    SDL_Rect marker_rect(int at) const;
    std::string scene_label(int scene) const;

    std::vector<int> m_Timeline;
    int m_SelectedSlot = -1;
    /// The name the screen made up last; a name the player typed is kept.
    std::string m_GeneratedName;
    /// what the test screening of the movie found: the best ticket price and the revenue with it
    int m_Ticket = 0;
    int m_Revenue = 0;
    /// side 0: scenes from the list, side 1: a card of the timeline (its row is the slot)
    std::unique_ptr<cRowDrag> m_Drag;
};
