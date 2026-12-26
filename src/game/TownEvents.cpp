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

#include "TownEvents.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <tinyxml2.h>
#include "IGame.h"
#include "Establishment.h"
#include "Factions.h"
#include "HouseSize.h"
#include "Moneylender.h"
#include "Patrons.h"
#include "cInventory.h"
#include "cRng.h"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "scripting/IScriptManager.h"
#include "CLog.h"

namespace factions {

namespace {
    constexpr const char* KEYS[TOWN_EVENT_COUNT] = {
            "captain", "street", "bridge", "taxes", "ball", "guest", "preacher", "priest", "works"
    };

    int current_week() { return g_Game ? (int)g_Game->get_weeks_played() : 0; }

    /// a sum of gold as the town names it, in tens
    int round_gold(long gold) { return (int)((gold + 5) / 10 * 10); }

    const std::vector<std::unique_ptr<cBuilding>>& player_buildings() { return g_Game->buildings().buildings(); }

    int index_of(const cBuilding* building) {
        const auto& all = player_buildings();
        for (int i = 0; i < (int)all.size(); ++i) {
            if (all[i].get() == building) return i;
        }
        return -1;
    }

    cBuilding* building_at(int index) {
        const auto& all = player_buildings();
        return index >= 0 && index < (int)all.size() ? all[index].get() : nullptr;
    }

    /// a girl of the player who works in one of his buildings
    template<class F>
    void each_girl(F&& f) {
        for (auto& building : player_buildings()) {
            building->girls().apply([&](sGirl& girl) {
                if (!girl.is_dead()) f(girl);
            });
        }
    }

