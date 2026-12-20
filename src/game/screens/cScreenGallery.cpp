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

#include "cScreenGallery.h"
#include "interface/cWindowManager.h"
#include "widgets/cImageItem.h"
#include "widgets/cEditBox.h"
#include "InterfaceProcesses.h"
#include "cGangs.h"
#include "utils/FileList.h"
#include "character/sGirl.h"
#include "IGame.h"
#include <sstream>
#include <future>
#include "images/cImageLookup.h"
#include "utils/algorithms.hpp"
#include "utils/string.hpp"
#include "CLog.h"
#include "character/predicates.h"
#include "cKitPainter.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "widgets/IListBox.h"
#include "widgets/cButton.h"

namespace  {
    constexpr const EnumRange<EImageBaseType, EImageBaseType(0), EImageBaseType::NUM_TYPES> ImageTypeRange = {};
}

cScreenGallery::cScreenGallery() = default;

namespace {
    constexpr int GAP = 16;            // between thumbnails, in layout pixels
    constexpr int TILE_WIDTH = 236;    // the width a thumbnail aims for
    constexpr int CAPTION = 26;        // the file name under a thumbnail
    constexpr int LOADS_PER_FRAME = 3; // thumbnails read from disk in one frame

    bool still_image(const std::string& file_name) {
        std::string ext = tolower(file_name.substr(file_name.find_last_of('.') + 1));
        // the formats SDL_image reads as a single picture; the others are animations
        return is_in(ext, {"jpg", "jpeg", "png", "bmp", "tga", "tiff"});
    }
}

void cScreenGallery::setup_callbacks()
{
    SetEditBoxText(m_Participants_id, "Any");

    std::vector<std::string> parts(begin(get_participant_names()), end(get_participant_names()));
    GetEditBox(m_Participants_id)->SetOptions(std::move(parts));

    SortColumns(m_ImageList_id, {"Name", "Own", "All"});

    SetCheckBoxCallback(m_Pregnant_id, [this](bool){ determine_images(); });
    SetCheckBoxCallback(m_Futa_id, [this](bool){ determine_images(); });
    SetCheckBoxCallback(m_TiedUp_id, [this](bool){ determine_images(); });

    SetButtonCallback(m_PrevBtn_id, [this]() {
        int n = count();
        if (n > 0) select(m_CurrentImageID <= 0 ? n - 1 : m_CurrentImageID - 1);
    });
    SetButtonHotKey(m_PrevBtn_id, SDLK_LEFT);

    SetButtonCallback(m_NextBtn_id, [this](){
        int n = count();
        if (n > 0) select(m_CurrentImageID + 1 >= n ? 0 : m_CurrentImageID + 1);
    });
    SetButtonHotKey(m_NextBtn_id, SDLK_RIGHT);

    SetButtonCallback(m_ViewBtn_id, [this]() { set_large(!m_Large); });
    SetButtonHotKey(m_ViewBtn_id, SDLK_SPACE);

    SetListBoxSelectionCallback(m_ImageList_id, [this](int selection) {
        if(selection >= 0) {
            m_TypeChosen = true;
            if ((EImageBaseType)selection != m_CurrentType) {
                m_CurrentType = (EImageBaseType)selection;
                m_CurrentImageID = 0;
                m_FirstRow = 0;
            }
        }
        if (m_CurrentImageID >= count()) m_CurrentImageID = 0;
        update_image();
    });

    SetListBoxHotKeys(m_ImageList_id, SDLK_UP, SDLK_DOWN);

    SetEditBoxCallback(m_Participants_id, [this](const std::string& value){
        try {
            auto id = get_participant_id(value);
        } catch (const std::out_of_range&) {
            SetEditBoxText(m_Participants_id, "Any");
        }
        determine_images();
    });
}

int cScreenGallery::count() const
{
    if ((int)m_CurrentType >= (int)m_ImageFiles.size()) return 0;
    return (int)m_ImageFiles[(int)m_CurrentType].size();
}

