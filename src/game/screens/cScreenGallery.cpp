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

#include "cScreenGallery.h"
#include <algorithm>
#include <chrono>
#include <set>
#include <utility>
#include <RmlUi/Core/Element.h>
#include "CLog.h"
#include "IGame.h"
#include "RmlScreenParts.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "images/cImageLookup.h"
#include "interface/cWindowManager.h"
#include "utils/DirPath.h"
#include "utils/algorithms.hpp"
#include "widgets/cImageItem.h"

using namespace screen_parts;

namespace {
    constexpr int NUM_KINDS = int(EImageBaseType::NUM_TYPES);
    constexpr int LOADS_PER_FRAME = 3;      // thumbnails read from disk in one frame
    constexpr int MAX_THUMBNAILS = 120;     // from then on those far away are forgotten

    /// The formats that are a single picture; the others are animations.
    bool is_still(const std::string& file)
    {
        return is_in(lower(file.substr(file.find_last_of('.') + 1)), {"jpg", "jpeg", "png", "bmp", "tga", "tiff"});
    }

    const char* people_label(ESexParticipants people)
    {
        switch(people) {
            case ESexParticipants::SOLO:     return "Just her";
            case ESexParticipants::LESBIAN:  return "With a woman";
            case ESexParticipants::HETERO:   return "With a man";
            case ESexParticipants::THREESOME_FFM:      return "Two women and a man";
            case ESexParticipants::THREESOME_MMF:      return "Two men and a woman";
            case ESexParticipants::GANGBANG: return "With several men";
            case ESexParticipants::LESBIAN_GROUP: return "Several women";
            case ESexParticipants::ORGY:     return "Several women and men";
            case ESexParticipants::OTHER:    return "Something else";
            case ESexParticipants::ANY:      return "Anyone";
            case ESexParticipants::ANY_GROUP: return "Any group";
            default:                         return "";
        }
    }

    std::string kind_label(int kind)
    {
        return kind < NUM_KINDS ? g_Game->image_lookup().get_display_name(EImageBaseType(kind)) : "Not sorted";
    }

    /// Of `kind`, or a picture that stands in for one.
    bool is_own(const sImageRecord& record, int kind) { return kind == NUM_KINDS || int(record.Attributes.BasicImage) == kind; }

    /// Whether nothing about the picture is against what is wanted. Its cost does not say that: even "anyone" has one.
    bool fits(const sImageSpec& wanted, const sImageSpec& picture)
    {
        for(auto [want, is] : {std::pair{wanted.IsPregnant, picture.IsPregnant}, {wanted.IsFuta, picture.IsFuta}, {wanted.IsTied, picture.IsTied}}) {
            if((want == ETriValue::Yes && is == ETriValue::No) || (want == ETriValue::No && is == ETriValue::Yes)) return false;
        }
        const auto people = picture.Participants;
        if(wanted.Participants == ESexParticipants::ANY || people == ESexParticipants::ANY || wanted.Participants == people) return true;
        return wanted.Participants == ESexParticipants::ANY_GROUP &&
               is_in(people, {ESexParticipants::THREESOME_FFM, ESexParticipants::THREESOME_MMF, ESexParticipants::GANGBANG, ESexParticipants::LESBIAN_GROUP, ESexParticipants::ORGY});
    }

    std::string tile_id(int picture) { return "tile-" + std::to_string(picture); }
}

cScreenGallery::cScreenGallery() : cRmlScreen("Gallery", "gallery.rml") {}

cScreenGallery::~cScreenGallery() { m_Cancel = true; }      // the future waits for the search

void cScreenGallery::bind(Rml::DataModelConstructor& model)
{
    if(auto kind = model.RegisterStruct<sKind>()) {
        kind.RegisterMember("id", &sKind::id);
        kind.RegisterMember("name", &sKind::name);
        kind.RegisterMember("own", &sKind::own);
        kind.RegisterMember("all", &sKind::all);
        kind.RegisterMember("chosen", &sKind::chosen);
    }
    model.RegisterArray<std::vector<sKind>>();
    if(auto tile = model.RegisterStruct<sTile>()) {
        tile.RegisterMember("picture", &sTile::picture);
        tile.RegisterMember("name", &sTile::name);
        tile.RegisterMember("sign", &sTile::sign);
        tile.RegisterMember("chosen", &sTile::chosen);
        tile.RegisterMember("stand_in", &sTile::stand_in);
    }
    model.RegisterArray<std::vector<sTile>>();
    if(auto choice = model.RegisterStruct<sChoice>()) {
        choice.RegisterMember("name", &sChoice::name);
        choice.RegisterMember("on", &sChoice::on);
    }
    model.RegisterArray<std::vector<sChoice>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"girl", &v.girl}, {"folder", &v.folder}, {"who", &v.who}, {"title", &v.title}, {"place", &v.place}, {"empty", &v.empty},
                              {"kind", &v.kind}, {"with", &v.with}, {"extras", &v.extras}, {"file", &v.file}, {"source", &v.source}, {"fit", &v.fit}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"tab", &v.tab}, {"own_kinds", &v.own_kinds}, {"all_kinds", &v.all_kinds}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"many_girls", &v.many_girls}, {"pregnant", &v.pregnant}, {"futa", &v.futa}, {"tied", &v.tied}, {"who_open", &v.who_open},
                              {"any", &v.any}, {"several", &v.several}, {"large", &v.large}, {"exact", &v.exact}}) {
        model.Bind(name, value);
    }
    model.Bind("kinds", &v.kinds);
    model.Bind("people", &v.people);
    model.Bind("tiles", &v.tiles);
}

