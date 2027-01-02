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

#include "cScreenItemManagement.h"
#include <algorithm>
#include <cstdio>
#include <utility>
#include "IGame.h"
#include "Inventory.h"
#include "TownDemand.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "cGirls.h"
#include "cGirlSheet.h"
#include "cGold.h"
#include "cInventory.h"
#include "cItemCard.h"
#include "cItemTransfer.h"
#include "cShop.h"
#include "character/cPlayer.h"
#include "character/sAttribute.h"
#include "character/sGirl.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

extern bool g_AllTogle;

namespace {
    constexpr const char* DOT = " \xC2\xB7 ";
    constexpr const char* MINUS = "\xE2\x88\x92";
    constexpr int ALL_OF_THEM = Inventory::MAX_ITEM_COUNT;

    struct sGroup {
        const char* label;
        const char* tile;           // the class of its colour
        std::vector<int> types;
    };
    const std::vector<sGroup>& groups() {
        using item = sInventoryItem;
        static const std::vector<sGroup> all{
            {"All", "", {}},
            {"Clothes", "clothes", {item::Dress, item::Underwear, item::Swimsuit, item::Shoes, item::Hat, item::Glasses}},
            {"Jewelry", "jewelry", {item::Ring, item::Necklace, item::Armband}},
            {"Weapons", "weapons", {item::Weapon, item::SmWeapon}},
            {"Armor", "armor", {item::Armor, item::Helmet, item::Shield, item::Combatshoes}},
            {"Consumables", "food", {item::Food, item::Makeup}},
            {"Misc", "misc", {item::Misc}},
        };
        return all;
    }
    int group_of(int type) {
        for(std::size_t i = 1; i < groups().size(); ++i) {
            const auto& types = groups()[i].types;
            if(std::find(types.begin(), types.end(), type) != types.end()) return int(i);
        }
        return int(groups().size()) - 1;
    }

    const char* type_icon(int type) {
        switch(type) {
            case sInventoryItem::Ring:        return "gold";
            case sInventoryItem::Necklace:    return "crown";
            case sInventoryItem::Armband:     return "chain";
            case sInventoryItem::Shoes:
            case sInventoryItem::Combatshoes: return "walk";
            case sInventoryItem::Glasses:     return "eye";
            case sInventoryItem::Food:        return "food";
            case sInventoryItem::Makeup:      return "fame";
            case sInventoryItem::Weapon:
            case sInventoryItem::SmWeapon:    return "gangs";
            case sInventoryItem::Armor:
            case sInventoryItem::Helmet:
            case sInventoryItem::Shield:      return "security";
            case sInventoryItem::Misc:        return "star";
            default:                          return "items";
        }
    }

    bool is_used_up(const sInventoryItem& item) { return item.m_Type == sInventoryItem::Food || item.m_Type == sInventoryItem::Makeup; }

    std::string rarity_color(const sInventoryItem& item) {
        const auto color = window_manager().GetTheme().get_color("ItemRarity" + std::to_string(int(item.m_Rarity)), sColor{242, 236, 228});
        char text[8];
        std::snprintf(text, sizeof text, "#%02x%02x%02x", color.r, color.g, color.b);
        return text;
    }

    /// "+4 Charisma, Cute" and "-10 Obedience": what it does in a few words.
    void describe(const sInventoryItem& item, Rml::String& good, Rml::String& bad) {
        auto add = [](Rml::String& text, const std::string& what) { text += (text.empty() ? "" : ", ") + what; };
        for(const auto& effect : item.m_Effects) {
            if(item.repeats_effect(effect)) continue;
            std::string name;
            switch(effect.m_Affects) {
                case sEffect::Stat:       name = attribute_label(get_all_stats()[effect.m_EffectID]); break;
                case sEffect::Skill:      name = get_all_skills()[effect.m_EffectID].Name; break;
                case sEffect::Enjoy:      name = std::string("joy of ") + get_activity_name(EActivity(effect.m_EffectID)); break;
                case sEffect::Trait:      add(good, (effect.m_Amount == 1 ? "" : "not ") + effect.m_Trait); continue;
                case sEffect::GirlStatus: add(good, (effect.m_Amount >= 1 ? "" : "cures ") + std::string(get_status_name(STATUS(effect.m_EffectID)))); continue;
                case sEffect::Nothing:    continue;
            }
            if(effect.m_Amount == 0) continue;
            add(effect.m_Amount > 0 ? good : bad, (effect.m_Amount > 0 ? "+" : MINUS) + std::to_string(std::abs(effect.m_Amount)) + " " + name);
        }
        if(!good.empty() && !bad.empty()) good += ", ";
    }

