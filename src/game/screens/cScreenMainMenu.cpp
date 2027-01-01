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
#include "cScreenMainMenu.h"
#include <ctime>
#include "cKitPainter.h"
#include "cMenuPanel.h"
#include "utils/FileList.h"
#include "Revision.h"
#include <SDL3/SDL.h>
#include "IGame.h"

extern std::string g_ReturnText;
extern int g_ReturnInt;

void cScreenMainMenu::set_ids()
{
    continue_id   = get_id("Continue");
    load_id       = get_id("Load Game");
    version_id    = get_id("Version");
    continue_info_id = get_id("ContinueInfo", "*Optional*");
    int new_id        = get_id("New Game");
    int settings_id   = get_id("Settings");
    int quit_id       = get_id("Quit Game");

    SetButtonHotKey(new_id, SDLK_N);
    SetButtonHotKey(load_id, SDLK_L);
    SetButtonHotKey(settings_id, SDLK_S);
    SetButtonCallback(continue_id, [this]()
    {
        if (!m_Latest) return;
        g_ReturnInt = 0;
        g_ReturnText = (DirPath(m_SaveGamesPath.c_str()) << m_Latest->File).str();
        push_window("Preparing Game");
    });
    SetButtonHotKey(continue_id, SDLK_C);

    SetButtonCallback(quit_id, [this]()
    {
        SDL_Event evn{};
        evn.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&evn);
    });
    SetButtonHotKey(quit_id, SDLK_Q);

}

cScreenMainMenu::cScreenMainMenu(std::string saves_path) :
    cInterfaceWindowXML("main_menu.xml"),
    m_SaveGamesPath(DirPath::expand_path(std::move(saves_path)))
{
}

void cScreenMainMenu::init(bool back)
{
    Focused();

    DirPath location = DirPath(m_SaveGamesPath.c_str());
    FileList fla(location, "*.gam");
    // the load screen lists the autosave too
    DisableWidget(load_id, fla.size() < 1);
    if (version_id >= 0) EditTextItem(std::string("Version ") + GAME_VERSION, version_id);

    // what the saves are, for the card under Continue and the tooltip of Load Game
    m_Latest.reset();
    std::size_t count = 0;
    if (fla.size() > 0) {
        SavesList list;
        list.BuildSaveGameList(m_SaveGamesPath);
        for (const auto& save : list.get_saves(location)) {
            ++count;
            // the newest comes first
            if (!m_Latest) m_Latest = save;
        }
    }
    DisableWidget(continue_id, !m_Latest);
    m_Now = (long long)std::time(nullptr);
    SetWidgetTooltip(load_id, "Load game", count == 1 ? std::string("Load your saved game.")
                                                      : "Load one of your " + std::to_string(count) + " saved games.");

    g_Game = nullptr;
}

namespace {
    std::string thousands(long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        for (int i = (int)digits.size() - 3; i > 0; i -= 3) digits.insert((std::size_t)i, ",");
        return (value < 0 ? "-" : "") + digits;
    }
    std::string count_of(int n, const char* one, const char* many) {
        return std::to_string(n) + " " + (n == 1 ? one : many);
    }
}

cScreenMainMenu::sContinueCard cScreenMainMenu::continue_card() const
{
    sContinueCard card;
    if (!m_Latest) {
        card.title = "No game to continue yet";
        card.facts = "Start a new game. It saves itself each time you press Next Week.";
        return card;
    }
    card.title = "Your last game";
    {
        const sSaveData& data = m_Latest->Data;
        // a save made by an older version, or one that could not be read, has no buildings
        if (data.Buildings > 0) {
            if (!data.Name.empty()) card.title = data.Name;
            card.facts = "Week " + std::to_string(data.WeeksPlayed + 1) + " \xC2\xB7 " + thousands(data.Money) + " gold \xC2\xB7 " +
                         count_of(data.Buildings, "building", "buildings");
            if (data.Girls >= 0) card.facts += " \xC2\xB7 " + count_of(data.Girls, "girl", "girls");
        }
        std::string when = describe_save_time(data.LastSaveTime, m_Now);
        if (!when.empty()) card.saved = (m_Latest->File == "autosave.gam" ? "Autosaved " : "Saved by you ") + when;
    }
    return card;
}

void cScreenMainMenu::Draw(const CGraphics& gfx)
{
    cUIWidget* area = continue_info_id >= 0 ? GetWidget(continue_info_id) : nullptr;
    if (area && !area->IsHidden()) area->SetHidden(true);
    // the window, then the picture, a dark panel over it, and the menu on the panel
    if (m_Background && m_Border) {
        m_Border.DrawSurface(m_XPos, m_YPos);
        m_Background.DrawSurface(m_XPos + m_BorderSize, m_YPos + m_BorderSize);
    }
    const int picture = get_id_optional("Background");
    const int panel = get_id_optional("Panel");
    draw_over_menu_panel(gfx, m_Widgets, picture >= 0 ? GetWidget(picture) : nullptr,
                         panel >= 0 ? GetWidget(panel) : nullptr);
    if (!area) return;

    const SDL_Rect r{area->GetXPos(), area->GetYPos(), area->GetWidth(), area->GetHeight()};
    const sContinueCard card = continue_card();
    cKitPainter kit;
    kit.Panel(r, "card");
    cFont& title = kit.Font(EFontWeight::SEMIBOLD, 17);
    cFont& facts = kit.Font(EFontWeight::REGULAR, 14);
    cFont& saved = kit.Font(EFontWeight::REGULAR, 13);
    const int pad = kit_px(14);
    const int inner = r.w - 2 * pad;
    const int mid = r.x + r.w / 2;
    std::vector<std::pair<std::string, cFont*>> lines{{card.title, &title}};
    if (!card.facts.empty()) lines.emplace_back(card.facts, &facts);
    if (!card.saved.empty()) lines.emplace_back(card.saved, &saved);
    const int line_h = kit_px(24);
    int y = r.y + (r.h - (int)lines.size() * line_h) / 2;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string& text = kit.Fit(lines[i].first, *lines[i].second, inner);
        const sColor& color = i == 0 ? kit_color::TEXT_100 : (i == 1 && !card.facts.empty() ? kit_color::TEXT_200
                                                                                               : kit_color::TEXT_300);
        kit.DrawText(text, *lines[i].second, color, mid - kit.Width(text, *lines[i].second) / 2, y + kit_px(2));
        y += line_h;
    }
}
