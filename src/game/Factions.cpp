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

#include "Factions.h"
#include "Establishment.h"
#include "Patrons.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <sstream>
#include <tinyxml2.h>
#include "xml/util.h"

namespace factions {

const char* name(EFaction faction) {
    switch (faction) {
        case EFaction::GUARD: return "The guard";
        case EFaction::CITY_HALL: return "The city hall";
        case EFaction::NOBILITY: return "The nobility";
        case EFaction::CHURCH: return "The church";
    }
    return "";
}

const char* short_name(EFaction faction) {
    switch (faction) {
        case EFaction::GUARD: return "Guard";
        case EFaction::CITY_HALL: return "City hall";
        case EFaction::NOBILITY: return "Nobility";
        case EFaction::CHURCH: return "Church";
    }
    return "";
}

bool faction_by_name(const std::string& name, EFaction& faction) {
    std::string key;
    for (char c : name) key += (char)std::tolower((unsigned char)c);
    if (key.rfind("the ", 0) == 0) key = key.substr(4);
    for (char& c : key) if (c == '_' || c == '-') c = ' ';
    for (EFaction candidate : ALL) {
        std::string label = short_name(candidate);
        for (char& c : label) c = (char)std::tolower((unsigned char)c);
        if (key == label) {
            faction = candidate;
            return true;
        }
    }
    return false;
}

ETier tier_of(int standing) {
    if (standing >= ALLY_FROM) return ETier::ALLY;
    if (standing >= FAVOURABLE_FROM) return ETier::FAVOURABLE;
    if (standing <= ENEMY_FROM) return ETier::ENEMY;
    if (standing <= HOSTILE_FROM) return ETier::HOSTILE;
    return ETier::NEUTRAL;
}

const char* tier_name(ETier tier) {
    switch (tier) {
        case ETier::ENEMY: return "an enemy";
        case ETier::HOSTILE: return "hostile";
        case ETier::NEUTRAL: return "neutral";
        case ETier::FAVOURABLE: return "favourable";
        case ETier::ALLY: return "an ally";
    }
    return "";
}

const char* tier_label(ETier tier) {
    switch (tier) {
        case ETier::ENEMY: return "Enemy";
        case ETier::HOSTILE: return "Hostile";
        case ETier::NEUTRAL: return "Neutral";
        case ETier::FAVOURABLE: return "Favourable";
        case ETier::ALLY: return "Ally";
    }
    return "";
}

std::string standing_text(int standing) {
    return std::string(tier_label(tier_of(standing))) + " " + (standing > 0 ? "+" : "") + std::to_string(standing);
}

namespace {
    constexpr int MIN_TENTHS = MIN_STANDING * 10;
    constexpr int MAX_TENTHS = MAX_STANDING * 10;
    int clamp_tenths(int tenths) { return std::max(MIN_TENTHS, std::min(MAX_TENTHS, tenths)); }
}

int drift_tenths(int tenths) {
    if (tenths == 0) return 0;
    // 5% of it, rounded down so that steady deeds reach their balance (3 points a week: 60), at least a tenth, so that
    // a small standing fades too
    const int amount = std::max(1, std::abs(tenths) * DRIFT_PERCENT / 100);
    return tenths > 0 ? -amount : amount;
}

int to_points(int tenths) {
    return tenths >= 0 ? (tenths + 5) / 10 : -((-tenths + 5) / 10);
}

int bribe_points(int gold) {
    return std::max(0, std::min(BRIBE_MAX_POINTS, gold / BRIBE_PER_POINT));
}

int raid_percent(int guard) {
    return 100 - std::max(MIN_STANDING, std::min(MAX_STANDING, guard)) / 2;
}

int licence_percent(int city_hall) {
    switch (tier_of(city_hall)) {
        case ETier::ALLY: return 75;
        case ETier::ENEMY: return 125;
        default: return 100;
    }
}

int suspicion_fade_percent(int city_hall) {
    return SUSPICION_FADE_PERCENT + std::max(0, std::min(MAX_STANDING, city_hall)) / CITY_HALL_FADE_DIVISOR;
}

int judge_bribe_chance(int city_hall) {
    return std::max(5, std::min(95, 50 + city_hall / 2));
}

int donation_points(int gold) {
    if (gold >= 500) return 10;
    if (gold >= 200) return 5;
    if (gold >= 50) return 2;
    return 0;
}

int sermon_percent(int church) {
    switch (tier_of(church)) {
        case ETier::HOSTILE: return 10;
        case ETier::ENEMY: return 20;
        default: return 0;
    }
}

int blessing_disease_percent(int church) {
    return tier_of(church) == ETier::ALLY ? 75 : 100;
}

bool church_hides_runaways(int church) {
    return tier_of(church) == ETier::ENEMY;
}

bool church_returns_runaways(int church) {
    return tier_of(church) == ETier::ALLY;
}

int street_crime_tenths(int suspicion) {
    if (suspicion <= 0) return 0;
    return -((suspicion * 10 + SUSPICION_SHARE / 2) / SUSPICION_SHARE);
}

bool street_crime(const std::string& source) {
    static const std::set<std::string> crimes = {
            "your rackets", "extortion", "petty theft", "grand theft", "heist", "storming a brothel", "collecting debts",
            "taking a debtor's daughter", "attacking a preacher",
    };
    return crimes.count(source) > 0;
}

// ---------------------------------------------------------------------------------------------------------------------

void cFactions::reset(int disposition) {
    for (auto& standing : m_Standing) standing = sStanding{};
    at(EFaction::CHURCH).Value = clamp_tenths(disposition / 2 * 10);
    at(EFaction::CHURCH).WeekStart = at(EFaction::CHURCH).Value;
    m_GuardBribe = 0;
    m_RaidWarned = false;
    m_ChurchVisits = 0;
    m_Events.Clear();
}

int cFactions::church_visit_points() {
    const int points = std::min(CHURCH_VISIT_MAX_POINTS, m_ChurchVisits / CHURCH_VISITS_PER_POINT);
    m_ChurchVisits = 0;
    return points;
}

int cFactions::standing(EFaction faction) const {
    return to_points(at(faction).Value);
}

int cFactions::tenths(EFaction faction) const {
    return at(faction).Value;
}

ETier cFactions::tier(EFaction faction) const {
    return tier_of(standing(faction));
}

int cFactions::change(EFaction faction, int amount, const std::string& reason) {
    return to_points(change_tenths(faction, amount * 10, reason));
}

int cFactions::change_tenths(EFaction faction, int tenths, const std::string& reason) {
    sStanding& s = at(faction);
    const int before = s.Value;
    s.Value = clamp_tenths(s.Value + tenths);
    const int real = s.Value - before;
    if (real != 0) {
        if (s.Log.empty()) s.Log.emplace_front();
        s.Log.front()[reason] += real;
    }
    return real;
}

int cFactions::trend(EFaction faction) const {
    const sStanding& s = at(faction);
    return to_points(s.Value) - to_points(s.Past.empty() ? s.WeekStart : s.Past.back());
}

std::vector<std::pair<std::string, int>> cFactions::reasons(EFaction faction, int count) const {
    std::map<std::string, int> total;
    for (const auto& week : at(faction).Log) {
        for (const auto& entry : week) total[entry.first] += entry.second;
    }
    std::vector<std::pair<std::string, int>> list;
    for (const auto& entry : total) {
        const int points = to_points(entry.second);
        if (points != 0) list.emplace_back(entry.first, points);
    }
    std::stable_sort(list.begin(), list.end(),
                     [](const auto& a, const auto& b) { return std::abs(a.second) > std::abs(b.second); });
    if ((int)list.size() > count) list.resize(std::max(0, count));
    return list;
}

namespace {
    std::string signed_text(int value) {
        return (value > 0 ? "+" : "") + std::to_string(value);
    }

