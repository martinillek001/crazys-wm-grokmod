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


#include "ArenaKit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <tinyxml2.h>
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "IGame.h"
#include "League.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace kit {
using gladiators::EStyle;
namespace {
    struct sNames {
        const char *Weapon, *Armor, *Guard;
        JOBS GuardCraft;
    };
    const std::array<sNames, gladiators::NUM_STYLES> NAMES = {{
        {"sword",           "light armor",      "piercing rune blade", JOB_BLACKSMITH},
        {"mace",            "suit of plates",   "beast skin lining",                  JOB_COBBLER},
        {"trident and net", "leather armor",    "bell sinkers",        JOB_JEWELER},
        {"axe",             "coat of furs",     "war paint",                                    JOB_BREWER},
        {"sceptre",         "red robe",         "lava crystal",                                 JOB_JEWELER},
        {"staff",           "winter cloak",     "winter robe",                                  JOB_TAILOR},
        {"circle",          "cloak of runes",   "forged circle",                                JOB_BLACKSMITH},
        {"mirror",          "veil",             "mirror veil",                                  JOB_TAILOR},
    }};

    struct sCosts { int Price, Materials, Work; };
    constexpr sCosts GRADES[NUM_GRADES] = {{}, {}, {400, 120, 35}, {800, 240, 70}, {2500, 750, 180}};
    constexpr sCosts ACCESSORIES[NUM_ACCESSORIES] = {{}, {300, 90, 25}, {400, 120, 35}, {900, 270, 80}, {400, 120, 35}, {400, 120, 35}};
    constexpr sCosts PREPARATIONS[NUM_PREPARATIONS] = {{100, 30, 8}, {250, 75, 20}};

    constexpr double PAY_PER_POINT = 1.4;       ///< as for the outfits (Outfits.h)
    constexpr int MOST_PAY = 100;               ///< a shift
    constexpr double LUCK = 5, LUCK_OF_CRAFTING = 0.28;     ///< percent, that a decent piece comes out excellent
    constexpr double IN_THE_ACCOUNTS = 0.75;    ///< of the price in the town, as for the outfits
    constexpr int WOUNDS_FOR_ONE_SALVE = 8;     ///< one salve for so many fighters is kept

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }
    cArmory& armory() { return g_Game->armory(); }
    bool magic(EStyle style) { return gladiators::data(style).Magic; }
    bool valid(sWare ware) { return ware.What > 0 && ware.What < (ware.Slot == ACCESSORY ? int(NUM_ACCESSORIES) : int(NUM_GRADES)); }

    /// The girls of the player in his buildings.
    template<class F> void visit_girls(F function) {
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (!girl.is_dead()) function(girl); });
        }
    }

    /// She does it, or goes back to it after a rest.
    bool works(const sGirl& girl, JOBS job) { return stamina::planned(girl, false) == job || stamina::planned(girl, true) == job; }

    /// Whether the player wants her to fight, for the league or against beasts.
    bool fights(const sGirl& girl) {
        return league::planned(girl) || (girl.m_Building && girl.m_Building->type() == BuildingType::ARENA && works(girl, JOB_FIGHTBEASTS));
    }

    bool wants_draught(const sGirl& girl) {
        const int drinks = girl.m_Gladiator.Kit.Drinks;
        return (drinks == ALWAYS || (drinks == TOURNAMENT && g_Game->league().cup_week())) && league::planned(girl) &&
               !gladiators::wounded(girl) && gladiators::experience(girl) >= ACCESSORY_FROM &&
               !(g_Game->league().cup_week() && !g_Game->league().in_cup(girl));
    }

    /// She has it now, whatever she had before.
    void put_on(sGirl& girl, sWare ware) {
        auto& hers = girl.m_Gladiator.Kit;
        const EStyle style = gladiators::style(girl);
        if (ware.Slot == ACCESSORY) {
            hers.Accessory = ware.What;
            hers.AccessoryStyle = ware.What == GUARD ? int(style) : int(gladiators::NO_STYLE);
            hers.Evenings = EVENINGS;
            return;
        }
        auto& piece = hers.Pieces[ware.Slot];
        if (piece.Grade > 0 && piece.Magic == magic(style) && piece.Grade >= ware.What) {
            armory().store(ware.Slot, magic(style), ware.What);
            return;
        }
        if (piece.Grade > 0) armory().store(ware.Slot, piece.Magic, piece.Grade);
        piece = {ware.What, magic(style)};
    }

    /// She has it from the town or the store and does not need what she ordered, unless that is better.
    void receive(sGirl& girl, sWare ware) {
        if (const int ordered = girl.m_Gladiator.Kit.Orders[ware.Slot].What; ware.Slot == ACCESSORY || ordered <= ware.What) {
            cancel(girl, ware.Slot);
        }
        put_on(girl, ware);
    }

    /// What she needs for the wishes of the player, or nothing.
    int wished_grade(const sGirl& girl, ESlot slot) {
        const double known = gladiators::experience(girl);
        const auto style = gladiators::style(girl);
        const auto worn = gladiators::gear(girl, style);
        const int has = slot == WEAPON ? worn.WeaponGrade : worn.ArmorGrade;
        int wish = std::min<int>(armory().Wishes.Grade, known >= gladiators::MASTER_FROM ? MASTERLY : known >= ACCESSORY_FROM ? EXCELLENT : DECENT);
        if (wish == MASTERLY && armory().rare() == 0 && armory().spares(slot, magic(style), MASTERLY) == 0) wish = EXCELLENT;
        return wish > has && wish >= DECENT ? wish : NO_GRADE;
    }

    std::string named(const std::string& name, int points) { return name + " (+" + std::to_string(points) + ")"; }
}

