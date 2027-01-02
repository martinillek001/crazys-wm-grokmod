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


#include "cScreenKit.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "character/sGirl.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "RmlScreenParts.h"

using namespace screen_parts;

namespace {
    constexpr int GRADES[] = {kit::NO_GRADE, kit::DECENT, kit::EXCELLENT, kit::MASTERLY};

    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    /// Her place among the girls of the player: the fighters of the arena and who has something of the kit.
    bool belongs_here(const sGirl& girl) {
        return !girl.is_dead() && ((girl.m_Building && girl.m_Building->type() == BuildingType::ARENA) || !girl.m_Gladiator.Kit.empty());
    }

    /// "Excellent", "Lent", "None"
    std::string weapon_text(const gladiators::sGear& worn) { return worn.WeaponGrade > 0 ? capital(kit::grade_name(worn.WeaponGrade)) : "None"; }
    std::string armor_text(const gladiators::sGear& worn) {
        if (worn.ArmorGrade == kit::SIMPLE && !worn.Armor) return "Lent";
        return worn.ArmorGrade > 0 ? capital(kit::grade_name(worn.ArmorGrade)) : "None";
    }

    const char* wish_text(int grade) {
        switch (grade) {
            case kit::DECENT:    return "Decent ones for everybody.";
            case kit::EXCELLENT: return "Excellent ones from an experience of 20, decent ones before.";
            case kit::MASTERLY:  return "The best she can use, and masterpieces if there is material.";
            default:             return "You order them here.";
        }
    }
}

cScreenKit::cScreenKit() : cGearScreen("Kit") {}

kit::sWare cScreenKit::ware() const { return kit::wares().at(std::clamp<int>(m_Ware, 0, static_cast<int>(kit::wares().size()) - 1)); }

std::vector<sGirl*> cScreenKit::find_people() const {
    std::vector<sGirl*> people;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) { if (belongs_here(girl)) people.push_back(&girl); });
    }
    // who fights comes first, then the most experienced
    std::stable_sort(people.begin(), people.end(), [](const sGirl* a, const sGirl* b) {
        if (league::planned(*a) != league::planned(*b)) return league::planned(*a);
        return gladiators::experience(*a) > gladiators::experience(*b);
    });
    return people;
}

void cScreenKit::strip() { kit::take_off(*girl()); }
void cScreenKit::cancel(int place) { if (place >= 0 && place < kit::NUM_SLOTS) kit::cancel(*girl(), kit::ESlot(place)); }
void cScreenKit::choose_habit(int habit) { if (habit >= 0 && habit < kit::NUM_DRINKS) girl()->m_Gladiator.Kit.Drinks = habit; }
void cScreenKit::choose_grade(int grade) { if (grade >= 0 && grade < 4) g_Game->armory().Wishes.Grade = GRADES[grade]; }

void cScreenKit::toggle(int index) {
    auto& wishes = g_Game->armory().Wishes;
    bool* all[] = {&wishes.Accessories, &wishes.Salve, &wishes.Buys};
    if (index >= 0 && index < 3) *all[index] = !*all[index];
}

void cScreenKit::run(const std::string& deed) {
    if (deed == "order") kit::order(*girl(), ware());
    else if (deed == "buy") kit::buy(*girl(), ware());
    else if (deed == "take") kit::take(*girl(), ware());
}

void cScreenKit::fill() {
    auto& v = m_View;
    v.title = "The Kit";
    v.value_title = "Her strength.";
    v.has_tip = "Her weapon, her armor and her accessory.";
    v.store_title = "In the store";
    v.has_store = true;
    show_people();
    show_wishes();
    if (const sGirl* her = girl()) {
        show_woman(*her);
        show_wares(*her);
        show_piece(*her);
    }
}

