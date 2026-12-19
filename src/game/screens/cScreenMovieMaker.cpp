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
#include <algorithm>
#include <set>
#include "cScreenMovieMaker.h"
#include "cKitPainter.h"
#include "cRowDrag.h"
#include "interface/constants.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "widgets/IListBox.h"
#include "IGame.h"
#include "buildings/studio/manager.h"

namespace settings {
    extern const char* USER_MOVIES_AUTO;
}

namespace {
    enum EDragSide { FROM_LIST = 0, FROM_TIMELINE = 1 };

    const char* category_name(SceneCategory category) {
        switch (category) {
            case SceneCategory::TEASE: return "Tease";
            case SceneCategory::SOFT: return "Soft";
            case SceneCategory::HARD: return "Hard";
            case SceneCategory::EXTREME: return "Extreme";
            default: return "";
        }
    }

    FormattedCellData get_scene_detail(const MovieScene& scene, const std::string& name)
    {
        if(name == "Actress") {
            return mk_text(scene.Actress);
        } else if(name == "Director") {
            return mk_text(scene.Director);
        } else if(name == "Camera Mage") {
            return mk_text(scene.CameraMage);
        } else if(name == "Crystal Purifier") {
            return mk_text(scene.CrystalPurifier);
        } else if(name == "Type") {
            return mk_text(get_name(scene.Type));
        } else if(name == "Category") {
            return mk_text(category_name(scene.Category));
        } else if(name == "ContentQuality") {
            return mk_num(scene.ContentQuality);
        } else if(name == "TechnicalQuality") {
            return mk_num(scene.TechnicalQuality);
        }
        return mk_text("");
    }

    std::string with_thousands(long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        for (int i = (int)digits.size() - 3; i > 0; i -= 3) digits.insert((std::size_t)i, ",");
        return (value < 0 ? "-" : "") + digits;
    }

    /// "Ada", "Ada and Bea", "Ada, Bea and Cleo"
    std::string join_names(const std::vector<std::string>& names) {
        std::string out;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) out += i + 1 == names.size() ? " and " : ", ";
            out += names[i];
        }
        return out.empty() ? "-" : out;
    }

    /// The names in the order they first appear, without the empty ones.
    void add_name(std::vector<std::string>& names, const std::string& name) {
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }

    const std::vector<MovieScene>& all_scenes() { return g_Game->movie_manager().get_scenes(); }
}

/// Also used by the market research screen.
FormattedCellData get_prediction_detail(const sTargetGroup& group, const cMovieManager::sRevenueEstimate& rating,
                                        const std::string& name) {
    if(name == "TargetGroup") {
        return mk_text(group.Name);
    } else if(name == "Rating") {
        return mk_text(std::to_string(int(rating.Rating.Score)) + " / " + std::to_string(rating.EstimatedScoreRequirement));
    } else if(name == "Views") {
        return mk_num(rating.Viewers);
    } else if(name == "Revenue") {
        return mk_num(rating.Revenue);
    }
    return mk_text("");
}

cScreenMovieMaker::cScreenMovieMaker() : m_Drag(std::make_unique<cRowDrag>()) {}
cScreenMovieMaker::~cScreenMovieMaker() = default;

void cScreenMovieMaker::setup_callbacks()
{
    SetButtonCallback(m_AddScene_id, [this]() { movie_add_scene(); });
    SetButtonHotKey(m_AddScene_id, SDLK_r);
    SetButtonCallback(m_RemoveScene_id, [this]() { movie_remove_scene(); });
    SetButtonHotKey(m_RemoveScene_id, SDLK_f);
    SetButtonCallback(m_MoveEarlier_id, [this]() {
        if (m_SelectedSlot > 0) move_scene(m_SelectedSlot, m_SelectedSlot - 1);
    });
    SetButtonCallback(m_MoveLater_id, [this]() {
        if (m_SelectedSlot >= 0 && m_SelectedSlot + 1 < (int)m_Timeline.size()) move_scene(m_SelectedSlot, m_SelectedSlot + 1);
    });
    SetButtonCallback(m_ReleaseMovieBtn_id, [this]() { release_movie(); });
    SetButtonCallback(m_ScrapScene_id, [this]() { scrap_scenes(); });

    SetListBoxSelectionCallback(m_ScenesList_id, [this](int) { update_buttons(); });
    SetListBoxHotKeys(m_ScenesList_id, SDLK_q, SDLK_a);

    SetCheckBoxCallback(m_AutoCreateMovies_id, [this](bool on) {
        g_Game->settings().set_value(settings::USER_MOVIES_AUTO, on);
    });
}