    ETier tier(EFaction faction) { return g_Game->factions().tier(faction); }
}

const char* town_event_key(ETownEvent event) {
    const int i = static_cast<int>(event);
    return i >= 0 && i < TOWN_EVENT_COUNT ? KEYS[i] : "";
}

ETownEvent town_event_from_key(const char* key) {
    if (!key) return ETownEvent::NONE;
    for (int i = 0; i < TOWN_EVENT_COUNT; ++i) {
        if (std::strcmp(key, KEYS[i]) == 0) return static_cast<ETownEvent>(i);
    }
    return ETownEvent::NONE;
}

int ball_outcome(const sGirl& girl) {
    const int grade = establishment::grade_of(patrons::evening_performance(girl, patrons::EEvening::SHOW, false));
    if (grade >= patrons::OFFER_GRADE) return 2;
    if (grade < patrons::MIN_GRADE && girl.refinement() < patrons::FAUX_PAS_REFINEMENT) return 0;
    return 1;
}

// ---------------------------------------------------------------------------------------------------------------------

void cTownEvents::reset() {
    const bool enabled = m_Enabled;
    *this = cTownEvents{};
    m_Enabled = enabled;
}

cBuilding* cTownEvents::busiest_brothel() const {
    cBuilding* best = nullptr;
    for (auto& building : player_buildings()) {
        if (building->type() != BuildingType::BROTHEL) continue;
        if (!best || building->m_Finance.total_income() > best->m_Finance.total_income()) best = building.get();
    }
    return best;
}

sGirl* cTownEvents::belle() const {
    sGirl* best = nullptr;
    double best_value = 0;
    each_girl([&](sGirl& girl) {
        if (g_Game->patrons().contract_of(girl.GetID())) return;    // her patron takes her to the balls himself
        const double value = patrons::evening_performance(girl, patrons::EEvening::SHOW, true);
        if (!best || value > best_value) {
            best = &girl;
            best_value = value;
        }
    });
    return best;
}

sGirl* cTownEvents::unhappy_slave() const {
    sGirl* saddest = nullptr;
    each_girl([&](sGirl& girl) {
        if (!girl.is_slave() || girl.happiness() >= PRIEST_UNHAPPY) return;
        if (!saddest || girl.happiness() < saddest->happiness()) saddest = &girl;
    });
    return saddest;
}

bool cTownEvents::fits(ETownEvent event) const {
    switch (event) {
        case ETownEvent::CAPTAIN:
            return tier(EFaction::GUARD) >= ETier::NEUTRAL && g_Game->factions().guard_bribe() > 0 &&
                   g_Game->factions().guard_bribe() < BRIBE_PER_POINT * BRIBE_MAX_POINTS;
        case ETownEvent::STREET:
            return tier(EFaction::GUARD) <= ETier::HOSTILE && busiest_brothel();
        case ETownEvent::BRIDGE:
            return tier(EFaction::CITY_HALL) >= ETier::NEUTRAL;
        case ETownEvent::TAXES:
            return tier(EFaction::CITY_HALL) <= ETier::HOSTILE;
        case ETownEvent::BALL:
            return tier(EFaction::NOBILITY) >= ETier::FAVOURABLE && belle();
        case ETownEvent::GUEST:
            return tier(EFaction::NOBILITY) <= ETier::NEUTRAL && busiest_brothel();
        case ETownEvent::PREACHER:
            return tier(EFaction::CHURCH) <= ETier::HOSTILE && busiest_brothel();
        case ETownEvent::PRIEST:
            return tier(EFaction::CHURCH) >= ETier::NEUTRAL && unhappy_slave();
        case ETownEvent::WORKS:
            return tier(EFaction::CITY_HALL) >= ETier::NEUTRAL && tax_free_weeks() == 0 &&
                   g_Game->moneylender().average_profit() >= house_size::WORKS_MIN_PROFIT;
        case ETownEvent::NONE:
            break;
    }
    return false;
}

std::vector<ETownEvent> cTownEvents::fitting() const {
    std::vector<ETownEvent> result;
    for (int i = 0; i < TOWN_EVENT_COUNT; ++i) {
        const auto event = static_cast<ETownEvent>(i);
        if (fits(event)) result.push_back(event);
    }
    return result;
}

bool cTownEvents::start(ETownEvent event) {
    if (!fits(event)) return false;
    m_Pending = event;
    m_Gold = 0;
    m_Chance = 0;
    m_Brothel = -1;
    m_Girl = 0;
    m_Last = event;
    m_LastWeek = current_week();
    m_Weeks[static_cast<int>(event)] = m_LastWeek;

    sGirl* girl = nullptr;
    switch (event) {
        case ETownEvent::CAPTAIN:
            m_Gold = std::min(CAPTAIN_RAISE, BRIBE_PER_POINT * BRIBE_MAX_POINTS - g_Game->factions().guard_bribe());
            break;
        case ETownEvent::STREET: {
            cBuilding* brothel = busiest_brothel();
            m_Brothel = index_of(brothel);
            m_Gold = std::max(STREET_MIN_BRIBE,
                              round_gold((long)brothel->m_Finance.total_income() * STREET_BRIBE_PERCENT / 100));
            break;
        }
        case ETownEvent::TAXES:
            m_Gold = std::max(TAX_MIN_FINE, round_gold(g_Game->moneylender().average_profit() * TAX_FINE_PERCENT / 100));
            m_Chance = judge_bribe_chance(g_Game->factions().standing(EFaction::CITY_HALL));
            break;
        case ETownEvent::GUEST:
        case ETownEvent::PREACHER:
            m_Brothel = index_of(busiest_brothel());
            break;
        case ETownEvent::BALL: {
            girl = belle();
            if (!girl->has_item(BALL_GOWN) && !girl->has_item(ROYAL_GOWN)) {
                const sInventoryItem* gown = g_Game->inventory_manager().GetItem(BALL_GOWN);
                m_Gold = gown ? (int)gown->m_Cost : 0;
            }
            break;
        }
        case ETownEvent::PRIEST:
            girl = unhappy_slave();
            break;
        case ETownEvent::WORKS:
            m_Gold = (int)house_size::works_price();
            break;
        case ETownEvent::BRIDGE:
        case ETownEvent::NONE:
            break;
    }

    g_LogFile.info("factions", "Town event: ", town_event_key(event));
    switch (event) {
        case ETownEvent::CAPTAIN: g_Game->PushEvent(events::TOWN_CAPTAIN); break;
        case ETownEvent::STREET: g_Game->PushEvent(events::TOWN_STREET); break;
        case ETownEvent::BRIDGE: g_Game->PushEvent(events::TOWN_BRIDGE); break;
        case ETownEvent::TAXES: g_Game->PushEvent(events::TOWN_TAXES); break;
        case ETownEvent::WORKS: g_Game->PushEvent(events::TOWN_WORKS); break;
        case ETownEvent::GUEST: g_Game->PushEvent(events::TOWN_GUEST); break;
        case ETownEvent::PREACHER: g_Game->PushEvent(events::TOWN_PREACHER); break;
        case ETownEvent::BALL:
            m_Girl = girl->GetID();
            girl->TriggerEvent(events::GIRL_TOWN_BALL);
            break;
        case ETownEvent::PRIEST:
            m_Girl = girl->GetID();
            girl->TriggerEvent(events::GIRL_TOWN_PRIEST);
            break;
        case ETownEvent::NONE:
            break;
    }
    return true;
}

void cTownEvents::week_end() {
    m_AwayBrothel = -1;
    m_AwayPercent = 0;
    m_AwayReason.clear();
    m_Pending = ETownEvent::NONE;
    if (!m_Enabled) return;
    if (current_week() - m_LastWeek < TOWN_EVENT_PAUSE) return;
    // a patron who asks something of the player this week is enough for one week
    if (g_Game->patrons().pending().Kind != patrons::EPending::NONE) return;
    if (!g_Dice.percent(TOWN_EVENT_CHANCE)) return;
    auto candidates = fitting();
    // not the same one again within half a year
    candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](ETownEvent event) {
        return current_week() - week_of(event) < TOWN_EVENT_REPEAT;
    }), candidates.end());
    if (candidates.empty()) return;
    start(candidates[g_Dice % candidates.size()]);
}