    const char* tone_class(ESheetTone tone) {
        switch(tone) {
            case ESheetTone::GOOD:    return "text-good";
            case ESheetTone::WARNING: return "text-warn";
            case ESheetTone::DANGER:  return "text-bad";
            case ESheetTone::BRASS:   return "brass";
            default:                  return "";
        }
    }
    const char* chip_class(ESheetTone tone) {
        switch(tone) {
            case ESheetTone::WARNING: return "warn";
            case ESheetTone::DANGER:  return "bad";
            case ESheetTone::INFO:    return "info";
            case ESheetTone::BRASS:   return "worn";
            default:                  return "";
        }
    }

    int sells_for(const sInventoryItem& item) { return int(g_Game->town_demand().offer(item)); }

    /// What she would have to take off to put it on, or nullptr.
    const sInventoryItem* in_the_way(const sGirl& girl, const sInventoryItem& item) {
        if(is_used_up(item) || item.m_Type == sInventoryItem::Misc || girl.can_equip(&item)) return nullptr;
        for(const auto* worn : girl.inventory().equipped_items()) if(worn->m_Type == item.m_Type) return worn;
        return nullptr;
    }
    bool can_wear(const sInventoryItem& item) { return g_Game->inventory_manager().IsItemEquipable(&item); }
}

bool cScreenItemManagement::s_ShowShop = false;

cScreenItemManagement::cScreenItemManagement() : cRmlScreen("Item Management", "items.rml") {}
cScreenItemManagement::~cScreenItemManagement() = default;

void cScreenItemManagement::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("color", &sRow::color);
        row.RegisterMember("type", &sRow::type);
        row.RegisterMember("icon", &sRow::icon);
        row.RegisterMember("tile", &sRow::tile);
        row.RegisterMember("good", &sRow::good);
        row.RegisterMember("bad", &sRow::bad);
        row.RegisterMember("count", &sRow::count);
        row.RegisterMember("worn", &sRow::worn);
        row.RegisterMember("price", &sRow::price);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("label", &sTab::label);
        tab.RegisterMember("count", &sTab::count);
    }
    model.RegisterArray<std::vector<sTab>>();
    if(auto owner = model.RegisterStruct<sOwner>()) {
        owner.RegisterMember("name", &sOwner::name);
        owner.RegisterMember("place", &sOwner::place);
        owner.RegisterMember("on", &sOwner::on);
    }
    model.RegisterArray<std::vector<sOwner>>();
    if(auto worn = model.RegisterStruct<sWorn>()) {
        worn.RegisterMember("name", &sWorn::name);
        worn.RegisterMember("type", &sWorn::type);
    }
    model.RegisterArray<std::vector<sWorn>>();
    if(auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tone", &sFact::tone);
        fact.RegisterMember("tip", &sFact::tip);
    }
    model.RegisterArray<std::vector<sFact>>();
    if(auto section = model.RegisterStruct<sSection>()) {
        section.RegisterMember("title", &sSection::title);
        section.RegisterMember("text", &sSection::text);
        section.RegisterMember("note", &sSection::note);
        section.RegisterMember("wide", &sSection::wide);
        section.RegisterMember("facts", &sSection::facts);
    }
    model.RegisterArray<std::vector<sSection>>();
    if(auto deed = model.RegisterStruct<sDeed>()) {
        deed.RegisterMember("deed", &sDeed::deed);
        deed.RegisterMember("label", &sDeed::label);
        deed.RegisterMember("icon", &sDeed::icon);
        deed.RegisterMember("key", &sDeed::key);
        deed.RegisterMember("why_not", &sDeed::why_not);
        deed.RegisterMember("primary", &sDeed::primary);
    }
    model.RegisterArray<std::vector<sDeed>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"search", &v.search}, {"sort", &v.sort}, {"nobody", &v.nobody}, {"price_head", &v.price_head},
                              {"girl", &v.girl}, {"girl_place", &v.girl_place}, {"girl_about", &v.girl_about}, {"name", &v.name},
                              {"color", &v.color}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"source", &v.source}, {"group", &v.group}, {"num_chosen", &v.num_chosen}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"down", &v.down}, {"has_girl", &v.has_girl}, {"girls_open", &v.girls_open}, {"dragging", &v.dragging}}) model.Bind(name, value);
    model.Bind("sources", &v.sources);
    model.Bind("groups", &v.groups);
    model.Bind("rows", &v.rows);
    model.Bind("girls", &v.girls);
    model.Bind("worn", &v.worn);
    model.Bind("chips", &v.chips);
    model.Bind("sections", &v.sections);
    model.Bind("deeds", &v.deeds);
}

