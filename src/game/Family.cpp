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


#include "Family.h"
#include <algorithm>
#include <cmath>
#include <tinyxml2.h>
#include "Audience.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRng.h"
#include "Factions.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "Prison.h"
#include "Residence.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "traits/ids.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace family {
namespace {
    using factions::EFaction;

    int this_week() { return (int)g_Game->get_weeks_played(); }

    cBuilding* the_house() { return g_Game->buildings().building_with_type(BuildingType::HOUSE); }

    /// Also while she is in the clinic for a treatment.
    bool lives_in_house(const sGirl& girl) {
        const cBuilding* home = girl.m_Stay.active() ? girl.m_Stay.Home : girl.m_Building;
        return home && home->type() == BuildingType::HOUSE;
    }

    sGirl* in_a_building(std::uint64_t id) {
        if (id == 0) return nullptr;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (sGirl* girl = building->girls().find_by_id(id); girl && !girl->is_dead()) return girl;
        }
        return nullptr;
    }

    sGirl* in_the_dungeon(std::uint64_t id) {
        if (id == 0) return nullptr;
        auto* prisoner = g_Game->dungeon().GetGirlByID(id);
        return prisoner && !prisoner->m_Girl->is_dead() ? prisoner->m_Girl.get() : nullptr;
    }

    bool ran_away(std::uint64_t id) {
        const auto& runaways = g_Game->GetRunaways();
        return std::any_of(runaways.begin(), runaways.end(), [id](const auto& girl) { return girl->GetID() == id; });
    }

    std::string progress(const std::string& before, int done, int needed, const std::string& after) {
        return before + std::to_string(done) + " of " + std::to_string(needed) + after;
    }

    /// Who can be more to you than a girl who works for you.
    std::string out_of_reach(const sGirl& girl) {
        if (is_your_daughter(girl)) return "she is your daughter";
        if (!girl.m_Building) return "she is your prisoner";
        if (audience::is_ward(girl)) return "she is a lord's maid";
        if (g_Game->family().leaving(girl)) return "she is leaving you";
        return "";
    }

    std::uint64_t id_of(const tinyxml2::XMLElement& el, const char* name) {
        const char* text = el.Attribute(name);
        return text ? std::strtoull(text, nullptr, 10) : 0;
    }

    std::string nights(const sGirl& girl) {
        static const char* const FREE[] = {
            "${name} spent her nights with you this week.",
            "${name} had breakfast with you every morning this week.",
            "You and ${name} talked until late this week.",
        };
        static const char* const SLAVE[] = {
            "${name} spent her nights with you this week.",
            "${name} slept in the best room of your house and waited for you there.",
            "You told ${name} about your week, and she listened.",
        };
        return girl.is_slave() ? SLAVE[g_Dice % 3] : FREE[g_Dice % 3];
    }
}

// ---- the evenings ---------------------------------------------------------------------------------------------------

std::string why_no_evening(const sGirl& girl) {
    if (std::string why = out_of_reach(girl); !why.empty()) return why;
    if (!the_house()) return "you have no house";
    if (!is_favourite(girl) && !g_Game->allow_cheats() && g_Game->GetTalkCount() <= 0) return "you have no interaction left for it";
    if (girl.m_EveningWeek == this_week()) return "you spent an evening with her this week";
    if (g_Game->household().lessons() >= household::LESSONS_A_WEEK) return "you have no more time this week";
    if (girl.tiredness() > 75 && !residence::has(residence::GARDEN)) return "she is too tired";
    if (girl.health() < 40) return "she is too weak";
    return "";
}

bool cFamily::begin_evening(sGirl& girl) {
    if (!why_no_evening(girl).empty()) return false;
    if (!is_favourite(girl) && !g_Game->allow_cheats()) g_Game->AddTalkCount(-1);
    g_Game->household().spend_time();
    girl.m_EveningWeek = this_week();
    m_Spoiled = false;
    return true;
}

