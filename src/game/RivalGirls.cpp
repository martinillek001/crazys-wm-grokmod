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

#include "RivalGirls.h"
#include "Poaching.h"
#include <algorithm>
#include <array>
#include "IGame.h"
#include "Takeover.h"
#include "cGirls.h"
#include "cRng.h"
#include "character/sGirl.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "character/obedience.h"
#include "character/predicates.h"
#include "jobs/JobData.h"
#include "jobs/IGenericJob.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"

namespace rival_girls {

double performance(const sGirl& girl) {
    const IGenericJob* job = g_Game ? g_Game->job_manager().get_job(JOB_WHOREBROTHEL) : nullptr;
    return job ? job->GetPerformance(girl, true) : 0.0;
}

int grade(const sGirl& girl) {
    return establishment::grade_of(performance(girl));
}

double max_multiplier(establishment::EClass c) {
    switch (c) {
        case establishment::EClass::DIVE:      return 1.0;
        case establishment::EClass::TOWNHOUSE: return 2.0;
        default:                               return 1000.0;
    }
}

int weekly_income(const sGirl& girl, establishment::EClass c) {
    const double p = performance(girl);
    const double m = std::min(max_multiplier(c), income::multiplier(p));
    return static_cast<int>(WHORE_BASE * m * establishment::price_factor(c, p) * WORK_PERCENT / 100.0 + 0.5);
}

int weekly_income(const cGirlPool& girls, establishment::EClass c) {
    int total = 0;
    girls.visit([&](const sGirl& girl) { total += weekly_income(girl, c); });
    return total;
}

int accommodation(establishment::EClass c) {
    switch (c) {
        case establishment::EClass::DIVE:      return 1;
        case establishment::EClass::TOWNHOUSE: return 2;
        default:                               return 3;
    }
}

int upkeep(const sGirl& girl, establishment::EClass c) {
    return (girl.is_slave() ? 0 : 15) + 10 * (accommodation(c) + 1);
}

int upkeep(const cGirlPool& girls, establishment::EClass c) {
    int total = 0;
    girls.visit([&](const sGirl& girl) { total += upkeep(girl, c); });
    return total;
}

int net_income(const sGirl& girl, establishment::EClass c) {
    return weekly_income(girl, c) - upkeep(girl, c);
}

int net_income(const cGirlPool& girls, establishment::EClass c) {
    int total = 0;
    girls.visit([&](const sGirl& girl) { total += net_income(girl, c); });
    return total;
}

sGirl* weakest(cGirlPool& girls, establishment::EClass c, bool slaves_only) {
    sGirl* found = nullptr;
    int lowest = 0;
    girls.apply([&](sGirl& girl) {
        if (slaves_only && !girl.is_slave()) return;
        const int income = net_income(girl, c);
        if (!found || income < lowest) {
            found = &girl;
            lowest = income;
        }
    });
    return found;
}

std::vector<const sGirl*> best(const cGirlPool& girls, establishment::EClass c, int count) {
    std::vector<std::pair<int, const sGirl*>> all;
    girls.visit([&](const sGirl& girl) { all.emplace_back(weekly_income(girl, c), &girl); });
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<const sGirl*> result;
    for (std::size_t i = 0; i < all.size() && static_cast<int>(i) < count; ++i) result.push_back(all[i].second);
    return result;
}

std::shared_ptr<sGirl> new_girl(establishment::EClass c, bool slave) {
    // a girl needs the game: its traits and its girl templates
    if (!g_Game) return nullptr;
    const int wanted = static_cast<int>(c) + 1;
    std::shared_ptr<sGirl> girl;
    // her body limits what training makes of her (the caps of her skills), so a girl who stays below the grade of the
    // house makes way for the next one
    for (int tries = 0; tries < NEW_GIRL_TRIES; ++tries) {
        girl = g_Game->CreateRandomGirl(slave ? SpawnReason::KIDNAPPED : SpawnReason::RECRUITED);
        if (!girl) return girl;
        if (slave) girl->set_slave();
        else girl->remove_status(STATUS_SLAVE);
        girl->set_stat(STAT_HEALTH, 100);
        // stage 5c: her share and her happiness in the house
        poaching::welcome(*girl, c);
        takeover::train_for_class(*girl, wanted);
        if (grade(*girl) >= wanted) break;
    }
    return girl;
}

bool pays_back(int net_income, int price) {
    return net_income > 0 && price <= net_income * PAYBACK_WEEKS;
}

namespace {
    /// One customer of a rival's girl, or one group. Returns the act.
    SKILLS serve_customer(sGirl& girl, bool first) {
        // who comes and what he asks for, by the odds of the player's customers (sCustomer::Setup); a rival forbids
        // its girls nothing, so he gets his first wish
        const bool group = g_Dice.percent(5);
        const int amount = group ? g_Dice % 3 + 2 : 1;
        const bool woman = !group && g_Dice.percent(15);
        const SKILLS act = sCustomer::wishes(woman, group).first;
        girl.m_NumCusts += amount;

        // he comes as content as a customer of the player who gets his first wish (the whore job), and leaves as
        // happy as she makes him: that is her fame
        int happiness = 42 + g_Dice.closed_uniform(0, 9) + g_Dice.closed_uniform(0, 9);
        happiness += girl.get_trait_modifier("sex:*") + cGirls::service_happiness(girl, act);
        happiness = std::max(0, std::min(100, happiness));
        girl.upd_base_stat(STAT_FAME, cGirls::fame_from_customer(happiness));

        // the acts that take her virginity in the player's house take it here (cGirls::GirlFucks)
        if (is_virgin(girl) &&
            (act == SKILL_NORMALSEX || act == SKILL_GROUP || (act == SKILL_BDSM && g_Dice.percent(70))))
            girl.lose_trait(traits::VIRGIN);

        cGirls::customer_teaches(girl, act, first);
        return act;
    }
}

sWorkWeek work_week(sGirl& girl) {
    sWorkWeek week;
    const auto* job = g_Game ? dynamic_cast<const cBasicJob*>(g_Game->job_manager().get_job(JOB)) : nullptr;
    if (!job || girl.is_dead()) return week;

    girl.m_DayJob = girl.m_NightJob = JOB;
    const int level = girl.level();
    for (int shift = 0; shift < SHIFTS; ++shift) {
        const int can_take = cGirls::customers_per_shift(girl.beauty(), girl.charisma(), girl.fame(),
                                                         girl.constitution());
        std::array<int, NUM_SKILLS> acts{};
        int served = 0;
        for (int i = 0; i < can_take; ++i) {
            if (!g_Dice.percent(CUSTOMERS_PERCENT)) continue;
            ++acts[serve_customer(girl, served == 0)];
            ++served;
        }
        week.Customers += served;
        // practice: the act she did most, which the level cap of the skill does not hold back (the whore job)
        const auto most = std::max_element(acts.begin(), acts.end());
        if (*most > 0) practice::apply(girl, static_cast<SKILLS>(most - acts.begin()), true, g_Dice);
        // what the job itself trains in a shift, and the traits it may give her
        for (const auto& entry : job->gains().practice()) practice::apply(girl, entry.Target, entry.Main, g_Dice);
        job->gains().gain_traits(girl, static_cast<int>(job->GetPerformance(girl, true)));
        // the shift counts as work, and it ends with the levels her experience is worth (cBuilding::GirlEndShift)
        obedience::record_shift(girl, false, true);
        cGirls::LevelUp(girl);
    }
    obedience::update_weekly(girl, g_Dice);
    cGirls::EndDayGirls(girl);
    // what these rules wrote for the player about a girl of his own
    girl.GetEvents().Clear();
    week.Levels = girl.level() - level;
    return week;
}

}
