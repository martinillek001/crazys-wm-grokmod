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

#include "cScreenLoadGame.h"
#include <algorithm>
#include <ctime>
#include <utility>
#include "RmlScreenParts.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

extern std::string g_ReturnText;
extern int g_ReturnInt;

cScreenLoadGame::cScreenLoadGame(const std::string& save_folder) :
    cRmlScreen("Load Game", "load_game.rml"), m_SavesPath(DirPath::expand_path(save_folder).c_str()) {}

void cScreenLoadGame::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) {
        if(auto head = model.RegisterStruct<sHead>()) {
            head.RegisterMember("id", &sHead::id);
            head.RegisterMember("name", &sHead::name);
            head.RegisterMember("icon", &sHead::icon);
            head.RegisterMember("sorted", &sHead::sorted);
        }
        model.RegisterArray<std::vector<sHead>>();
        if(auto row = model.RegisterStruct<sRow>()) {
            row.RegisterMember("name", &sRow::name);
            row.RegisterMember("week", &sRow::week);
            row.RegisterMember("gold", &sRow::gold);
            row.RegisterMember("buildings", &sRow::buildings);
            row.RegisterMember("girls", &sRow::girls);
            row.RegisterMember("saved", &sRow::saved);
        }
        model.RegisterArray<std::vector<sRow>>();
        model.Bind("about", &m_View.about);
        model.Bind("heads", &m_View.heads);
        model.Bind("rows", &m_View.rows);
        model.Bind("chosen", &m_View.chosen);
    });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("sort", [this](action a) {
        if(a.number() < 0 || a.number() >= NUM_COLUMNS) return;
        // numbers and dates start with the largest
        m_Descending = a.number() == m_Column ? !m_Descending : a.number() != NAME;
        m_Column = a.number();
        const std::string file = selected_file();
        sort();
        // the same save stays marked
        for(int i = 0; i < int(m_Saves.size()); ++i) if(m_Saves[i].File == file) m_View.chosen = i;
        refresh();
    });
    page().OnAction("load", [this](action) { load_game(); });
    page().OnAction("delete", [this](action) { ask_delete(); });
    page().OnAction("back", [this](action) { go_back(); });
    on_key(SDLK_UP, [this]() { choose(m_View.chosen - 1); });
    on_key(SDLK_DOWN, [this]() { choose(m_View.chosen + 1); });
    on_key(SDLK_HOME, [this]() { choose(0); });
    on_key(SDLK_END, [this]() { choose(int(m_Saves.size()) - 1); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { load_game(); });
    on_key(SDLK_DELETE, [this]() { ask_delete(); });
    for(auto key : {SDLK_ESCAPE, SDLK_BACKSPACE}) on_key(key, [this]() { go_back(); });
}

void cScreenLoadGame::init(bool back)
{
    if(!back) {
        page().Blur();
        m_Column = SAVED;
        m_Descending = true;
        m_View.chosen = 0;      // the newest is ready to load
        read_saves();
    }
    refresh();
    choose(m_View.chosen);
}

void cScreenLoadGame::read_saves()
{
    SavesList list;
    list.BuildSaveGameList(m_SavesPath);
    m_Saves = list.get_saves(m_SavesPath);
    sort();
}

void cScreenLoadGame::sort()
{
    const auto number = [this](const sSaveData& data) {
        switch(m_Column) {
            case WEEK:      return data.WeeksPlayed;
            case GOLD:      return data.Money;
            case BUILDINGS: return data.Buildings;
            case GIRLS:     return data.Girls;
            default:        return data.LastSaveTime;
        }
    };
    std::stable_sort(m_Saves.begin(), m_Saves.end(), [&](const auto& left, const auto& right) {
        const auto& a = m_Descending ? right : left;
        const auto& b = m_Descending ? left : right;
        if(m_Column == NAME) return lower(save_title(a.File, a.Data.Name)) < lower(save_title(b.File, b.Data.Name));
        return number(a.Data) < number(b.Data);
    });
}

void cScreenLoadGame::refresh()
{
    auto& v = m_View;
    v.heads.clear();
    for(auto [id, name] : {std::pair{"name", "Save"}, {"week", "Week"}, {"gold", "Gold"}, {"buildings", "Buildings"}, {"girls", "Girls"}, {"saved", "Saved"}}) {
        const bool sorted = int(v.heads.size()) == m_Column;
        v.heads.push_back({id, name, sorted ? icon_file(m_Descending ? "chevron-down" : "chevron-up") : "", sorted});
    }
    v.rows.clear();
    const long long now = (long long)std::time(nullptr);
    for(const auto& save : m_Saves) {
        // a save made by an older version, or one that could not be read, has no buildings
        const bool known = save.Data.Buildings > 0;
        v.rows.push_back({save_title(save.File, save.Data.Name), std::to_string(save.Data.WeeksPlayed + 1), gold_text(save.Data.Money),
                          known ? std::to_string(save.Data.Buildings) : "-", known && save.Data.Girls >= 0 ? std::to_string(save.Data.Girls) : "-",
                          describe_save_time(save.Data.LastSaveTime, now)});
    }
    v.chosen = std::clamp(v.chosen, 0, std::max(0, int(v.rows.size()) - 1));
    v.about = v.rows.empty() ? "You have no saved games yet. The game saves itself each time you press Next Week."
                             : count(int(v.rows.size()), "saved game", "saved games") + ". The game also saves itself each time you press Next Week.";
    page().Refresh();
}

void cScreenLoadGame::choose(int row)
{
    if(row < 0 || row >= int(m_Saves.size())) return;
    m_View.chosen = row;
    page().Refresh();
    page().ScrollTo("#save-" + std::to_string(row));
}

void cScreenLoadGame::load_game()
{
    const std::string file = selected_file();
    if(file.empty()) return;
    auto path = m_SavesPath;
    path << file;
    g_ReturnText = path.str();
    g_ReturnInt = 0;
    replace_window("Preparing Game");
}

void cScreenLoadGame::ask_delete()
{
    const std::string file = selected_file();
    if(file.empty()) return;
    const auto& data = m_Saves[m_View.chosen].Data;
    input_confirm([this, file]() { delete_save(file); },
                  "Delete " + save_title(file, data.Name) + "?\nWeek " + std::to_string(data.WeeksPlayed + 1) + ". It cannot be brought back.", "Delete", true);
}

void cScreenLoadGame::delete_save(const std::string& file_name)
{
    SavesList list;
    list.BuildSaveGameList(m_SavesPath);
    if(!list.DeleteSave(m_SavesPath, file_name)) {
        window_manager().PushToast(EToastKind::DANGER, "Could not delete the save", file_name);
    }
    read_saves();
    refresh();
}

std::string cScreenLoadGame::save_title(const std::string& file, const std::string& name)
{
    if(file == "autosave.gam") return name.empty() ? "Autosave" : "Autosave \xC2\xB7 " + name;
    const std::string suffix = ".gam";
    if(file.size() > suffix.size() && file.compare(file.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return file.substr(0, file.size() - suffix.size());
    }
    return file;
}

std::string cScreenLoadGame::selected_file() const
{
    return m_View.chosen >= 0 && m_View.chosen < int(m_Saves.size()) ? m_Saves[m_View.chosen].File : std::string{};
}