bool cFamily::end_evening(sGirl& girl) {
    if (girl.m_EveningWeek != this_week()) return false;
    if (m_Spoiled) {
        m_Spoiled = false;
        girl.pclove(SPOILED_LOVE);
        return false;
    }
    ++girl.m_Evenings;
    girl.pclove(EVENING_LOVE);
    girl.happiness(EVENING_HAPPINESS);
    girl.pcfear(EVENING_FEAR);
    if (residence::has(residence::GARDEN)) girl.tiredness(residence::GARDEN_TIREDNESS);
    return true;
}

// ---- your favourite -------------------------------------------------------------------------------------------------

bool is_favourite(const sGirl& girl) {
    const auto& family = g_Game->family();
    return family.m_Favourite != 0 && family.m_Favourite == girl.GetID();
}

std::string why_not_favourite(const sGirl& girl) {
    if (std::string why = out_of_reach(girl); !why.empty()) return why;
    if (is_favourite(girl)) return "she is your favourite";
    if (!lives_in_house(girl)) return "she does not live in your house";
    if (girl.m_Evenings < FAVOURITE_EVENINGS) return progress("", girl.m_Evenings, FAVOURITE_EVENINGS, " evenings together");
    if (girl.pclove() < FAVOURITE_LOVE) return "she does not love you enough";
    return "";
}

sGirl* cFamily::favourite() const { return in_a_building(m_Favourite); }

void cFamily::best_room(sGirl& girl) {
    if (const cBuilding* house = the_house()) girl.m_AccLevel = std::max(girl.m_AccLevel, house->max_accommodation());
}

void cFamily::make_favourite(sGirl& girl) {
    if (is_favourite(girl)) return;
    end_favourite();
    m_Favourite = girl.GetID();
    m_RoomBefore = girl.m_AccLevel;
    best_room(girl);
}

void cFamily::drop_favourite(sGirl& girl) {
    girl.m_AccLevel = m_RoomBefore;     // her building brings it down if it has no such rooms
    girl.pclove(DROPPED_LOVE);
    girl.happiness(DROPPED_HAPPINESS);
    m_Favourite = 0;
}

void cFamily::end_favourite() {
    if (sGirl* girl = favourite()) drop_favourite(*girl);
    m_Favourite = 0;
}

void cFamily::check_favourite() {
    if (m_Favourite == 0) return;
    if (sGirl* girl = favourite()) {
        if (lives_in_house(*girl)) return;
        g_Game->push_message(girl->FullName() + " does not live in your house any more, so she is no longer your favourite. "
                             "It hurts her.", COLOR_WARNING);
        drop_favourite(*girl);
        return;
    }
    if (sGirl* girl = in_the_dungeon(m_Favourite)) drop_favourite(*girl);
    m_Favourite = 0;
    g_Game->push_message("You have no favourite any more.", COLOR_NEUTRAL);
}

void cFamily::favourite_week(sGirl& girl) {
    if (!girl.m_Building || girl.m_Building->type() != BuildingType::HOUSE) return;     // in the clinic
    girl.pclove(WEEK_LOVE);
    girl.happiness(WEEK_HAPPINESS);
    obedience::change(girl, WEEK_OBEDIENCE, "your favourite");
    girl.AddMessage(nights(girl), EImageBaseType::PROFILE, EVENT_SUMMARY);
    if (!is_virgin(girl) && !girl.is_pregnant() && girl.is_sex_type_allowed(SKILL_NORMALSEX)) {
        girl.calc_pregnancy(&g_Game->player(), 1.0);
    }
}

void cFamily::jealousy(const sGirl& favourite) {
    std::vector<sGirl*> others;
    if (cBuilding* house = the_house()) {
        house->girls().apply([&](sGirl& girl) {
            if (girl.is_dead() || &girl == &favourite || is_wife(girl) || !out_of_reach(girl).empty()) return;
            if (girl.pclove() >= JEALOUS_FROM_LOVE) others.push_back(&girl);
        });
    }
    if (others.empty() || !g_Dice.percent(std::min(JEALOUS_CHANCE_MAX, JEALOUS_CHANCE * (int)others.size()))) return;
    sGirl& girl = *others[g_Dice % (int)others.size()];
    girl.pclove(JEALOUS_LOVE);
    girl.happiness(JEALOUS_HAPPINESS);
    girl.AddMessage("${name} is jealous of " + favourite.FullName() + ", your favourite. Happiness " +
                    std::to_string(JEALOUS_HAPPINESS) + ", love " + std::to_string(JEALOUS_LOVE) + ".",
                    EImageBaseType::PROFILE, EVENT_WARNING);
}

