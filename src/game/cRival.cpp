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
#include "cRival.h"
#include "TownLots.h"
#include "Takeover.h"
#include "RivalGirls.h"
#include "Poaching.h"
#include "cTariff.h"
#include "character/cGirlPool.h"
#include "buildings/cBuildingManager.h"
#include "cTaxes.h"
#include <sstream>
#include "events.h"
#include "IGame.h"
#include "Law.h"
#include "Moneylender.h"
#include "utils/algorithms.hpp"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "cRng.h"
#include "cGold.h"
#include "utils/DirPath.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "CLog.h"
#include "xml/util.h"
#include "cGirls.h"
#include "cGirlGangFight.h"
#include "utils/streaming_random_selection.hpp"


namespace settings {
    extern const char* WORLD_RAPE_STREETS;
    extern const char* WORLD_RAPE_BROTHEL;
}


extern cRng g_Dice;

namespace {
    /// stage 3a: what a rival buys a girl for, and the gold it keeps back before it buys anything better
    constexpr int RIVAL_RESERVE = 10000;
    constexpr int MAX_RIVAL_GANGS = 8;
    /// what a rival keeps above the line of trouble when it buys girls and hires gangs: its own spending never puts it
    /// in trouble, but a theft or a lost fight can
    constexpr int SPENDING_BUFFER = 500;
    /// stage 5b: the share of its spare gold that the owner of a rival's house takes for himself each week
    constexpr int OWNER_TAKE_PERCENT = 10;
    /// at war, how often (in %) a mission of the rival's gangs goes after the player rather than where it would go
    constexpr int WAR_FOCUS = 50;
    /// stage 3c: once its home district has no free business, how often (in %) a rival's extortion goes there anyway
    /// and takes one from whoever holds it: about the home district's share of what a rival wants (on today's map, where
    /// every rival is at home in Rose Street, 6 x 40 of 610)
    constexpr int HOME_CONTEST_PERCENT = 40;

    /// Stage 3c: whether the rival's gangs come for the player anywhere, not only in the districts where both hold
    /// businesses: at war, and a vengeful rival from hostile on. Stage 5a: and any rival out for revenge.
    bool reaches_anywhere(const cRival& rival) {
        return rival.at_war() || rival.m_Stance == diplomacy::EStance::REVENGE ||
               (rival.is(diplomacy::ECharacter::VENGEFUL) &&
                static_cast<int>(rival.m_Attitude.tier()) <= static_cast<int>(factions::ETier::HOSTILE));
    }

    /// Stage 5a: the mission of a gang that the stance sends about its business. In expansion each of the eight
    /// missions of before is alike (a predatory rival extorts instead of guarding once); in retreat the gangs guard
    /// the house, and one in three steals to pay the others.
    int stance_mission(const cRival& rival) {
        if (rival.m_Stance == diplomacy::EStance::RETREAT) return g_Dice % 3 == 0 ? MISS_PETYTHEFT : MISS_GUARDING;
        switch (g_Dice % 8) {
            case 0: return MISS_EXTORTION;      // gain territory
            case 1: return MISS_PETYTHEFT;      // small money but safer
            case 2: return MISS_GRANDTHEFT;     // large money but difficult
            case 3: return MISS_SABOTAGE;       // attack rivals
            case 4: return MISS_KIDNAPP;        // get new girls
            case 5: return MISS_CATACOMBS;      // random but dangerous
            case 6: return rival.is(diplomacy::ECharacter::PREDATORY) ? MISS_EXTORTION : MISS_GUARDING;
            default: return MISS_GUARDING;      // don't do anything but guard
        }
    }

    /// Stage 5a: where revenge goes: the district where the player hit the rival, if he holds businesses there.
    bool revenge_district(const cRival& rival, const districts::Counts& reach, districts::EDistrict& where) {
        if (rival.m_HitDistrict < 0 || rival.m_HitDistrict >= districts::COUNT) return false;
        const auto district = static_cast<districts::EDistrict>(rival.m_HitDistrict);
        if (districts::at(reach, district) <= 0) return false;
        where = district;
        return true;
    }

    /// How strong a rival's fighters are: the class of the brothel and the girls.
    int rival_power(const cRival& rival) {
        return 10 * (static_cast<int>(rival.m_Class) + 1) + rival.num_girls() / 5;
    }

    /// What the rival keeps back: its own spending never puts it in trouble, only its losses do.
    int spending_reserve(const cRival& rival) {
        return rival.trouble_line() + SPENDING_BUFFER;
    }

    /// The licence of the next class and the equipment it needs.
    int upgrade_cost(establishment::EClass c) {
        const auto& next = establishment::class_data(establishment::next_class(c));
        const int equipment = next.Needs ? establishment::equipment_data((establishment::EEquipment)next.Needs).Price : 0;
        return next.Licence + equipment;
    }
}

cRivalManager::cRivalManager()
{
    m_PlayerSafe = true;

    DirPath first_names = DirPath() << "Resources" << "Data" << "RivalGangFirstNames.txt";
    DirPath last_names = DirPath() << "Resources" << "Data" << "RivalGangLastNames.txt";
    names.load(first_names, last_names);
}

std::string cRivalManager::rivals_plunder_pc_gold(cRival* rival)
{
    if (g_Game->gold().ival() <= 0) return "";                        // no gold to sieze? nothing to do.
    long pc_gold = g_Game->gold().ival();                            // work out how much they take. make a note of how much we have

    // stage 2c: at most the player's average weekly profit (from 45 to 2 000), so that a theft does not wipe out
    // weeks of a small player's work
    const long cap = law::theft_cap(g_Game->moneylender().average_profit());
    long gold = g_Dice.random(std::min(cap, pc_gold) + 1);
    if (gold < 45) gold = 45;                                // make sure there's at least 45 gold taken
    if (pc_gold < gold) gold = pc_gold;                        // unless the pc has less than that, in which case take the lot
    g_Game->gold().rival_raids(gold);                                // deduct the losses against rival raid losses
    rival->m_Gold += gold;                                    // add the aount to rival coffers

    std::stringstream ss;
    ss << "\nThey get away with " << gold << " gold.";    // format a message and store it in the string that was passed to us
    return ss.str();
}

