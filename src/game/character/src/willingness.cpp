/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "character/willingness.h"
#include <algorithm>
#include <cmath>
#include <string>
#include "character/sGirl.h"
#include "cRng.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace willingness {
    namespace {
        int clamp_level(int level) {
            return std::max(0, std::min(NUM_LEVELS - 1, level));
        }

        int enjoyment_of(const sGirl& girl, const sDemand& demand) {
            if (demand.Primary == EActivity::GENERIC)
                return 0;
            int value = girl.enjoyment(demand.Primary);
            if (demand.Secondary != EActivity::GENERIC) {
                value = (2 * value + girl.enjoyment(demand.Secondary)) / 3;
            }
            return value;
        }

        int trait_modifier(const sGirl& girl, int level) {
            std::string name = "willing:" + std::to_string(level);
            return girl.get_trait_modifier("willing") + girl.get_trait_modifier(name.c_str());
        }

        int percent_for(double missing) {
            return std::min(MAX_CHANCE, static_cast<int>(std::lround(PERCENT_PER_POINT * std::max(0.0, missing))));
        }

        /// whole points with probabilistic rounding of the fraction
        int round_randomly(double value) {
            double whole = std::floor(value);
            int result = static_cast<int>(whole);
            if (g_Dice.percent(static_cast<int>(std::lround(100.0 * (value - whole))))) {
                ++result;
            }
            return result;
        }
    }

    sResult evaluate(const sGirl& girl, const sDemand& demand) {
        sResult result;
        const int level = clamp_level(demand.Level);

        // her willingness; the parts are kept exact and only the shown values are rounded
        const double obedience = 0.6 * girl.obedience();
        const double happiness = 0.2 * girl.happiness();
        const double bond = 0.15 * std::max(girl.pclove(), girl.pcfear());
        const double spirit = -(girl.spirit() - 50) / 5.0;
        const double enjoyment = enjoyment_of(girl, demand) / 3.0;
        const double lust = level >= LUST_FROM_LEVEL ? (girl.lust() - 50) / 10.0 : 0.0;
        result.Traits = trait_modifier(girl, level);
        if (girl.tiredness() > EXHAUSTED_TIREDNESS) {
            result.Exhausted = -EXHAUSTED_PENALTY;
        }
        const double score = obedience + happiness + bond + spirit + enjoyment + lust + result.Traits + result.Exhausted;
        result.Obedience = static_cast<int>(std::lround(obedience));
        result.Happiness = static_cast<int>(std::lround(happiness));
        result.Bond = static_cast<int>(std::lround(bond));
        result.Spirit = static_cast<int>(std::lround(spirit));
        result.Enjoyment = static_cast<int>(std::lround(enjoyment));
        result.Lust = static_cast<int>(std::lround(lust));
        result.Score = static_cast<int>(std::lround(score));

        // what the demand needs
        if (level >= DIGNITY_FROM_LEVEL) {
            result.Dignity = std::max(0, girl.dignity()) / 5;
        }
        result.Threshold = LEVEL_THRESHOLD[level] + result.Dignity + demand.Extra +
                           (demand.Extreme ? EXTREME_THRESHOLD : 0);

        result.MissingExact = std::max(0.0, result.Threshold - score);
        result.Missing = static_cast<int>(std::ceil(result.MissingExact));
        result.WillChance = percent_for(result.MissingExact);
        if (girl.has_active_trait(traits::BROKEN_WILL)) {
            result.WillChance = 0;
        }

        // fear of danger, only for combat jobs
        if (demand.Danger > 0) {
            int courage = static_cast<int>(std::lround(0.6 * std::max(girl.combat(), girl.magic()) +
                                                       0.2 * girl.confidence() + 0.1 * girl.obedience()));
            courage += girl.get_trait_modifier(traits::modifiers::FEAR_BONUS) / 2;
            if (girl.health() < 50) {
                courage -= (50 - girl.health()) / 2;
            }
            result.Courage = courage;
            result.FearMissing = std::max(0, demand.Danger - courage);
            result.FearChance = percent_for(result.FearMissing);
        }

        result.Chance = static_cast<int>(std::lround(
                100.0 * (1.0 - (1.0 - result.WillChance / 100.0) * (1.0 - result.FearChance / 100.0))));

        // the reason: the part that would close the gap the most, if it were as good as it can be
        if (result.FearChance > result.WillChance) {
            result.Reason = EReason::FEAR;
        } else if (result.WillChance > 0) {
            std::pair<int, EReason> best{0, EReason::OBEDIENCE};
            auto consider = [&](int gain, EReason reason) {
                if (gain > best.first) best = {gain, reason};
            };
            consider(static_cast<int>(std::lround(0.6 * (100 - girl.obedience()))), EReason::OBEDIENCE);
            consider(static_cast<int>(std::lround(0.2 * (100 - girl.happiness()))), EReason::HAPPINESS);
            consider(result.Dignity, EReason::DIGNITY);
            consider(-result.Bond, EReason::HATE);
            consider(-result.Spirit, EReason::SPIRIT);
            consider(-result.Enjoyment, EReason::DISLIKE);
            consider(-result.Lust, EReason::LUST);
            consider(-result.Traits, EReason::TRAITS);
            consider(-result.Exhausted, EReason::EXHAUSTED);
            result.Reason = best.second;
        }
        return result;
    }

    int level_of(EActivity action) {
        switch (action) {
            case EActivity::TEASING:
                return 2;
            case EActivity::SUBMISSION:
                return 3;
            case EActivity::FUCKING:
                return 4;
            default:
                return 0;
        }
    }

    sDemand demand_for(EActivity action, int extra) {
        sDemand demand;
        demand.Level = level_of(action);
        demand.Extra = extra;
        demand.Primary = action;
        return demand;
    }

    const char* reason_text(EReason reason) {
        switch (reason) {
            case EReason::NONE:      return "";
            case EReason::OBEDIENCE: return "defiant (obedience)";
            case EReason::HAPPINESS: return "unhappy (happiness)";
            case EReason::DIGNITY:   return "ashamed (dignity)";
            case EReason::SPIRIT:    return "headstrong (spirit)";
            case EReason::DISLIKE:   return "dislikes this work";
            case EReason::LUST:      return "not in the mood (lust)";
            case EReason::TRAITS:    return "against her nature (traits)";
            case EReason::HATE:      return "hates you";
            case EReason::EXHAUSTED: return "exhausted";
            case EReason::FEAR:      return "afraid (danger)";
        }
        return "";
    }

    std::string describe(const sResult& result) {
        std::string text = std::to_string(result.Chance) + "%";
        if (result.Chance > 0 && result.Reason != EReason::NONE) {
            text += " - ";
            text += reason_text(result.Reason);
        }
        return text;
    }

    bool can_be_forced(const sGirl& girl) {
        return girl.is_slave();
    }

    bool is_forced(const sGirl& girl) {
        return girl.m_ForcedToWork && can_be_forced(girl);
    }

    int apply_forced_cost(sGirl& girl, const sResult& result) {
        double missing = result.MissingExact + result.FearMissing;
        if (missing <= 0)
            return 0;
        int unhappy = round_randomly(0.2 * missing);
        int fear = round_randomly(0.1 * missing);
        if (unhappy > 0) girl.happiness(-unhappy);
        if (fear > 0) girl.pcfear(fear);
        return unhappy;
    }
}