// ---- your wife ------------------------------------------------------------------------------------------------------

bool is_wife(const sGirl& girl) {
    const auto& family = g_Game->family();
    return family.m_Wife != 0 && family.m_Wife == girl.GetID();
}

std::string why_no_wedding(const sGirl& girl) {
    if (std::string why = out_of_reach(girl); !why.empty()) return why;
    if (is_wife(girl)) return "she is your wife";
    if (g_Game->family().wife()) return "you are married";
    if (girl.is_slave()) return "she is a slave, set her free first";
    if (prison::in_debt(girl)) return "she still works off her debt";
    if (girl.m_WeeksPast < WEDDING_WEEKS) return progress("with you for ", girl.m_WeeksPast, WEDDING_WEEKS, " weeks");
    if (girl.m_Evenings < WEDDING_EVENINGS) return progress("", girl.m_Evenings, WEDDING_EVENINGS, " evenings together");
    if (girl.m_ProposalWeek >= 0 && this_week() - girl.m_ProposalWeek < ASK_AGAIN_WEEKS) {
        const int weeks = ASK_AGAIN_WEEKS - (this_week() - girl.m_ProposalWeek);
        return "she said no, ask her again in " + std::to_string(weeks) + (weeks == 1 ? " week" : " weeks");
    }
    if (girl.m_Stay.active()) return "she is in the clinic";
    const cBuilding* house = the_house();
    if (!house || (girl.m_Building != house && house->free_rooms() <= 0)) return "your house has no room for her";
    if (!g_Game->gold().afford(WEDDING_COST)) return "a wedding costs " + std::to_string(WEDDING_COST) + " gold";
    return "";
}

int yes_chance(const sGirl& girl) {
    const double chance = 30 + girl.pclove() / 5.0 + g_Game->player().disposition() / 5.0 +
                          g_Game->factions().standing(EFaction::CHURCH) / 10.0 +
                          std::clamp(2 * (girl.m_Evenings - WEDDING_EVENINGS), 0, 10) + (50 - girl.spirit()) * 12 / 50.0;
    return std::clamp((int)std::lround(chance), 5, 95);
}

int wedding_nobility(const sGirl& girl) {
    return std::clamp((int)std::lround((girl.refinement() - 50) / 10.0), -5, 5);
}

long divorce_share() {
    const long owned = std::max(0L, (long)g_Game->gold().ival()) + g_Game->GetBankMoney();
    return std::clamp(owned * DIVORCE_PERCENT / 100, 0L, DIVORCE_MAX);
}

sGirl* cFamily::wife() const {
    if (m_Wife == 0) return nullptr;
    if (sGirl* girl = in_a_building(m_Wife)) return girl;
    if (sGirl* girl = in_the_dungeon(m_Wife)) return girl;
    return g_Game->GetPrison().find_by_id(m_Wife);
}

bool cFamily::propose(sGirl& girl) {
    if (!why_no_wedding(girl).empty()) return false;
    girl.m_ProposalWeek = this_week();
    if (!g_Dice.percent(yes_chance(girl))) return false;

    g_Game->gold().misc_debit(WEDDING_COST);
    g_Game->factions().change(EFaction::CHURCH, WEDDING_CHURCH, "your wedding");
    if (const int points = wedding_nobility(girl)) g_Game->factions().change(EFaction::NOBILITY, points, "your wedding");
    m_Wife = girl.GetID();
    m_WifeGirl = girl.shared_from_this();
    girl.gain_trait(traits::YOUR_WIFE);
    girl.pclove(WEDDING_LOVE);
    girl.happiness(WEDDING_HAPPINESS);
    girl.m_OnboardingWeeks = household::ONBOARDED;
    cBuilding* house = the_house();
    if (girl.m_Building != house) house->add_girl(girl.m_Building->remove_girl(&girl));
    make_favourite(girl);
    return true;
}

