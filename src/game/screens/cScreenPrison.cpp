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

#include "cScreenPrison.h"
#include <algorithm>
#include <utility>
#include "Factions.h"
#include "IGame.h"
#include "Prison.h"
#include "cGangs.h"
#include "cGold.h"
#include "cHud.h"
#include "cRival.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

namespace {
    enum ETab { ALL, YOURS, OTHERS };
    constexpr int MEN = 1000;       // the rows from here on are men

    std::string gold(int amount) { return gold_text(amount) + " gold"; }
    std::string percent(int value) { return std::to_string(value) + "%"; }

    /// What a rigged trial costs and does, for the tooltip and the question.
    std::string rig_text(sGirl& girl)
    {
        const cRival* rival = prison::rival_of(girl);
        const int chance = prison::rig_chance();
        return "A bribe of " + gold(prison::rig_bribe(girl)) + " and a " + std::to_string(chance) +
               "% chance, by your standing with the city hall. If it works, you pay " + gold(prison::rig_price(girl)) +
               " more and she is your slave, with papers. If not, she goes free, your suspicion rises by " +
               std::to_string(prison::RIG_SUSPICION) + " and the city hall's standing falls by " +
               std::to_string(-prison::RIG_CITY_HALL) + ". Either way the church's falls by " +
               std::to_string(-prison::rig_church()) + " and you grow more evil." +
               (rival ? " " + rival->m_Name + " takes it as an attack." : "");
    }

    /// The same for a break-out.
    std::string break_out_text()
    {
        const sGang* gang = prison::break_out_gang();
        if (!gang) return "";
        return gang->name() + " would go, with a chance of " + std::to_string(prison::break_out_chance()) +
               "%, by its skills, its men and how busy the guard is. If it fails, half the gang is locked up, the guard's "
               "standing falls by " + std::to_string(-prison::BREAK_GUARD) + ", your suspicion rises by " +
               std::to_string(prison::BREAK_SUSPICION_FAILED) + " and the time to sit grows by " +
               std::to_string(prison::BREAK_WEEKS) + " weeks. If it works, your suspicion rises by " +
               std::to_string(prison::BREAK_SUSPICION) + ". Then the guard keeps a double watch for " +
               std::to_string(prison::ALERT_WEEKS) + " weeks.";
    }

    std::string auction_text()
    {
        const auto& auction = g_Game->prison().auction();
        std::string text = auction.Leader.empty() ? "Nobody has bid yet." : auction.Leader + " has bid " + gold(auction.Bid) + ".";
        std::string names;
        for(const auto& bidder : auction.Bidders) names += (names.empty() ? "" : ", ") + bidder.Rival;
        text += names.empty() ? " No rival has come." : " In the hall: " + names + ".";
        return text + " She is yours if nobody answers your bid. Without you the rivals settle it at the end of the week.";
    }
}

cScreenPrison::cScreenPrison() : cRmlScreen("Prison", "prison.rml") {}

void cScreenPrison::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    register_sheet(model);
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("offence", &sRow::offence);
        row.RegisterMember("weeks", &sRow::weeks);
        row.RegisterMember("price", &sRow::price);
        row.RegisterMember("chance", &sRow::chance);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("men", &sRow::men);
        row.RegisterMember("possible", &sRow::possible);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("label", &sTab::label);
        tab.RegisterMember("count", &sTab::count);
    }
    model.RegisterArray<std::vector<sTab>>();
    if(auto deed = model.RegisterStruct<sDeed>()) {
        deed.RegisterMember("kind", &sDeed::kind);
        deed.RegisterMember("label", &sDeed::label);
        deed.RegisterMember("price", &sDeed::price);
        deed.RegisterMember("icon", &sDeed::icon);
        deed.RegisterMember("style", &sDeed::style);
        deed.RegisterMember("text", &sDeed::text);
        deed.RegisterMember("tip", &sDeed::tip);
        deed.RegisterMember("why", &sDeed::why);
    }
    model.RegisterArray<std::vector<sDeed>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"about", &v.about}, {"sort", &v.sort}, {"nobody", &v.nobody}, {"name", &v.name}, {"story", &v.story},
                              {"men_text", &v.men_text}, {"nothing", &v.nothing}, {"target", &v.target}, {"target_icon", &v.target_icon},
                              {"target_free", &v.target_free}, {"target_tone", &v.target_tone}, {"arrives", &v.arrives}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"tab", &v.tab}, {"page", &v.page}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"down", &v.down}, {"has_girl", &v.has_girl}, {"has_men", &v.has_men}, {"moves", &v.moves}, {"open", &v.open}}) {
        model.Bind(name, value);
    }
    model.Bind("tabs", &v.tabs);
    model.Bind("rows", &v.rows);
    model.Bind("pages", &v.pages);
    model.Bind("sections", &v.sections);
    model.Bind("facts", &v.facts);
    model.Bind("deeds", &v.deeds);
    model.Bind("places", &v.places);
}