void cScreenMovieMaker::init(bool back)
{
    Focused();
    m_Drag->Cancel();
    // scenes can only disappear while the screen is away (a new game, a load): forget those
    const int count = (int)all_scenes().size();
    m_Timeline.erase(std::remove_if(m_Timeline.begin(), m_Timeline.end(), [&](int i) { return i < 0 || i >= count; }),
                     m_Timeline.end());
    refresh();
}

void cScreenMovieMaker::refresh()
{
    ClearListBox(m_ScenesList_id);
    ClearListBox(m_PredictedAudience_id);

    const auto& scenes = all_scenes();
    int ready = 0;
    for (int row = 0; row < (int)scenes.size(); ++row) {
        if (std::find(m_Timeline.begin(), m_Timeline.end(), row) != m_Timeline.end()) continue;
        const MovieScene& scene = scenes[row];
        GetListBox(m_ScenesList_id)->AddRow(row, [&](const std::string& c) { return get_scene_detail(scene, c); },
                                            COLOR_NEUTRAL);
        ++ready;
    }
    EditTextItem(ready == 0 ? "Scenes ready \xC2\xB7 none" : "Scenes ready \xC2\xB7 " + std::to_string(ready),
                 m_ScenesHeader_id);
    EditTextItem(ready == 0 && m_Timeline.empty()
                 ? "Your studio's crew shoots scenes every week. They wait here until they are in a movie."
                 : "Scenes your crew has shot wait here. Drag them to the movie, or select them and press R.",
                 m_ScenesHint_id);
    EditTextItem("Your next movie \xC2\xB7 " + std::to_string(m_Timeline.size()) + " of " +
                 std::to_string(MAX_SCENES) + " scenes", m_MovieHeader_id);

    m_Ticket = 0;
    m_Revenue = 0;
    if (!m_Timeline.empty()) {
        // a test screening, as the movie would be released
        Movie preview;
        for (int index : m_Timeline) preview.Scenes.push_back(scenes.at(index));
        preview.TicketPrice = m_Ticket = g_Game->movie_manager().auto_detect_ticket_price(preview);
        m_Revenue = g_Game->movie_manager().estimate_revenue(preview);
        for (auto& audience : g_Game->movie_manager().get_audience()) {
            auto rating = g_Game->movie_manager().estimate_revenue(audience, preview);
            GetListBox(m_PredictedAudience_id)->AddRow(0, [&](const std::string& col) {
                return get_prediction_detail(audience, rating, col);
            }, 0);
        }
    }
    if (m_SelectedSlot >= (int)m_Timeline.size()) m_SelectedSlot = (int)m_Timeline.size() - 1;
    SetCheckBox(m_AutoCreateMovies_id, g_Game->settings().get_bool(settings::USER_MOVIES_AUTO));
    update_buttons();
}

void cScreenMovieMaker::update_buttons()
{
    const bool chosen = GetSelectedItemFromList(m_ScenesList_id) != -1;
    const bool full = (int)m_Timeline.size() >= MAX_SCENES;
    DisableWidget(m_AddScene_id, !chosen || full);
    SetWidgetTooltip(m_AddScene_id, "Add to movie",
                     full ? "The movie has 5 scenes, as many as a movie can have. Take one out first."
                          : "Add the selected scenes to the end of the movie. A movie has up to 5 scenes.");
    DisableWidget(m_ScrapScene_id, !chosen);
    const bool card = m_SelectedSlot >= 0 && m_SelectedSlot < (int)m_Timeline.size();
    DisableWidget(m_RemoveScene_id, !card);
    DisableWidget(m_MoveEarlier_id, !card || m_SelectedSlot == 0);
    DisableWidget(m_MoveLater_id, !card || m_SelectedSlot + 1 >= (int)m_Timeline.size());
    DisableWidget(m_ReleaseMovieBtn_id, m_Timeline.empty());
}

void cScreenMovieMaker::scenes_changed()
{
    // a name the player typed stays; one the screen made up follows the scenes
    std::string name = GetEditBoxText(m_MovieName_id);
    if (name.empty() || name == m_GeneratedName) {
        m_GeneratedName = generate_name();
        SetEditBoxText(m_MovieName_id, m_GeneratedName);
    }
    refresh();
}