const char* grade_name(int grade) {
    static const char* names[] = {"no", "simple", "decent", "excellent", "masterly"};
    return names[std::clamp<int>(grade, NO_GRADE, MASTERLY)];
}

std::string craft_name(JOBS craft) {
    switch (craft) {
        case JOB_BLACKSMITH: return "blacksmith";
        case JOB_COBBLER:    return "cobbler";
        case JOB_JEWELER:    return "jeweler";
        case JOB_TAILOR:     return "tailor";
        case JOB_BREWER:     return "brewer";
        default:             return "craftswoman";
    }
}

const std::vector<sWare>& wares() {
    static const std::vector<sWare> all = {
        {WEAPON, DECENT}, {WEAPON, EXCELLENT}, {WEAPON, MASTERLY}, {ARMOR, DECENT}, {ARMOR, EXCELLENT}, {ARMOR, MASTERLY},
        {ACCESSORY, GUARD}, {ACCESSORY, GRIP}, {ACCESSORY, TALISMAN}, {ACCESSORY, PADDING}, {ACCESSORY, CLOAK}};
    return all;
}

sOffer offer(sWare ware, EStyle style) {
    sOffer result;
    if (!valid(ware)) return result;
    const auto& names = NAMES.at(std::max<int>(0, style));
    sCosts costs = ware.Slot == ACCESSORY ? ACCESSORIES[ware.What] : GRADES[ware.What];
    if (ware.Slot != ACCESSORY) {
        const bool weapon = ware.Slot == WEAPON;
        result.Name = std::string(grade_name(ware.What)) + " " + (weapon ? names.Weapon : names.Armor);
        result.Does = "+" + std::to_string(POINTS[ware.What]) + " strength";
        result.Craft = !magic(style) ? JOB_BLACKSMITH : weapon ? JOB_MAKEITEM : JOB_TAILOR;
        result.Rare = ware.What == MASTERLY;
        if (result.Rare) {
            costs.Price = 0;
            result.Experience = gladiators::MASTER_FROM;
        }
    } else {
        result.Experience = ACCESSORY_FROM;
        switch (ware.What) {
            case GUARD:
                result.Name = names.Guard;
                result.Does = "no style is bad for her any more";
                result.Short = "no bad match";
                result.Craft = names.GuardCraft;
                if (style == gladiators::ICE) costs = {costs.Price / 2, costs.Materials / 2, costs.Work / 2};    // she has the fewest weak points
                break;
            case GRIP:
                result.Name = magic(style) ? "focus made to measure" : "grip made to measure";
                result.Does = "+" + std::to_string(GRIP_POINTS) + " strength";
                result.Craft = JOB_MAKEITEM;
                break;
            case TALISMAN:
                result.Name = "talisman of the second breath";
                result.Does = std::to_string(std::lround(100 * SECOND_BREATH)) + " % of the lost fights are fought again";
                result.Short = "a second chance";
                result.Craft = JOB_JEWELER;
                result.Rare = true;
                break;
            case PADDING:
                result.Name = "leather padding";
                result.Does = "half the risk of a wound, half the bruises";
                result.Short = "fewer wounds";
                result.Craft = JOB_COBBLER;
                break;
            default:
                result.Name = "festive cloak";
                result.Does = "a free woman she beats joins you, " + std::to_string(CLOAK_PERCENT) + " % more often";
                result.Short = "more women join";
                result.Craft = JOB_TAILOR;
        }
    }
    if (result.Short.empty()) result.Short = result.Does;
    result.Price = costs.Price;
    result.Materials = costs.Materials;
    result.Work = costs.Work;
    return result;
}