void cScreenItemManagement::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("source", [this](action a) { show(ESource(a.number())); });
    page().OnAction("group", [this](action a) { m_View.group = a.number(); refresh(); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows the most
        m_View.down = m_View.sort == a.text() ? !m_View.down : a.text() == "count" || a.text() == "price";
        m_View.sort = a.text();
        refresh();
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), true); });
    page().OnAction("all", [this](action) {
        const bool all = m_View.num_chosen == int(m_View.rows.size());
        m_Chosen.clear();
        if(!all) for(const auto& row : m_View.rows) m_Chosen.insert(m_Items[row.id].item);
        refresh();
    });
    page().OnAction("girls", [this](action) { m_View.girls_open = !m_View.girls_open; page().Refresh(); });
    page().OnAction("girl", [this](action a) {
        if(a.number() >= 0 && a.number() < int(m_Girls.size())) choose_girl(m_Girls[a.number()]);
    });
    page().OnAction("step_girl", [this](action a) { step_girl(a.number()); });
    page().OnAction("worn", [this](action a) {
        if(!m_Girl) return;
        const auto worn = m_Girl->inventory().equipped_items();
        if(a.number() < 0 || a.number() >= int(worn.size())) return;
        const auto* item = worn[a.number()];
        m_View.group = 0;
        m_View.search.clear();
        show(HER);
        m_Chosen = {item};
        m_Cursor = item;
        refresh();
        page().ScrollTo(".row.chosen");
    });
    page().OnAction("drag", [this](action a) {
        // what is dragged, or all that are chosen if it is one of them
        if(a.number() >= 0 && a.number() < int(m_Items.size()) && !m_Chosen.count(m_Items[a.number()].item)) {
            m_Chosen = {m_Items[a.number()].item};
            m_Cursor = m_Items[a.number()].item;
        }
        m_View.dragging = true;
        refresh();
    });
    page().OnAction("dragged", [this](action) { m_View.dragging = false; page().Refresh(); });
    page().OnAction("drop", [this](action a) { drop(ESource(a.number())); });
    page().OnAction("act", [this](action a) { act(EDeed(a.number())); });

    on_key(SDLK_ESCAPE, [this]() {
        if(!m_View.girls_open) { go_back(); return; }
        m_View.girls_open = false;
        page().Refresh();
    });
    on_key(SDLK_UP, [this]() { step(-1); });
    on_key(SDLK_DOWN, [this]() { step(1); });
    on_key(SDLK_A, [this]() { step_girl(-1); });
    on_key(SDLK_D, [this]() { step_girl(1); });
    for(auto [key, source] : {std::pair{SDLK_1, YOU}, {SDLK_2, SHOP}, {SDLK_3, HER}}) on_key(key, [this, source = source]() { show(source); });
    for(auto [key, by] : {std::pair{SDLK_R, -1}, {SDLK_F, 1}}) on_key(key, [this, by = by]() {
        m_View.group = std::clamp(m_View.group + by, 0, int(groups().size()) - 1);
        refresh();
    });
    for(auto [key, name] : {std::pair{SDLK_E, "E"}, {SDLK_G, "G"}, {SDLK_B, "B"}, {SDLK_DELETE, "Del"}}) on_key(key, [this, name = name]() { press(name); });
    for(auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() {
        for(const auto& deed : m_View.deeds) if(deed.primary && deed.why_not.empty()) { act(EDeed(deed.deed)); return; }
    });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenItemManagement::init(bool back)
{
    page().Blur();
    m_View.girls_open = m_View.dragging = false;
    if(!back) m_View.search.clear();

    m_Girls.clear();
    m_View.girls.clear();
    for(const auto& building : g_Game->buildings().buildings()) {
        for(int i = 0; i < building->num_girls(); ++i) {
            m_Girls.push_back(building->get_girl(i)->shared_from_this());
            m_View.girls.push_back({m_Girls.back()->FullName(), building->name()});
        }
    }
    for(auto& prisoner : g_Game->dungeon().girls()) {
        m_Girls.push_back(prisoner.m_Girl);
        m_View.girls.push_back({prisoner.m_Girl->FullName(), "Dungeon"});
    }

    auto here = [this](const std::shared_ptr<sGirl>& girl) { return girl && std::find(m_Girls.begin(), m_Girls.end(), girl) != m_Girls.end(); };
    // from the details of a girl
    if(g_AllTogle && here(selected_girl())) {
        m_Girl = selected_girl();
        m_Source = YOU;
    }
    if(!here(m_Girl)) m_Girl = m_Girls.empty() ? nullptr : m_Girls.front();
    if(s_ShowShop) m_Source = SHOP;
    if(!m_Girl && m_Source == HER) m_Source = YOU;
    g_AllTogle = s_ShowShop = false;
    refresh();
}

