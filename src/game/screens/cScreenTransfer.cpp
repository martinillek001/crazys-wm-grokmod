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

#include "cScreenTransfer.h"
#include <algorithm>
#include <utility>
#include "IGame.h"
#include "cGirls.h"
#include "cHud.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/queries.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"

using namespace screen_parts;

namespace {
    enum ETab { ALL, RESTING, WORKING, SLAVES };
    constexpr const char* TAB_NAMES[] = {"All", "Day off", "Working", "Slaves"};
    constexpr int NUM_TABS = 4;
    constexpr int REFUSES_OFTEN = 30;

    bool is_on(const sGirl& girl, JOBS job) { return girl.m_DayJob == job || girl.m_NightJob == job; }

    /// On the street on both shifts she needs no room, see cBuilding::girls_in_rooms.
    bool has_room(const sGirl& girl) { return girl.m_DayJob != JOB_WHORESTREETS || girl.m_NightJob != JOB_WHORESTREETS; }

    const char* room_tone(int free) { return free <= 0 ? "text-bad" : free <= 2 ? "text-warn" : "text-good"; }
    std::string free_text(int free) { return free > 0 ? std::to_string(free) + " free" : "full"; }
    std::string rooms_text(const cBuilding& building, int used) { return std::to_string(used) + " / " + count(building.num_rooms(), "room", "rooms"); }

    std::vector<cBuilding*> all_buildings() {
        std::vector<cBuilding*> buildings;
        for(const auto& building : g_Game->buildings().buildings()) buildings.push_back(building.get());
        return buildings;
    }
}

cScreenTransfer::cScreenTransfer() : cRmlScreen("Transfer Screen", "transfer.rml") { m_View.sides.resize(2); }
cScreenTransfer::~cScreenTransfer() = default;

void cScreenTransfer::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("day", &sRow::day);
        row.RegisterMember("night", &sRow::night);
        row.RegisterMember("note", &sRow::note);
        row.RegisterMember("note_tone", &sRow::note_tone);
        row.RegisterMember("note_icon", &sRow::note_icon);
        row.RegisterMember("note_tip", &sRow::note_tip);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("stats", &sRow::stats);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("label", &sTab::label);
        tab.RegisterMember("count", &sTab::count);
    }
    model.RegisterArray<std::vector<sTab>>();
    if(auto place = model.RegisterStruct<sPlace>()) {
        place.RegisterMember("name", &sPlace::name);
        place.RegisterMember("icon", &sPlace::icon);
        place.RegisterMember("girls", &sPlace::girls);
        place.RegisterMember("free", &sPlace::free);
        place.RegisterMember("tone", &sPlace::tone);
        place.RegisterMember("on", &sPlace::on);
    }
    model.RegisterArray<std::vector<sPlace>>();
    if(auto side = model.RegisterStruct<sSide>()) {
        side.RegisterMember("name", &sSide::name);
        side.RegisterMember("icon", &sSide::icon);
        side.RegisterMember("rooms", &sSide::rooms);
        side.RegisterMember("free", &sSide::free);
        side.RegisterMember("free_tone", &sSide::free_tone);
        side.RegisterMember("after", &sSide::after);
        side.RegisterMember("after_free", &sSide::after_free);
        side.RegisterMember("after_tone", &sSide::after_tone);
        side.RegisterMember("search", &sSide::search);
        side.RegisterMember("sort", &sSide::sort);
        side.RegisterMember("nobody", &sSide::nobody);
        side.RegisterMember("move", &sSide::move);
        side.RegisterMember("move_to", &sSide::move_to);
        side.RegisterMember("move_not", &sSide::move_not);
        side.RegisterMember("used", &sSide::used);
        side.RegisterMember("tab", &sSide::tab);
        side.RegisterMember("num_chosen", &sSide::num_chosen);
        side.RegisterMember("open", &sSide::open);
        side.RegisterMember("down", &sSide::down);
        side.RegisterMember("tabs", &sSide::tabs);
        side.RegisterMember("rows", &sSide::rows);
    }
    model.RegisterArray<std::vector<sSide>>();

    model.Bind("sides", &m_View.sides);
    model.Bind("places", &m_View.places);
    model.Bind("side", &m_View.side);
    model.Bind("dragging", &m_View.dragging);
    model.Bind("open", &m_View.open);
}