sOffer offer(EPreparation what) {
    sOffer result;
    const auto& costs = PREPARATIONS[what];
    result.Name = what == SALVE ? "wound salve" : "draught";
    result.Does = what == SALVE ? "a wound costs one week instead of two"
                                : "+" + std::to_string(DRAUGHT_POINTS) + " strength for an evening";
    result.Craft = JOB_BREWER;
    result.Price = costs.Price;
    result.Materials = costs.Materials;
    result.Work = costs.Work;
    result.Experience = ACCESSORY_FROM;
    return result;
}

int makers(JOBS craft) {
    int count = 0;
    visit_girls([&](const sGirl& girl) { count += works(girl, craft); });
    return count;
}

// ---------------------------------------------------------------------------------------------------------------------
//  What she has
// ---------------------------------------------------------------------------------------------------------------------
int grade(const sGirl& girl, ESlot slot, EStyle style) {
    const auto& piece = girl.m_Gladiator.Kit.Pieces[slot == ARMOR ? 1 : 0];
    if (piece.Grade <= 0) return NO_GRADE;
    // who has two styles has it made for both of them
    const EStyle second = gladiators::second_style(girl);
    const bool both = second != gladiators::NO_STYLE && (style == second || style == gladiators::style(girl));
    if (piece.Magic != magic(style) && !(both && magic(second) != magic(gladiators::style(girl)))) return NO_GRADE;
    return gladiators::experience(girl) >= gladiators::MASTER_FROM ? piece.Grade : std::min<int>(piece.Grade, EXCELLENT);
}

bool wears_armor(const sGirl& girl) {
    return girl.m_Gladiator.Kit.Pieces[1].Grade > 0 && grade(girl, ARMOR, gladiators::style(girl)) > 0;
}

bool has(const sGirl& girl, EAccessory accessory) {
    const auto& hers = girl.m_Gladiator.Kit;
    return hers.Accessory == accessory && hers.Evenings > 0 && gladiators::experience(girl) >= ACCESSORY_FROM &&
           (accessory != GUARD || hers.AccessoryStyle == gladiators::style(girl));
}

bool guards(const sGirl& girl, EStyle style) {
    const auto& hers = girl.m_Gladiator.Kit;
    return hers.Accessory == GUARD && hers.AccessoryStyle == style && hers.Evenings > 0 && gladiators::experience(girl) >= ACCESSORY_FROM;
}

bool drinks(const sGirl& girl) {
    const auto& hers = girl.m_Gladiator.Kit;
    if (hers.DrinkWeek == this_week()) return true;
    if (hers.Drinks == NEVER || armory().handed_out() || !wants_draught(girl)) return false;
    // before the week begins: whether there is one for her, in the order in which they are handed out
    int left = armory().stock(DRAUGHT);
    bool gets = false;
    visit_girls([&](const sGirl& other) {
        if (left <= 0 || !wants_draught(other)) return;
        --left;
        gets = gets || &other == &girl;
    });
    return gets;
}

std::string text(const sGirl& girl, ESlot slot) {
    const EStyle style = gladiators::style(girl);
    if (slot == ACCESSORY) {
        const auto& hers = girl.m_Gladiator.Kit;
        if (hers.Accessory == NO_ACCESSORY || hers.Evenings <= 0) return "nothing";
        const bool other_style = hers.Accessory == GUARD && hers.AccessoryStyle != style;
        return offer({ACCESSORY, hers.Accessory}, other_style ? EStyle(hers.AccessoryStyle) : style).Name +
               (other_style ? " (for another style)" : "");
    }
    const auto worn = gladiators::gear(girl, style);
    const int points = slot == WEAPON ? worn.WeaponPoints : worn.ArmorPoints;
    const int level = slot == WEAPON ? worn.WeaponGrade : worn.ArmorGrade;
    const auto* item = slot == WEAPON ? worn.Weapon : worn.Armor;
    if (item) return named(item->m_Name, points);
    if (points <= 0) return "nothing";
    if (level <= SIMPLE) return named("armor of the arena", points);
    return named(offer({slot, level}, style).Name, points);
}