void cScreenItemManagement::show(ESource source)
{
    if(source == HER && !m_Girl) return;
    if(source != m_Source) {
        m_Source = source;
        m_Chosen.clear();
        m_Cursor = nullptr;
        m_Place = 0;
    }
    refresh();
}

void cScreenItemManagement::choose_girl(const std::shared_ptr<sGirl>& girl)
{
    m_Girl = girl;
    m_View.girls_open = false;
    if(m_Source == HER) {
        m_Chosen.clear();
        m_Cursor = nullptr;
        m_Place = 0;
    }
    refresh();
}

void cScreenItemManagement::refresh()
{
    read_items();
    fill_rows();
    fill_girl();
    fill_card();
    fill_deeds();
    page().Refresh();
}

void cScreenItemManagement::read_items()
{
    m_Items.clear();
    const Inventory& inventory = m_Source == SHOP ? g_Game->shop().GetInventory() : m_Source == HER ? m_Girl->inventory() : g_Game->player().inventory();
    for(const auto& [item, entry] : inventory.all_items()) {
        sItem one;
        one.item = item;
        one.count = entry.count;
        one.worn = m_Source == HER ? entry.equipped : 0;
        one.group = group_of(item->m_Type);
        one.price = m_Source == SHOP ? item->m_Cost : sells_for(*item);
        auto& row = one.row;
        row.id = int(m_Items.size());
        row.name = item->m_Name;
        row.color = rarity_color(*item);
        row.type = item_type_name(item->m_Type);
        row.icon = icon_file(type_icon(item->m_Type));
        row.tile = groups()[one.group].tile;
        describe(*item, row.good, row.bad);
        // the shop has some items without end
        row.count = one.count >= Inventory::MAX_ITEM_COUNT || (m_Source == SHOP && item->m_Infinite) ? "plenty" : std::to_string(one.count);
        if(one.worn > 0) row.worn = one.worn == one.count ? "Worn" : "Worn " + std::to_string(one.worn) + " of " + std::to_string(one.count);
        row.price = std::to_string(one.price);
        m_Items.push_back(std::move(one));
    }
}