std::string cScreenGallery::file_of(int index) const
{
    if (index < 0 || index >= count() || !m_SelectedGirl) return {};
    DirPath target = m_SelectedGirl->GetImageFolder();
    return (target << m_ImageFiles[(int)m_CurrentType][index].first.FileName).str();
}

bool cScreenGallery::stand_in(int index) const
{
    if (index < 0 || index >= count() || (int)m_CurrentType >= (int)EImageBaseType::NUM_TYPES) return false;
    return m_ImageFiles[(int)m_CurrentType][index].first.Attributes.BasicImage != m_CurrentType;
}

bool cScreenGallery::is_still(int index) const
{
    if (index < 0 || index >= count()) return false;
    return still_image(m_ImageFiles[(int)m_CurrentType][index].first.FileName);
}

void cScreenGallery::select(int index)
{
    if (count() == 0) return;
    m_CurrentImageID = std::max(0, std::min(index, count() - 1));
    scroll_to(m_CurrentImageID);
    update_image();
}

void cScreenGallery::select_type(EImageBaseType type)
{
    SetSelectedItemInList(m_ImageList_id, (int)type, true, true);
}

void cScreenGallery::set_large(bool large)
{
    m_Large = large && count() > 0;
    update_image();
}

void cScreenGallery::update_view()
{
    const bool any = count() > 0;
    HideWidget(m_GirlImage_id, !m_Large || !any);
    DisableWidget(m_PrevBtn_id, count() < 2);
    DisableWidget(m_NextBtn_id, count() < 2);
    DisableWidget(m_ViewBtn_id, !any);
    if (cButton* view = GetButton(m_ViewBtn_id)) {
        const std::string label = m_Large ? "Show all" : "Show large";
        if (view->GetLabel() != label) view->SetLabel(label, m_Large ? "list" : "eye", view->GetStyle());
    }
    EditTextItem(m_Large ? "Left and Right show the next picture, Space shows them all again."
                         : "Arrows choose a picture, Space or a double click shows it large.", m_ViewHint_id);
}

void cScreenGallery::update_image()
{
    const std::string name = m_SelectedGirl ? m_SelectedGirl->FullName() : std::string();
    int total = 0;
    for (const auto& kind : m_ImageFiles) total += (int)kind.size();
    EditTextItem(m_Loading ? name + " \xC2\xB7 looking for pictures" : name, m_GalleryHeader_id);

    if (count() == 0) {
        m_Large = false;
        GetImage(m_GirlImage_id)->SetHidden(true);
        EditTextItem(m_Loading ? "" : "No pictures of this kind", m_TypeHeader_id);
        EditTextItem("", m_ImageName_id);
        EditTextItem("", m_ImageSource_id);
        EditTextItem("", m_ImageData_id);
        update_view();
        return;
    }
    const char* kind = (int)m_CurrentType < (int)EImageBaseType::NUM_TYPES
                       ? g_Game->image_lookup().get_display_name(m_CurrentType).c_str() : "Unmatched";
    EditTextItem(std::string(kind) + " \xC2\xB7 " + std::to_string(m_CurrentImageID + 1) + " of " +
                 std::to_string(count()), m_TypeHeader_id);

    auto& found = m_ImageFiles[(int) m_CurrentType].at(m_CurrentImageID);
    auto& info = found.first;
    std::stringstream info_txt;
    info_txt << get_image_name(info.Attributes.BasicImage) << " \xC2\xB7 " << get_participant_name(info.Attributes.Participants);
    auto print_flag = [](std::ostream& target, ETriValue v, const char* val){
        switch (v) {
            case ETriValue::Yes:
                target << " \xC2\xB7 " << val;
                return;
            case ETriValue::Maybe:
                target << " \xC2\xB7 " << val << '?';
                return;
            case ETriValue::No:
                return;
        }
    };
    print_flag(info_txt, info.Attributes.IsPregnant, "pregnant");
    print_flag(info_txt, info.Attributes.IsFuta, "futa");
    print_flag(info_txt, info.Attributes.IsTied, "tied up");
    if (stand_in(m_CurrentImageID)) info_txt << " \xC2\xB7 stands in for " << kind;

    EditTextItem(info.Source.empty() ? "" : "Source: " + info.Source, m_ImageSource_id);
    EditTextItem(info_txt.str(), m_ImageData_id);
    EditTextItem(info.FileName, m_ImageName_id);

    cImageItem* image_ui = GetImage(m_GirlImage_id);
    if (m_Large) {
        std::string file_name = file_of(m_CurrentImageID);
        if(is_still(m_CurrentImageID)) {
            if(!image_ui->SetImage(file_name, true)) {
                image_ui->SetAnimation(file_name);
            }
        } else {
            image_ui->SetAnimation(file_name);
        }
    }
    SetSelectedItemInList(m_ImageList_id, (int)m_CurrentType, false);
    update_view();
}

