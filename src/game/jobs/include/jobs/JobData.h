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

#ifndef WM_JOBDATA_H
#define WM_JOBDATA_H

#include <iosfwd>
#include <string>
#include <vector>

#include "Constants.h"
#include "sAttributeCondition.h"

namespace tinyxml2 {
    class XMLElement;
}

class cGirlShift;
class cRng;
class sGirl;
using StatSkill = std::variant<STATS, SKILLS>;

struct sWeightedStatSkill {
    StatSkill Source;
    float Weight  = 1.f;
    float Minimum = -100.f;
    float Maximum = 100.f;
};

class cJobPerformance {
public:
    /// The direct performance bonuses of her traits together count up to this much.
    static constexpr float MAX_TRAIT_BONUS = 30.f;
    /// Performance: 2x the weighted average of the factors (0..200), plus 3 a level up to level 10, plus the trait
    /// bonuses (at most +30). `extra_value` (0..100) with `extra_weight` is one more factor that only the job knows.
    float eval(const sGirl& girl, bool estimate, float extra_value = 0.f, float extra_weight = 0.f) const;
    void load(const tinyxml2::XMLElement& source, const std::string& prefix);
private:
    struct sTraitMod {
        std::string Trait;
        float Weight = 1.f;
    };

    std::vector<sTraitMod>           TraitMod;   //!< Name of the trait modifier
    std::vector<sWeightedStatSkill>  Factors;    //!< List of stat/skill influences
};

struct sTraitChange {
    // explicit constructor needed for mingw
    sTraitChange(bool g, std::string trait, std::string message, EEventType e = EVENT_NONE);
    // target change
    bool Gain;
    std::string TraitName;

    struct sChangeAmount {
        int BaseAmount;
        int PerformanceRequirementMin = -1000;
        int PerformanceRequirementMax = -1000;
        int Chance = 100;
        std::vector<sAttributeCondition> Conditions;
    };

    // message
    std::string Message;
    EEventType EventType;

    std::vector<sChangeAmount> ChangeAmounts;
};

/**
 * Earnings by performance (the job analysis): one curve M for all jobs. M is 1 at grade C (100), a quarter at E (40),
 * 2 at A (185), 3 at S (245) and 4 at I (350); between the points it is a straight line. A job earns its base at grade C
 * (per week, two shifts) times M.
 */
namespace income {
    double multiplier(double performance);
    /// the earnings of one shift: half the weekly base at grade C, times M
    int shift_income(int weekly_base, double performance);
}

/*!
 * \brief Growth by practice (the job analysis before stage 2a).
 * \details She gets better at what she does: quickly while she is bad at it, slowly once she is good, and never in big
 * jumps. Per worked shift she gains min(MaxGain, Rate * (Limit - value) / 100) times her learning multiplier; the
 * fraction is gained with the matching chance, so the values stay whole numbers. The main skill of a job learns up to
 * 90 and is not held back by the level cap of the skill; the slow attributes learn up to 70 and keep their caps.
 */
namespace practice {
    struct sCurve {
        double Rate;
        int Limit;
        double MaxGain;
    };
    constexpr sCurve MAIN = {2.5, 90, 1.5};     ///< the main skill of the job
    constexpr sCurve SLOW = {0.6, 70, 0.3};     ///< the slow attributes of the job

    /// Quick Learner 1.5, Slow Learner 0.6, times 1 + practice:<name> / 100 from her traits.
    double multiplier(const sGirl& girl, StatSkill target);
    /// How far practice can take her: the limit of the curve, for skills with the skill-cap modifiers of her traits.
    int limit(const sGirl& girl, StatSkill target, bool main);
    /// The expected gain of one shift, before rounding.
    double expected_gain(const sGirl& girl, StatSkill target, bool main);
    /// One shift of practice; returns the points she gained.
    int apply(sGirl& girl, StatSkill target, bool main, cRng& rng);
}

struct sPractice {
    StatSkill Target;
    bool Main = false;
};

namespace practice {
    /// The `<Practice Skill="Service" Main="true"/>` and `<Practice Stat="Charisma"/>` children of the element.
    std::vector<sPractice> load(const tinyxml2::XMLElement& source);
}

class cJobGains {
public:
    /// The gains of the shift; `extra` is what she practised in this shift besides the job's own practice (the
    /// actress practises the genre of her play).
    void apply(cGirlShift& shift, const std::vector<sPractice>& extra = {}) const;
    void load(const tinyxml2::XMLElement& source);
    const std::vector<sPractice>& practice() const { return Practice; }
    /// The traits the job may give her or take from her for a shift done with this performance; `debug` takes the
    /// notes of the debug log. A girl of a rival works without a shift of a building (rival_girls::work_week).
    void gain_traits(sGirl& girl, int performance, std::ostream* debug = nullptr) const;
private:
    void gain_traits(cGirlShift& shift) const;

    int XP    = 0;                                      //!< Amount of experience points gained
    int Skill = 0;                                      //!< Amount of gains for stats/skills
    std::vector<sWeightedStatSkill>  Gains;             //!< List of stat/skill influences
    std::vector<sPractice>           Practice;          //!< What she learns by practice (see practice::apply)
    std::vector<sTraitChange>        TraitChanges;      //!< List of potential Trait gains/losses
};

struct sJobPleasureData {
    int Amount = 0;                             // Determines the influence of lust
    SKILLS Skill = SKILLS::NUM_SKILLS;          // Which sex skill is required
    int SkillMin = 0;                           // Minimum skill to have so it is pleasurable
    int BaseValue = 0;                          // Base value if there is no lust at all
};


#endif //WM_JOBDATA_H
