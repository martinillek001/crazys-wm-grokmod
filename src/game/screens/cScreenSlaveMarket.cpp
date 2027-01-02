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

#include "cScreenSlaveMarket.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "IGame.h"
#include "SlaveMarketPurchase.h"
#include "cGirlSheet.h"
#include "cGirls.h"
#include "cGold.h"
#include "cHud.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"

using namespace screen_parts;

namespace {
    enum ETab { ALL, AFFORDABLE };
    constexpr const char* MINUS = "\xE2\x88\x92";

    /// "1 250": easier to read than without the gap.
    std::string gold_text(int gold) {
        std::string text = std::to_string(std::abs(gold));
        for(int i = int(text.size()) - 3; i > 0; i -= 3) text.insert(i, " ");
        return (gold < 0 ? MINUS : "") + text;
    }

    const char* kind_name(sSheetRow::EKind kind) {
        switch(kind) {
            case sSheetRow::BAR:   return "bar";
            case sSheetRow::GRADE: return "grade";
            case sSheetRow::TEXT:  return "text";
            case sSheetRow::FACT:  break;
        }
        return "fact";
    }

    bool exists(const cBuilding* building) {
        const auto& all = g_Game->buildings().buildings();
        return std::any_of(all.begin(), all.end(), [&](const auto& one) { return one.get() == building; });
    }

    const char* room_tone(int free) { return free <= 0 ? "text-bad" : free <= 2 ? "text-warn" : "text-good"; }

    /// What happens to them where they go.
    std::string arrival_text(const cBuilding* target, bool one) {
        if(!target) return one ? "She arrives as a prisoner. You can release her to a building later." : "They arrive as prisoners. You can release them to a building later.";
        switch(target->type()) {
            case BuildingType::CLINIC: return one ? "She gets a full checkup first. Then give her a job there." : "They get a full checkup first. Then give them jobs there.";
            case BuildingType::HOUSE:  return one ? "If she is new to the trade, she starts with the onboarding." : "Who is new to the trade starts with the onboarding.";
            default:                   return one ? "She has Free Time at first. Give her a job there." : "They have Free Time at first. Give them jobs there.";
        }
    }
}

cScreenSlaveMarket::cScreenSlaveMarket() : cRmlScreen("Slave Market", "market.rml"), m_Purchase(std::make_unique<slave_market::cPurchase>()) {}
cScreenSlaveMarket::~cScreenSlaveMarket() = default;

void cScreenSlaveMarket::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("about", &sRow::about);
        row.RegisterMember("price", &sRow::price);
        row.RegisterMember("job", &sRow::job);
        row.RegisterMember("letter", &sRow::letter);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("dear", &sRow::dear);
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
        place.RegisterMember("free", &sPlace::free);
        place.RegisterMember("tone", &sPlace::tone);
        place.RegisterMember("on", &sPlace::on);
        place.RegisterMember("full", &sPlace::full);
    }
    model.RegisterArray<std::vector<sPlace>>();
    if(auto entry = model.RegisterStruct<sEntry>()) {
        entry.RegisterMember("kind", &sEntry::kind);
        entry.RegisterMember("label", &sEntry::label);
        entry.RegisterMember("value", &sEntry::value);
        entry.RegisterMember("grade", &sEntry::grade);
        entry.RegisterMember("tone", &sEntry::tone);
        entry.RegisterMember("tip", &sEntry::tip);
        entry.RegisterMember("percent", &sEntry::percent);
        entry.RegisterMember("cap", &sEntry::cap);
    }
    model.RegisterArray<std::vector<sEntry>>();
    if(auto section = model.RegisterStruct<sSection>()) {
        section.RegisterMember("title", &sSection::title);
        section.RegisterMember("text", &sSection::text);
        section.RegisterMember("note", &sSection::note);
        section.RegisterMember("columns", &sSection::columns);
        section.RegisterMember("chips", &sSection::chips);
        section.RegisterMember("entries", &sSection::entries);
    }
    model.RegisterArray<std::vector<sSection>>();
    if(auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tone", &sFact::tone);
    }
    model.RegisterArray<std::vector<sFact>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"about", &v.about}, {"sort", &v.sort}, {"nobody", &v.nobody}, {"name", &v.name}, {"story", &v.story},
                              {"title", &v.title}, {"target", &v.target}, {"target_icon", &v.target_icon}, {"target_free", &v.target_free},
                              {"target_tone", &v.target_tone}, {"arrives", &v.arrives}, {"buy", &v.buy}, {"buy_not", &v.buy_not}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"tab", &v.tab}, {"page", &v.page}, {"num_chosen", &v.num_chosen}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"down", &v.down}, {"has_girl", &v.has_girl}, {"open", &v.open}}) model.Bind(name, value);
    model.Bind("tabs", &v.tabs);
    model.Bind("rows", &v.rows);
    model.Bind("pages", &v.pages);
    model.Bind("sections", &v.sections);
    model.Bind("facts", &v.facts);
    model.Bind("places", &v.places);
}