void cScreenGallery::init(bool back)
{
    m_ScheduledUpdates.clear();
    m_SelectedGirl = &active_girl();

    if(!back) {
        Focused();
        SetCheckBox(m_Pregnant_id, m_SelectedGirl->is_pregnant());
        SetCheckBox(m_Futa_id, is_futa(*m_SelectedGirl));
        m_Large = false;
        m_Thumbs.clear();
    }

    determine_images();
}

void cScreenGallery::determine_images() {
    cImageItem* image_ui = GetImage(m_GirlImage_id);
    image_ui->SetImage("");
    m_ImageFiles.assign((int)EImageBaseType::NUM_TYPES + 1, {});
    sImageSpec spec {
        EImageBaseType::NUM_TYPES,
        get_participant_id(GetEditBoxText(m_Participants_id)),
        IsCheckboxOn(m_Pregnant_id) ? ETriValue::Yes : ETriValue::No,
        IsCheckboxOn(m_Futa_id) ? ETriValue::Yes : ETriValue::No,
        IsCheckboxOn(m_TiedUp_id) ? ETriValue::Yes : ETriValue::No
    };

    auto run_update_in_bg = [this, spec]() mutable {
        {
            std::lock_guard<std::mutex> lck(m_UpdateMutex);
            m_ScheduledUpdates.emplace_back([this]() { ClearListBox(m_ImageList_id); });
        }
        auto& all_files = g_Game->image_lookup().lookup_files(m_SelectedGirl->GetImageFolder().str());
        std::set<const sImageRecord*> unmatched;
        for(auto& img : all_files) {
            unmatched.insert(&img);
        }

        for (auto img: ImageTypeRange) {
            spec.BasicImage = img;
            auto result = g_Game->image_lookup().find_images(m_SelectedGirl->GetImageFolder().str(), spec,
                                                        1000);
            // the best fitting first; equally good ones in the order of their names
            std::sort(begin(result), end(result), [](const auto& a, const auto& b){
                if (a.second != b.second) return a.second < b.second;
                const std::string& fa = a.first->FileName;
                const std::string& fb = b.first->FileName;
                if (fa.size() != fb.size()) return fa.size() < fb.size();
                return fa < fb;
            });
            int own = 0;
            for(auto& tgt: result) {
                unmatched.erase(tgt.first);
                if (tgt.first->Attributes.BasicImage == img) ++own;
            }
            if (!result.empty()) {
                std::vector<FormattedCellData> dataP{mk_text(g_Game->image_lookup().get_display_name(img)), mk_num(own),
                                                     mk_num(result.size())};
                std::lock_guard<std::mutex> lck(m_UpdateMutex);
                m_ScheduledUpdates.emplace_back([this, img, data = std::move(dataP), res=std::move(result)]() {
                    AddToListBox(m_ImageList_id, (int) img, std::move(data));
                    m_ImageFiles[(int) img].clear();
                    std::transform(begin(res), end(res), std::back_inserter(m_ImageFiles[(int) img]), [](auto&& a){
                        return std::make_pair(*a.first, a.second);
                    });
                });
            } else {
                g_LogFile.info("gallery", "No matching images for ", get_image_name(img));
            }
            if(m_Cancel) {
                return;
            }
        }

        // the pictures that fit no kind
        if(!unmatched.empty()) {
            std::vector<std::pair<sImageRecord, int>> rest;
            for (const auto* match : unmatched) rest.push_back({*match, 0});
            std::vector<FormattedCellData> dataP{mk_text("Unmatched"), mk_num(rest.size()), mk_num(rest.size())};
            std::lock_guard<std::mutex> lck(m_UpdateMutex);
            m_ScheduledUpdates.emplace_back([this, data = std::move(dataP), rest = std::move(rest)]() {
                m_ImageFiles[(int) EImageBaseType::NUM_TYPES] = rest;
                AddToListBox(m_ImageList_id, (int) EImageBaseType::NUM_TYPES, std::move(data));
            });
        }
        std::lock_guard<std::mutex> lck(m_UpdateMutex);
        m_ScheduledUpdates.emplace_back([this]() { m_Loading = false; });
    };

    // if we have stuff currently running, cancel that
    if(m_AsyncLoad.joinable()) {
        m_Cancel = true;
        m_AsyncLoad.join();
    }
    {
        std::lock_guard<std::mutex> lck(m_UpdateMutex);
        m_ScheduledUpdates.clear();
    }
    m_Cancel = false;
    m_Loading = true;
    m_TypeChosen = false;
    m_CurrentImageID = 0;
    m_FirstRow = 0;
    m_CurrentType = EImageBaseType::PROFILE;
    update_image();
    m_AsyncLoad = std::thread(run_update_in_bg);
}