void cScreenItemManagement::fill_rows()
{
    auto& v = m_View;
    v.source = m_Source;
    v.sources = {{"Your items", int(g_Game->player().inventory().all_items().size())}, {"Shop", int(g_Game->shop().GetInventory().all_items().size())}};
    if(m_Girl) v.sources.push_back({m_Girl->FirstName() + "'s items", int(m_Girl->inventory().all_items().size())});
    v.price_head = m_Source == SHOP ? "Price" : "Sells for";
    v.groups.clear();
    for(const auto& group : groups()) v.groups.push_back({group.label, 0});

    std::vector<const sItem*> shown;
    const std::string search = lower(v.search);
    for(const auto& one : m_Items) {
        if(!search.empty() && lower(one.row.name + " " + one.row.type + " " + one.row.good + " " + one.row.bad).find(search) == std::string::npos) continue;
        ++v.groups[0].count;
        ++v.groups[one.group].count;
        if(v.group == 0 || v.group == one.group) shown.push_back(&one);
    }
    auto sort_by = [&](auto value) {
        std::stable_sort(shown.begin(), shown.end(), [&](const sItem* a, const sItem* b) { return v.down ? value(*b) < value(*a) : value(*a) < value(*b); });
    };
    if(v.sort == "name") sort_by([](const sItem& one) { return lower(one.row.name); });
    else if(v.sort == "type") sort_by([](const sItem& one) { return one.row.type; });
    else if(v.sort == "count") sort_by([](const sItem& one) { return one.row.count == "plenty" ? ALL_OF_THEM : one.count; });
    else if(v.sort == "price") sort_by([](const sItem& one) { return one.price; });
    // what she wears is above the rest
    if(m_Source == HER && v.sort.empty()) std::stable_partition(shown.begin(), shown.end(), [](const sItem* one) { return one->worn > 0; });

    // only what is shown is chosen; if that is gone, the next one is
    std::set<const sInventoryItem*> still;
    for(const auto* one : shown) if(m_Chosen.count(one->item)) still.insert(one->item);
    const bool lost = !m_Chosen.empty() || !m_Cursor;
    m_Chosen = std::move(still);
    const int last = int(shown.size()) - 1;
    if(m_Chosen.empty() && lost && last >= 0) {
        m_Cursor = shown[std::clamp(m_Place, 0, last)]->item;
        m_Chosen = {m_Cursor};
    }
    if(last < 0) m_Cursor = nullptr;
    v.rows.clear();
    for(const auto* one : shown) {
        if(one->item == m_Cursor) m_Place = int(v.rows.size());
        v.rows.push_back(one->row);
        v.rows.back().chosen = m_Chosen.count(one->item) > 0;
    }
    v.num_chosen = int(m_Chosen.size());
    v.nobody = !v.search.empty() ? "Nothing fits your search." : !m_Items.empty() ? "There is nothing of this kind." :
               m_Source == SHOP ? "The shelves are empty. New goods come every week." : m_Source == HER ? "She has nothing." : "You have no items.";
}

void cScreenItemManagement::fill_girl()
{
    auto& v = m_View;
    v.has_girl = m_Girl != nullptr;
    v.worn.clear();
    for(std::size_t i = 0; i < m_Girls.size(); ++i) {
        v.girls[i].on = m_Girls[i] == m_Girl;
        if(!v.girls[i].on) continue;
        v.girl = v.girls[i].name;
        v.girl_place = v.girls[i].place;
    }
    if(!m_Girl) return;
    for(const auto* worn : m_Girl->inventory().equipped_items()) v.worn.push_back({worn->m_Name, item_type_name(worn->m_Type)});
    v.girl_about = "Happiness " + std::to_string(m_Girl->happiness()) + DOT + "Beauty " + std::to_string(m_Girl->beauty()) + DOT + "Charisma " +
                   std::to_string(m_Girl->charisma());
}

std::vector<const cScreenItemManagement::sItem*> cScreenItemManagement::chosen_items() const
{
    std::vector<const sItem*> items;
    for(const auto& one : m_Items) if(m_Chosen.count(one.item)) items.push_back(&one);
    return items;
}

