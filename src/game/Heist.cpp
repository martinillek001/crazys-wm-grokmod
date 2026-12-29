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

#include "Heist.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <tinyxml2.h>
#include "cGangManager.hpp"
#include "cGirlGangFight.h"
#include "cGold.h"
#include "cObjectiveManager.hpp"
#include "cRng.h"
#include "Factions.h"
#include "Fear.h"
#include "IGame.h"
#include "League.h"
#include "TournamentWeek.h"
#include "character/cPlayer.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace settings {
    extern const char* GANG_MIN_RIVAL_MEMBERS;
    extern const char* GANG_MAX_RIVAL_MEMBERS;
    extern const char* GANG_MIN_RIVAL_SKILL;
    extern const char* GANG_MAX_RIVAL_SKILL;
}

namespace heist {
namespace {
    const sTarget TARGETS[NUM_TARGETS] = {
            {"merchant", "a merchant's house", 1, 1, 35, 1500, 3000, 8},
            {"caravan", "a trade caravan", 2, 2, 45, 4000, 8000, 16},
            {"counting-house", "a counting house", 3, 3, 55, 9000, 18000, 28},
            {"treasury", "the town treasury", 5, 4, 70, 20000, 40000, 44},
    };

    // what a gang is worth in a fight: its men, how good they are and their weapons
    double strength(double men, double skill, double weapons) { return men * (skill + 5.0 * weapons); }

    std::string weeks(int n) { return std::to_string(n) + (n == 1 ? " week" : " weeks"); }
}

const sTarget& target(int index) {
    return TARGETS[std::max(0, std::min(NUM_TARGETS - 1, index))];
}

int guards(int index, bool tournament) {
    return std::max(1, target(index).Guards - (tournament ? tournament::GUARDS_LESS : 0));
}

double odds_against(const std::vector<sGang*>& crew, int guard_skill, int gangs) {
    double ours = 0;
    for (const sGang* gang : crew) {
        if (gang->m_Num < MIN_MEN) continue;
        const double skill = (gang->combat() + gang->magic() + gang->agility() + gang->constitution() +
                              gang->strength()) / 5.0;
        ours += strength(gang->m_Num, skill, gang->weapon_level());
    }
    auto& settings = g_Game->settings();
    const double men = (settings.get_integer(settings::GANG_MIN_RIVAL_MEMBERS) +
                        settings.get_integer(settings::GANG_MAX_RIVAL_MEMBERS)) / 2.0;
    const double skill = (settings.get_integer(settings::GANG_MIN_RIVAL_SKILL) +
                          settings.get_integer(settings::GANG_MAX_RIVAL_SKILL) + guard_skill) / 2.0;
    const double theirs = gangs * strength(men, std::min(100.0, skill), 2);
    return theirs > 0 ? ours / theirs : 0;
}

double odds(const std::vector<sGang*>& crew, int index, bool tournament) {
    return odds_against(crew, target(index).GuardSkill, guards(index, tournament));
}

std::string odds_text(const std::vector<sGang*>& crew, int index, bool tournament) {
    return odds_text(odds(crew, index, tournament));
}

std::string odds_text(double value) {
    if (value <= 0) return "no gang is on it";
    // measured: the gangs win about 10%, 40%, 60% and 90% of the fights in these bands
    if (value < 0.6) return "far too strong for your men";
    if (value < 1.3) return "stronger than your men";
    if (value < 2.0) return "a fair fight";
    return "your men are stronger";
}

int loot_percent(int weeks_played) {
    return weeks_played < NEWCOMER_WEEKS ? NEWCOMER_PERCENT : 100;
}

namespace {
    // the strike comes at the end of the last week of scouting
    int percent_of(const sTarget& place) { return loot_percent((int)g_Game->get_weeks_played() + place.Weeks); }