void cScreenGallery::process() {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lck(m_UpdateMutex);
        while (!m_ScheduledUpdates.empty()) {
            m_ScheduledUpdates.front()();
            m_ScheduledUpdates.pop_front();
            changed = true;
        }
    }
    if (!changed) return;
    // until the player chooses a kind: the profile pictures, or the first kind there are pictures of. The pictures
    // arrive kind by kind; if another kind came first, the gallery goes back to the profile pictures once they are
    // there (it used to stay on whatever kind had arrived first).
    if (!m_TypeChosen) {
        auto has_pictures = [this](int kind) {
            return kind < (int)m_ImageFiles.size() && !m_ImageFiles[kind].empty();
        };
        EImageBaseType wanted = m_CurrentType;
        if (has_pictures((int)EImageBaseType::PROFILE)) {
            wanted = EImageBaseType::PROFILE;
        } else if (count() == 0) {
            for (int kind = 0; kind < (int)m_ImageFiles.size(); ++kind) {
                if (has_pictures(kind)) {
                    wanted = (EImageBaseType)kind;
                    break;
                }
            }
        }
        if (wanted != m_CurrentType) {
            m_CurrentType = wanted;
            m_CurrentImageID = 0;
            m_FirstRow = 0;
        }
    }
    update_image();
}

// ---------------------------------------------------------------------------------------------------------------------
//  the grid

SDL_Rect cScreenGallery::grid_area() const
{
    auto* self = const_cast<cScreenGallery*>(this);
    cUIWidget* grid = self->GetWidget(m_Grid_id);
    if (!grid) return SDL_Rect{0, 0, 0, 0};
    return SDL_Rect{grid->GetXPos(), grid->GetYPos(), grid->GetWidth(), grid->GetHeight()};
}

int cScreenGallery::columns() const
{
    const SDL_Rect area = grid_area();
    const int gap = kit_px(GAP);
    // at least four, so that small screens show more than a few
    return std::max(4, (area.w + gap) / (kit_px(TILE_WIDTH) + gap));
}

namespace {
    int tile_height(int tile_width) { return tile_width * 5 / 4 + kit_px(CAPTION); }
}

int cScreenGallery::visible_rows() const
{
    const SDL_Rect area = grid_area();
    const int gap = kit_px(GAP);
    const int cols = columns();
    const int w = (area.w - (cols - 1) * gap) / cols;
    return std::max(1, (area.h + gap) / (tile_height(w) + gap));
}

