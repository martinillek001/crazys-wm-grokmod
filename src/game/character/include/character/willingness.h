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

#ifndef WM_WILLINGNESS_H
#define WM_WILLINGNESS_H

#include <string>
#include "Constants.h"

class sGirl;

/*!
 * \brief One willingness for every job, event and order.
 * \details Her willingness W is a single number:
 *     W = 0.6 obedience + 0.2 happiness + 0.15 max(love, fear) - (spirit - 50) / 5 + enjoyment / 3
 *         + trait modifiers `willing` and `willing:<level>` - 10 when exhausted (+ (lust - 50) / 10 from level 3 on)
 * Each intensity level of the study has a threshold (0 service 15, 1 flirt 30, 2 teasing 45, 3 sexual touch 60,
 * 4 sex 70); from level 2 on her dignity adds max(0, dignity) / 5, extreme content 15 and some jobs a bit more (the
 * street 10). Below the threshold she refuses in 3% of the shifts for every missing point, at most 90%.
 * Fear of danger is a separate check for combat jobs: her courage against the danger of the job.
 */
namespace willingness {
    constexpr int NUM_LEVELS = 5;
    constexpr int LEVEL_THRESHOLD[NUM_LEVELS] = {15, 30, 45, 60, 70};
    constexpr int EXTREME_THRESHOLD = 15;       ///< added to the threshold of extreme content
    constexpr int DIGNITY_FROM_LEVEL = 2;       ///< from this level on, dignity raises the threshold
    constexpr int LUST_FROM_LEVEL = 3;          ///< from this level on, lust changes her willingness
    constexpr int PERCENT_PER_POINT = 3;        ///< refuse chance for each missing point
    constexpr int MAX_CHANCE = 90;              ///< she never refuses for sure
    constexpr int EXHAUSTED_TIREDNESS = 80;     ///< above this tiredness she is less willing
    constexpr int EXHAUSTED_PENALTY = 10;

    /// What a job, an event or an order asks of her.
    struct sDemand {
        int Level = 0;                              ///< intensity level 0..4
        int Extra = 0;                              ///< added to the threshold (the street: 10)
        bool Extreme = false;                       ///< extreme content (bondage, beasts, ...): +15
        int Danger = 0;                             ///< combat jobs: the courage she needs; 0 means no fear check
        EActivity Primary = EActivity::GENERIC;     ///< the activities whose enjoyment counts
        EActivity Secondary = EActivity::GENERIC;
    };

    /// The part of her willingness that is missing most, as shown to the player.
    enum class EReason {
        NONE, OBEDIENCE, HAPPINESS, DIGNITY, SPIRIT, DISLIKE, LUST, TRAITS, HATE, EXHAUSTED, FEAR
    };

    struct sResult {
        int Score = 0;          ///< her willingness W
        int Threshold = 0;      ///< what the demand needs
        int Missing = 0;        ///< max(0, Threshold - Score), rounded up
        double MissingExact = 0; ///< the same before rounding; the chance and the cost use it
        int WillChance = 0;     ///< percent per shift that she refuses because she does not want to
        int Courage = 0;        ///< combat jobs: her courage
        int FearMissing = 0;    ///< max(0, Danger - Courage)
        int FearChance = 0;     ///< percent per shift that she refuses because she is afraid
        int Chance = 0;         ///< both together
        EReason Reason = EReason::NONE;

        // the parts of W and of the threshold, for the debug message
        int Obedience = 0, Happiness = 0, Bond = 0, Spirit = 0, Enjoyment = 0, Lust = 0, Traits = 0, Exhausted = 0;
        int Dignity = 0;
    };

    /// Her willingness and refuse chance for `demand`. Uses no random numbers.
    sResult evaluate(const sGirl& girl, const sDemand& demand);

    /// The intensity level of an activity, for orders and events that only name the activity.
    int level_of(EActivity action);

    /// A demand for an order or event of this activity; `extra` is added to the threshold.
    sDemand demand_for(EActivity action, int extra = 0);

    /// Short English text for the reason, e.g. "ashamed (dignity)".
    const char* reason_text(EReason reason);

    /// "30% - ashamed (dignity)", or "0%" when she does not refuse.
    std::string describe(const sResult& result);

    /// Whether the player can make her work against her will (slaves only).
    bool can_be_forced(const sGirl& girl);

    /// Whether she works against her will because the player set it.
    bool is_forced(const sGirl& girl);

    /// She worked against her will: -0.2 happiness and +0.1 fear for every missing point. The fractions are applied
    /// with the matching chance, so that the values stay whole numbers. Returns the happiness she lost.
    int apply_forced_cost(sGirl& girl, const sResult& result);
}

#endif //WM_WILLINGNESS_H
