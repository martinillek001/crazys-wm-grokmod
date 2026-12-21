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

#include "Law.h"
#include "Establishment.h"
#include "Factions.h"
#include "cRival.h"
#include <algorithm>
#include <sstream>
#include "IGame.h"
#include "cGold.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "Moneylender.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"

extern cRng g_Dice;

namespace law {

int weekly_decay(int suspicion) {
    if (suspicion <= 0) return 0;
    return std::min(suspicion, std::max(2, suspicion / 10));
}

int rival_protection_end(int first_gang_week) {
    if (first_gang_week < 0) return RIVAL_PROTECTION_MAX;
    return std::min(RIVAL_PROTECTION_MAX, std::max(RIVAL_PROTECTION_WEEKS, first_gang_week + RIVAL_PROTECTION_AFTER_GANG));
}

long theft_cap(long average_profit) {
    return std::max(45L, std::min(2000L, average_profit));
}

int sabotage_cap(int businesses) {
    return std::max(1, businesses / 10);
}

int bribe_factor(int bribe) {
    bribe = std::max(0, bribe);
    return 100 * 100 / (100 + bribe);
}

int raid_chance(int suspicion, int bribe, int rival_influence, int guard) {
    if (suspicion <= RAID_THRESHOLD) return 0;
    int chance = (suspicion - RAID_THRESHOLD) * bribe_factor(bribe) * factions::raid_percent(guard) / 10000;
    chance += std::max(0, rival_influence) / 4;
    return std::min(100, chance);
}

int racket_suspicion(int businesses) {
    return std::max(0, businesses) / BUSINESSES_PER_POINT;
}

std::string warning_text(int suspicion, int bribe, int rival_influence, int guard) {
    if (suspicion < WARNING_LEVEL) return {};
    std::stringstream ss;
    ss << "The guard is watching you: suspicion " << suspicion << ", a "
       << raid_chance(suspicion, bribe, rival_influence, guard) << "% chance of a raid each week.";
    if (bribe <= 0) {
        ss << " A bribe to the captain of the guard, at the prison, would lower it: 100 gold a week halve the raids.";
    }
    return ss.str();
}

std::string explain(int suspicion, int bribe, int rival_influence,
                    const std::vector<std::pair<std::string, int>>& sources, int guard) {
    std::stringstream ss;
    const int chance = raid_chance(suspicion, bribe, rival_influence, guard);
    if (chance > 0) {
        ss << "The guard may raid you: a " << chance << "% chance each week.";
    } else {
        ss << "No raids while the suspicion stays at " << RAID_THRESHOLD << " or below.";
    }
    ss << " The suspicion falls by a tenth each week.";
    if (!sources.empty()) {
        ss << " Raised in the last weeks by ";
        for (std::size_t i = 0; i < sources.size(); ++i) {
            if (i > 0) ss << (i + 1 == sources.size() ? " and " : ", ");
            ss << sources[i].first << " (+" << sources[i].second << ")";
        }
        ss << ".";
    }
    if (bribe > 0) {
        ss << " Your bribe of " << bribe << " gold a week to the captain leaves " << bribe_factor(bribe)
           << "% of the raids.";
    } else {
        ss << " A bribe to the captain of the guard, at the prison, lowers the raids: 100 gold a week halve them.";
    }
    const int percent = factions::raid_percent(guard);
    if (percent < 100) ss << " The guard is on your side: " << 100 - percent << "% fewer raids.";
    else if (percent > 100) ss << " The guard is against you: " << percent - 100 << "% more raids.";
    if (rival_influence > 0) {
        ss << " A rival's bribes add " << rival_influence / 4 << "% to the chance.";
    }
    return ss.str();
}

int rival_influence_now() {
    cRivalManager& rivals = g_Game->rivals();
    if (rivals.player_safe()) return 0;
    if (g_Game->factions().tier(factions::EFaction::CITY_HALL) == factions::ETier::ALLY) return 0;
    cRival* rival = rivals.get_influential_rival();
    return rival ? std::max(0, rival->m_Influence) : 0;
}

int raid_chance_now() {
    auto& f = g_Game->factions();
    return raid_chance(g_Game->player().suspicion(), f.guard_bribe(), rival_influence_now(),
                       f.standing(factions::EFaction::GUARD));
}

std::string warning_now() {
    auto& f = g_Game->factions();
    return warning_text(g_Game->player().suspicion(), f.guard_bribe(), rival_influence_now(),
                        f.standing(factions::EFaction::GUARD));
}

std::string explain_now() {
    auto& f = g_Game->factions();
    return explain(g_Game->player().suspicion(), f.guard_bribe(), rival_influence_now(),
                   g_Game->player().suspicion_sources(3), f.standing(factions::EFaction::GUARD));
}

bool has_own_tattoo_mage() {
    bool found = false;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if ((girl.m_DayJob == JOB_TORTURER || girl.m_NightJob == JOB_TORTURER) && !girl.is_dead() &&
                girl.magic() >= MAGE_MAGIC) {
                found = true;
            }
        });
    }
    return found;
}

