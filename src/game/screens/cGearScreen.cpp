/*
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


#include "cGearScreen.h"
#include <algorithm>
#include <utility>
#include "RmlScreenParts.h"
#include "character/sGirl.h"

using namespace screen_parts;

cGearScreen::cGearScreen(const char* name) : cRmlScreen(name, "gear.rml") {}

void cGearScreen::bind(Rml::DataModelConstructor& model) {
    if (auto person = model.RegisterStruct<sPerson>()) {
        person.RegisterMember("name", &sPerson::name);
        person.RegisterMember("letters", &sPerson::letters);
        person.RegisterMember("kind", &sPerson::kind);
        person.RegisterMember("has", &sPerson::has);
        person.RegisterMember("value", &sPerson::value);
        person.RegisterMember("face", &sPerson::face);
        person.RegisterMember("orders", &sPerson::orders);
        person.RegisterMember("chosen", &sPerson::chosen);
    }
    model.RegisterArray<std::vector<sPerson>>();
    if (auto place = model.RegisterStruct<sPlace>()) {
        place.RegisterMember("id", &sPlace::id);
        place.RegisterMember("label", &sPlace::label);
        place.RegisterMember("what", &sPlace::what);
        place.RegisterMember("note", &sPlace::note);
        place.RegisterMember("order", &sPlace::order);
        place.RegisterMember("tone", &sPlace::tone);
    }
    model.RegisterArray<std::vector<sPlace>>();
    if (auto ware = model.RegisterStruct<sWares>()) {
        ware.RegisterMember("id", &sWares::id);
        ware.RegisterMember("name", &sWares::name);
        ware.RegisterMember("does", &sWares::does);
        ware.RegisterMember("workshop", &sWares::workshop);
        ware.RegisterMember("town", &sWares::town);
        ware.RegisterMember("store", &sWares::store);
        ware.RegisterMember("state", &sWares::state);
        ware.RegisterMember("on", &sWares::on);
        ware.RegisterMember("off", &sWares::off);
        ware.RegisterMember("chosen", &sWares::chosen);
    }
    model.RegisterArray<std::vector<sWares>>();
    if (auto deed = model.RegisterStruct<sDeed>()) {
        deed.RegisterMember("id", &sDeed::id);
        deed.RegisterMember("label", &sDeed::label);
        deed.RegisterMember("tip", &sDeed::tip);
        deed.RegisterMember("why_not", &sDeed::why_not);
        deed.RegisterMember("main", &sDeed::main);
    }
    model.RegisterArray<std::vector<sDeed>>();
    if (auto option = model.RegisterStruct<sOption>()) {
        option.RegisterMember("label", &sOption::label);
        option.RegisterMember("tip", &sOption::tip);
        option.RegisterMember("on", &sOption::on);
    }
    model.RegisterArray<std::vector<sOption>>();
    if (auto choice = model.RegisterStruct<sSwitch>()) {
        choice.RegisterMember("label", &sSwitch::label);
        choice.RegisterMember("text", &sSwitch::text);
        choice.RegisterMember("on", &sSwitch::on);
    }
    model.RegisterArray<std::vector<sSwitch>>();
    if (auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tip", &sFact::tip);
    }
    model.RegisterArray<std::vector<sFact>>();
    if (auto text = model.RegisterStruct<sText>()) {
        text.RegisterMember("text", &sText::text);
        text.RegisterMember("tone", &sText::tone);
    }
    model.RegisterArray<std::vector<sText>>();

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"title", &v.title}, {"people_title", &v.people_title}, {"value_title", &v.value_title}, {"nobody", &v.nobody}, {"has_tip", &v.has_tip}, {"store_title", &v.store_title}, {"name", &v.name}
                              , {"strength", &v.strength}, {"strip", &v.strip}, {"strip_tip", &v.strip_tip}, {"habit_title", &v.habit_title}, {"habit_tip", &v.habit_tip}
                              , {"ware", &v.ware}, {"about", &v.about}, {"store_note", &v.store_note}, {"wishes_title", &v.wishes_title}, {"grade_title", &v.grade_title}
                              , {"grade_note", &v.grade_note}, {"more", &v.more}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"has_girl", &v.has_girl}, {"can_strip", &v.can_strip}, {"has_store", &v.has_store}}) model.Bind(name, value);
    model.Bind("people", &v.people);
    model.Bind("notes", &v.notes);
    model.Bind("places", &v.places);
    model.Bind("habits", &v.habits);
    model.Bind("wares", &v.wares);
    model.Bind("ware_notes", &v.ware_notes);
    model.Bind("deeds", &v.deeds);
    model.Bind("facts", &v.facts);
    model.Bind("grades", &v.grades);
    model.Bind("switches", &v.switches);
}

void cGearScreen::setup() {
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("person", [this](action a) { choose_person(a.number()); });
    page().OnAction("ware", [this](action a) { choose_ware(a.number()); });
    page().OnAction("strip", [this](action) { if (girl()) { strip(); refresh(); } });
    page().OnAction("cancel", [this](action a) { if (girl()) { cancel(a.number()); refresh(); } });
    page().OnAction("habit", [this](action a) { if (girl()) { choose_habit(a.number()); refresh(); } });
    page().OnAction("run", [this](action a) { if (girl()) { run(a.text()); refresh(); } });
    page().OnAction("grade", [this](action a) { choose_grade(a.number()); refresh(); });
    page().OnAction("toggle", [this](action a) { toggle(a.number()); refresh(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for (auto key : {SDLK_UP, SDLK_W}) on_key(key, [this]() { step_ware(-1); });
    for (auto key : {SDLK_DOWN, SDLK_S}) on_key(key, [this]() { step_ware(1); });
    for (auto key : {SDLK_LEFT, SDLK_A}) on_key(key, [this]() { step_person(-1); });
    for (auto key : {SDLK_RIGHT, SDLK_D}) on_key(key, [this]() { step_person(1); });
}

sGirl* cGearScreen::girl() const {
    return m_Girl >= 0 && m_Girl < static_cast<int>(m_People.size()) ? m_People[m_Girl] : nullptr;
}

void cGearScreen::init(bool back) {
    page().Blur();
    const sGirl* before = girl();
    m_People = find_people();
    const auto found = std::find(m_People.begin(), m_People.end(), before);
    m_Girl = found == m_People.end() ? 0 : static_cast<int>(found - m_People.begin());
    refresh();
}

void cGearScreen::choose_person(int index) {
    m_Girl = index;
    refresh();
}

void cGearScreen::choose_ware(int id) {
    m_Ware = id;
    refresh();
}

void cGearScreen::step_person(int direction) {
    choose_person(std::clamp(m_Girl + direction, 0, std::max(0, static_cast<int>(m_People.size()) - 1)));
    page().ScrollTo("#person-" + std::to_string(m_Girl));
}

void cGearScreen::step_ware(int direction) {
    const auto& wares = m_View.wares;
    const auto found = std::find_if(wares.begin(), wares.end(), [this](const sWares& ware) { return ware.id == m_Ware; });
    if (found == wares.end()) return;
    const int at = std::clamp(static_cast<int>(found - wares.begin()) + direction, 0, static_cast<int>(wares.size()) - 1);
    choose_ware(wares[at].id);
    page().ScrollTo("#ware-" + std::to_string(m_Ware));
}

cGearScreen::sPerson cGearScreen::person(const sGirl& girl) const {
    sPerson row;
    row.name = girl.FullName();
    row.letters = initials(girl.FullName());
    row.face = static_cast<int>(girl.GetID() % NUM_FACES);
    row.chosen = &girl == this->girl();
    return row;
}

void cGearScreen::refresh() {
    m_View = {};
    m_View.has_girl = girl() != nullptr;
    if (m_View.has_girl) m_View.name = girl()->FullName();
    fill();
    page().Refresh();
}
