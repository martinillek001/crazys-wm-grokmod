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

#include "ArenaWatch.h"
#include "Gladiators.h"
#include <algorithm>
#include <cmath>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "Admirers.h"
#include "ArenaKit.h"
#include "ArenaPatients.h"
#include "cGirls.h"
#include "cInventory.h"
#include "cNameList.h"
#include "cRng.h"
#include "FreedomFight.h"
#include "HeroPlay.h"
#include "Kitchen.h"
#include "WinnersEvening.h"
#include "IGame.h"
#include "Inventory.h"
#include "League.h"
#include "Outfits.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "xml/util.h"

extern cRng g_Dice;
extern cNameList g_GirlNameList;
extern cNameList g_SurnameList;

namespace gladiators {
namespace {
    const std::array<sStyle, NUM_STYLES> STYLES = {{
        {"sword",     "swordswoman", "a",  false, STAT_AGILITY,      STAT_CONFIDENCE,   "a sword and light armor"},
        {"ironclad",  "ironclad",    "an", false, STAT_STRENGTH,     STAT_SPIRIT,       "a mace, a shield and plates"},
        {"net",       "netfighter",  "a",  false, STAT_AGILITY,      STAT_INTELLIGENCE, "a net and a trident"},
        {"berserker", "berserker",   "a",  false, STAT_STRENGTH,     STAT_SPIRIT,       "axes and furs"},
        {"fire",      "fire mage",   "a",  true,  STAT_SPIRIT,       STAT_CONFIDENCE,   "a sceptre and a red robe"},
        {"ice",       "ice mage",    "an", true,  STAT_INTELLIGENCE, STAT_SPIRIT,       "a staff and a winter cloak"},
        {"ward",      "ward mage",   "a",  true,  STAT_INTELLIGENCE, STAT_CONFIDENCE,   "a circle and a cloak of runes"},
        {"illusion",  "illusionist", "an", true,  STAT_CHARISMA,     STAT_INTELLIGENCE, "a mirror and a veil"},
    }};

    /// Rows: her style, columns: the other one's. Every row adds up to 0, and so do the weapons against the magic.
    constexpr int ADVANTAGE[NUM_STYLES][NUM_STYLES] = {
        // sword iron  net  bers  fire  ice  ward  illu
        {  0,   -8,    4,    0,    4,   -8,    4,    4},   // sword
        {  8,    0,   -8,    4,   -8,    0,    4,    0},   // ironclad
        { -4,    8,    0,    4,    0,    0,    0,   -8},   // net
        {  0,   -4,   -4,    0,    0,    4,    8,   -4},   // berserker
        { -4,    8,    0,    0,    0,    4,   -8,    0},   // fire
        {  8,    0,    0,   -4,   -4,    0,    0,    0},   // ice
        { -4,   -4,    0,   -8,    8,    0,    0,    8},   // ward
        { -4,    0,    8,    4,    0,    0,   -8,    0},   // illusion
    };

    constexpr double MAIN = 0.35, FIRST = 0.25, SECOND = 0.20, CONSTITUTION = 0.20;    ///< the parts of her skills
    constexpr double LEARNING = 0.8;        ///< with an equal opponent every week: 22 after a quarter, 42 after half a year

    struct sLevel {
        double Skills, Spread;
        int LeastExperience, MostExperience;
        double Gear;
    };
    constexpr sLevel LEVELS[NUM_LEVELS] = {
        {42, 7, 0, NEWCOMER_LIMIT, 3}, {52, 7, 15, 42, 7}, {63, 7, 40, 65, 11}, {74, 7, 65, 90, 15}};

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    EStyle valid(int style) { return style >= 0 && style < NUM_STYLES ? EStyle(style) : NO_STYLE; }

    int bonus(const sInventoryItem& item, sEffect::What what, int id) {
        int sum = 0;
        for (const auto& effect : item.m_Effects) {
            if (effect.m_Affects == what && effect.m_EffectID == id) sum += effect.m_Amount;
        }
        return sum;
    }

    /// What the item would add to her skills.
    double worth(const sInventoryItem& item, EStyle style, bool only_gains) {
        const auto& s = data(style);
        auto stat = [&](STATS id) {
            const int amount = bonus(item, sEffect::Stat, id);
            return only_gains ? std::max(0, amount) : amount;
        };
        return MAIN * bonus(item, sEffect::Skill, s.Magic ? SKILL_MAGIC : SKILL_COMBAT) + FIRST * stat(s.First) +
               SECOND * stat(s.Second) + CONSTITUTION * stat(STAT_CONSTITUTION);
    }

