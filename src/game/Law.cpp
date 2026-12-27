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
#include "Prison.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"
#include "interface/constants.h"

extern cRng g_Dice;

namespace law {

int weekly_decay(int suspicion, int percent) {
    if (suspicion <= 0) return 0;
    return std::min(suspicion, std::max(2, suspicion * percent / 100));
}

int rival_protection_end(int first_gang_week) {
    if (first_gang_week < 0) return RIVAL_PROTECTION_MAX;
    return std::min(RIVAL_PROTECTION_MAX, std::max(RIVAL_PROTECTION_WEEKS, first_gang_week + RIVAL_PROTECTION_AFTER_GANG));
}

long theft_cap(long average_profit) {
    return std::max(45L, std::min(std::max(2000L, average_profit / 4), average_profit));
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
                    const std::vector<std::pair<std::string, int>>& sources, int guard, int city_hall) {
    std::stringstream ss;
    const int chance = raid_chance(suspicion, bribe, rival_influence, guard);
    if (chance > 0) {
        ss << "The guard may raid you: a " << chance << "% chance each week.";
    } else {
        ss << "No raids while the suspicion stays at " << RAID_THRESHOLD << " or below.";
    }
    const int fade = factions::suspicion_fade_percent(city_hall);
    if (fade > factions::SUSPICION_FADE_PERCENT) {
        ss << " The suspicion falls by " << fade << "% each week: your friends at the city hall bury the complaints.";
    } else {
        ss << " The suspicion falls by a tenth each week; friends at the city hall would bury the complaints.";
    }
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

int suspicion_fade_now() {
    return factions::suspicion_fade_percent(g_Game->factions().standing(factions::EFaction::CITY_HALL));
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
                   g_Game->player().suspicion_sources(3), f.standing(factions::EFaction::GUARD),
                   f.standing(factions::EFaction::CITY_HALL));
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

ESlaveOrigin origin_of_branding(const sGirl& girl, int dungeon_reason) {
    switch (dungeon_reason) {
        case DUNGEON_CUSTNOPAY:
        case DUNGEON_CUSTBEATGIRL:
        case DUNGEON_CUSTSPY:
            return ESlaveOrigin::PENAL;
        default:
            // stage 3b: nobody in town misses a girl from the catacombs
            return girl.m_Victim.Catacombs ? ESlaveOrigin::MARKET : ESlaveOrigin::ILLEGAL;
    }
}

bool brand_needs_mage(const sGirl& girl, int dungeon_reason) {
    return origin_of_branding(girl, dungeon_reason) != ESlaveOrigin::PENAL;
}

namespace {
    /// "+5" or "-5", for the messages
    std::string signed_text(int n) {
        return (n > 0 ? "+" : "") + std::to_string(n);
    }

    int brand_suspicion(const sGirl& girl) {
        return BRAND_SUSPICION + std::max(0, girl.fame()) / 10;
    }
}

void branded(sGirl& girl, ESlaveOrigin origin) {
    girl.m_SlaveOrigin = origin;
    if (origin != ESlaveOrigin::ILLEGAL) return;
    g_Game->player().suspicion(brand_suspicion(girl), "illegal branding");
    // stage 3b: the tattoo's tracking spell shows a slave the city hall's register does not know
    auto& f = g_Game->factions();
    f.change(factions::EFaction::GUARD, BRAND_GUARD, "unregistered brands");
    f.change(factions::EFaction::CITY_HALL, BRAND_CITY_HALL, "unregistered brands");
    f.change(factions::EFaction::CHURCH, BRAND_CHURCH, "unregistered brands");
    f.change(factions::EFaction::NOBILITY, BRAND_NOBILITY, "unregistered brands");
    girl.m_Victim.Branded = true;
    girl.add_temporary_trait(traits::UNREGISTERED_BRAND, ILLEGAL_BRAND_WEEKS);
}

std::string branding_cost_text(const sGirl& girl, int dungeon_reason) {
    // (short: a tooltip shows about four lines)
    std::stringstream ss;
    const ESlaveOrigin origin = origin_of_branding(girl, dungeon_reason);
    if (origin == ESlaveOrigin::PENAL) return "She broke the law in your house: the brand is lawful, and free.";
    if (origin == ESlaveOrigin::ILLEGAL) {
        ss << "A crime: suspicion " << signed_text(brand_suspicion(girl)) << ", guard " << BRAND_GUARD
           << ", city hall " << BRAND_CITY_HALL << ", church " << BRAND_CHURCH << ". For " << ILLEGAL_BRAND_WEEKS
           << " weeks a raid may free her, and if she gets away, she testifies.";
    } else {
        ss << "Nobody misses a girl from the catacombs: the brand is lawful.";
    }
    if (has_own_tattoo_mage()) ss << " Your torturer brands her for free.";
    else ss << " The mage: " << BRAND_COST << " gold.";
    return ss.str();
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

namespace {
    std::string list_names(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) text += (i + 1 == names.size() ? " and " : ", ");
            text += names[i];
        }
        return text;
    }
}

int search(std::stringstream& ss) {
    std::vector<sGirl*> found = illegal_slaves();
    // stage 3b: and free girls held in the dungeon against their will: kidnapped, or with something to tell
    for (auto& prisoner : g_Game->dungeon().girls()) {
        sGirl* girl = prisoner.m_Girl.get();
        if (girl && !girl->is_dead() && !girl->is_slave() && protected_by_law(*girl) && girl->m_Victim.any()) {
            found.push_back(girl);
        }
    }
    std::vector<std::string> slaves;
    std::vector<std::string> prisoners;
    std::vector<std::string> runaways;
    for (sGirl* girl : found) {
        const bool in_dungeon = girl->m_Building == nullptr;
        if (!g_Dice.percent(in_dungeon ? SEARCH_CHANCE_DUNGEON : SEARCH_CHANCE)) continue;
        const bool slave = girl->is_slave();
        const bool runaway = !girl->m_HidesFrom.empty();
        std::shared_ptr<sGirl> taken = in_dungeon ? g_Game->dungeon().RemoveGirl(girl) : girl->m_Building->remove_girl(girl);
        if (!taken) continue;
        if (runaway) {                      // she goes back to her owner
            runaways.push_back(taken->FullName());
            continue;
        }
        (slave ? slaves : prisoners).push_back(taken->FullName());
        // she is free, and tells the guard what was done to her
        taken->remove_status(STATUS_SLAVE);
        testify(*taken);
        forget_brand(*taken);
        taken->m_DayJob = taken->m_NightJob = JOB_RESTING;
        g_Game->girl_pool().AddGirl(std::move(taken));
    }
    const int count = (int)(slaves.size() + prisoners.size() + runaways.size());
    if (count == 0) return 0;
    const int fine = CONFISCATION_FINE * count;
    g_Game->gold().fines(fine);
    if (!slaves.empty()) {
        ss << "\nThe guard finds " << (slaves.size() == 1 ? "a slave" : std::to_string(slaves.size()) + " slaves")
           << " without papers and sets " << (slaves.size() == 1 ? "her" : "them") << " free: " << list_names(slaves)
           << ".";
    }
    if (!runaways.empty()) {
        ss << "\nThe guard finds " << list_names(runaways) << ", whom you hid, and takes "
           << (runaways.size() == 1 ? "her back to her owner." : "them back to their owners.");
    }
    if (!prisoners.empty()) {
        ss << "\nThe guard finds " << list_names(prisoners) << " held against "
           << (prisoners.size() == 1 ? "her" : "their") << " will in your dungeon and sets "
           << (prisoners.size() == 1 ? "her" : "them") << " free.";
    }
    ss << " That costs you another " << fine << " gold in fines.";
    // stage 3b: each of them is a mark against you with the guard
    auto& f = g_Game->factions();
    if (!slaves.empty()) {
        f.change(factions::EFaction::GUARD, factions::CONFISCATION_GUARD * (int)slaves.size(), "slaves without papers");
    }
    if (!runaways.empty()) {
        f.change(factions::EFaction::GUARD, factions::CONFISCATION_GUARD * (int)runaways.size(), "a runaway slave you hid");
    }
    if (!prisoners.empty()) {
        f.change(factions::EFaction::GUARD, factions::CONFISCATION_GUARD * (int)prisoners.size(),
                 "prisoners held against their will");
    }
    return count;
}

namespace {
    int current_week() {
        return (int)g_Game->get_weeks_played();
    }

