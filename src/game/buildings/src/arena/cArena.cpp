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
#include <cmath>
#include <sstream>

#include "cArena.h"
#include "ArenaBets.h"
#include "cGangs.h"
#include "Gladiators.h"
#include "League.h"
#include "Races.h"
#include "TownEvents.h"
#include "Factions.h"
#include "cTariff.h"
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

double sArena::share(int place, int full) {
    return place < full ? 1.0 : place < full + FULL_FIGHTS ? 0.5 : 0.15;
}

void sArena::record_fight(sGirlShiftData& shift, int spectators, int gold, int league, bool rivals) {
    m_Fights.push_back({&shift, spectators, static_cast<double>(gold), league, rivals});
}

void sArena::save_xml(tinyxml2::XMLElement& root) const {
    cBuilding::save_xml(root);
    m_Business.save(root);
}

void sArena::load_xml(const tinyxml2::XMLElement& root) {
    cBuilding::load_xml(root);
    m_Business.load(root);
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

void sArena::record_race(sGirlShiftData& shift, const races::sResult& result, double gold) {
    m_Races.push_back({&shift, result.League, result.Heat, result.Place, gold});
}

void sArena::race_costs(int gold) { m_Finance.arena_costs(gold); }

void sArena::end_races() {
    if (m_Races.empty()) return;
    const auto crowd = arena::crowd(*this);
    const double posters = arena::posters_factor(crowd), town = 1.0 + g_Game->town_events().crowd_percent(*this) / 100.0;
    const double bettors = bets::crowd_factor();
    for (auto& race : m_Races) race.Gold *= arena::class_factor(m_Business.Class, race.League) * posters * arena::fame_factor() * bettors * town;
    std::stable_sort(m_Races.begin(), m_Races.end(), [](const auto& a, const auto& b) { return a.Gold > b.Gold; });
    std::stringstream report;
    report << "The races of the day:";
    double posted = 0, bet = 0;
    int place = 0;
    for (const auto& race : m_Races) {
        sGirl& girl = race.Shift->girl();
        const double part = share(place, full_fights());
        const int paid = static_cast<int>(race.Gold * part + 0.001);
        race.Shift->Earnings = paid;
        posted += paid * (posters - 1) / posters;
        bet += paid * (bettors - 1) / bettors;
        std::stringstream ss;
        ss << "The crowd paid " << paid << " gold for the race of ${name}.";
        if (part < 1) {
            ss << " She was number " << place + 1 << " among your racers of the day, and the crowd paid only " << (part >= 0.5 ? "half" : "15 percent") << ".";
        }
        if (race.League < arena::class_data(m_Business.Class).League) {
            ss << " The " << league::name(race.League) << " does not race in your arena, so 15 percent stayed elsewhere.";
        }
        girl.AddMessage(ss.str(), EImageBaseType::PROFILE, EVENT_DAYSHIFT);
        report << " " << girl.FullName() << " came " << races::place_name(race.Place) << " in " << races::heat_name(race.League, race.Heat)
               << " of the " << league::name(race.League) << " and brought " << paid << " gold.";
        ++place;
    }
    AddMessage(report.str());
    m_AdvertisingGold += std::lround(posted);
    m_Given.Bettors += static_cast<int>(std::lround(bet));
    m_Races.clear();
}

void sArena::OnEndShift(bool is_night) {
    end_races();
    const auto crowd = arena::crowd(*this);
    const double announcer = arena::announcer_points(m_Announcer), posters = arena::posters_factor(crowd);
    const double bettors = bets::crowd_factor();
    const double town = 1.0 + g_Game->town_events().crowd_percent(*this) / 100.0;     // a preacher in front of it
    const double house = posters * arena::fame_factor() * bettors * town;
    double called = 0, posted = 0, bet = 0, sermon = 0;     // what the announcer, the posters, the bets and the sermon brought
    for (auto& fight : m_Fights) {
        const double liked = arena::style_factor(crowd, gladiators::style_today(fight.Shift->girl()));
        fight.Style = std::min(1.0 + arena::STYLE_LIMIT, liked + announcer);
        fight.Gold *= arena::class_factor(m_Business.Class, fight.League) * house * (fight.Rivals ? arena::RIVALS_PAY : 1.0) * fight.Style;
    }
    std::stable_sort(m_Fights.begin(), m_Fights.end(), [](const sFight& a, const sFight& b) { return a.Gold > b.Gold; });
    int place = 0;
    long lost = 0;
    for (const auto& fight : m_Fights) {
        sGirl& girl = fight.Shift->girl();
        if (girl.is_dead()) continue;       // the shift can end badly for another reason
        const double part = share(place, full_fights());
        const int paid = int(fight.Gold * part + 0.001);
        fight.Shift->Earnings = paid;
        lost += int(fight.Gold) - paid;
        const double liked = arena::style_factor(crowd, gladiators::style_today(girl));
        called += paid * (fight.Style - liked) / fight.Style;
        posted += paid * (posters - 1) / posters;
        bet += paid * (bettors - 1) / bettors;
        sermon += paid * (town - 1) / town;
        std::stringstream ss;
        ss << "${name} drew in " << fight.Spectators << " people, who paid " << paid << " gold to watch her.";
        if (part < 1) {
            ss << " It was number " << place + 1 << " among the fights of the shift, and the crowd paid only "
               << (part >= 0.5 ? "half" : "15 percent") << " for it.";
        }
        if (fight.Rivals) ss << " Everybody wanted to see just these two, and that brought a quarter more.";
        if (fight.League < arena::class_data(m_Business.Class).League) {
            ss << " The " << league::name(fight.League) << " does not fight in your arena, so 15 percent stayed elsewhere.";
        }
        if (const int percent = int(std::lround(100 * (fight.Style - 1)))) {
            ss << (percent > 0 ? " The crowd likes her style and paid " : " The crowd does not like her style much and paid ")
               << std::abs(percent) << " percent " << (percent > 0 ? "more." : "less.");
        }
        girl.AddMessage(ss.str(), EImageBaseType::PROFILE, is_night ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);
        ++place;
    }
    if (lost > 0) {
        AddMessage("There were " + std::to_string(place) + " fights. The crowd pays in full for the best " +
                   std::to_string(full_fights()) + " of a night, half for the next " + std::to_string(FULL_FIGHTS) +
                   " and 15 percent for the rest. The weaker fighters could train instead.");
    }
    if (called >= 1) {
        AddMessage("Your announcer won the crowd over for your fighters. It paid " + std::to_string(int(called)) + " gold more.");
    }
    if (std::abs(sermon) >= 1) {
        AddMessage(g_Game->town_events().kept_away_reason() + ": the crowd paid about " + std::to_string(std::lround(std::abs(sermon))) + " gold " +
                   (sermon > 0 ? "more." : "less."), sermon > 0 ? EVENT_GOODNEWS : EVENT_WARNING);
    }
    m_AdvertisingGold += std::lround(posted);
    m_Given.Bettors += static_cast<int>(std::lround(bet));
    m_Fights.clear();
    m_Announcer = 0;
}

void sArena::OnEndWeek() {
    if (m_Given.Bettors > 0) {
        AddMessage("People who had a bet in your casino came to see how it ends. They paid about " + std::to_string(m_Given.Bettors) + " gold more.");
    }
    if (m_AdvertisingBudget > 0) {
        const int cost = g_Game->tariff().advertising_costs(m_AdvertisingBudget);
        m_Finance.advertising_costs(cost);
        AddMessage("The posters of your arena cost " + std::to_string(cost) + " gold. " +
                   (m_AdvertisingGold > 0 ? "The rich guests they brought paid about " + std::to_string(m_AdvertisingGold) + " gold more."
                                          : std::string("Nobody fought or raced here, so they brought nothing.")));
    }
    if (const int gold = g_Game->league().patrons_pay(*this) + g_Game->races().patrons_pay(*this)) m_Finance.arena_income(gold);
    if (g_Game->league().cup_week() && arena::host() == this) {
        m_Finance.arena_income(arena::GATE);
        g_Game->factions().change(factions::EFaction::NOBILITY, arena::GATE_NOBILITY, "the big tournament in your colosseum");
        const std::string text = "The big tournament was held in your colosseum. The gate brought " + std::to_string(arena::GATE) +
                                 " gold, and a noble guest had the seat of honour.";
        AddMessage(text);
        g_Game->push_message(text, COLOR_POSITIVE);
    }
}

void sArena::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    // shortcut
    std::stringstream& ss = message;

    ss << "The Doctore assigns " << target.FullName() << " to ";
    constexpr double GOOD_FIGHTER = 55;     // of 100, a new one of the bronze league or better
    const bool fighter = gladiators::skills(target, gladiators::style(target)) >= GOOD_FIGHTER && !gladiators::wounded(target) &&
                         !target.m_Gladiator.Retired;
    constexpr int GOOD_ANNOUNCER = 50, FIGHTERS = 3;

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

        // somebody has to win the crowd over for the fighters
    else if (!fighter && target.charisma() >= GOOD_ANNOUNCER && !arena::has_announcer(*this) &&
             num_girls_on_job(JOB_FIGHTARENAGIRLS, SHIFT_NIGHT) >= FIGHTERS)
    {
        target.m_DayJob = JOB_RESTING;
        target.m_NightJob = JOB_ANNOUNCER;
        ss << "announce the fights.";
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