    std::string loot_and_suspicion(const sTarget& place) {
        const int percent = percent_of(place);
        return std::to_string(place.MinLoot * percent / 100) + " to " + std::to_string(place.MaxLoot * percent / 100) +
               " gold, suspicion +" + std::to_string(place.Suspicion);
    }
    std::string guards_text(int gangs) { return std::to_string(gangs) + (gangs == 1 ? " gang" : " gangs") + " of guards"; }
}

std::string newcomer_text() {
    if (loot_percent((int)g_Game->get_weeks_played() + target(0).Weeks) == 100) return "";
    return "The fence does not know you yet: until week " + std::to_string(NEWCOMER_WEEKS) + " he pays half";
}

std::string target_text(int index) {
    const sTarget& place = target(index);
    return weeks(place.Weeks) + " of scouting, " + guards_text(place.Guards) +
           (guards(index, true) < place.Guards ? " (one less during the tournament), " : ", ") + loot_and_suspicion(place) +
           (percent_of(place) < 100 ? ". " + newcomer_text() : "");
}

std::string target_line(int index, bool tournament) {
    const sTarget& place = target(index);
    std::string text = std::string(place.Name) + ": " + weeks(place.Weeks) + ", " + guards_text(guards(index, tournament)) + ", " + loot_and_suspicion(place);
    text[0] = (char)std::toupper((unsigned char)text[0]);
    return text;
}

void cPlan::target(int index) {
    index = std::max(0, std::min(NUM_TARGETS - 1, index));
    if (index == m_Target) return;
    m_Target = index;
    m_Scouted = 0;
    m_Tipped = false;
}

std::string cPlan::why_no_tip() const {
    const sTarget& place = heist::target(m_Target);
    if (m_Tipped) return std::string("You have already heard about ") + place.Name + ".";
    if (m_Scouted + 1 >= place.Weeks) {
        return std::string("Your men need no more help with ") + place.Name + ". Pick another target on the gangs screen.";
    }
    return "";
}

bool cPlan::tip() {
    if (!why_no_tip().empty()) return false;
    m_Tipped = true;
    ++m_Scouted;
    return true;
}

bool cPlan::strikes_this_week() const {
    if (m_When == EWhen::HOLD || (m_When == EWhen::TOURNAMENT && !tournament::just_held())) return false;
    // the last week of scouting ends with the strike
    return m_Rest == 0 && m_Scouted + 1 >= heist::target(m_Target).Weeks;
}

int cPlan::weeks_to_tournament() const {
    // the weeks before the one in which they strike
    const int busy = m_Rest + std::max(0, heist::target(m_Target).Weeks - m_Scouted - 1);
    int weeks = tournament::weeks_until();
    while (weeks < busy) weeks += league::SEASON_WEEKS;
    return weeks;
}

void cPlan::week(const std::vector<sGang*>& crew) {
    const int sold = std::min(m_Loot, FENCE_WEEKLY);
    if (sold > 0) {
        m_Loot -= sold;
        g_Game->gold().grand_theft(sold);
        std::string text = "The fence buys stolen goods for " + std::to_string(sold) + " gold.";
        if (m_Loot > 0) text += " Goods for " + std::to_string(m_Loot) + " gold are still hidden in your cellar.";
        g_Game->push_message(text, 0);
    }

    const bool strikes = strikes_this_week();
    if (m_Rest > 0) {
        --m_Rest;
        for (sGang* gang : crew) gang->AddMessage("The men lie low after the last heist.");
        return;
    }
    if (crew.empty()) return;

    const sTarget& place = heist::target(m_Target);
    if (!ready()) {
        ++m_Scouted;
        if (ready() && !strikes) {
            g_Game->push_message(std::string("Your men know all they need about ") + place.Name +
                                 (m_When == EWhen::TOURNAMENT ? ". They wait for the week of the tournament."
                                                              : ". They wait for your word to strike (on the gangs screen)."),
                                 COLOR_ATTENTION);
        }
    }
    if (strikes) {
        strike(crew);
        return;
    }
    for (sGang* gang : crew) {
        gang->AddMessage(ready() ? std::string("The men are ready to rob ") + place.Name + " and wait for " +
                                   (m_When == EWhen::TOURNAMENT ? "the week of the tournament." : "your word.")
                                 : std::string("The men watch ") + place.Name + ": " + std::to_string(m_Scouted) +
                                   " of " + weeks(place.Weeks) + ".");
    }
}

void cPlan::strike(const std::vector<sGang*>& crew) {
    const sTarget& place = heist::target(m_Target);
    const bool tournament = tournament::just_held();
    const int all = guards(m_Target, tournament);
    int beaten = 0;
    for (sGang* gang : crew) {
        while (beaten < all && gang->m_Num >= MIN_MEN) {
            sGang watch = g_Game->gang_manager().GetTempGang(place.GuardSkill);
            watch.give_potions(5);
            if (GangBrawl(*gang, watch) != EFightResult::VICTORY) break;
            ++beaten;
        }
    }
    const bool won = beaten >= all;
    cPlayer& player = g_Game->player();
    player.disposition(-3);
    fear::in_seat(3);
    player.suspicion(won ? place.Suspicion : place.Suspicion / 2, "heist");
    m_Scouted = 0;
    m_Tipped = false;
    m_Rest = REST_WEEKS;

    std::stringstream ss;
    ss << "Your gangs strike at " << place.Name
       << (all < place.Guards ? " while the guard of the town watches the tournament. " : ". ");
    if (won) {
        const int loot = g_Dice.closed_uniform(place.MinLoot, place.MaxLoot) *
                         loot_percent((int)g_Game->get_weeks_played()) / 100;
        add_loot(loot);
        ss << "They beat the guards and carry off goods worth " << loot << " gold. The goods are hot: the fence buys "
              "for at most " << FENCE_WEEKLY << " gold a week, and a raid could find the rest.";
        if (auto* objective = g_Game->get_objective()) {
            if (objective->m_Objective == OBJECTIVE_STEALXAMOUNTOFGOLD) objective->m_SoFar += loot;
        }
    } else {
        ss << "They beat " << beaten << " of " << all << (all == 1 ? " gang" : " gangs")
           << " of guards, then they have to run with empty hands.";
    }
    g_Game->push_message(ss.str(), won ? COLOR_POSITIVE : COLOR_WARNING);
    for (sGang* gang : crew) gang->AddMessage(ss.str(), won ? EVENT_GANG : EVENT_DANGER);
}

int cPlan::raided() {
    const int found = m_Loot * RAID_FINDS / 100;
    if (found <= 0) return 0;
    m_Loot -= found;
    // the guard fines the player as much as it found, but never into debt
    g_Game->gold().fines(std::max(0, std::min(found, g_Game->gold().ival())));
    g_Game->player().suspicion(RAID_SUSPICION, "stolen goods");
    g_Game->factions().change(factions::EFaction::GUARD, RAID_GUARD, "stolen goods in your cellar");
    return found;
}

std::string cPlan::status() const {
    const sTarget& place = heist::target(m_Target);
    std::stringstream ss;
    ss << "Target: " << place.Name << ". ";
    if (m_Rest > 0) ss << "The men lie low this week.";
    else if (ready() && m_When == EWhen::HOLD) ss << "Ready: they wait for your word.";
    else if (ready() && m_When == EWhen::READY) ss << "They strike this week.";
    else if (ready()) ss << "Ready:";
    else ss << "Scouted " << m_Scouted << " of " << weeks(place.Weeks) << (m_When == EWhen::READY ? ", then they strike." : ".");
    if (m_When == EWhen::TOURNAMENT) {
        ss << (ready() && m_Rest == 0 ? " they" : " They") << " strike at the tournament "
           << tournament::when_text(weeks_to_tournament()) << ".";
    }
    if (m_Loot > 0) ss << " Hidden loot: " << m_Loot << " gold.";
    return ss.str();
}

void cPlan::save(tinyxml2::XMLElement& parent) const {
    auto& el = PushNewElement(parent, "Heist");
    el.SetAttribute("Target", heist::target(m_Target).Key);
    el.SetAttribute("Scouted", m_Scouted);
    el.SetAttribute("Rest", m_Rest);
    el.SetAttribute("Loot", m_Loot);
    el.SetAttribute("Strike", m_When == EWhen::READY);
    if (m_When == EWhen::TOURNAMENT) el.SetAttribute("Tournament", true);
    if (m_Tipped) el.SetAttribute("Tipped", true);
}

void cPlan::load(const tinyxml2::XMLElement& parent) {
    *this = cPlan{};
    const auto* el = parent.FirstChildElement("Heist");
    if (!el) return;    // an older save has no plan
    if (const char* key = el->Attribute("Target")) {
        for (int i = 0; i < NUM_TARGETS; ++i) if (std::string(key) == TARGETS[i].Key) m_Target = i;
    }
    m_Scouted = std::max(0, std::min(el->IntAttribute("Scouted", 0), heist::target(m_Target).Weeks));
    m_Rest = std::max(0, std::min(el->IntAttribute("Rest", 0), REST_WEEKS));
    m_Loot = std::max(0, el->IntAttribute("Loot", 0));
    m_When = el->BoolAttribute("Tournament", false) ? EWhen::TOURNAMENT
           : el->BoolAttribute("Strike", false) ? EWhen::READY : EWhen::HOLD;
    m_Tipped = el->BoolAttribute("Tipped", false);
}
}