void cRivalManager::Update(districts::Counts& player)
{
    m_Events.Clear();
    // stage 5b: what the rivals bought and sold at the slave market, which came before their week
    for (const auto& news : m_MarketNews) AddMessage(news);
    m_MarketNews.clear();

    // stage 2c: the rivals leave the player alone for 13 weeks, and also for 4 weeks after his first gang, so that he
    // can set a guard; from week 26 on they come anyway
    const int week = (int)g_Game->get_weeks_played();
    if (m_FirstGangWeek < 0 && !g_Game->gang_manager().GetPlayerGangs().empty()) m_FirstGangWeek = week;
    const int safe_until = law::rival_protection_end(m_FirstGangWeek);
    m_PlayerSafe = week < safe_until;
    if (player_safe() && safe_until - week <= law::RIVAL_PROTECTION_AFTER_GANG) {
        const int left = safe_until - week;
        g_Game->push_message("Your rivals leave you alone for " + std::to_string(left) + (left == 1 ? " more week" : " more weeks") +
                             ". Then keep a gang on guard.", COLOR_WARNING);
    }

    // first, remove killed rivals
    for (auto& rival : m_Rivals) {
        if (rival->is_defeated()) release_girls(*rival);
    }
    if(erase_if(m_Rivals, [](auto& rival){ return rival->is_defeated(); })) {
        g_Game->PushEvent(events::RIVAL_LOST);
    }

    for(auto& curr : m_Rivals)
    {
        int income = 0; int upkeep = 0; int profit = 0;
        int totalincome = 0; int totalupkeep = 0;
        int startinggold = curr->m_Gold;

        // stage 3a: the class of the brothel and the girls make the rival's fighters stronger
        curr->m_Power = rival_power(*curr);

        // from girls: they all work in the one brothel, and its class sets what the customers pay. Stage 5b: each earns
        // what a whore of her performance earns in a brothel of its class (RivalGirls.h)
        income += rival_girls::weekly_income(curr->m_Girls, curr->m_Class);
        // now and then a customer turns violent: pay off the girl and the officials after killing him (about 2.5
        // customers a girl, as before)
        const float rape_chance = std::min(100.f, 2.5f * (float)g_Game->settings().get_percent(settings::WORLD_RAPE_BROTHEL));
        for (int i = 0; i < curr->num_girls(); i++)
        {
            if (g_Dice.percent(rape_chance)) upkeep -= 50;
        }
        // stage 3c: whoever holds the majority of its home district gets the guests of the brothels there
        income += income * districts::guests_percent(districts::home_of(curr->m_Lot), curr.get()) / 100;
        // from businesses; stage 3c: they pay by district
        income += districts::income(curr->m_Businesses);

        // Calc their upkeep: bribes, girls and gangs
        upkeep -= curr->weekly_upkeep();
        // normal tax rate is 6%, lowered by city hall influence down to 1% (rates are fractions)
        double taxRate = effective_tax_rate(0.06, 0.01, curr->m_Influence);
        if (income > 0)
        {
            int tmp = income - (g_Dice % (int)(income*0.25f));    // launder up to 25% of gold
            int tax = (int)(tmp*taxRate);
            upkeep -= tax;
        }

        // process money
        totalincome += income;
        totalupkeep += upkeep; // (upkeep is negative)
        curr->m_Gold += income;
        curr->m_Gold += upkeep;
        profit = totalincome + totalupkeep;
        income = upkeep = 0;

        // stage 5c: its girls grow as content as its house makes them (Poaching.h)
        for (int i = 0; i < curr->num_girls(); ++i)
            if (sGirl* girl = curr->m_Girls.get_girl(i)) poaching::content_week(*girl, curr->m_Class);

        // stage 5a: the stance of the week, by what the player did to the rival
        stance_week(*curr);
        // stage 5c: its offer to a girl of the player, and a cautious rival's offer to buy one back
        poach_week(*curr);
        buyback_week(*curr);
        const int at_player = revenge_gangs(*curr);
        // what the revenge says it is for (at war the war says it)
        const std::string revenge_for = curr->at_war() ? std::string()
                                      : curr->m_Name + " wants revenge for " + revenge_reason(*curr) + ". ";

        // Work out gang missions
        int cGangs = curr->m_NumGangs;
        for (int i = 0; i < cGangs; i++)
        {
            sGang cG1 = g_Game->gang_manager().GetTempGang(curr->m_Power);    // create a random gang for this rival
            cG1.give_potions(10);
            // stage 5a: in revenge the first gangs go for the player, to take his businesses or, if he has none
            // within reach, to hit his assets; the others go where the stance sends them
            const bool revenge = i < at_player;
            // stage 5c: revenge for its girls comes for the player's slaves
            if (revenge && curr->m_HitGirls && take_player_slave(*curr, revenge_for)) continue;
            const int missionid = !revenge ? stance_mission(*curr)
                                : districts::total(reachable(*curr, player)) > 0 && g_Dice.percent(50) ? MISS_EXTORTION
                                : MISS_SABOTAGE;

            switch (missionid)
            {
            case MISS_EXTORTION:        // gain territory
            {
                // stage 3a: at war, the rival goes after the player's businesses first; stage 5a: and in revenge
                const bool go_for_player = revenge ||
                                           (curr->at_war() && districts::total(player) > 0 && g_Dice.percent(WAR_FOCUS));
                // stage 3c: the rival wants its home district most of all. Once none of its businesses is free, a rival
                // that would go there takes one from whoever holds it, another rival or the player.
                // A cautious rival does not fight for it. The player is a victim as the attitude wants him (see
                // player_weight, 2 for a rival).
                const auto home = curr->home();
                int contest = -1;   // whom it attacks there: a rival's index, or m_Rivals.size() for the player
                if (!go_for_player && !curr->is(diplomacy::ECharacter::CAUTIOUS) &&
                    districts::free_businesses(home) == 0 && g_Dice.percent(HOME_CONTEST_PERCENT))
                {
                    std::vector<int> held;
                    for (auto& other : m_Rivals) held.push_back(other == curr ? 0 : 2 * districts::at(other->m_Businesses, home));
                    held.push_back(player_weight(*curr) * districts::at(player, home));
                    int sum = 0;
                    for (int count : held) sum += count;
                    if (sum > 0)
                    {
                        int roll = g_Dice % sum;
                        for (std::size_t i = 0; i < held.size() && contest < 0; ++i)
                        {
                            if (roll < held[i]) contest = (int)i;
                            else roll -= held[i];
                        }
                    }
                }
                // otherwise the free businesses of a district that it likes, most of all its home
                districts::EDistrict district = home;
                if (contest < 0 && !go_for_player && districts::pick_for_rival(home, district))    // if there are uncontrolled businesses
                {
                    int n = g_Dice % 5 - 2;
                    if (n > 0)                    // try to take some
                    {
                        n = std::min(n, districts::free_businesses(district));
                        districts::at(curr->m_Businesses, district) += n;
                        income += n * districts::taking_income(district);
                    }
                }
                else            // if there are no uncontrolled businesses
                {
                    std::stringstream ss;
                    int who = contest >= 0 ? contest
                            : go_for_player ? (int)m_Rivals.size() : pick_target(*curr);    // who to attack
                    if (who == m_Rivals.size())                                // try to attack you
                    {
                        // stage 3c: only in the districts where both hold businesses (at war anywhere)
                        const districts::Counts reach = reachable(*curr, player);
                        if (!player_safe_from(*curr) && districts::total(reach) > 0)    // but only if you are a valid target
                        {
                            // in its home district, or where the player has many businesses; stage 5a: revenge goes
                            // where the player hit it
                            districts::EDistrict where = home;
                            if (contest < 0 && !(revenge && revenge_district(*curr, reach, where)))
                                districts::pick_by_counts(reach, where);
                            if (revenge) ss << revenge_for;
                            sGang* miss1 = g_Game->gang_manager().GetGangOnMission(MISS_GUARDING);
                            if (miss1)                                    // if you have a gang guarding
                            {
                                ss << "Your guards encounter " << curr->m_Name << " going after some of your territory.";

                                sGang rGang = g_Game->gang_manager().GetTempGang(curr->m_Power);
                                rGang.give_potions(10);
                                if (GangBrawl(*miss1, rGang) != EFightResult::DEFEAT)    // if you win
                                {
                                    if (rGang.m_Num == 0) curr->m_NumGangs--;
                                    ss << ("\nBut you maintain control of the territory.");
                                    miss1->AddMessage(ss.str());
                                    AddMessage(ss.str(), EVENT_WARNING);
                                }
                                else                                    // if you lose
                                {
                                    if (miss1->m_Num == 0) g_Game->gang_manager().RemoveGang(miss1);
                                    ss << "\nYou lose the territory " << districts::in(where) << ".";
                                    districts::at(player, where)--;
                                    districts::at(curr->m_Businesses, where)++;
                                    AddMessage(ss.str(), EVENT_DANGER);
                                }
                            }
                            else                                        // if you do not have a gang guarding
                            {
                                ss << "Your rival " << curr->m_Name << " has taken one of the undefended territories you control "
                                   << districts::in(where) << ".";
                                AddMessage(ss.str(), EVENT_DANGER);
                                districts::at(player, where)--;
                                districts::at(curr->m_Businesses, where)++;
                            }
                        }
                    }
                    else    // attack another rival
                    {
                        ss << "The " << curr->m_Name << " attacked the territories of ";
                        cRival* rival = GetRival(who);
                        districts::EDistrict where = home;
                        const bool found = contest >= 0 ? districts::at(rival->m_Businesses, home) > 0
                                                        : districts::pick_by_counts(rival->m_Businesses, where);
                        if (rival != curr.get() && found)
                        {
                            ss << rival->m_Name << " " << districts::in(where);
                            if (rival->m_NumGangs > 0)
                            {
                                sGang rG1 = g_Game->gang_manager().GetTempGang(rival->m_Power);
                                rG1.give_potions(10);
                                // TODO handle DRAWs
                                if (GangBrawl(cG1, rG1) == EFightResult::VICTORY)
                                {
                                    rival->m_NumGangs--;
                                    districts::at(rival->m_Businesses, where)--;
                                    districts::at(curr->m_Businesses, where)++;
                                    ss << " and won.";
                                }
                                else
                                {
                                    curr->m_NumGangs--;
                                    ss << " and lost.";
                                }
                            }
                            else
                            {
                                ss << " and took an unguarded territory.";
                                districts::at(rival->m_Businesses, where)--;
                                districts::at(curr->m_Businesses, where)++;
                            }
                            AddMessage(ss.str());
                        }
                    }
                }
            }break;
            case MISS_PETYTHEFT:        // small money but safer
            {
                if (g_Dice.percent(70))
                {
                    income += g_Dice % 400 + 1;
                }
                else if (g_Dice.percent(10))    // they may lose the gang
                {
                    curr->m_NumGangs--;
                }
            }break;
            case MISS_GRANDTHEFT:        // large money but difficult
            {
                if (g_Dice.percent(30))
                {
                    income += (g_Dice % 20 + 1) * 100;
                }
                else if (g_Dice.percent(30))    // they may lose the gang
                {
                    curr->m_NumGangs--;
                }
            }break;
            case MISS_SABOTAGE:            // attack rivals
            {
                // stage 5a: revenge knows its target
                if (revenge || g_Dice.percent(std::min(90, cG1.intelligence())))    // chance they find a target
                {
                    std::stringstream ss;
                    // stage 3a: at war, the rival goes after the player more often; stage 3c: else as its attitude
                    // wants; stage 5a: in revenge always
                    int who = revenge || (curr->at_war() && g_Dice.percent(WAR_FOCUS)) ? (int)m_Rivals.size()
                                                                                       : pick_target(*curr);
                    // stage 3c: only into the districts where both hold businesses (at war, and for a vengeful rival
                    // from hostile on, anywhere)
                    districts::Counts reach = reachable(*curr, player);
                    if (who == m_Rivals.size() && !player_safe_from(*curr) &&
                        (districts::total(reach) > 0 || reaches_anywhere(*curr)))    // a valid target
                    {
                        int num = 0;
                        bool damage = false;
                        if (revenge) ss << revenge_for;
                        sGang* miss1 = g_Game->gang_manager().GetGangOnMission(MISS_GUARDING);
                        if (miss1)
                        {
                            ss << "Your rival the " << curr->m_Name << " attack your assets.";

                            if (GangBrawl(*miss1, cG1) == EFightResult::DEFEAT)
                            {
                                if (miss1->m_Num == 0) g_Game->gang_manager().RemoveGang(miss1);
                                ss << "\nYour men are defeated.";
                                damage = true;
                            }
                            else
                            {
                                if (cG1.m_Num == 0) curr->m_NumGangs--;
                                ss << " But they fail.";
                                miss1->AddMessage(ss.str());
                                AddMessage(ss.str(), EVENT_GANG);
                            }
                        }
                        else
                        {
                            ss << "You have no guards so your rival " << curr->m_Name << " attacks.";
                            if (districts::total(reach) > 0 || g_Game->gold().ival() > 0)
                            {
                                // stage 2c: at most a tenth of the businesses, at least one
                                num = std::min((g_Dice % 3) + 1, law::sabotage_cap(districts::total(reach)));
                                damage = true;
                            }
                        }
                        if (damage)
                        {
                            if (districts::total(reach) > 0)
                            {
                                ss << "\nThey destroy ";
                                // stage 3c: each where the player has many, of those the rival can reach
                                const districts::Counts before = reach;
                                const int destroyed = districts::take(reach, num);
                                for (auto d : districts::ALL)
                                    districts::at(player, d) -= districts::at(before, d) - districts::at(reach, d);
                                if (districts::total(player) == 0)
                                {
                                    ss << "all";
                                }
                                else if (destroyed == 1)    ss << "one";
                                else if (destroyed == 2)    ss << "two";
                                else /*               */    ss << destroyed;
                                ss << " of your territories.";
                            }
                            else ss << ".";

                            ss << rivals_plunder_pc_gold(curr.get());
                            AddMessage(ss.str(), EVENT_DANGER);
                        }
                    }
                    else
                    {
                        ss << "The " << curr->m_Name << " launched an assault on ";
                        cRival* rival = GetRival(who);
                        if (rival && rival != curr.get())
                        {
                            int num = 0;
                            ss << rival->m_Name;
                            if (rival->m_NumGangs > 0)
                            {
                                sGang rG1 = g_Game->gang_manager().GetTempGang(rival->m_Power);
                                rG1.give_potions(10);

                                if (GangBrawl(cG1, rG1) == EFightResult::VICTORY)
                                {
                                    rival->m_NumGangs--;
                                    ss << (" and won.");
                                    num = (g_Dice % 2) + 1;
                                }
                                else
                                {
                                    ss << (" and lost.");
                                    curr->m_NumGangs--;
                                }
                            }
                            else
                            {
                                num = (g_Dice % 4) + 1;    // can do more damage if not fighting another gang
                            }
                            if (num > 0)
                            {
                                districts::take(rival->m_Businesses, num);
                                if (rival->m_Gold > 0)
                                {
                                    long gold = (g_Dice % 2000) + 45;    // get a random ammount
                                    if ((rival->m_Gold - gold) > 0)        // and if they have more than that
                                    {
                                        rival->m_Gold -= gold;            // take it
                                    }
                                    else                                // but if not
                                    {
                                        gold = rival->m_Gold;            // take all they have
                                        rival->m_Gold = 0;
                                    }
                                    income += gold;
                                }
                                // stage 3a: the brothel is the prize, so it is not burnt down; the girls run
                                if (rival->num_girls() > 0)
                                {
                                    int girls = lose_girls(*rival, (g_Dice % 3) + 1);
                                    ss << "\nThey scared off " << girls << (girls == 1 ? " girl" : " girls") << " of "
                                       << rival->m_BrothelName << ".";
                                }
                            }
                            AddMessage(ss.str());
                        }
                    }
                }
            }break;
            case MISS_CAPTUREGIRL:        // take girls from rivals
            {





            }break;
            case MISS_KIDNAPP:            // get new girls
            {
                if (g_Dice.percent(cG1.intelligence()))            // chance to find a girl
                {
                    // stage 5b: she is a real girl: free if they talk her into it, a slave if they take her
                    auto girl = g_Game->CreateRandomGirl(SpawnReason::KIDNAPPED);
                    if (girl)
                    {
                        girl->set_stat(STAT_HEALTH, 100);        // make sure she is at full health
                        if (g_Dice.percent(cG1.m_Stats[STAT_CHARISMA]))    // convince her
                        {
                            girl->remove_status(STATUS_SLAVE);
                            poaching::welcome(*girl, curr->m_Class);
                            give_girl(*curr, std::move(girl));
                        }
                        else                // try to kidnap her
                        {
                            switch(AttemptCapture(cG1, *girl)) {
                                case EAttemptCaptureResult::SUBMITS:
                                case EAttemptCaptureResult::CAPTURED:
                                    girl->set_slave();
                                    girl->set_stat(STAT_HEALTH, 100);
                                    poaching::welcome(*girl, curr->m_Class);
                                    give_girl(*curr, std::move(girl));
                                    break;
                                case EAttemptCaptureResult::ESCAPED:
                                    if (cG1.m_Num <= 0) curr->m_NumGangs--;
                                    break;
                            }
                        }
                    }
                }
            }break;
            case MISS_CATACOMBS:        // random but dangerous
            {
                int num = cG1.m_Num;
                for (int i = 0; i < num; i++)
                {
                    if (!g_Dice.percent(cG1.combat())) cG1.m_Num--;
                }
                if (cG1.m_Num > 0)
                {
                    // determine loot
                    int gold = cG1.m_Num;
                    gold += g_Dice % (cG1.m_Num * 200);
                    income += gold;

                    int girls = 0;
                    while (g_Dice.percent(40) && girls <= 4)    // up to 4 girls
                    {
                        girls++;
                        // stage 5b: real girls, held as slaves
                        if (auto girl = g_Game->CreateRandomGirl(SpawnReason::CATACOMBS)) {
                            girl->set_slave();
                            girl->set_stat(STAT_HEALTH, 100);
                            poaching::welcome(*girl, curr->m_Class);
                            give_girl(*curr, std::move(girl));
                        }
                    }
                }
            } break;
            default: break; // No mission
            } // end mission switch
        } // end Gang Missions

        // process money
        totalincome += income; totalupkeep += upkeep; curr->m_Gold += income; curr->m_Gold += upkeep; profit = totalincome + totalupkeep;
        income = upkeep = 0;
        curr->m_LastIncome = totalincome;

        // the girls the gangs brought fit into the rooms. Stage 5b: the weakest slaves are sold at the slave market,
        // the weakest free girls are sent away
        while (curr->num_girls() > curr->max_girls())
        {
            const int sale = sell_weakest(*curr, false);
            if (sale < 0) lose_weakest(*curr);
            else totalincome += sale;
        }
        // stage 5b: a girl who does not earn her room goes, one a week: a slave is sold, a free girl sent away
        if (sGirl* weak = rival_girls::weakest(curr->m_Girls, curr->m_Class))
        {
            if (rival_girls::net_income(*weak, curr->m_Class) < 0)
            {
                if (weak->is_slave()) totalincome += std::max(0, sell_weakest(*curr, false));
                else lose_weakest(*curr);
            }
        }
        // stage 5b: a rival in retreat that runs short of gold sells a slave a week to pay its men
        if (curr->m_Stance == diplomacy::EStance::RETREAT) totalincome += std::max(0, sell_weakest(*curr, true));

        // stage 3a: a rival that cannot pay a month of upkeep is in trouble: it hires and buys nothing, and it sells
        // its brothel to the player (Takeover.h). Without any gold, its men and its girls leave.
        if (curr->m_Gold < 0)
        {
            if (curr->m_NumGangs > 0) curr->m_NumGangs--;
            if (curr->num_girls() > 0) lose_girls(*curr, std::max(1, curr->num_girls() / 10));
            curr->m_BribeRate = 0;
        }
        // Once in trouble, the rival stays there until it has twice the line again, so that the player has some weeks
        // to buy the brothel.
        const int trouble_line = curr->trouble_line();
        const bool was_in_trouble = curr->m_InTrouble;
        curr->m_InTrouble = curr->m_Gold < (was_in_trouble ? 2 * trouble_line : trouble_line);
        if (curr->m_InTrouble && !was_in_trouble)
        {
            AddMessage(curr->m_Name + " cannot pay the gangs and the girls, and sells " + curr->m_BrothelName +
                       " for " + std::to_string(takeover::buyout_price(*curr)) + " gold. Click it on the town map: "
                       "you can also take " + curr->m_Name + " as your tributary.", EVENT_GOODNEWS);
        }
        else if (was_in_trouble && !curr->m_InTrouble && curr->m_Relation != ERivalRelation::TRIBUTARY)
        {
            AddMessage(curr->m_Name + " is out of trouble, and " + curr->m_BrothelName + " is no longer for sale.");
        }
        if (!curr->m_InTrouble)
        {
            // a better class for the brothel, once it is nearly full and there is gold for the licence and a reserve.
            // Stage 5b: only if its girls earn more there above their dearer rooms, and the reserve is the one of
            // the better class
            const auto next = establishment::next_class(curr->m_Class);
            if (curr->m_Class != establishment::EClass::SALON && curr->num_girls() * 4 >= curr->max_girls() * 3 &&
                rival_girls::net_income(curr->m_Girls, next) > 0 &&
                curr->m_Gold - upgrade_cost(curr->m_Class) >=
                        std::max(RIVAL_RESERVE, curr->trouble_line_as(next) + SPENDING_BUFFER))
            {
                const int cost = upgrade_cost(curr->m_Class);
                curr->m_Gold -= cost;
                totalupkeep -= cost;
                curr->m_Class = establishment::next_class(curr->m_Class);
                AddMessage(curr->m_Name + " has made " + curr->m_BrothelName + " a " +
                           establishment::class_data(curr->m_Class).Name + ".");
            }
            // stage 5b: new girls are bought at the slave market (market_leaving), not here
            // hire gangs
            int gangsavailable = std::max(0, (g_Dice % 5) - 2);
            while (curr->m_Gold - cRival::GANG_WAGE >= 0 && gangsavailable > 0 && curr->m_NumGangs < MAX_RIVAL_GANGS)
            {
                curr->m_NumGangs++;
                gangsavailable--;
            }
        }
        profit = totalincome + totalupkeep;

        // adjust their bribe rate
        if (profit > 600)         curr->m_BribeRate += (long)(50);    // if doing well financially then increase
        else if (profit < 0)    curr->m_BribeRate -= (long)(50);    // if loosing money decrease
        if (curr->m_BribeRate < 0) curr->m_BribeRate = 0;            // check 0

        // stage 5b: the owner lives off the house. Each week he takes a share of the gold that it does not need: what is
        // above its reserve and, below a salon, the price of the next class that it saves for. At war he leaves it the
        // gold for the war wages.
        if (!curr->m_InTrouble && !curr->at_war())
        {
            int keep = std::max(RIVAL_RESERVE, spending_reserve(*curr));
            if (curr->m_Class != establishment::EClass::SALON) keep += upgrade_cost(curr->m_Class);
            if (curr->m_Gold > keep) curr->m_Gold -= (curr->m_Gold - keep) * OWNER_TAKE_PERCENT / 100;
        }


        // stage 3c: the truce, the tribute, a losing war and the attitude
        diplomacy_week(*curr);

        // `J` bookmark - rival money at the end of their turn
        g_LogFile.log(ELogLevel::DEBUG, 
                "Processing Rival: ", curr->m_Name, " | Starting Gold: ", 
                startinggold,  " | Income: ", totalincome, " | Upkeep: ", totalupkeep,
                " | Profit: ", totalincome + totalupkeep, " | Ending Gold: ", curr->m_Gold);
    }
}

