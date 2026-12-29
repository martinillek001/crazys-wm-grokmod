/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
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

#include "jobs/cSimpleJob.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/cCustomers.h"
#include "character/predicates.h"
#include "traits/ITraitsCollection.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "jobs/cJobManager.h"
#include "cGirls.h"
#include "Household.h"
#include "Gladiators.h"
#include "IGame.h"
#include "Feasts.h"
#include "Recruiting.h"

namespace {
    struct HouseCook: public cSimpleJob {
        HouseCook();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    };

    /// She prepares the feasts (see Feasts.h) and sits with you when a guest comes to talk to you (see Audience.h).
    struct Hostess: public cSimpleJob {
        Hostess();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    };

    /// She keeps the player's letters and calendar and leaves him more time for his girls (see Household.h).
    struct Scribe: public cSimpleJob {
        Scribe();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    };

    /// She stands between the player and the men of his rivals (see Bodyguard.h).
    struct Bodyguard: public cSimpleJob {
        Bodyguard();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
        /// Weapons and magic are worth the same: her style counts, as in the arena.
        double GetPerformance(const sGirl& girl, bool estimate) const override;
    };

    struct Recruiter: public cSimpleJob {
        Recruiter();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    };
}

HouseCook::HouseCook() : cSimpleJob(JOB_HOUSECOOK, "HouseCook.xml") {

}

void HouseCook::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    shift.data().Wages += (int)m_PerformanceToEarnings((float)shift.performance());
    // TODO cooks shouldn't be stacking like this.
    const int mood = get_performance_class(shift.performance()) - 2;
    shift.building().update_all_girls_stat(STAT_HAPPINESS, mood);
    shift.data().EventMessage << "Her cooking changed the happiness of every girl in this building by "
                              << (mood > 0 ? "+" : "") << mood << ".\n";
    if (auto* feasts = feasts::of(shift.building())) feasts->cook(shift.performance(), shift.is_night_shift());
    add_performance_text(shift);
    shift_enjoyment(shift);
}

Hostess::Hostess() : cSimpleJob(JOB_HOSTESS, "Hostess.xml") {
}

void Hostess::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    if (auto* feasts = feasts::of(shift.building())) feasts->hostess(shift.performance(), shift.is_night_shift());
    add_performance_text(shift);
    shift_enjoyment(shift);
}


Scribe::Scribe() : cSimpleJob(JOB_SCRIBE, "Scribe.xml") {
}

void Scribe::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    g_Game->household().scribe(shift.performance(), shift.is_night_shift());
    add_performance_text(shift);
    shift_enjoyment(shift);
}

Bodyguard::Bodyguard() : cSimpleJob(JOB_BODYGUARD, "Bodyguard.xml") {
}

void Bodyguard::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    add_performance_text(shift);
    shift_enjoyment(shift);
}

double Bodyguard::GetPerformance(const sGirl& girl, bool estimate) const {
    return m_PerformanceData.eval(girl, estimate, static_cast<float>(gladiators::skills(girl, gladiators::style(girl))), 4.f);
}

Recruiter::Recruiter() : cSimpleJob(JOB_RECRUITER, "Recruiter.xml") {
}

void Recruiter::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    auto& ss = shift.data().EventMessage;

    int HateLove = girl.pclove();

    if (HateLove < -80)         ss << "She hates you more then anything so she doesn't try that hard.";
    else if (HateLove < -60)    ss << "She hates you.";
    else if (HateLove < -40)    ss << "She doesn't like you.";
    else if (HateLove < -20)    ss << "She finds you to be annoying.";
    else if (HateLove <   0)    ss << "She finds you to be annoying.";
    else if (HateLove <  20)    ss << "She finds you to be decent.";
    else if (HateLove <  40)    ss << "She finds you to be a good person.";
    else if (HateLove <  60)    ss << "She finds you to be a good person.";
    else if (HateLove <  80)    ss << "She has really strong feelings for you so she trys really hard for you.";
    else                        ss << "She loves you more then anything so she gives it her all.";
    ss << "\n \n";

    add_performance_text(shift);
    const int chance = recruiting::chance(shift.performance());
    const int disposition = g_Game->player().disposition();
    const int roll = shift.d100();
    // she finds more women than she can talk into it
    auto newgirl = roll <= chance + 10 ? g_Game->CreateRandomGirl(SpawnReason::RECRUITED) : nullptr;
    if (!newgirl)
    {
        ss << "Nobody who came through the gate today was looking for work.";
    }
    else if (roll > chance)
    {
        ss << "She talked to a girl, " << newgirl->FullName() << ", ";
        if (disposition >= 50)       ss << "who heard that you are kind, and fears that somebody else will soon run your houses.";
        else if (disposition < -10)  ss << "who heard about you, and is too afraid of you to come.";
        else                         ss << "but could not convince her to work for you.";
    }
    else
    {
        ss << "She talked to a girl, " << newgirl->FullName() << ", and convinced her to work for you.";
        if (disposition >= 50)       ss << " Your good name helped.";
        else if (disposition < -50)  ss << " The girl was too afraid of you to refuse.";
        if (disposition >= 100 && shift.chance(25)) newgirl->gain_trait(traits::OPTIMIST);
        if (disposition < -80 && shift.chance(25)) newgirl->gain_trait(traits::FEARLESS);
        newgirl->house(60);
        newgirl->AddMessage("${name} was recruited at the city gate by " + girl.FullName() + " to work for you.",
                            EImageBaseType::PROFILE, EVENT_GANG);
        ss << " " << g_Game->household().arrive(std::move(newgirl), DUNGEON_RECRUITED);
    }
    ss << "\n \n";

    shift_enjoyment(shift);

    int roll_max = (girl.charisma() + girl.service()) / 4;
    shift.data().Wages += 10 + shift.uniform(0, roll_max);
}

void RegisterHouseJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<HouseCook>());
    mgr.register_job(std::make_unique<Hostess>());
    mgr.register_job(std::make_unique<Scribe>());
    mgr.register_job(std::make_unique<Bodyguard>());
    mgr.register_job(std::make_unique<Recruiter>());
}