void cScreenKit::show_people() {
    auto& v = m_View;
    for (const sGirl* girl : people()) {
        const auto style = gladiators::style(*girl);
        const auto worn = gladiators::gear(*girl, style);
        const auto& orders = girl->m_Gladiator.Kit.Orders;
        auto row = person(*girl);
        row.kind = capital(gladiators::data(style).Name) + ", exp. " + std::to_string(std::lround(gladiators::experience(*girl)));
        row.has = weapon_text(worn) + " \xC2\xB7 " + armor_text(worn) + " \xC2\xB7 " +
                  (girl->m_Gladiator.Kit.Evenings > 0 ? "Accessory" : "None");
        row.value = std::to_string(std::lround(gladiators::strength(*girl).total()));
        row.orders = static_cast<int>(std::count_if(std::begin(orders), std::end(orders), [](const auto& order) { return order.What > 0; }));
        v.people.push_back(std::move(row));
    }
    v.people_title = "Your fighters (" + std::to_string(people().size()) + ")";
    if (people().empty()) v.nobody = "Girls who fight need an arena. Give one of its girls the job of a fighter, and she gets her kit here.";
}

void cScreenKit::show_woman(const sGirl& her) {
    auto& v = m_View;
    const auto& hers = her.m_Gladiator.Kit;
    const auto style = gladiators::style(her);
    const auto strength = gladiators::strength(her);
    const bool magic = gladiators::data(style).Magic;
    v.strength = capital(gladiators::with_article(style)) + ". Strength " + std::to_string(std::lround(strength.total())) + ": " + strength.text() + ".";
    v.strip = "Take off";
    v.strip_tip = "Her weapon and armor go to the store of the arena for another fighter, and her orders are cancelled.";
    v.can_strip = !hers.empty();

    const auto worn = gladiators::gear(her, style);
    const char* labels[] = {magic ? "Focus" : "Weapon", magic ? "Robe" : "Armor", "Accessory"};
    for (int slot = 0; slot < kit::NUM_SLOTS; ++slot) {
        sPlace place;
        place.id = slot;
        place.label = labels[slot];
        place.what = capital(kit::text(her, kit::ESlot(slot)));
        if (slot == kit::ACCESSORY && hers.Evenings > 0) place.note = "For " + count(hers.Evenings, "more evening", "more evenings");
        if ((slot == kit::WEAPON && worn.Weapon) || (slot == kit::ARMOR && worn.Armor)) place.note = "An item of her own";
        place.order = kit::order_text(her, kit::ESlot(slot));
        v.places.push_back(std::move(place));
    }
    for (int slot = 0; slot < 2; ++slot) {
        const auto& piece = hers.Pieces[slot];
        if (piece.Grade > 0 && piece.Magic != magic) {
            v.notes.push_back({std::string("She also has ") + kit::grade_name(piece.Grade) + (slot == kit::WEAPON ? " arms" : " clothes") +
                               " of the other path, which do not help her now. Take them off for somebody else.", "text-warn"});
            break;
        }
    }
    if (gladiators::experience(her) < kit::ACCESSORY_FROM) {
        v.notes.push_back({"She needs an experience of " + std::to_string(kit::ACCESSORY_FROM) + " for an accessory and a draught.", "text-warn"});
    }
    v.habit_title = capital(kit::draught_name(her));
    v.habit_tip = "A draught makes her 4 stronger for an evening. In the big tournament it nearly always pays, in the league only if your brewer makes it.";
    v.habits = {{"Never", "She fights without it.", hers.Drinks == kit::NEVER},
                {"Tournament", "Only in the week of the big tournament.", hers.Drinks == kit::TOURNAMENT},
                {"Every fight", "For every fight of the league, too.", hers.Drinks == kit::ALWAYS}};
}

void cScreenKit::show_wares(const sGirl& her) {
    const auto style = gladiators::style(her);
    const auto& wares = kit::wares();
    for (int i = 0; i < static_cast<int>(wares.size()); ++i) {
        const auto what = kit::offer(wares[i], style);
        const int spares = wares[i].Slot == kit::ACCESSORY ? 0
                         : g_Game->armory().spares(wares[i].Slot, gladiators::data(style).Magic, wares[i].What);
        const bool open = kit::why_not(her, wares[i]).empty();
        const bool young = gladiators::experience(her) < what.Experience;
        sWares row;
        row.id = i;
        row.name = capital(what.Name);
        row.does = what.Short;
        row.workshop = gold_text(what.Materials);
        row.town = what.Price > 0 ? gold_text(what.Price) : "-";
        row.store = spares ? std::to_string(spares) : "-";
        row.on = her.m_Gladiator.Kit.Orders[wares[i].Slot].What == wares[i].What;
        row.off = !open && !row.on;
        row.state = row.on ? "Ordered" : open ? "Available" : young ? "Exp. " + std::to_string(what.Experience) : "Has it";
        row.chosen = i == m_Ware;
        m_View.wares.push_back(std::move(row));
    }
}