cRival* cRivalManager::GetRandomRival(std::function<bool(const cRival&)> predicate)
{
    if(m_Rivals.empty())
        return nullptr;

    if(predicate) {
        RandomSelector<cRival> selector;
        for(auto& rival : m_Rivals) {
            if(predicate(*rival))
                selector.process(rival.get());
        }
        return selector.selection();
    } else {
        int number = g_Dice % m_Rivals.size();
        return m_Rivals[number].get();
    }
}

// check a random rival for gangs
cRival* cRivalManager::GetRandomRivalWithGangs()
{
    return GetRandomRival([](const cRival& rv){
        return rv.m_NumGangs > 0;
    });
}

// check a random rival for gangs
cRival* cRivalManager::GetRandomRivalWithBusinesses()
{
    return GetRandomRival([](const cRival& rv){
        return rv.businesses() > 0;
    });
}

// `J` added - hit whoever has the most brothels; stage 3a: the rival at war, or the one with the most girls
cRival* cRivalManager::GetRandomRivalToSabotage()
{
    // Unlike the other "GetRandomRival..." functions this one is not random. Before stage 3a it went after the rival
    // with the most brothels; now every rival has one, so it goes after the rival at war with the player, or else the
    // one with the most girls. On ties, the first rival in the list wins, same as the original loop.
    // Stage 3c: never one under a truce or a tributary.
    if (cRival* rival = enemy()) return rival;
    cRival* best = nullptr;
    for(auto& rival : m_Rivals) {
        if (spared(*rival)) continue;
        if(best == nullptr || best->num_girls() < rival->num_girls())
            best = rival.get();
    }
    return best;
}

// how many businesses are controlled by rivals
int cRivalManager::GetNumBusinesses()
{
    int number = 0;
    for(auto& rival : m_Rivals)
        number += rival->businesses();
    return number;
}

int cRivalManager::GetNumRivalGangs()
{
    int number = 0;
    for(auto& rival : m_Rivals)
        number += rival->m_NumGangs;
    return number;
}

// this will return the most influential rival or null if there were no rivals with influence
cRival* cRivalManager::get_influential_rival()
{
    cRival* top = nullptr;
    for(auto& rival : m_Rivals)
    {
        // if the rival has no influence, skip on
        if (rival->m_Influence <= 0) continue;
        // If we don't have a candidate yet, anyone with influence will do.
        // And since we already weeded out the influence-less rivals at this point...
        if (top == nullptr) { top = rival.get(); continue; }
        // is the current rival more influential than the the one we have our eye on?
        if (rival->m_Influence < top->m_Influence) continue;
        top = rival.get();
    }
    return top;
}

