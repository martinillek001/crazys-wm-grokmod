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

#include "TheatreIncidents.h"
#include <algorithm>
#include <cstring>
#include <tinyxml2.h>
#include "xml/util.h"

namespace theatre::incidents {

namespace {
    const char* const KEYS[COUNT] = {"critic", "crystals", "admirer", "jealousy"};

    int clamp_int(int value, int low, int high) { return std::max(low, std::min(high, value)); }
}

const char* key(EIncident incident) {
    const int index = static_cast<int>(incident);
    return index >= 0 && index < COUNT ? KEYS[index] : "none";
}

EIncident from_key(const char* text) {
    if (!text) return EIncident::NONE;
    for (int i = 0; i < COUNT; ++i) {
        if (std::strcmp(text, KEYS[i]) == 0) return ALL[i];
    }
    return EIncident::NONE;
}

int critic_verdict(int grade, double rehearsed) {
    int verdict = grade >= RAVE_GRADE ? 2 : (grade >= FAIR_GRADE ? 1 : 0);
    if (rehearsed < RUSHED_BELOW) verdict = std::max(0, verdict - 1);
    return verdict;
}

int dinner_chance(int charisma, int refinement) {
    return clamp_int((charisma + refinement) / 2, 10, 90);
}

int taming_chance(int magic) {
    return clamp_int(20 + magic * 3 / 4, 20, 95);
}

int admirer_offer(int fame, int beauty) {
    const int gold = 50 + 3 * (std::max(0, fame) + std::max(0, beauty));
    return (gold + 5) / 10 * 10;
}

bool wants_the_lead(double her_performance, int her_fame, double lead_performance, int lead_fame) {
    return her_performance >= lead_performance + JEALOUSY_MARGIN || her_fame >= lead_fame + JEALOUSY_FAME;
}

// --- the log ---------------------------------------------------------------------------------------------------------

int cLog::week_of(EIncident incident) const {
    const int index = static_cast<int>(incident);
    return index >= 0 && index < COUNT ? m_Weeks[index] : -1000;
}

void cLog::came(EIncident incident, int week) {
    const int index = static_cast<int>(incident);
    if (index < 0 || index >= COUNT) return;
    m_Weeks[index] = week;
    if (incident != EIncident::CRITIC) m_LastWeek = week;
}

bool cLog::may_come(EIncident incident, int week) const {
    if (incident == EIncident::CRITIC) return true;
    return week - week_of(incident) >= REPEAT_WEEKS && week - m_LastWeek >= PAUSE_WEEKS;
}

void cLog::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("LastWeek", m_LastWeek);
    for (int i = 0; i < COUNT; ++i) {
        if (m_Weeks[i] <= -1000) continue;
        auto* item = el.GetDocument()->NewElement("Came");
        item->SetAttribute("Incident", KEYS[i]);
        item->SetAttribute("Week", m_Weeks[i]);
        el.InsertEndChild(item);
    }
}

void cLog::load(const tinyxml2::XMLElement* el) {
    *this = cLog{};
    if (!el) return;
    m_LastWeek = el->IntAttribute("LastWeek", -1000);
    for (const auto& item : IterateChildElements(*el, "Came")) {
        const int index = static_cast<int>(from_key(item.Attribute("Incident")));
        if (index >= 0) m_Weeks[index] = item.IntAttribute("Week", -1000);
    }
}

}