std::string short_text(const sGirl& girl, ESlot slot) {
    if (slot == ACCESSORY) {
        const auto& hers = girl.m_Gladiator.Kit;
        // the one of her style has another name for each style
        if (hers.Evenings > 0 && hers.Accessory == GUARD) return text(girl, ACCESSORY);
        static const char* names[NUM_ACCESSORIES] = {"none", "", "grip", "talisman", "padding", "cloak"};
        return names[hers.Evenings > 0 ? std::clamp<int>(hers.Accessory, NO_ACCESSORY, NUM_ACCESSORIES - 1) : int(NO_ACCESSORY)];
    }
    const auto worn = gladiators::gear(girl, gladiators::style(girl));
    const int grade = slot == WEAPON ? worn.WeaponGrade : worn.ArmorGrade;
    if (grade == NO_GRADE) return "none";
    return std::string(grade_name(grade)) + ", +" + std::to_string(slot == WEAPON ? worn.WeaponPoints : worn.ArmorPoints);
}

std::string order_text(const sGirl& girl, ESlot slot) {
    const auto& order = girl.m_Gladiator.Kit.Orders[slot];
    if (order.What == 0) return "";
    const auto what = offer({slot, order.What}, gladiators::style(girl));
    return what.Name + (order.Done > 0 ? ", " + std::to_string(100 * order.Done / std::max(1, what.Work)) + " % done" : "");
}

const char* drinks_text(int drinks) {
    static const char* texts[] = {"never", "in the tournament", "always"};
    return texts[std::clamp<int>(drinks, NEVER, ALWAYS)];
}

std::string draught_name(const sGirl& girl) {
    return magic(gladiators::style(girl)) ? "draught of mana" : "strengthening brew";
}

// ---------------------------------------------------------------------------------------------------------------------
//  Orders
// ---------------------------------------------------------------------------------------------------------------------
std::string why_not(const sGirl& girl, sWare ware) {
    const EStyle style = gladiators::style(girl);
    const auto what = offer(ware, style);
    if (gladiators::experience(girl) < what.Experience) {
        return "She needs an experience of " + std::to_string(what.Experience) + " for it.";
    }
    if (ware.Slot == ACCESSORY) {
        if (has(girl, EAccessory(ware.What)) && girl.m_Gladiator.Kit.Evenings > RENEW) return "She has it.";
        return "";
    }
    const auto worn = gladiators::gear(girl, style);
    if ((ware.Slot == WEAPON ? worn.WeaponGrade : worn.ArmorGrade) >= ware.What) return "What she has is as good.";
    return "";
}

std::string why_no_order(const sGirl& girl, sWare ware) {
    if (girl.m_Gladiator.Kit.Orders[ware.Slot].What == ware.What) return "It is ordered.";
    if (const std::string why = why_not(girl, ware); !why.empty()) return why;
    if (offer(ware, gladiators::style(girl)).Rare && armory().rare() <= 0) {
        return "The workshop needs a rare raw material for it: from the catacombs, a beast or the tournament of the merchants.";
    }
    return "";
}

void order(sGirl& girl, sWare ware) {
    if (!valid(ware) || !why_no_order(girl, ware).empty()) return;
    auto& order = girl.m_Gladiator.Kit.Orders[ware.Slot];
    const int done = order.What ? order.Done : 0;
    cancel(girl, ware.Slot);
    const auto what = offer(ware, gladiators::style(girl));
    if (what.Rare) armory().add_rare(-1);       // it is put aside
    // the work goes on in the new piece
    order = {ware.What, ware.Slot == ACCESSORY ? 0 : std::min(done, what.Work)};
}

void cancel(sGirl& girl, ESlot slot) {
    auto& order = girl.m_Gladiator.Kit.Orders[slot];
    if (order.What > 0 && offer({slot, order.What}, gladiators::style(girl)).Rare) armory().add_rare(1);
    order = {};
}

bool buy(sGirl& girl, sWare ware) {
    if (!valid(ware) || !why_not(girl, ware).empty()) return false;
    const int price = offer(ware, gladiators::style(girl)).Price;
    if (price <= 0 || !g_Game->gold().afford(price) || !g_Game->gold().item_cost(price)) return false;
    receive(girl, ware);
    return true;
}