cRival* cRivalManager::GetRival(int number)
{
    if(number < m_Rivals.size()) {
        return m_Rivals[number].get();
    }
    return nullptr;
}

tinyxml2::XMLElement& cRivalManager::SaveRivalsXML(tinyxml2::XMLElement& elRoot)
{
    auto& elRivalManager = PushNewElement(elRoot, "Rival_Manager");
    if (m_FirstGangWeek >= 0) elRivalManager.SetAttribute("FirstGangWeek", m_FirstGangWeek);
    if (m_NewRivals) elRivalManager.SetAttribute("NewRivals", true);
    if (m_NoDealsUntil >= 0) {
        elRivalManager.SetAttribute("NoDealsUntil", m_NoDealsUntil);
        elRivalManager.SetAttribute("BrokenWith", m_BrokenWith.c_str());
    }
    auto& elRivals = PushNewElement(elRivalManager, "Rivals");

    for(auto& current : m_Rivals)
    {
        g_LogFile.log(ELogLevel::DEBUG, "saving rival: ", current->m_Name);

        auto& elRival = PushNewElement(elRivals, "Rival");
        elRival.SetAttribute("Name", current->m_Name.c_str());
        // stage 3a: the brothel on the map
        elRival.SetAttribute("BrothelName", current->m_BrothelName.c_str());
        elRival.SetAttribute("Lot", current->m_Lot.c_str());
        elRival.SetAttribute("Class", static_cast<int>(current->m_Class));
        elRival.SetAttribute("Rooms", current->m_Rooms);
        elRival.SetAttribute("Power", current->m_Power);
        elRival.SetAttribute("Gold", current->m_Gold);
        // stage 5b: its girls; the number is kept for an older version of the game
        elRival.SetAttribute("NumGirls", current->num_girls() + current->m_GirlsToCreate);
        if (current->m_GirlsToCreate > 0) elRival.SetAttribute("GirlsToCreate", current->m_GirlsToCreate);
        current->m_Girls.SaveXML(PushNewElement(elRival, "Girls"));
        elRival.SetAttribute("NumGangs", current->m_NumGangs);
        elRival.SetAttribute("BribeRate", current->m_BribeRate);
        districts::save_counts(elRival, "Businesses-", current->m_Businesses);
        switch (current->m_Relation) {
            case ERivalRelation::WAR:       elRival.SetAttribute("Relation", "war"); break;
            case ERivalRelation::TRUCE:     elRival.SetAttribute("Relation", "truce"); break;
            case ERivalRelation::TRIBUTARY: elRival.SetAttribute("Relation", "tributary"); break;
            case ERivalRelation::ALLIED:
                elRival.SetAttribute("Relation", "allied");
                elRival.SetAttribute("AllyAgainst", current->m_AllyAgainst.c_str());
                break;
            default: break;
        }
        if (current->m_InTrouble) elRival.SetAttribute("InTrouble", true);
        // stage 3c: diplomacy
        elRival.SetAttribute("Character", diplomacy::key(current->m_Character));
        current->m_Attitude.save(elRival);
        if (current->m_TruceWeeks > 0) elRival.SetAttribute("TruceWeeks", current->m_TruceWeeks);
        if (current->m_WarStartGangs > 0) elRival.SetAttribute("WarStartGangs", current->m_WarStartGangs);
        if (current->m_OffersTruce) elRival.SetAttribute("OffersTruce", true);
        if (current->m_GiftWeek >= 0) elRival.SetAttribute("GiftWeek", current->m_GiftWeek);
        elRival.SetAttribute("LastIncome", current->m_LastIncome);
        // stage 5a: the stance and the player's blows
        if (current->m_Stance != diplomacy::EStance::EXPANSION)
            elRival.SetAttribute("Stance", diplomacy::stance_key(current->m_Stance));
        if (current->m_LastHitWeek >= 0) {
            elRival.SetAttribute("LastHitWeek", current->m_LastHitWeek);
            elRival.SetAttribute("HitDistrict", current->m_HitDistrict);
            elRival.SetAttribute("HitReason", current->m_HitReason.c_str());
        }
        if (current->m_GangsBeforeHits > 0) elRival.SetAttribute("GangsBeforeHits", current->m_GangsBeforeHits);
        // stage 5c: girls changing hands
        if (current->m_HitGirls) elRival.SetAttribute("HitGirls", true);
        if (current->m_OfferWeek >= 0) elRival.SetAttribute("OfferWeek", current->m_OfferWeek);
        if (current->m_PoachWeek >= 0) elRival.SetAttribute("PoachWeek", current->m_PoachWeek);
        if (current->m_PoachGirl != 0) {
            elRival.SetAttribute("PoachGirl", current->m_PoachGirl);
            elRival.SetAttribute("PoachHouse", current->m_PoachHouse);
        }
        if (!current->m_LostGirls.empty()) {
            std::string ids;
            for (std::uint64_t id : current->m_LostGirls) ids += (ids.empty() ? "" : " ") + std::to_string(id);
            elRival.SetAttribute("LostGirls", ids.c_str());
        }
        if (current->m_BuybackWeek >= 0) elRival.SetAttribute("BuybackWeek", current->m_BuybackWeek);
    }
    return elRivalManager;
}

bool cRivalManager::LoadRivalsXML(const tinyxml2::XMLElement* pRivalManager)
{
    if (pRivalManager == nullptr) return false;
    m_FirstGangWeek = pRivalManager->IntAttribute("FirstGangWeek", -1);
    m_NewRivals = pRivalManager->BoolAttribute("NewRivals", false);
    m_NoDealsUntil = pRivalManager->IntAttribute("NoDealsUntil", -1);
    m_BrokenWith = pRivalManager->Attribute("BrokenWith") ? pRivalManager->Attribute("BrokenWith") : "";

    auto pRivals = pRivalManager->FirstChildElement("Rivals");
    if (pRivals)
    {
        for (auto pRival = pRivals->FirstChildElement("Rival"); pRival != nullptr; pRival = pRival->NextSiblingElement("Rival"))
        {
            auto current = std::make_unique<cRival>();

            if (pRival->Attribute("Name"))
            {
                current->m_Name = pRival->Attribute("Name");
            }
            if (const char* brothel = pRival->Attribute("BrothelName")) current->m_BrothelName = brothel;
            if (const char* lot = pRival->Attribute("Lot")) current->m_Lot = lot;
            // stage 3a: a rival without a brothel on the map cannot be beaten; the converter dropped them all
            if (current->m_Lot.empty()) continue;
            current->m_Class = static_cast<establishment::EClass>(
                    std::max(0, std::min(establishment::NUM_CLASSES - 1, pRival->IntAttribute("Class", 0))));
            current->m_Rooms = pRival->IntAttribute("Rooms", town_lots::brothel_lot(current->m_Lot).Rooms);
            pRival->QueryIntAttribute("Power", &current->m_Power);
            pRival->QueryAttribute("BribeRate", &current->m_BribeRate);
            // stage 3c: by district; a save from before has one number, split by the sizes of the districts
            if (!districts::load_counts(*pRival, "Businesses-", current->m_Businesses)) {
                current->m_Businesses = districts::split(pRival->IntAttribute("BusinessesExtort", 0));
            }
            pRival->QueryAttribute("Gold", &current->m_Gold);
            // stage 5b: its girls; a save of format 10 has only their number, and they are made after loading
            if (const auto* girls = pRival->FirstChildElement("Girls")) {
                current->m_Girls.LoadXML(*girls);
                current->m_GirlsToCreate = std::max(0, pRival->IntAttribute("GirlsToCreate", 0));
            } else {
                current->m_GirlsToCreate = std::max(0, pRival->IntAttribute("NumGirls", 0));
            }
            pRival->QueryIntAttribute("NumGangs", &current->m_NumGangs);
            const std::string relation = pRival->Attribute("Relation") ? pRival->Attribute("Relation") : "";
            current->m_Relation = relation == "war" ? ERivalRelation::WAR
                                : relation == "truce" ? ERivalRelation::TRUCE
                                : relation == "tributary" ? ERivalRelation::TRIBUTARY
                                : relation == "allied" ? ERivalRelation::ALLIED : ERivalRelation::NEUTRAL;
            if (current->m_Relation == ERivalRelation::ALLIED && pRival->Attribute("AllyAgainst"))
                current->m_AllyAgainst = pRival->Attribute("AllyAgainst");
            current->m_InTrouble = pRival->BoolAttribute("InTrouble", false);
            // stage 3c: diplomacy; the converter gives the rivals of an older save their characters
            const char* character = pRival->Attribute("Character");
            if (!character || !diplomacy::by_key(character, current->m_Character))
                current->m_Character = diplomacy::random_character();
            current->m_Attitude.load(*pRival);
            current->m_TruceWeeks = pRival->IntAttribute("TruceWeeks", 0);
            if (current->m_Relation == ERivalRelation::TRUCE && current->m_TruceWeeks <= 0)
                current->m_TruceWeeks = diplomacy::TRUCE_WEEKS;
            current->m_WarStartGangs = pRival->IntAttribute("WarStartGangs", 0);
            current->m_OffersTruce = pRival->BoolAttribute("OffersTruce", false);
            current->m_GiftWeek = pRival->IntAttribute("GiftWeek", -1);
            current->m_LastIncome = pRival->IntAttribute("LastIncome", 0);
            // stage 5a: an older save has no stance and no blows: expansion
            if (const char* stance = pRival->Attribute("Stance")) diplomacy::stance_by_key(stance, current->m_Stance);
            current->m_LastHitWeek = pRival->IntAttribute("LastHitWeek", -1);
            current->m_HitDistrict = pRival->IntAttribute("HitDistrict", -1);
            if (const char* reason = pRival->Attribute("HitReason")) current->m_HitReason = reason;
            current->m_GangsBeforeHits = pRival->IntAttribute("GangsBeforeHits", 0);
            // stage 5c: girls changing hands (an older save has none of it)
            current->m_HitGirls = pRival->BoolAttribute("HitGirls", false);
            current->m_OfferWeek = pRival->IntAttribute("OfferWeek", -1);
            current->m_PoachWeek = pRival->IntAttribute("PoachWeek", -1);
            current->m_PoachGirl = pRival->Unsigned64Attribute("PoachGirl", 0);
            current->m_PoachHouse = pRival->IntAttribute("PoachHouse", 0);
            if (const char* ids = pRival->Attribute("LostGirls")) {
                std::istringstream in(ids);
                std::uint64_t id = 0;
                while (in >> id) current->m_LostGirls.push_back(id);
            }
            current->m_BuybackWeek = pRival->IntAttribute("BuybackWeek", -1);
            if (current->m_BrothelName.empty()) current->m_BrothelName = new_brothel_name();

            g_LogFile.log(ELogLevel::DEBUG, "loaded rival: ", current->m_Name);

            m_Rivals.push_back(std::move(current));
        }
    }
    return true;
}

