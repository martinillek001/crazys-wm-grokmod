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

#include "cScreenBuilding.h"
#include <algorithm>
#include <utility>
#include "Applicants.h"
#include "BuildingLinks.h"
#include "Factions.h"
#include "IGame.h"
#include "Outfits.h"
#include "Produce.h"
#include "cGold.h"
#include "cHud.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/queries.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"

namespace settings {
    extern const char* USER_SHOW_NUMBERS;
}

using namespace screen_parts;

namespace {
    constexpr const char* DOT = " \xC2\xB7 ";
    // from here on it is a warning, as in the office and on the town map
    constexpr int FILTHY = 50;
    constexpr int LOW_SECURITY = 10;
    constexpr int LOW_HEALTH = 30;
    constexpr int UNHAPPY = 30;
    constexpr int EXHAUSTED = 80;

    std::string signed_gold(long gold) { return (gold > 0 ? "+" : "") + gold_text(int(gold)); }
    const char* gain_tone(long gold) { return gold > 0 ? "text-good" : gold < 0 ? "text-bad" : ""; }

    /// "High (83)": the number only if the player wants to see numbers.
    std::string with_number(const char* words, int value) {
        return words + (g_Game->settings().get_bool(settings::USER_SHOW_NUMBERS) ? " (" + std::to_string(value) + ")" : std::string());
    }

    std::string fame_text(int fame) {
        return with_number(fame >= 90 ? "World renowned" : fame >= 80 ? "Famous" : fame >= 70 ? "Well known" : fame >= 60 ? "Talk of the town"
                           : fame >= 50 ? "Somewhat known" : fame >= 30 ? "Mostly unknown" : "Unknown", fame);
    }

    bool unguarded(const cBuilding& building) {
        return building.type() == BuildingType::BROTHEL && building.num_girls() > 0 && building.security() < LOW_SECURITY;
    }

    bool lacks_something(const cBuilding& building) {
        return building.week_profit() < 0 || building.filthiness() >= FILTHY || unguarded(building) || !building_need(building).empty();
    }

    /// "Ivy, Mela and 3 more"
    std::string names(const std::vector<const sGirl*>& girls) {
        std::string text;
        const int shown = girls.size() > 3 ? 2 : int(girls.size());
        for(int i = 0; i < shown; ++i) text += (i == 0 ? "" : i + 1 == int(girls.size()) ? " and " : ", ") + girls[i]->FullName();
        return shown < int(girls.size()) ? text + " and " + std::to_string(girls.size() - shown) + " more" : text;
    }
}

std::vector<sBuildingLink> building_links(BuildingType type)
{
    if(type == BuildingType::ARENA) {
        return {{"League", icon_file("list"), "League", "L", "Where your fighters stand, whom they fight next, and the tables of all leagues."},
                {"Kit", icon_file("items"), "Kit", "", "Weapons, armor, accessories and draughts for your fighters: order them in the workshop or buy them in the town."}};
    }
    if(type == BuildingType::THEATRE) return {{"Repertoire", icon_file("list"), "Repertoire", "R", "The plays of your theatre."}};
    return {};
}

void register_building_links(Rml::DataModelConstructor& model)
{
    if(auto link = model.RegisterStruct<sBuildingLink>()) {
        link.RegisterMember("label", &sBuildingLink::label);
        link.RegisterMember("icon", &sBuildingLink::icon);
        link.RegisterMember("key", &sBuildingLink::key);
        link.RegisterMember("tip", &sBuildingLink::tip);
    }
    model.RegisterArray<std::vector<sBuildingLink>>();
}

std::vector<sBuildingRow> building_rows(const cBuilding& chosen)
{
    auto& buildings = g_Game->buildings();
    std::vector<sBuildingRow> rows;
    for(int i = 0; i < buildings.num_buildings(); ++i) {
        const auto& building = buildings.get_building(i);
        sBuildingRow row;
        row.id = i;
        row.name = building.name();
        row.icon = icon_file(hud_building_icon(building.type()));
        row.about = count(building.num_girls(), "girl", "girls") + DOT + count(building.num_rooms(), "room", "rooms");
        row.profit = signed_gold(building.week_profit());
        row.tone = gain_tone(building.week_profit());
        row.warning = lacks_something(building);
        row.chosen = &building == &chosen;
        rows.push_back(std::move(row));
    }
    return rows;
}