ESlaveOrigin origin_of_branding(int dungeon_reason) {
    switch (dungeon_reason) {
        case DUNGEON_CUSTNOPAY:
        case DUNGEON_CUSTBEATGIRL:
        case DUNGEON_CUSTSPY:
            return ESlaveOrigin::PENAL;
        default:
            return ESlaveOrigin::ILLEGAL;
    }
}

void branded(sGirl& girl, ESlaveOrigin origin) {
    girl.m_SlaveOrigin = origin;
    if (origin == ESlaveOrigin::ILLEGAL) {
        g_Game->player().suspicion(BRAND_SUSPICION + std::max(0, girl.fame()) / 10, "illegal branding");
    }
}

std::vector<sGirl*> illegal_slaves() {
    std::vector<sGirl*> found;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (girl.is_illegal_slave() && !girl.is_dead()) found.push_back(&girl);
        });
    }
    for (auto& prisoner : g_Game->dungeon().girls()) {
        if (prisoner.m_Girl && prisoner.m_Girl->is_illegal_slave() && !prisoner.m_Girl->is_dead()) {
            found.push_back(prisoner.m_Girl.get());
        }
    }
    return found;
}

int search(std::stringstream& ss) {
    std::vector<std::string> names;
    for (sGirl* girl : illegal_slaves()) {
        const bool in_dungeon = girl->m_Building == nullptr;
        if (!g_Dice.percent(in_dungeon ? SEARCH_CHANCE_DUNGEON : SEARCH_CHANCE)) continue;
        std::shared_ptr<sGirl> taken = in_dungeon ? g_Game->dungeon().RemoveGirl(girl) : girl->m_Building->remove_girl(girl);
        if (!taken) continue;
        names.push_back(taken->FullName());
        taken->remove_status(STATUS_SLAVE);
        taken->m_SlaveOrigin = ESlaveOrigin::MARKET;
        taken->m_DayJob = taken->m_NightJob = JOB_RESTING;
        g_Game->girl_pool().AddGirl(std::move(taken));
    }
    if (names.empty()) return 0;
    const int fine = CONFISCATION_FINE * (int)names.size();
    g_Game->gold().fines(fine);
    ss << "\nThe guard finds " << (names.size() == 1 ? "a slave" : std::to_string(names.size()) + " slaves")
       << " without papers and sets " << (names.size() == 1 ? "her" : "them") << " free: ";
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) ss << (i + 1 == names.size() ? " and " : ", ");
        ss << names[i];
    }
    ss << ". That costs you another " << fine << " gold in fines.";
    // stage 3b: each of them is a mark against you with the guard
    g_Game->factions().change(factions::EFaction::GUARD, factions::CONFISCATION_GUARD * (int)names.size(),
                              "slaves without papers");
    return (int)names.size();
}

bool torture_evidence() {
    for (const auto& source : g_Game->player().suspicion_sources(1000)) {
        if (source.first == "torture") return true;
    }
    return false;
}

long court_fine() {
    return std::max(COURT_MIN_FINE, COURT_FINE_WEEKS * g_Game->moneylender().average_profit());
}

sGirl* scapegoat() {
    sGirl* illegal = nullptr;
    sGirl* slave = nullptr;
    auto dearer = [](sGirl* a, sGirl& b) {
        return !a || g_Game->tariff().slave_sell_price(b) > g_Game->tariff().slave_sell_price(*a);
    };
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (girl.is_dead() || !girl.is_slave()) return;
            if (girl.is_illegal_slave() && dearer(illegal, girl)) illegal = &girl;
            if (dearer(slave, girl)) slave = &girl;
        });
    }
    return illegal ? illegal : slave;
}

int judge_bribe_chance() {
    // stage 3b: the city hall's standing, no longer the share of the bribes
    return factions::judge_bribe_chance(g_Game->factions().standing(factions::EFaction::CITY_HALL));
}