cRival& cRivalManager::CreateRival(establishment::EClass c, const std::string& lot, int gold, int gangs, int girls,
                                   int businesses)
{
    auto rival = std::make_unique<cRival>();
    rival->m_Class = c;
    rival->m_Lot = lot;
    rival->m_Rooms = town_lots::brothel_lot(lot).Rooms;
    rival->m_Gold = gold;
    rival->m_NumGangs = gangs;
    // stage 5b: real girls, trained for the class of the house
    add_new_girls(*rival, std::max(0, std::min(girls, rival->max_girls())));
    // the businesses come from the free ones; stage 3c: most of them in its home district
    rival->m_Businesses = districts::split_for_rival(businesses, districts::free_businesses(),
                                                     districts::home_of(lot));
    rival->m_Power = rival_power(*rival);
    // stage 3c: the character; the new game picks it apart
    rival->m_Character = diplomacy::random_character();
    for (;;)
    {
        rival->m_Name = names.random();
        if (!NameExists(rival->m_Name)) break;
    }
    rival->m_BrothelName = new_brothel_name();
    g_LogFile.log(ELogLevel::DEBUG, "Creating New Rival: ", rival->m_Name,
           "     | Lot: ", rival->m_Lot,
           "     | Class: ", establishment::class_data(rival->m_Class).Name,
           "     | Gold : ", rival->m_Gold,
           "     | Girls: ", rival->num_girls(),
           "     | Gangs: ", rival->m_NumGangs,
           "     | Busns: ", rival->businesses());

    m_Rivals.push_back(std::move(rival));
    return *m_Rivals.back();
}

namespace {
    /// What a rival of a class starts with (stage 3a): the better prize is harder to take.
    struct sRivalStart { int Gold; int Gangs; int Girls; int Businesses; };
    sRivalStart rival_start(establishment::EClass c) {
        switch (c) {
            case establishment::EClass::SALON:     return {30000, 6, 25, 20 + g_Dice % 11};
            case establishment::EClass::TOWNHOUSE: return {15000, 4, 18, 15 + g_Dice % 11};
            default:                               return {8000, 3, 12, 10 + g_Dice % 11};
        }
    }
}

void cRivalManager::CreateStartingRivals()
{
    auto lots = free_lots();
    // shuffled, so that the salon is not always on the same lot
    for (std::size_t i = lots.size(); i > 1; --i) std::swap(lots[i - 1], lots[g_Dice % i]);
    // with fewer lots (an older save), still one of each class first
    for (std::size_t i = 0; i < lots.size() && i < (std::size_t)diplomacy::STARTING_RIVALS; ++i)
    {
        const auto c = starting_class((int)i);
        const auto start = rival_start(c);
        cRival& rival = CreateRival(c, lots[i], start.Gold, start.Gangs, start.Girls, start.Businesses);
        // stage 3c: the character the player picked for it, or chance
        if (const auto* character = starting_character((int)i)) rival.m_Character = *character;
    }
}

bool cRivalManager::NameExists(const std::string& name)
{
    for(auto& current : m_Rivals)
    {
        if (current->m_Name == name) return true;
    }
    return false;
}

bool cRivalManager::CreateRandomRival()
{
    const auto lots = free_lots();
    if (lots.empty()) return false;
    const int roll = g_Dice % 100;
    const auto c = roll < 60 ? establishment::EClass::DIVE
                             : (roll < 90 ? establishment::EClass::TOWNHOUSE : establishment::EClass::SALON);
    const auto start = rival_start(c);
    CreateRival(c, lots[g_Dice % lots.size()], start.Gold, start.Gangs, start.Girls, start.Businesses);
    return true;
}

void cRivalManager::RemoveRival(cRival* rival)
{
    // stage 5b: the girls still with it scatter; a unique girl goes back to the town
    release_girls(*rival);
    m_Rivals.erase(std::find_if(m_Rivals.begin(), m_Rivals.end(), [rival](auto& c) { return c.get() == rival; }));
}

// `J` moved from cBrothel
void cRivalManager::check_rivals()
{
    int num_rivals = GetNumRivals();
    static bool peace = false;
    if (num_rivals == 0 && !peace)                // if there are no rivals, and we were not at peace last turn, peace has broken out
    {
        peace = true;
        peace_breaks_out();
    }
    // stage 3a: a new rival needs a free lot of the brothel street
    if (free_lots().empty()) return;
    // we only create new rivals after the game has been won
    // `J` added a chance for a new rival before the game is won
    if (g_Game->player().m_WinGame == false && g_Dice.percent(100 - num_rivals)) return;
    if (g_Dice.percent(70)) return;                // create new random rival or not!
    if (!CreateRandomRival()) return;
    peace = false;                                // flag the war as on again, (should be a field somewhere)
    g_Game->push_message(new_rival_text(), COLOR_WARNING);
}

// `J` moved from cBrothel
std::string cRivalManager::new_rival_text()
{
    std::stringstream ss;

    enum {
        Slaver = 0,
        Gladiator = 1,
        Goon = 2,
        Slave = 3,
        Mage = 4,
        Demon = 5,
        Priest = 6,
        Noble = 7,
        Technologist = 8,
        Patriarch = 9,    // or Matriarch
        MaxChallengers = 10
    };

    bool male = g_Dice.percent(75);
    /*
    *    let's put the gender specific terms in
    *    variables. Might make the code cleaner
    */
    std::string man, boy, He, he, him, his, sorcerer, gladiator, fellow, patriarch;
    if (male)
    {
        He = "He";
        he = "he";
        him = "him";
        his = "his";
        man = "man";
        boy = "boy";
        sorcerer = "sorcerer";
        gladiator = "gladiator";
        fellow = "fellow";
        patriarch = "patriarch ";
    }
    else
    {
        He = "She";
        he = "she";
        him = "her";
        his = "her";
        man = "woman";
        boy = "girl";
        sorcerer = "sorceress";
        gladiator = "gladiatrix";
        fellow = "wench";            // not sure what the feminine of "fellow" is I did wonder about "fellatrix"...
        patriarch = "matriarch ";
    }

    switch (g_Dice.random(MaxChallengers))
    {
    case Slaver:
        ss << "A lieutenant reports that one of the professional slavers, finding customers be scarce, has taken to whoring out " << his << " slavegirls to make ends meet. Your men arranged a meet with " << him << " in order to explain your position on the subject, but the discussion did not go well, ending with bared steel and threats of blood.\n \nIt would seem you have a challenger.";
        break;
    case Gladiator:
        ss << "Ask any Crossgate sports fan who rules the Arenas of the city. Almost always, the answer will be the same. For five long years one " << gladiator << " has stood " << his << " ground on the bloody sands and defied all who came before " << him << ".\n \nLast week, the " << gladiator << " bought " << his << " freedom from the arena, and chose to celebrate the occasion at one of your brothels. Sadly, an overindulgence in wine led to harsh words and a rash vow to show you how a whorehouse SHOULD be run.\n \nWith anyone else, the matter would have ended when the morning brought sobriety. But this is a " << man << " who has never turned " << his << " back on any sort of challenge. With wealthy admirers supplying premises and finance, and with a handful of arena veterans to provide the core of " << his << " enforcers, this is a challenger you would be foolish to ignore.";
        break;
    case Goon:
        ss << "The " << boy << " was just skin and bones; a dull eyed waif from gutters of Sleaze Street, a dozen like " << him << " on any street corner. But put a knife in " << his << " hands and the " << boy << " became an artist, painting effortless masterpieces in blood and greased lightning.\n \nQuickly recruited into one of the goon squads, it soon became apparent that behind that flat unblinking stare, there lurked a mind almost as keen as " << his << " blades. The " << boy << " rose quickly, coming to head " << his << " own squad before becoming one of your trusted lieutenants. If only " << his << " ambition had stopped there...\n \n" << "" << ((male) ? "His" : "Her") << " challenge was almost over before it began; for you that is. That you still live says more about the skill of your healers than any talent you might lay claim to. Your newest rival is not only a deadly fighter and a clever strategist, but one who knows your operation, inside and out.\n \nThis will not be easy.";
        break;
    case Slave:
        ss << "There are ways to beat a slaver tattoo. It wouldn't do were that to become widely known, of course. Nevertheless there are ways around it. One such is to find an area of unstable spacetime. Do it right, and you can overload the tracking spell, and the enchantment just falls apart. This is, of course wildly dangerous, but many escapees nevertheless head straight for the Crossgate sewers, which on a bad day can give the catacombs a run for their money.\n \nOver time, a community of ecapees has grown up in the sewers, survivor types, grown hardy in the most hostile environment. And as long as they stay down there, no one much minds. If nothing else they keep the monster population down. But now they seem to be organising a crusade. Against slavery. Against exploitation. Against you.\n \nRumour has it that their leader is one of your offspring, conceived of rape, born into slavery. True or not, this new factions seems determined to bring about your downfall.\n \nThis time, as the bards would say, it is personal.";
        break;
    case Mage:
        ss << "The " << sorcerer << " blew into town with a travelling entertainer show, promising exotic pleasures and the taste of forbidden fruit. But behind the showman's patter and the coloured smoke, the pleasures on offer were of a distinctly carnal nature, and no more exotic than those you yourself could offer.\n \nFor a travelling show, this need not be a problem. For a week, or even two, you can stand to see a little competition. However, the newcomer has been here a month now and shows no sign of moving on. On the contrary, he appears to be shopping for permanent premises.\n \nWith this in mind, you send some men to explain the situation. To everyone's surprise, it turns out that behind the glib charlatanry, there lies genuine magecraft, most likely tantric in nature.\n \nIn your organisation you have no shortage of mages. Any fighting force in Crossgate needs a battle mage or two. This newcomer however operates on a level far beyond what you are used to. And he seems determined to stay, and challenge you for control of the city.";
        break;
    case Priest:
        break;
    case Noble:
        ss << "They say " << he << " is a noble, an exile from " << his << " native land. Certainly, " << he << " has the manners of a courtier and the amused weariness of the jaded dilettante.\n \nAnd yet it seems there is steel behind the foppery, as many a Crossgate duelist has learned. And a wit to match the blade as well. An admirable " << fellow << " this, one you would be pleased to call 'friend', if only ...\n \nEarlier this week, your men were explaining to a handful of freelance scrubbers how prostitution worked in this city. If only " << he << " had not chosen to take the women's side against your men. If only " << his << " rash defiance had not caught the imagination of the city's duellists.\n \nAlas, such was not to be.\n \nEn Garde!";
        break;
    case Technologist:
        ss << "From the distant city of Abby's Crossing comes a new rival to challenge for your throne, wielding some strange non-magic " << he << " calls 'technology', an alien art of smoke and steam and noise and lighting; one they say functions strangely in Mundiga, when it chooses to work at all.\n \nBut the hollow metal men that make up " << his << " enforcers would seem to work with deadly efficicency and the strange collapsible maze " << he << " calls a 'tesseract' seems to share many properties with the catacombs under your headquarters. Then there are rumours of strange procedures that can break a slavegirl's will, far faster than the most skilled of Crossgate's torturers.\n \nIn short, far from unreliable, " << his << " arts seem deadly efficient to you. You have no idea what other surprises this otherworldly artisan may have up " << his << " sleeve, but one thing is for certain: this challenge may not go unanswered.";
        break;
    case Patriarch:
        ss << "Outside the walls of Crossgate, there is a shanty-town maze of tumbledown hovels, teeming with the poorest and most desperate of the City's inhabitants. Polygamy and incest are rife here, and extended families can run into the hundreds\n \nOne such family is ruled by the iron will of a dreadful old " << patriarch << " with a well earned reputation for utter ruthlessness. For years " << he << " has sent " << his << " progeny to the city markets, to trade, to steal, to bring back money for the clan in any way they can.\n \nNow it seems they are expanding their operation to include organised prostitution. Bad move.\n \nSomething about the " << patriarch << "'s operation disturbs you. There is a coldness in the way " << he << " sends sons and grandsons out to die for " << him << "; the way " << he << " casually rapes and enslaves " << his << " own daughters and granddaughters before sending them off to whore for " << him << ". This " << man << " holds up a mirror to what you are - or perhaps to what you could easily become. The image it presents is far from flattering.\n \nPersonal feelings aside, this is a situation that can only get worse. The time to end this, is now.";
        break;
    case Demon:
        ss << "Somewhere in Crossgate, a hand trembled inscribing a pentagram; a tongue stumbled over the nine syllables of the charm of binding. A magical being slipped his arcane bonds and slaughtered those mages foolish enough to dream they might command it.\n \nA demon lord now stalks the streets of the city.\n \nWhich, in itself, is not so big a deal. It is not of unheard that the aristocracy of Hell should find themselves stumbling dazed and confused through Crossgate market. They just tend to recover quickly and promptly open a portal home.\n \nBut not this one. This one chooses to briefly linger, to partake of Crossgate society and seek such amusements as the city can offer. Unfortunately, it seems the demon finds amusement trafficking in human misery and human sex. As do you, in the eyes of many.\n \nFor a demon, 'briefly' may be anything from a day to a thousand years. You cannot afford to wait until it grows bored. A demon lord is a formidable opponent, but to ignore this challenge will send entirely the wrong signal to the other would be whore-masters in the city.\n \nLike it or not, this means war.";
        break;
    }
    return ss.str();
}