SDL_Rect cScreenGallery::tile_rect(int index) const
{
    const SDL_Rect area = grid_area();
    const int gap = kit_px(GAP);
    const int cols = columns();
    const int w = (area.w - (cols - 1) * gap) / cols;
    const int h = tile_height(w);
    const int row = index / cols - m_FirstRow;
    const int col = index % cols;
    return SDL_Rect{area.x + col * (w + gap), area.y + row * (h + gap), w, h};
}

int cScreenGallery::tile_at(int x, int y) const
{
    if (m_Large) return -1;
    const SDL_Rect area = grid_area();
    if (x < area.x || y < area.y || x >= area.x + area.w || y >= area.y + area.h) return -1;
    const int first = m_FirstRow * columns();
    const int last = std::min(count(), first + visible_rows() * columns());
    for (int i = first; i < last; ++i) {
        SDL_Rect r = tile_rect(i);
        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return i;
    }
    return -1;
}

void cScreenGallery::scroll_to(int index)
{
    const int cols = columns();
    const int rows = visible_rows();
    const int row = index / cols;
    if (row < m_FirstRow) m_FirstRow = row;
    if (row >= m_FirstRow + rows) m_FirstRow = row - rows + 1;
    const int last_first = std::max(0, (count() + cols - 1) / cols - rows);
    m_FirstRow = std::max(0, std::min(m_FirstRow, last_first));
}

void cScreenGallery::MouseClick(int x, int y, bool down)
{
    screens::cGalleryScreenBase::MouseClick(x, y, down);
    if (!down) return;
    int tile = tile_at(x, y);
    if (tile < 0) return;
    // a second click on the chosen picture shows it large
    static Uint32 last_click = 0;
    static int last_tile = -1;
    const Uint32 now = SDL_GetTicks();
    const bool twice = tile == last_tile && tile == m_CurrentImageID && now - last_click < 500;
    last_click = now;
    last_tile = tile;
    select(tile);
    if (twice) set_large(true);
}

void cScreenGallery::MouseWheel(int x, int y, bool down)
{
    const SDL_Rect area = grid_area();
    if (!m_Large && x >= area.x && y >= area.y && x < area.x + area.w && y < area.y + area.h) {
        const int cols = columns();
        const int last_first = std::max(0, (count() + cols - 1) / cols - visible_rows());
        m_FirstRow = std::max(0, std::min(m_FirstRow + (down ? 1 : -1), last_first));
        return;
    }
    screens::cGalleryScreenBase::MouseWheel(x, y, down);
}

void cScreenGallery::OnKeyPress(SDL_Keysym keysym)
{
    // Escape shows the grid again before it leaves the gallery
    if (keysym.sym == SDLK_ESCAPE && m_Large) {
        set_large(false);
        MarkKeyHandled();
        return;
    }
    if ((keysym.sym == SDLK_RETURN || keysym.sym == SDLK_KP_ENTER) && !m_Large && count() > 0) {
        set_large(true);
        MarkKeyHandled();
        return;
    }
    screens::cGalleryScreenBase::OnKeyPress(keysym);
}

void cScreenGallery::Draw(const CGraphics& gfx)
{
    if (cUIWidget* grid = GetWidget(m_Grid_id)) {
        if (!grid->IsHidden()) grid->SetHidden(true);
    }
    screens::cGalleryScreenBase::Draw(gfx);
    if (!m_Large) draw_grid();
}

