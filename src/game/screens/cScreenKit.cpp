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
#include "interface/TableCells.h"
#include "interface/constants.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"

namespace {
    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string gold(int amount) { return std::to_string(amount) + " gold"; }

    /// "decent", and with a star what is no part of the kit but an item of her own
    std::string grade_text(int grade, bool own) { return grade > 0 ? capital(kit::grade_name(grade)) + (own ? " *" : "") : "-"; }

    std::string short_accessory(const sGirl& girl) {
        return girl.m_Gladiator.Kit.Evenings > 0 ? capital(kit::short_text(girl, kit::ACCESSORY)) : "-";
    }

    /// Her place among the girls of the player: the fighters of the arena and who has something of the kit.
    bool belongs_here(const sGirl& girl) {
        return !girl.is_dead() && ((girl.m_Building && girl.m_Building->type() == BuildingType::ARENA) || !girl.m_Gladiator.Kit.empty());
    }

    const char* wish_text(int grade) {
        switch (grade) {
            case kit::DECENT:    return "decent ones for everybody";
            case kit::EXCELLENT: return "excellent ones from an experience of 20, decent ones before";
            case kit::MASTERLY:  return "the best she can use, and masterpieces if there is material";
            default:             return "by hand: you order them here";
        }
    }
}

void cScreenKit::setup_callbacks() {
    SetListBoxSelectionCallback(m_FighterList_id, [this](int id) {
        if (id < 0 || id >= static_cast<int>(m_Fighters.size())) return;
        m_Girl = id;
        update_woman();
        update_offers();
    });
    SetListBoxSelectionCallback(m_OfferList_id, [this](int id) {
        if (id < 0 || id >= static_cast<int>(kit::wares().size())) return;
        m_Ware = id;
        update_piece();
    });
    SetButtonCallback(m_OrderBtn_id, [this]() {
        if (!girl()) return;
        kit::order(*girl(), ware());
        update();
    });
    SetButtonCallback(m_BuyBtn_id, [this]() {
        if (!girl()) return;
        kit::buy(*girl(), ware());
        update();
    });
    SetButtonCallback(m_TakeBtn_id, [this]() {
        if (!girl()) return;
        kit::take(*girl(), ware());
        update();
    });
    SetButtonCallback(m_CancelBtn_id, [this]() {
        if (!girl()) return;
        kit::cancel(*girl(), ware().Slot);
        update();
    });
    SetButtonCallback(m_TakeOffBtn_id, [this]() {
        if (!girl()) return;
        kit::take_off(*girl());
        update();
    });
    SetButtonCallback(m_DrinksBtn_id, [this]() {
        if (!girl()) return;
        input_choice("When does she get a draught?", {"Never", "In the big tournament", "For every fight of the league"}, [this](int choice) {
            if (!girl() || choice < 0 || choice >= kit::NUM_DRINKS) return;
            girl()->m_Gladiator.Kit.Drinks = choice;
            update();
        });
    });
    SetButtonCallback(m_GradeBtn_id, [this]() {
        static const int grades[] = {kit::NO_GRADE, kit::DECENT, kit::EXCELLENT, kit::MASTERLY};
        input_choice("Which weapons and armor does the arena order without asking you?",
                     {"None: I order them myself", "Decent ones", "Excellent ones", "The best"}, [this](int choice) {
            if (choice < 0 || choice > 3) return;
            g_Game->armory().Wishes.Grade = grades[choice];
            update_wishes();
        });
    });
    SetCheckBoxCallback(m_AccessoriesToggle_id, [](bool on) { g_Game->armory().Wishes.Accessories = on; });
    SetCheckBoxCallback(m_SalveToggle_id, [this](bool on) {
        g_Game->armory().Wishes.Salve = on;
        update_store();
    });
    SetCheckBoxCallback(m_BuysToggle_id, [](bool on) { g_Game->armory().Wishes.Buys = on; });
}

sGirl* cScreenKit::girl() const {
    return m_Girl >= 0 && m_Girl < static_cast<int>(m_Fighters.size()) ? m_Fighters[m_Girl] : nullptr;
}

kit::sWare cScreenKit::ware() const { return kit::wares().at(std::clamp<int>(m_Ware, 0, static_cast<int>(kit::wares().size()) - 1)); }

void cScreenKit::init(bool back) {
    Focused();
    const sGirl* before = girl();
    m_Fighters.clear();
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) { if (belongs_here(girl)) m_Fighters.push_back(&girl); });
    }
    // who fights comes first, then the most experienced
    std::stable_sort(m_Fighters.begin(), m_Fighters.end(), [](const sGirl* a, const sGirl* b) {
        if (league::planned(*a) != league::planned(*b)) return league::planned(*a);
        return gladiators::experience(*a) > gladiators::experience(*b);
    });
    const auto found = std::find(m_Fighters.begin(), m_Fighters.end(), before);
    m_Girl = found == m_Fighters.end() ? 0 : static_cast<int>(found - m_Fighters.begin());
    update();
}