    /// The worth from which an item is simple, decent, excellent and masterly.
    constexpr double WEAPONS[] = {2.5, 6.5, 9.5, 14.5};
    constexpr double ARMORS[] = {0.5, 3, 7, 13};

    int grade(double worth, const double (&from)[4]) {
        int result = kit::NO_GRADE;
        while (result < kit::MASTERLY && worth >= from[result]) ++result;
        return result;
    }

    /// The part of a wound or bruise that goes through her armor, her own or the arena's.
    double through_armor(const sGirl& girl) {
        const double covered = kit::wears_armor(girl) || girl.inventory().get_num_of_type(sInventoryItem::Armor) > 0 ? 1.0
                             : girl.m_Building ? outfits::share(*girl.m_Building) : 0.0;
        return 1.0 - outfits::ARMOR_PERCENT / 100.0 * covered;
    }

    double pupil_factor(const sGirl& girl) {
        double more = 0;
        if (girl.m_Building) {
            girl.m_Building->girls().visit([&](const sGirl& other) {
                if (&other != &girl && !other.is_dead() && (other.m_DayJob == JOB_DOCTORE || other.m_NightJob == JOB_DOCTORE) &&
                    experience(other) > DOCTORE_FROM) more = std::max(more, other.m_Gladiator.Retired ? LEGEND_BONUS : DOCTORE_BONUS);
            });
        }
        return 1.0 + more;
    }

    std::string signed_part(int amount, const char* what) {
        if (amount == 0) return "";
        return std::string(amount > 0 ? " + " : " - ") + std::to_string(std::abs(amount)) + " " + what;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Styles
// ---------------------------------------------------------------------------------------------------------------------
const char* style_id(int style) { return valid(style) == NO_STYLE ? "" : data(EStyle(style)).Id; }

int style_from(const char* id) {
    for (int i = 0; id && i < NUM_STYLES; ++i) {
        if (std::string(id) == style_id(i)) return i;
    }
    return NO_STYLE;
}

const sStyle& data(EStyle style) { return STYLES.at(std::max(0, static_cast<int>(style))); }

std::string with_article(EStyle style) { return std::string(data(style).Article) + " " + data(style).Name; }

int advantage(EStyle hers, EStyle others) {
    return hers == NO_STYLE || others == NO_STYLE ? 0 : ADVANTAGE[hers][others];
}

int advantage(const sArenaOpponent& hers, const sArenaOpponent& others) {
    const int points = advantage(valid(hers.Style), valid(others.Style));
    return (points < 0 && hers.Guarded) || (points > 0 && others.Guarded) ? 0 : points;
}

const char* advantage_text(int points) {
    return points >= 8 ? "very good for her" : points > 0 ? "good for her" : points == 0 ? "neither good nor bad for her"
         : points > -8 ? "awkward for her" : "bad for her";
}

std::string reason(EStyle winner, EStyle loser) {
    if (advantage(winner, loser) < 8) return "";
    switch (winner) {
        case IRONCLAD:  return "A sword slides off heavy plates.";
        case NET:       return "A net tangles up whoever wears heavy plates.";
        case BERSERKER: return "Wards against magic do not stop an axe.";
        case FIRE:      return "The fire heats heavy plates until nobody can wear them.";
        case ICE:       return "Frost slows even the fastest sword.";
        case WARD:      return loser == FIRE ? "Her wards swallow the flames." : "Her wards see through every illusion.";
        case ILLUSION:  return "A net thrown at an illusion catches nobody.";
        default:        return "";
    }
}

double skills(const sGirl& girl, EStyle style) {
    const auto& s = data(style);
    return MAIN * girl.get_attribute_bare(s.Magic ? SKILL_MAGIC : SKILL_COMBAT) + FIRST * girl.get_attribute_bare(s.First) +
           SECOND * girl.get_attribute_bare(s.Second) + CONSTITUTION * girl.get_attribute_bare(STAT_CONSTITUTION);
}

std::uint64_t lot(const sGirl& girl) {
    std::uint64_t number = 14695981039346656037ull;     // FNV-1a
    for (const unsigned char letter : girl.FullName()) number = (number ^ letter) * 1099511628211ull;
    return number ^ number >> 32;
}

EStyle suggested(const sGirl& girl) {
    int best = 0;
    for (int i = 1; i < NUM_STYLES; ++i) {
        if (skills(girl, EStyle(i)) > skills(girl, EStyle(best)) + 1e-9) best = i;
    }
    // these two ask for the same
    if (best == IRONCLAD && lot(girl) % 2) best = BERSERKER;
    return EStyle(best);
}

EStyle style(const sGirl& girl) {
    const EStyle hers = valid(girl.m_Gladiator.Style);
    return hers == NO_STYLE ? suggested(girl) : hers;
}

void choose_style(sGirl& girl, EStyle chosen) {
    auto& her = girl.m_Gladiator;
    if (valid(chosen) == NO_STYLE) return;
    if (chosen == second_style(girl)) {
        // she can do both, so they only change places
        her.Second = style(girl);
        her.Style = chosen;
        her.NewStyle = NO_STYLE;
        her.StyleWeeks = 0;
        return;
    }
    if (chosen == her.Second) choose_second(girl, NO_STYLE);
    if (experience(girl) <= 0 || chosen == style(girl)) {
        her.Style = chosen;
        her.NewStyle = NO_STYLE;
        her.StyleWeeks = 0;
        return;
    }
    if (her.NewStyle == chosen) return;
    settle(girl);
    her.NewStyle = chosen;
    her.StyleWeeks = LEARN_WEEKS;
}

bool practise_style(sGirl& girl) {
    auto& her = girl.m_Gladiator;
    if (valid(her.NewStyle) == NO_STYLE || her.StyleWeek == this_week()) return false;
    her.StyleWeek = this_week();
    if (--her.StyleWeeks > 0) return false;
    her.Style = her.NewStyle;
    her.NewStyle = NO_STYLE;
    her.StyleWeeks = 0;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The second style
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    enum class ETeacher { NOBODY, TEACHER, MAGE };

    /// Who teaches her a style of magic: the player's school, by a teacher or by a mage from the town.
    ETeacher magic_teacher() {
        ETeacher best = ETeacher::NOBODY;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() != BuildingType::SCHOOL) continue;
            if (best == ETeacher::NOBODY) best = ETeacher::MAGE;
            building->girls().visit([&](const sGirl& other) {
                if (!other.is_dead() && (other.m_DayJob == JOB_TEACHER || other.m_NightJob == JOB_TEACHER) &&
                    other.magic() >= MAGIC_TEACHER) best = ETeacher::TEACHER;
            });
        }
        return best;
    }