void cFamily::end_marriage(sGirl* girl, bool with_share, const std::string& what) {
    std::string text = what;
    if (const long share = with_share ? divorce_share() : 0; share > 0) {
        const long purse = std::clamp((long)g_Game->gold().ival(), 0L, share);
        g_Game->gold().misc_debit((double)purse);
        g_Game->WithdrawFromBank(share - purse);
        text += " She takes her share of your gold: " + std::to_string(share) + ".";
    }
    g_Game->factions().change(EFaction::CHURCH, DIVORCE_CHURCH, "the end of your marriage");
    g_Game->push_message(text + " Your favour with the church: " + std::to_string(DIVORCE_CHURCH) + ".", COLOR_WARNING);
    if (girl) {
        girl->lose_trait(traits::YOUR_WIFE, false);
        if (is_favourite(*girl)) {
            girl->m_AccLevel = m_RoomBefore;
            m_Favourite = 0;
        }
    }
    m_Wife = 0;
    m_WifeGirl = nullptr;
}

void cFamily::divorce() {
    sGirl* girl = wife();
    if (!girl) return;
    end_marriage(girl, true, "You and " + girl->FullName() + " are divorced.");
    girl->FullJobReset(JOB_RESTING);
    m_Leaving.push_back(girl->GetID());
}

void cFamily::check_wife() {
    if (m_Wife == 0) return;
    sGirl* girl = wife();
    if (girl) m_WifeGirl = girl->shared_from_this();
    const std::string name = m_WifeGirl ? m_WifeGirl->FullName() : "Your wife";

    if (girl && in_the_dungeon(m_Wife)) {
        end_marriage(girl, false, "You keep your wife " + name + " in your dungeon. The church ends the marriage.");
    } else if (girl && girl->is_slave()) {
        end_marriage(girl, false, "Your wife " + name + " is a slave. The church ends the marriage.");
    } else if (girl) {
        return;
    } else if (m_WifeGirl && m_WifeGirl->is_dead()) {
        g_Game->push_message("Your wife " + name + " is dead.", COLOR_WARNING);
        m_Wife = 0;
        m_WifeGirl = nullptr;
    } else if (ran_away(m_Wife)) {
        for (const auto& runaway : g_Game->GetRunaways()) if (runaway->GetID() == m_Wife) m_WifeGirl = runaway;
        const auto gone = m_WifeGirl;
        end_marriage(gone.get(), true, "Your wife " + gone->FullName() + " has run away from you.");
    } else {
        const auto gone = m_WifeGirl;
        end_marriage(gone.get(), false, "You have lost your wife" + (gone ? " " + name : std::string()) + ".");
    }
}

void cFamily::wife_week(sGirl& girl) {
    if (m_WifeWorks) {
        g_Game->factions().change(EFaction::CHURCH, WORKS_CHURCH, "your wife works for customers");
        girl.pclove(WORKS_LOVE);
        girl.happiness(WORKS_HAPPINESS);
        girl.AddMessage("You sent ${name}, your wife, to work for customers. Love " + std::to_string(WORKS_LOVE) +
                        ", and your favour with the church " + std::to_string(WORKS_CHURCH) + ".",
                        EImageBaseType::PROFILE, EVENT_WARNING);
    }
    if (const sGirl* other = favourite(); other && other != &girl) {
        girl.pclove(RIVAL_LOVE);
        girl.happiness(RIVAL_HAPPINESS);
        girl.AddMessage("${name}, your wife, sees " + other->FullName() + " in the best room of your house. Love " +
                        std::to_string(RIVAL_LOVE) + ", happiness " + std::to_string(RIVAL_HAPPINESS) + ".",
                        EImageBaseType::PROFILE, EVENT_WARNING);
    }
}

// ---- a slave leaves with honours ------------------------------------------------------------------------------------

