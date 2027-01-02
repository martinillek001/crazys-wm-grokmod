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

#include "cScreenNewGame.h"
#include <algorithm>
#include <utility>
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "cGirls.h"
#include "cNameList.h"
#include "cRival.h"
#include "character/cPlayer.h"

extern std::string monthnames[13];
extern std::string g_ReturnText;
extern int g_ReturnInt;
extern cNameList g_BoysNameList;
extern cNameList g_SurnameList;

namespace {
    constexpr int MONTHS = 12, DAYS = 30;       // each month has 30 days

    std::string trimmed(const std::string& text)
    {
        const auto first = text.find_first_not_of(" \t");
        return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t") - first + 1);
    }
}

cScreenNewGame::cScreenNewGame() : cRmlScreen("New Game", "new_game.rml") {}

void cScreenNewGame::bind(Rml::DataModelConstructor& model)
{
    if(auto rival = model.RegisterStruct<sRival>()) {
        rival.RegisterMember("name", &sRival::name);
        rival.RegisterMember("about", &sRival::about);
        rival.RegisterMember("character", &sRival::character);
    }
    model.RegisterArray<std::vector<sRival>>();
    model.RegisterArray<std::vector<Rml::String>>();
    auto& v = m_View;
    for(auto [name, value] : {std::pair{"first", &v.first}, {"last", &v.last}, {"brothel", &v.brothel}, {"birthday", &v.birthday}, {"sign", &v.sign},
                              {"difficulty", &v.difficulty}, {"note", &v.note}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"no_first", &v.no_first}, {"no_last", &v.no_last}, {"no_brothel", &v.no_brothel}}) model.Bind(name, value);
    model.Bind("month", &v.month);
    model.Bind("day", &v.day);
    model.Bind("months", &v.months);
    model.Bind("rivals", &v.rivals);
}

void cScreenNewGame::setup()
{
    using action = const cRmlPage::sAction&;
    auto& v = m_View;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("names", [this](action) { refresh(); });
    page().OnAction("another", [this](action) { random_name(); refresh(); });
    page().OnAction("month", [this](action a) { set_birthday(a.number(), m_View.day); });
    page().OnAction("day", [this](action a) { set_birthday(m_View.month, a.number()); });
    page().OnAction("rival", [this](action a) { set_rival(a.number(), a.number(1)); });
    page().OnAction("rules", [this](action) { push_window("GameSetup"); });
    page().OnAction("cancel", [this](action) { go_back(); });
    page().OnAction("start", [this](action) { start_game(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { start_game(); });
    on_key(SDLK_PAGEUP, [this, &v]() { set_birthday(v.month - 1, v.day); });
    on_key(SDLK_PAGEDOWN, [this, &v]() { set_birthday(v.month + 1, v.day); });
    on_key(SDLK_HOME, [this, &v]() { set_birthday(v.month, v.day - 1); });
    on_key(SDLK_END, [this, &v]() { set_birthday(v.month, v.day + 1); });
}

void cScreenNewGame::init(bool back)
{
    LoadNames();
    if(!back) {
        page().Blur();
        g_Game = IGame::CreateGame();
        auto& v = m_View;
        v.months.clear();
        for(int month = 1; month <= MONTHS; ++month) v.months.push_back(monthnames[month].substr(0, 3));
        v.brothel.clear();
        random_name();
        v.month = g_Dice.in_range(1, MONTHS);
        v.day = g_Dice.in_range(1, DAYS);
    }
    // after the game rules too: the star sign depends on the horoscope chosen there
    refresh();
}

void cScreenNewGame::random_name()
{
    m_View.first = g_BoysNameList.random();
    m_View.last = g_SurnameList.random();
}

void cScreenNewGame::set_birthday(int month, int day)
{
    m_View.month = std::clamp(month, 1, MONTHS);
    m_View.day = std::clamp(day, 1, DAYS);
    refresh();
}

void cScreenNewGame::set_rival(int index, int character)
{
    if(index < 0 || index >= diplomacy::STARTING_RIVALS || character >= diplomacy::CHARACTERS) return;
    g_Game->rivals().starting_character(index, character < 0 ? nullptr : &diplomacy::ALL_CHARACTERS[character]);
    refresh();
}

void cScreenNewGame::start_game()
{
    refresh();
    if(!m_View.note.empty()) return;
    auto& player = g_Game->player();
    player.SetName(trimmed(m_View.first), "", trimmed(m_View.last));
    player.SetBirthMonth(m_View.month);
    player.SetBirthDay(m_View.day);
    g_ReturnInt = 1;
    g_ReturnText = trimmed(m_View.brothel);
    replace_window("Preparing Game");
}

void cScreenNewGame::refresh()
{
    auto& v = m_View;
    v.no_first = trimmed(v.first).empty();
    v.no_last = trimmed(v.last).empty();
    v.no_brothel = trimmed(v.brothel).empty();
    v.note = v.no_first || v.no_last ? "You need a first and a last name." : v.no_brothel ? "Your brothel needs a name." : "";
    v.birthday = monthnames[v.month] + " " + std::to_string(v.day);
    v.sign = cGirls::GetHoroscopeName(v.month, v.day);
    const auto& rivals = g_Game->rivals();
    v.difficulty = std::string("Difficulty: ") + diplomacy::difficulty_name(rivals.starting_difficulty());
    v.rivals.clear();
    for(int i = 0; i < diplomacy::STARTING_RIVALS; ++i) {
        const auto* character = rivals.starting_character(i);
        int number = -1;
        for(int c = 0; c < diplomacy::CHARACTERS; ++c) if(character && *character == diplomacy::ALL_CHARACTERS[c]) number = c;
        v.rivals.push_back({cRivalManager::starting_house(i), character ? diplomacy::description(*character) : "Chance picks its character.", number});
    }
    page().Refresh();
}