std::string buildings_text()
{
    int girls = 0;
    for(const auto& building : g_Game->buildings().buildings()) girls += building->num_girls();
    return count(g_Game->buildings().num_buildings(), "building", "buildings") + DOT + count(girls, "girl", "girls");
}

void register_building_rows(Rml::DataModelConstructor& model)
{
    if(auto row = model.RegisterStruct<sBuildingRow>()) {
        row.RegisterMember("id", &sBuildingRow::id);
        row.RegisterMember("name", &sBuildingRow::name);
        row.RegisterMember("icon", &sBuildingRow::icon);
        row.RegisterMember("about", &sBuildingRow::about);
        row.RegisterMember("profit", &sBuildingRow::profit);
        row.RegisterMember("tone", &sBuildingRow::tone);
        row.RegisterMember("warning", &sBuildingRow::warning);
        row.RegisterMember("chosen", &sBuildingRow::chosen);
    }
    model.RegisterArray<std::vector<sBuildingRow>>();
}

cScreenBuilding::cScreenBuilding() : cRmlScreen("Building Management", "building.rml") {}

void cScreenBuilding::bind(Rml::DataModelConstructor& model)
{
    register_building_links(model);
    register_building_rows(model);
    if(auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tone", &sFact::tone);
        fact.RegisterMember("tip", &sFact::tip);
    }
    model.RegisterArray<std::vector<sFact>>();
    if(auto job = model.RegisterStruct<sJob>()) {
        job.RegisterMember("name", &sJob::name);
        job.RegisterMember("day", &sJob::day);
        job.RegisterMember("night", &sJob::night);
        job.RegisterMember("who", &sJob::who);
        job.RegisterMember("tip", &sJob::tip);
    }
    model.RegisterArray<std::vector<sJob>>();
    if(auto need = model.RegisterStruct<sNeed>()) {
        need.RegisterMember("title", &sNeed::title);
        need.RegisterMember("text", &sNeed::text);
        need.RegisterMember("tone", &sNeed::tone);
        need.RegisterMember("window", &sNeed::window);
    }
    model.RegisterArray<std::vector<sNeed>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"about", &v.about}, {"name", &v.name}, {"kind", &v.kind}, {"picture", &v.picture}, {"closed", &v.closed},
                              {"given_title", &v.given_title}, {"given", &v.given}, {"applicants", &v.applicants}, {"meet", &v.meet},
                              {"meet_tip", &v.meet_tip}, {"meet_not", &v.meet_not}}) {
        model.Bind(name, value);
    }
    model.Bind("shifts", &v.shifts);
    model.Bind("rows", &v.rows);
    model.Bind("week", &v.week);
    model.Bind("state", &v.state);
    model.Bind("you", &v.you);
    model.Bind("jobs", &v.jobs);
    model.Bind("needs", &v.needs);
    model.Bind("links", &v.links);
}

