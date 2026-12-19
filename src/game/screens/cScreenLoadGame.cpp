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
#include "cScreenLoadGame.hpp"
#include "utils/FileList.h"
#include "widgets/IListBox.h"
#include "SavesList.h"
#include "interface/cWindowManager.h"
#include <ctime>
#include "cMenuPanel.h"

namespace {
    std::string thousands(long value) {
        std::string digits = std::to_string(value < 0 ? -value : value);
        for (int i = (int)digits.size() - 3; i > 0; i -= 3) digits.insert((std::size_t)i, ",");
        return (value < 0 ? "-" : "") + digits;
    }
}

extern std::string g_ReturnText;
extern int g_ReturnInt;



cScreenLoadGame::cScreenLoadGame(const std::string& save_folder) :
    cInterfaceWindowXML("LoadMenu.xml"),
    m_SavesPath(DirPath::expand_path(save_folder).c_str())
{
}

void cScreenLoadGame::load_game()
{
    //    nothing selected means nothing more to do
    std::string file = selected_file();
    if (file.empty())
    {
        return;
    }
    auto lp = m_SavesPath;
    lp << file;
    g_ReturnText = lp.str();
    g_ReturnInt = 0;
    replace_window("Preparing Game");
}

namespace {
    // the answers of the confirmation question; "No" comes first, so that it is the one that is highlighted
    enum { DELETE_NO = 0, DELETE_YES = 1 };
}

void cScreenLoadGame::ask_delete()
{
    if (id_delete < 0)
    {
        return;
    }
    // remember the file, because the list may change while the question is open
    m_DeleteCandidate = selected_file();
    if (m_DeleteCandidate.empty())
    {
        return;
    }

    input_choice("Do you really want to delete the saved game '" + save_title(m_DeleteCandidate, {}) +
                 "'? This cannot be undone.",
                 {"No, keep it", "Yes, delete it"}, [this](int answer) {
        if (answer == DELETE_YES && !m_DeleteCandidate.empty())
        {
            delete_save(m_DeleteCandidate);
        }
        m_DeleteCandidate.clear();
    });
}

void cScreenLoadGame::delete_save(const std::string& file_name)
{
    SavesList list;
    list.BuildSaveGameList(m_SavesPath);
    if (!list.DeleteSave(m_SavesPath, file_name))
    {
        window_manager().PushToast(EToastKind::DANGER, "Could not delete the save", file_name);
    }
    init(false);
}

void cScreenLoadGame::update_buttons()
{
    if (id_delete >= 0)
    {
        DisableWidget(id_delete, GetLastSelectedItemFromList(id_saveslist) == -1);
    }
}

void cScreenLoadGame::OnKeyPress(SDL_Keysym keysym)
{
    if(keysym.sym == SDLK_BACKSPACE || keysym.sym == SDLK_ESCAPE) {
        MarkKeyHandled();
        pop_window();
        return;
    }
    // Enter, Delete and the arrow keys
    cInterfaceWindowXML::OnKeyPress(keysym);
}

void cScreenLoadGame::init(bool back)
{
    SavesList list;
    list.BuildSaveGameList(m_SavesPath);

    Focused();
    // a question that was open is not answered any more
    m_DeleteCandidate.clear();
    auto lb = GetListBox(id_saveslist);
    lb->Clear();
    m_Files.clear();
    const long long now = (long long)std::time(nullptr);
    int i = 0;
    for (auto& save : list.get_saves(m_SavesPath))                        // the newest first
    {
        // a save made by an older version, or one that could not be read, has no buildings
        const bool known = save.Data.Buildings > 0;
        lb->AddRow(i, [&](const std::string& query) -> FormattedCellData {
            if(query == "Name") {
                return mk_text(save_title(save.File, save.Data.Name));
            } else if (query == "Money") {
                return FormattedCellData{save.Data.Money, thousands(save.Data.Money)};
            } else if (query == "WeeksPlayed") {
                return mk_num(save.Data.WeeksPlayed + 1);
            } else if (query == "Buildings") {
                return known ? mk_num(save.Data.Buildings) : FormattedCellData{-1, "-"};
            } else if (query == "Girls") {
                return known && save.Data.Girls >= 0 ? mk_num(save.Data.Girls) : FormattedCellData{-1, "-"};
            } else if (query == "Saved") {
                return FormattedCellData{save.Data.LastSaveTime, describe_save_time(save.Data.LastSaveTime, now)};
            } else {
                return mk_error(query);
            }
        }, COLOR_NEUTRAL);
        m_Files.push_back(save.File);
        ++i;
    }
    if (m_HintId >= 0) {
        EditTextItem(i == 0 ? "You have no saved games yet. The game saves itself each time you press Next Week."
                            : "Your saved games, the newest first. Double-click one or press Enter to load it.",
                     m_HintId);
    }
    // the newest is ready to load
    if (i > 0) SetSelectedItemInList(id_saveslist, 0, false, true);
    update_buttons();
}

std::string cScreenLoadGame::save_title(const std::string& file, const std::string& name)
{
    if (file == "autosave.gam") return name.empty() ? "Autosave" : "Autosave \xC2\xB7 " + name;
    const std::string suffix = ".gam";
    if (file.size() > suffix.size() && file.compare(file.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return file.substr(0, file.size() - suffix.size());
    }
    return file;
}

std::string cScreenLoadGame::selected_file()
{
    int selection = GetLastSelectedItemFromList(id_saveslist);
    if (selection < 0 || selection >= (int)m_Files.size()) return {};
    return m_Files[selection];
}

void cScreenLoadGame::set_ids() {
    id_saveslist = get_id("FileName");
    int id_load = get_id("LoadGame");
    // older interface files do not have the delete button
    id_delete = get_id_optional("DeleteGame");

    m_HintId = get_id_optional("LoadHint");
    SetButtonCallback(id_load, [this]() { load_game(); });
    SetButtonHotKey(id_load, SDLK_KP_ENTER);
    AddKeyCallback(SDLK_RETURN, [this]() { load_game(); });
    SetListBoxDoubleClickCallback(id_saveslist, [this](int sel) { load_game(); });
    SetListBoxHotKeys(id_saveslist, SDLK_UP, SDLK_DOWN);
    SetListBoxSelectionCallback(id_saveslist, [this](int) { update_buttons(); });
    if (id_delete >= 0)
    {
        SetButtonCallback(id_delete, [this]() { ask_delete(); });
        SetButtonHotKey(id_delete, SDLK_DELETE);
    }
}

void cScreenLoadGame::Draw(const CGraphics& gfx)
{
    // the window, then the picture, a dark panel over it, and the list on the panel
    if (m_Background && m_Border) {
        m_Border.DrawSurface(m_XPos, m_YPos);
        m_Background.DrawSurface(m_XPos + m_BorderSize, m_YPos + m_BorderSize);
    }
    const int picture = get_id_optional("Background");
    const int panel = get_id_optional("Panel");
    draw_over_menu_panel(gfx, m_Widgets, picture >= 0 ? GetWidget(picture) : nullptr,
                         panel >= 0 ? GetWidget(panel) : nullptr);
}
