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

#include "cScreenDungeon.h"

#include <algorithm>
#include <cctype>
#include <RmlUi/Core/DataModelHandle.h>
#include "cHud.h"
#include "DungeonActions.h"
#include "FreedomFight.h"
#include "IGame.h"
#include "Law.h"
#include "League.h"
#include "Prison.h"
#include "cGirls.h"
#include "cTariff.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "interface/cWindowManager.h"

namespace {
    // from here on a value is good, or at least not bad
    constexpr int GOOD = 60;
    constexpr int FAIR = 25;
    constexpr int NUM_FACES = 6;        // colours of .face in screen.rcss

    const char* tone(int value) { return value >= GOOD ? "good" : value >= FAIR ? "warn" : "bad"; }

    std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return text;
    }

    /// "Aria Lune" -> "AL"
    std::string initials(const std::string& name) {
        std::string first, last;
        for(std::size_t i = 0; i < name.size();) {
            // a letter may take more than one byte
            std::size_t length = 1;
            while(i + length < name.size() && (static_cast<unsigned char>(name[i + length]) & 0xC0) == 0x80) ++length;
            if(name[i] != ' ' && (i == 0 || name[i - 1] == ' ')) (first.empty() ? first : last) = name.substr(i, length);
            i += length;
        }
        return first + last;
    }

    /// The table cells have a full stop after some of the texts.
    std::string plain(std::string text) {
        if(!text.empty() && text.back() == '.') text.pop_back();
        return text;
    }

    std::string count(int number, const std::string& one, const std::string& many) {
        return std::to_string(number) + " " + (number == 1 ? one : many);
    }

    std::string change(int value) { return value > 0 ? "+" + std::to_string(value) : value < 0 ? "\xE2\x88\x92" + std::to_string(-value) : "0"; }

    std::string icon_file(const std::string& icon) { return "../../Themes/Default/KitIcons/" + icon + "@2x.png"; }

    std::string rooms(const cBuilding& building) {
        return building.free_rooms() > 0 ? count(building.free_rooms(), "free room", "free rooms") : "full";
    }
}

cScreenDungeon::cScreenDungeon() : cRmlScreen("Dungeon", "dungeon.rml") {}

