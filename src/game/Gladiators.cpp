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

#include "Gladiators.h"
#include <algorithm>
#include <cmath>
#include <tinyxml2.h>
#include "cGirls.h"
#include "cInventory.h"
#include "cNameList.h"
#include "cRng.h"
#include "IGame.h"
#include "Inventory.h"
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
    constexpr int OPPONENT_WAITS = 8;       ///< weeks; then the arena finds another one
    constexpr int KNOWN_FIGHTERS = 3;       ///< the arena takes the closest of so many

    struct sLevel {
        int Weight;                         ///< how many of the women are of this level
        double Skills, Spread;
        int LeastExperience, MostExperience;
        double Gear;
    };
    constexpr sLevel LEVELS[NUM_LEVELS] = {
        {40, 42, 7, 0, NEWCOMER_LIMIT, 3}, {48, 52, 7, 15, 42, 7}, {32, 63, 7, 40, 65, 11}, {24, 86, 5, 68, 98, 16}};

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    EStyle valid(int style) { return style >= 0 && style < NUM_STYLES ? EStyle(style) : NO_STYLE; }

    /// What the player looks at before a fight must not change how the week goes: other dice until the end of the scope.
    class sOwnDice {
    public:
        explicit sOwnDice(unsigned seed) : m_Before(g_Dice) { g_Dice.seed(seed); }
        ~sOwnDice() { g_Dice = m_Before; }
    private:
        const cRng m_Before;
    };

    double around(double mean, double spread) {
        double sum = -6;
        for (int i = 0; i < 12; ++i) sum += g_Dice.randomd(1.0);
        return mean + spread * sum;
    }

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

    struct sGrades {
        double Decent, Excellent, Masterly;     ///< from this worth
        int Points[3];
    };
    constexpr sGrades WEAPONS = {2.5, 9.5, 14.5, {4, 7, 10}};
    constexpr sGrades ARMORS = {0.5, 7, 13, {4, 5, 8}};

    int points(double worth, const sGrades& grades) {
        return worth >= grades.Masterly ? grades.Points[2] : worth >= grades.Excellent ? grades.Points[1]
             : worth >= grades.Decent ? grades.Points[0] : 0;
    }

    /// The part of a wound or bruise that goes through her armor, her own or the arena's.
    double through_armor(const sGirl& girl) {
        const double covered = girl.inventory().get_num_of_type(sInventoryItem::Armor) > 0 ? 1.0
                             : girl.m_Building ? outfits::share(*girl.m_Building) : 0.0;
        return 1.0 - outfits::ARMOR_PERCENT / 100.0 * covered;
    }

    double pupil_factor(const sGirl& girl) {
        bool taught = false;
        if (girl.m_Building) {
            girl.m_Building->girls().visit([&](const sGirl& other) {
                if (&other != &girl && !other.is_dead() && (other.m_DayJob == JOB_DOCTORE || other.m_NightJob == JOB_DOCTORE) &&
                    experience(other) > DOCTORE_FROM) taught = true;
            });
        }
        return taught ? 1.0 + DOCTORE_BONUS : 1.0;
    }

    std::string signed_part(int amount, const char* what) {
        if (amount == 0) return "";
        return std::string(amount > 0 ? " + " : " - ") + std::to_string(std::abs(amount)) + " " + what;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Styles
// ---------------------------------------------------------------------------------------------------------------------
const sStyle& data(EStyle style) { return STYLES.at(std::max(0, static_cast<int>(style))); }

std::string with_article(EStyle style) { return std::string(data(style).Article) + " " + data(style).Name; }

int advantage(EStyle hers, EStyle others) {
    return hers == NO_STYLE || others == NO_STYLE ? 0 : ADVANTAGE[hers][others];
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

EStyle suggested(const sGirl& girl) {
    int best = 0;
    for (int i = 1; i < NUM_STYLES; ++i) {
        if (skills(girl, EStyle(i)) > skills(girl, EStyle(best)) + 1e-9) best = i;
    }
    // these two ask for the same
    if (best == IRONCLAD && girl.GetID() % 2) best = BERSERKER;
    return EStyle(best);
}

EStyle style(const sGirl& girl) {
    const EStyle hers = valid(girl.m_Gladiator.Style);
    return hers == NO_STYLE ? suggested(girl) : hers;
}

void choose_style(sGirl& girl, EStyle chosen) {
    auto& her = girl.m_Gladiator;
    if (valid(chosen) == NO_STYLE) return;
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
int weapon_points(const sInventoryItem& item, EStyle style) { return points(worth(item, style, false), WEAPONS); }

int armor_points(const sInventoryItem& item, EStyle style) { return points(worth(item, style, true), ARMORS); }

sGear gear(const sGirl& girl, EStyle style) {
    const bool master = experience(girl) >= MASTER_FROM;
    sGear best;
    auto take = [&](const sInventoryItem* item, int points, const sGrades& grades, const sInventoryItem*& chosen, int& gained) {
        if (!master) points = std::min(points, grades.Points[1]);
        if (points > gained) {
            chosen = item;
            gained = points;
        }
    };
    for (const auto& [item, entry] : girl.inventory().all_items()) {
        if (entry.count <= 0) continue;
        if (item->m_Type == sInventoryItem::Weapon || item->m_Type == sInventoryItem::SmWeapon) {
            take(item, weapon_points(*item, style), WEAPONS, best.Weapon, best.WeaponPoints);
        } else if (item->m_Type == sInventoryItem::Armor) {
            take(item, armor_points(*item, style), ARMORS, best.Armor, best.ArmorPoints);
        }
    }
    // the armor that the workshop makes for the arena is for those who have none
    if (!best.Armor && girl.m_Building && girl.m_Building->type() == BuildingType::ARENA) {
        best.ArmorPoints = static_cast<int>(std::lround(ARMORS.Points[0] * outfits::share(*girl.m_Building)));
    }
    return best;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Strength
// ---------------------------------------------------------------------------------------------------------------------
double sStrength::used() const { return 0.5 + 0.5 * Experience / 100.0; }

double sStrength::total() const {
    return std::max(1.0, Skills * used() + Weapon + Armor + Advantage + Tactics - Tired);
}

std::string sStrength::text() const {
    std::string text = std::to_string(std::lround(Skills * used())) + " skills";
    text += signed_part(Weapon + Armor, "gear") + signed_part(Advantage, "style") + signed_part(Tactics, "tactics");
    return text + signed_part(-static_cast<int>(std::lround(Tired)), "tired");
}

sStrength strength(const sGirl& girl) { return strength(girl, style(girl)); }

sStrength strength(const sGirl& girl, EStyle hers) {
    sStrength result;
    const sGear worn = gear(girl, hers);
    result.Skills = skills(girl, hers);
    result.Experience = experience(girl);
    result.Weapon = worn.WeaponPoints;
    result.Armor = worn.ArmorPoints;
    result.Tactics = TACTICS_POINTS * std::clamp(girl.m_Gladiator.Tactics, -1, 1);
    result.Tired = std::max(0, girl.tiredness() - 50) / 5.0 + std::max(0, 60 - girl.health()) / 6.0;
    if (data(hers).Magic) result.Tired += std::max(0, 30 - girl.mana()) / 3.0;
    return result;
}

sStrength strength(const sGirl& girl, const sArenaOpponent& opponent) {
    sStrength result = strength(girl);
    result.Advantage = advantage(style(girl), valid(opponent.Style));
    return result;
}

double strength(const sArenaOpponent& opponent) {
    return opponent.Skills * (0.5 + 0.5 * opponent.Experience / 100.0) + opponent.Gear;
}

double win_chance(double lead) { return 1.0 / (1.0 + std::pow(10.0, -lead / 40.0)); }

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

sArenaOpponent find_opponent(const sGirl& girl) {
    const auto hers = strength(girl);
    const double rested = hers.total() - hers.Tactics + hers.Tired;
    int women = 0;
    for (const auto& level : LEVELS) women += level.Weight;
    sArenaOpponent closest;
    for (int i = 0; i < KNOWN_FIGHTERS; ++i) {
        int pick = g_Dice.random(women), level = 0;
        while (pick >= LEVELS[level].Weight) pick -= LEVELS[level++].Weight;
        auto other = draw_opponent(ELevel(level));
        if (closest.Name.empty() || std::abs(strength(other) - rested) < std::abs(strength(closest) - rested)) {
            closest = std::move(other);
        }
    }
    return closest;
}

const sArenaOpponent& opponent(sGirl& girl) {
    auto& her = girl.m_Gladiator;
    if (her.Opponent.Name.empty() || this_week() - her.Opponent.Week > OPPONENT_WAITS) {
        const sOwnDice dice(static_cast<unsigned>(girl.GetID() * 1000003u + this_week() * 7919u + her.Wins + her.Losses));
        her.Opponent = find_opponent(girl);
    }
    return her.Opponent;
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
double wound_chance(const sGirl& girl, bool won) {
    double chance = won ? 0.01 : 0.05;
    if (style(girl) == IRONCLAD) chance /= 2;
    if (girl.m_Gladiator.Tactics > 0) chance *= 3;
    if (girl.m_Gladiator.Tactics < 0) chance /= 3;
    return chance * through_armor(girl);
}

sResult fight(sGirl& girl, const sArenaOpponent& opponent, bool beast) {
    settle(girl);
    auto& her = girl.m_Gladiator;
    sResult result;
    result.Hers = strength(girl, opponent).total();
    result.Others = strength(opponent);
    result.Chance = win_chance(result.Hers - result.Others);
    result.Won = g_Dice.randomd(1.0) < result.Chance;
    result.Wounded = g_Dice.randomd(1.0) < wound_chance(girl, result.Won);
    ++(result.Won ? her.Wins : her.Losses);

    // what she can lose of her health; nobody dies in the arena
    constexpr int LEAST_HEALTH = 5, WOUNDED_TO = 30;
    const double bruises = (result.Won ? g_Dice.closed_uniform(3, 10) : g_Dice.closed_uniform(10, 22)) * through_armor(girl);
    girl.health(-std::clamp(static_cast<int>(std::lround(bruises)), 0, std::max(0, girl.health() - LEAST_HEALTH)));
    if (result.Wounded) {
        her.HealedWeek = this_week() + WOUND_WEEKS + 1;
        if (girl.health() > WOUNDED_TO) girl.health(WOUNDED_TO - girl.health());
        girl.add_temporary_trait(traits::BRUISES, WOUND_WEEKS);
    }

    her.Experience = std::min(100.0, her.Experience + experience_gain(her.Experience, result.Won, result.Others - result.Hers) *
                                                      pupil_factor(girl) * (beast ? 0.5 : 1.0));
    return result;
}

bool wounded(const sGirl& girl) { return weeks_wounded(girl) > 0; }

int weeks_wounded(const sGirl& girl) { return std::max(0, girl.m_Gladiator.HealedWeek - this_week()); }

bool is_fight(JOBS job) { return job == JOB_FIGHTARENAGIRLS || job == JOB_FIGHTBEASTS; }

sOutlook outlook(sGirl& girl, JOBS job) {
    sOutlook result;
    if (job == JOB_FIGHTBEASTS) {
        constexpr int STEPS = 20;
        const double hers = strength(girl).total();
        for (int i = 0; i < STEPS; ++i) {
            const double beast = WEAKEST_BEAST + (i + 0.5) * (STRONGEST_BEAST - WEAKEST_BEAST) / STEPS;
            result.Wins += win_chance(hers - beast) / STEPS;
        }
    } else {
        const auto& other = opponent(girl);
        result.Wins = win_chance(strength(girl, other).total() - strength(other));
    }
    result.Wound = result.Wins * wound_chance(girl, true) + (1 - result.Wins) * wound_chance(girl, false);
    return result;
}

std::string percent_text(double chance) {
    if (chance < 0.01) return "under 1 %";
    return "about " + std::to_string(std::lround(100 * chance)) + " %";
}

double spectators(double hers, double others) { return std::pow(std::max(0.0, (hers + others) / 2), 1.25) / 1.7; }

double appeal(const sGirl& girl) {
    return std::clamp(1.0 + (girl.fame() + girl.beauty() - 100) / 500.0 + girl.get_trait_modifier("work.fightarena") / 100.0,
                      0.5, 1.4);
}
} // namespace gladiators

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    const char* style_id(int style) { return style >= 0 && style < gladiators::NUM_STYLES ? gladiators::data(gladiators::EStyle(style)).Id : ""; }

    int style_from(const tinyxml2::XMLElement& element, const char* attribute) {
        const char* id = element.Attribute(attribute);
        for (int i = 0; id && i < gladiators::NUM_STYLES; ++i) {
            if (std::string(id) == style_id(i)) return i;
        }
        return gladiators::NO_STYLE;
    }
}

void sGladiator::save(tinyxml2::XMLElement& girl) const {
    // most girls never see the arena
    if (Style < 0 && Experience < 0 && Tactics == 0 && Opponent.Name.empty()) return;
    auto& element = PushNewElement(girl, "Gladiator");
    if (Style >= 0) element.SetAttribute("Style", style_id(Style));
    if (NewStyle >= 0) {
        element.SetAttribute("NewStyle", style_id(NewStyle));
        element.SetAttribute("StyleWeeks", StyleWeeks);
        element.SetAttribute("StyleWeek", StyleWeek);
    }
    if (Experience >= 0) element.SetAttribute("Experience", Experience);
    if (Tactics != 0) element.SetAttribute("Tactics", Tactics);
    if (HealedWeek > 0) element.SetAttribute("HealedWeek", HealedWeek);
    if (Wins > 0) element.SetAttribute("Wins", Wins);
    if (Losses > 0) element.SetAttribute("Losses", Losses);
    if (Opponent.Name.empty()) return;
    auto& other = PushNewElement(element, "Opponent");
    other.SetAttribute("Name", Opponent.Name.c_str());
    other.SetAttribute("Style", style_id(Opponent.Style));
    other.SetAttribute("Skills", Opponent.Skills);
    other.SetAttribute("Experience", Opponent.Experience);
    other.SetAttribute("Gear", Opponent.Gear);
    other.SetAttribute("Free", Opponent.Free);
    other.SetAttribute("Week", Opponent.Week);
}

void sGladiator::load(const tinyxml2::XMLElement& girl) {
    *this = sGladiator{};
    const auto* element = girl.FirstChildElement("Gladiator");
    if (!element) return;
    Style = style_from(*element, "Style");
    NewStyle = style_from(*element, "NewStyle");
    StyleWeeks = element->IntAttribute("StyleWeeks", 0);
    StyleWeek = element->IntAttribute("StyleWeek", -1);
    Experience = element->DoubleAttribute("Experience", -1);
    Tactics = element->IntAttribute("Tactics", 0);
    HealedWeek = element->IntAttribute("HealedWeek", 0);
    Wins = element->IntAttribute("Wins", 0);
    Losses = element->IntAttribute("Losses", 0);
    const auto* other = element->FirstChildElement("Opponent");
    if (!other || !other->Attribute("Name")) return;
    Opponent.Name = other->Attribute("Name");
    Opponent.Style = style_from(*other, "Style");
    Opponent.Skills = other->DoubleAttribute("Skills", 0);
    Opponent.Experience = other->DoubleAttribute("Experience", 0);
    Opponent.Gear = other->IntAttribute("Gear", 0);
    Opponent.Free = other->BoolAttribute("Free", false);
    Opponent.Week = other->IntAttribute("Week", 0);
}