int cScreenMovieMaker::insert_scenes(const std::vector<int>& scenes, int at)
{
    at = std::max(0, std::min(at, (int)m_Timeline.size()));
    int added = 0;
    for (int scene : scenes) {
        if ((int)m_Timeline.size() >= MAX_SCENES) break;
        if (scene < 0 || scene >= (int)all_scenes().size()) continue;
        if (std::find(m_Timeline.begin(), m_Timeline.end(), scene) != m_Timeline.end()) continue;
        m_Timeline.insert(m_Timeline.begin() + at + added, scene);
        ++added;
    }
    if (added > 0) {
        m_SelectedSlot = at + added - 1;
        scenes_changed();
    }
    if (added < (int)scenes.size()) {
        push_notice("The movie is full\nA movie has up to 5 scenes.", COLOR_WARNING);
    }
    return added;
}

void cScreenMovieMaker::movie_add_scene()
{
    std::vector<int> chosen;
    ForAllSelectedItems(m_ScenesList_id, [&](int selection) { chosen.push_back(selection); });
    if (chosen.empty()) return;
    insert_scenes(chosen, (int)m_Timeline.size());
}

void cScreenMovieMaker::movie_remove_scene()
{
    if (m_SelectedSlot < 0 || m_SelectedSlot >= (int)m_Timeline.size()) return;
    const int scene = m_Timeline[m_SelectedSlot];
    m_Timeline.erase(m_Timeline.begin() + m_SelectedSlot);
    // the next card is selected, so that F can take out one after another
    if (m_SelectedSlot >= (int)m_Timeline.size()) m_SelectedSlot = (int)m_Timeline.size() - 1;
    scenes_changed();
    SetSelectedItemInList(m_ScenesList_id, scene, true, true);
    update_buttons();
}

void cScreenMovieMaker::move_scene(int from, int to)
{
    if (from < 0 || from >= (int)m_Timeline.size()) return;
    to = std::max(0, std::min(to, (int)m_Timeline.size() - 1));
    if (from == to) {
        select_slot(to);
        return;
    }
    const int scene = m_Timeline[from];
    m_Timeline.erase(m_Timeline.begin() + from);
    m_Timeline.insert(m_Timeline.begin() + to, scene);
    m_SelectedSlot = to;
    refresh();
}

void cScreenMovieMaker::select_slot(int slot)
{
    m_SelectedSlot = slot >= 0 && slot < (int)m_Timeline.size() ? slot : -1;
    update_buttons();
}

void cScreenMovieMaker::release_movie()
{
    if (m_Timeline.empty()) return;
    std::vector<const MovieScene*> scenes;
    for (int index : m_Timeline) scenes.push_back(&all_scenes().at(index));
    std::string name = GetEditBoxText(m_MovieName_id);
    if (name.empty()) name = g_Game->movie_manager().auto_create_name(scenes);
    g_Game->movie_manager().create_movie(scenes, name);
    m_Timeline.clear();
    m_SelectedSlot = -1;
    m_GeneratedName.clear();
    SetEditBoxText(m_MovieName_id, "");
    push_notice("You released \"" + name + "\"\nIt plays from next week.", COLOR_POSITIVE);
    refresh();
}

void cScreenMovieMaker::scrap_scenes()
{
    std::vector<int> chosen;
    ForAllSelectedItems(m_ScenesList_id, [&](int selection) { chosen.push_back(selection); });
    if (chosen.empty()) return;
    // the last first, so that the indices of the others stay right
    std::sort(chosen.rbegin(), chosen.rend());
    for (int index : chosen) {
        if (index < 0 || index >= (int)all_scenes().size()) continue;
        g_Game->movie_manager().delete_scene(&all_scenes().at(index));
        for (int& in_movie : m_Timeline) {
            if (in_movie > index) --in_movie;
        }
    }
    push_notice(chosen.size() == 1 ? "1 scene scrapped" : std::to_string(chosen.size()) + " scenes scrapped",
                COLOR_NEUTRAL);
    refresh();
}

std::string cScreenMovieMaker::generate_name()
{
    std::vector<const MovieScene*> active_scenes;
    for (int index : m_Timeline) active_scenes.push_back(&all_scenes().at(index));
    if (active_scenes.empty()) return "";
    return g_Game->movie_manager().auto_create_name(active_scenes);
}