void cScreenDungeon::bind(Rml::DataModelConstructor& model)
{
    if(auto chip = model.RegisterStruct<sChip>()) {
        chip.RegisterMember("text", &sChip::text);
        chip.RegisterMember("tone", &sChip::tone);
    }
    model.RegisterArray<std::vector<sChip>>();
    if(auto stat = model.RegisterStruct<sStat>()) {
        stat.RegisterMember("label", &sStat::label);
        stat.RegisterMember("value", &sStat::value);
        stat.RegisterMember("tone", &sStat::tone);
    }
    model.RegisterArray<std::vector<sStat>>();
    if(auto effect = model.RegisterStruct<sEffect>()) {
        effect.RegisterMember("label", &sEffect::label);
        effect.RegisterMember("text", &sEffect::text);
        effect.RegisterMember("tone", &sEffect::tone);
    }
    model.RegisterArray<std::vector<sEffect>>();
    if(auto place = model.RegisterStruct<sPlace>()) {
        place.RegisterMember("name", &sPlace::name);
        place.RegisterMember("icon", &sPlace::icon);
        place.RegisterMember("rooms", &sPlace::rooms);
        place.RegisterMember("free", &sPlace::free);
        place.RegisterMember("on", &sPlace::on);
    }
    model.RegisterArray<std::vector<sPlace>>();
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("health", &sRow::health);
        row.RegisterMember("happiness", &sRow::happiness);
        row.RegisterMember("obedience", &sRow::obedience);
        row.RegisterMember("weeks", &sRow::weeks);
        row.RegisterMember("fed", &sRow::fed);
        row.RegisterMember("regime", &sRow::regime);
        row.RegisterMember("why", &sRow::why);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"num_girls", &v.num_girls}, {"num_customers", &v.num_customers}, {"num_chosen", &v.num_chosen},
                              {"died", &v.died}, {"tab", &v.tab}, {"potions", &v.potions}, {"potions_price", &v.potions_price}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"down", &v.down}, {"potions_auto", &v.potions_auto}, {"fed", &v.fed}, {"starved", &v.starved},
                              {"has_girls", &v.has_girls}, {"has_customers", &v.has_customers}, {"places_open", &v.places_open},
                              {"place_free", &v.place_free}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"talks", &v.talks}, {"search", &v.search}, {"sort", &v.sort}, {"hungry", &v.hungry},
                              {"hungry_who", &v.hungry_who}, {"hungry_whom", &v.hungry_whom}, {"nobody", &v.nobody}, {"kind", &v.kind},
                              {"name", &v.name}, {"regime", &v.regime}, {"info", &v.info}, {"place", &v.place}, {"place_icon", &v.place_icon},
                              {"place_rooms", &v.place_rooms}, {"release_not", &v.release_not}, {"talk_not", &v.talk_not},
                              {"details_not", &v.details_not}, {"fight_not", &v.fight_not}, {"hand_over_not", &v.hand_over_not},
                              {"brand_not", &v.brand_not}, {"torture_not", &v.torture_not}, {"sell_not", &v.sell_not},
                              {"release_tip", &v.release_tip}, {"fight_tip", &v.fight_tip}, {"hand_over_tip", &v.hand_over_tip},
                              {"brand_label", &v.brand_label}, {"brand_text", &v.brand_text}, {"torture_text", &v.torture_text},
                              {"sell_text", &v.sell_text}}) {
        model.Bind(name, value);
    }
    model.Bind("girls", &v.girls);
    model.Bind("customers", &v.customers);
    model.Bind("chips", &v.chips);
    model.Bind("stats", &v.stats);
    model.Bind("effects", &v.effects);
    model.Bind("places_list", &v.places);
}

void cScreenDungeon::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); refresh(); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows who needs attention: the lowest values, but the longest time
        if(m_View.sort == a.text()) m_View.down = !m_View.down;
        else m_View.down = a.text() == "weeks";
        m_View.sort = a.text();
        refresh();
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), true); });
    page().OnAction("details", [this](action a) { view_details(a.number()); });
    page().OnAction("all_girls", [this](action) { select_range(0, m_View.num_girls); });
    page().OnAction("all_customers", [this](action) { select_range(m_View.num_girls, m_View.num_girls + m_View.num_customers); });
    page().OnAction("feed", [this](action a) { set_feeding(selected(), a.number() != 0); });
    page().OnAction("feed_all", [this](action) {
        std::vector<int> everyone(m_View.num_girls + m_View.num_customers);
        for(std::size_t i = 0; i < everyone.size(); ++i) everyone[i] = int(i);
        set_feeding(dungeon::select(g_Game->dungeon(), everyone), true);
    });
    page().OnAction("places", [this](action) { m_View.places_open = !m_View.places_open; page().Refresh(); });
    page().OnAction("place", [this](action a) {
        if(a.number() >= 0 && a.number() < int(m_View.places.size())) set_release_target(m_View.places[a.number()].building);
    });
    page().OnAction("release", [this](action) { release(); });
    page().OnAction("hand_over", [this](action) { hand_over(); });
    page().OnAction("talk", [this](action) { talk(); });
    page().OnAction("fight", [this](action) { fight_for_freedom(); });
    page().OnAction("brand", [this](action) { enslave(); });
    page().OnAction("torture", [this](action) { torture(); });
    page().OnAction("sell", [this](action) { sell(); });
    page().OnAction("buy_potions", [this](action) { buy_potions(); });
    page().OnAction("auto_buy", [this](action) {
        auto& potions = g_Game->dungeon().m_AntiPreg;
        potions.AutoBuy = !potions.AutoBuy;
        refresh();
    });

    on_key(SDLK_ESCAPE, [this]() {
        if(m_View.places_open) {
            m_View.places_open = false;
            page().Refresh();
        } else {
            go_back();
        }
    });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER, SDLK_SPACE}) on_key(key, [this]() { view_details(-1); });
    on_key(SDLK_T, [this]() { if(m_View.kind == "girl" && m_View.talk_not.empty()) talk(); });
    on_key(SDLK_R, [this]() { if(m_View.kind != "none" && m_View.release_not.empty()) release(); });
}

