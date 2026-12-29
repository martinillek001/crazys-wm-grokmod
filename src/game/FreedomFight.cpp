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
#include "FreedomFight.h"
#include <algorithm>
#include "ArenaKit.h"
#include "cGirls.h"
#include "cRng.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "events.h"
#include "interface/constants.h"

extern cRng g_Dice;

namespace freedom {
namespace {
    template<class F> void each_with_promise(F&& what) {
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (!girl.is_dead() && promised(girl)) what(girl); });
        }
    }

    sGirl* waiting() {
        sGirl* first = nullptr;
        each_with_promise([&](sGirl& girl) { if (!first && wins(girl) >= WINS) first = &girl; });
        return first;
    }

    cBuilding* home() {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::ARENA && building->free_rooms() > 0) return building.get();
        }
        return nullptr;
    }

    std::string number(int count, const char* one) { return std::to_string(count) + " " + one + (count == 1 ? "" : "s"); }
}

bool promised(const sGirl& girl) { return girl.m_Gladiator.FreedomFrom >= 0; }

int wins(const sGirl& girl) {
    return promised(girl) ? std::clamp(girl.m_Gladiator.Wins - girl.m_Gladiator.FreedomFrom, 0, WINS) : 0;
}

std::string status(const sGirl& girl) {
    if (!promised(girl)) return "";
    return "She fights for her freedom: " + std::to_string(wins(girl)) + " of " + std::to_string(WINS) + " wins.";
}

std::string status(const cBuilding& arena) {
    int count = 0;
    const sGirl* best = nullptr;
    arena.girls().visit([&](const sGirl& girl) {
        if (girl.is_dead() || !promised(girl)) return;
        ++count;
        if (!best || wins(girl) > wins(*best)) best = &girl;
    });
    if (!best) return "";
    const std::string won = std::to_string(wins(*best)) + " of " + std::to_string(WINS) + " wins.";
    if (count == 1) return best->FullName() + " fights for her freedom: " + won;
    return std::to_string(count) + " women fight for their freedom. " + best->FullName() + " has " + won;
}

double crowd(const sGirl& girl) { return !promised(girl) ? 1.0 : 1 + (wins(girl) == WINS - 1 ? CROWD_LAST : CROWD); }

std::string why_not(const sGirl& girl) {
    if (girl.is_dead()) return "She is dead.";
    if (is_your_daughter(girl)) return "She is your daughter.";
    if (girl.m_Gladiator.Retired) return "She has ended her career in the arena.";
    if (const int weeks = g_Game->league().transfers().mistrust()) {
        return "You have broken your word, and the prisoners know it. None of them believes you for " + number(weeks, "week") + " more.";
    }
    const auto& all = g_Game->buildings().buildings();
    if (std::none_of(all.begin(), all.end(), [](const auto& one) { return one->type() == BuildingType::ARENA; })) return "You have no arena.";
    if (!home()) return "Your arena has no free room.";
    return "";
}

std::string promise(cDungeon& dungeon, sGirl& prisoner) {
    if (const auto problem = why_not(prisoner); !problem.empty()) return problem;
    cBuilding& arena = *home();
    auto girl = dungeon.RemoveGirl(&prisoner);
    if (!girl) return "";
    sGirl& her = *girl;
    arena.add_girl(std::move(girl));
    gladiators::settle(her);
    her.m_Gladiator.FreedomFrom = her.m_Gladiator.Wins;
    her.m_DayJob = JOB_RESTING;
    her.m_NightJob = JOB_FIGHTARENAGIRLS;
    her.house(100);
    her.happiness(HOPE_HAPPINESS);
    her.obedience(HOPE_OBEDIENCE);
    her.pclove(HOPE_LOVE);
    her.pcfear(HOPE_FEAR);
    return her.FullName() + " fights for her freedom in " + arena.name() + ". After " + number(WINS, "win") +
           " over other women you decide whether you keep your word.";
}

void forget(sGirl& girl) { girl.m_Gladiator.FreedomFrom = -1; }

void beast_won(sGirl& girl) {
    if (promised(girl)) ++girl.m_Gladiator.FreedomFrom;
}

namespace {
/// What it does to her, to the others and to what people think of the player.
void broken(sGirl& girl) {
    forget(girl);
    girl.happiness(BROKEN_HAPPINESS);
    girl.obedience(BROKEN_OBEDIENCE);
    girl.pclove(BROKEN_LOVE);
    girl.pcfear(BROKEN_FEAR);
    g_Game->league().transfers().broke_word();
    g_Game->factions().change(factions::EFaction::CHURCH, BROKEN_CHURCH, "a broken promise");
    each_with_promise([&](sGirl& other) {
        other.happiness(BROKEN_HAPPINESS / OTHERS_PART);
        other.obedience(BROKEN_OBEDIENCE / OTHERS_PART);
        other.pclove(BROKEN_LOVE / OTHERS_PART);
        other.AddMessage("She heard that you did not keep your word to " + girl.FullName() + ". She fights on, but she does not know whether to believe you.",
                         EImageBaseType::PROFILE, EVENT_WARNING);
    });
}
}

void break_word(sGirl& girl) {
    g_Game->league().transfers().not_loyal(girl);
    if (!promised(girl)) return;
    broken(girl);
    g_Game->push_message("You have promised " + girl.FullName() + " her freedom for " + number(WINS, "win") + ", and you have broken your word. No prisoner believes you for a year.",
                         COLOR_WARNING);
}

void ask() {
    if (waiting()) g_Game->PushEvent(events::ARENA_FREEDOM);
}

std::string text() {
    const sGirl* girl = waiting();
    if (!girl) return "";
    return girl->FullName() + " has won " + number(WINS, "fight") + " in your arena, and you have promised her that she is free then. The whole town knows it.\n\n"
           "If you keep your word, the church is pleased. The chance that she stays with you for good is about " +
           std::to_string(g_Game->league().transfers().stay_chance(*girl)) + " %, and whoever goes remembers it. If you break it, she stays yours with all that she earns, but she "
           "hates you for it, the others who fight for their freedom trust you less, and no prisoner believes you for a year.";
}

std::vector<std::string> options() {
    if (!waiting()) return {};
    return {"Keep your word: she is free", "Break it: she stays yours"};
}

std::string answer(int option) {
    sGirl* girl = waiting();
    if (!girl) return "";
    const std::string name = girl->FullName();
    if (option == 1) {
        broken(*girl);
        return name + " looks at you for a long time and says nothing. The next prisoner to whom you promise something will have heard of it.";
    }
    const int chance = g_Game->league().transfers().stay_chance(*girl);
    cGirls::KeepPromise(*girl);
    girl->fame(FAME);
    return "You take the collar off " + name + " in front of the whole arena, and the people cheer. " +
           g_Game->league().transfers().won_freedom(*girl, g_Dice.percent(chance));
}
}