void cScreenSlaveMarket::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); refresh(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows the cheapest, or the best at work
        m_View.down = m_View.sort == a.text() ? !m_View.down : a.text() == "job";
        m_View.sort = a.text();
        refresh();
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), true); });
    page().OnAction("page", [this](action a) { show_page(a.number()); });
    page().OnAction("places", [this](action) { m_View.open = !m_View.open; page().Refresh(); });
    page().OnAction("place", [this](action a) {
        // the dungeon is the last one
        const auto& all = g_Game->buildings().buildings();
        if(a.number() < 0 || a.number() > int(all.size())) return;
        m_Target = a.number() < int(all.size()) ? all[a.number()].get() : nullptr;
        m_View.open = false;
        refresh();
    });
    page().OnAction("buy", [this](action) { buy(); });

    on_key(SDLK_ESCAPE, [this]() {
        if(!m_View.open) { go_back(); return; }
        m_View.open = false;
        page().Refresh();
    });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    for(auto key : {SDLK_SPACE, SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { if(!m_View.open) buy(); });
    on_key(SDLK_S, [this]() { show_page(window_manager().IsShiftHeld() ? int(SHEET_JOBS) : m_View.page + 1); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenSlaveMarket::init(bool back)
{
    page().Blur();
    m_View.open = false;
    if(!back) {
        m_View.tab = ALL;
        m_Chosen.clear();
        m_Cursor = 0;
        m_Place = 0;
    }
    // a building may have been sold since
    if(!back || (m_Target && !exists(m_Target))) m_Target = window_manager().GetActiveBuilding();
    if(m_Target && !exists(m_Target)) m_Target = nullptr;
    refresh();
}

void cScreenSlaveMarket::refresh()
{
    fill_rows();
    fill_sheet();
    fill_purchase();
    page().Refresh();
    if(m_Girl) {
        place_picture();
        UpdateImage(EImageBaseType::PRESENTED);
    } else {
        HideWidget(m_MainImageId, true);
    }
}

void cScreenSlaveMarket::fill_rows()
{
    auto& v = m_View;
    auto& market = g_Game->GetSlaveMarket();
    m_Rows.clear();
    int affordable = 0;
    for(int i = 0; i < int(market.num()); ++i) {
        sGirl& girl = *market.get_girl(i);
        sRow row;
        row.id = i;
        row.girl = girl.GetID();
        row.name = girl.FullName();
        row.letters = initials(row.name);
        row.face = int(row.girl % NUM_FACES);
        row.age = girl.age();
        row.about = (row.age == 100 ? "Age unknown" : "Age " + std::to_string(row.age)) + ", level " + std::to_string(girl.level());
        row.cost = g_Game->tariff().slave_buy_price(girl);
        row.price = gold_text(row.cost);
        row.dear = !g_Game->gold().afford(row.cost);
        affordable += !row.dear;
        if(girl.IsUnique()) row.chips.push_back({"Unique", "worn", ""});
        if(girl.is_pregnant()) row.chips.push_back({"Pregnant", "info", ""});
        // what she would do best in your buildings
        for(const auto& building : cGirls::GetJobRatings(girl)) {
            for(const auto& group : building.groups) {
                for(const auto& rating : group) {
                    if(rating.mark == '?' || rating.mark == '!' || (!row.job.empty() && rating.value <= row.value)) continue;
                    row.value = rating.value;
                    row.job = g_Game->job_manager().get_job_name(rating.job);
                    row.letter = cGirls::JobRatingGrade(rating.value);
                }
            }
        }
        m_Rows.push_back(std::move(row));
    }

    v.about = m_Rows.empty() ? "Nobody is for sale" : count(int(m_Rows.size()), "girl", "girls") + " for sale this week";
    v.tabs = {{"All", int(m_Rows.size())}, {"You can afford", affordable}};
    v.nobody = m_Rows.empty() ? "Nobody is for sale. New girls come next week." : "You cannot pay for any of them now.";
    v.rows.clear();
    for(const auto& row : m_Rows) if(v.tab == ALL || !row.dear) v.rows.push_back(row);
    auto sort_by = [&](auto value) {
        std::stable_sort(v.rows.begin(), v.rows.end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
    };
    if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(v.sort == "job") sort_by([](const sRow& row) { return row.value; });
    else if(v.sort == "price") sort_by([](const sRow& row) { return row.cost; });

    // only who is shown is chosen; if all of them are gone, the next one is
    std::set<std::uint64_t> still;
    for(const auto& row : v.rows) if(m_Chosen.count(row.girl)) still.insert(row.girl);
    const bool lost = !m_Chosen.empty() || m_Cursor == 0;
    m_Chosen = std::move(still);
    if(v.rows.empty()) m_Cursor = 0;
    else if(m_Chosen.empty() && lost) {
        m_Cursor = v.rows[std::clamp(m_Place, 0, int(v.rows.size()) - 1)].girl;
        m_Chosen = {m_Cursor};
    }
    for(int i = 0; i < int(v.rows.size()); ++i) {
        v.rows[i].chosen = m_Chosen.count(v.rows[i].girl) > 0;
        if(v.rows[i].girl == m_Cursor) m_Place = i;
    }
    v.num_chosen = int(m_Chosen.size());
}

std::vector<sGirl*> cScreenSlaveMarket::chosen_girls() const
{
    std::vector<sGirl*> girls;
    for(const auto& row : m_View.rows) if(row.chosen) girls.push_back(g_Game->GetSlaveMarket().get_girl(row.id));
    return girls;
}

void cScreenSlaveMarket::fill_sheet()
{
    auto& v = m_View;
    const auto girls = chosen_girls();
    sGirl* shown = girls.empty() ? nullptr : girls.front();
    for(auto* girl : girls) if(girl->GetID() == m_Cursor) shown = girl;
    m_Girl = shown ? shown->shared_from_this() : nullptr;
    v.has_girl = shown != nullptr;
    v.pages.clear();
    v.sections.clear();
    if(!shown) return;

    v.name = shown->FullName();
    v.story = shown->m_Desc;
    const auto sheet = build_girl_sheet(*shown, true);
    for(const auto& page : sheet.pages) v.pages.push_back({page.name, 0});
    for(const auto& part : sheet.pages[v.page].sections) {
        sSection section{part.title, part.text, part.note, part.columns};
        for(const auto& chip : part.chips) section.chips.push_back({chip.label, chip_class(chip.tone), chip.tooltip});
        for(const auto& row : part.rows) {
            sEntry entry{kind_name(row.kind), row.label, row.value, row.grade, tone_class(row.tone), row.tooltip};
            entry.percent = int(std::lround(100 * std::clamp(row.fraction, 0.f, 1.f)));
            if(row.cap >= 0 && row.cap < 1) entry.cap = int(std::lround(100 * row.cap));
            section.entries.push_back(std::move(entry));
        }
        v.sections.push_back(std::move(section));
    }
}

void cScreenSlaveMarket::fill_purchase()
{
    auto& v = m_View;
    const auto girls = chosen_girls();
    const int number = int(girls.size());
    const int price = slave_market::total_price(girls);
    const int gold = g_Game->gold().ival();
    v.title = number == 0 ? "Buy" : number == 1 ? "Buy " + girls.front()->FullName() : "Buy " + std::to_string(number) + " girls";
    v.facts = {{number > 1 ? "Price together" : "Price", gold_text(price) + " gold", "brass"}, {"Your gold", gold_text(gold) + " gold", ""},
               {"After buying", gold_text(gold - price) + " gold", gold < price ? "text-bad" : ""}};

    v.places.clear();
    for(const auto& building : g_Game->buildings().buildings()) {
        const int free = building->free_rooms();
        v.places.push_back({building->name(), icon_file(hud_building_icon(building->type())), free > 0 ? std::to_string(free) + " free" : "full",
                            room_tone(free), building.get() == m_Target, free < std::max(1, number)});
    }
    v.places.push_back({"Dungeon", icon_file("dungeon"), "no limit", "muted", m_Target == nullptr, false});
    for(const auto& place : v.places) {
        if(!place.on) continue;
        v.target = place.name;
        v.target_icon = place.icon;
        v.target_free = place.free;
        v.target_tone = place.tone;
    }
    v.arrives = number == 0 ? "" : arrival_text(m_Target, number == 1);

    v.buy = number == 0 ? "Buy" : "Buy for " + gold_text(price);
    v.buy_not = "";
    const int free = m_Target ? m_Target->free_rooms() : number;
    if(number == 0) v.buy_not = v.rows.empty() ? v.nobody : "Choose a girl first.";
    else if(free <= 0) v.buy_not = m_Target->name() + " is full. Send " + (number == 1 ? "her" : "them") + " to another place.";
    else if(free < number) v.buy_not = m_Target->name() + " has only " + count(free, "free room", "free rooms") + ".";
    else if(!g_Game->gold().afford(price)) v.buy_not = "You need " + gold_text(price - gold) + " more gold.";
}

void cScreenSlaveMarket::show_page(int number)
{
    m_View.page = number % 3;
    refresh();
    page().ScrollTo("#part-0");
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is chosen, and the purchase
// ---------------------------------------------------------------------------------------------------------------------

void cScreenSlaveMarket::choose(int id, bool add)
{
    if(id < 0 || id >= int(m_Rows.size())) return;
    const auto girl = m_Rows[id].girl;
    if(!add) m_Chosen = {girl};
    else if(!m_Chosen.erase(girl)) m_Chosen.insert(girl);
    m_Cursor = girl;
    refresh();
}

void cScreenSlaveMarket::click_row(const cRmlPage::sAction& action)
{
    const auto& rows = m_View.rows;
    const auto to = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == action.number(); });
    const auto from = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.girl == m_Cursor; });
    if(action.shift && from != rows.end() && to != rows.end()) {
        for(auto row = std::min(from, to); row <= std::max(from, to); ++row) m_Chosen.insert(row->girl);
        m_Cursor = to->girl;
        refresh();
    } else {
        choose(action.number(), action.ctrl);
    }
}

void cScreenSlaveMarket::step(int direction)
{
    const auto& rows = m_View.rows;
    if(rows.empty()) return;
    const auto& row = rows[std::clamp(m_Place + direction, 0, int(rows.size()) - 1)];
    const int id = row.id;
    m_Cursor = row.girl;
    if(!window_manager().IsShiftHeld()) m_Chosen.clear();
    m_Chosen.insert(m_Cursor);
    refresh();
    page().ScrollTo("#row-" + std::to_string(id));
}

bool cScreenSlaveMarket::buy()
{
    if(!m_View.buy_not.empty()) return false;
    // checks the rooms and the gold, pays, moves them, tells it and runs their scripts
    const bool bought = m_Purchase->buy(chosen_girls(), m_Target).success();
    refresh();
    return bought;
}
