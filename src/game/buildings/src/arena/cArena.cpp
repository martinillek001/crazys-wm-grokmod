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

#include <algorithm>
#include <sstream>

#include "cArena.h"
#include "cGangs.h"
#include "Gladiators.h"
#include "buildings/cBuilding.h"
#include "IGame.h"
#include "sStorage.h"
#include "cShop.h"
#include "buildings/cBuildingManager.h"
#include "jobs/cJobManager.h"
#include "jobs/sGirlShiftData.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "events.h"
#include "cGirls.h"

extern cRng             g_Dice;

namespace settings {
    extern const char* WORLD_ENCOUNTER_UNIQUE_ARENA;
}

// // ----- Strut sArena Create / destroy
sArena::sArena() : cBuilding(BuildingType::ARENA, "Arena")
{
    m_FirstJob = JOB_FIGHTBEASTS;
    m_LastJob = JOB_GROUNDSKEEPER;
    m_MatronJob = JOB_DOCTORE;
    m_MeetGirlData.Spawn = SpawnReason::ARENA;
    m_MeetGirlData.Event = events::GIRL_MEET_ARENA;
    m_MeetGirlData.UniqueChanceSetting = settings::WORLD_ENCOUNTER_UNIQUE_ARENA;
}

sArena::~sArena() = default;

double sArena::share(int place) {
    return place < FULL_FIGHTS ? 1.0 : place < 2 * FULL_FIGHTS ? 0.5 : 0.15;
}

void sArena::record_fight(sGirlShiftData& shift, int spectators, int gold) {
    m_Fights.push_back({&shift, spectators, gold});
}

void sArena::OnShiftPrepared(bool is_night) {
    if (!buy_beasts()) return;
    const int missing = num_girls_on_job(JOB_FIGHTBEASTS, is_night) - g_Game->storage().beasts();
    if (missing <= 0) return;
    if (const int bought = g_Game->shop().buy_beasts(missing, &m_Finance)) {
        AddMessage("The arena had too few beasts for its fights and bought " + std::to_string(bought) +
                   " in the shop for " + std::to_string(bought * cShop::BEAST_PRICE) + " gold.");
    }
}

int arena::beasts_needed() {
    int fights = 0;
    for (const auto& building : g_Game->buildings().buildings()) {
        fights += building->num_girls_on_job(JOB_FIGHTBEASTS, false) + building->num_girls_on_job(JOB_FIGHTBEASTS, true);
    }
    return fights;
}

void sArena::OnEndShift(bool is_night) {
    std::stable_sort(m_Fights.begin(), m_Fights.end(), [](const sFight& a, const sFight& b) { return a.Gold > b.Gold; });
    int place = 0;
    long lost = 0;
    for (const auto& fight : m_Fights) {
        sGirl& girl = fight.Shift->girl();
        if (girl.is_dead()) continue;       // the shift can end badly for another reason
        const int paid = int(fight.Gold * share(place));
        fight.Shift->Earnings = paid;
        lost += fight.Gold - paid;
        std::stringstream ss;
        ss << "${name} drew in " << fight.Spectators << " people, who paid " << paid << " gold to watch her.";
        if (paid < fight.Gold) {
            ss << " It was number " << place + 1 << " among the fights of the shift, and the crowd paid only "
               << (share(place) >= 0.5 ? "half" : "15 percent") << " for it.";
        }
        girl.AddMessage(ss.str(), EImageBaseType::PROFILE, is_night ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);
        ++place;
    }
    if (lost > 0) {
        AddMessage("There were " + std::to_string(place) + " fights. The crowd pays in full for the best " +
                   std::to_string(FULL_FIGHTS) + " of a night, half for the next " + std::to_string(FULL_FIGHTS) +
                   " and 15 percent for the rest. The weaker fighters could train instead.");
    }
    m_Fights.clear();
}