void cScreenKit::update() {
    update_store();
    update_fighters();
    update_woman();
    update_offers();
    update_wishes();
}

void cScreenKit::update_store() {
    auto& store = g_Game->armory();
    std::stringstream ss;
    ss << "The workshop makes what you order here before anything it sells, and the brewer of the farm makes the draughts and "
          "the salve. What nobody makes you can buy in the town.\nIn the store: ";
    ss << store.rare() << (store.rare() == 1 ? " rare raw material" : " rare raw materials") << ", "
       << store.stock(kit::DRAUGHT) << (store.stock(kit::DRAUGHT) == 1 ? " draught" : " draughts");
    if (const int wanted = store.wanted(kit::DRAUGHT)) ss << " (" << wanted << " wanted)";
    ss << ", " << store.stock(kit::SALVE) << (store.stock(kit::SALVE) == 1 ? " wound salve" : " wound salves");
    if (const int wanted = store.wanted(kit::SALVE)) ss << " (" << wanted << " wanted)";
    ss << ". A star marks an item of her own.";
    EditTextItem(ss.str(), m_StoreTxt_id);
}

void cScreenKit::update_fighters() {
    ClearListBox(m_FighterList_id);
    for (int i = 0; i < static_cast<int>(m_Fighters.size()); ++i) {
        const sGirl& girl = *m_Fighters[i];
        const auto style = gladiators::style(girl);
        const auto worn = gladiators::gear(girl, style);
        const auto& orders = girl.m_Gladiator.Kit.Orders;
        const int count = static_cast<int>(std::count_if(std::begin(orders), std::end(orders), [](const auto& order) { return order.What > 0; }));
        AddToListBox(m_FighterList_id, i, std::vector<FormattedCellData>{
                mk_text(girl.FullName()), mk_text(capital(gladiators::data(style).Name)),
                mk_num(static_cast<int>(std::lround(gladiators::experience(girl)))),
                mk_num(static_cast<int>(std::lround(gladiators::strength(girl).total()))),
                FormattedCellData{worn.WeaponGrade, grade_text(worn.WeaponGrade, worn.Weapon)},
                FormattedCellData{worn.ArmorGrade, worn.ArmorGrade == kit::SIMPLE && !worn.Armor ? "Lent" : grade_text(worn.ArmorGrade, worn.Armor)},
                mk_text(short_accessory(girl)), FormattedCellData{count, count ? std::to_string(count) : "-"}});
    }
    EditTextItem(m_Fighters.empty() ? std::string("Nobody Lives in an Arena of Yours")
                                    : "Your Fighters (" + std::to_string(m_Fighters.size()) + ")", m_FightersHeading_id);
    if (girl()) SetSelectedItemInList(m_FighterList_id, m_Girl, false);
}

void cScreenKit::update_woman() {
    const sGirl* her = girl();
    DisableWidget(m_TakeOffBtn_id, !her || her->m_Gladiator.Kit.empty());
    DisableWidget(m_DrinksBtn_id, !her);
    if (!her) {
        EditTextItem("", m_WomanHeading_id);
        EditTextItem("Girls who fight need an arena. Give one of its girls the job of a fighter, and she gets her kit here.", m_WomanTxt_id);
        EditTextItem("", m_DrinksTxt_id);
        return;
    }
    const auto& hers = her->m_Gladiator.Kit;
    const auto style = gladiators::style(*her);
    std::stringstream ss;
    const auto strength = gladiators::strength(*her);
    ss << capital(gladiators::with_article(style)) << ". Strength " << std::lround(strength.total()) << ": " << strength.text() << ".\n";
    static const char* places[] = {"Weapon", "Armor", "Accessory"};
    for (int slot = 0; slot < kit::NUM_SLOTS; ++slot) {
        const char* place = slot == kit::WEAPON && gladiators::data(style).Magic ? "Focus" : slot == kit::ARMOR && gladiators::data(style).Magic ? "Robe" : places[slot];
        ss << place << ": " << kit::text(*her, kit::ESlot(slot));
        if (slot == kit::ACCESSORY && hers.Evenings > 0) ss << ", for " << hers.Evenings << " more evenings";
        if (const auto order = kit::order_text(*her, kit::ESlot(slot)); !order.empty()) ss << ". Ordered: " << order;
        ss << ".\n";
    }
    for (int slot = 0; slot < 2; ++slot) {
        const auto& piece = hers.Pieces[slot];
        if (piece.Grade > 0 && piece.Magic != gladiators::data(style).Magic) {
            ss << "She also has " << kit::grade_name(piece.Grade) << (slot == kit::WEAPON ? " arms" : " clothes")
               << " of the other path, which do not help her now. Take them off for somebody else.\n";
            break;
        }
    }
    if (gladiators::experience(*her) < kit::ACCESSORY_FROM) {
        ss << "She needs an experience of " << kit::ACCESSORY_FROM << " for an accessory and a draught.\n";
    }
    EditTextItem(her->FullName(), m_WomanHeading_id);
    EditTextItem(ss.str(), m_WomanTxt_id);
    EditTextItem(capital(kit::draught_name(*her)) + (hers.Drinks == kit::NEVER ? ": never" : hers.Drinks == kit::TOURNAMENT
                 ? ": in the big tournament" : ": for every fight") + ".", m_DrinksTxt_id);
}