// ---------------------------------------------------------------------------------------------------------------------
//  the timeline

SDL_Rect cScreenMovieMaker::timeline_area() const
{
    auto* self = const_cast<cScreenMovieMaker*>(this);
    cUIWidget* area = self->GetWidget(m_Timeline_id);
    if (!area) return SDL_Rect{0, 0, 0, 0};
    return SDL_Rect{area->GetXPos(), area->GetYPos(), area->GetWidth(), area->GetHeight()};
}

SDL_Rect cScreenMovieMaker::slot_rect(int slot) const
{
    const SDL_Rect area = timeline_area();
    const int gap = kit_px(12);
    const int w = (area.w - (MAX_SCENES - 1) * gap) / MAX_SCENES;
    return SDL_Rect{area.x + slot * (w + gap), area.y, w, area.h};
}

int cScreenMovieMaker::slot_at(int x, int y) const
{
    for (int slot = 0; slot < (int)m_Timeline.size(); ++slot) {
        if (cRowDrag::Contains(slot_rect(slot), x, y)) return slot;
    }
    return -1;
}

int cScreenMovieMaker::insertion_index(int x) const
{
    int index = 0;
    for (int slot = 0; slot < (int)m_Timeline.size(); ++slot) {
        SDL_Rect r = slot_rect(slot);
        if (x > r.x + r.w / 2) index = slot + 1;
    }
    return index;
}

bool cScreenMovieMaker::dragging() const
{
    return m_Drag->Active();
}

std::string cScreenMovieMaker::scene_label(int scene) const
{
    if (scene < 0 || scene >= (int)all_scenes().size()) return "";
    const MovieScene& s = all_scenes()[scene];
    return std::string(get_name(s.Type)) + " \xC2\xB7 " + s.Actress;
}

void cScreenMovieMaker::MouseClick(int x, int y, bool down)
{
    if (down) {
        m_Drag->Cancel();
        m_Drag->Press(GetListBox(m_ScenesList_id), FROM_LIST, x, y);
        int slot = slot_at(x, y);
        if (slot >= 0) {
            select_slot(slot);
            m_Drag->Start(FROM_TIMELINE, slot, x, y);
        }
        screens::cMovieMakerScreenBase::MouseClick(x, y, down);
        return;
    }
    auto drop = m_Drag->Release();
    if (!drop.active) {
        screens::cMovieMakerScreenBase::MouseClick(x, y, down);
        return;
    }
    const SDL_Rect timeline = timeline_area();
    if (drop.side == FROM_LIST) {
        if (!cRowDrag::Contains(timeline, x, y)) {
            screens::cMovieMakerScreenBase::MouseClick(x, y, down);
            return;
        }
        IListBox& list = *GetListBox(m_ScenesList_id);
        cRowDrag::SelectDragged(list, drop.row);
        std::vector<int> chosen;
        ForAllSelectedItems(m_ScenesList_id, [&](int selection) { chosen.push_back(selection); });
        insert_scenes(chosen, insertion_index(x));
    } else if (drop.side == FROM_TIMELINE) {
        cUIWidget* list = GetWidget(m_ScenesList_id);
        if (cRowDrag::Contains(timeline, x, y)) {
            int to = insertion_index(x);
            if (to > drop.row) --to;
            move_scene(drop.row, to);
        } else if (list && list->IsOver(x, y)) {
            select_slot(drop.row);
            movie_remove_scene();
        }
    }
}

void cScreenMovieMaker::UpdateWindow(int x, int y)
{
    screens::cMovieMakerScreenBase::UpdateWindow(x, y);
    m_Drag->Move(x, y);
}

void cScreenMovieMaker::OnKeyPress(SDL_Keysym keysym)
{
    cUIWidget* focus = GetFocusedWidget();
    const bool typing = focus && focus == GetWidget(m_MovieName_id);
    if (!typing && !m_Timeline.empty() && (keysym.sym == SDLK_LEFT || keysym.sym == SDLK_RIGHT)) {
        const int step = keysym.sym == SDLK_LEFT ? -1 : 1;
        if (keysym.mod & KMOD_SHIFT) {
            // Shift moves the selected scene
            if (m_SelectedSlot >= 0) move_scene(m_SelectedSlot, m_SelectedSlot + step);
        } else if (m_SelectedSlot < 0) {
            select_slot(step < 0 ? (int)m_Timeline.size() - 1 : 0);
        } else {
            select_slot(std::max(0, std::min(m_SelectedSlot + step, (int)m_Timeline.size() - 1)));
        }
        MarkKeyHandled();
        return;
    }
    if (keysym.sym == SDLK_ESCAPE && m_Drag->Active()) {
        m_Drag->Cancel();
        MarkKeyHandled();
        return;
    }
    screens::cMovieMakerScreenBase::OnKeyPress(keysym);
}