void cScreenGallery::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); show_kinds(); });
    page().OnAction("kind", [this](action a) { choose_kind(a.number()); });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("open", [this](action a) { choose(a.number()); show_large(true); });
    page().OnAction("large", [this](action) { show_large(!m_View.large); });
    page().OnAction("step", [this](action a) { step(a.number()); });
    page().OnAction("other", [this](action a) { other_girl(a.number()); });
    page().OnAction("filter", [this](action a) {
        bool* filters[] = {&m_View.pregnant, &m_View.futa, &m_View.tied};
        if(a.number() < 0 || a.number() > 2) return;
        *filters[a.number()] = !*filters[a.number()];
        search();
    });
    page().OnAction("people", [this](action) { m_View.who_open = !m_View.who_open; page().Refresh(); });
    page().OnAction("who", [this](action a) {
        m_View.who_open = false;
        if(a.number() >= 0 && a.number() < int(ESexParticipants::COUNT)) m_People = a.number();
        search();
    });
    page().OnAction("back", [this](action) { go_back(); });

    on_key(SDLK_ESCAPE, [this]() {
        if(m_View.who_open) {
            m_View.who_open = false;
            page().Refresh();
        } else if(m_View.large) show_large(false);      // the thumbnails again before it leaves the gallery
        else go_back();
    });
    on_key(SDLK_LEFT, [this]() { step(-1); });
    on_key(SDLK_RIGHT, [this]() { step(1); });
    on_key(SDLK_UP, [this]() { step_kind(-1); });
    on_key(SDLK_DOWN, [this]() { step_kind(1); });
    on_key(SDLK_A, [this]() { other_girl(-1); });
    on_key(SDLK_D, [this]() { other_girl(1); });
    on_key(SDLK_SPACE, [this]() { show_large(!m_View.large); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { show_large(true); });
}

void cScreenGallery::init(bool back)
{
    page().Blur();
    auto& girl = active_girl();
    const std::string folder = girl.GetImageFolder().str();
    if(back && folder == m_Folder) return;
    auto& v = m_View;
    m_Folder = folder;
    v.girl = girl.FullName();
    v.folder = folder;
    v.many_girls = window_manager().NumCycleGirls() > 1;
    v.pregnant = girl.is_pregnant();
    v.futa = is_futa(girl);
    v.tied = v.who_open = v.large = false;
    v.tab = 0;
    m_People = int(ESexParticipants::ANY);
    m_Kind = int(EImageBaseType::PROFILE);
    m_Found.clear();
    search();
    show_kinds();
}

const cScreenGallery::pictures_t& cScreenGallery::pictures() const
{
    static const pictures_t NONE;
    return m_Kind < int(m_Found.size()) ? m_Found[m_Kind] : NONE;
}

std::string cScreenGallery::file_of(int picture) const
{
    DirPath path(m_Folder.c_str());
    return (path << pictures().at(picture).record.FileName).str();
}

int cScreenGallery::num_thumbnails() const
{
    return int(std::count_if(m_View.tiles.begin(), m_View.tiles.end(), [](const sTile& tile) { return !tile.picture.empty(); }));
}

sImageSpec cScreenGallery::filters() const
{
    const auto yes_no = [](bool yes) { return yes ? ETriValue::Yes : ETriValue::No; };
    return {EImageBaseType::NUM_TYPES, ESexParticipants(m_People), yes_no(m_View.pregnant), yes_no(m_View.futa), yes_no(m_View.tied)};
}

