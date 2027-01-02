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

#include "cScreenRivalGirls.h"
#include "cScreenRivalGirls.h"
#include <algorithm>
#include <utility>
#include "Establishment.h"
#include "IGame.h"
#include "Poaching.h"
#include "RivalGirls.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cHud.h"
#include "cRival.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"
#include "interface/constants.h"

using namespace screen_parts;

namespace {
    std::string gold(int amount) { return amount > 0 ? std::to_string(amount) + " gold" : std::string("no gold"); }

    bool exists(const cBuilding* building) {
        const auto& all = g_Game->buildings().buildings();
        return std::any_of(all.begin(), all.end(), [&](const auto& one) { return one.get() == building; });
    }
}

std::string cScreenRivalGirls::s_Lot;

cScreenRivalGirls::cScreenRivalGirls() : cRmlScreen("Rival Girls", "rival_girls.rml") {}

void cScreenRivalGirls::show(const std::string& lot)
{
    s_Lot = lot;
}

cRival* cScreenRivalGirls::rival() const
{
    return g_Game ? g_Game->rivals().rival_on(s_Lot) : nullptr;
}

void cScreenRivalGirls::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    register_sheet(model);
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letter", &sRow::letter);
        row.RegisterMember("price", &sRow::price);
        row.RegisterMember("happy", &sRow::happy);
        row.RegisterMember("earns", &sRow::earns);
        row.RegisterMember("cost", &sRow::cost);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto tab = model.RegisterStruct<sTab>()) tab.RegisterMember("label", &sTab::label);
    model.RegisterArray<std::vector<sTab>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"house", &v.house}, {"about", &v.about}, {"sort", &v.sort}, {"name", &v.name}, {"title", &v.title},
                              {"target", &v.target}, {"target_icon", &v.target_icon}, {"target_free", &v.target_free}, {"target_tone", &v.target_tone},
                              {"words", &v.words}, {"sent", &v.sent}, {"buy", &v.buy}, {"buy_not", &v.buy_not}, {"buy_tip", &v.buy_tip},
                              {"court", &v.court}, {"court_not", &v.court_not}, {"court_tip", &v.court_tip}, {"gang_not", &v.gang_not},
                              {"gang_tip", &v.gang_tip}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"down", &v.down}, {"has_girl", &v.has_girl}, {"slave", &v.slave}, {"blocked", &v.blocked}, {"open", &v.open}}) {
        model.Bind(name, value);
    }
    model.Bind("page", &v.page);
    model.Bind("rows", &v.rows);
    model.Bind("pages", &v.pages);
    model.Bind("sections", &v.sections);
    model.Bind("facts", &v.facts);
    model.Bind("places", &v.places);
}

