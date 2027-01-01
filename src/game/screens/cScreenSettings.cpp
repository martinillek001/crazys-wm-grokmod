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

#include "cScreenSettings.h"
#include <algorithm>
#include <cmath>
#include <SDL3/SDL.h>
#include "cMenuPanel.h"
#include "CLog.h"
#include "sConfig.h"
#include "images/ids.h"
#include "interface/TableCells.h"
#include "widgets/IListBox.h"

extern cConfig cfg;

namespace {
    // the usual sizes of screens and windows: 16:9, 16:10, 4:3 and 5:4
    const sWindowSize COMMON_SIZES[] = {
            {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1366, 768}, {1440, 900}, {1600, 900},
            {1680, 1050}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {2560, 1440}, {2560, 1600}, {3440, 1440},
            {3840, 2160}};
}

std::string cScreenSettings::shape_of(sWindowSize size) {
    if (size.width <= 0 || size.height <= 0) return "";
    const double ratio = double(size.width) / size.height;
    struct sShape { double ratio; const char* name; };
    for (auto& shape : {sShape{16.0 / 9, "16:9"}, sShape{16.0 / 10, "16:10"}, sShape{4.0 / 3, "4:3"},
                        sShape{5.0 / 4, "5:4"}, sShape{21.0 / 9, "21:9"}}) {
        // 1366x768 is 16:9 and 2560x1080 / 3440x1440 are sold as 21:9
        if (std::abs(ratio - shape.ratio) < 0.04 * shape.ratio) return shape.name;
    }
    return "";
}

std::vector<sWindowSize> cScreenSettings::offered_sizes(sWindowSize screen, sWindowSize current) {
    std::vector<sWindowSize> sizes;
    const bool known = screen.width > 0 && screen.height > 0;
    for (auto& size : COMMON_SIZES) {
        if (!known || (size.width <= screen.width && size.height <= screen.height)) sizes.push_back(size);
    }
    for (auto& extra : {screen, current}) {
        if (extra.width > 0 && extra.height > 0 && std::find(sizes.begin(), sizes.end(), extra) == sizes.end()) {
            sizes.push_back(extra);
        }
    }
    std::sort(sizes.begin(), sizes.end(), [](const sWindowSize& a, const sWindowSize& b) {
        return a.width != b.width ? a.width < b.width : a.height < b.height;
    });
    return sizes;
}

void cScreenSettings::setup_callbacks()
{
    SetButtonCallback(m_RevertBtn_id, [this]() { init(false); });
    SetButtonCallback(m_OkBtn_id, [this]() {
        update_settings();
        pop_window();
    });
    SetListBoxSelectionCallback(m_SizeList_id, [this](int row) {
        if (row < 0 || row >= (int)m_Sizes.size()) return;
        SetEditBoxText(m_WindowWidth_id, std::to_string(m_Sizes[row].width));
        SetEditBoxText(m_WindowHeight_id, std::to_string(m_Sizes[row].height));
    });
    SetCheckBoxCallback(m_Fullscreen_id, [this](bool) { update_fullscreen(); });

    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) m_Screen = {mode->w, mode->h};
    }
}

cScreenSettings::cScreenSettings() = default;

void cScreenSettings::fill_sizes()
{
    m_Sizes = offered_sizes(m_Screen, {cfg.width(), cfg.height()});
    auto list = GetListBox(m_SizeList_id);
    if (!list) return;
    list->Clear();
    for (int i = 0; i < (int)m_Sizes.size(); ++i) {
        const sWindowSize size = m_Sizes[i];
        std::string note;
        if (size == m_Screen) note = "your screen";
        else if (size.width == cfg.width() && size.height == cfg.height()) note = "current";
        list->AddRow(i, [&](const std::string& query) -> FormattedCellData {
            if (query == "Size") {
                return FormattedCellData{size.width, std::to_string(size.width) + " \xC3\x97 " + std::to_string(size.height)};
            } else if (query == "Shape") {
                return mk_text(shape_of(size));
            } else if (query == "Note") {
                return mk_text(note);
            }
            return mk_error(query);
        }, COLOR_NEUTRAL);
    }
}