void cScreenGallery::search()
{
    if(m_Search.valid()) {
        m_Cancel = true;
        m_Search.wait();
        m_Search = {};
    }
    m_Cancel = false;
    auto& v = m_View;
    v.who = people_label(ESexParticipants(m_People));
    v.people.clear();
    for(int i = 0; i < int(ESexParticipants::COUNT); ++i) v.people.push_back({people_label(ESexParticipants(i)), i == m_People});

    m_Search = std::async(std::launch::async, [this, wanted = filters(), folder = m_Folder]() mutable {
        std::vector<pictures_t> found(NUM_KINDS + 1);
        auto& lookup = g_Game->image_lookup();
        std::set<const sImageRecord*> rest;
        for(const auto& picture : lookup.lookup_files(folder)) rest.insert(&picture);
        for(int kind = 0; kind < NUM_KINDS && !m_Cancel; ++kind) {
            wanted.BasicImage = EImageBaseType(kind);
            auto fitting = lookup.find_images(folder, wanted, 1000);
            // the best fitting first; equally good ones in the order of their names
            std::sort(fitting.begin(), fitting.end(), [](const auto& a, const auto& b) {
                if(a.second != b.second) return a.second < b.second;
                const std::string &first = a.first->FileName, &second = b.first->FileName;
                return first.size() != second.size() ? first.size() < second.size() : first < second;
            });
            for(const auto& [record, cost] : fitting) {
                rest.erase(record);
                found[kind].push_back({*record, cost});
            }
        }
        for(const auto* record : rest) found[NUM_KINDS].push_back({*record, 0});
        std::sort(found[NUM_KINDS].begin(), found[NUM_KINDS].end(), [](const auto& a, const auto& b) { return a.record.FileName < b.record.FileName; });
        return found;
    });
}