    bool has_doctore(const sGirl& girl) {
        bool found = false;
        if (girl.m_Building) {
            girl.m_Building->girls().visit([&](const sGirl& other) {
                found = found || (&other != &girl && !other.is_dead() && (other.m_DayJob == JOB_DOCTORE || other.m_NightJob == JOB_DOCTORE));
            });
        }
        return found;
    }

    bool learns_second(const sGirl& girl) { return valid(girl.m_Gladiator.Second) != NO_STYLE && girl.m_Gladiator.SecondWeeks > 0; }
}

EStyle second_style(const sGirl& girl) {
    const auto& her = girl.m_Gladiator;
    return her.SecondWeeks > 0 || her.Second == style(girl) ? NO_STYLE : valid(her.Second);
}

std::string why_not_second(const sGirl& girl, EStyle chosen) {
    if (experience(girl) < SECOND_FROM) return "She needs an experience of " + std::to_string(SECOND_FROM) + " for a second style.";
    if (chosen == style(girl)) return "It is her own style.";
    if (valid(chosen) == NO_STYLE) return "";
    if (data(chosen).Magic) return magic_teacher() == ETeacher::NOBODY ? "You need a school to teach her a style of magic." : "";
    return has_doctore(girl) ? "" : "Only a Doctore in her arena can teach her a style of the weapons.";
}

void choose_second(sGirl& girl, EStyle chosen) {
    auto& her = girl.m_Gladiator;
    if (valid(chosen) == NO_STYLE) {
        if (!learns_second(girl)) return;       // what she can do she does not forget
        her.Second = NO_STYLE;
        her.SecondWeeks = 0;
        return;
    }
    if (chosen == her.Second || !why_not_second(girl, chosen).empty()) return;
    settle(girl);
    her.Second = chosen;
    her.SecondWeeks = SECOND_WEEKS;
}

bool magic_is_free() { return magic_teacher() == ETeacher::TEACHER; }

std::string second_waits(const sGirl& girl) {
    if (!learns_second(girl)) return "";
    if (valid(girl.m_Gladiator.NewStyle) != NO_STYLE) return "It waits until she has learned her new style.";
    if (!data(EStyle(girl.m_Gladiator.Second)).Magic) return has_doctore(girl) ? "" : "It waits: no Doctore works in her arena.";
    switch (magic_teacher()) {
        case ETeacher::NOBODY: return "It waits: you have no school.";
        case ETeacher::MAGE: return g_Game->gold().afford(MAGIC_FEE) ? "" : "It waits: you can not pay the mage of your school.";
        default: return "";
    }
}

std::string practise(sGirl& girl) {
    auto& her = girl.m_Gladiator;
    if (valid(her.NewStyle) != NO_STYLE) {
        return practise_style(girl) ? "She has learned a new style and fights as " + with_article(style(girl)) + " now." : "";
    }
    if (!learns_second(girl) || her.SecondWeek == this_week() || !second_waits(girl).empty()) return "";
    const auto second = EStyle(her.Second);
    if (data(second).Magic && magic_teacher() == ETeacher::MAGE && girl.m_Building) girl.m_Building->m_Finance.arena_costs(MAGIC_FEE);
    her.SecondWeek = this_week();
    if (--her.SecondWeeks > 0) return "";
    return "She has learned a second style. She is " + with_article(style(girl)) + " and " + with_article(second) +
           " now and takes the better of the two into each fight.";
}

std::string magic_lesson(sGirl& girl) {
    const auto& all = g_Game->buildings().buildings();
    const bool arena = std::any_of(all.begin(), all.end(), [](const auto& building) { return building->type() == BuildingType::ARENA; });
    if (!arena || !data(style(girl)).Magic) return "";
    settle(girl);
    std::string text;
    auto& her = girl.m_Gladiator;
    if (her.Experience < TRAINING_LIMIT) {
        her.Experience = std::min(TRAINING_LIMIT, her.Experience + MAGIC_STEP);
        text = "She trained for the ring as " + with_article(style(girl)) + ": her experience is " + std::to_string(std::lround(her.Experience)) + ".";
    }
    if (valid(her.NewStyle) != NO_STYLE && data(EStyle(her.NewStyle)).Magic && practise_style(girl)) {
        text += (text.empty() ? "" : " ") + std::string("She has learned a new style and is ") + with_article(style(girl)) + " now.";
    }
    return text;
}

EStyle style(const sGirl& girl, const sArenaOpponent& opponent) {
    const EStyle hers = style(girl), second = second_style(girl);
    if (second == NO_STYLE) return hers;
    return strength(girl, second, opponent).total() > strength(girl, hers, opponent).total() ? second : hers;
}

EStyle style_today(const sGirl& girl) {
    const EStyle hers = valid(girl.m_Gladiator.FoughtStyle);
    return fought(girl) && hers != NO_STYLE ? hers : style(girl);
}

const char* tactics_text(int tactics) {
    return tactics > 0 ? "all out" : tactics < 0 ? "careful" : "as usual";
}

// ---------------------------------------------------------------------------------------------------------------------
//  Experience
// ---------------------------------------------------------------------------------------------------------------------
double experience(const sGirl& girl) {
    if (girl.m_Gladiator.Experience >= 0) return girl.m_Gladiator.Experience;
    return girl.has_active_trait(traits::GLADIATRIX) ? GLADIATRIX_EXPERIENCE : 0;
}

void settle(sGirl& girl) {
    girl.m_Gladiator.Style = style(girl);
    girl.m_Gladiator.Experience = experience(girl);
}

double experience_gain(double experience, bool won, double lead) {
    const double lesson = 2.0 + (won ? 1.0 : 0.0) + std::clamp(lead / 15.0, -1.5, 1.5);
    return LEARNING * lesson * (1.0 - std::clamp(experience, 0.0, 100.0) / 110.0);
}

void train(sGirl& girl) {
    settle(girl);
    auto& known = girl.m_Gladiator.Experience;
    if (known < TRAINING_LIMIT) known = std::min(TRAINING_LIMIT, known + TRAINING_STEP * pupil_factor(girl));
}

// ---------------------------------------------------------------------------------------------------------------------
//  Gear
// ---------------------------------------------------------------------------------------------------------------------
int weapon_grade(const sInventoryItem& item, EStyle style) { return grade(worth(item, style, false), WEAPONS); }

int armor_grade(const sInventoryItem& item, EStyle style) { return grade(worth(item, style, true), ARMORS); }

sGear gear(const sGirl& girl, EStyle style) {
    const bool master = experience(girl) >= MASTER_FROM;
    sGear best;
    best.WeaponGrade = kit::grade(girl, kit::WEAPON, style);
    best.ArmorGrade = kit::grade(girl, kit::ARMOR, style);
    auto take = [&](const sInventoryItem* item, int grade, const sInventoryItem*& chosen, int& best_grade) {
        if (!master) grade = std::min<int>(grade, kit::EXCELLENT);
        if (grade > best_grade) {
            chosen = item;
            best_grade = grade;
        }
    };
    for (const auto& [item, entry] : girl.inventory().all_items()) {
        if (entry.count <= 0) continue;
        if (item->m_Type == sInventoryItem::Weapon || item->m_Type == sInventoryItem::SmWeapon) {
            take(item, weapon_grade(*item, style), best.Weapon, best.WeaponGrade);
        } else if (item->m_Type == sInventoryItem::Armor) {
            take(item, armor_grade(*item, style), best.Armor, best.ArmorGrade);
        }
    }
    best.WeaponPoints = kit::POINTS[best.WeaponGrade];
    best.ArmorPoints = kit::POINTS[best.ArmorGrade];
    // the armor that the workshop makes for the arena is for those who have none
    if (best.ArmorGrade == kit::NO_GRADE && girl.m_Building && girl.m_Building->type() == BuildingType::ARENA) {
        best.ArmorPoints = static_cast<int>(std::lround(kit::POINTS[kit::SIMPLE] * outfits::share(*girl.m_Building)));
        if (best.ArmorPoints > 0) best.ArmorGrade = kit::SIMPLE;
    }
    return best;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Strength
// ---------------------------------------------------------------------------------------------------------------------
double sStrength::used() const { return 0.5 + 0.5 * Experience / 100.0; }

double sStrength::total() const {
    return std::max(1.0, Skills * used() + Weapon + Armor + Accessory + Draught + Food + Advantage + Tactics + Scouts + Admirers - Tired);
}

std::string sStrength::text() const {
    std::string text = std::to_string(std::lround(Skills * used())) + " skills";
    text += signed_part(Weapon + Armor + Accessory, "gear") + signed_part(Draught, "draught") + signed_part(Food, "food") + signed_part(Advantage, "style") +
            signed_part(Tactics, "tactics") + signed_part(Scouts, "scouts") + signed_part(Admirers, "admirers");
    return text + signed_part(-static_cast<int>(std::lround(Tired)), "tired");
}

sStrength strength(const sGirl& girl) { return strength(girl, style(girl)); }

sStrength strength(const sGirl& girl, EStyle hers) {
    sStrength result;
    const sGear worn = gear(girl, hers);
    result.Style = hers;
    result.Skills = skills(girl, hers);
    result.Experience = experience(girl);
    result.Weapon = worn.WeaponPoints;
    result.Armor = worn.ArmorPoints;
    if (kit::has(girl, kit::GRIP)) result.Accessory = kit::GRIP_POINTS;
    if (kit::drinks(girl)) result.Draught = kit::DRAUGHT_POINTS;
    if (kitchen::hearty(girl)) result.Food = kitchen::STRENGTH;
    if (admirers::tired(girl)) result.Admirers = -admirers::tired_points(girl);
    if (arena_watch::is_scouted(girl)) result.Scouts = arena_watch::KNOWN;
    result.Tactics = TACTICS_POINTS * std::clamp(girl.m_Gladiator.Tactics, -1, 1);
    result.Tired = std::max(0, girl.tiredness() - 50) / 5.0 + std::max(0, 60 - girl.health()) / 6.0;
    if (data(hers).Magic) result.Tired += std::max(0, 30 - girl.mana()) / 3.0;
    return result;
}

sStrength strength(const sGirl& girl, const sArenaOpponent& opponent) { return strength(girl, style(girl, opponent), opponent); }

sStrength strength(const sGirl& girl, EStyle chosen, const sArenaOpponent& opponent) {
    sStrength result = strength(girl, chosen);
    sArenaOpponent hers;
    hers.Style = chosen;
    hers.Guarded = kit::guards(girl, chosen);
    result.Advantage = advantage(hers, opponent);
    // nobody wastes a draught on a beast, and no scout has seen it before
    if (valid(opponent.Style) == NO_STYLE) result.Draught = result.Scouts = 0;
    return result;
}

double strength(const sArenaOpponent& opponent) {
    return opponent.Skills * (0.5 + 0.5 * opponent.Experience / 100.0) + opponent.Gear;
}

double win_chance(double lead) { return 1.0 / (1.0 + std::pow(10.0, -lead / 40.0)); }

double win_chance(double lead, bool hers, bool others) {
    const double chance = win_chance(lead);
    return chance + kit::SECOND_BREATH * chance * (1 - chance) * (int(hers) - int(others));
}

double win_chance(const sGirl& girl, const sArenaOpponent& opponent) {
    return win_chance(strength(girl, opponent).total() - strength(opponent), kit::has(girl, kit::TALISMAN), opponent.SecondBreath);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Opponents
// ---------------------------------------------------------------------------------------------------------------------
sArenaOpponent draw_opponent(ELevel level) {
    const auto& l = LEVELS[level];
    sArenaOpponent result;
    result.Name = g_GirlNameList.random();
    if (const std::string surname = g_SurnameList.random(); !surname.empty()) result.Name += " " + surname;
    if (result.Name.empty()) result.Name = "a stranger";
    result.Style = g_Dice.random(NUM_STYLES);
    result.Skills = std::clamp(around(l.Skills, l.Spread), 15.0, 98.0);
    result.Experience = l.LeastExperience + g_Dice.randomd(l.MostExperience - l.LeastExperience);
    result.Gear = static_cast<int>(std::lround(std::min(20.0, l.Gear * (0.6 + g_Dice.randomd(0.6)))));
    result.Free = g_Dice.percent(70);
    result.Week = this_week();
    return result;
}

double around(double mean, double spread) {
    double sum = -6;
    for (int i = 0; i < 12; ++i) sum += g_Dice.randomd(1.0);
    return mean + spread * sum;
}

const sArenaOpponent& opponent(sGirl& girl) {
    g_Game->league().draw(girl);
    return girl.m_Gladiator.Opponent;
}

sArenaOpponent draw_beast() {
    sArenaOpponent result;
    result.Style = NO_STYLE;
    result.Experience = 100;
    result.Skills = WEAKEST_BEAST + g_Dice.randomd(STRONGEST_BEAST - WEAKEST_BEAST);
    result.Name = result.Skills < 35 ? "a wolf" : result.Skills < 45 ? "a wild boar" : result.Skills < 55 ? "a bear" : "a manticore";
    result.Week = this_week();
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The fight
// ---------------------------------------------------------------------------------------------------------------------
double wound_chance(const sGirl& girl, bool won, EStyle fights_as) {
    double chance = won ? 0.01 : 0.05;
    if ((fights_as == NO_STYLE ? style(girl) : fights_as) == IRONCLAD) chance /= 2;
    if (girl.m_Gladiator.Tactics > 0) chance *= 3;
    if (girl.m_Gladiator.Tactics < 0) chance /= 3;
    if (kit::has(girl, kit::PADDING)) chance /= 2;
    if (kitchen::hearty(girl)) chance *= kitchen::LESS_HURT;
    return chance * through_armor(girl);
}

void learn(sGirl& girl, bool won, double lead, double part) {
    settle(girl);
    auto& her = girl.m_Gladiator;
    ++(won ? her.Wins : her.Losses);
    her.Kit.WornWeek = this_week();
    her.Experience = std::min(100.0, her.Experience + experience_gain(her.Experience, won, lead) * pupil_factor(girl) * part);
}

void suffer(sGirl& girl, sResult& result) {
    // what she can lose of her health; nobody dies in the arena
    constexpr int LEAST_HEALTH = 5;
    result.Wounded = g_Dice.randomd(1.0) < wound_chance(girl, result.Won, result.Style);
    const double bruises = (result.Won ? g_Dice.closed_uniform(3, 10) : g_Dice.closed_uniform(10, 22)) * through_armor(girl) *
                           (kit::has(girl, kit::PADDING) ? 0.5 : 1.0) * (kitchen::hearty(girl) ? kitchen::LESS_HURT : 1.0);
    girl.health(-std::clamp(static_cast<int>(std::lround(bruises)), 0, std::max(0, girl.health() - LEAST_HEALTH)));
    if (result.Wounded) wound(girl, result);
}

void wound(sGirl& girl, sResult& result) {
    constexpr int WOUNDED_TO = 30;
    result.Wounded = !g_Game->league().use_blessing();
    result.Blessed = !result.Wounded;
    if (result.Blessed) return;
    result.Clinic = patients::takes(girl);
    result.Infirmary = !result.Clinic && arena::infirmary_takes(girl);
    result.WeeksOut = result.Clinic ? patients::WEEKS : result.Infirmary ? WOUND_WEEKS - 1 : g_Game->armory().use_salve(girl) ? kit::SALVE_WEEKS : WOUND_WEEKS;
    girl.m_Gladiator.HealedWeek = this_week() + result.WeeksOut + 1;
    if (girl.health() > WOUNDED_TO) girl.health(WOUNDED_TO - girl.health());
    girl.add_temporary_trait(traits::BRUISES, result.WeeksOut);
}

sResult fight(sGirl& girl, const sArenaOpponent& opponent, bool beast) {
    settle(girl);
    sResult result;
    const auto hers = strength(girl, opponent);
    girl.m_Gladiator.FoughtStyle = result.Style = hers.Style;
    result.Hers = hers.total();
    result.Others = strength(opponent);
    result.Chance = win_chance(girl, opponent);
    const double roll = g_Dice.randomd(1.0);
    result.Won = roll < result.Chance;
    result.Again = result.Won != (roll < win_chance(result.Hers - result.Others));
    suffer(girl, result);
    learn(girl, result.Won, result.Others - result.Hers, beast ? 0.5 : 1.0);
    if (beast && result.Won) freedom::beast_won(girl);
    return result;
}

bool wounded(const sGirl& girl) { return weeks_wounded(girl) > 0; }

int weeks_wounded(const sGirl& girl) { return std::max(0, girl.m_Gladiator.HealedWeek - this_week()); }

bool on_stage(const sGirl& girl) { return girl.m_Gladiator.StageWeek == this_week(); }

std::string away(const sGirl& girl) {
    if (on_stage(girl)) return "plays herself in the theatre this week";
    if (evening::tonight(girl)) return "is the guest of " + girl.m_Gladiator.EveningAt + " this week";
    return "";
}

bool fought(const sGirl& girl) { return girl.m_Gladiator.Kit.WornWeek == this_week(); }

bool is_fight(JOBS job) { return job == JOB_FIGHTARENAGIRLS || job == JOB_FIGHTBEASTS; }

sOutlook outlook(sGirl& girl, JOBS job) {
    sOutlook result;
    EStyle fights_as = NO_STYLE;
    if (job == JOB_FIGHTBEASTS) {
        constexpr int STEPS = 20;
        const double hers = strength(girl, sArenaOpponent{0, "", NO_STYLE}).total();
        for (int i = 0; i < STEPS; ++i) {
            const double beast = WEAKEST_BEAST + (i + 0.5) * (STRONGEST_BEAST - WEAKEST_BEAST) / STEPS;
            result.Wins += win_chance(hers - beast, kit::has(girl, kit::TALISMAN), false) / STEPS;
        }
    } else {
        const auto& other = opponent(girl);
        if (other.Name.empty()) {
            result.Rests = true;
            return result;
        }
        result.Wins = win_chance(girl, other);
        fights_as = style(girl, other);
    }
    result.Wound = result.Wins * wound_chance(girl, true, fights_as) + (1 - result.Wins) * wound_chance(girl, false, fights_as);
    return result;
}

std::string percent_text(double chance) {
    if (chance < 0.01) return "under 1 %";
    return "about " + std::to_string(std::lround(100 * chance)) + " %";
}

double spectators(double hers, double others) { return std::pow(std::max(0.0, (hers + others) / 2), 1.25) / 1.7; }

double appeal(const sGirl& girl) {
    return std::clamp(1.0 + (girl.fame() + girl.beauty() - 100) / 500.0 + girl.get_trait_modifier("work.fightarena") / 100.0,
                      0.5, 1.4) * (heroplay::played(girl) ? 1 + heroplay::CROWD : 1.0) * freedom::crowd(girl);
}
} // namespace gladiators

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
using gladiators::style_id;

void sGladiator::save(tinyxml2::XMLElement& girl) const {
    // most girls never see the arena
    if (Style < 0 && Experience < 0 && Tactics == 0 && Opponent.Name.empty() && Kit.empty() && FreedomFrom < 0 && HealedWeek == 0) return;
    auto& element = PushNewElement(girl, "Gladiator");
    if (Style >= 0) element.SetAttribute("Style", style_id(Style));
    if (NewStyle >= 0) {
        element.SetAttribute("NewStyle", style_id(NewStyle));
        element.SetAttribute("StyleWeeks", StyleWeeks);
        element.SetAttribute("StyleWeek", StyleWeek);
    }
    if (Second >= 0) {
        element.SetAttribute("Second", style_id(Second));
        if (SecondWeeks > 0) {
            element.SetAttribute("SecondWeeks", SecondWeeks);
            element.SetAttribute("SecondWeek", SecondWeek);
        }
    }
    if (Experience >= 0) element.SetAttribute("Experience", Experience);
    if (Tactics != 0) element.SetAttribute("Tactics", Tactics);
    if (Retired) element.SetAttribute("Retired", true);
    if (StageWeek >= 0) element.SetAttribute("StageWeek", StageWeek);
    if (EveningOffer) element.SetAttribute("EveningOffer", true);
    if (EveningWeek >= 0) {
        element.SetAttribute("EveningWeek", EveningWeek);
        element.SetAttribute("EveningAt", EveningAt.c_str());
    }
    if (FedWeek >= 0) element.SetAttribute("FedWeek", FedWeek);
    if (FreedomFrom >= 0) element.SetAttribute("FreedomFrom", FreedomFrom);
    if (MetWeek >= 0) element.SetAttribute("MetWeek", MetWeek);
    if (Guests > 0) element.SetAttribute("Guests", Guests);
    if (InTime) element.SetAttribute("InTime", InTime);
    if (HealedWeek > 0) element.SetAttribute("HealedWeek", HealedWeek);
    if (Wins > 0) element.SetAttribute("Wins", Wins);
    if (Losses > 0) element.SetAttribute("Losses", Losses);
    Kit.save(element);
    if (Opponent.Name.empty()) return;
    auto& other = PushNewElement(element, "Opponent");
    if (Opponent.Id) other.SetAttribute("Id", Opponent.Id);
    other.SetAttribute("Name", Opponent.Name.c_str());
    other.SetAttribute("Style", style_id(Opponent.Style));
    other.SetAttribute("Skills", Opponent.Skills);
    other.SetAttribute("Experience", Opponent.Experience);
    other.SetAttribute("Gear", Opponent.Gear);
    other.SetAttribute("Free", Opponent.Free);
    if (Opponent.Guarded) other.SetAttribute("Guarded", true);
    if (Opponent.SecondBreath) other.SetAttribute("SecondBreath", true);
    other.SetAttribute("Week", Opponent.Week);
}

void sGladiator::load(const tinyxml2::XMLElement& girl) {
    *this = sGladiator{};
    const auto* element = girl.FirstChildElement("Gladiator");
    if (!element) return;
    Style = gladiators::style_from(element->Attribute("Style"));
    NewStyle = gladiators::style_from(element->Attribute("NewStyle"));
    StyleWeeks = element->IntAttribute("StyleWeeks", 0);
    StyleWeek = element->IntAttribute("StyleWeek", -1);
    Second = gladiators::style_from(element->Attribute("Second"));
    SecondWeeks = Second < 0 ? 0 : element->IntAttribute("SecondWeeks", 0);
    SecondWeek = element->IntAttribute("SecondWeek", -1);
    Experience = element->DoubleAttribute("Experience", -1);
    Tactics = element->IntAttribute("Tactics", 0);
    Retired = element->BoolAttribute("Retired", false);
    StageWeek = element->IntAttribute("StageWeek", -1);
    EveningOffer = element->BoolAttribute("EveningOffer", false);
    EveningWeek = element->IntAttribute("EveningWeek", -1);
    if (const char* at = element->Attribute("EveningAt")) EveningAt = at;
    FedWeek = element->IntAttribute("FedWeek", -1);
    FreedomFrom = element->IntAttribute("FreedomFrom", -1);
    MetWeek = element->IntAttribute("MetWeek", -1);
    Guests = std::max(0, element->IntAttribute("Guests", 0));
    InTime = element->BoolAttribute("InTime", false);
    HealedWeek = element->IntAttribute("HealedWeek", 0);
    Wins = element->IntAttribute("Wins", 0);
    Losses = element->IntAttribute("Losses", 0);
    Kit.load(*element);
    const auto* other = element->FirstChildElement("Opponent");
    if (!other || !other->Attribute("Name")) return;
    Opponent.Id = other->IntAttribute("Id", 0);
    Opponent.Name = other->Attribute("Name");
    Opponent.Style = gladiators::style_from(other->Attribute("Style"));
    Opponent.Skills = other->DoubleAttribute("Skills", 0);
    Opponent.Experience = other->DoubleAttribute("Experience", 0);
    Opponent.Gear = other->IntAttribute("Gear", 0);
    Opponent.Free = other->BoolAttribute("Free", false);
    Opponent.Guarded = other->BoolAttribute("Guarded", false);
    Opponent.SecondBreath = other->BoolAttribute("SecondBreath", false);
    Opponent.Week = other->IntAttribute("Week", 0);
}