std::string sentence(int choice) {
    std::stringstream ss;
    const long fine = court_fine();
    sGirl* girl = choice == GIVE_GIRL ? scapegoat() : nullptr;
    bool convicted = true;
    if (choice == GIVE_GIRL && girl) {
        // she takes the blame and goes to prison, from where you can buy her out later
        ss << girl->FullName() << " takes the blame and goes to prison. You can buy her out there later.";
        auto taken = girl->m_Building->remove_girl(girl);
        if (taken) {
            if (taken->is_illegal_slave()) {
                // the court does not give a girl without papers back as a slave
                taken->remove_status(STATUS_SLAVE);
                taken->m_SlaveOrigin = ESlaveOrigin::MARKET;
            }
            taken->m_DayJob = taken->m_NightJob = JOB_RESTING;
            g_Game->GetPrison().AddGirl(std::move(taken));
        }
    } else if (choice == BRIBE_JUDGE) {
        const long bribe = fine / 2;
        g_Game->gold().fines(bribe);
        if (g_Dice.percent(judge_bribe_chance())) {
            ss << "The judge pockets your " << bribe << " gold and finds no evidence worth the name.";
            convicted = false;
        } else {
            g_Game->gold().fines(fine);
            ss << "The judge takes your " << bribe << " gold and fines you " << fine << " gold anyway.";
            cBuilding* closed = nullptr;
            for (auto& building : g_Game->buildings().buildings()) {
                if (building->type() != BuildingType::BROTHEL) continue;
                if (!closed || building->num_girls() > closed->num_girls()) closed = building.get();
            }
            if (closed) {
                closed->close_for(COURT_CLOSED_WEEKS);
                ss << " The guard closes " << closed->name() << " for " << COURT_CLOSED_WEEKS
                   << " weeks: no customers come.";
            }
        }
    } else {
        g_Game->gold().fines(fine);
        ss << "You pay the court's fine of " << fine << " gold.";
    }
    // stage R2: the nobility does not come to a house the court convicted
    if (convicted) {
        const std::string fall = establishment::court_sentence();
        if (!fall.empty()) ss << " " << fall;
        // stage 3b: a sentence of the court is a black mark with the guard and the city hall
        auto& f = g_Game->factions();
        f.change(factions::EFaction::GUARD, factions::COURT_GUARD, "the court's sentence");
        f.change(factions::EFaction::CITY_HALL, factions::COURT_CITY_HALL, "the court's sentence");
    }
    cPlayer& player = g_Game->player();
    if (player.suspicion() > AFTER_COURT_SUSPICION) player.suspicion(AFTER_COURT_SUSPICION - player.suspicion());
    ss << " The guard leaves you alone for a while.";
    return ss.str();
}

int papers_cost(sGirl& girl) {
    return g_Game->tariff().slave_sell_price(girl);
}

bool buy_papers(sGirl& girl) {
    if (!girl.is_illegal_slave()) return false;
    const int cost = papers_cost(girl);
    if (!g_Game->gold().afford(cost)) return false;
    g_Game->gold().item_cost(cost);
    girl.m_SlaveOrigin = ESlaveOrigin::MARKET;
    return true;
}

namespace {
    /// a number for the current week, to count the scares of a week
    int week_number() {
        const auto& date = g_Game->date();
        return (date.year * 12 + date.month) * 31 + date.day;
    }
    int g_ScareWeek = -1;
    int g_ScaresThisWeek = 0;

    void scare_the_others(const sGirl& victim) {
        const int week = week_number();
        if (week != g_ScareWeek) { g_ScareWeek = week; g_ScaresThisWeek = 0; }
        if (g_ScaresThisWeek >= TORTURE_FEAR_PER_WEEK) return;
        ++g_ScaresThisWeek;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (&girl != &victim) girl.pcfear(1); });
        }
    }
}

std::string after_torture(sGirl& girl, bool injured) {
    if (girl.is_dead()) return {};
    girl.m_TimesTortured++;
    std::stringstream ss;
    // lasting harm, which a masochist does not take
    if (!girl.has_active_trait(traits::MASOCHIST)) {
        if (girl.m_TimesTortured >= LASTING_HARM_FROM && g_Dice.percent(LASTING_HARM_CHANCE)) {
            static const char* lose[] = {traits::IRON_WILL, traits::FEARLESS, traits::OPTIMIST};
            static const char* gain[] = {traits::NERVOUS, traits::PESSIMIST, traits::MEEK};
            bool done = false;
            for (const char* trait : lose) {
                if (girl.has_active_trait(trait)) {
                    girl.lose_trait(trait);
                    ss << "Torture has broken something in her for good: she is no longer " << trait << ". ";
                    done = true;
                    break;
                }
            }
            if (!done) {
                const char* trait = gain[g_Dice % 3];
                if (!girl.has_active_trait(trait)) {
                    girl.gain_trait(trait);
                    ss << "Torture has left its mark on her mind for good: she is now " << trait << ". ";
                }
            }
        }
        if (girl.m_TimesTortured >= BROKEN_FOR_GOOD_FROM && !girl.raw_traits().has_permanent_trait(traits::BROKEN_WILL)) {
            girl.gain_trait(traits::BROKEN_WILL);
            ss << "Her will is broken for good. ";
        }
    }
    // a bad injury may leave scars
    if (injured && g_Dice.percent(50)) {
        if (girl.has_active_trait(traits::SMALL_SCARS) && !girl.has_active_trait(traits::HORRIFIC_SCARS)) {
            girl.lose_trait(traits::SMALL_SCARS);
            girl.gain_trait(traits::HORRIFIC_SCARS);
            ss << "The wounds leave horrific scars. ";
        } else if (!girl.has_active_trait(traits::HORRIFIC_SCARS) && !girl.has_active_trait(traits::SMALL_SCARS)) {
            girl.gain_trait(traits::SMALL_SCARS);
            ss << "The wounds leave scars. ";
        }
    }
    // a slave's master may punish her; anyone else is a crime the town talks about
    if (!girl.is_slave() || girl.is_illegal_slave()) {
        g_Game->player().suspicion(TORTURE_SUSPICION, "torture");
    }
    scare_the_others(girl);
    return ss.str();
}

}