bool cScreenMovieMaker::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    if (m_Drag->Active()) return false;
    const int slot = slot_at(x, y);
    if (slot < 0) return false;
    const MovieScene& scene = all_scenes().at(m_Timeline[slot]);
    key = &m_Timeline[slot];
    content.title = std::string(get_name(scene.Type)) + " scene with " + scene.Actress;
    std::vector<std::string> crew;
    add_name(crew, scene.CameraMage);
    add_name(crew, scene.CrystalPurifier);
    content.body = "Directed by " + (scene.Director.empty() ? std::string("nobody") : scene.Director) +
                   (crew.empty() ? "" : ", crew " + join_names(crew)) + ". Content " +
                   std::to_string(scene.ContentQuality) + ", camera " + std::to_string(scene.TechnicalQuality) + ".";
    for (int before = 0; before < slot; ++before) {
        if (all_scenes().at(m_Timeline[before]).Type == scene.Type) {
            content.body += "\nAn earlier scene is of the same type, so this one counts less.";
            break;
        }
    }
    content.body += "\nDrag it to change the order, or out to the list to take it out.";
    return true;
}

void cScreenMovieMaker::Draw(const CGraphics& gfx)
{
    if (cUIWidget* area = GetWidget(m_Timeline_id)) {
        if (!area->IsHidden()) area->SetHidden(true);
    }
    if (cUIWidget* details = GetWidget(m_MovieDetails_id)) {
        if (!details->IsHidden()) details->SetHidden(true);
    }
    screens::cMovieMakerScreenBase::Draw(gfx);
    draw_timeline();
    draw_details();
    draw_drag();
}

