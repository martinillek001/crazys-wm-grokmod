/*
 * Copyright 2020-2023, The Pink Petal Development Team.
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

#include <cmath>
#include <algorithm>
#include <array>
#include <utility>
#include "JobData.h"
#include "character/sGirl.h"
#include "xml/util.h"
#include "xml/getattr.h"
#include "utils/streaming_random_selection.hpp"
#include "cGirls.h"
#include "character/sanity.h"
#include "IGame.h"
#include "traits/ITraitsManager.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "jobs.h"
#include "cGirlShift.h"

namespace settings {
    extern const char* USER_SHOW_NUMBERS;
}

float cJobPerformance::eval(const sGirl& girl, bool estimate, float extra_value, float extra_weight) const {
    float performance = 0.f;
    float weights = 1e-5f;
    for(auto& fac : Factors) {
        float add = std::max(fac.Minimum, std::min(fac.Maximum, (float)girl.get_attribute(fac.Source)));
        add = 100.f * (add - fac.Minimum) / (fac.Maximum - fac.Minimum);
        performance += add * fac.Weight;
        weights += fac.Weight;
    }
    if(extra_weight > 0.f) {
        // a factor the job knows only during the work, e.g. the skill of the act a customer asks the whore for
        performance += std::max(0.f, std::min(100.f, extra_value)) * extra_weight;
        weights += extra_weight;
    }

    performance = 2 * performance / weights;
    performance += cGirls::level_performance_bonus(girl.level());
    // an unstable mind gets in the way of any work
    performance -= sanity::performance_penalty(girl);

    if (!estimate)
    {
        float t = girl.tiredness() - 80;
        if (t > 0)
            performance -= (t + 2) * (t / 3);
        float h = 25.f - girl.health();
        if (h > 0)
            performance -= (h + 2) * (h / 3.f);
    }

    // the direct bonuses of her traits count up to +30 together (the job analysis); penalties count in full
    float bonus = 0.f, penalty = 0.f;
    for(const auto& mod : TraitMod) {
        int positive = girl.get_trait_modifier_bonus(mod.Trait.c_str());
        int negative = girl.get_trait_modifier(mod.Trait.c_str()) - positive;
        float b = positive * mod.Weight, p = negative * mod.Weight;
        // a negative weight turns a bonus into a penalty
        if(mod.Weight < 0) std::swap(b, p);
        bonus += b;
        penalty += p;
    }
    performance += std::min(bonus, MAX_TRAIT_BONUS) + penalty;
    performance = std::max(performance, 0.f);

    return performance;
}

void cJobPerformance::load(const tinyxml2::XMLElement& source, const std::string& prefix) {
    for(const auto& stat_skill : IterateChildElements(source, "Factor")) {
        float weight = stat_skill.FloatAttribute("Weight", 1.0);
        float min = stat_skill.FloatAttribute("Min", 0);
        float max = stat_skill.FloatAttribute("Max", 100);
        if(stat_skill.Attribute("Stat")) {
            auto stat = get_stat_id(GetStringAttribute(stat_skill, "Stat"));
            Factors.push_back({stat, weight, min, max});
        } else {
            auto skill = get_skill_id(GetStringAttribute(stat_skill, "Skill"));
            Factors.push_back({skill, weight, min, max});
        }
    }

    std::string mod_name = prefix + ".performance";
    if(g_Game->traits().load_modifier(source, mod_name)) {
        TraitMod.push_back(sTraitMod{mod_name, 1.f});
    }
    for(const auto& mod : IterateChildElements(source, "Mod")) {
        TraitMod.push_back(sTraitMod{mod.GetText(), mod.FloatAttribute("Weight", 1.f)});
    }
}

void cJobGains::apply(cGirlShift& shift, const std::vector<sPractice>& extra) const {
    auto& girl = shift.girl();

    // Improve stats
    int xp = XP, skill = Skill;
    enum LearningAbility {
        SLOW, NORMAL, QUICK
    } learner = NORMAL;

    shift.data().DebugMessage << "\nGains: ";

    if (girl.has_active_trait(traits::QUICK_LEARNER))        { xp += 3; learner = QUICK; }
    else if (girl.has_active_trait(traits::SLOW_LEARNER))    { xp -= 3; learner = SLOW; }

    if(XP <= 0 && Gains.empty() && Practice.empty() && extra.empty()) {
        // a job without gains (it trains in its own code), only the traits
        gain_traits(shift);
        return;
    }

    int gain_xp = shift.uniform(xp/2, xp);
    girl.exp(gain_xp);
    shift.data().EventMessage << "She gained: \n" << "  " << gain_xp << " Exp.";
    if(g_Game->settings().get_bool(settings::USER_SHOW_NUMBERS)) {
        shift.data().EventMessage << " (" << girl.exp() << ")";
    }
    shift.data().EventMessage << "\n";
    shift.data().DebugMessage << " XP: [" << xp/2 << ", " << xp << "] -> " << gain_xp << "\n";

    if(!Gains.empty()) {
        // TODO something without dynamic memory allocation would be better here I think
        std::unordered_map<StatSkill, int> accumulated_gains;
        while (skill > 0) {
            RandomSelector<const sWeightedStatSkill> target;
            for (auto& factor: Gains) {
                // higher chance of selection for skills below minimum
                float weight = factor.Weight;
                if(girl.get_attribute(factor.Source) < factor.Minimum) {
                    weight *= 2;
                }
                target.process(&factor, weight);
            }

            auto gain = target.selection();
            if(gain) {
                int amount = 1;
                skill -= amount;
                int current_value = girl.get_attribute(gain->Source);

                shift.data().DebugMessage << " Selected " << get_stat_skill_name(gain->Source)
                    << ": max=" << gain->Maximum << ", val=" << current_value << "\n";

                // 66% slowdown of learning above maximum
                if( current_value > gain->Maximum && g_Dice.percent(66)) {
                    amount = 0;
                    shift.data().DebugMessage << " No gain because maximum is exceeded\n";
                }

                // for skills, quick/slow learner makes a difference
                if(gain->Source.index() == 1) {
                    if(learner == SLOW && g_Dice.percent(33)) {
                        amount = 0;
                        shift.data().DebugMessage << " No gain because Slow Learner\n";
                    } else if (learner == QUICK && g_Dice.percent(33)) {
                        amount *= 2;
                        shift.data().DebugMessage << " Double gain because Quick Learner\n";
                    }
                }

                // receive the accumulated gains
                if(amount > 0) {
                    auto found = accumulated_gains.find(gain->Source);
                    if(found != accumulated_gains.end()) {
                        found->second += amount;
                    } else {
                        accumulated_gains[gain->Source] = amount;
                    }
                }
            }
        }

        for(auto [gain, amount]: accumulated_gains) {
            int new_value = girl.update_attribute(gain, amount);
            shift.data().EventMessage << "  " << amount << " " << get_stat_skill_name(gain);
            if(g_Game->settings().get_bool(settings::USER_SHOW_NUMBERS)) {
                shift.data().EventMessage << " (" << new_value << ")";
            }
            shift.data().EventMessage << "\n";
        }
    }

    const auto practise = [&](const sPractice& entry) {
        int amount = practice::apply(girl, entry.Target, entry.Main, shift.rng());
        shift.data().DebugMessage << " Practice " << get_stat_skill_name(entry.Target) << ": +"
                                  << practice::expected_gain(girl, entry.Target, entry.Main) << " -> " << amount << "\n";
        if(amount > 0) {
            shift.data().EventMessage << "  " << amount << " " << get_stat_skill_name(entry.Target);
            if(g_Game->settings().get_bool(settings::USER_SHOW_NUMBERS)) {
                shift.data().EventMessage << " (" << girl.get_attribute(entry.Target) << ")";
            }
            shift.data().EventMessage << "\n";
        }
    };
    for(const auto& entry : Practice) practise(entry);
    for(const auto& entry : extra) practise(entry);

    gain_traits(shift);
}

namespace income {
    double multiplier(double performance) {
        static constexpr std::array<std::pair<double, double>, 8> CURVE = {{
            {0, 0.1}, {40, 0.25}, {70, 0.55}, {100, 1.0}, {145, 1.5}, {185, 2.0}, {245, 3.0}, {350, 4.0}
        }};
        if(performance <= CURVE.front().first) return CURVE.front().second;
        for(std::size_t i = 1; i < CURVE.size(); ++i) {
            if(performance <= CURVE[i].first) {
                auto [x0, y0] = CURVE[i - 1];
                auto [x1, y1] = CURVE[i];
                return y0 + (y1 - y0) * (performance - x0) / (x1 - x0);
            }
        }
        return CURVE.back().second;
    }

    int shift_income(int weekly_base, double performance) {
        return static_cast<int>(std::lround(weekly_base * multiplier(performance) / 2.0));
    }
}

namespace practice {
    namespace {
        const char* target_name(StatSkill target) {
            return get_stat_skill_name(target);
        }

        int base_value(const sGirl& girl, StatSkill target) {
            if(auto* skill = std::get_if<SKILLS>(&target)) {
                return girl.get_base_skill(*skill);
            }
            return girl.get_base_stat(std::get<STATS>(target));
        }
    }

    double multiplier(const sGirl& girl, StatSkill target) {
        double factor = 1.0;
        if (girl.has_active_trait(traits::QUICK_LEARNER)) {
            factor = 1.5;
        } else if (girl.has_active_trait(traits::SLOW_LEARNER)) {
            factor = 0.6;
        }
        std::string modifier = std::string("practice:") + target_name(target);
        factor *= 1.0 + girl.get_trait_modifier(modifier.c_str()) / 100.0;
        return std::max(0.0, factor);
    }

    int limit(const sGirl& girl, StatSkill target, bool main) {
        const sCurve& curve = main ? MAIN : SLOW;
        int value = curve.Limit;
        if(auto* skill = std::get_if<SKILLS>(&target)) {
            value += girl.get_trait_skill_cap_modifier(*skill);
        }
        return std::max(0, std::min(100, value));
    }

    double expected_gain(const sGirl& girl, StatSkill target, bool main) {
        const sCurve& curve = main ? MAIN : SLOW;
        int room = limit(girl, target, main) - base_value(girl, target);
        if(room <= 0) return 0.0;
        return std::min(curve.MaxGain, curve.Rate * room / 100.0) * multiplier(girl, target);
    }

    std::vector<sPractice> load(const tinyxml2::XMLElement& source) {
        std::vector<sPractice> result;
        for(const auto& practice_el : IterateChildElements(source, "Practice")) {
            sPractice entry;
            if(practice_el.Attribute("Skill")) {
                entry.Target = get_skill_id(GetStringAttribute(practice_el, "Skill"));
            } else {
                entry.Target = get_stat_id(GetStringAttribute(practice_el, "Stat"));
            }
            entry.Main = practice_el.BoolAttribute("Main", false);
            result.push_back(entry);
        }
        return result;
    }

    int apply(sGirl& girl, StatSkill target, bool main, cRng& rng) {
        double gain = expected_gain(girl, target, main);
        if(gain <= 0.0) return 0;
        int amount = static_cast<int>(std::floor(gain));
        if(rng.percent(static_cast<int>(std::lround(100.0 * (gain - amount))))) {
            ++amount;
        }
        if(amount <= 0) return 0;

        int before = base_value(girl, target);
        if(auto* skill = std::get_if<SKILLS>(&target)) {
            if(main) {
                // the level cap of the skill does not hold back the main skill of her job
                int value = std::min(before + amount, std::max(before, limit(girl, target, main)));
                girl.set_skill_direct(*skill, value);
            } else {
                girl.upd_skill(*skill, amount);
            }
        } else {
            girl.upd_base_stat(std::get<STATS>(target), amount, false);
        }
        return base_value(girl, target) - before;
    }
}

namespace {
    int lin_factor(int value, int lower, int upper) {
        if(value < lower)
            return 0;
        if(value < upper) {
            return std::max(10, (100 * (value - lower)) / (upper - lower));
        }
        return 100;
    }
}

sTraitChange::sTraitChange(bool g, std::string trait, std::string message, EEventType e) :
    Gain(g), TraitName(std::move(trait)), Message(std::move(message)), EventType(e) {
    if(EventType == EVENT_NONE) {
        EventType = Gain ? EVENT_GAIN_TRAIT : EVENT_LOSE_TRAIT;
    }
}

void cJobGains::gain_traits(cGirlShift& shift) const {
    gain_traits(shift.girl(), shift.performance(), &shift.data().DebugMessage);
}

void cJobGains::gain_traits(sGirl& girl, int performance, std::ostream* debug) const {
    for(auto& trait : TraitChanges) {
        if(debug) *debug << " Trait " << trait.TraitName << "\n";
        int amount = 0;
        for(auto& change : trait.ChangeAmounts) {
            if(!g_Dice.percent(change.Chance)) {
                if(debug) *debug << "  discarding (" << change.Chance << "%).\n";
                continue;
            }
            int base = change.BaseAmount;
            int factor = lin_factor(performance, change.PerformanceRequirementMin, change.PerformanceRequirementMax);

            for(auto& cond : change.Conditions) {
                int new_factor = check_condition_fraction(cond, girl);
                if(new_factor > 0 && new_factor < 10)
                    new_factor = 10;
                factor = std::min(factor, new_factor);
            }

            if(debug) *debug << "  base: " << base << ", factor: " << factor << "\n";
            amount += (factor * base) / 100;
        }
        if(amount <= 0)
            continue;

        if(trait.Gain) {
            // only gain traits that are not currently blocked.
            if(!girl.raw_traits().is_trait_blocked(trait.TraitName.c_str())) {
                cGirls::PossiblyGainNewTrait(girl, trait.TraitName, amount, trait.Message, EImageBaseType::PROFILE,
                                             trait.EventType);
            }
        } else {
            cGirls::PossiblyLoseExistingTrait(girl, trait.TraitName, amount, trait.Message, EImageBaseType::PROFILE, trait.EventType);
        }
    }
}

namespace {
    sTraitChange::sChangeAmount load_change_amount(const tinyxml2::XMLElement& element) {
        sTraitChange::sChangeAmount amount;
        amount.BaseAmount = GetIntAttribute(element, "Value");
        amount.Chance = element.IntAttribute("Chance", 100);

        for(auto& cond_el : IterateChildElements(element, "TraitChangeCondition")) {
            int lower = -1;
            int upper = -1;
            if(cond_el.Attribute("Value")) {
                int val = GetIntAttribute(cond_el, "Value");
                lower = val;
                upper = val;
            } else {
                lower = GetIntAttribute(cond_el, "Lower");
                upper = GetIntAttribute(cond_el, "Upper");
            }
            std::string what = GetStringAttribute(cond_el, "What");
            if(what == "JobPerformance") {
                amount.PerformanceRequirementMin = lower;
                amount.PerformanceRequirementMax = upper;
            } else {
                amount.Conditions.push_back(sAttributeCondition{get_stat_skill_id(what), lower, upper, sAttributeCondition::AT_LEAST});
            }
        }
        return amount;
    };
}

void cJobGains::load(const tinyxml2::XMLElement& source) {
    XP = GetIntAttribute(source, "XP");
    Skill = GetIntAttribute(source, "Skill");

    auto load_trait_change = [&](const tinyxml2::XMLElement& element, bool gain) {
        std::string trait = GetStringAttribute(element, "Trait");
        auto* msg_el = element.FirstChildElement("Text");
        std::string message = (gain ? "${name} has gained the trait " : "${name} has lost the trait ") + trait;
        if(msg_el) {
            // TODO trim
            message = msg_el->GetText();
        }

        auto event_type = (EEventType)element.IntAttribute("Event", EVENT_NONE);
        TraitChanges.emplace_back(gain, trait, message, event_type);
        g_Game->traits().lookup(trait.c_str());  // Check that trait exists
        for(auto& amount_el : IterateChildElements(element, "TraitChangeAmount")) {
            TraitChanges.back().ChangeAmounts.push_back(load_change_amount(amount_el));
        }
        if(TraitChanges.back().ChangeAmounts.empty()) {
            throw std::runtime_error("Missing <Amount> for trait change element");
        }
    };

    for(const auto& trait_change : IterateChildElements(source, "GainTrait")) {
        load_trait_change(trait_change, true);
    }

    for(const auto& trait_change : IterateChildElements(source, "LoseTrait")) {
        load_trait_change(trait_change, false);
    }

    // growth by practice: <Practice Skill="Service" Main="true"/>, <Practice Stat="Charisma"/>
    Practice = practice::load(source);

    for(const auto& stat_skill : IterateChildElements(source, "Skill")) {
        float weight = stat_skill.FloatAttribute("Weight", 1.0);
        float min = stat_skill.FloatAttribute("Min", -100);
        float max = stat_skill.FloatAttribute("Max", 100);
        auto skill = get_skill_id(GetStringAttribute(stat_skill, "Name"));
        Gains.push_back({skill, weight, min, max});
    }

    for(const auto& stat_skill : IterateChildElements(source, "Stat")) {
        float weight = stat_skill.FloatAttribute("Weight", 1.0);
        float min = stat_skill.FloatAttribute("Min", -100);
        float max = stat_skill.FloatAttribute("Max", 100);
        auto skill = get_stat_id(GetStringAttribute(stat_skill, "Name"));
        Gains.push_back({skill, weight, min, max});
    }
}

bool is_refused(ECheckWorkResult result) {
    switch (result) {
        case ECheckWorkResult::REFUSE_HATE:
        case ECheckWorkResult::REFUSE_DIGNITY:
        case ECheckWorkResult::REFUSE_FEAR:
        case ECheckWorkResult::REFUSE_HORNY:
        case ECheckWorkResult::REFUSES:
            return true;
        default:
            return false;
    }
}

bool is_impossible(ECheckWorkResult result) {
    switch (result) {
        case ECheckWorkResult::IMPOSSIBLE:
        case ECheckWorkResult::INVALID:
            return true;
        default:
            return false;
    }
}