void cScreenDungeon::init(bool back)
{
    auto& dungeon = g_Game->dungeon();
    if(!back || !m_Target) m_Target = &active_building();
    if(!back) {
        m_View.search.clear();
        m_View.tab = 0;
        m_Chosen.clear();
    }
    m_View.places_open = false;
    page().Blur();
    for(auto& prisoner : dungeon.girls()) prisoner.m_Girl->m_DayJob = prisoner.m_Girl->m_NightJob = JOB_INDUNGEON;

    // the one that was shown last, e.g. in her details
    const auto girl = selected_girl();
    const int last = girl ? dungeon.GetGirlPos(girl.get()) : -1;
    if(girl && last < 0) m_Chosen.clear();          // she is gone, and the numbers of the others have changed
    else if(last >= 0 && !m_Chosen.count(last)) m_Chosen = {last};
    if(m_Chosen.empty() && dungeon.GetNumGirls() > 0) m_Chosen = {0};
    m_Cursor = m_Chosen.empty() ? -1 : *m_Chosen.begin();
    refresh();
    if(m_Cursor >= 0) page().ScrollTo("#row-" + std::to_string(m_Cursor));
}

void cScreenDungeon::done()
{
    m_Chosen.clear();
    set_active_girl(nullptr);
    init(true);         // the building that girls are released to stays
}

void cScreenDungeon::refresh()
{
    auto& dungeon = g_Game->dungeon();
    auto& v = m_View;
    v.num_girls = dungeon.GetNumGirls();
    v.num_customers = dungeon.GetNumCusts();
    v.died = int(dungeon.GetNumDied());
    m_Chosen.erase(m_Chosen.lower_bound(v.num_girls + v.num_customers), m_Chosen.end());
    v.num_chosen = int(m_Chosen.size());
    v.talks = g_Game->allow_cheats() ? "Talks: no limit" : "Talks left this week: " + std::to_string(std::max(0, g_Game->GetTalkCount()));
    v.potions = dungeon.m_AntiPreg.Potions;
    v.potions_price = g_Game->tariff().anti_preg_price(10);
    v.potions_auto = dungeon.m_AntiPreg.AutoBuy;
    fill_rows();
    fill_card();
    page().Refresh();
    update_image();
}