void cScreenMovieMaker::draw_timeline()
{
    const SDL_Rect area = timeline_area();
    if (area.w <= 0) return;
    cKitPainter kit;
    const auto& scenes = all_scenes();
    const bool card_drag = m_Drag->Active() && m_Drag->Side() == FROM_TIMELINE;
    std::set<SceneType> seen;
    for (int slot = 0; slot < MAX_SCENES; ++slot) {
        const SDL_Rect r = slot_rect(slot);
        const int pad = kit_px(12);
        const int inner = r.w - 2 * pad;
        if (slot >= (int)m_Timeline.size()) {
            // an empty place: where the next scene goes
            kit.FillAlpha(r, kit_color::BG_900, 120);
            kit.Outline(r, kit_color::RULE, std::max(1, kit_px(1)));
            cFont& number = kit.Font(EFontWeight::SEMIBOLD, 15);
            kit.DrawText(std::to_string(slot + 1), number, kit_color::TEXT_500, r.x + pad, r.y + pad);
            if (slot == (int)m_Timeline.size()) {
                cFont& font = kit.Font(EFontWeight::REGULAR, 14);
                const int mid = r.y + r.h / 2;
                kit.DrawText(kit.Fit("Drag a scene here", font, inner), font, kit_color::TEXT_300, r.x + pad, mid - kit_px(20));
                kit.DrawText(kit.Fit("or press R", font, inner), font, kit_color::TEXT_500, r.x + pad, mid + kit_px(2));
            }
            continue;
        }
        const MovieScene& scene = scenes.at(m_Timeline[slot]);
        const bool repeat = !seen.insert(scene.Type).second;
        const bool selected = slot == m_SelectedSlot;
        const bool lifted = card_drag && m_Drag->Row() == slot;
        kit.Panel(r, "card");
        if (lifted) kit.FillAlpha(r, kit_color::BG_900, 150);
        if (selected) kit.Outline(r, kit_color::BRASS, std::max(1, kit_px(2)));

        // what fits: on small screens the director (also in the tooltip) goes first, then the repeat moves up
        const int room = r.h - 2 * pad;
        const int top_h = kit_px(26 + 30 + 20);
        const int director_h = kit_px(20);
        const int bars_h = 2 * kit_px(30);
        const int repeat_h = kit_px(22);
        bool show_director = top_h + director_h + bars_h + (repeat ? repeat_h : 0) <= room;
        bool repeat_below = repeat && top_h + (show_director ? director_h : 0) + bars_h + repeat_h <= room;

        int y = r.y + pad;
        cFont& number = kit.Font(EFontWeight::SEMIBOLD, 15);
        cFont& small = kit.Font(EFontWeight::SEMIBOLD, 12);
        kit.DrawText(std::to_string(slot + 1), number, selected ? kit_color::BRASS : kit_color::TEXT_300, r.x + pad, y);
        if (repeat && !repeat_below) {
            kit.DrawTextRight("REPEAT", small, kit_color::WARN, r.x + r.w - pad, y + kit_px(2));
        } else {
            std::string kind = category_name(scene.Category);
            std::transform(kind.begin(), kind.end(), kind.begin(), [](unsigned char c) { return (char)std::toupper(c); });
            kit.DrawTextRight(kind, small, kit_color::TEXT_500, r.x + r.w - pad, y + kit_px(2));
        }
        y += kit_px(26);

        cFont& title = kit.Font(EFontWeight::SEMIBOLD, 19);
        kit.DrawText(kit.Fit(get_name(scene.Type), title, inner), title, kit_color::TEXT_100, r.x + pad, y);
        y += kit_px(30);
        cFont& body = kit.Font(EFontWeight::REGULAR, 14);
        kit.DrawText(kit.Fit(scene.Actress, body, inner), body, kit_color::TEXT_200, r.x + pad, y);
        y += kit_px(20);
        cFont& muted = kit.Font(EFontWeight::REGULAR, 13);
        if (show_director) {
            kit.DrawText(kit.Fit("Dir. " + (scene.Director.empty() ? std::string("-") : scene.Director), muted, inner),
                         muted, kit_color::TEXT_500, r.x + pad, y);
        }

        // the two qualities, at the bottom
        const int bar_h = std::max(2, kit_px(5));
        int by = r.y + r.h - pad - (repeat_below ? repeat_h : 0) - bars_h;
        auto quality = [&](const char* label, int value, const sColor& color) {
            kit.DrawText(label, muted, kit_color::TEXT_300, r.x + pad, by);
            kit.DrawTextRight(std::to_string(value), small, kit_color::TEXT_100, r.x + r.w - pad, by + kit_px(1));
            kit.Bar(SDL_Rect{r.x + pad, by + kit_px(19), inner, bar_h}, (float)value / 100.f, color);
            by += kit_px(30);
        };
        quality("Content", scene.ContentQuality, kit_color::BRASS);
        quality("Camera", scene.TechnicalQuality, kit_color::INFO);
        if (repeat_below) {
            const int icon = kit_px(13);
            kit.Icon("warning", r.x + pad, by + kit_px(3), icon, kit_color::WARN);
            kit.DrawText(kit.Fit("Repeat: counts less", muted, inner - icon - kit_px(6)), muted, kit_color::WARN,
                         r.x + pad + icon + kit_px(6), by);
        }
    }
}

