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

#include "cSettingsPage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include "RmlScreenParts.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

namespace {
    /// Whether the text is a number and nothing else. A comma is as good as a point.
    bool parse_number(std::string text, double& number)
    {
        std::replace(text.begin(), text.end(), ',', '.');
        const auto first = text.find_first_not_of(' ');
        if(first == std::string::npos) return false;
        text = text.substr(first, text.find_last_not_of(' ') - first + 1);
        if(text.find_first_not_of("0123456789.-") != std::string::npos) return false;
        char* end = nullptr;
        number = std::strtod(text.c_str(), &end);
        return end && *end == '\0' && std::isfinite(number);
    }
}

std::string cSettingsPage::number_text(double value)
{
    char text[64];
    std::snprintf(text, sizeof(text), "%.2f", value);
    std::string result = text;
    std::replace(result.begin(), result.end(), ',', '.');
    result.erase(result.find_last_not_of('0') + 1);
    if(result.back() == '.') result.pop_back();
    return result == "-0" ? "0" : result;
}

cSettingsPage::cSettingsPage(const char* name) : cRmlScreen(name, "settings.rml") {}

void cSettingsPage::bind(Rml::DataModelConstructor& model)
{
    if(auto nav = model.RegisterStruct<sNavRow>()) {
        nav.RegisterMember("name", &sNavRow::name);
        nav.RegisterMember("info", &sNavRow::info);
        nav.RegisterMember("on", &sNavRow::on);
        nav.RegisterMember("changed", &sNavRow::changed);
    }
    model.RegisterArray<std::vector<sNavRow>>();
    if(auto choice = model.RegisterStruct<sChoice>()) {
        choice.RegisterMember("name", &sChoice::name);
        choice.RegisterMember("note", &sChoice::note);
        choice.RegisterMember("on", &sChoice::on);
    }
    model.RegisterArray<std::vector<sChoice>>();
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("heading", &sRow::heading);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("text", &sRow::text);
        row.RegisterMember("kind", &sRow::kind);
        row.RegisterMember("value", &sRow::value);
        row.RegisterMember("unit", &sRow::unit);
        row.RegisterMember("normal", &sRow::normal);
        row.RegisterMember("on", &sRow::on);
        row.RegisterMember("changed", &sRow::changed);
        row.RegisterMember("off", &sRow::off);
        row.RegisterMember("slider", &sRow::slider);
        row.RegisterMember("wide", &sRow::wide);
        row.RegisterMember("options", &sRow::options);
    }
    model.RegisterArray<std::vector<sRow>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"backdrop", &v.backdrop}, {"title", &v.title}, {"search", &v.search}, {"group", &v.group}, {"about", &v.about}, {"note", &v.note}, {"load", &v.load}}) {
        model.Bind(name, value);
    }
    model.Bind("bare", &v.bare);
    model.Bind("nav", &v.nav);
    model.Bind("rows", &v.rows);
    model.Bind("unsaved", &v.unsaved);
}

void cSettingsPage::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("group", [this](action a) {
        if(a.number() < 0 || a.number() >= int(m_Groups.size())) return;
        m_Group = a.number();
        m_View.search.clear();
        refresh();
        page().ScrollTo("#rows .set");
    });
    page().OnAction("flip", [this](action a) { if(valid(a.number(), EKind::SWITCH)) set(a.number(), m_Settings[a.number()].value == "1" ? "0" : "1"); });
    page().OnAction("slide", [this](action a) { if(valid(a.number(), EKind::NUMBER)) set(a.number(), a.text(1)); });
    page().OnAction("type", [this](action a) { type(a.number(), a.text(1)); });
    page().OnAction("typed", [this](action a) { leave_field(a.number()); });
    page().OnAction("add", [this](action a) { add(a.number(), a.number(1)); });
    page().OnAction("pick", [this](action a) {
        if(!valid(a.number(), EKind::CHOICE)) return;
        const auto& options = m_Settings[a.number()].options;
        if(a.number(1) >= 0 && a.number(1) < int(options.size())) set(a.number(), options[a.number(1)].value);
    });
    page().OnAction("reset", [this](action a) { if(a.number() >= 0 && a.number() < int(m_Settings.size())) set(a.number(), m_Settings[a.number()].normal); });
    page().OnAction("undo", [this](action) { read_all(); refresh(); });
    page().OnAction("load", [this](action) { load_ready_made(); });
    page().OnAction("save", [this](action) {
        save();
        go_back();
    });
    page().OnAction("back", [this](action) { leave(); });

    on_key(SDLK_ESCAPE, [this]() {
        if(m_View.search.empty()) return leave();
        m_View.search.clear();
        refresh();
    });
    const auto step = [this](int direction) {
        const int next = m_Group + direction;
        if(next < 0 || next >= int(m_Groups.size())) return;
        m_Group = next;
        m_View.search.clear();
        refresh();
        page().ScrollTo("#group-" + std::to_string(next));
    };
    on_key(SDLK_UP, [step]() { step(-1); });
    on_key(SDLK_DOWN, [step]() { step(1); });
}

void cSettingsPage::init(bool back)
{
    if(back) return refresh();      // from a question: what was changed stays
    page().Blur();
    auto& v = m_View;
    v.bare = !HasHud();
    v.title = title();
    v.search.clear();
    v.load = load_label();
    m_Group = 0;
    m_Groups = groups();
    read_all();
    refresh();
    if(v.bare && v.backdrop.empty()) {
        v.backdrop = page().AddPicture(window_manager().GetTheme().get_image("Backdrops", GetWidth() * 2 < GetHeight() * 3 ? "menu_soft_4_3.jpg" : "menu_soft.jpg"), "#backdrop");
        page().Refresh();
    }
}

