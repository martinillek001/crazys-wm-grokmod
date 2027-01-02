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

#pragma once

#include <atomic>
#include <future>
#include <string>
#include <vector>
#include "cRmlScreen.h"
#include "images/cImageList.h"

/// The pictures of a girl: the kinds of pictures on the left, the pictures of the chosen kind as thumbnails or one of
/// them large, and what the chosen picture is on the right. Left and Right choose a picture, Up and Down a kind, Space
/// (or a double click) shows the picture large and the thumbnails again, A and D go to another girl.
class cScreenGallery : public cRmlScreen
{
public:
    cScreenGallery();
    ~cScreenGallery() override;
    void init(bool back) override;
    void process() override;

    /// Whether the pictures are still being looked up.
    bool loading() const { return m_Search.valid(); }
    /// The chosen kind; NUM_TYPES for the pictures that fit no kind.
    EImageBaseType current_type() const { return EImageBaseType(m_Kind); }
    /// How many pictures the chosen kind has, and which of them is chosen.
    int count() const { return int(pictures().size()); }
    int current() const { return m_Picture; }
    bool large() const { return m_View.large; }
    /// How many thumbnails are loaded.
    int num_thumbnails() const;

private:
    struct sPicture { sImageRecord record; int cost = 0; };
    using pictures_t = std::vector<sPicture>;       // the best fitting first
    struct sKind { int id = 0; Rml::String name; int own = 0, all = 0; bool chosen = false; };
    struct sTile { Rml::String picture, name, sign; bool chosen = false, stand_in = false; };
    struct sChoice { Rml::String name; bool on = false; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String girl, folder;
        bool many_girls = false;
        int tab = 0, own_kinds = 0, all_kinds = 0;      ///< tab 0: only the kinds she has pictures of her own for
        std::vector<sKind> kinds;
        bool pregnant = false, futa = false, tied = false, who_open = false;
        Rml::String who;
        std::vector<sChoice> people;

        Rml::String title, place, empty;
        bool any = false, several = false, large = false;
        std::vector<sTile> tiles;
        Rml::String kind, with, extras, file, source, fit;
        bool exact = false;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    /// What the filters ask for, for no kind yet.
    sImageSpec filters() const;
    /// Looks the pictures up for the chosen filters, in the background.
    void search();
    void show_kinds();
    void choose_kind(int kind);
    void step_kind(int direction);
    void choose(int picture);
    void step(int direction);
    void show_large(bool large);
    void other_girl(int direction);
    void show_picture();
    /// Loads some of the thumbnails that can be seen, and forgets those far away.
    void load_thumbnails();
    void drop_thumbnails(int first, int last);
    const pictures_t& pictures() const;
    std::string file_of(int picture) const;

    std::string m_Folder;
    std::vector<pictures_t> m_Found;    // by kind, and last those that fit none
    std::future<std::vector<pictures_t>> m_Search;
    std::atomic<bool> m_Cancel{false};
    int m_Kind = 0;
    int m_Picture = 0;
    int m_People = 0;                   // an ESexParticipants
    sView m_View;
};