// `J` moved from cBrothel
void cRivalManager::peace_breaks_out()
{
    std::stringstream ss;
    // if the PC already won, this is just an minor outbreak of peace in the day-to-day feuding in crossgate
    if (g_Game->player().m_WinGame)
    {
        ss << "The last of your challengers has been overthrown. Your domination of Crossgate is absolute.\n \nUntil the next time that is...";
        g_Game->push_message(ss.str(), COLOR_POSITIVE);
        return;
    }
    // otherwise, the player has just won flag it as such
    g_Game->player().m_WinGame = true;
    // let's have a bit of chat to mark the event
    ss.str("");
    ss << "The last of your father's killers has been brought before you for judgement. None remain who would dare to oppose you. For all intents and purposes, the city is yours.\n \nWhether or not your father will rest easier for your efforts, you cannot say, but now, with the city at your feet, you feel sure he would be proud of you at this moment.\n \nBut pride comes before a fall, and in Crossgate, complacency kills. The city's slums and slave markets and the fighting pits are full of hungry young bloods burning to make their mark on the world, and any one of them could rise to challenge you at any time.\n \nYou may have seized the city, but holding on to it is never going to be easy.";
    g_Game->push_message(ss.str(), COLOR_POSITIVE);
    return;
}

void cRivalManager::AddMessage(std::string message, EEventType event_type) {
    m_Events.AddMessage(std::move(message), event_type);
}

bool cRival::is_defeated() const
{
    // stage 3a: a rival is beaten when the brothel is gone (taken over); see Takeover.h
    return m_Lot.empty();
}

int cRival::weekly_upkeep() const
{
    // stage 3a: at war, the men want war wages, so that a long war bleeds the rival
    const int wage = at_war() ? WAR_WAGE : GANG_WAGE;
    // stage 5b: the rooms of its girls cost what they cost the player
    return std::max(0, m_BribeRate) + rival_girls::upkeep(m_Girls, m_Class) + std::max(0, m_NumGangs) * wage;
}

int cRival::trouble_line() const
{
    return trouble_line_as(m_Class);
}

int cRival::trouble_line_as(establishment::EClass c) const
{
    return TROUBLE_WEEKS * (std::max(0, m_BribeRate) + rival_girls::upkeep(m_Girls, c) +
                            std::max(0, m_NumGangs) * GANG_WAGE);
}

std::vector<std::string> cRivalManager::free_lots() const
{
    const auto taken = g_Game ? g_Game->buildings().taken_lots() : std::set<std::string>{};
    std::vector<std::string> free;
    for (const auto& lot : town_lots::rival_lots()) {
        if (taken.count(lot) == 0 && rival_on(lot) == nullptr) free.push_back(lot);
    }
    return free;
}

cRival* cRivalManager::rival_on(const std::string& lot) const
{
    if (lot.empty()) return nullptr;
    for (const auto& rival : m_Rivals) {
        if (rival->m_Lot == lot) return rival.get();
    }
    return nullptr;
}

cRival* cRivalManager::enemy() const
{
    for (const auto& rival : m_Rivals) {
        if (rival->at_war()) return rival.get();
    }
    return nullptr;
}

void cRivalManager::declare_war(cRival& rival)
{
    // one war at a time: the screens ask why_not_war first; anyone else calling ends the old war without a truce
    for (auto& other : m_Rivals) {
        if (other.get() != &rival && other->at_war()) {
            other->m_Relation = ERivalRelation::NEUTRAL;
            other->m_OffersTruce = false;
        }
    }
    const bool breach = rival.at_peace_by_word();
    const bool vengeful = rival.is(diplomacy::ECharacter::VENGEFUL);
    rival.m_Relation = ERivalRelation::WAR;
    rival.m_TruceWeeks = 0;
    rival.m_OffersTruce = false;
    rival.m_WarStartGangs = rival.m_NumGangs;
    rival.m_Attitude.offend(diplomacy::WAR, "war", vengeful);
    if (breach) {
        rival.m_Attitude.offend(diplomacy::BREACH, "you broke your word", vengeful);
        m_NoDealsUntil = (g_Game ? (int)g_Game->get_weeks_played() : 0) + diplomacy::BREACH_WEEKS;
        m_BrokenWith = rival.m_Name;
    }
}

std::string cRivalManager::why_not_war(const cRival& rival) const
{
    if (rival.at_war()) return "You are already at war with " + rival.m_Name + ".";
    if (const cRival* other = enemy()) {
        return "You are at war with " + other->m_Name + ". End that war with a truce first.";
    }
    return {};
}

void cRivalManager::make_peace()
{
    for (auto& rival : m_Rivals) {
        if (!rival->at_war()) continue;
        rival->m_Relation = ERivalRelation::NEUTRAL;
        rival->m_OffersTruce = false;
    }
}

// --- stage 3c: diplomacy ---

int cRivalManager::player_weight(const cRival& rival) const
{
    if (!rival.at_war() && player_safe()) return 0;
    return player_weight(rival, g_Game ? g_Game->gang_manager().GetNumGangs() : 0);
}

int cRivalManager::player_weight(const cRival& rival, int gangs)
{
    if (rival.at_war()) return 2;
    if (rival.at_peace_by_word()) return 0;
    int weight = diplomacy::player_weight(rival.m_Attitude.tier());
    // a predatory rival goes for the weak, a cautious one only for the much weaker
    if (rival.is(diplomacy::ECharacter::PREDATORY) && gangs < rival.m_NumGangs) weight *= 2;
    if (rival.is(diplomacy::ECharacter::CAUTIOUS)) {
        weight = rival.m_NumGangs > 0 && 2 * gangs <= rival.m_NumGangs ? weight / 2 : 0;
    }
    return weight;
}

districts::Counts cRivalManager::reachable(const cRival& rival, const districts::Counts& player) const
{
    if (reaches_anywhere(rival)) return player;
    districts::Counts reach{};
    for (auto d : districts::ALL) {
        if (districts::at(rival.m_Businesses, d) > 0) districts::at(reach, d) = districts::at(player, d);
    }
    return reach;
}

int cRivalManager::pick_target(const cRival& rival) const
{
    // as before stage 3c, a rival counts each rival (itself too, which wastes the mission) and the player once; the
    // attitude weighs the player (2 is once)
    const int rivals = 2 * (int)m_Rivals.size();
    const int roll = (int)(g_Dice % (rivals + player_weight(rival)));
    return roll >= rivals ? (int)m_Rivals.size() : roll / 2;
}

void cRivalManager::player_took(cRival& rival, districts::EDistrict district)
{
    const bool home = district == rival.home();
    rival.m_Attitude.offend(home ? diplomacy::TAKEN_AT_HOME : diplomacy::TAKEN,
                            home ? "your extortion in its home" : "your extortion",
                            rival.is(diplomacy::ECharacter::VENGEFUL));
    player_hit(rival, static_cast<int>(district), "your extortion " + std::string(districts::in(district)));
}

void cRivalManager::player_sabotaged(cRival& rival, bool at_home)
{
    rival.m_Attitude.offend(at_home ? diplomacy::SABOTAGE_AT_HOME : diplomacy::SABOTAGE,
                            at_home ? "your sabotage in its home" : "your sabotage",
                            rival.is(diplomacy::ECharacter::VENGEFUL));
    player_hit(rival, at_home ? static_cast<int>(rival.home()) : -1,
               at_home ? "your sabotage " + std::string(districts::in(rival.home())) : std::string("your sabotage"));
}

// --- stage 5a: the stance of the week ---

void cRivalManager::player_hit(cRival& rival, int district, const std::string& reason)
{
    rival.m_LastHitWeek = g_Game ? (int)g_Game->get_weeks_played() : 0;
    rival.m_HitDistrict = district;
    rival.m_HitReason = reason;
    rival.m_HitGirls = false;       // stage 5c: the blows on its girls set it again (RivalPoaching.cpp)
    // the gangs it had when the blows began: once they have cost it enough of them, it pulls back
    if (rival.m_GangsBeforeHits <= 0) rival.m_GangsBeforeHits = std::max(0, rival.m_NumGangs);
}

diplomacy::EStance cRivalManager::choose_stance(const cRival& rival, int week)
{
    diplomacy::sStanceInput input;
    input.Character = rival.m_Character;
    input.AtWar = rival.at_war();
    input.AtPeace = rival.at_peace_by_word();
    input.InTrouble = rival.m_InTrouble;
    input.Attitude = rival.m_Attitude.tier();
    input.WeeksSinceHit = rival.m_LastHitWeek < 0 ? -1 : std::max(0, week - rival.m_LastHitWeek);
    input.Gangs = rival.m_NumGangs;
    input.GangsBefore = std::max(rival.m_GangsBeforeHits, rival.at_war() ? rival.m_WarStartGangs : 0);
    return diplomacy::stance(input);
}