void cSettingsPage::read_all()
{
    m_Note.clear();
    m_Typing = -1;
    m_Settings = read();
    for(auto& setting : m_Settings) setting.before = setting.value;
}

std::size_t cSettingsPage::find(const std::string& key) const
{
    for(std::size_t i = 0; i < m_Settings.size(); ++i) {
        if(m_Settings[i].key == key) return i;
    }
    throw std::out_of_range("No setting " + key);
}

bool cSettingsPage::valid(int id, EKind kind) const
{
    return id >= 0 && id < int(m_Settings.size()) && m_Settings[id].kind == kind && !m_Settings[id].off;
}

int cSettingsPage::num_unsaved() const
{
    return int(std::count_if(m_Settings.begin(), m_Settings.end(), [](const sSetting& setting) { return setting.value != setting.before; }));
}

/// Changes a setting. A number is brought into its range.
void cSettingsPage::set(int id, std::string value)
{
    auto& setting = m_Settings.at(id);
    if(setting.kind == EKind::NUMBER) {
        double number = 0;
        if(!parse_number(value, number)) return;
        if(setting.whole) number = std::round(number);
        value = number_text(std::clamp(number, setting.min, setting.max));
    }
    if(value != setting.value) {
        setting.value = std::move(value);
        changed(setting);
    }
    refresh();
}

/// While the player types a number, only the field shows it: on the way to "500" it is "5" and "50".
void cSettingsPage::type(int id, const std::string& text)
{
    if(valid(id, EKind::TEXT)) return set(id, text);
    if(!valid(id, EKind::NUMBER)) return;
    m_Typing = id;
    m_Typed = text;
    refresh();
}

void cSettingsPage::leave_field(int id)
{
    if(m_Typing != id) return;
    m_Typing = -1;
    set(id, std::exchange(m_Typed, {}));
    refresh();      // also if it was not a number: the field shows the value again
}

void cSettingsPage::add(int id, double steps)
{
    if(!valid(id, EKind::NUMBER)) return;
    m_Typing = -1;
    set(id, number_text(std::strtod(m_Settings[id].value.c_str(), nullptr) + steps * m_Settings[id].step));
}

void cSettingsPage::leave()
{
    const int unsaved = num_unsaved();
    if(unsaved == 0 && m_Note.empty()) return go_back();
    input_confirm([this]() { go_back(); }, "Leave without saving?\n" + (unsaved > 0 ? count(unsaved, "change", "changes") + " will be lost." : "What you loaded will be lost."), "Leave", true);
}

void cSettingsPage::refresh()
{
    auto& v = m_View;
    const std::string wanted = lower(v.search);
    v.unsaved = num_unsaved();
    v.note = v.unsaved > 0 ? count(v.unsaved, "change", "changes") + ", not saved yet" : m_Note.empty() ? "" : m_Note + ", not saved yet";
    v.nav.clear();
    v.rows.clear();
    for(int g = 0; g < int(m_Groups.size()); ++g) {
        const auto& group = m_Groups[g];
        int number = 0, different = 0;
        bool heading = !wanted.empty();
        for(int i = 0; i < int(m_Settings.size()); ++i) {
            const auto& setting = m_Settings[i];
            if(setting.group != group.key) continue;
            const bool is_changed = setting.normal.empty() ? setting.value != setting.before : setting.value != setting.normal;
            ++number;
            different += is_changed;
            if(wanted.empty() ? g != m_Group : lower(setting.name + "\n" + setting.text + "\n" + group.name).find(wanted) == std::string::npos) continue;
            if(std::exchange(heading, false)) {
                sRow row;
                row.heading = group.name;
                v.rows.push_back(std::move(row));
            }
            sRow row;
            row.id = i;
            row.name = setting.name;
            row.text = setting.text;
            row.value = m_Typing == i ? m_Typed : setting.value;
            row.unit = setting.unit;
            row.off = setting.off;
            row.changed = is_changed;
            switch(setting.kind) {
                case EKind::SWITCH:
                    row.kind = "switch";
                    row.on = setting.value == "1";
                    if(!setting.normal.empty()) row.normal = setting.normal == "1" ? "on" : "off";
                    break;
                case EKind::NUMBER:
                    row.kind = "number";
                    row.slider = setting.slider;
                    row.normal = setting.normal;
                    if(setting.unit == "%" && !row.normal.empty()) row.normal += " %";
                    break;
                case EKind::CHOICE:
                    row.kind = "choice";
                    for(const auto& option : setting.options) {
                        row.wide |= !option.note.empty();
                        row.options.push_back({option.name, option.note, option.value == setting.value});
                        if(option.value == setting.normal) row.normal = option.name;
                    }
                    break;
                case EKind::TEXT: row.kind = "text"; break;
            }
            v.rows.push_back(std::move(row));
        }
        v.nav.push_back({group.name, different > 0 ? std::to_string(different) + " changed" : std::to_string(number), wanted.empty() && g == m_Group, different > 0});
    }
    const bool searching = !wanted.empty();
    v.group = searching ? "Found" : m_Groups.empty() ? "" : m_Groups.at(m_Group).name;
    v.about = searching ? count(int(std::count_if(v.rows.begin(), v.rows.end(), [](const sRow& row) { return row.id >= 0; })), "setting", "settings") : m_Groups.empty() ? "" : m_Groups.at(m_Group).text;
    page().Refresh();
}