std::string why_no_release(const sGirl& girl) {
    if (!girl.is_slave()) return "she is free";
    if (!girl.m_Building) return "she is your prisoner";
    if (g_Game->family().leaving(girl)) return "she is leaving you";
    if (girl.m_WeeksPast < SERVICE_WEEKS) return progress("she has served you for ", girl.m_WeeksPast, SERVICE_WEEKS, " weeks");
    return "";
}

bool cFamily::release(sGirl& girl, bool ask_her_to_stay) {
    if (!why_no_release(girl).empty()) return true;
    const bool stays = ask_her_to_stay && (girl.pclove() >= STAYS_FROM_LOVE || is_your_daughter(girl));
    if (!stays) m_Leaving.push_back(girl.GetID());      // so a fighter of the arena signs no contract now
    cGirls::FreeGirls({&girl}, false);
    if (!ask_her_to_stay) {
        g_Game->gold().misc_debit(FAREWELL_GOLD);
        g_Game->player().disposition(FAREWELL_DISPOSITION);
    }
    if (m_ExampleWeek < 0 || this_week() - m_ExampleWeek >= EXAMPLE_WEEKS) {
        m_ExampleWeek = this_week();
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& other) {
                if (other.is_dead() || !other.is_slave()) return;
                other.happiness(EXAMPLE_HAPPINESS);
                obedience::change(other, EXAMPLE_OBEDIENCE, "a slave set free for her service");
            });
        }
    }
    if (!stays) {
        if (is_favourite(girl)) m_Favourite = 0;
        girl.FullJobReset(JOB_RESTING);
    }
    return stays;
}

bool cFamily::leaving(const sGirl& girl) const {
    return std::find(m_Leaving.begin(), m_Leaving.end(), girl.GetID()) != m_Leaving.end();
}

void cFamily::move_out() {
    for (const std::uint64_t id : m_Leaving) {
        sGirl* girl = in_a_building(id);
        if (!girl) continue;
        g_Game->push_message(girl->FullName() + " has left you.", COLOR_NEUTRAL);
        g_Game->league().transfers().parted(*girl);
        g_Game->girl_pool().GiveGirl(girl->m_Building->remove_girl(girl));
    }
    m_Leaving.clear();
}

// ---- the week -------------------------------------------------------------------------------------------------------

void cFamily::begin_week() {
    check_wife();
    check_favourite();
    if (sGirl* girl = favourite()) best_room(*girl);
    const sGirl* married = wife();
    m_WifeWorks = married && (is_sex_job(married->m_DayJob) || is_sex_job(married->m_NightJob));
}

void cFamily::week_end() {
    check_wife();
    check_favourite();
    if (sGirl* girl = favourite()) {
        favourite_week(*girl);
        jealousy(*girl);
    }
    if (sGirl* girl = in_a_building(m_Wife)) wife_week(*girl);
    move_out();
}

// ---- the saved game -------------------------------------------------------------------------------------------------

void cFamily::reset() { *this = {}; }

void cFamily::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    m_Favourite = id_of(*el, "Favourite");
    m_RoomBefore = el->IntAttribute("RoomBefore", 0);
    m_Wife = id_of(*el, "Wife");
    m_ExampleWeek = el->IntAttribute("ExampleWeek", -1);
    for (auto* leaves = el->FirstChildElement("Leaves"); leaves; leaves = leaves->NextSiblingElement("Leaves")) {
        m_Leaving.push_back(id_of(*leaves, "Girl"));
    }
}

void cFamily::save(tinyxml2::XMLElement& el) const {
    if (m_Favourite != 0) {
        el.SetAttribute("Favourite", std::to_string(m_Favourite).c_str());
        el.SetAttribute("RoomBefore", m_RoomBefore);
    }
    if (m_Wife != 0) el.SetAttribute("Wife", std::to_string(m_Wife).c_str());
    if (m_ExampleWeek >= 0) el.SetAttribute("ExampleWeek", m_ExampleWeek);
    for (const std::uint64_t id : m_Leaving) PushNewElement(el, "Leaves").SetAttribute("Girl", std::to_string(id).c_str());
}
}