bool take(sGirl& girl, sWare ware) {
    if (ware.Slot == ACCESSORY || !valid(ware) || !why_not(girl, ware).empty()) return false;
    if (!armory().take(ware.Slot, magic(gladiators::style(girl)), ware.What)) return false;
    receive(girl, ware);
    return true;
}

void take_off(sGirl& girl) {
    for (const ESlot slot : {WEAPON, ARMOR}) {
        auto& piece = girl.m_Gladiator.Kit.Pieces[slot];
        if (piece.Grade > 0) armory().store(slot, piece.Magic, piece.Grade);
        piece = {};
    }
    for (int slot = 0; slot < NUM_SLOTS; ++slot) cancel(girl, ESlot(slot));
}

namespace {
    struct sOpenOrder { sGirl* Girl; ESlot Slot; };

    /// What is begun first, then the most experienced fighter.
    std::vector<sOpenOrder> open_orders(JOBS craft) {
        std::vector<sOpenOrder> result;
        visit_girls([&](sGirl& girl) {
            for (int slot = 0; slot < NUM_SLOTS; ++slot) {
                const int what = girl.m_Gladiator.Kit.Orders[slot].What;
                if (what > 0 && offer({ESlot(slot), what}, gladiators::style(girl)).Craft == craft) result.push_back({&girl, ESlot(slot)});
            }
        });
        auto begun = [](const sOpenOrder& order) { return order.Girl->m_Gladiator.Kit.Orders[order.Slot].Done > 0; };
        std::stable_sort(result.begin(), result.end(), [&](const sOpenOrder& a, const sOpenOrder& b) {
            if (begun(a) != begun(b)) return begun(a);
            return gladiators::experience(*a.Girl) > gladiators::experience(*b.Girl);
        });
        return result;
    }
}

int orders(JOBS craft) {
    int count = static_cast<int>(open_orders(craft).size());
    if (craft == JOB_BREWER) {
        for (const EPreparation what : {DRAUGHT, SALVE}) count += std::max(0, armory().wanted(what) - armory().stock(what));
    }
    return count;
}