    std::string list_of(const std::vector<std::pair<std::string, int>>& reasons) {
        std::string text;
        for (std::size_t i = 0; i < reasons.size(); ++i) {
            if (i > 0) text += i + 1 == reasons.size() ? " and " : ", ";
            text += reasons[i].first + " " + signed_text(reasons[i].second);
        }
        return text;
    }
}

std::string cFactions::effects(EFaction faction) const {
    const int value = standing(faction);
    const ETier t = tier_of(value);
    std::stringstream ss;
    switch (faction) {
        case EFaction::GUARD: {
            const int percent = raid_percent(value);
            if (percent < 100) ss << "Raids come " << 100 - percent << "% less often.";
            else if (percent > 100) ss << "Raids come " << percent - 100 << "% more often.";
            else ss << "Raids come as often as the suspicion says.";
            if (t == ETier::ALLY) ss << " The captain warns you a week before a raid.";
            if (t == ETier::ENEMY) {
                ss << " A raid arrests a gang on a criminal mission from suspicion " << ENEMY_GANG_ARREST_LEVEL << " on.";
            }
            ss << " Bribes to the captain and girls in the city guard raise it; crimes in town lower it.";
            break;
        }
        case EFaction::CITY_HALL: {
            const int percent = licence_percent(value);
            if (percent != 100) ss << "Brothel licences cost " << percent << "% of their price. ";
            if (t == ETier::HOSTILE || t == ETier::ENEMY) ss << "It will not license a noble salon. ";
            ss << "A bribed judge looks away with a " << judge_bribe_chance(value) << "% chance.";
            const int fade = suspicion_fade_percent(value);
            if (fade > SUSPICION_FADE_PERCENT) {
                ss << " Its officials bury the complaints against you: the suspicion falls by " << fade
                   << "% a week instead of " << SUSPICION_FADE_PERCENT << "%.";
            }
            if (t == ETier::ALLY) ss << " Rivals cannot set the guard on you.";
            ss << " Bribes to the officials raise it; a sentence of the court lowers it.";
            break;
        }
        case EFaction::NOBILITY: {
            const int patrons = patrons::max_patrons(value);
            if (patrons == 0) ss << "No noble patron comes to your houses. ";
            else ss << "Up to " << patrons << (patrons == 1 ? " noble patron" : " noble patrons")
                    << " may keep a girl of your townhouses and salons. ";
            const int rich = establishment::nobility_shift(value);
            if (rich > 0) ss << "Nobles come as guests: " << rich << " points more rich customers in your brothels. ";
            else if (rich < 0) ss << "Nobles avoid your brothels: " << -rich << " points fewer rich customers. ";
            ss << "Good plays in your theatre, content patrons and your girls' success at court raise it; a scandal with a patron's girl, a "
                  "patron you drove away and a faux pas at court lower it.";
            break;
        }
        case EFaction::CHURCH: {
            const int sermon = sermon_percent(value);
            if (sermon > 0) ss << "The priests preach against your brothels: " << sermon << "% of the middle class stay away. ";
            if (church_hides_runaways(value)) ss << "The temple hides your runaways from your gangs. ";
            if (blessing_disease_percent(value) < 100) {
                ss << "The priests bless your house: your girls catch a quarter fewer diseases from the customers. ";
            }
            if (church_returns_runaways(value)) ss << "They talk your runaways into coming back. ";
            ss << "Donations to the temple, freeing slaves and your girls' visits to church raise it; cruelty in your "
                  "dungeon lowers it.";
            break;
        }
    }
    return ss.str();
}

std::string cFactions::explain(EFaction faction) const {
    const int value = standing(faction);
    std::stringstream ss;
    ss << name(faction) << " is " << tier_name(tier_of(value)) << " to you: " << signed_text(value) << " of 100.";
    const int moved = trend(faction);
    const auto why = reasons(faction, 3);
    if (moved != 0 || !why.empty()) {
        ss << " Over the last " << REASON_WEEKS << " weeks: " << signed_text(moved);
        if (!why.empty()) ss << ", from " << list_of(why);
        ss << ".";
    }
    ss << " It drifts back toward 0 by " << DRIFT_PERCENT << "% a week. " << effects(faction);
    return ss.str();
}

void cFactions::week_end() {
    for (EFaction faction : ALL) {
        sStanding& s = at(faction);
        // the standing the week began with fades; what happened this week counts in full until next week
        const int before_drift = s.Value;
        s.Value = clamp_tenths(s.Value + drift_tenths(s.WeekStart));
        const int moved = to_points(s.Value) - to_points(before_drift);
        const int value = to_points(s.Value);
        const int delta = value - to_points(s.WeekStart);
        const ETier before = tier_of(to_points(s.WeekStart));
        const ETier after = tier_of(value);
        std::vector<std::pair<std::string, int>> week;
        if (!s.Log.empty()) {
            for (const auto& entry : s.Log.front()) {
                const int points = to_points(entry.second);
                if (points != 0) week.emplace_back(entry.first, points);
            }
        }
        if (!week.empty() || before != after) {
            std::stable_sort(week.begin(), week.end(),
                             [](const auto& a, const auto& b) { return std::abs(a.second) > std::abs(b.second); });
            std::stringstream ss;
            if (before != after) {
                ss << name(faction) << " is now " << tier_name(after) << " to you (" << signed_text(value) << ").";
            } else {
                ss << name(faction) << ": " << signed_text(value) << ", " << tier_name(after) << " ("
                   << signed_text(delta) << " this week).";
            }
            if (!week.empty()) {
                std::string text = list_of(week);
                text[0] = (char)std::toupper((unsigned char)text[0]);
                ss << " " << text << ".";
            }
            if (moved != 0) ss << " Time " << signed_text(moved) << ".";
            EEventType type = EVENT_SUMMARY;
            if (after > before) type = EVENT_GOODNEWS;
            else if (after < before) type = after == ETier::ENEMY ? EVENT_DANGER : EVENT_WARNING;
            m_Events.AddMessage(ss.str(), type);
        }
        s.Past.push_front(s.Value);
        while ((int)s.Past.size() > REASON_WEEKS) s.Past.pop_back();
        s.Log.emplace_front();
        while ((int)s.Log.size() > REASON_WEEKS) s.Log.pop_back();
        s.WeekStart = s.Value;
    }
}

void cFactions::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("GuardBribe", m_GuardBribe);
    el.SetAttribute("RaidWarned", m_RaidWarned);
    m_Events.save(el);
    for (EFaction faction : ALL) {
        const sStanding& s = at(faction);
        auto& node = PushNewElement(el, "Faction");
        node.SetAttribute("Name", short_name(faction));
        node.SetAttribute("Tenths", s.Value);
        node.SetAttribute("WeekStart", s.WeekStart);
        std::string past;
        for (int value : s.Past) past += (past.empty() ? "" : " ") + std::to_string(value);
        node.SetAttribute("Past", past.c_str());
        for (const auto& week : s.Log) {
            auto& w = PushNewElement(node, "Week");
            for (const auto& entry : week) {
                auto& reason = PushNewElement(w, "Reason");
                reason.SetAttribute("Text", entry.first.c_str());
                reason.SetAttribute("Amount", entry.second);
            }
        }
    }
}