void cScreenItemManagement::fill_card()
{
    auto& v = m_View;
    v.name.clear();
    v.color = "#f2ece4";
    v.chips.clear();
    v.sections.clear();
    const auto items = chosen_items();
    if(items.empty()) return;
    if(items.size() > 1) {
        v.name = std::to_string(items.size()) + " items";
        int price = 0;
        sSection section;
        for(const auto* one : items) {
            price += one->price;
            section.text += (section.text.empty() ? "" : ", ") + one->item->m_Name;
        }
        section.text += ".";
        section.facts.push_back({m_Source == SHOP ? "Price for one of each" : "One of each sells for", std::to_string(price) + " gold"});
        section.wide = true;
        v.sections.push_back(std::move(section));
        return;
    }

    const auto& one = *items.front();
    sItemCardContext context;
    context.item = one.item;
    context.girl = m_Girl.get();
    context.girl_has_it = context.other_side_takes = m_Source == HER;
    context.count_label = m_Source == HER ? "She has" : m_Source == SHOP ? "In the shop" : "You have";
    context.count_value = one.row.count;
    const auto sheet = build_item_card(context);
    v.name = one.row.name;
    v.color = one.row.color;
    for(const auto& part : sheet.pages.front().sections) {
        for(const auto& chip : part.chips) v.chips.push_back({chip.label, chip_class(chip.tone), chip.tooltip});
        sSection section{part.title, part.text, part.note, part.columns == 1};
        for(const auto& row : part.rows) section.facts.push_back({row.label, row.value, tone_class(row.tone), row.tooltip});
        v.sections.push_back(std::move(section));
    }
    if(m_Girl && one.worn == 0 && v.sections.size() > 1) {
        if(const auto* other = in_the_way(*m_Girl, *one.item)) {
            auto& note = v.sections[1].note;
            note += std::string(note.empty() ? "" : " ") + "She takes off " + other->m_Name + " for it, and loses what that gives her.";
        }
    }
}

void cScreenItemManagement::add_deed(EDeed deed, std::string label, const char* icon, const char* key, std::string why_not)
{
    m_View.deeds.push_back({deed, std::move(label), icon_file(icon), key, std::move(why_not)});
}

void cScreenItemManagement::fill_deeds()
{
    auto& v = m_View;
    v.deeds.clear();
    const auto items = chosen_items();
    if(items.empty()) return;
    const bool one = items.size() == 1;
    const std::string it = one ? "it" : "them";
    const std::string her = m_Girl ? m_Girl->FirstName() : "";
    auto any = [&](auto fits) { return std::any_of(items.begin(), items.end(), [&](const sItem* item) { return fits(*item); }); };
    const bool all_used_up = !any([](const sItem& item) { return !is_used_up(*item.item); });
    int price = 0;
    for(const auto* item : items) price += item->price;
    const std::string gold = DOT + std::to_string(price) + " gold";

    if(m_Source == SHOP) {
        const std::string poor = g_Game->gold().afford(price) ? "" : "You cannot pay for that.";
        add_deed(BUY, "Buy" + gold, "buy", "B", poor);
        if(any([](const sItem& item) { return item.item->m_Infinite || item.count >= 10; })) {
            add_deed(BUY_10, one ? "Buy 10" : "Buy 10 of each", "buy", "", g_Game->gold().afford(price * 10.0) ? "" : "You cannot pay for ten.");
        }
        if(m_Girl) add_deed(GIVE, "Buy for " + her, "give-item", "G", poor);
    } else if(m_Source == YOU) {
        if(m_Girl) {
            if(any([](const sItem& item) { return can_wear(*item.item); })) {
                add_deed(WEAR, all_used_up ? her + " uses " + it : "Put on " + her, all_used_up ? "heal" : "check", "E");
            }
            add_deed(GIVE, "Give to " + her, "give-item", "G");
        }
    } else {
        // a thing that is worn cannot be put on once more, except if she has several
        if(any([](const sItem& item) { return can_wear(*item.item) && item.worn < item.count; })) add_deed(WEAR, all_used_up ? "Use " + it : "Put on", all_used_up ? "heal" : "check", "E");
        if(any([](const sItem& item) { return item.worn > 0; })) add_deed(TAKE_OFF, "Take off", "minus", v.deeds.empty() ? "E" : "");
        add_deed(TAKE_BACK, "Take back", "arrow-left", "B");
    }
    // to sell is never the first thing to do
    if(!v.deeds.empty()) v.deeds.front().primary = true;
    if(m_Source != SHOP) {
        add_deed(SELL, "Sell" + gold, "sell", "Del");
        if(m_Source == YOU && any([](const sItem& item) { return item.count > 10; })) add_deed(SELL_10, "Sell 10", "sell", "");
        if(m_Source == YOU && any([](const sItem& item) { return item.count > 1; })) add_deed(SELL_ALL, "Sell all", "sell", "");
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  What is chosen
// ---------------------------------------------------------------------------------------------------------------------

void cScreenItemManagement::choose(int id, bool add)
{
    if(id < 0 || id >= int(m_Items.size())) return;
    const auto* item = m_Items[id].item;
    if(!add) m_Chosen = {item};
    else if(!m_Chosen.erase(item)) m_Chosen.insert(item);
    m_Cursor = item;
    refresh();
}

void cScreenItemManagement::click_row(const cRmlPage::sAction& action)
{
    const auto& rows = m_View.rows;
    const auto to = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == action.number(); });
    const auto from = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return m_Items[row.id].item == m_Cursor; });
    if(action.shift && from != rows.end() && to != rows.end()) {
        for(auto row = std::min(from, to); row <= std::max(from, to); ++row) m_Chosen.insert(m_Items[row->id].item);
        m_Cursor = m_Items[to->id].item;
        refresh();
    } else {
        choose(action.number(), action.ctrl);
    }
}