void cScreenSettings::select_size_of_fields()
{
    const int width = parse_window_dimension(GetEditBoxText(m_WindowWidth_id), -1, MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH);
    const int height = parse_window_dimension(GetEditBoxText(m_WindowHeight_id), -1, MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT);
    for (int i = 0; i < (int)m_Sizes.size(); ++i) {
        if (m_Sizes[i].width == width && m_Sizes[i].height == height) {
            SetSelectedItemInList(m_SizeList_id, i, false, true);
            return;
        }
    }
}

void cScreenSettings::update_fullscreen()
{
    // in fullscreen the game takes the size of the screen, so the window size does not matter
    const bool full = IsCheckboxOn(m_Fullscreen_id);
    DisableWidget(m_SizeList_id, full);
    DisableWidget(m_WindowWidth_id, full);
    DisableWidget(m_WindowHeight_id, full);
}

void cScreenSettings::init(bool back)
{
    Focused();
    if (!back)
    {
        SetEditBoxText(m_Characters_id, cfg.characters());
        SetEditBoxText(m_Saves_id, cfg.saves());
        SetEditBoxText(m_DefaultImages_id, cfg.defaultimageloc());
        SetEditBoxText(m_Items_id, cfg.items());
        SetEditBoxText(m_WindowWidth_id, std::to_string(cfg.width()));
        SetEditBoxText(m_WindowHeight_id, std::to_string(cfg.height()));
        SetCheckBox(m_Fullscreen_id, cfg.fullscreen());
        SetCheckBox(m_LivingTown_id, cfg.living_town());
        fill_sizes();
        select_size_of_fields();

        int style = cfg.image_style();
        SetCheckBox(m_DrawingsCb_id, style & (int)EImageStyle::DRAWING);
        SetCheckBox(m_RenderingsCb_id, style & (int)EImageStyle::RENDERING);
        SetCheckBox(m_PhotosCb_id, style & (int)EImageStyle::PHOTO);
    }
    update_fullscreen();
}

void cScreenSettings::Draw(const CGraphics& gfx)
{
    // the picture, a dark panel over it, and the settings on the panel
    const int picture = get_id_optional("Background");
    const int panel = get_id_optional("Panel");
    draw_over_menu_panel(gfx, m_Widgets, picture >= 0 ? GetWidget(picture) : nullptr,
                         panel >= 0 ? GetWidget(panel) : nullptr);
}

void cScreenSettings::update_settings()
{
    cfg.set_value("folders.characters", GetEditBoxText(m_Characters_id));
    cfg.set_value("folders.saves", GetEditBoxText(m_Saves_id));
    cfg.set_value("folders.default_images", GetEditBoxText(m_DefaultImages_id));
    cfg.set_value("folders.items", GetEditBoxText(m_Items_id));

    cfg.set_value("interface.fullscreen", IsCheckboxOn(m_Fullscreen_id));
    cfg.set_value("interface.living-town", IsCheckboxOn(m_LivingTown_id));

    // (std::stoi threw on anything that is not a number)
    cfg.set_value("interface.height", parse_window_dimension(GetEditBoxText(m_WindowHeight_id), cfg.height(),
                                                              MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT));
    cfg.set_value("interface.width", parse_window_dimension(GetEditBoxText(m_WindowWidth_id), cfg.width(),
                                                             MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH));

    EImageStyle style = EImageStyle(0);
    if(IsCheckboxOn(m_DrawingsCb_id))
       style = combine(style, EImageStyle::DRAWING);
    if(IsCheckboxOn(m_RenderingsCb_id))
       style = combine(style, EImageStyle::RENDERING);
    if(IsCheckboxOn(m_PhotosCb_id))
       style = combine(style, EImageStyle::PHOTO);
    cfg.set_value("interface.image-styles", int(style));

    cfg.save();
}

std::shared_ptr<cInterfaceWindow> screens::cSettingsBase::create() {
    return std::make_shared<cScreenSettings>();
}