void sArena::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    // shortcut
    std::stringstream& ss = message;

    ss << "The Doctore assigns " << target.FullName() << " to ";
    constexpr double GOOD_FIGHTER = 55;     // of 100, a new one of the bronze league or better
    const bool fighter = gladiators::skills(target, gladiators::style(target)) >= GOOD_FIGHTER && !gladiators::wounded(target);

    // need at least 1 guard and 1 cleaner (because guards must be free, they get assigned first)
    if (target.is_free() && num_girls_on_job(JOB_CITYGUARD, is_night) < 1)
    {
        target.m_DayJob = target.m_NightJob = JOB_CITYGUARD;
        ss << "work helping the city guard.";
    }
    else if (num_girls_on_job(JOB_GROUNDSKEEPER, is_night) < 1)
    {
        target.m_DayJob = target.m_NightJob = JOB_GROUNDSKEEPER;
        ss << "work cleaning the arena.";
    }

        // next assign more guards and cleaners if there are a lot of girls to choose from
    else if (target.is_free() && num_girls_on_job(JOB_CITYGUARD, is_night) < num_girls() / 20)
    {
        target.m_DayJob = target.m_NightJob = JOB_CITYGUARD;
        ss << "work helping the city guard.";
    }
    else if (num_girls_on_job(JOB_GROUNDSKEEPER, is_night) < num_girls() / 20)
    {
        target.m_DayJob = target.m_NightJob = JOB_GROUNDSKEEPER;
        ss << "work cleaning the arena.";
    }

        // Assign fighters who are good in their style, with weapons or magic. The fights are at night only, by day the
        // fighters are free. The league comes first: it pays, and a woman who does not fight loses her place in it
    else if (fighter && num_girls_on_job(JOB_FIGHTARENAGIRLS, SHIFT_NIGHT) < 2 * FULL_FIGHTS)
    {
        target.m_DayJob = JOB_RESTING;
        target.m_NightJob = JOB_FIGHTARENAGIRLS;
        ss << "work fighting other girls in the arena.";
    }
        /*    Only fight beasts if there are 10 or more available
        *        and 1 girl per 10 beasts so they don't get depleted too fast.
        *    You can manually assign more if you want but I prefer to save beasts for the brothel
        *        until each building has their own beast supply.
        *    The farm will supply them when more work gets done to it
        */
    else if (fighter && !is_your_daughter(target) && g_Game->storage().beasts() >= 10 &&
            num_girls_on_job(JOB_FIGHTBEASTS, SHIFT_NIGHT) < g_Game->storage().beasts() / 10)
    {
        target.m_DayJob = JOB_RESTING;
        target.m_NightJob = JOB_FIGHTBEASTS;
        ss << "work fighting beast in the arena.";
    }

    else    // assign anyone else to Training
    {
        target.m_DayJob = target.m_NightJob = JOB_FIGHTTRAIN;
        ss << "train for the arena.";
    }
}

std::string sArena::meet_no_luck() const {
    return g_Dice.select_text(
            {
                "Your father once called this 'talent spotting' - "
                "and looking these girls over you see no talent for "
                "anything.",
                "The city is quiet and no one shows up.",
                "Married. Married. Bodyguard. Already works for you. Married. "
                "Hideous. Not a woman. Married. Escorted. Married... "
                "Might as well go home, there's nothing happening out here.",
                "It's not a bad life, if you can get paid for hanging around "
                "on street corners and eyeing up the pretty girls. Not a "
                "single decent prospect in the bunch of them, mind. "
                "Every silver lining has a cloud...",
                "You've walked and walked and walked, and the prettiest "
                "thing you've seen all day turned out not to be female. "
                "It's time to go home...",
                "When the weather is bad, the hunting is good. Get them cold "
                "and wet enough and girls too proud to spread their legs "
                "suddenly can't get their knickers off fast enough, if the job "
                "only comes with room and board. The down side is that you "
                "spend far too much time walking in the rain when everyone "
                "sane is warm inside. Time to head home for a mug of cocoa "
                "and a nice hot trollop.",
                "There's a bit of skirt over there with a lovely "
                "figure, and had a face that was pretty, ninety "
                "years ago. Over yonder, a sweet young thing frolicking "
                "through the marketplace. She's being ever so daring, "
                "spending her daddy's gold, and hasn't yet realised "
                "that there's a dozen of her daddy's goons keeping "
                "a discreet eye on her.  It's like that everywhere "
                "today. Maybe tomorrow will be better."
            }
            );
}