int cRivalManager::revenge_gangs(const cRival& rival)
{
    if (rival.m_Stance != diplomacy::EStance::REVENGE) return 0;
    const int gangs = rival.at_war() ? diplomacy::WAR_REVENGE_GANGS : diplomacy::REVENGE_GANGS;
    return std::max(0, std::min(gangs, rival.m_NumGangs));
}

std::string cRivalManager::revenge_reason(const cRival& rival)
{
    if (rival.at_war()) return "the war";
    return rival.m_HitReason.empty() ? std::string("your attacks") : rival.m_HitReason;
}

void cRivalManager::stance_week(cRival& rival)
{
    const int week = g_Game ? (int)g_Game->get_weeks_played() : 0;
    // left alone long enough out of war, the rival forgets what it had before the blows
    if (rival.m_GangsBeforeHits > 0 && !rival.at_war() &&
        (rival.m_LastHitWeek < 0 || week - rival.m_LastHitWeek >= diplomacy::CALM_WEEKS))
        rival.m_GangsBeforeHits = 0;
    const auto before = rival.m_Stance;
    rival.m_Stance = choose_stance(rival, week);
    if (rival.m_Stance == before) return;
    switch (rival.m_Stance) {
        case diplomacy::EStance::REVENGE:
            if (rival.at_war()) {
                AddMessage(rival.m_Name + " sends its gangs after you: two a week will come for your businesses and "
                           "your gold. Keep a gang on guard.", EVENT_WARNING);
            } else {
                const int weeks = diplomacy::revenge_weeks(rival.m_Character);
                AddMessage(rival.m_Name + " wants revenge for " + revenge_reason(rival) + ": a gang will come for "
                           "you each week. Keep a gang on guard, or leave " + rival.m_Name + " alone for " +
                           std::to_string(weeks) + " weeks.", EVENT_WARNING);
            }
            break;
        case diplomacy::EStance::RETREAT:
            AddMessage(rival.m_Name + " has lost too many men and pulls the rest back to guard " +
                       rival.m_BrothelName + ". It needs gold, and sells you its slaves at their market price: see its "
                       "girls on the town map.", EVENT_GOODNEWS);
            break;
        default:
            if (before == diplomacy::EStance::REVENGE) {
                AddMessage(rival.m_Name + " lets the matter rest and goes back to its business.");
            } else {
                AddMessage(rival.m_Name + " is no longer on the defensive and goes after business again.");
            }
            break;
    }
}

int cRivalManager::no_deals_weeks() const
{
    if (m_NoDealsUntil < 0 || !g_Game) return 0;
    return std::max(0, m_NoDealsUntil - (int)g_Game->get_weeks_played());
}

namespace {
    std::string no_deals_text(int weeks, const std::string& broken_with) {
        return "No rival deals with you for " + std::to_string(weeks) + (weeks == 1 ? " more week" : " more weeks") +
               ": you broke your word to " + broken_with + ".";
    }
    std::string possessive_of(const std::string& name) {
        return name + (!name.empty() && (name.back() == 's' || name.back() == 'S') ? "'" : "'s");
    }
    std::string more_gold(long price) {
        return "You need " + std::to_string(price - std::max(0L, (long)g_Game->gold().ival())) + " more gold.";
    }
}

int cRivalManager::ransom(const cRival& rival) const
{
    const int wages = std::max(diplomacy::MIN_RANSOM,
                               std::max(0, rival.m_NumGangs) * cRival::WAR_WAGE * diplomacy::RANSOM_WEEKS);
    return wages * diplomacy::ransom_percent(rival.m_Character) / 100;
}

std::string cRivalManager::why_not_ransom(const cRival& rival) const
{
    if (!rival.at_war()) return "You are not at war with " + rival.m_Name + ".";
    if (const int weeks = no_deals_weeks()) return no_deals_text(weeks, m_BrokenWith);
    if (!g_Game->gold().afford((double)ransom(rival))) return more_gold(ransom(rival));
    return {};
}

void cRivalManager::pay_ransom(cRival& rival)
{
    const int gold = ransom(rival);
    g_Game->gold().misc_debit((double)gold);
    rival.m_Gold += gold;
    start_truce(rival);
}

std::string cRivalManager::why_not_accept_truce(const cRival& rival) const
{
    if (!rival.at_war() || !rival.m_OffersTruce) return rival.m_Name + " does not offer a truce.";
    if (const int weeks = no_deals_weeks()) return no_deals_text(weeks, m_BrokenWith);
    return {};
}

int cRivalManager::accept_truce(cRival& rival)
{
    // a third of its businesses, from the districts where it holds the most
    const int ceded = rival.businesses() / diplomacy::CEDED_DIVISOR;
    for (int i = 0; i < ceded; ++i) {
        auto most = districts::EDistrict::ROSE_STREET;
        for (auto d : districts::ALL) {
            if (districts::at(rival.m_Businesses, d) > districts::at(rival.m_Businesses, most)) most = d;
        }
        districts::at(rival.m_Businesses, most)--;
        g_Game->gang_manager().add_businesses(most, 1);
    }
    start_truce(rival);
    return ceded;
}

void cRivalManager::start_truce(cRival& rival)
{
    rival.m_Relation = ERivalRelation::TRUCE;
    rival.m_TruceWeeks = diplomacy::TRUCE_WEEKS;
    rival.m_OffersTruce = false;
    end_alliances_against(rival);
}

void cRivalManager::end_alliances_against(const cRival& enemy)
{
    for (auto& ally : m_Rivals) {
        if (ally->m_Relation != ERivalRelation::ALLIED || ally->m_AllyAgainst != enemy.m_Name) continue;
        ally->m_Relation = ERivalRelation::NEUTRAL;
        ally->m_AllyAgainst.clear();
        AddMessage("The truce with " + enemy.m_Name + " ends " + possessive_of(ally->m_Name) +
                   " alliance with you.");
    }
}

int cRivalManager::war_chest(const cRival& ally) const
{
    return std::max(diplomacy::MIN_RANSOM,
                    std::max(0, ally.m_NumGangs) * cRival::WAR_WAGE * diplomacy::WAR_CHEST_WEEKS);
}

std::string cRivalManager::why_not_alliance(const cRival& ally) const
{
    const cRival* foe = enemy();
    if (!foe) return "An alliance is against the rival you are at war with, and you are at war with nobody.";
    if (ally.at_war()) return "You are at war with " + ally.m_Name + ".";
    if (ally.m_Relation == ERivalRelation::ALLIED) return ally.m_Name + " already fights " + foe->m_Name + " with you.";
    if (ally.m_Relation != ERivalRelation::NEUTRAL) return ally.m_Name + " already has a deal with you.";
    if (const int weeks = no_deals_weeks()) return no_deals_text(weeks, m_BrokenWith);
    if (ally.m_Attitude.points() < diplomacy::ALLIANCE_FROM) {
        return ally.m_Name + " joins you only when Favourable (from +" + std::to_string(diplomacy::ALLIANCE_FROM) +
               "); it is " + ally.m_Attitude.text() + ". A gift gives +" + std::to_string(diplomacy::GIFT) + ".";
    }
    if (ally.m_NumGangs <= 0) return ally.m_Name + " has no gangs to send.";
    if (!g_Game->gold().afford((double)war_chest(ally))) return more_gold(war_chest(ally));
    return {};
}

void cRivalManager::make_alliance(cRival& ally)
{
    const int gold = war_chest(ally);
    g_Game->gold().misc_debit((double)gold);
    ally.m_Gold += gold;
    ally.m_Relation = ERivalRelation::ALLIED;
    ally.m_AllyAgainst = enemy() ? enemy()->m_Name : std::string();
}

void cRivalManager::ally_week(cRival& ally)
{
    cRival* foe = nullptr;
    for (auto& rival : m_Rivals) {
        if (rival.get() != &ally && rival->m_Name == ally.m_AllyAgainst) foe = rival.get();
    }
    if (!foe) {
        // the enemy fell: taken by force or bought
        ally.m_Relation = ERivalRelation::NEUTRAL;
        ally.m_Attitude.change(diplomacy::ALLIANCE_WON, "the war you won together");
        AddMessage(ally.m_Name + " fought " + ally.m_AllyAgainst + " with you to the end, and thinks better of you "
                   "for it.", EVENT_GOODNEWS);
        ally.m_AllyAgainst.clear();
        return;
    }
    if (!foe->at_war()) {
        end_alliances_against(*foe);
        return;
    }
    if (ally.m_NumGangs <= 0) {
        AddMessage(ally.m_Name + " has no gangs left to send against " + foe->m_Name + ".", EVENT_WARNING);
        return;
    }
    // half its gangs, at least one: each fights a gang of the enemy and takes a business if it wins, or takes
    // one or two if the enemy has no gangs left
    const int sent = std::max(1, ally.m_NumGangs / diplomacy::ALLY_GANGS_DIVISOR);
    int won = 0, lost = 0, taken = 0;
    auto take = [&](int count) {
        for (; count > 0; --count) {
            districts::EDistrict where;
            if (!districts::pick_by_counts(foe->m_Businesses, where)) return;
            districts::at(foe->m_Businesses, where)--;
            districts::at(ally.m_Businesses, where)++;
            ++taken;
        }
    };
    for (int i = 0; i < sent && ally.m_NumGangs > 0; ++i) {
        if (foe->m_NumGangs > 0) {
            sGang mine = g_Game->gang_manager().GetTempGang(ally.m_Power);
            sGang theirs = g_Game->gang_manager().GetTempGang(foe->m_Power);
            mine.give_potions(10);
            theirs.give_potions(10);
            if (GangBrawl(mine, theirs) == EFightResult::VICTORY) {
                foe->m_NumGangs--;
                ++won;
                take(1);
            } else {
                ally.m_NumGangs--;
                ++lost;
            }
        } else {
            take(1 + (int)(g_Dice % 2));
        }
    }
    std::string text = ally.m_Name + " sent " + std::to_string(sent) + (sent == 1 ? " gang" : " gangs") +
                       " against " + foe->m_Name + ":";
    if (won + lost > 0) text += " won " + std::to_string(won) + " of " + std::to_string(won + lost) +
                                (won + lost == 1 ? " fight" : " fights");
    if (taken > 0) text += std::string(won + lost > 0 ? "," : "") + " took " + std::to_string(taken) +
                           (taken == 1 ? " business" : " businesses");
    if (won + lost + taken == 0) text += " found nothing to take";
    AddMessage(text + ".");
}

establishment::EClass cRivalManager::starting_class(int index)
{
    return index == 1 ? establishment::EClass::TOWNHOUSE
                      : (index == 2 ? establishment::EClass::SALON : establishment::EClass::DIVE);
}

void cRivalManager::starting_character(int index, const diplomacy::ECharacter* character)
{
    if (index < 0 || index >= diplomacy::STARTING_RIVALS) return;
    m_StartCharacters[index] = character ? static_cast<int>(*character) : -1;
}