void cScreenDungeon::fill_rows()
{
    auto& dungeon = g_Game->dungeon();
    auto& v = m_View;
    v.girls.clear();
    v.customers.clear();
    int hungry = 0;
    const std::string search = lower(v.search);

    auto add = [&](std::vector<sRow>& rows, int id, sRow row, int health, const std::string& who, const std::string& whom) {
        row.id = id;
        row.chosen = m_Chosen.count(id) > 0;
        row.letters = initials(row.name);
        row.health = {"", std::clamp(health, 0, 100), tone(health)};
        if(!row.fed && health > 0 && ++hungry == 1) {
            v.hungry_who = who;
            v.hungry_whom = whom;
            v.hungry = " has no food. Health " + std::to_string(health) + " and falling by 5 each week.";
        }
        if(search.empty() || lower(row.name + " " + row.why).find(search) != std::string::npos) rows.push_back(std::move(row));
    };

    for(int i = 0; i < v.num_girls; ++i) {
        const auto& prisoner = *dungeon.GetGirl(i);
        const sGirl& girl = *prisoner.m_Girl;
        sRow row;
        row.name = girl.FullName();
        row.face = int(girl.GetID() % NUM_FACES);
        const std::string status = prisoner.GetDetail("LegalStatus").fmt_;
        row.chips.push_back({status == "Free" ? "Free girl" : status, girl.is_slave() ? "slave" : ""});
        if(girl.is_dead()) row.chips.push_back({"Dead", "bad"});
        if(is_addict(girl)) row.chips.push_back({"Addict", "warn"});
        if(has_disease(girl)) row.chips.push_back({"Diseased", "bad"});
        if(girl.m_Tort) row.chips.push_back({"Tortured", "warn"});
        row.happiness = {"", girl.happiness(), tone(girl.happiness())};
        row.obedience = {"", girl.obedience(), tone(girl.obedience())};
        row.weeks = prisoner.m_Weeks;
        row.fed = prisoner.m_Feeding;
        row.regime = prisoner.GetDetail("Regime").fmt_;
        row.why = plain(prisoner.GetDetail("Reason").fmt_);
        add(v.girls, i, std::move(row), girl.health(), girl.FullName(), "her");
    }
    for(int i = 0; i < v.num_customers; ++i) {
        const auto& customer = *dungeon.GetCust(i);
        sRow row;
        row.name = "Customer " + std::to_string(i + 1);
        row.face = i % NUM_FACES;
        row.chips.push_back({"Free man", ""});
        if(customer.m_Tort) row.chips.push_back({"Tortured", "warn"});
        row.weeks = customer.m_Weeks;
        row.fed = customer.m_Feeding;
        row.why = plain(customer.GetDetail("Reason").fmt_);
        add(v.customers, v.num_girls + i, std::move(row), customer.m_Health, "A customer", "him");
    }
    if(hungry == 0) {
        v.hungry.clear();
    } else if(hungry > 1) {
        v.hungry_who = std::to_string(hungry) + " prisoners";
        v.hungry_whom = "them";
        v.hungry = " have no food. Each of them loses 5 health a week.";
    }

    if(v.tab == 1) v.customers.clear();
    if(v.tab == 2) v.girls.clear();
    for(auto* rows : {&v.girls, &v.customers}) {
        auto sort_by = [&](auto value) {
            std::stable_sort(rows->begin(), rows->end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
        };
        if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
        else if(v.sort == "health") sort_by([](const sRow& row) { return row.health.value; });
        else if(v.sort == "happiness") sort_by([](const sRow& row) { return row.happiness.value; });
        else if(v.sort == "obedience") sort_by([](const sRow& row) { return row.obedience.value; });
        else if(v.sort == "weeks") sort_by([](const sRow& row) { return row.weeks; });
    }
    v.nobody = v.num_girls + v.num_customers == 0 ? "Nobody is in your dungeon." : search.empty() ? "Nobody of this kind is in your dungeon." : "Nobody fits your search.";
}

void cScreenDungeon::fill_card()
{
    auto& v = m_View;
    v.chips.clear();
    v.stats.clear();
    v.effects.clear();
    v.info.clear();
    v.regime.clear();
    const auto prisoners = selected();
    v.has_girls = !prisoners.Girls.empty();
    v.has_customers = !prisoners.Customers.empty();
    v.kind = "none";
    set_active_girl(nullptr);
    if(prisoners.empty()) return;

    auto& dungeon = g_Game->dungeon();
    int fed = 0;
    for(auto* girl : prisoners.Girls) fed += dungeon.GetGirlByID(girl->GetID())->m_Feeding ? 1 : 0;
    for(auto* customer : prisoners.Customers) fed += customer->m_Feeding ? 1 : 0;
    const int number = int(prisoners.Girls.size() + prisoners.Customers.size());
    v.fed = fed == number;
    v.starved = fed == 0;
    if(number > 1) {
        v.kind = "many";
        v.name = std::to_string(number) + " prisoners";
        if(v.has_girls) v.chips.push_back({count(int(prisoners.Girls.size()), "girl", "girls"), ""});
        if(v.has_customers) v.chips.push_back({count(int(prisoners.Customers.size()), "customer", "customers"), ""});
        if(!v.fed && !v.starved) v.chips.push_back({count(number - fed, "has no food", "have no food"), "bad"});
    } else if(v.has_girls) {
        const auto& prisoner = *dungeon.GetGirlByID(prisoners.Girls.front()->GetID());
        v.kind = "girl";
        set_active_girl(prisoner.m_Girl);
        fill_girl(prisoner);
    } else {
        v.kind = "customer";
        fill_customer(*prisoners.Customers.front());
    }
    fill_places();
    fill_actions();
}

void cScreenDungeon::fill_girl(const sDungeonGirl& prisoner)
{
    auto& v = m_View;
    const sGirl& girl = *prisoner.m_Girl;
    const auto row = std::find_if(v.girls.begin(), v.girls.end(), [&](const sRow& one) { return one.chosen; });
    v.name = girl.FullName();
    if(row != v.girls.end()) v.chips = row->chips;
    else v.chips = {{prisoner.GetDetail("LegalStatus").fmt_, girl.is_slave() ? "slave" : ""}};
    v.chips.push_back({plain(prisoner.GetDetail("Reason").fmt_), "info"});
    v.chips.push_back({prisoner.m_Weeks == 0 ? "New here" : count(prisoner.m_Weeks, "week here", "weeks here"), ""});
    for(auto [label, value] : {std::pair{"Health", girl.health()}, {"Happiness", girl.happiness()}, {"Obedience", girl.obedience()}}) {
        v.stats.push_back({label, std::clamp(value, 0, 100), tone(value)});
    }
    if(girl.is_dead()) {
        v.info = "She is dead. Her body will be removed by the end of the week.";
        return;
    }

    const auto week = dungeon_week(prisoner);
    auto effect = [&](const char* label, int value, bool good) {
        v.effects.push_back({label, change(value), value == 0 ? "none" : good ? "good" : "bad"});
    };
    effect("Health", week.Health, week.Health > 0);
    effect("Obedience", week.Obedience, true);
    if(week.ObedienceMin < week.Obedience) v.effects.back().text = change(week.ObedienceMin) + " or " + change(week.Obedience);
    effect("Happiness", week.Happiness, week.Happiness > 0);
    effect("Tiredness", week.Tiredness, week.Tiredness < 0);

    const int obedience = girl.get_base_stat(STAT_OBEDIENCE);
    const std::string regime = prisoner.GetDetail("Regime").fmt_;
    if(!prisoner.m_Feeding) {
        v.info = "Without food she dies in about " + count(std::max(1, (girl.health() + 4) / 5), "week", "weeks") + ".";
        return;
    }
    v.regime = regime;
    const int goal = obedience < 50 ? 50 : 75;
    if(obedience >= 75) {
        v.info = "She has learned all the obedience that this place can teach her.";
    } else if(week.ObedienceMin == week.Obedience) {
        const int weeks = (goal - obedience + week.Obedience - 1) / week.Obedience;
        v.info = "With food and " + regime + " she gains about " + std::to_string(week.Obedience) + " obedience a week and reaches " +
                 std::to_string(goal) + " in about " + count(weeks, "week", "weeks") + ".";
    } else {
        v.info = "From 50 obedience on, " + regime + " teaches her little more.";
    }
}

void cScreenDungeon::fill_customer(const sDungeonCust& customer)
{
    auto& v = m_View;
    v.name = "Customer " + std::to_string(*m_Chosen.begin() - v.num_girls + 1);
    v.chips = {{"Free man", ""}, {plain(customer.GetDetail("Reason").fmt_), "info"},
               {customer.m_Weeks == 0 ? "New here" : count(customer.m_Weeks, "week here", "weeks here"), ""}};
    if(customer.m_Tort) v.chips.push_back({"Tortured", "warn"});
    v.stats.push_back({"Health", std::clamp(customer.m_Health, 0, 100), tone(customer.m_Health)});
    if(!customer.m_Feeding && customer.m_Health > 0) {
        v.effects.push_back({"Health", change(-5), "bad"});
        v.info = "Without food he dies in about " + count((customer.m_Health + 4) / 5, "week", "weeks") +
                 ". A dead customer cannot be hidden: he costs you suspicion and standing.";
    }
}

void cScreenDungeon::fill_places()
{
    auto& v = m_View;
    v.places.clear();
    for(const auto& one : g_Game->buildings().buildings()) {
        v.places.push_back({one->name(), icon_file(hud_building_icon(one->type())), rooms(*one), one->free_rooms() > 0, one.get() == m_Target, one.get()});
    }
    const auto target = std::find_if(v.places.begin(), v.places.end(), [](const sPlace& place) { return place.on; });
    if(target == v.places.end()) return;
    v.place = target->name;
    v.place_icon = target->icon;
    v.place_rooms = target->rooms;
    v.place_free = target->free;
}

void cScreenDungeon::fill_actions()
{
    auto& v = m_View;
    const auto prisoners = selected();
    const bool one = v.kind != "many";
    const sGirl* girl = v.kind == "girl" ? prisoners.Girls.front() : nullptr;

    v.release_not = v.has_girls && !v.has_customers && !v.place_free ? std::string(v.place) + " is full. Choose another building." : "";
    v.release_tip = !v.release_not.empty() ? v.release_not :
                    !v.has_girls ? "Customers go free, which lowers your evil and the suspicion against you." :
                    !v.has_customers ? "Girls go to the building you have chosen, as long as it has room." :
                    "Girls go to the building you have chosen, as long as it has room. Customers go free, which lowers your evil and the suspicion against you.";
    v.talk_not = g_Game->GetTalkCount() <= 0 ? "You have no talks left this week. You can buy more in your office." : "";
    v.details_not = girl && girl->is_dead() ? "She is dead." : "";
    if(girl && girl->is_dead()) v.talk_not = v.details_not;
    if(girl) {
        v.fight_not = freedom::why_not(*girl);
        v.fight_tip = !v.fight_not.empty() ? std::string(v.fight_not) :
                      "You promise that she is free after " + std::to_string(freedom::WINS) + " wins over other women. Until then she never refuses a fight, "
                      "all she earns is yours, and more people come. You can still break your word.";
    }
    const bool taken = std::any_of(prisoners.Customers.begin(), prisoners.Customers.end(), [](const auto* customer) { return dungeon::guard_takes(*customer); });
    v.hand_over_not = taken ? "" : "The guard takes customers who did not pay, beat your girls or spied on you, but nobody you tortured.";
    v.hand_over_tip = taken ? "It pays " + std::to_string(prison::REWARD) + " gold for each and thinks better of you. It does not take anybody you tortured." : std::string(v.hand_over_not);

    // the permanent ones say what they cost, or why they are not possible
    const int to_brand = int(std::count_if(prisoners.Girls.begin(), prisoners.Girls.end(), [](const sGirl* g) { return !g->is_slave() && !g->is_dead(); }));
    v.brand_label = v.has_girls ? "Brand as slave" : "Sell as slave";
    v.brand_not.clear();
    if(!v.has_customers && to_brand == 0) {
        v.brand_not = v.brand_text = !girl ? "None of them can become a slave." : girl->is_dead() ? "She is dead." : "She is a slave already.";
    } else if(girl) {
        v.brand_text = law::branding_cost_text(*girl, g_Game->dungeon().GetGirlByID(girl->GetID())->m_Reason);
    } else if(!v.has_girls) {
        v.brand_text = std::string(one ? "He is" : "They are") + " sold into slavery for about 160 gold" + (one ? "." : " each.");
    } else {
        v.brand_text = "Branding a free girl is a crime the guard sees at once." + std::string(v.has_customers ? " Customers are sold into slavery." : "");
    }

    v.torture_not.clear();
    v.torture_text = v.has_girls ? "Once per week. Raises obedience and fear, hurts health." : "Once per week. Hurts health; people talk, and the church minds.";
    if(!dungeon::can_torture(prisoners)) {
        v.torture_not = v.torture_text = one ? "Tortured this week already." : "All of them were tortured this week already.";
    }

    std::vector<sGirl*> slaves;
    std::copy_if(prisoners.Girls.rbegin(), prisoners.Girls.rend(), std::back_inserter(slaves), [](const sGirl* g) { return g->is_slave() && !g->is_dead(); });
    v.sell_not.clear();
    if(slaves.empty()) {
        v.sell_not = v.sell_text = "Only slaves can be sold.";
    } else {
        for(auto* slave : slaves) cGirls::UpdateAskPrice(*slave, false);
        int gold = 0;
        for(int price : g_Game->league().transfers().sale_prices(slaves)) gold += price;
        v.sell_text = (slaves.size() > 1 ? std::to_string(slaves.size()) + " slaves bring " : girl ? "She brings " : "One slave brings ") +
                      std::to_string(gold) + " gold and " + (slaves.size() > 1 ? "are" : "is") + " gone for good.";
    }
}

void cScreenDungeon::update_image()
{
    if(m_View.kind != "girl") {
        HideWidget(m_MainImageId, true);
        return;
    }
    place_picture();
    UpdateImage(selected_girl()->m_Tort ? EImageBaseType::TORTURE : EImageBaseType::JAIL);
}

sGirl* cScreenDungeon::get_image_girl() { return selected_girl().get(); }

void cScreenDungeon::set_release_target(cBuilding* building)
{
    m_Target = building;
    m_View.places_open = false;
    refresh();
}

dungeon::sSelection cScreenDungeon::selected() const
{
    return dungeon::select(g_Game->dungeon(), {m_Chosen.begin(), m_Chosen.end()});
}

std::vector<int> cScreenDungeon::shown_ids() const
{
    std::vector<int> ids;
    for(const auto* rows : {&m_View.girls, &m_View.customers}) {
        for(const auto& row : *rows) ids.push_back(row.id);
    }
    return ids;
}

void cScreenDungeon::choose(int id, bool add)
{
    if(!add) m_Chosen = {id};
    else if(!m_Chosen.erase(id)) m_Chosen.insert(id);
    m_Cursor = id;
    refresh();
}

void cScreenDungeon::click_row(const cRmlPage::sAction& action)
{
    const auto ids = shown_ids();
    const auto from = std::find(ids.begin(), ids.end(), m_Cursor);
    const auto to = std::find(ids.begin(), ids.end(), action.number());
    if(action.shift && from != ids.end() && to != ids.end()) {
        m_Chosen.insert(std::min(from, to), std::max(from, to) + 1);
        m_Cursor = action.number();
        refresh();
    } else {
        choose(action.number(), action.ctrl);
    }
}

void cScreenDungeon::select_range(int from, int to)
{
    for(int id = from; id < to; ++id) m_Chosen.insert(id);
    refresh();
}

void cScreenDungeon::step(int direction)
{
    const auto ids = shown_ids();
    if(ids.empty()) return;
    const auto now = std::find(ids.begin(), ids.end(), m_Cursor);
    const int last = int(ids.size()) - 1;
    const int next = now == ids.end() ? (direction > 0 ? 0 : last) : std::clamp(int(now - ids.begin()) + direction, 0, last);
    if(!window_manager().IsShiftHeld()) m_Chosen.clear();
    m_Chosen.insert(ids[next]);
    m_Cursor = ids[next];
    refresh();
    page().ScrollTo("#row-" + std::to_string(m_Cursor));
}

void cScreenDungeon::view_details(int id)
{
    if(id >= 0 && !m_Chosen.count(id)) choose(id);
    const auto girls = selected().Girls;
    if(girls.empty()) return;
    auto& dungeon = g_Game->dungeon();
    if(girls.size() == 1 && girls.front()->is_dead()) {
        push_notice("This is a dead girl. She has ceased to be.", COLOR_WARNING);
        return;
    }
    // the details go through the chosen ones, or through all if only one is chosen
    const sGirl* first = girls.front();
    reset_cycle_list();
    for(int shown : shown_ids()) {
        if(shown >= m_View.num_girls || (girls.size() > 1 && !m_Chosen.count(shown))) continue;
        const auto& girl = dungeon.GetGirl(shown)->m_Girl;
        if(!girl->is_dead()) add_to_cycle_list(girl);
    }
    if(!cycle_to(first)) {
        // the search does not show her
        reset_cycle_list();
        add_to_cycle_list(dungeon.GetGirlByID(first->GetID())->m_Girl);
    }
    push_window("Girl Details");
}

void cScreenDungeon::set_feeding(const dungeon::sSelection& prisoners, bool feed)
{
    dungeon::set_feeding(g_Game->dungeon(), prisoners, feed);
    refresh();
}

void cScreenDungeon::release()
{
    const auto prisoners = selected();
    if(prisoners.empty() || !m_Target) return;
    dungeon::release(g_Game->dungeon(), prisoners, *m_Target);
    done();
}

void cScreenDungeon::hand_over()
{
    dungeon::hand_over(g_Game->dungeon(), selected());
    done();
}

void cScreenDungeon::talk()
{
    const auto girls = selected().Girls;
    if(girls.size() != 1 || g_Game->GetTalkCount() <= 0) return;
    g_Game->TalkToGirl(*girls.front());
}

void cScreenDungeon::enslave()
{
    const std::string who = m_View.kind == "girl" ? std::string(m_View.name) : m_View.kind == "customer" ? "this customer" : "these " + std::string(m_View.name);
    const std::string verb = m_View.has_girls ? "Brand " : "Sell ";
    input_confirm([this]() {
        dungeon::enslave(g_Game->dungeon(), selected());
        done();
    }, verb + who + (m_View.has_girls ? "?" : " into slavery?") + "\n" + std::string(m_View.brand_text), m_View.brand_label, true);
}

void cScreenDungeon::torture()
{
    const std::string who = m_View.kind == "customer" ? "this customer" : m_View.kind == "many" ? "these " + std::string(m_View.name) : std::string(m_View.name);
    input_confirm([this]() {
        dungeon::torture(g_Game->dungeon(), selected());
        const auto girl = selected_girl();
        done();
        // her card shows what it did to her
        if(const int id = girl ? g_Game->dungeon().GetGirlPos(girl.get()) : -1; id >= 0) choose(id);
    }, "Torture " + who + "?\n" + std::string(m_View.torture_text), "Torture", true);
}

void cScreenDungeon::sell()
{
    const std::string who = m_View.kind == "girl" ? std::string(m_View.name) : "these slaves";
    input_confirm([this]() {
        if(dungeon::sell_slaves(g_Game->dungeon(), selected()) > 0) done();
    }, "Sell " + who + "?\n" + std::string(m_View.sell_text), "Sell", true);
}

void cScreenDungeon::fight_for_freedom()
{
    const auto girls = selected().Girls;
    if(girls.size() != 1) return;
    push_message(freedom::promise(g_Game->dungeon(), *girls.front()), COLOR_NEUTRAL);
    done();
}

void cScreenDungeon::buy_potions()
{
    buy_anti_preg_potions(g_Game->dungeon().m_AntiPreg, 10);
    refresh();
}