sWorked work(cBuilding& workshop, const sGirl& maker, JOBS craft, int& points) {
    sWorked result;
    int used = 0;
    double worth = 0;
    // false when the gold for the materials is missing
    auto progress = [&](int& done, const sOffer& what) {
        const int now = std::clamp(what.Work - done, 0, points);
        if (done + now >= what.Work && !g_Game->gold().consumable_cost(what.Materials)) return false;
        done += now;
        points -= now;
        used += now;
        if (done < what.Work) return false;
        result.Cost += what.Materials;
        worth += IN_THE_ACCOUNTS * (what.Price > 0 ? what.Price : GRADES[MASTERLY].Price);
        ++result.Pieces;
        return true;
    };
    for (const auto& [girl, slot] : open_orders(craft)) {
        if (points <= 0) break;
        auto& order = girl->m_Gladiator.Kit.Orders[slot];
        const auto style = gladiators::style(*girl);
        auto what = offer({slot, order.What}, style);
        if (!progress(order.Done, what)) continue;
        sWare made = {slot, order.What};
        order = {};
        std::string praise;
        if (slot != ACCESSORY && made.What == DECENT && g_Dice.randomd(100) < LUCK + LUCK_OF_CRAFTING * maker.crafting()) {
            made.What = EXCELLENT;
            what = offer(made, style);
            praise = ", better than ordered";
        }
        put_on(*girl, made);
        result.Text += "\n" + what.Name + " for " + girl->FullName() + praise;
    }
    if (craft == JOB_BREWER) {
        for (const EPreparation kind : {SALVE, DRAUGHT}) {
            int made = 0;
            const auto what = offer(kind);
            while (points > 0 && armory().stock(kind) < armory().wanted(kind) && progress(armory().begun(kind), what)) {
                armory().begun(kind) = 0;
                armory().add_stock(kind, 1);
                ++made;
            }
            if (made > 0) result.Text += "\n" + std::to_string(made) + " " + what.Name + (made == 1 ? "" : "s") + " for the arena";
        }
    }
    result.Pay = std::min(static_cast<int>(std::lround(used * PAY_PER_POINT)), MOST_PAY);
    workshop.m_CraftCost += result.Cost;
    workshop.m_KitMade += result.Pieces;
    workshop.m_KitWorth += static_cast<int>(std::lround(worth));
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The store
// ---------------------------------------------------------------------------------------------------------------------
void cArmory::reset() { *this = cArmory{}; }

void cArmory::store(ESlot slot, bool magic, int grade) {
    if (slot != ACCESSORY && grade > NO_GRADE && grade < NUM_GRADES) ++m_Spares[slot][magic][grade];
}

bool cArmory::take(ESlot slot, bool magic, int grade) {
    if (slot == ACCESSORY || grade <= NO_GRADE || grade >= NUM_GRADES || m_Spares[slot][magic][grade] <= 0) return false;
    --m_Spares[slot][magic][grade];
    return true;
}

int cArmory::wanted(EPreparation what) const {
    int count = 0;
    if (what == DRAUGHT) {
        auto& league = g_Game->league();
        const int round = handed_out() ? league.round() % league::SEASON_WEEKS + 1 : league.round();
        visit_girls([&](const sGirl& girl) {
            const int drinks = girl.m_Gladiator.Kit.Drinks;
            if (drinks == NEVER || !league::planned(girl) || gladiators::experience(girl) < ACCESSORY_FROM) return;
            // for the tournament they are made in the two weeks before it, when nobody knows yet who takes part
            count += drinks == ALWAYS || round == league::ROUNDS || (round > league::ROUNDS && (handed_out() || league.in_cup(girl)));
        });
        return count;
    }
    if (!Wishes.Salve) return 0;
    visit_girls([&](const sGirl& girl) { count += fights(girl) && gladiators::experience(girl) >= ACCESSORY_FROM; });
    return (count + WOUNDS_FOR_ONE_SALVE - 1) / WOUNDS_FOR_ONE_SALVE;
}

bool cArmory::heals(const sGirl& girl) const {
    return Wishes.Salve && m_Stock[SALVE] > 0 && gladiators::experience(girl) >= ACCESSORY_FROM;
}

bool cArmory::use_salve(const sGirl& girl) {
    if (!heals(girl)) return false;
    --m_Stock[SALVE];
    return true;
}

bool cArmory::handed_out() const { return m_HandedWeek == this_week(); }

void cArmory::begin_week() {
    // the most experienced choose first
    std::vector<sGirl*> fighters;
    visit_girls([&](sGirl& girl) { if (fights(girl)) fighters.push_back(&girl); });
    std::stable_sort(fighters.begin(), fighters.end(), [](const sGirl* a, const sGirl* b) {
        return gladiators::experience(*a) > gladiators::experience(*b);
    });
    for (auto* girl : fighters) {
        for (const ESlot slot : {WEAPON, ARMOR}) {
            const int wish = wished_grade(*girl, slot);
            if (wish == NO_GRADE) continue;
            // what lies in the store first
            bool took = false;
            for (int grade = wish; grade >= DECENT && !took; --grade) took = kit::take(*girl, {slot, grade});
            const int still = wished_grade(*girl, slot);
            if (still != NO_GRADE && girl->m_Gladiator.Kit.Orders[slot].What < still) kit::order(*girl, {slot, still});
        }
        const auto& hers = girl->m_Gladiator.Kit;
        const bool other_style = hers.Accessory == GUARD && hers.AccessoryStyle != gladiators::style(*girl);
        if (Wishes.Accessories && hers.Orders[ACCESSORY].What == 0 && (hers.Evenings <= RENEW || other_style)) {
            const int next = hers.Accessory == NO_ACCESSORY ? int(GUARD) : hers.Accessory;
            kit::order(*girl, {ACCESSORY, next == TALISMAN && m_Rare == 0 ? int(GRIP) : next});
        }
    }
    visit_girls([&](sGirl& girl) {
        if (m_Stock[DRAUGHT] <= 0 || !wants_draught(girl)) return;
        --m_Stock[DRAUGHT];
        girl.m_Gladiator.Kit.DrinkWeek = this_week();
    });
    m_HandedWeek = this_week();
}

void cArmory::week_end() {
    int purse = std::max(0, g_Game->gold().ival());     // the arena pays at the end of the week
    auto pays = [&purse](cBuilding* arena, int cost) {
        if (!arena || cost > purse) return false;
        purse -= cost;
        arena->m_Finance.arena_costs(cost);
        return true;
    };
    visit_girls([&](sGirl& girl) {
        auto& hers = girl.m_Gladiator.Kit;
        const bool fought = gladiators::fought(girl);
        if (hers.DrinkWeek == this_week() && !fought) {
            // she did not need it
            hers.DrinkWeek = -1;
            ++m_Stock[DRAUGHT];
        }
        if (fought) {
            const EStyle style = gladiators::style(girl);
            double repairs = 0;
            for (const ESlot slot : {WEAPON, ARMOR}) {
                const auto& piece = hers.Pieces[slot];
                if (piece.Grade < DECENT || grade(girl, slot, style) == NO_GRADE) continue;
                const JOBS craft = offer({slot, piece.Grade}, style).Craft;
                repairs += GRADES[piece.Grade].Price * REPAIRS / 100.0 * (makers(craft) > 0 ? REPAIRS_WORKSHOP / 100.0 : 1.0);
            }
            if (style == gladiators::BERSERKER) repairs /= 2;       // her furs and axes may look worn
            if (repairs > 0 && girl.m_Building) girl.m_Building->m_Finance.arena_costs(std::lround(repairs));
            if (hers.Evenings > 0 && --hers.Evenings == 0) {
                girl.AddMessage("Her accessory for the arena, the " + kit::offer({ACCESSORY, hers.Accessory}, style).Name + ", is worn out.",
                                EImageBaseType::COMBAT, EVENT_WARNING);
                hers.Accessory = NO_ACCESSORY;
            }
        }
        if (!Wishes.Buys) return;
        for (int slot = 0; slot < NUM_SLOTS; ++slot) {
            const sWare ware = {ESlot(slot), hers.Orders[slot].What};
            if (ware.What == 0) continue;
            const auto what = offer(ware, gladiators::style(girl));
            if (what.Price <= 0 || makers(what.Craft) > 0 || !pays(girl.m_Building, what.Price)) continue;
            receive(girl, ware);
            girl.m_Building->AddMessage("Bought in the town for " + girl.FullName() + ": " + what.Name + " for " +
                                        std::to_string(what.Price) + " gold.");
        }
    });
    if (!Wishes.Buys || makers(JOB_BREWER) > 0) return;
    cBuilding* arena = nullptr;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (!arena && building->type() == BuildingType::ARENA) arena = building.get();
    }
    if (!arena) return;
    for (const EPreparation kind : {SALVE, DRAUGHT}) {
        const auto what = kit::offer(kind);
        const int amount = std::clamp(wanted(kind) - m_Stock[kind], 0, purse / what.Price);
        if (amount <= 0 || !pays(arena, amount * what.Price)) continue;
        m_Stock[kind] += amount;
        arena->AddMessage("Bought in the town: " + std::to_string(amount) + " " + what.Name + (amount == 1 ? "" : "s") + " for " +
                          std::to_string(amount * what.Price) + " gold.");
    }
}