const diplomacy::ECharacter* cRivalManager::starting_character(int index) const
{
    if (index < 0 || index >= diplomacy::STARTING_RIVALS || m_StartCharacters[index] < 0) return nullptr;
    return &diplomacy::ALL_CHARACTERS[m_StartCharacters[index]];
}

diplomacy::EDifficulty cRivalManager::starting_difficulty() const
{
    int points = 0;
    for (int i = 0; i < diplomacy::STARTING_RIVALS; ++i) points += diplomacy::difficulty_points(starting_character(i));
    return diplomacy::difficulty(points);
}

std::string cRivalManager::why_not_gift(const cRival& rival) const
{
    if (rival.at_war()) return "A gift does not end a war. Offer " + rival.m_Name + " a truce.";
    if (g_Game && rival.m_GiftWeek == (int)g_Game->get_weeks_played()) {
        return "You already sent " + rival.m_Name + " a gift this week.";
    }
    if (!g_Game->gold().afford((double)diplomacy::GIFT_GOLD)) return more_gold(diplomacy::GIFT_GOLD);
    return {};
}

void cRivalManager::send_gift(cRival& rival)
{
    g_Game->gold().misc_debit((double)diplomacy::GIFT_GOLD);
    rival.m_Gold += diplomacy::GIFT_GOLD;
    rival.m_Attitude.change(diplomacy::GIFT, "your gifts");
    rival.m_GiftWeek = (int)g_Game->get_weeks_played();
}

std::string cRivalManager::why_not_tributary(const cRival& rival) const
{
    if (rival.m_Relation == ERivalRelation::TRIBUTARY) return rival.m_Name + " already pays you tribute.";
    if (!rival.m_InTrouble) {
        return rival.m_Name + " pays tribute only when in trouble, unable to pay the gangs and the girls.";
    }
    if (const int weeks = no_deals_weeks()) return no_deals_text(weeks, m_BrokenWith);
    return {};
}

void cRivalManager::take_as_tributary(cRival& rival)
{
    rival.m_Relation = ERivalRelation::TRIBUTARY;
    rival.m_TruceWeeks = 0;
    rival.m_OffersTruce = false;
}

void cRivalManager::diplomacy_week(cRival& rival)
{
    switch (rival.m_Relation) {
        case ERivalRelation::TRUCE:
            if (--rival.m_TruceWeeks <= 0) {
                rival.m_Relation = ERivalRelation::NEUTRAL;
                rival.m_TruceWeeks = 0;
                if (rival.is(diplomacy::ECharacter::VENGEFUL)) {
                    AddMessage("The truce with " + rival.m_Name + " is over. " + rival.m_Name +
                               " has not forgotten the war.");
                } else {
                    rival.m_Attitude.change(diplomacy::TRUCE_KEPT, "the truce you kept");
                    AddMessage("The truce with " + rival.m_Name + " is over, and " + rival.m_Name +
                               " thinks better of you for keeping it.", EVENT_GOODNEWS);
                }
            }
            break;
        case ERivalRelation::TRIBUTARY: {
            const int tribute = std::min(diplomacy::tribute(rival.m_LastIncome), std::max(0, rival.m_Gold));
            if (tribute > 0) {
                rival.m_Gold -= tribute;
                g_Game->gold().extortion((double)tribute);
                AddMessage(rival.m_Name + " pays you " + std::to_string(tribute) + " gold of tribute.");
            } else {
                AddMessage(rival.m_Name + " has no gold for the tribute this week.", EVENT_WARNING);
            }
            break;
        }
        case ERivalRelation::ALLIED:
            ally_week(rival);
            break;
        case ERivalRelation::WAR:
            if (!rival.m_OffersTruce && rival.m_WarStartGangs > 0 && no_deals_weeks() == 0 &&
                rival.m_NumGangs * 100 <= rival.m_WarStartGangs * diplomacy::losing_percent(rival.m_Character)) {
                rival.m_OffersTruce = true;
                const int ceded = rival.businesses() / diplomacy::CEDED_DIVISOR;
                AddMessage(rival.m_Name + " is losing the war and offers a truce: " + std::to_string(ceded) +
                           (ceded == 1 ? " business" : " businesses") + " for " +
                           std::to_string(diplomacy::TRUCE_WEEKS) + " weeks of peace. Click " +
                           rival.m_BrothelName + " on the town map.", EVENT_GOODNEWS);
            }
            break;
        default:
            break;
    }
    rival.m_Attitude.week_end(rival.at_war());
}

void cRivalManager::after_load()
{
    // stage 5b: the rivals of a save of format 10 get as many real girls as they had
    for (auto& rival : m_Rivals) {
        if (rival->m_GirlsToCreate <= 0) continue;
        const int count = std::max(0, std::min(rival->m_GirlsToCreate, rival->max_girls() - rival->num_girls()));
        rival->m_GirlsToCreate = 0;
        add_new_girls(*rival, count);
    }
    if (!m_NewRivals) return;
    m_NewRivals = false;
    CreateStartingRivals();
}

std::string cRivalManager::new_brothel_name() const
{
    static const char* const NAMES[] = {
            "The Velvet Lantern", "The Silk Purse", "Madame Rouge", "The Gilded Cage", "The Red Door",
            "The Painted Lady", "The Rose and Thorn", "The Merry Widow", "The Crimson Veil", "The Golden Garter",
            "The Pearl House", "The Blue Lantern", "The Honey Pot", "The Dancing Swan", "The Scarlet Fan",
            "The Ivory Bower", "The Moonlit Parlour", "The Copper Kettle", "The Swan's Nest", "The Lace Garden"};
    constexpr int COUNT = sizeof(NAMES) / sizeof(NAMES[0]);
    auto used = [this](const std::string& name) {
        for (const auto& rival : m_Rivals) {
            if (rival->m_BrothelName == name) return true;
        }
        if (g_Game) {
            for (const auto& building : g_Game->buildings().buildings()) {
                if (building->name() == name) return true;
            }
        }
        return false;
    };
    const int start = g_Dice % COUNT;
    for (int i = 0; i < COUNT; ++i) {
        std::string name = NAMES[(start + i) % COUNT];
        if (!used(name)) return name;
    }
    return std::string(NAMES[start]) + " II";
}

// --- stage 5b: the rivals' girls ---

void cRivalManager::give_girl(cRival& rival, std::shared_ptr<sGirl> girl)
{
    if (!girl) return;
    girl->m_Building = nullptr;
    rival.m_Girls.AddGirl(std::move(girl));
}

int cRivalManager::lose_girls(cRival& rival, int count)
{
    int lost = 0;
    for (; lost < count && rival.num_girls() > 0; ++lost) {
        auto girl = rival.m_Girls.TakeGirl((int)(g_Dice % rival.num_girls()));
        if (g_Game && girl) g_Game->girl_pool().GiveGirl(std::move(girl));
    }
    return lost;
}

void cRivalManager::lose_weakest(cRival& rival)
{
    sGirl* weak = rival_girls::weakest(rival.m_Girls, rival.m_Class);
    if (!weak) return;
    auto girl = rival.m_Girls.TakeGirl(weak);
    if (g_Game && girl) g_Game->girl_pool().GiveGirl(std::move(girl));
}

int cRivalManager::sell_weakest(cRival& rival, bool only_if_needed)
{
    if (!g_Game) return -1;
    if (only_if_needed && rival.m_Gold >= spending_reserve(rival)) return -1;
    sGirl* weak = rival_girls::weakest(rival.m_Girls, rival.m_Class, true);
    if (!weak) return -1;
    const int sale = std::max(0, g_Game->tariff().slave_sell_price(*weak));
    rival.m_Gold += sale;
    AddMessage(rival.m_Name + " sold " + weak->FullName() + " at the slave market for " + std::to_string(sale) +
               " gold.");
    g_Game->GetSlaveMarket().AddGirl(rival.m_Girls.TakeGirl(weak));
    return sale;
}

void cRivalManager::release_girls(cRival& rival)
{
    while (rival.num_girls() > 0) {
        auto girl = rival.m_Girls.TakeGirl(0);
        if (g_Game && girl) g_Game->girl_pool().GiveGirl(std::move(girl));
    }
}

void cRivalManager::add_new_girls(cRival& rival, int count)
{
    for (int i = 0; i < count; ++i) {
        auto girl = rival_girls::new_girl(rival.m_Class, g_Dice.percent(rival_girls::SLAVE_PERCENT));
        if (!girl) {
            // without a game, the rest come when there is one (after_load)
            rival.m_GirlsToCreate += count - i;
            return;
        }
        give_girl(rival, std::move(girl));
    }
}

cRival* cRivalManager::buy_from_market(std::shared_ptr<sGirl>& girl, std::vector<std::shared_ptr<sGirl>>& sold)
{
    if (!girl || !g_Game) return nullptr;
    const int price = g_Game->tariff().slave_buy_price(*girl);
    // the rival with whom she earns the most bids the most
    cRival* buyer = nullptr;
    int best_income = 0;
    for (auto& rival : m_Rivals) {
        if (rival->is_defeated() || rival->m_InTrouble || rival->m_Stance == diplomacy::EStance::RETREAT) continue;
        // what she earns it above her room
        const int income = rival_girls::net_income(*girl, rival->m_Class);
        if (!rival_girls::pays_back(income, price)) continue;
        // its reserve grows with her room
        if (rival->m_Gold - price < spending_reserve(*rival) + cRival::TROUBLE_WEEKS * rival_girls::upkeep(*girl, rival->m_Class))
            continue;
        if (rival->num_girls() >= rival->max_girls()) {
            // a full house buys only a girl who earns a quarter more than the slave it sells for her
            sGirl* weak = rival_girls::weakest(rival->m_Girls, rival->m_Class, true);
            if (!weak || income * 100 < rival_girls::net_income(*weak, rival->m_Class) * rival_girls::BETTER_PERCENT)
                continue;
        }
        if (!buyer || income > best_income) {
            buyer = rival.get();
            best_income = income;
        }
    }
    if (!buyer) return nullptr;

    buyer->m_Gold -= price;
    std::string news = buyer->m_Name + " bought " + girl->FullName() + " at the slave market for " +
                       std::to_string(price) + " gold.";
    if (buyer->num_girls() >= buyer->max_girls()) {
        sGirl* weak = rival_girls::weakest(buyer->m_Girls, buyer->m_Class, true);
        const int sale = std::max(0, g_Game->tariff().slave_sell_price(*weak));
        buyer->m_Gold += sale;
        news += " It sold " + weak->FullName() + " there for " + std::to_string(sale) + " gold.";
        sold.push_back(buyer->m_Girls.TakeGirl(weak));
    }
    poaching::welcome(*girl, buyer->m_Class);
    give_girl(*buyer, std::move(girl));
    girl.reset();
    m_MarketNews.push_back(std::move(news));
    return buyer;
}