void cScreenBuilding::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("open", [this](action a) { push_window(a.text()); });
    // the first click of the two may have been for another row
    page().OnAction("manage", [this](action a) { choose(a.number()); push_window("Girl Management"); });
    page().OnAction("link", [this](action a) {
        if(a.number() >= 0 && a.number() < int(m_View.links.size())) push_window(m_View.links[a.number()].window);
    });
    page().OnAction("meet", [this](action) { meet(); });

    // back to the office that is already open under this screen, as the HUD does
    on_key(SDLK_ESCAPE, [this]() { window_manager().PopToWindow("Player's Office"); });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { push_window("Girl Management"); });
    for(auto key : {SDLK_L, SDLK_R}) {
        on_key(key, [this, key]() {
            for(const auto& link : m_View.links) if(link.key == (key == SDLK_L ? "L" : "R")) { push_window(link.window); return; }
        });
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenBuilding::init(bool back)
{
    page().Blur();
    refresh();
    if(!back) page().ScrollTo("#row-" + std::to_string(g_Game->buildings().find(&active_building())));
}

void cScreenBuilding::refresh()
{
    auto& v = m_View;
    const cBuilding& active = active_building();
    v.rows = building_rows(active);
    v.about = buildings_text();

    v.name = active.name();
    v.kind = get_building_type_name(active.type());
    v.closed = active.closed_weeks() == 0 ? "" : "The court has closed it for " + count(active.closed_weeks(), "more week", "more weeks") + ". No guests come.";
    fill_week(active);
    fill_state(active);
    fill_jobs(active);
    fill_needs(active);

    v.given_title = active.type() == BuildingType::BROTHEL ? "With your other buildings" : "What it gives the others";
    v.given = links::last_week(active);
    if(active.type() == BuildingType::HOUSE) v.applicants = "";
    else if(const auto why_not = applicants::why_not(active); why_not.empty()) v.applicants = "Women may ask for work here.";
    else v.applicants = "No woman asks for work here: " + why_not + ".";

    v.links = building_links(active.type());
    v.meet = v.meet_tip = "";
    switch(active.type()) {
        case BuildingType::ARENA:   v.meet = "Hold tryouts"; break;
        case BuildingType::CLINIC:  v.meet = "Walk around the ER"; break;
        case BuildingType::THEATRE: v.meet = "Hold a casting"; break;
        default: break;
    }
    if(!v.meet.empty()) v.meet_tip = "Once a week. You may meet a girl who wants to work here.";
    v.meet_not = active.CanEncounter() ? "" : "Only once a week. You can do this again next week.";
    page().Refresh();
    show_picture(active);
}

void cScreenBuilding::show_picture(const cBuilding& building)
{
    const auto& image = building.background_image();
    const std::string file = image.empty() ? "" : window_manager().GetTheme().get_image("Backdrops", image);
    if(file == m_PictureFile) return;
    m_PictureFile = file;
    const auto old = std::exchange(m_View.picture, file.empty() ? Rml::String{} : page().AddPicture(file, "#picture"));
    page().Refresh();
    page().RemovePicture(old);      // only now does the document not use it any more
}

void cScreenBuilding::fill_week(const cBuilding& building)
{
    const long profit = building.week_profit();
    auto& week = m_View.week;
    week = {{"Profit", signed_gold(profit), gain_tone(profit), "What the week was worth: the gold and the goods."},
            {"Income", gold_text(int(building.m_Finance.total_earned())), "", "The gold that came in."},
            {"Costs", gold_text(int(building.m_Finance.total_upkeep()) + building.m_CraftCost), "", "Wages, upkeep, advertising, food and materials."}};
    if(building.store_worth() > 0) week.push_back({"Goods in your store", gold_text(int(building.store_worth())), "", "What was made here for your store, at what it sells for."});
    if(building.own_use_worth() > 0) week.push_back({"For your buildings", gold_text(int(building.own_use_worth())), "", "The food your girls ate and the outfits made for your buildings."});
    if(building.m_TotalCustomers > 0) {
        week.push_back({"Guests", std::to_string(building.m_TotalCustomers), "", ""});
        week.push_back({"Happy guests", with_number(building.m_Happiness >= 80 ? "High" : building.m_Happiness < 40 ? "Low" : "Medium", building.m_Happiness),
                        building.m_Happiness >= 80 ? "text-good" : building.m_Happiness < 40 ? "text-bad" : "text-warn", ""});
    }
    if(building.m_RejectCustomersRestrict > 0) {
        week.push_back({"Turned away", std::to_string(building.m_RejectCustomersRestrict), "text-warn", "Your rules do not allow what they wanted."});
    }
    if(building.m_FoodCost > 0) week.push_back({"Food bought", gold_text(building.m_FoodCost), "", "For the girls here, because your store had none."});
}

void cScreenBuilding::fill_state(const cBuilding& building)
{
    auto& state = m_View.state;
    const int free = building.free_rooms();
    state = {{"Free rooms", std::to_string(free) + " of " + std::to_string(building.num_rooms()), room_tone(free), ""},
             {"Fame", fame_text(building.m_Fame), "", ""},
             {"Security", std::to_string(building.security()), unguarded(building) ? "text-warn" : "", ""},
             {"Filth", std::to_string(building.filthiness()), building.filthiness() >= FILTHY ? "text-warn" : "", ""}};
    const auto& storage = g_Game->storage();
    if(building.type() == BuildingType::FARM) {
        for(auto [label, amount] : {std::pair{"Food stored", storage.food()}, {"Drinks stored", storage.drinks()}, {"Goods stored", storage.goods()},
                                    {"Alchemy stored", storage.alchemy()}}) {
            state.push_back({label, gold_text(int(amount)), "", "The store belongs to all your buildings."});
        }
    }
    if(building.type() == BuildingType::FARM || building.type() == BuildingType::ARENA) {
        state.push_back({"Beasts", std::to_string(storage.beasts()), "", "The store belongs to all your buildings."});
    }
    if(const int need = outfits::needed(building)) {
        const char* label[] = {"Costumes", "Gowns", "Armor"};
        const int owned = std::min(outfits::owned(building), need);
        state.push_back({label[outfits::kind_of(building)], std::to_string(owned) + " of " + std::to_string(need), owned < need ? "text-warn" : "text-good", ""});
    }
    if(building.type() == BuildingType::THEATRE) {
        state.push_back({"The nobility", factions::standing_text(g_Game->factions().standing(factions::EFaction::NOBILITY)), "", ""});
    }
    m_View.you = {{"Your disposition", g_Game->player().disposition_text(), "", ""}, {"Suspicion", g_Game->player().suss_text(), "", ""}};
}

void cScreenBuilding::fill_jobs(const cBuilding& building)
{
    auto& v = m_View;
    v.shifts = building.type() != BuildingType::THEATRE;     // its jobs take the whole day
    v.jobs.clear();
    const auto add = [&](JOBS job) {
        std::vector<const sGirl*> girls;
        int day = 0, night = 0;
        building.girls().visit([&](const sGirl& girl) {
            if(girl.is_dead()) return;
            day += girl.m_DayJob == job;
            night += girl.m_NightJob == job;
            if(girl.m_DayJob == job || girl.m_NightJob == job) girls.push_back(&girl);
        });
        const bool head = job == building.matron_job();
        if(girls.empty() && !head) return;
        const auto number = [](int count) { return count > 0 ? std::to_string(count) : std::string("\xE2\x80\x93"); };
        v.jobs.push_back({g_Game->job_manager().get_job_name(job), number(day), number(night), girls.empty() ? "nobody" : names(girls),
                          g_Game->job_manager().get_job_brief(job)});
    };
    if(building.num_girls() == 0) return;
    add(building.matron_job());
    for(int job = 0; job < NUM_JOBS; ++job) if(job != building.matron_job() && job != JOB_RESTING) add(JOBS(job));
    add(JOB_RESTING);
}

void cScreenBuilding::fill_needs(const cBuilding& building)
{
    auto& needs = m_View.needs;
    needs.clear();
    const std::string girls = "Girl Management", setup = "Building Setup";
    if(building.num_girls() == 0) {
        needs.push_back({"Nobody works here", building.num_rooms() == 0 ? "It has no rooms yet." : "Move girls here from another building.",
                         "text-warn", building.num_rooms() == 0 ? setup : std::string("Transfer Screen")});
    }
    if(const auto need = building_need(building); !need.empty()) needs.push_back({"It lacks something", need, "text-warn", building.can_auto_sell() ? setup : girls});
    if(building.filthiness() >= FILTHY) needs.push_back({"It is filthy", "A girl on a cleaning job brings the filth down.", "text-warn", girls});
    if(unguarded(building)) needs.push_back({"Low security", "A girl on security raises it.", "text-warn", girls});
    if(building.num_girls() > 0 && building.free_rooms() <= 0) needs.push_back({"It is full", "More girls need more rooms.", "", setup});
    // the girls who are not well
    std::vector<const sGirl*> hurt, sick, tired, unhappy;
    building.girls().visit([&](const sGirl& girl) {
        if(girl.is_dead()) return;
        if(girl.health() <= LOW_HEALTH) hurt.push_back(&girl);
        if(has_disease(girl)) sick.push_back(&girl);
        if(girl.tiredness() >= EXHAUSTED) tired.push_back(&girl);
        if(girl.happiness() <= UNHAPPY) unhappy.push_back(&girl);
    });
    if(!hurt.empty()) needs.push_back({"Low health", names(hurt), "text-bad", girls});
    if(!sick.empty()) needs.push_back({"Diseased", names(sick), "text-bad", girls});
    if(!tired.empty()) needs.push_back({"Exhausted", names(tired), "text-warn", girls});
    if(!unhappy.empty()) needs.push_back({"Unhappy", names(unhappy), "text-warn", girls});
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the player does
// ---------------------------------------------------------------------------------------------------------------------

void cScreenBuilding::choose(int id)
{
    auto& buildings = g_Game->buildings();
    if(id < 0 || id >= buildings.num_buildings()) return;
    set_active_building(&buildings.get_building(id));
    refresh();
    page().ScrollTo("#row-" + std::to_string(id));
}

void cScreenBuilding::step(int direction)
{
    auto& buildings = g_Game->buildings();
    choose(std::clamp(int(buildings.find(&active_building())) + direction, 0, buildings.num_buildings() - 1));
}

void cScreenBuilding::meet()
{
    if(!m_View.meet_not.empty()) return;
    active_building().TryEncounter();       // the script of the meeting shows her
    refresh();
}
