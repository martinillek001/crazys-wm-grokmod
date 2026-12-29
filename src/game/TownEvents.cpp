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
#include <cstdlib>
#include <cstring>
#include <string>
#include <tinyxml2.h>
#include "ArenaEvents.h"
#include "Audience.h"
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
            "captain", "street", "bridge", "taxes", "ball", "guest", "preacher", "priest", "works", "sermon", "duel"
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

bool visits(ETownEvent event) {
    return event == ETownEvent::BRIDGE || event == ETownEvent::WORKS || event == ETownEvent::GUEST || event == ETownEvent::PRIEST;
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
        case ETownEvent::SERMON:
            return tier(EFaction::CHURCH) <= ETier::NEUTRAL && arena_events::arena();
        case ETownEvent::DUEL:
            return tier(EFaction::NOBILITY) >= ETier::NEUTRAL && arena_events::duel_possible();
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

bool cTownEvents::prepare(ETownEvent event) {
    if (!fits(event)) return false;
    m_Other = event == ETownEvent::DUEL ? arena_events::find_opponent() : 0;
    if (event == ETownEvent::DUEL && !m_Other) return false;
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
        case ETownEvent::SERMON:
            m_Brothel = index_of(arena_events::arena());
            m_Gold = std::max(arena_events::GIFT, round_gold((long)arena_events::arena()->m_Finance.total_income() * arena_events::GIFT_PERCENT / 100));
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
        case ETownEvent::DUEL:
        case ETownEvent::NONE:
            break;
    }

    if (girl) m_Girl = girl->GetID();
    g_LogFile.info("factions", "Town event: ", town_event_key(event));
    return true;
}

const char* cTownEvents::script_event() const {
    switch (m_Pending) {
        case ETownEvent::CAPTAIN:  return events::TOWN_CAPTAIN;
        case ETownEvent::STREET:   return events::TOWN_STREET;
        case ETownEvent::BRIDGE:   return events::TOWN_BRIDGE;
        case ETownEvent::TAXES:    return events::TOWN_TAXES;
        case ETownEvent::WORKS:    return events::TOWN_WORKS;
        case ETownEvent::GUEST:    return events::TOWN_GUEST;
        case ETownEvent::PREACHER: return events::TOWN_PREACHER;
        case ETownEvent::BALL:     return events::GIRL_TOWN_BALL;
        case ETownEvent::PRIEST:   return events::GIRL_TOWN_PRIEST;
        case ETownEvent::SERMON:   return events::TOWN_SERMON;
        case ETownEvent::DUEL:     return events::TOWN_DUEL;
        case ETownEvent::NONE:     break;
    }
    return "";
}

bool cTownEvents::start(ETownEvent event) {
    if (!prepare(event)) return false;
    if (sGirl* about = girl()) about->TriggerEvent(script_event());
    else g_Game->PushEvent(script_event());
    return true;
}

bool cTownEvents::waits() const {
    if (!visits(m_Pending)) return false;
    if (m_Pending == ETownEvent::GUEST) return brothel() != nullptr;
    if (m_Pending != ETownEvent::PRIEST) return true;
    const sGirl* slave = girl();
    return slave && slave->is_slave() && !slave->is_dead();
}

void cTownEvents::building_sold(int index) {
    for (int* brothel : {&m_Brothel, &m_AwayBrothel}) {
        if (*brothel == index) *brothel = -1;
        else if (*brothel > index) --*brothel;
    }
}

std::string cTownEvents::visitor() const {
    switch (m_Pending) {
        case ETownEvent::BRIDGE: return "A councillor wants to talk to you";
        case ETownEvent::WORKS:  return "The mayor's secretary wants to talk to you";
        case ETownEvent::GUEST:  return "A lord complains about one of your guests";
        case ETownEvent::PRIEST: return "A priest wants to talk to you";
        default:                 return "";
    }
}

std::string cTownEvents::matter() const {
    switch (m_Pending) {
        case ETownEvent::BRIDGE: return "He asks for a gift for the old bridge";
        case ETownEvent::WORKS:  return "The town would like a new market hall";
        case ETownEvent::GUEST:  return "He was pushed on the stairs of " + (brothel() ? brothel()->name() : std::string("your brothel"));
        case ETownEvent::PRIEST: return "He is worried about " + (girl() ? girl()->FullName() : std::string("one of your slaves"));
        default:                 return "";
    }
}

std::string cTownEvents::refused() {
    struct sRefusal { EFaction Faction; int Points; const char* Reason; const char* Text; };
    auto refusal = [&]() -> sRefusal {
        switch (m_Pending) {
            case ETownEvent::BRIDGE:
                return {EFaction::CITY_HALL, BRIDGE_REFUSED, "no gift for the bridge", "The councillor left without a gift for the bridge."};
            case ETownEvent::WORKS:
                return {EFaction::CITY_HALL, WORKS_REFUSED, "no gold for the market hall", "The mayor's secretary took his plan for the market hall home."};
            case ETownEvent::GUEST:
                return {EFaction::NOBILITY, GUEST_REFUSED, "a lord's complaint ignored", "The lord got no answer to his complaint."};
            case ETownEvent::PRIEST:
                return {EFaction::CHURCH, PRIEST_REFUSED, "a priest sent away", "The priest left without the freedom of your slave."};
            default: return {EFaction::CHURCH, 0, "", ""};
        }
    }();
    m_Pending = ETownEvent::NONE;
    if (refusal.Points == 0) return "";
    const int points = g_Game->factions().change(refusal.Faction, g_Game->audiences().favour(refusal.Faction, refusal.Points), refusal.Reason);
    static constexpr const char* WHOSE[COUNT] = {"guard", "city hall", "nobility", "church"};
    return std::string(refusal.Text) + " Your favour with the " + WHOSE[static_cast<int>(refusal.Faction)] + ": " + std::to_string(points) + ".";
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
    const ETownEvent event = candidates[g_Dice % candidates.size()];
    if (!visits(event)) start(event);
    else if (prepare(event)) g_Game->audiences().comes(audience::EGuest::TOWN);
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
    m_AwayPercent = std::max(-100, std::min(100, percent));
    m_AwayReason = std::move(reason);
}

int cTownEvents::kept_away(const cBuilding& brothel) const {
    if (m_AwayPercent <= 0 || building_at(m_AwayBrothel) != &brothel) return 0;
    return m_AwayPercent;
}

int cTownEvents::crowd_percent(const cBuilding& arena) const {
    return building_at(m_AwayBrothel) == &arena ? -m_AwayPercent : 0;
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
    if (waits()) {
        el.SetAttribute("Pending", town_event_key(m_Pending));
        el.SetAttribute("Gold", m_Gold);
        el.SetAttribute("Brothel", m_Brothel);
        el.SetAttribute("Girl", std::to_string(m_Girl).c_str());
    }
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
    m_Pending = town_event_from_key(el->Attribute("Pending"));
    el->QueryIntAttribute("Gold", &m_Gold);
    el->QueryIntAttribute("Brothel", &m_Brothel);
    if (const char* girl = el->Attribute("Girl")) m_Girl = std::strtoull(girl, nullptr, 10);
    el->QueryIntAttribute("TaxFreeUntil", &m_TaxFreeUntil);
    el->QueryIntAttribute("LastWeek", &m_LastWeek);
    el->QueryIntAttribute("AwayBrothel", &m_AwayBrothel);
    el->QueryIntAttribute("AwayPercent", &m_AwayPercent);
    m_AwayPercent = std::max(-100, std::min(100, m_AwayPercent));
    if (const char* reason = el->Attribute("AwayReason")) m_AwayReason = reason;
}

}