void cScreenMovieMaker::draw_details()
{
    cUIWidget* area = GetWidget(m_MovieDetails_id);
    if (!area) return;
    const SDL_Rect r{area->GetXPos(), area->GetYPos(), area->GetWidth(), area->GetHeight()};
    cKitPainter kit;
    kit.Panel(r, "card");
    const int pad = kit_px(12);
    cFont& label_font = kit.Font(EFontWeight::REGULAR, 13);
    cFont& value_font = kit.Font(EFontWeight::SEMIBOLD, 16);
    if (m_Timeline.empty()) {
        cFont& font = kit.Font(EFontWeight::REGULAR, 15);
        kit.DrawTextMid(kit.Fit("Add scenes to see the ticket price, the cast and who would watch the movie.", font,
                                r.w - 2 * pad), font, kit_color::TEXT_300, r.x + pad, r.y + r.h / 2);
        return;
    }
    const auto& scenes = all_scenes();
    std::vector<std::string> directors, cast, crew;
    for (int index : m_Timeline) {
        const MovieScene& scene = scenes.at(index);
        add_name(directors, scene.Director);
        add_name(cast, scene.Actress);
        add_name(crew, scene.CameraMage);
        add_name(crew, scene.CrystalPurifier);
    }
    const int ticket = m_Ticket;
    const int revenue = m_Revenue;

    struct sFact { std::string label; std::string value; sColor color; };
    const sFact facts[] = {
        {"Ticket price", with_thousands(ticket) + " gold", kit_color::TEXT_100},
        {"Revenue a week", "about " + with_thousands(revenue) + " gold", kit_color::BRASS},
        {"Scenes", std::to_string(m_Timeline.size()) + " of " + std::to_string(MAX_SCENES), kit_color::TEXT_100},
        {directors.size() == 1 ? "Director" : "Directors", join_names(directors), kit_color::TEXT_100},
        {"Cast", join_names(cast), kit_color::TEXT_100},
        {"Crew", join_names(crew), kit_color::TEXT_100},
    };
    const int columns = 3;
    const int col_w = (r.w - 2 * kit_px(16)) / columns;
    const int row_h = (r.h - 2 * pad) / 2;
    for (int i = 0; i < 6; ++i) {
        const int x = r.x + kit_px(16) + (i % columns) * col_w;
        const int y = r.y + pad + (i / columns) * row_h;
        const int w = col_w - kit_px(16);
        kit.DrawText(facts[i].label, label_font, kit_color::TEXT_300, x, y);
        kit.DrawText(kit.Fit(facts[i].value, value_font, w), value_font, facts[i].color, x, y + kit_px(17));
    }
}

SDL_Rect cScreenMovieMaker::marker_rect(int at) const
{
    const SDL_Rect timeline = timeline_area();
    const int gap = kit_px(12);
    const int x = at < MAX_SCENES ? slot_rect(at).x - gap / 2 : timeline.x + timeline.w + gap / 2;
    return SDL_Rect{x - kit_px(2), timeline.y, kit_px(4), timeline.h};
}

void cScreenMovieMaker::draw_drag()
{
    if (!m_Drag->Active()) return;
    const SDL_Rect timeline = timeline_area();
    const int x = m_Drag->X();
    const int y = m_Drag->Y();
    cKitPainter kit;
    if (m_Drag->Side() == FROM_LIST) {
        IListBox& list = *GetListBox(m_ScenesList_id);
        const int count = cRowDrag::Moving(list, m_Drag->Row());
        const std::string what = count > 1 ? std::to_string(count) + " scenes" : scene_label(m_Drag->Row());
        const bool over = cRowDrag::Contains(timeline, x, y);
        const int room = MAX_SCENES - (int)m_Timeline.size();
        std::string hint = "Drop on the movie to add";
        if (room <= 0) hint = "The movie is full: take a scene out first";
        else if (over && count > room) hint = "Only " + std::to_string(room) + " more fit: release to add them";
        else if (over) hint = "Release to put " + std::string(count > 1 ? "them" : "it") + " at place " +
                              std::to_string(insertion_index(x) + 1);
        m_Drag->Draw(timeline, over && room > 0, what, hint);
        if (over && room > 0) kit.Fill(marker_rect(insertion_index(x)), kit_color::BRASS);
        return;
    }
    // a card of the timeline
    cUIWidget* list = GetWidget(m_ScenesList_id);
    const bool over_list = list && list->IsOver(x, y);
    const bool over_timeline = cRowDrag::Contains(timeline, x, y);
    const SDL_Rect target = over_list ? SDL_Rect{list->GetXPos(), list->GetYPos(), list->GetWidth(), list->GetHeight()}
                                      : timeline;
    std::string hint = "Drop between scenes to move it, or on the list to take it out";
    if (over_list) hint = "Release to take it out of the movie";
    else if (over_timeline) {
        int to = insertion_index(x);
        if (to > m_Drag->Row()) --to;
        hint = to == m_Drag->Row() ? "It stays at place " + std::to_string(to + 1)
                                   : "Release to move it to place " + std::to_string(to + 1);
    }
    const std::string what = m_Drag->Row() < (int)m_Timeline.size() ? scene_label(m_Timeline[m_Drag->Row()]) : "";
    m_Drag->Draw(target, over_list || over_timeline, what, hint);
    if (over_timeline) kit.Fill(marker_rect(insertion_index(x)), kit_color::BRASS);
}

std::shared_ptr<cInterfaceWindow> screens::cMovieMakerScreenBase::create() {
    return std::make_shared<cScreenMovieMaker>();
}
