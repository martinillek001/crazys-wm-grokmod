/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#include "jobs/cSimpleJob.h"
#include "jobs/cJobManager.h"
#include "character/sGirl.h"
#include "character/cCustomers.h"
#include "character/predicates.h"
#include "buildings/cBuilding.h"
#include "cGirls.h"
#include "IGame.h"
#include "cGold.h"
#include "character/cPlayer.h"
#include "character/lust.h"

extern const char* const CounselingInteractionId;

// The counselor of the clinic: she runs the therapies (stage 2a of the rebuild moved her here from the centre).
namespace {
    class Counselor : public cSimpleJob {
    public:
        Counselor();
        void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    };
}

Counselor::Counselor() : cSimpleJob(JOB_COUNSELOR, "Counselor.xml") {
}

void Counselor::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    int roll_a = shift.d100();
    auto& ss = shift.data().EventMessage;

    if (roll_a <= 10)       { shift.data().Enjoyment -= shift.uniform(1, 3);    ss << "The addicts hasseled her."; }
    else if (roll_a >= 90)  { shift.data().Enjoyment += shift.uniform(1, 3);    ss << "She had a pleasant time working."; }
    else                    { shift.data().Enjoyment += shift.uniform(0, 1);    ss << "Otherwise, the shift passed uneventfully."; }

    int rehabers = shift.building().num_girls_on_job(JOB_REHAB, shift.is_night_shift());
    int roll_max = (girl.spirit() + girl.intelligence()) / 4;
    shift.data().Wages += shift.uniform(10, 10 + roll_max);
    shift.data().Wages += 5 * rehabers;    // `J` pay her 5 for each patient you send to her
    shift.provide_interaction(CounselingInteractionId, 2);
}

void RegisterCounselingJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<Counselor>());
}