int cTownEvents::week_of(ETownEvent event) const {
    const int i = static_cast<int>(event);
    return i >= 0 && i < TOWN_EVENT_COUNT ? m_Weeks[i] : -1000;
}

cBuilding* cTownEvents::brothel() const {
    return building_at(m_Brothel);
}

sGirl* cTownEvents::girl() const {
    if (m_Girl == 0) return nullptr;
    return g_Game->FindGirlByID(m_Girl).get();
}

void cTownEvents::keep_away(int percent, std::string reason) {
    if (!brothel()) return;
    m_AwayBrothel = m_Brothel;
    m_AwayPercent = std::max(0, std::min(100, percent));
    m_AwayReason = std::move(reason);
}

int cTownEvents::kept_away(const cBuilding& brothel) const {
    if (m_AwayPercent <= 0 || building_at(m_AwayBrothel) != &brothel) return 0;
    return m_AwayPercent;
}

void cTownEvents::free_of_profit_tax(int weeks) {
    m_TaxFreeUntil = current_week() + std::max(0, weeks);
}

int cTownEvents::tax_free_weeks() const {
    return std::max(0, m_TaxFreeUntil - current_week());
}

void cTownEvents::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Last", town_event_key(m_Last));
    for (int i = 0; i < TOWN_EVENT_COUNT; ++i) {
        if (m_Weeks[i] > -1000) {
            el.SetAttribute((std::string("Week-") + KEYS[i]).c_str(), m_Weeks[i]);
        }
    }
    el.SetAttribute("LastWeek", m_LastWeek);
    el.SetAttribute("AwayBrothel", m_AwayBrothel);
    el.SetAttribute("AwayPercent", m_AwayPercent);
    el.SetAttribute("AwayReason", m_AwayReason.c_str());
    if (m_TaxFreeUntil > 0) el.SetAttribute("TaxFreeUntil", m_TaxFreeUntil);
}

void cTownEvents::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    m_Last = town_event_from_key(el->Attribute("Last"));
    for (int i = 0; i < TOWN_EVENT_COUNT; ++i) {
        el->QueryIntAttribute((std::string("Week-") + KEYS[i]).c_str(), &m_Weeks[i]);
    }
    el->QueryIntAttribute("TaxFreeUntil", &m_TaxFreeUntil);
    el->QueryIntAttribute("LastWeek", &m_LastWeek);
    el->QueryIntAttribute("AwayBrothel", &m_AwayBrothel);
    el->QueryIntAttribute("AwayPercent", &m_AwayPercent);
    m_AwayPercent = std::max(0, std::min(100, m_AwayPercent));
    if (const char* reason = el->Attribute("AwayReason")) m_AwayReason = reason;
}

}