void cScreenTransfer::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    // the first number of an action is the side
    page().OnAction("places", [this](action a) { open_places(a.number()); });
    page().OnAction("place", [this](action a) {
        const auto buildings = all_buildings();
        if(a.number(1) >= 0 && a.number(1) < int(buildings.size())) show(a.number(), buildings[a.number(1)]);
    });
    page().OnAction("girls", [this](action a) {
        if(!m_Buildings[a.number()]) return;
        set_active_building(m_Buildings[a.number()]);
        push_window("Girl Management");
    });
    page().OnAction("tab", [this](action a) { m_View.sides[a.number()].tab = a.number(1); use_side(a.number()); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows the best, or starts with A
        auto& side = m_View.sides[a.number()];
        side.down = side.sort == a.text(1) ? !side.down : a.text(1).rfind("stat", 0) == 0;
        side.sort = a.text(1);
        use_side(a.number());
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), a.number(1), true); });
    page().OnAction("all", [this](action a) {
        const int side = a.number();
        const auto& rows = m_View.sides[side].rows;
        const bool all = std::all_of(rows.begin(), rows.end(), [](const sRow& row) { return row.chosen; });
        m_Chosen[side].clear();
        if(!all) for(const auto& row : rows) m_Chosen[side].insert(row.girl);
        use_side(side);
    });
    page().OnAction("move", [this](action a) { move_girls(a.number()); });
    page().OnAction("drag", [this](action a) {
        const int side = a.number(), id = a.number(1);
        if(!m_Buildings[side] || id < 0 || id >= m_Buildings[side]->num_girls()) return;
        // she, or all that are chosen if she is one of them
        const auto girl = m_Buildings[side]->get_girl(id)->GetID();
        if(!m_Chosen[side].count(girl)) m_Chosen[side] = {girl};
        m_View.dragging = side;
        use_side(side);
    });
    page().OnAction("dragged", [this](action) { m_View.dragging = -1; page().Refresh(); });
    page().OnAction("drop", [this](action a) { if(m_View.dragging == 1 - a.number()) move_girls(1 - a.number()); });

    on_key(SDLK_ESCAPE, [this]() { if(m_View.open) open_places(-1); else go_back(); });
    on_key(SDLK_UP, [this]() { step(-1); });
    on_key(SDLK_DOWN, [this]() { step(1); });
    on_key(SDLK_A, [this]() { use_side(Left); });
    on_key(SDLK_D, [this]() { use_side(Right); });
    on_key(SDLK_RIGHT, [this]() { move_girls(Left); });
    on_key(SDLK_LEFT, [this]() { move_girls(Right); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenTransfer::init(bool back)
{
    page().Blur();
    const auto buildings = all_buildings();
    auto exists = [&](cBuilding* building) { return building && std::find(buildings.begin(), buildings.end(), building) != buildings.end(); };
    for(auto& side : m_View.sides) {
        side.open = false;
        if(!back) {
            side.search.clear();
            side.tab = ALL;
        }
    }
    m_View.dragging = -1;

    // the building in use at the left, and another one at the right; buildings may have been sold since
    const auto before = m_Buildings;
    if(!back || !exists(m_Buildings[Left])) {
        m_Buildings[Left] = window_manager().GetActiveBuilding();
        if(!exists(m_Buildings[Left])) m_Buildings[Left] = buildings.empty() ? nullptr : buildings.front();
    }
    if(!exists(m_Buildings[Right]) || m_Buildings[Right] == m_Buildings[Left]) {
        m_Buildings[Right] = nullptr;
        for(auto* building : buildings) if(!m_Buildings[Right] && building != m_Buildings[Left]) m_Buildings[Right] = building;
    }
    for(int side : {Left, Right}) {
        if(back && before[side] == m_Buildings[side]) continue;
        m_Chosen[side].clear();
        m_Cursor[side] = -1;
    }
    if(!back) {
        m_Side = Left;
        // the girl who was chosen before
        const auto girl = selected_girl();
        if(girl && girl->m_Building && girl->m_Building == m_Buildings[Left]) m_Chosen[Left] = {girl->GetID()};
    }
    refresh();
    if(!m_Chosen[Left].empty()) page().ScrollTo("#side-0 .row.chosen");
}

void cScreenTransfer::show(int side, cBuilding* building)
{
    if(building != m_Buildings[side]) {
        if(building == m_Buildings[1 - side]) {
            std::swap(m_Buildings[Left], m_Buildings[Right]);
            std::swap(m_Chosen[Left], m_Chosen[Right]);
            std::swap(m_Cursor[Left], m_Cursor[Right]);
        } else {
            m_Buildings[side] = building;
            m_Chosen[side].clear();
            m_Cursor[side] = -1;
        }
    }
    for(auto& one : m_View.sides) one.open = false;
    refresh();
}

void cScreenTransfer::open_places(int side)
{
    for(int i : {Left, Right}) m_View.sides[i].open = i == side && !m_View.sides[i].open;
    refresh();
}

void cScreenTransfer::use_side(int side)
{
    m_Side = side;
    refresh();
}

void cScreenTransfer::refresh()
{
    auto& v = m_View;
    v.side = m_Side;
    v.open = v.sides[Left].open || v.sides[Right].open;
    v.places.clear();
    for(auto* building : all_buildings()) {
        v.places.push_back({building->name(), icon_file(hud_building_icon(building->type())), count(building->num_girls(), "girl", "girls"),
                            free_text(building->free_rooms()), room_tone(building->free_rooms()),
                            (v.sides[Left].open && building == m_Buildings[Left]) || (v.sides[Right].open && building == m_Buildings[Right])});
    }
    for(int side : {Left, Right}) fill_side(side);
    for(int side : {Left, Right}) fill_outlook(side);
    page().Refresh();
}

cScreenTransfer::sNote cScreenTransfer::note_of(const sGirl& girl)
{
    auto& building = *girl.m_Building;
    auto job_name = [](JOBS job) { return g_Game->job_manager().get_job_name(job); };
    auto needed = [](std::string text, std::string tip) { return sNote{std::move(text), "text-warn", icon_file("warning"), std::move(tip)}; };
    auto can_go = [](std::string text, std::string tip) { return sNote{std::move(text), "", icon_file("info"), std::move(tip)}; };

    for(JOBS job : {JOB_CASINOMANAGER, JOB_CHAIRMAN, JOB_DOCTORE, JOB_FARMMANGER, JOB_HEADGIRL, JOB_MATRON, JOB_DIRECTOR}) {
        if(is_on(girl, job)) return needed(job_name(job) + " here", "She is in charge here. Nobody is after she goes.");
    }
    if(girl.m_DayJob == JOB_RESTING && girl.m_NightJob == JOB_RESTING) return {"Free to move", "text-good", icon_file("check"), "She has no work here."};
    if(is_on(girl, JOB_COUNSELOR)) {
        if(Num_Patients(building, false) + Num_Patients(building, true) > 0) return needed("Has patients", "Rehab and therapy need a counselor.");
        return can_go("Has no patients", "Nobody here needs a counselor now.");
    }
    if(is_on(girl, JOB_DOCTOR)) {
        if(GetNumberPatients(building, false) + GetNumberPatients(building, true) > 0) return needed("Has patients", "The patients of the clinic need a doctor.");
        return can_go("Has no patients", "Nobody here needs a doctor now.");
    }
    if(girl.get_active_treatment() != JOB_UNSET) {
        const std::string name = job_name(girl.get_active_treatment());
        if(girl.get_treatment_progress() == 0) return can_go("Treatment not begun", name + " has not begun yet.");
        return needed("Breaks off treatment", name + " is under way. If she goes, it is interrupted.");
    }
    if(is_on(girl, JOB_GETHEALING)) {
        if(girl.health() > 70 && girl.tiredness() < 30) return can_go("Has recovered", "She does not need healing any more.");
        return needed("Still healing", "She has not recovered yet.");
    }
    return can_go("Stops her work", "She has Free Time at first in the other building. Give her a new job there.");
}

cScreenTransfer::sRow cScreenTransfer::read_girl(const sGirl& girl, int id) const
{
    sRow row;
    row.id = id;
    row.girl = girl.GetID();
    row.name = girl.FullName();
    row.letters = initials(row.name);
    row.face = int(girl.GetID() % NUM_FACES);
    row.slave = girl.is_slave();
    row.rests = girl.m_DayJob == JOB_RESTING && girl.m_NightJob == JOB_RESTING;
    row.day = girl.GetDetail("DayJob").fmt_;
    row.night = girl.GetDetail("NightJob").fmt_;
    if(girl.is_slave()) row.chips.push_back({"Slave", "slave"});
    if(girl.is_pregnant()) row.chips.push_back({"Pregnant", "info"});
    const int refuse = girl.job_refuse_chance();
    if(refuse >= REFUSES_OFTEN) row.chips.push_back({"Often refuses", "warn"});
    auto value = [](const char* label, int number, bool high_is_bad = false) {
        number = std::clamp(number, 0, 100);
        return sStat{label, number, tone(high_is_bad ? 100 - number : number)};
    };
    row.stats = {value("Health", girl.health()), value("Happiness", girl.happiness()), value("Tiredness", girl.tiredness(), true)};
    const auto note = note_of(girl);
    row.note = note.text;
    row.note_tone = note.tone;
    row.note_icon = note.icon;
    row.note_tip = note.tip;
    return row;
}

void cScreenTransfer::fill_side(int number)
{
    auto& side = m_View.sides[number];
    auto& chosen = m_Chosen[number];
    const auto* building = m_Buildings[number];
    side.rows.clear();
    side.tabs.clear();
    for(const char* name : TAB_NAMES) side.tabs.push_back({name, 0});
    side.num_chosen = 0;
    if(!building) {
        chosen.clear();
        side.name = "No other building";
        side.icon = icon_file("buildings");
        side.rooms = side.free = side.free_tone = "";
        side.used = 0;
        side.nobody = "You need a second building to move girls. You can buy one in the town.";
        return;
    }
    side.name = building->name();
    side.icon = icon_file(hud_building_icon(building->type()));
    const int used = building->girls_in_rooms();
    side.rooms = rooms_text(*building, used);
    side.free = free_text(building->free_rooms());
    side.free_tone = room_tone(building->free_rooms());
    side.used = building->num_rooms() > 0 ? std::min(100, used * 100 / building->num_rooms()) : 0;
    side.nobody = building->num_girls() == 0 ? "Nobody lives here." : "No girl fits.";

    const std::string search = lower(side.search);
    std::set<std::uint64_t> still;
    for(int i = 0; i < m_Buildings[number]->num_girls(); ++i) {
        sRow row = read_girl(*m_Buildings[number]->get_girl(i), i);
        if(!search.empty() && lower(row.name + " " + row.day + " " + row.night).find(search) == std::string::npos) continue;
        const bool fits[NUM_TABS] = {true, row.rests, !row.rests, row.slave};
        for(int tab = 0; tab < NUM_TABS; ++tab) side.tabs[tab].count += fits[tab];
        if(!fits[side.tab]) continue;
        // only who is shown is chosen, so that nobody moves unseen
        row.chosen = chosen.count(row.girl) > 0;
        if(row.chosen) still.insert(row.girl);
        side.rows.push_back(std::move(row));
    }
    chosen = std::move(still);
    side.num_chosen = int(chosen.size());

    auto sort_by = [&](auto value) {
        std::stable_sort(side.rows.begin(), side.rows.end(), [&](const sRow& a, const sRow& b) { return side.down ? value(b) < value(a) : value(a) < value(b); });
    };
    if(side.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(side.sort == "jobs") sort_by([](const sRow& row) { return row.day + row.night; });
    else if(side.sort == "note") sort_by([](const sRow& row) { return row.note_tone + row.note; });
    else for(int i = 0; i < 3; ++i) if(side.sort == "stat" + std::to_string(i)) sort_by([i](const sRow& row) { return row.stats[i].value; });
}

std::vector<sGirl*> cScreenTransfer::chosen_girls(int side) const
{
    // as they stand in the table
    std::vector<sGirl*> girls;
    for(const auto& row : m_View.sides[side].rows) if(row.chosen) girls.push_back(m_Buildings[side]->get_girl(row.id));
    return girls;
}

void cScreenTransfer::fill_outlook(int from)
{
    auto& side = m_View.sides[from];
    auto& other = m_View.sides[1 - from];
    const auto* home = m_Buildings[from];
    const auto* target = m_Buildings[1 - from];
    const auto girls = chosen_girls(from);
    const int number = int(girls.size());
    side.move = number > 1 ? "Move " + std::to_string(number) : "Move";
    side.move_to = target ? target->name() : "";
    side.move_not = "";
    // what the girls of this side change, if they are the ones that would go
    if(from == m_Side) side.after = side.after_free = other.after = other.after_free = "";
    if(!home || !target) {
        side.move_not = "You need a second building.";
        return;
    }
    if(number == 0) {
        side.move_not = "Choose girls of " + home->name() + " first.";
        return;
    }
    const int room = std::max(0, target->free_rooms());
    if(room == 0) side.move_not = target->name() + " is full.";
    if(from != m_Side || room == 0) return;

    const int moved = std::min(number, room);
    const int leave = int(std::count_if(girls.begin(), girls.begin() + moved, [](const sGirl* girl) { return has_room(*girl); }));
    const std::string after = (moved < number ? "Only " + std::to_string(moved) + " of " + std::to_string(number) + " fit: " : "After the move: ");
    side.after = after + rooms_text(*home, home->girls_in_rooms() - leave);
    side.after_free = free_text(home->free_rooms() + leave);
    side.after_tone = room_tone(home->free_rooms() + leave);
    other.after = after + rooms_text(*target, target->girls_in_rooms() + moved);
    other.after_free = free_text(target->free_rooms() - moved);
    other.after_tone = room_tone(target->free_rooms() - moved);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is chosen, and the move
// ---------------------------------------------------------------------------------------------------------------------

void cScreenTransfer::choose(int side, int id, bool add)
{
    if(!m_Buildings[side] || id < 0 || id >= m_Buildings[side]->num_girls()) return;
    const auto girl = m_Buildings[side]->get_girl(id)->GetID();
    auto& chosen = m_Chosen[side];
    if(!add) chosen = {girl};
    else if(!chosen.erase(girl)) chosen.insert(girl);
    m_Cursor[side] = id;
    use_side(side);
}

void cScreenTransfer::click_row(const cRmlPage::sAction& action)
{
    const int side = action.number(), id = action.number(1);
    const auto& rows = m_View.sides[side].rows;
    auto find = [&](int which) { return std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == which; }); };
    const auto from = find(m_Cursor[side]), to = find(id);
    if(action.shift && from != rows.end() && to != rows.end()) {
        for(auto row = std::min(from, to); row <= std::max(from, to); ++row) m_Chosen[side].insert(row->girl);
        m_Cursor[side] = id;
        use_side(side);
    } else {
        choose(side, id, action.ctrl);
    }
}

void cScreenTransfer::step(int direction)
{
    const auto& rows = m_View.sides[m_Side].rows;
    if(rows.empty()) return;
    int place = direction > 0 ? -1 : int(rows.size());
    for(int i = 0; i < int(rows.size()); ++i) if(rows[i].id == m_Cursor[m_Side]) place = i;
    const auto& row = rows[std::clamp(place + direction, 0, int(rows.size()) - 1)];
    const int id = row.id;
    if(!window_manager().IsShiftHeld()) m_Chosen[m_Side].clear();
    m_Chosen[m_Side].insert(row.girl);
    m_Cursor[m_Side] = id;
    refresh();
    page().ScrollTo("#row-" + std::to_string(m_Side) + "-" + std::to_string(id));
}

void cScreenTransfer::move_girls(int from)
{
    const int to = 1 - from;
    cBuilding* source = m_Buildings[from];
    cBuilding* target = m_Buildings[to];
    if(!source || !target || source == target) return;
    const auto girls = chosen_girls(from);
    if(girls.empty()) return;

    std::set<std::uint64_t> moved;
    for(auto* girl : girls) {
        if(target->free_rooms() <= 0) break;
        moved.insert(girl->GetID());
        target->add_girl(source->remove_girl(girl), false);
    }
    if(moved.size() < girls.size()) {
        std::string text = target->name() + " is full";
        if(!moved.empty()) text += ": " + std::to_string(moved.size()) + " of " + std::to_string(girls.size()) + " girls moved";
        push_notice(text, COLOR_WARNING);
    }
    if(!moved.empty()) {
        // they are seen and chosen where they are now
        m_View.sides[to].search.clear();
        m_View.sides[to].tab = ALL;
        m_Chosen[to] = std::move(moved);
        m_Cursor = {-1, -1};
    }
    refresh();
    if(!m_Chosen[to].empty()) page().ScrollTo("#side-" + std::to_string(to) + " .row.chosen");
}