    /// the counters of the weekly caps, started anew each week
    cPlayer::sCrimes& crimes_of_the_week() {
        auto& crimes = g_Game->player().crimes();
        const int week = current_week();
        if (crimes.Week != week) {
            crimes.Week = week;
            crimes.Violence = 0;
            crimes.SlaveCruelty = 0;
        }
        return crimes;
    }
}

bool death_evidence() {
    // (without a death, the week is far in the past)
    return current_week() - g_Game->player().crimes().MurderWeek < DEATH_EVIDENCE_WEEKS;
}

bool court_evidence() {
    for (const auto& source : g_Game->player().suspicion_sources(1000)) {
        if (source.first == "torture") return true;
    }
    if (current_week() - g_Game->player().crimes().TestimonyWeek < cPlayer::SUSPICION_WEEKS) return true;
    return death_evidence();
}

long court_fine() {
    const long fine = std::min(COURT_MAX_FINE, std::max(COURT_MIN_FINE, COURT_FINE_WEEKS *
                                                                        g_Game->moneylender().average_profit()));
    return death_evidence() ? fine * DEATH_FINE_PERCENT / 100 : fine;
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

namespace {
    /// The court takes the scapegoat from the convicted player. Returns what happened, or nothing if he has no slave.
    std::string take_scapegoat() {
        sGirl* girl = scapegoat();
        if (!girl) return "";
        const std::string lot = girl->m_Building->lot();
        auto taken = girl->m_Building->remove_girl(girl);
        if (!taken) return "";
        const bool freed = taken->is_illegal_slave();
        if (freed) {
            // the court does not give a girl without papers back as a slave; stage 3b: she tells what was done to her
            testify(*taken);
            taken->remove_status(STATUS_SLAVE);
            forget_brand(*taken);
        }
        const std::string name = taken->FullName();
        prison::lock_up_by_court(std::move(taken), freed, lot);
        if (freed) {
            return " The court also takes " + name + " from you: she had no papers, so she is a free woman now. The guard "
                   "keeps her in prison for " + std::to_string(prison::PLAYER_WEEKS) + " weeks.";
        }
        return " The court also takes " + name + " from you: she goes to prison for " +
               std::to_string(prison::COURT_WEEKS) + " weeks. You can pay for her release there.";
    }
}

std::string sentence(int choice) {
    std::stringstream ss;
    const long fine = court_fine();
    bool convicted = true;
    if (choice == BRIBE_JUDGE) {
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
    if (convicted) ss << take_scapegoat();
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
    forget_brand(girl);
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
    // a slave's master may punish her, which only the church minds; anyone else is a crime the town talks about
    if (protected_by_law(girl)) {
        violence_suspicion(TORTURE_SUSPICION, "torture");
        girl.m_Victim.Tortures++;
        g_Game->factions().change(factions::EFaction::CHURCH, TORTURE_CHURCH, "torture");
    } else {
        slave_cruelty(TORTURE_CHURCH_LEGAL);
    }
    scare_the_others(girl);
    return ss.str();
}

// ---------------------------------------------------------------------------------------------------------------------
// stage 3b: crimes in the dungeon

bool protected_by_law(const sGirl& girl) {
    if (girl.m_Victim.Catacombs) return false;
    return !girl.is_slave() || girl.is_illegal_slave();
}

int violence_suspicion(int n, const char* source) {
    auto& crimes = crimes_of_the_week();
    const int added = std::max(0, std::min(n, VIOLENCE_SUSPICION_CAP - crimes.Violence));
    if (added == 0) return 0;
    crimes.Violence += added;
    g_Game->player().suspicion(added, source);
    return added;
}

void slave_cruelty(int points) {
    auto& crimes = crimes_of_the_week();
    const int lost = std::max(0, std::min(-points, SLAVE_CRUELTY_CAP - crimes.SlaveCruelty));
    if (lost == 0) return;
    crimes.SlaveCruelty += lost;
    g_Game->factions().change(factions::EFaction::CHURCH, -lost, "cruelty to slaves");
}

void kidnapped(sGirl& girl) {
    if (!protected_by_law(girl)) return;
    g_Game->player().suspicion(KIDNAP_SUSPICION, "kidnapping");
    girl.m_Victim.Kidnapped = true;
}

void forced_sex(sGirl& girl) {
    const int week = current_week();
    if (girl.m_Victim.ForcedWeek == week) return;
    girl.m_Victim.ForcedWeek = week;
    if (protected_by_law(girl)) {
        violence_suspicion(FORCED_SEX_SUSPICION, "forced sex");
        girl.m_Victim.ForcedSex++;
        g_Game->factions().change(factions::EFaction::CHURCH, FORCED_SEX_CHURCH, "forced sex");
    } else {
        slave_cruelty(FORCED_SEX_CHURCH_LEGAL);
    }
}

void customer_tortured() {
    violence_suspicion(CUSTOMER_TORTURE_SUSPICION, "torture");
    g_Game->factions().change(factions::EFaction::CHURCH, CUSTOMER_TORTURE_CHURCH, "torture");
}

void customer_died() {
    g_Game->player().suspicion(CUSTOMER_DEATH_SUSPICION, "dead customers");
    auto& f = g_Game->factions();
    f.change(factions::EFaction::GUARD, CUSTOMER_DEATH_GUARD, "dead customers");
    f.change(factions::EFaction::CITY_HALL, CUSTOMER_DEATH_CITY_HALL, "dead customers");
    f.change(factions::EFaction::CHURCH, CUSTOMER_DEATH_CHURCH, "dead customers");
    g_Game->player().evil(EVIL_DEATH_CUSTOMER);
}

std::string girl_died(sGirl& girl) {
    auto& f = g_Game->factions();
    std::stringstream ss;
    if (protected_by_law(girl)) {
        const int suspicion = DEATH_SUSPICION + std::max(0, girl.fame()) / 10;
        g_Game->player().suspicion(suspicion, "murder");
        f.change(factions::EFaction::GUARD, DEATH_GUARD, "murder");
        f.change(factions::EFaction::CITY_HALL, DEATH_CITY_HALL, "murder");
        f.change(factions::EFaction::CHURCH, DEATH_CHURCH, "murder");
        g_Game->player().evil(EVIL_DEATH);
        g_Game->player().crimes().MurderWeek = current_week();
        ss << girl.FullName() << " has died in your dungeon. She was a free woman, and she will be missed: suspicion "
           << signed_text(suspicion) << ", guard " << DEATH_GUARD << ", city hall " << DEATH_CITY_HALL
           << ".\nHer body will be removed by the end of the week.";
        return ss.str();
    }
    // a slave's death is talked about less
    g_Game->player().suspicion(DEATH_SUSPICION_LEGAL, "deaths in the dungeon");
    f.change(factions::EFaction::GUARD, DEATH_GUARD_LEGAL, "deaths in the dungeon");
    f.change(factions::EFaction::CHURCH, DEATH_CHURCH_LEGAL, "deaths in the dungeon");
    g_Game->player().evil(EVIL_DEATH_LEGAL);
    return "A girl has died in the dungeon.\nHer body will be removed by the end of the week.";
}

sTestimony testimony_cost(int tortures, int forced_sex, bool kidnapped, bool branded) {
    const int acts = tortures + forced_sex + (kidnapped ? 1 : 0) + (branded ? 1 : 0);
    sTestimony cost;
    cost.Suspicion = std::min(TESTIMONY_SUSPICION_MAX, TESTIMONY_SUSPICION + TESTIMONY_SUSPICION_PER_ACT * acts);
    cost.Guard = std::max(TESTIMONY_GUARD_MAX, TESTIMONY_GUARD_PER_ACT * (tortures + forced_sex) +
                                               (kidnapped ? TESTIMONY_GUARD_KIDNAP : 0) +
                                               (branded ? TESTIMONY_GUARD_BRAND : 0));
    cost.CityHall = std::max(TESTIMONY_CITY_HALL_MAX, TESTIMONY_CITY_HALL_PER_ACT * (tortures + forced_sex) +
                                                      (branded ? TESTIMONY_CITY_HALL_BRAND : 0));
    return cost;
}

sTestimony testimony_cost(const sGirl& girl) {
    const auto& record = girl.m_Victim;
    return testimony_cost(record.Tortures, record.ForcedSex, record.Kidnapped, record.Branded);
}

bool will_testify(const sGirl& girl) {
    return protected_by_law(girl) && girl.m_Victim.any();
}

bool testify(sGirl& girl) {
    if (!will_testify(girl)) return false;
    const sTestimony cost = testimony_cost(girl);
    g_Game->player().suspicion(cost.Suspicion, "testimony");
    g_Game->player().crimes().TestimonyWeek = current_week();      // evidence for the court
    auto& f = g_Game->factions();
    f.change(factions::EFaction::GUARD, cost.Guard, "testimonies");
    f.change(factions::EFaction::CITY_HALL, cost.CityHall, "testimonies");
    girl.m_Victim.clear();
    std::stringstream ss;
    ss << girl.FullName() << " is out of your hands and tells the guard what was done to her. Suspicion "
       << signed_text(cost.Suspicion) << ", guard " << cost.Guard;
    if (cost.CityHall != 0) ss << ", city hall " << cost.CityHall;
    ss << ".";
    g_Game->push_message(ss.str(), COLOR_WARNING);
    return true;
}

void forget_record(sGirl& girl) {
    girl.lose_trait(traits::UNREGISTERED_BRAND);
    girl.lose_trait(traits::HIDDEN_SLAVE);
    girl.m_HidesFrom.clear();
    girl.m_Victim.clear();
}

void forget_brand(sGirl& girl) {
    girl.m_SlaveOrigin = ESlaveOrigin::MARKET;
    forget_record(girl);
}

void expire_brands() {
    for (sGirl* girl : illegal_slaves()) {
        // a runaway slave whom the player hides: her owner looks for her (Audience.h)
        if (girl->has_active_trait(traits::UNREGISTERED_BRAND) || !girl->m_HidesFrom.empty()) continue;
        forget_brand(*girl);
        g_Game->push_message("Nobody remembers anymore that " + girl->FullName() + " was ever free. She counts as a "
                             "lawful slave now.", COLOR_NEUTRAL);
    }
}

}