void cScreenPrison::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); refresh(); });
    page().OnAction("sort_by", [this](action a) {
        m_View.down = m_View.sort == a.text() && !m_View.down;
        m_View.sort = a.text();
        refresh();
    });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("page", [this](action a) { show_page(a.number()); });
    page().OnAction("places", [this](action) { m_View.open = !m_View.open; page().Refresh(); });
    page().OnAction("place", [this](action a) {
        // the dungeon is the last one
        const auto& all = g_Game->buildings().buildings();
        if(a.number() < 0 || a.number() > int(all.size())) return;
        m_Target = a.number() < int(all.size()) ? all[a.number()].get() : nullptr;
        m_Picked = true;
        m_View.open = false;
        refresh();
    });
    page().OnAction("act", [this](action a) { act(a.text()); });

    on_key(SDLK_ESCAPE, [this]() {
        if(!m_View.open) { go_back(); return; }
        m_View.open = false;
        page().Refresh();
    });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    on_key(SDLK_S, [this]() { show_page(window_manager().IsShiftHeld() ? int(SHEET_JOBS) : m_View.page + 1); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenPrison::init(bool back)
{
    page().Blur();
    m_View.open = false;
    if(!back) {
        m_View.tab = ALL;
        m_Chosen = 0;
        m_Men = -1;
        m_Place = 0;
        m_Picked = false;
    }
    refresh();
}

void cScreenPrison::refresh()
{
    find_target();
    fill_rows();
    fill_sheet();
    fill_deeds();
    fill_places();
    page().Refresh();
    if(m_Girl) {
        place_picture();
        UpdateImage(EImageBaseType::PROFILE);
    } else {
        HideWidget(m_MainImageId, true);
    }
}

void cScreenPrison::find_target()
{
    const auto& all = g_Game->buildings().buildings();
    const auto usable = [&](const cBuilding* building) {
        return std::any_of(all.begin(), all.end(), [&](const auto& one) { return one.get() == building && one->free_rooms() > 0; });
    };
    if(m_Picked && (!m_Target || usable(m_Target))) return;
    m_Picked = false;
    m_Target = window_manager().GetActiveBuilding();
    if(usable(m_Target)) return;
    m_Target = nullptr;
    for(const auto& building : all) {
        if(building->free_rooms() > (m_Target ? m_Target->free_rooms() : 0)) m_Target = building.get();
    }
}

void cScreenPrison::fill_rows()
{
    auto& v = m_View;
    auto& girls = g_Game->GetPrison();
    m_Rows.clear();
    for(int i = 0; i < int(girls.num()); ++i) {
        sGirl& girl = *girls.get_girl(i);
        const prison::sRecord& record = g_Game->prison().record(girl);
        sRow row;
        row.id = i;
        row.name = girl.FullName();
        row.letters = initials(row.name);
        row.face = int(girl.GetID() % NUM_FACES);
        row.offence = prison::data(record.Offence).Name;
        row.weeks_left = record.WeeksLeft;
        row.yours = record.players();
        if(row.yours) {
            row.chips.push_back({"Yours", "worn", ""});
            row.cost = prison::release_cost(girl);
            row.possible = g_Game->gold().afford(row.cost);
        } else if(prison::can_be_offered(girl)) {
            row.cost = prison::fine(girl);
            row.chance = percent(prison::offer_chance(girl).Percent);
            row.possible = prison::why_not_offer(girl, m_Target).empty();
        } else if(prison::on_auction(girl)) {
            row.chips.push_back({"Auction", "warn", ""});
            row.cost = g_Game->prison().auction().next();
            row.possible = prison::why_not_bid(girl).empty();
        } else if(prison::for_sale(girl)) {
            row.cost = prison::price(girl);
            row.possible = prison::why_not_buy(girl).empty();
        }
        row.chips.push_back(girl.is_slave() ? sChip{"Slave", "slave", ""} : sChip{"Free", "", ""});
        if(record.rivals()) row.chips.push_back({"Rival", "bad", "She belongs to " + record.Owner + "."});
        if(prison::is_hired(girl)) row.chips.push_back({"At work", "info", "She works for you."});
        m_Rows.push_back(std::move(row));
    }
    const auto& gangs = g_Game->prison().gang_men();
    for(int i = 0; i < int(gangs.size()); ++i) {
        const auto& gang = gangs[i];
        sRow row;
        row.id = MEN + i;
        row.men = true;
        row.name = gang.Gang;
        row.offence = count(gang.Men, "man, ", "men, ") + (gang.players() ? "caught in a raid" : "fighting in town");
        row.weeks_left = gang.WeeksLeft;
        row.yours = gang.players();
        if(row.yours) row.chips.push_back({"Yours", "worn", ""});
        if(!gang.Rival.empty()) row.chips.push_back({"Rival", "bad", "They belong to " + gang.Rival + "."});
        else row.cost = gang.Town ? prison::recruit_cost(gang) : prison::bail(gang);
        row.possible = (gang.Town ? prison::why_not_recruit(gang) : prison::why_not_bail(gang)).empty();
        m_Rows.push_back(std::move(row));
    }
    const int yours = int(std::count_if(m_Rows.begin(), m_Rows.end(), [](const sRow& row) { return row.yours; }));
    for(auto& row : m_Rows) {
        row.weeks = std::to_string(row.weeks_left);
        row.price = row.cost > 0 ? gold_text(row.cost) : "\xE2\x80\x93";
    }

    v.about = m_Rows.empty() ? "The cells are empty" : girls.num() == 0 ? "No girls sit here" : count(int(girls.num()), "girl sits here", "girls sit here");
    v.tabs = {{"All", int(m_Rows.size())}, {"Yours", yours}, {"Others", int(m_Rows.size()) - yours}};
    v.nobody = m_Rows.empty() ? "Nobody is in prison now." : v.tab == YOURS ? "None of your people is in prison." : "All who sit here are yours.";
    v.rows.clear();
    for(const auto& row : m_Rows) if(v.tab == ALL || row.yours == (v.tab == YOURS)) v.rows.push_back(row);
    auto sort_by = [&](auto value) {
        std::stable_sort(v.rows.begin(), v.rows.end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
    };
    if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(v.sort == "weeks") sort_by([](const sRow& row) { return row.weeks_left; });
    else if(v.sort == "price") sort_by([](const sRow& row) { return row.cost; });

    // if the chosen one is not there any more, the next one is chosen
    const auto is_chosen = [this](const sRow& row) {
        return row.men ? row.id - MEN == m_Men : m_Chosen != 0 && g_Game->GetPrison().get_girl(row.id)->GetID() == m_Chosen;
    };
    auto found = std::find_if(v.rows.begin(), v.rows.end(), is_chosen);
    if(found == v.rows.end() && !v.rows.empty()) found = v.rows.begin() + std::clamp(m_Place, 0, int(v.rows.size()) - 1);
    m_Chosen = 0;
    m_Men = -1;
    if(found == v.rows.end()) return;
    found->chosen = true;
    m_Place = int(found - v.rows.begin());
    if(found->men) m_Men = found->id - MEN;
    else m_Chosen = girls.get_girl(found->id)->GetID();
}

const prison::sGangMen* cScreenPrison::men() const
{
    const auto& all = g_Game->prison().gang_men();
    return m_Men < 0 || m_Men >= int(all.size()) ? nullptr : &all[m_Men];
}

void cScreenPrison::fill_sheet()
{
    auto& v = m_View;
    sGirl* girl = m_Chosen ? g_Game->GetPrison().find_by_id(m_Chosen) : nullptr;
    m_Girl = girl ? girl->shared_from_this() : nullptr;
    v.has_girl = girl != nullptr;
    v.has_men = men() != nullptr;
    v.name = v.story = v.men_text = "";
    v.pages.clear();
    v.sections.clear();
    if(const auto* gang = men()) {
        v.name = gang->Gang;
        v.men_text = gang->Town ? "Brawlers of the town. Nobody waits for them." : gang->players() ? "Men of your gang." : "A gang of " + gang->Rival + ".";
    }
    if(!girl) return;

    v.name = girl->FullName();
    v.story = girl->m_Desc;
    const auto sheet = build_girl_sheet(*girl, true);
    for(const auto& page : sheet.pages) v.pages.push_back({page.name, 0});
    v.sections = sheet_sections(sheet.pages[v.page]);
}

void cScreenPrison::fill_deeds()
{
    auto& v = m_View;
    v.facts.clear();
    v.deeds.clear();
    v.nothing = "";
    v.moves = false;
    const auto weeks = [](int number) { return count(number, "week", "weeks"); };
    if(m_Girl) {
        const auto& record = g_Game->prison().record(*m_Girl);
        v.facts = {{"Sits for", prison::data(record.Offence).Name, ""}, {"Time left", weeks(record.WeeksLeft), ""}};
        v.facts.push_back({"Belongs to", record.players() ? "you" : !record.Owner.empty() ? record.Owner : m_Girl->is_slave() ? "nobody" : "herself",
                           record.players() ? "brass" : ""});
        girl_deeds(*m_Girl);
    } else if(const auto* gang = men()) {
        v.facts = {{"Men", std::to_string(gang->Men), ""}, {"Time left", weeks(gang->WeeksLeft), ""},
                   {"Belong to", gang->players() ? "you" : gang->Town ? "nobody" : gang->Rival, gang->players() ? "brass" : ""}};
        men_deeds(*gang);
    }
    // in one attribute with the style: a class of its own would be lost when the style changes
    for(auto& deed : v.deeds) if(!deed.why.empty()) deed.style += " disabled";
    v.facts.push_back({"Your gold", gold_text(g_Game->gold().ival()), ""});
}

void cScreenPrison::men_deeds(const prison::sGangMen& men)
{
    auto& deeds = m_View.deeds;
    if(men.Town) {
        const int room = prison::recruits(men);
        deeds.push_back({"recruit", "Recruit " + count(room > 0 ? room : men.Men, "man", "men"), gold(prison::recruit_cost(men)), "gangs", "primary",
                         "They join your gang with the fewest men.", "", prison::why_not_recruit(men)});
    } else if(men.players()) {
        deeds.push_back({"bail", "Pay their bail", gold(prison::bail(men)), "unlock", "primary", "They go back to their gang at once.", "",
                         prison::why_not_bail(men)});
        deeds.push_back({"break_out", "Break them out", prison::break_out_gang() ? percent(prison::break_out_chance()) : "", "gangs", "danger",
                         "Your best gang tries it at night.", break_out_text(), prison::why_not_break_out(men)});
    } else {
        m_View.nothing = prison::why_not_bail(men);
    }
}

void cScreenPrison::girl_deeds(sGirl& girl)
{
    auto& v = m_View;
    auto& deeds = v.deeds;
    const auto& record = g_Game->prison().record(girl);
    const cRival* rival = prison::rival_of(girl);
    if(record.players()) {
        const int cost = prison::release_cost(girl);
        v.moves = true;
        deeds.push_back({"release", "Pay her release", gold(cost), "unlock", "primary", "Otherwise she comes back when her time is over.", "",
                         g_Game->gold().afford(cost) ? "" : "You cannot pay " + gold(cost) + "."});
        deeds.push_back({"break_out", "Break her out", prison::break_out_gang() ? percent(prison::break_out_chance()) : "", "gangs", "danger",
                         "Your best gang tries it at night. She goes home then.", break_out_text(), prison::why_not_break_out(girl)});
        return;
    }
    if(prison::can_be_offered(girl)) {
        const auto chance = prison::offer_chance(girl);
        const int fine = prison::fine(girl);
        v.moves = true;
        v.facts.push_back({"She would agree", percent(chance.Percent), chance.Percent >= 50 ? "text-good" : chance.Percent >= 25 ? "text-warn" : "text-bad"});
        deeds.push_back({"offer", "Make an offer", gold(fine), "talk", "primary",
                         "You pay her fine and she works off " + gold((fine * prison::WORK_OFF_PERCENT + 50) / 100) +
                         " for you. If she refuses, you pay nothing." + (rival ? " If she agrees, " + rival->m_Name + " will want revenge." : ""),
                         chance.text(), prison::why_not_offer(girl, m_Target)});
    } else if(prison::on_auction(girl)) {
        v.moves = true;
        deeds.push_back({"bid", "Bid", gold(g_Game->prison().auction().next()), "buy", "primary", auction_text(), "", prison::why_not_bid(girl)});
    } else if(prison::for_sale(girl)) {
        v.moves = true;
        deeds.push_back({"buy", "Buy her", gold(prison::price(girl)), "buy", "primary",
                         "She has papers, but a slave from the prison sells for three quarters of her price.", "", prison::why_not_buy(girl)});
    } else if(!rival) {
        v.nothing = prison::why_not_buy(girl);
    }

    if(rival) {
        deeds.push_back({"send_back", "Send her back", gold(prison::send_back_cost()), "transfer", girl.is_slave() ? "primary" : "secondary",
                         "You pay the guard, and " + rival->m_Name + " thinks better of you.",
                         "Its attitude to you rises by " + std::to_string(prison::SEND_BACK_THANKS) + ".", prison::why_not_send_back(girl)});
    }
    if(prison::knows_something(girl)) {
        deeds.push_back({"ask", "Ask what she knows", gold(prison::ASK_COST), "info", "secondary",
                         rival ? "She tells you how her house stands: its gold, its earnings and its gangs."
                               : "Your men need a week less to scout the target of the heist.", "", prison::why_not_ask(girl)});
    }
    if(prison::is_hired(girl)) {
        const cBuilding* place = g_Game->buildings().building_on(record.WorksAt);
        deeds.push_back({"end_hire", "Back to her cell", "", "lock", "secondary",
                         "She works in " + (place ? place->name() : std::string("a building you lost")) + " for " + gold(prison::HIRE_COST) + " a week.", "", ""});
    } else if(record.Owner.empty() && !prison::on_auction(girl)) {
        sDeed hire{"hire", "Hire her", gold(prison::HIRE_COST) + " a week", "b-farm", "secondary", "She works for you while she sits.", "", prison::why_not_hire(girl)};
        if(const cBuilding* place = prison::workplace(m_Target); place && hire.why.empty()) {
            hire.text = "She works in " + place->name() + " while she sits, and makes goods worth about " + gold(prison::work_worth(girl, *place)) + " a week.";
            hire.tip = "Each week she gets away with a chance of " + percent(prison::escape_chance(girl)) + ": then you pay " + gold(prison::ESCAPE_FINE) +
                       " and the guard's standing falls by " + std::to_string(-prison::ESCAPE_GUARD) + ".";
        }
        deeds.push_back(std::move(hire));
    }
    if(prison::can_be_offered(girl)) {
        if(!rival) {
            deeds.push_back({"church", "Church shelter", gold(prison::fine(girl)), "b-temple", "secondary",
                             "You pay her fine and the church takes her in. You do not get her, but people think better of you.",
                             "The church's standing rises by " + std::to_string(prison::SHELTER_CHURCH) + ".", prison::why_not_church(girl)});
        }
        deeds.push_back({"rig", "Rig her trial", percent(prison::rig_chance()), "chain", "danger",
                         "A bribed judge makes her your slave, for " + gold(prison::rig_bribe(girl) + prison::rig_price(girl)) + " in all.",
                         rig_text(girl), prison::why_not_rig(girl)});
    }
}

void cScreenPrison::fill_places()
{
    auto& v = m_View;
    // a free woman agrees to a building only
    const bool offer = m_Girl && prison::can_be_offered(*m_Girl);
    v.places.clear();
    for(const auto& building : g_Game->buildings().buildings()) {
        const int free = building->free_rooms();
        v.places.push_back({building->name(), icon_file(hud_building_icon(building->type())), free > 0 ? std::to_string(free) + " free" : "full",
                            room_tone(free), building.get() == m_Target, free <= 0});
    }
    v.places.push_back({"Dungeon", icon_file("dungeon"), offer ? "she refuses" : "no limit", "muted", m_Target == nullptr, offer});
    for(const auto& place : v.places) {
        if(!place.on) continue;
        v.target = place.name;
        v.target_icon = place.icon;
        v.target_free = place.free;
        v.target_tone = place.tone;
    }
    v.arrives = !m_Target && !offer ? "She arrives as a prisoner. You can release her to a building later." : "";
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is chosen, and what you do
// ---------------------------------------------------------------------------------------------------------------------

void cScreenPrison::choose(int id)
{
    if(id >= MEN) {
        m_Men = id - MEN;
        m_Chosen = 0;
    } else if(const sGirl* girl = g_Game->GetPrison().get_girl(id)) {
        m_Men = -1;
        m_Chosen = girl->GetID();
    }
    refresh();
}

void cScreenPrison::step(int direction)
{
    const auto& rows = m_View.rows;
    if(rows.empty()) return;
    const int id = rows[std::clamp(m_Place + direction, 0, int(rows.size()) - 1)].id;
    choose(id);
    page().ScrollTo("#row-" + std::to_string(id));
}

void cScreenPrison::show_page(int number)
{
    m_View.page = number % 3;
    refresh();
    page().ScrollTo("#part-0");
}

bool cScreenPrison::act(const std::string& kind)
{
    const auto& deeds = m_View.deeds;
    const auto deed = std::find_if(deeds.begin(), deeds.end(), [&](const sDeed& one) { return one.kind == kind; });
    if(deed == deeds.end() || !deed->why.empty()) return false;
    // these two ask first
    if(kind == "rig") { rig_trial(); return true; }
    if(kind == "break_out") { break_out(); return true; }

    if(kind == "recruit") prison::recruit(m_Men);
    else if(kind == "bail") prison::buy_bail(m_Men);
    else if(kind == "release") prison::buy_release(*m_Girl, m_Target);
    else if(kind == "offer") prison::make_offer(*m_Girl, m_Target);
    else if(kind == "bid") prison::bid(*m_Girl, m_Target);
    else if(kind == "buy") prison::buy_slave(*m_Girl, m_Target);
    else if(kind == "send_back") prison::send_back(*m_Girl);
    else if(kind == "ask") prison::ask(*m_Girl);
    else if(kind == "hire") prison::hire(*m_Girl, m_Target);
    else if(kind == "end_hire") prison::end_hire(*m_Girl);
    else if(kind == "church") prison::send_to_church(*m_Girl);
    refresh();
    return true;
}

void cScreenPrison::rig_trial()
{
    const std::uint64_t id = m_Chosen;
    input_choice("Have " + m_Girl->FullName() + " sentenced to slavery? " + rig_text(*m_Girl), {"Bribe the judge", "Cancel"}, [this, id](int choice) {
        sGirl* chosen = g_Game->GetPrison().find_by_id(id);
        if(choice != 0 || !chosen) return;
        prison::rig_trial(*chosen, m_Target);
        refresh();
    });
}

void cScreenPrison::break_out()
{
    const std::uint64_t id = m_Chosen;
    const int index = m_Men;
    input_choice("Break " + (m_Girl ? m_Girl->FullName() : "the men of " + men()->Gang) + " out of prison? " + break_out_text(),
                 {"Send the gang", "Cancel"}, [this, id, index](int choice) {
        if(choice != 0) return;
        if(id == 0) prison::break_out_men(index);
        else if(sGirl* chosen = g_Game->GetPrison().find_by_id(id)) prison::break_out(*chosen);
        refresh();
    });
}