void cScreenRivalGirls::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows the best of them, or the cheapest
        m_View.down = m_View.sort == a.text() ? !m_View.down : a.text() != "name" && a.text() != "price";
        m_View.sort = a.text();
        refresh();
    });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("page", [this](action a) { show_page(a.number()); });
    page().OnAction("places", [this](action) { m_View.open = !m_View.open; page().Refresh(); });
    page().OnAction("place", [this](action a) {
        const auto& all = g_Game->buildings().buildings();
        if(a.number() < 0 || a.number() >= int(all.size())) return;
        m_Target = all[a.number()].get();
        m_View.open = false;
        refresh();
    });
    page().OnAction("buy", [this](action) { buy(); });
    page().OnAction("court", [this](action) { court(); });
    page().OnAction("gang", [this](action) { send_gang(); });

    on_key(SDLK_ESCAPE, [this]() {
        if(!m_View.open) { go_back(); return; }
        m_View.open = false;
        page().Refresh();
    });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    on_key(SDLK_S, [this]() { show_page(window_manager().IsShiftHeld() ? int(SHEET_JOBS) : m_View.page + 1); });
    on_key(SDLK_B, [this]() { buy(); });
    on_key(SDLK_C, [this]() { court(); });
    on_key(SDLK_G, [this]() { send_gang(); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenRivalGirls::init(bool back)
{
    page().Blur();
    m_View.open = false;
    // back from a question (which gang, whether he courts her), the girl he looked at stays chosen
    if(!back) {
        m_Chosen = 0;
        m_Place = 0;
    }
    // a building may have been sold since
    if(!back || (m_Target && !exists(m_Target))) m_Target = window_manager().GetActiveBuilding();
    if(m_Target && !exists(m_Target)) m_Target = nullptr;
    refresh();
}

void cScreenRivalGirls::refresh()
{
    fill_rows();
    fill_sheet();
    fill_deal();
    page().Refresh();
    if(m_Girl) {
        place_picture();
        UpdateImage(EImageBaseType::PORTRAIT);
    } else {
        HideWidget(m_MainImageId, true);
    }
}

void cScreenRivalGirls::fill_rows()
{
    auto& v = m_View;
    v.rows.clear();
    m_Girl = nullptr;
    cRival* owner = rival();
    v.house = owner ? owner->m_BrothelName : "The girls of a rival";
    v.about = owner ? owner->m_Name + " \xC2\xB7 " + establishment::class_data(owner->m_Class).Name + " \xC2\xB7 " +
                      std::to_string(owner->num_girls()) + " of " + std::to_string(owner->max_girls()) + " rooms" : "";
    for(int i = 0; owner && i < int(owner->m_Girls.num()); ++i) {
        sGirl& girl = *owner->m_Girls.get_girl(i);
        sRow row;
        row.id = i;
        row.girl = girl.GetID();
        row.name = girl.FullName();
        row.grade = rival_girls::grade(girl);
        row.letter = establishment::grade_letter(row.grade);
        row.happy = girl.happiness();
        row.earns = rival_girls::weekly_income(girl, owner->m_Class);
        // nothing if she is free, or it sells him nothing. The price also shows in the weeks in which the rival sells
        // him no girl yet, so he can plan.
        row.cost = std::max(0, poaching::asking_price(*owner, girl));
        row.price = row.cost > 0 ? gold_text(row.cost) : "-";
        if(girl.is_slave()) row.chips.push_back({"Slave", "slave", ""});
        else row.chips.push_back({"Free", "", ""});
        if(owner->m_CourtGirl == row.girl) row.chips.push_back({"Courted", "info", ""});
        if(poaching::is_pride(*owner, girl)) row.chips.push_back({"Pride", "worn", ""});
        v.rows.push_back(std::move(row));
    }
    auto sort_by = [&](auto value) {
        std::stable_sort(v.rows.begin(), v.rows.end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
    };
    if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(v.sort == "grade") sort_by([](const sRow& row) { return row.grade; });
    else if(v.sort == "happy") sort_by([](const sRow& row) { return row.happy; });
    else if(v.sort == "earns") sort_by([](const sRow& row) { return row.earns; });
    else if(v.sort == "price") {
        sort_by([](const sRow& row) { return row.cost; });
        // whoever has no price comes last
        std::stable_partition(v.rows.begin(), v.rows.end(), [](const sRow& row) { return row.cost > 0; });
    }

    if(v.rows.empty()) return;
    auto chosen = std::find_if(v.rows.begin(), v.rows.end(), [&](const sRow& row) { return row.girl == m_Chosen; });
    // she is gone: the next one
    if(chosen == v.rows.end()) chosen = v.rows.begin() + std::clamp(m_Place, 0, int(v.rows.size()) - 1);
    chosen->chosen = true;
    m_Chosen = chosen->girl;
    m_Place = int(chosen - v.rows.begin());
    m_Girl = owner->m_Girls.get_girl(chosen->id)->shared_from_this();
}

void cScreenRivalGirls::fill_sheet()
{
    auto& v = m_View;
    v.has_girl = m_Girl != nullptr;
    v.pages.clear();
    v.sections.clear();
    if(!m_Girl) return;
    v.name = m_Girl->FullName();
    const auto sheet = build_girl_sheet(*m_Girl, true);
    for(const auto& page : sheet.pages) v.pages.push_back({page.name});
    v.sections = sheet_sections(sheet.pages[v.page]);
}

std::string cScreenRivalGirls::deal_text() const
{
    cRival* owner = rival();
    if(!owner || !m_Girl) return {};
    sGirl& girl = *m_Girl;
    auto& rivals = g_Game->rivals();
    if(girl.is_slave()) {
        const std::string why = rivals.why_not_buy_girl(*owner, girl, m_Target);
        const int price = poaching::asking_price(*owner, girl);
        if(!why.empty()) {
            // in the pause between two sales he still sees what she would cost him
            if(price > 0 && poaching::weeks_to_next_sale(*owner) > 0 && why == poaching::why_not_sell(*owner, girl))
                return why + " It would ask " + gold(price) + " for her today.";
            return why;
        }
        return owner->m_Name + " asks " + gold(price) + " for her: " + poaching::price_text(*owner, girl);
    }
    // a free girl: what she asks to come, or how his courtship of her stands
    std::string text = rivals.court_text(*owner, girl);
    if(owner->m_CourtGirl == 0) {
        const std::string why = rivals.why_not_court(*owner, girl, m_Target);
        if(!why.empty()) text += " " + why;
    }
    return text;
}

void cScreenRivalGirls::fill_deal()
{
    auto& v = m_View;
    v.places.clear();
    v.target = "No building";
    v.target_icon = v.target_free = v.target_tone = "";
    for(const auto& building : g_Game->buildings().buildings()) {
        const int free = building->free_rooms();
        v.places.push_back({building->name(), icon_file(hud_building_icon(building->type())), free > 0 ? std::to_string(free) + " free" : "full",
                            room_tone(free), building.get() == m_Target, free < 1});
        if(building.get() != m_Target) continue;
        const auto& place = v.places.back();
        v.target = place.name;
        v.target_icon = place.icon;
        v.target_free = place.free;
        v.target_tone = place.tone;
    }

    v.facts.clear();
    v.words = v.sent = v.buy_not = v.court_not = v.gang_not = "";
    v.blocked = false;
    cRival* owner = rival();
    if(!owner || !m_Girl) {
        v.title = "Nobody to choose";
        return;
    }
    sGirl& girl = *m_Girl;
    auto& rivals = g_Game->rivals();
    const auto& row = v.rows[m_Place];
    const bool courted = owner->m_CourtGirl == girl.GetID();
    v.title = girl.FullName();
    v.slave = girl.is_slave();
    v.facts = {{"As a whore", "Grade " + row.letter, ""}, {"Status", v.slave ? "Slave" : "Free", ""},
               {"Happiness", std::to_string(row.happy), tone_class(row.happy < FAIR ? ESheetTone::DANGER : row.happy < GOOD ? ESheetTone::WARNING : ESheetTone::GOOD)},
               {"Earns a week", gold_text(row.earns) + " gold", ""}};
    if(poaching::is_pride(*owner, girl)) v.facts.push_back({"Pride of its house", "Yes", "brass"});
    if(row.cost > 0) v.facts.push_back({"Price", row.price + " gold", "brass"});
    v.words = deal_text();

    v.buy = "Buy";
    v.buy_tip = "You pay the price of the house and she is yours at once. A rival sells you one girl in " + std::to_string(poaching::SALE_PAUSE_WEEKS) + " weeks.";
    if(v.slave) {
        v.buy_not = rivals.why_not_buy_girl(*owner, girl, m_Target);
        if(v.buy_not.empty()) v.buy = "Buy for " + row.price;
        else v.buy_tip = v.buy_not;
    } else {
        v.court = courted ? "Give her up" : "Court her";
        v.court_tip = courted ? "Ends your courting of her. You are asked first."
                              : "Win her over with " + std::to_string(poaching::COURT_WEEKS) + " weekly gifts. If she gets less than she asks, she stays and the gifts are lost.";
        // the one he courts, he can give up
        if(!courted) v.court_not = rivals.why_not_court(*owner, girl, m_Target);
        if(!v.court_not.empty()) v.court_tip = v.court_not;
    }
    v.blocked = !v.buy_not.empty() || !v.court_not.empty();

    const auto& gangs = g_Game->gang_manager().GetPlayerGangs();
    if(cRivalManager::spared(*owner)) v.gang_not = "You gave " + owner->m_Name + " your word: your men leave it alone.";
    else if(gangs.empty()) v.gang_not = "You have no gang to send.";
    v.gang_tip = v.gang_not.empty() ? "One of your gangs breaks into the house for her. You see her guards first. The rival wants revenge." : v.gang_not;
    for(const auto& gang : gangs) {
        if(gang->m_MissionID == MISS_CAPTURE_RIVAL_GIRL && gang->m_TargetGirl == girl.GetID()) v.sent = gang->name() + " goes for her this week.";
    }
}

void cScreenRivalGirls::show_page(int number)
{
    m_View.page = number % 3;
    refresh();
    page().ScrollTo("#part-0");
}

void cScreenRivalGirls::choose(int place)
{
    const auto& rows = m_View.rows;
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const sRow& one) { return one.id == place; });
    if(row == rows.end()) return;
    m_Chosen = row->girl;
    refresh();
}

void cScreenRivalGirls::step(int direction)
{
    const auto& rows = m_View.rows;
    if(rows.empty()) return;
    const int id = rows[std::clamp(m_Place + direction, 0, int(rows.size()) - 1)].id;
    choose(id);
    page().ScrollTo("#row-" + std::to_string(id));
}

// ---------------------------------------------------------------------------------------------------------------------
//  How the player takes her
// ---------------------------------------------------------------------------------------------------------------------

void cScreenRivalGirls::buy()
{
    cRival* owner = rival();
    if(!owner || !m_Girl || !m_Girl->is_slave() || m_View.open) return;
    const std::string why = g_Game->rivals().why_not_buy_girl(*owner, *m_Girl, m_Target);
    if(!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    push_message(g_Game->rivals().buy_girl(*owner, *m_Girl, *m_Target), COLOR_POSITIVE);
    refresh();
}

void cScreenRivalGirls::court()
{
    cRival* owner = rival();
    if(!owner || !m_Girl || m_Girl->is_slave() || m_View.open) return;
    sGirl& girl = *m_Girl;
    auto& rivals = g_Game->rivals();

    if(owner->m_CourtGirl == girl.GetID()) {
        std::vector<std::string> options;
        options.push_back(owner->m_CourtPaid > 0 ? "Give her up: your gifts of " + gold(owner->m_CourtPaid) + " are lost"
                                                 : std::string("Give her up"));
        options.emplace_back("Go on courting her");
        input_choice(rivals.court_text(*owner, girl), std::move(options), [this](int choice) {
            cRival* house = rival();
            if(!house || choice != 0) return;
            push_message(g_Game->rivals().give_up_courting(*house), COLOR_WARNING);
            refresh();
        });
        return;
    }

    const std::string why = rivals.why_not_court(*owner, girl, m_Target);
    if(!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    // he sees what she asks before he begins
    const int asks = rivals.court_asks(*owner, girl);
    const std::string weeks = std::to_string(poaching::COURT_WEEKS);
    std::vector<std::string> options;
    options.push_back("Court her: " + (asks > 0 ? gold(asks) + " in " + weeks + " weekly gifts" : std::string("no gold")));
    options.emplace_back("Cancel");
    const std::string question =
            "Do you court " + girl.FullName() + "? " + rivals.court_text(*owner, girl) + " She comes after " + weeks +
            " weeks, if she has all of it by then; if not, she stays and your gifts are lost. For " +
            std::to_string(poaching::PROMISE_WEEKS) + " weeks after she came you cannot take more of her earnings "
            "than you promise her now.";
    input_choice(question, std::move(options), [this](int choice) {
        if(choice == 0) begin_courting();
    });
}

void cScreenRivalGirls::begin_courting()
{
    cRival* owner = rival();
    if(!owner || !m_Girl) return;
    const std::string why = g_Game->rivals().why_not_court(*owner, *m_Girl, m_Target);
    if(!why.empty()) {
        push_message(why, COLOR_WARNING);
        return;
    }
    push_message(g_Game->rivals().court(*owner, *m_Girl, *m_Target), COLOR_POSITIVE);
    refresh();
}

std::string cScreenRivalGirls::gang_question() const
{
    cRival* owner = rival();
    if(!owner || !m_Girl) return {};
    return "Which gang breaks into " + owner->m_BrothelName + " for " + m_Girl->FullName() + "? " +
           poaching::guards_text(*owner, *m_Girl) + " Your men must beat them all in one week; if they are beaten, "
           "they come home and the house is on its guard for " + std::to_string(poaching::ALARM_WEEKS) + " weeks. " +
           owner->m_Name + " will want revenge, and the town guard counts it as a kidnapping." +
           // it pays for a girl once
           (g_Game->rivals().bought_back(*owner, *m_Girl)
                    ? " It bought her back from you once: it will not offer gold for her again."
                    : std::string());
}

void cScreenRivalGirls::send_gang()
{
    if(!rival() || !m_Girl || m_View.open) return;
    if(!m_View.gang_not.empty()) {
        push_message(m_View.gang_not, COLOR_WARNING);
        return;
    }
    std::vector<std::string> options;
    for(auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
        options.push_back(gang->name() + " (" + std::to_string(gang->m_Num) + " men, " +
                          gang_mission_short_name(gang->m_MissionID) + ")");
    }
    options.emplace_back("Cancel");
    input_choice(gang_question(), std::move(options), [this, lot = s_Lot, id = m_Girl->GetID(), name = m_Girl->FullName()](int choice) {
        auto& list = g_Game->gang_manager().GetPlayerGangs();
        if(choice < 0 || choice >= int(list.size())) return;
        sGang& gang = *list[choice];
        g_Game->gang_manager().SendForGirl(gang, lot, id, name);
        push_message(gang.name() + " goes for " + name + " this week.", COLOR_POSITIVE);
        refresh();
    });
}