void cFactions::load(const tinyxml2::XMLElement* el, int disposition) {
    reset(disposition);
    if (!el) return;
    m_Events.load(*el);
    el->QueryIntAttribute("GuardBribe", &m_GuardBribe);
    if (m_GuardBribe < 0) m_GuardBribe = 0;
    el->QueryBoolAttribute("RaidWarned", &m_RaidWarned);
    for (auto* node = el->FirstChildElement("Faction"); node; node = node->NextSiblingElement("Faction")) {
        const char* label = node->Attribute("Name");
        if (!label) continue;
        for (EFaction faction : ALL) {
            if (std::string(label) != short_name(faction)) continue;
            sStanding& s = at(faction);
            s = sStanding{};
            s.Value = clamp_tenths(node->IntAttribute("Tenths", 0));
            s.WeekStart = clamp_tenths(node->IntAttribute("WeekStart", s.Value));
            if (const char* past = node->Attribute("Past")) {
                std::stringstream ss(past);
                int value;
                while (ss >> value) s.Past.push_back(value);
            }
            for (auto* w = node->FirstChildElement("Week"); w; w = w->NextSiblingElement("Week")) {
                std::map<std::string, int> week;
                for (auto* r = w->FirstChildElement("Reason"); r; r = r->NextSiblingElement("Reason")) {
                    const char* text = r->Attribute("Text");
                    if (text) week[text] += r->IntAttribute("Amount", 0);
                }
                s.Log.push_back(std::move(week));
            }
        }
    }
}

}
