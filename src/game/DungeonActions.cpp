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

#include "DungeonActions.h"
#include "ArenaKit.h"
#include "League.h"
#include "Law.h"

#include <algorithm>
#include <sstream>
#include <string>
#include "IGame.h"
#include "Factions.h"
#include "Prison.h"
#include "cGold.h"
#include "cTariff.h"
#include "cGirls.h"
#include "cGirlGangFight.h"
#include "cGirlTorture.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/cGirlPool.h"
#include "interface/constants.h"
#include "cRng.h"

extern cRng g_Dice;

namespace dungeon {

sSelection select(cDungeon& dungeon, const std::vector<int>& rows)
{
    std::vector<int> sorted = rows;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    sSelection result;
    int num_girls = dungeon.GetNumGirls();
    int num_custs = dungeon.GetNumCusts();
    for (int row : sorted) {
        if (row < 0) continue;
        if (row < num_girls) {
            // note: cDungeon::GetGirl wraps around for out-of-range indices, so check the range ourselves
            sDungeonGirl* dgirl = dungeon.GetGirl(row);
            if (dgirl && dgirl->m_Girl) result.Girls.push_back(dgirl->m_Girl.get());
        } else if (row - num_girls < num_custs) {
            sDungeonCust* cust = dungeon.GetCust(row - num_girls);
            if (cust) result.Customers.push_back(cust);
        }
    }
    return result;
}

bool can_torture(const sSelection& selection)
{
    if (selection.empty()) return false;
    if (g_Game->allow_cheats()) return true;
    return std::any_of(selection.Girls.begin(), selection.Girls.end(), [](sGirl* g) { return !g->m_Tort; }) ||
           std::any_of(selection.Customers.begin(), selection.Customers.end(), [](sDungeonCust* c) { return !c->m_Tort; });
}

namespace {
    void enslave_customer(cDungeon& dungeon, sDungeonCust* cust)
    {
        /*
        *    mod - docclox - nerfed the cash for selling a customer.
        *    a fat smelly brothel creeper probably shouldn't raise as much as
        *    a sexy young slavegirl. Feel free to un-nerf if you disagree.
        */
        long gold = (g_Dice % 200) + 63;
        g_Game->gold().slave_sales(gold);
        std::stringstream ss;
        ss << "You force the customer into slavery lawfully for committing a crime against your business and sell them for "
           << gold << " gold.";
        g_Game->push_message(ss.str(), 0);
        g_Game->player().evil(1);
        dungeon.RemoveCust(cust);
    }
}

void enslave(cDungeon& dungeon, const sSelection& selection)
{
    int deadcount = 0;
    std::vector<std::string> submitted;
    std::vector<std::string> unpaid;
    // stage 2c: a criminal is branded by the slave market's mage for free; a free girl needs a black-market tattoo
    // mage, unless one of your torturers knows enough magic
    const bool own_mage = law::has_own_tattoo_mage();
    int paid = 0;
    int illegal = 0;

    for (sGirl* girl : selection.Girls) {
        if (girl->is_slave()) continue;                    // nothing to do if she's _already_ enslaved
        if (girl->is_dead()) { deadcount++; continue; }    // likewise, dead girls can't be enslaved

        sDungeonGirl* prisoner = dungeon.GetGirlByID(girl->GetID());
        const int reason = prisoner ? prisoner->m_Reason : DUNGEON_GIRLKIDNAPPED;
        const ESlaveOrigin origin = law::origin_of_branding(*girl, reason);
        // stage 3b: a girl from the catacombs is a lawful slave, but the black-market mage still wants his fee
        const bool pays = law::brand_needs_mage(*girl, reason) && !own_mage;
        if (pays) {
            if (!g_Game->gold().afford(law::BRAND_COST)) { unpaid.push_back(girl->FullName()); continue; }
            g_Game->gold().item_cost(law::BRAND_COST);
            paid += law::BRAND_COST;
        }

        std::stringstream ss;
        const auto attempt = AttemptEscape(*girl);
        if (attempt != EGirlEscapeAttemptResult::SUCCESS && origin == ESlaveOrigin::ILLEGAL) ++illegal;
        switch (attempt) {
        case EGirlEscapeAttemptResult::SUBMITS:
            cGirls::SetSlaveStats(*girl);
            law::branded(*girl, origin);
            submitted.push_back(girl->FullName());
            break;
        case EGirlEscapeAttemptResult::STOPPED_BY_GOONS:
            g_Game->player().evil(5);    // evil up the player for doing a naughty thing and adjust the girl's stats
            cGirls::SetSlaveStats(*girl);
            law::branded(*girl, origin);
            ss << girl->FullName() << " puts up a fight "
               << "but your goons control her as the enchanted slave tattoo is placed upon her.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        case EGirlEscapeAttemptResult::STOPPED_BY_PLAYER:
            // adjust the girl's stats to reflect her new status and then evil up the player because he forced her into slavery
            g_Game->player().evil(5);
            cGirls::SetSlaveStats(*girl);
            law::branded(*girl, origin);
            ss << girl->FullName()
               << " breaks free from your goons' control. You restrain her personally while the slave tattoo placed upon her.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            break;
        case EGirlEscapeAttemptResult::SUCCESS: {
            ss << "After defeating you goons and you, she escapes to the outside.\n";
            ss << "She will escape for good in 6 weeks if you don't send someone after her.";
            g_Game->push_message(ss.str(), COLOR_WARNING);
            // stage 3b: a girl with something to tell testifies (in `run_away`) instead of the suspicion of an escape
            const bool witness = law::will_testify(*girl);
            girl->run_away();                               // this also removes her from the dungeon
            if (!witness) g_Game->player().suspicion(law::ESCAPE_SUSPICION, "escapes");
            g_Game->player().evil(15);                      // so does evil
            break;
        }
        }
    }

    for (sDungeonCust* cust : selection.Customers) {
        enslave_customer(dungeon, cust);
    }

    if (deadcount > 0) g_Game->notify("There's not much point in using a slave tattoo on a dead body.", 0);
    if (paid > 0 || illegal > 0) {
        std::string text;
        if (paid > 0) text = "The black-market tattoo mage charges you " + std::to_string(paid) + " gold. ";
        if (illegal > 0) {
            // stage 3b: the guard and the city hall know at once
            text += "The tattoo's tracking spell shows " +
                    std::string(illegal == 1 ? "an unregistered slave" : std::to_string(illegal) + " unregistered slaves") +
                    ": the guard and the city hall know. Slaves without papers are a risk for " +
                    std::to_string(law::ILLEGAL_BRAND_WEEKS) + " weeks: a raid may set them free, they sell for half, "
                    "and one who gets away testifies against you. You can buy papers at the slave market.";
        }
        g_Game->push_message(text, illegal > 0 ? COLOR_WARNING : COLOR_NEUTRAL);
    }
    if (!unpaid.empty()) {
        std::string names;
        for (auto& name : unpaid) names += (names.empty() ? "" : ", ") + name;
        g_Game->notify("You cannot pay the tattoo mage " + std::to_string(law::BRAND_COST) + " gold to brand " + names +
                       ".", COLOR_WARNING);
    }

    if (!submitted.empty()) {
        std::stringstream ss;
        ss << submitted.front();
        if (submitted.size() > 1) {
            for (std::size_t i = 1; i < submitted.size(); ++i) {
                ss << ", " << submitted[i];
            }
            ss << " submit the the enchanted slave tattoo being placed upon them.";
        } else {
            ss << " submits the the enchanted slave tattoo being placed upon her.";
        }
        g_Game->push_message(ss.str(), 0);
    }
}

int sell_slaves(cDungeon& dungeon, const sSelection& selection)
{
    int paid = 0, deadcount = 0;
    std::vector<std::string> girl_names;
    std::vector<int> sell_gold;
    // last selected girl first, so that the order of the sale message stays the same as before
    for (auto it = selection.Girls.rbegin(); it != selection.Girls.rend(); ++it) {
        sGirl* girl = *it;
        if (!girl->is_slave()) continue;                    // if she's not a slave, the player isn't allowed to sell her
        if (girl->is_dead())                                // likewise, dead slaves can't be sold
        {
            deadcount++;
            continue;
        }
        // she's a living slave, she's out of here; stage 3b: a slave without papers tells what was done to her
        law::testify(*girl);
        cGirls::UpdateAskPrice(*girl, false);
        int cost = g_Game->league().transfers().sale_prices({girl}).front();
        g_Game->league().transfers().sold(*girl);
        kit::take_off(*girl);       // the arena keeps its weapons
        g_Game->gold().slave_sales(cost);
        g_Game->player().slaves_sold(1);
        paid += cost;
        girl_names.push_back(girl->FullName());
        sell_gold.push_back(cost);
        auto removed_girl = dungeon.RemoveGirl(girl);       // remove her from the dungeon, add her back into the general pool
        g_Game->girl_pool().GiveGirl(removed_girl);
    }
    if (deadcount > 0) g_Game->notify("Nobody is currently in the market for dead girls.", COLOR_ATTENTION);
    if (girl_names.empty()) return 0;

    std::stringstream ss;
    ss << "You sold ";
    if (girl_names.size() == 1) { ss << girl_names[0] << " for " << sell_gold[0] << " gold."; }
    else
    {
        ss << girl_names.size() << " slaves:";
        for (std::size_t i = 0; i < girl_names.size(); i++)
        {
            ss << "\n    " << girl_names[i] << "   for " << sell_gold[i] << " gold";
        }
        ss << "\nFor a total of " << paid << " gold.";
    }
    const int demand = cTariff::slave_demand(g_Game->player().slaves_sold());
    if (demand < 100) ss << " The town has seen many of your slaves lately: the next one sells for " << demand << "% of her price.";
    g_Game->push_message(ss.str(), 0);
    return paid;
}

void set_feeding(cDungeon& dungeon, const sSelection& selection, bool feed)
{
    for (sGirl* girl : selection.Girls) {
        sDungeonGirl* dgirl = dungeon.GetGirlByID(girl->GetID());
        if (dgirl) dgirl->m_Feeding = feed;
    }
    for (sDungeonCust* cust : selection.Customers) {
        cust->m_Feeding = feed;
    }
}

bool torture_customer(sDungeonCust& cust)
{
    std::stringstream ss;
    ss << "Customer: ";
    if (cust.m_Tort && !g_Game->allow_cheats())         // only once a week, unless cheating is enabled
    {
        ss << "You may only torture someone once per week.";
        g_Game->push_message(ss.str(), 0);
        return false;
    }
    cust.m_EverTortured = true;
    cust.m_Tort = true;        // flag the customer as tortured, decrement their health
    cust.m_Health -= 6;
    ss << "Screams fill the dungeon ";
    if (cust.m_Health > 0)
    {
        ss << "until the customer is battered, bleeding and bruised.\nYou leave them sobbing "
           << (cust.m_Health >= 30 ? "uncontrollably." : "and near to death.");
    }
    else
    {
        // stage 3b: the death itself is counted by the dungeon (`law::customer_died`)
        cust.m_Health = 0;
        ss << "gradually growing softer until it stops completely.\nThey are dead.";
    }
    g_Game->push_message(ss.str(), 0);
    return true;
}

void torture(cDungeon& dungeon, const sSelection& selection)
{
    for (sGirl* girl : selection.Girls) {
        // the torture may make her escape, which removes her from the dungeon; the selection holds
        // pointers to the girls, so the remaining ones are not affected by that
        if (dungeon.GetGirlPos(girl) < 0) continue;
        cGirlTorture gt(girl);
    }
    for (sDungeonCust* cust : selection.Customers) {
        if (cust->m_Tort && !g_Game->allow_cheats()) {
            torture_customer(*cust);        // only tells the player that this is not possible
            continue;
        }
        // stage 3b: a customer is a free man; torturing him is talked about and the church minds it
        g_Game->player().evil(law::EVIL_TORTURE_CUSTOMER);
        law::customer_tortured();
        torture_customer(*cust);
    }
}

int release(cDungeon& dungeon, const sSelection& selection, cBuilding& target)
{
    // customers are always possible to release
    for (auto it = selection.Customers.rbegin(); it != selection.Customers.rend(); ++it) {
        dungeon.RemoveCust(*it);
        // player did a nice thing: suss and evil go down :)
        g_Game->player().suspicion(-5);
        g_Game->player().evil(-5);
    }

    // girls only as long as there is room; last selected girl first, as before
    int released = 0;
    for (auto it = selection.Girls.rbegin(); it != selection.Girls.rend(); ++it) {
        if (target.free_rooms() <= 0) {
            g_Game->notify("The current building has no more room.\nBuy a new one, get rid of some girls, "
                                 "or change the building you are currently releasing girls to.", 0);
            break;
        }
        auto girl = dungeon.RemoveGirl(*it);
        if (!girl) continue;
        target.add_girl(std::move(girl));
        ++released;
    }
    return released;
}

bool guard_takes(const sDungeonCust& customer)
{
    if (customer.m_Tort || customer.m_EverTortured || customer.m_Health <= 0) return false;
    return customer.m_Reason == DUNGEON_CUSTNOPAY || customer.m_Reason == DUNGEON_CUSTBEATGIRL ||
           customer.m_Reason == DUNGEON_CUSTSPY;
}

int hand_over(cDungeon& dungeon, const sSelection& selection)
{
    int count = 0;
    int thanks = 0;
    for (sDungeonCust* cust : selection.Customers) {
        if (!guard_takes(*cust)) continue;
        dungeon.RemoveCust(cust);
        ++count;
        thanks += g_Game->prison().thanks();
    }
    if (count == 0) return 0;
    const int reward = count * prison::REWARD;
    g_Game->gold().misc_credit(reward);
    if (thanks > 0) g_Game->factions().change(factions::EFaction::GUARD, thanks, "criminals you handed over");
    std::stringstream ss;
    ss << "The guard takes " << (count == 1 ? "a customer" : std::to_string(count) + " customers")
       << " away to prison and pays you " << reward << " gold.";
    ss << (thanks > 0 ? " Its standing rises by " + std::to_string(thanks) + "."
                      : std::string(" It has thanked you enough for this week: its standing does not rise."));
    g_Game->push_message(ss.str(), COLOR_POSITIVE);
    return count;
}

}