void cArmory::save(tinyxml2::XMLElement& el) const {
    if (Wishes.Grade) el.SetAttribute("Grade", Wishes.Grade);
    if (Wishes.Accessories) el.SetAttribute("Accessories", true);
    if (Wishes.Salve) el.SetAttribute("Salve", true);
    if (Wishes.Buys) el.SetAttribute("Buys", true);
    if (m_Rare) el.SetAttribute("Rare", m_Rare);
    if (m_HandedWeek >= 0) el.SetAttribute("HandedWeek", m_HandedWeek);
    for (int what = 0; what < NUM_PREPARATIONS; ++what) {
        const std::string id = what == SALVE ? "Salves" : "Draughts";
        if (m_Stock[what]) el.SetAttribute(id.c_str(), m_Stock[what]);
        if (m_Begun[what]) el.SetAttribute((id + "Begun").c_str(), m_Begun[what]);
    }
    for (int slot = 0; slot < 2; ++slot) {
        for (int magic = 0; magic < 2; ++magic) {
            for (int grade = SIMPLE; grade < NUM_GRADES; ++grade) {
                if (m_Spares[slot][magic][grade] == 0) continue;
                auto& spare = PushNewElement(el, "Spare");
                spare.SetAttribute("Slot", slot);
                spare.SetAttribute("Magic", magic == 1);
                spare.SetAttribute("Grade", grade);
                spare.SetAttribute("Amount", m_Spares[slot][magic][grade]);
            }
        }
    }
}