void cScreenKit::update_offers() {
    ClearListBox(m_OfferList_id);
    const sGirl* her = girl();
    EditTextItem(her ? "For " + her->FullName() : std::string("What There Is"), m_OfferHeading_id);
    const auto style = her ? gladiators::style(*her) : gladiators::SWORD;
    const auto& wares = kit::wares();
    for (int i = 0; i < static_cast<int>(wares.size()); ++i) {
        const auto what = kit::offer(wares[i], style);
        const int spares = wares[i].Slot == kit::ACCESSORY ? 0
                         : g_Game->armory().spares(wares[i].Slot, gladiators::data(style).Magic, wares[i].What);
        std::string state = "-";
        bool ordered = false;
        if (her) {
            ordered = her->m_Gladiator.Kit.Orders[wares[i].Slot].What == wares[i].What;
            const bool open = kit::why_not(*her, wares[i]).empty();
            const bool young = gladiators::experience(*her) < what.Experience;
            state = ordered ? "Ordered" : open ? "Available" : young ? "Exp. " + std::to_string(what.Experience) : "Has it";
        }
        AddToListBox(m_OfferList_id, i, std::vector<FormattedCellData>{
                mk_text(capital(what.Name)), mk_text(what.Short), mk_num(what.Materials),
                what.Price > 0 ? mk_num(what.Price) : FormattedCellData{0, "-"},
                FormattedCellData{spares, spares ? std::to_string(spares) : "-"}, mk_text(state)},
                ordered ? COLOR_POSITIVE : COLOR_NEUTRAL);
    }
    SetSelectedItemInList(m_OfferList_id, m_Ware, false);
    update_piece();
}

void cScreenKit::update_piece() {
    sGirl* her = girl();
    if (!her) {
        for (int id : {m_OrderBtn_id, m_BuyBtn_id, m_TakeBtn_id, m_CancelBtn_id}) DisableWidget(id);
        EditTextItem("", m_OfferTxt_id);
        return;
    }
    const auto piece = ware();
    const auto style = gladiators::style(*her);
    const auto what = kit::offer(piece, style);
    const std::string why = kit::why_not(*her, piece), no_order = kit::why_no_order(*her, piece);
    const int makers = kit::makers(what.Craft);
    std::stringstream ss;
    ss << capital(what.Name) << ": " << what.Does << ". ";
    if (!no_order.empty()) ss << no_order << " ";
    ss << "\nThe workshop needs " << gold(what.Materials) << " for the materials" << (what.Rare ? ", a rare raw material" : "") << " and a "
       << kit::craft_name(what.Craft) << (makers == 0 ? ", and you have none." : makers == 1 ? "; you have one." : "; you have " + std::to_string(makers) + ".");
    if (what.Price <= 0) ss << " Nobody in the town sells it.";
    if (piece.Slot == kit::ACCESSORY) {
        ss << " It lasts for " << kit::EVENINGS << " evenings of fights";
        if (her->m_Gladiator.Kit.Evenings > 0 && her->m_Gladiator.Kit.Accessory != piece.What) ss << " and replaces the one she has";
        ss << ".";
    }
    EditTextItem(ss.str(), m_OfferTxt_id);
    DisableWidget(m_OrderBtn_id, !no_order.empty());
    DisableWidget(m_BuyBtn_id, !why.empty() || what.Price <= 0 || g_Game->gold().ival() < what.Price);
    DisableWidget(m_TakeBtn_id, !why.empty() || piece.Slot == kit::ACCESSORY ||
                                g_Game->armory().spares(piece.Slot, gladiators::data(style).Magic, piece.What) <= 0);
    DisableWidget(m_CancelBtn_id, her->m_Gladiator.Kit.Orders[piece.Slot].What == 0);
}

void cScreenKit::update_wishes() {
    const auto& wishes = g_Game->armory().Wishes;
    EditTextItem(capital(wish_text(wishes.Grade)) + ".", m_GradeTxt_id);
    SetCheckBox(m_AccessoriesToggle_id, wishes.Accessories);
    SetCheckBox(m_SalveToggle_id, wishes.Salve);
    SetCheckBox(m_BuysToggle_id, wishes.Buys);
}

std::shared_ptr<cInterfaceWindow> screens::cKitScreenBase::create() {
    return std::make_shared<cScreenKit>();
}
