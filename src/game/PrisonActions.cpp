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

#include "PrisonActions.h"
#include <string>
#include "IGame.h"
#include "cGold.h"
#include "cGirls.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"

extern cRng g_Dice;

namespace prison {

int release_cost(sGirl& girl) {
    cGirls::UpdateAskPrice(girl, false);
    int cost = girl.askprice() * 15;
    cost += cGirls::GetSkillWorth(girl);
    if (is_virgin(girl)) cost += int(cost / 2);    //    `J` fixed virgin adds half cost more
    cost *= 2;
    return cost;
}

bool buy_release(sGirl& girl, cBuilding& destination) {
    int cost = release_cost(girl);
    if (!g_Game->gold().afford((double)cost)) return false;
    // paid once, right away; this used to be charged a second time at the end of the week as girl support
    g_Game->gold().item_cost((double)cost);

    std::string name = girl.FullName();
    auto freed = g_Game->GetPrison().TakeGirl(&girl);
    if (destination.free_rooms() < 1) {
        g_Game->push_message(name + " has been sent to your dungeon, since current brothel is full.", 0);
        g_Game->dungeon().AddGirl(std::move(freed), DUNGEON_NEWGIRL);
    } else {
        g_Game->push_message(name + " has been sent to your current brothel.", 0);
        destination.add_girl(std::move(freed));
    }
    return true;
}

void weekly_release() {
    auto& prison = g_Game->GetPrison();
    if (prison.num() == 0) return;
    if (!g_Dice.percent(10)) return;    // 10% chance of someone being released
    auto girl = prison.TakeGirl(0);
    g_Game->push_message(girl->FullName() + " has served her time and was let go from the town prison. "
                         "You can no longer buy her release.", 0);
    g_Game->girl_pool().AddGirl(girl);
}
}