void cScreenGallery::process()
{
    if(m_Search.valid()) {
        if(m_Search.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        try {
            m_Found = m_Search.get();
        } catch(const std::exception& error) {
            g_LogFile.error("gallery", "Could not look up the pictures in '", m_Folder, "': ", error.what());
            m_Found.assign(NUM_KINDS + 1, {});
        }
        show_kinds();
        page().ScrollTo("#kind-" + std::to_string(m_Kind));
    }
    if(!m_View.large) load_thumbnails();
}

void cScreenGallery::show_kinds()
{
    auto& v = m_View;
    std::vector<sKind> own, all;
    for(int kind = 0; kind < int(m_Found.size()); ++kind) {
        const auto& pictures = m_Found[kind];
        if(pictures.empty()) continue;
        sKind row{kind, kind_label(kind), 0, int(pictures.size()), false};
        row.own = int(std::count_if(pictures.begin(), pictures.end(), [&](const sPicture& picture) { return is_own(picture.record, kind); }));
        if(row.own > 0) own.push_back(row);
        all.push_back(std::move(row));
    }
    const auto by_name = [](const sKind& a, const sKind& b) {
        return std::pair{a.id == NUM_KINDS, lower(a.name)} < std::pair{b.id == NUM_KINDS, lower(b.name)};
    };
    v.own_kinds = int(own.size());
    v.all_kinds = int(all.size());
    v.kinds = v.tab == 0 ? std::move(own) : std::move(all);
    std::sort(v.kinds.begin(), v.kinds.end(), by_name);

    // the kind that was chosen, her profile pictures, or the first there is
    const auto listed = [&](int kind) { return std::any_of(v.kinds.begin(), v.kinds.end(), [&](const sKind& row) { return row.id == kind; }); };
    int kind = m_Kind;
    if(!listed(kind)) kind = int(EImageBaseType::PROFILE);
    if(!listed(kind) && !v.kinds.empty()) kind = v.kinds.front().id;
    choose_kind(kind);
}

void cScreenGallery::choose_kind(int kind)
{
    auto& v = m_View;
    m_Kind = kind;
    m_Picture = 0;
    for(auto& row : v.kinds) row.chosen = row.id == kind;
    std::vector<Rml::String> old;
    for(auto& tile : v.tiles) old.push_back(std::move(tile.picture));
    v.tiles.clear();
    for(const auto& picture : pictures()) {
        sTile tile;
        tile.name = picture.record.FileName;
        tile.stand_in = !is_own(picture.record, kind);
        if(!is_still(tile.name)) tile.sign = "Animation";
        v.tiles.push_back(std::move(tile));
    }
    v.any = !v.tiles.empty();
    v.several = v.tiles.size() > 1;
    if(!v.any) v.large = false;
    v.empty = v.any ? "" : loading() ? "Looking for her pictures." : "There are no pictures in her folder.";
    show_picture();
    for(const auto& name : old) page().RemovePicture(name);     // only now does the document not use them any more
    if(auto* grid = page().find("grid")) grid->SetScrollTop(0);
}

void cScreenGallery::step_kind(int direction)
{
    const auto& kinds = m_View.kinds;
    if(kinds.empty()) return;
    const auto chosen = std::find_if(kinds.begin(), kinds.end(), [](const sKind& row) { return row.chosen; });
    const int at = chosen == kinds.end() ? 0 : int(chosen - kinds.begin()) + direction;
    if(at < 0 || at >= int(kinds.size())) return;
    const int kind = kinds[at].id;
    choose_kind(kind);
    page().ScrollTo("#kind-" + std::to_string(kind));
}

void cScreenGallery::choose(int picture)
{
    if(picture < 0 || picture >= count()) return;
    m_Picture = picture;
    show_picture();
    if(!m_View.large) page().ScrollTo("#" + tile_id(picture));
}

void cScreenGallery::step(int direction)
{
    if(count() > 0) choose((m_Picture + direction + count()) % count());
}

void cScreenGallery::show_large(bool large)
{
    if(large == m_View.large || (large && count() == 0)) return;
    m_View.large = large;
    show_picture();
    if(!large) page().ScrollTo("#" + tile_id(m_Picture));
}

void cScreenGallery::other_girl(int direction)
{
    if(!m_View.many_girls) return;
    if(direction < 0) cycle_girl_backward();
    else cycle_girl_forward();
    init(false);
}

void cScreenGallery::show_picture()
{
    auto& v = m_View;
    v.title = v.any ? kind_label(m_Kind) : "Pictures";
    v.place = v.any ? std::to_string(m_Picture + 1) + " of " + std::to_string(count()) : "";
    for(int i = 0; i < int(v.tiles.size()); ++i) v.tiles[i].chosen = i == m_Picture;
    if(v.any) {
        const auto& picture = pictures().at(m_Picture);
        const auto& about = picture.record.Attributes;
        v.file = picture.record.FileName;
        v.source = picture.record.Source;
        v.kind = kind_label(int(about.BasicImage));
        v.with = people_label(about.Participants);
        v.extras.clear();
        for(auto [value, word] : {std::pair{about.IsPregnant, "pregnant"}, {about.IsFuta, "futa"}, {about.IsTied, "tied up"}}) {
            if(value == ETriValue::No) continue;
            v.extras += (v.extras.empty() ? "" : ", ") + std::string(value == ETriValue::Maybe ? "maybe " : "") + word;
        }
        if(!v.extras.empty()) v.extras[0] = char(std::toupper(static_cast<unsigned char>(v.extras[0])));
        const bool own = is_own(picture.record, m_Kind);
        v.exact = own && fits(filters(), about);
        if(m_Kind == NUM_KINDS) v.fit = "The game does not use this picture with these filters.";
        else if(v.exact) v.fit = "It fits all you have chosen.";
        else if(own) v.fit = "The kind is right, but not all you have chosen below.";
        else v.fit = "It stands in for " + kind_label(m_Kind) + " when the game has nothing better.";
    }
    page().Refresh();

    place_picture();
    auto* image = GetImage(m_MainImageId);
    HideWidget(m_MainImageId, !v.large);
    if(!v.large) {
        image->SetImage("");
        return;
    }
    const std::string file = file_of(m_Picture);
    if(!is_still(file) || !image->SetImage(file, true)) image->SetAnimation(file);
}

void cScreenGallery::load_thumbnails()
{
    auto& tiles = m_View.tiles;
    auto* grid = page().find("grid");
    auto* card = page().find(tile_id(0));
    if(tiles.empty() || !grid || !card) return;
    // all tiles have the same size
    auto* tile = card->GetParentNode();
    const float width = tile->GetOffsetWidth(), height = tile->GetOffsetHeight();
    if(width < 1 || height < 1) return;
    const int columns = std::max(1, int((grid->GetClientWidth() + 1) / width));
    const int rows = int(grid->GetClientHeight() / height) + 2;
    const int first = int(grid->GetScrollTop() / height) * columns;
    const int last = std::min(int(tiles.size()), first + rows * columns);

    int loads = 0;
    for(int i = first; i < last && loads < LOADS_PER_FRAME; ++i) {
        if(!tiles[i].picture.empty() || !tiles[i].sign.empty()) continue;
        ++loads;
        tiles[i].picture = page().AddPicture(file_of(i), "#" + tile_id(i) + " .frame");
        if(tiles[i].picture.empty()) tiles[i].sign = "Cannot be shown";
    }
    if(loads == 0) return;
    if(num_thumbnails() > MAX_THUMBNAILS) drop_thumbnails(first - rows * columns, last + rows * columns);
    else page().Refresh();
}

void cScreenGallery::drop_thumbnails(int first, int last)
{
    std::vector<Rml::String> old;
    for(int i = 0; i < int(m_View.tiles.size()); ++i) {
        if(i < first || i >= last) old.push_back(std::exchange(m_View.tiles[i].picture, {}));
    }
    page().Refresh();
    for(const auto& name : old) page().RemovePicture(name);
}