void cScreenKit::show_piece(const sGirl& her) {
    auto& v = m_View;
    const auto piece = ware();
    const auto style = gladiators::style(her);
    const auto what = kit::offer(piece, style);
    const std::string why = kit::why_not(her, piece), no_order = kit::why_no_order(her, piece);
    const int makers = kit::makers(what.Craft);
    std::stringstream ss;
    ss << capital(what.Does) << ". The workshop needs " << gold_text(what.Materials) << " gold for the materials" << (what.Rare ? ", a rare raw material" : "") << " and a "
       << kit::craft_name(what.Craft) << (makers == 0 ? ", and you have none." : makers == 1 ? "; you have one." : "; you have " + std::to_string(makers) + ".");
    if (what.Price <= 0) ss << " Nobody in the town sells it.";
    if (piece.Slot == kit::ACCESSORY) {
        ss << " It lasts for " << kit::EVENINGS << " evenings of fights";
        if (her.m_Gladiator.Kit.Evenings > 0 && her.m_Gladiator.Kit.Accessory != piece.What) ss << " and replaces the one she has";
        ss << ".";
    }
    v.ware = capital(what.Name);
    v.about = ss.str();
    if (!no_order.empty()) v.ware_notes.push_back({no_order, her.m_Gladiator.Kit.Orders[piece.Slot].What == piece.What ? "text-good" : "text-warn"});

    const std::string no_gold = what.Price <= 0 ? "Nobody in the town sells it." : g_Game->gold().ival() < what.Price ? "You do not have so much gold." : "";
    const bool spare = piece.Slot != kit::ACCESSORY && g_Game->armory().spares(piece.Slot, gladiators::data(style).Magic, piece.What) > 0;
    v.deeds = {{"order", "Order", "The workshop makes it for her before anything it sells. The materials are paid when it is finished.", no_order, true},
               {"buy", what.Price > 0 ? "Buy for " + gold_text(what.Price) : "Buy", "She has it at once, for the full price in the town.", why.empty() ? no_gold : why, false},
               {"take", "From the store", "She gets a piece that nobody uses.", why.empty() ? (spare ? "" : "There is none in the store.") : why, false}};
}

void cScreenKit::show_wishes() {
    auto& v = m_View;
    auto& store = g_Game->armory();
    const auto& wishes = store.Wishes;
    const auto stock = [&](kit::EPreparation what) {
        const int wanted = store.wanted(what);
        return std::to_string(store.stock(what)) + (wanted ? " (" + std::to_string(wanted) + " wanted)" : "");
    };
    v.facts = {{"Rare material", std::to_string(store.rare()), "A masterpiece needs one: from the catacombs, a beast or the tournament of the merchants."},
               {"Draughts", stock(kit::DRAUGHT), "The brewer of the farm makes them."},
               {"Wound salves", stock(kit::SALVE), "The brewer of the farm makes them."}};
    v.store_note = "The workshop makes what you order here before anything it sells. What nobody makes you can buy in the town.";
    v.wishes_title = "For all, without asking you";
    v.grade_title = "Weapons and armor";
    static const char* labels[] = {"None", "Decent", "Excellent", "The best"};
    for (int i = 0; i < 4; ++i) v.grades.push_back({labels[i], wish_text(GRADES[i]), wishes.Grade == GRADES[i]});
    v.grade_note = wish_text(wishes.Grade);
    v.switches = {{"Keep up the accessories", "Who has none gets the one of her style, and one that wears out is ordered again.", wishes.Accessories},
                  {"Keep a wound salve and use it", "With it a wound costs a fighter one week instead of two.", wishes.Salve},
                  {"Buy in the town", "At the end of the week, what is ordered and nobody of yours makes. Masterpieces are not for sale.", wishes.Buys}};
}