void cScreenItemManagement::step(int direction)
{
    const auto& rows = m_View.rows;
    if(rows.empty()) return;
    const int id = rows[std::clamp(m_Place + direction, 0, int(rows.size()) - 1)].id;
    m_Cursor = m_Items[id].item;
    if(!window_manager().IsShiftHeld()) m_Chosen.clear();
    m_Chosen.insert(m_Cursor);
    refresh();
    page().ScrollTo("#row-" + std::to_string(id));
}

void cScreenItemManagement::step_girl(int direction)
{
    if(m_Girls.empty()) return;
    const int number = int(m_Girls.size());
    const int now = int(std::find(m_Girls.begin(), m_Girls.end(), m_Girl) - m_Girls.begin());
    choose_girl(m_Girls[(now + direction + number) % number]);
}

// ---------------------------------------------------------------------------------------------------------------------
//  What can be done
// ---------------------------------------------------------------------------------------------------------------------

void cScreenItemManagement::drop(ESource to)
{
    if(to != m_Source && (to != HER || m_Girl)) move(to, 1);
}

void cScreenItemManagement::press(const char* key)
{
    for(const auto& deed : m_View.deeds) {
        if(deed.key != key || !deed.why_not.empty()) continue;
        act(EDeed(deed.deed));
        return;
    }
}

void cScreenItemManagement::act(EDeed deed)
{
    switch(deed) {
        case WEAR:
            if(m_Source == YOU) {
                move(HER, 1, true);
                return;
            }
            for(const auto* one : chosen_items()) if(can_wear(*one->item) && one->worn < one->count) m_Girl->equip(one->item, true);
            break;
        case TAKE_OFF:
            for(const auto* one : chosen_items()) if(one->worn > 0) m_Girl->unequip(one->item);
            break;
        case GIVE:      move(HER, 1); return;
        case BUY:
        case TAKE_BACK: move(YOU, 1); return;
        case BUY_10:    move(YOU, 10); return;
        case SELL:      move(SHOP, 1); return;
        case SELL_10:   move(SHOP, 10); return;
        case SELL_ALL:  move(SHOP, ALL_OF_THEM); return;
    }
    refresh();
}

std::unique_ptr<item_transfer::IItemHolder> cScreenItemManagement::holder(ESource source) const
{
    if(source == SHOP) return std::make_unique<item_transfer::cShopItems>();
    if(source == HER) return std::make_unique<item_transfer::cGirlItems>(m_Girl);
    return std::make_unique<item_transfer::cPlayerItems>();
}

void cScreenItemManagement::move(ESource to, int number, bool wear)
{
    const auto from_whom = holder(m_Source), to_whom = holder(to);
    for(const auto* one : chosen_items()) {
        const auto result = item_transfer::transfer_items(*from_whom, *to_whom, one->item, number);
        if(result.Limit == item_transfer::eLimit::Space) g_Game->notify(to_whom->full_message(), COLOR_WARNING);
        else if(result.Limit == item_transfer::eLimit::Money) g_Game->notify("You cannot afford that many", COLOR_WARNING);
        if(wear && result.Moved > 0 && can_wear(*one->item)) m_Girl->equip(one->item, true);
    }
    refresh();
}