void cArmory::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    Wishes.Grade = std::clamp<int>(el->IntAttribute("Grade", 0), NO_GRADE, MASTERLY);
    Wishes.Accessories = el->BoolAttribute("Accessories", false);
    Wishes.Salve = el->BoolAttribute("Salve", false);
    Wishes.Buys = el->BoolAttribute("Buys", false);
    m_Rare = std::max(0, el->IntAttribute("Rare", 0));
    m_HandedWeek = el->IntAttribute("HandedWeek", -1);
    for (int what = 0; what < NUM_PREPARATIONS; ++what) {
        const std::string id = what == SALVE ? "Salves" : "Draughts";
        m_Stock[what] = std::max(0, el->IntAttribute(id.c_str(), 0));
        m_Begun[what] = std::max(0, el->IntAttribute((id + "Begun").c_str(), 0));
    }
    for (const auto& spare : IterateChildElements(*el, "Spare")) {
        const int slot = spare.IntAttribute("Slot", -1), grade = spare.IntAttribute("Grade", 0);
        if (slot < 0 || slot > 1 || grade < SIMPLE || grade >= NUM_GRADES) continue;
        m_Spares[slot][spare.BoolAttribute("Magic", false)][grade] = std::max(0, spare.IntAttribute("Amount", 0));
    }
}
} // namespace kit

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
bool sArenaKit::empty() const {
    return Pieces[0].Grade == 0 && Pieces[1].Grade == 0 && Accessory == 0 && Drinks == 0 &&
           std::all_of(std::begin(Orders), std::end(Orders), [](const sOrder& order) { return order.What == 0; });
}

void sArenaKit::save(tinyxml2::XMLElement& gladiator) const {
    if (empty()) return;
    auto& el = PushNewElement(gladiator, "Kit");
    static const char* slots[] = {"Weapon", "Armor", "Accessory"};
    for (int slot = 0; slot < SLOTS; ++slot) {
        const std::string id = slots[slot];
        if (slot < 2 && Pieces[slot].Grade > 0) {
            el.SetAttribute(id.c_str(), Pieces[slot].Grade);
            if (Pieces[slot].Magic) el.SetAttribute((id + "Magic").c_str(), true);
        }
        if (Orders[slot].What > 0) {
            el.SetAttribute((id + "Order").c_str(), Orders[slot].What);
            if (Orders[slot].Done > 0) el.SetAttribute((id + "Done").c_str(), Orders[slot].Done);
        }
    }
    if (Accessory > 0) {
        el.SetAttribute("Accessory", Accessory);
        el.SetAttribute("Evenings", Evenings);
        if (AccessoryStyle >= 0) el.SetAttribute("AccessoryStyle", gladiators::style_id(AccessoryStyle));
    }
    if (Drinks > 0) el.SetAttribute("Drinks", Drinks);
    if (DrinkWeek >= 0) el.SetAttribute("DrinkWeek", DrinkWeek);
    if (WornWeek >= 0) el.SetAttribute("WornWeek", WornWeek);
}

void sArenaKit::load(const tinyxml2::XMLElement& gladiator) {
    *this = sArenaKit{};
    const auto* el = gladiator.FirstChildElement("Kit");
    if (!el) return;
    static const char* slots[] = {"Weapon", "Armor", "Accessory"};
    for (int slot = 0; slot < SLOTS; ++slot) {
        const std::string id = slots[slot];
        const int most = slot < 2 ? int(kit::MASTERLY) : kit::NUM_ACCESSORIES - 1;
        if (slot < 2) {
            Pieces[slot].Grade = std::clamp(el->IntAttribute(id.c_str(), 0), 0, most);
            Pieces[slot].Magic = el->BoolAttribute((id + "Magic").c_str(), false);
        }
        Orders[slot].What = std::clamp(el->IntAttribute((id + "Order").c_str(), 0), 0, most);
        Orders[slot].Done = std::max(0, el->IntAttribute((id + "Done").c_str(), 0));
    }
    Accessory = std::clamp<int>(el->IntAttribute("Accessory", 0), 0, kit::NUM_ACCESSORIES - 1);
    Evenings = std::clamp(el->IntAttribute("Evenings", 0), 0, kit::EVENINGS);
    AccessoryStyle = gladiators::style_from(el->Attribute("AccessoryStyle"));
    Drinks = std::clamp<int>(el->IntAttribute("Drinks", 0), 0, kit::NUM_DRINKS - 1);
    DrinkWeek = el->IntAttribute("DrinkWeek", -1);
    WornWeek = el->IntAttribute("WornWeek", -1);
}