void cScreenGallery::draw_grid()
{
    const SDL_Rect area = grid_area();
    if (area.w <= 0 || count() == 0) return;
    cKitPainter kit;
    const int cols = columns();
    const int first = m_FirstRow * cols;
    const int last = std::min(count(), first + visible_rows() * cols);
    const int pad = kit_px(8);
    const int caption = kit_px(CAPTION);
    cFont& font = kit.Font(EFontWeight::REGULAR, 13);
    int loads = LOADS_PER_FRAME;
    for (int i = first; i < last; ++i) {
        const SDL_Rect r = tile_rect(i);
        const bool chosen = i == m_CurrentImageID;
        kit.Fill(r, kit_color::ROW_BG);
        const SDL_Rect picture{r.x + pad, r.y + pad, r.w - 2 * pad, r.h - 2 * pad - caption};
        // the thumbnail fits a fixed width; when the tiles get another size, they are read again
        if (m_ThumbWidth != picture.w) {
            m_Thumbs.clear();
            m_ThumbWidth = picture.w;
        }
        const std::string file = file_of(i);
        if (is_still(i)) {
            auto found = m_Thumbs.find(file);
            if (found == m_Thumbs.end() && loads > 0) {
                --loads;
                sLoadImageParams params;
                params.KeepRatio = true;
                params.Transparency = true;
                params.MaxWidth = picture.w;
                params.MaxHeight = picture.h;
                found = m_Thumbs.emplace(file, GetGraphics().LoadImage(file, params)).first;
            }
            if (found != m_Thumbs.end() && found->second) {
                const cSurface& thumb = found->second;
                thumb.DrawSurface(picture.x + (picture.w - thumb.GetWidth()) / 2,
                                  picture.y + (picture.h - thumb.GetHeight()) / 2);
            } else {
                const int icon = kit_px(28);
                kit.Icon(found == m_Thumbs.end() ? "more" : "warning", picture.x + (picture.w - icon) / 2,
                         picture.y + (picture.h - icon) / 2, icon, kit_color::TEXT_500);
            }
        } else {
            // an animation: shown when it is opened large
            const int icon = kit_px(32);
            kit.Icon("eye", picture.x + (picture.w - icon) / 2, picture.y + (picture.h - icon) / 2 - kit_px(10), icon,
                     kit_color::TEXT_300);
            kit.DrawTextMid("Animation", font, kit_color::TEXT_300,
                            picture.x + (picture.w - kit.Width("Animation", font)) / 2, picture.y + picture.h / 2 + kit_px(24));
        }
        if (stand_in(i)) {
            cFont& badge = kit.Font(EFontWeight::SEMIBOLD, 11);
            const std::string text = "STAND-IN";
            const int bw = kit.Width(text, badge) + kit_px(12);
            const SDL_Rect chip{picture.x + kit_px(4), picture.y + kit_px(4), bw, kit_px(20)};
            kit.FillAlpha(chip, kit_color::BG_900, 210);
            kit.DrawTextMid(text, badge, kit_color::WARN, chip.x + kit_px(6), chip.y + chip.h / 2);
        }
        const std::string& name = m_ImageFiles[(int)m_CurrentType][i].first.FileName;
        kit.DrawTextMid(kit.Fit(name, font, r.w - 2 * pad), font, chosen ? kit_color::BRASS : kit_color::TEXT_300,
                        r.x + pad, r.y + r.h - pad - caption / 2);
        if (chosen) kit.Outline(r, kit_color::BRASS, std::max(2, kit_px(3)));
    }
    // more rows above or below
    const int rows_total = (count() + cols - 1) / cols;
    if (m_FirstRow > 0 || m_FirstRow + visible_rows() < rows_total) {
        cFont& small = kit.Font(EFontWeight::REGULAR, 13);
        std::string more = "Rows " + std::to_string(m_FirstRow + 1) + "-" +
                           std::to_string(std::min(rows_total, m_FirstRow + visible_rows())) + " of " +
                           std::to_string(rows_total) + " \xC2\xB7 scroll for more";
        // in the theme's colour: it is on the window, not on a tile
        const cTheme& theme = window_manager().GetTheme();
        const sColor muted = theme.get_color("TextMutedColor", theme.get_color("TextColor", kit_color::TEXT_300));
        kit.DrawTextRight(more, small, muted, area.x + area.w, area.y + area.h + kit_px(14));
    }
}

cScreenGallery::~cScreenGallery() {
    m_Cancel = true;
    if(m_AsyncLoad.joinable()) {
        m_AsyncLoad.join();
    }
}

std::shared_ptr<cInterfaceWindow> screens::cGalleryScreenBase::create() {
    return std::make_shared<cScreenGallery>();
}
