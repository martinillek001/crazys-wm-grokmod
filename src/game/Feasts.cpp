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

#include "Feasts.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <tinyxml2.h>
#include "cGold.h"
#include "Establishment.h"
#include "Factions.h"
#include "IGame.h"
#include "Patrons.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/house/cHouse.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "images/sImageSpec.h"
#include "jobs/cJobManager.h"

namespace feasts {
int favour(int grade) {
    static constexpr int POINTS[] = {-5, -2, 1, 4, 6, 8, 10, 12};     // F to I
    return POINTS[std::clamp(grade, 0, 7)];
}

void cFeasts::hostess(double performance, bool night) {
    m_Shifts[night].Hostesses.push_back(std::max(0.0, performance));
}

void cFeasts::cook(double performance, bool night) {
    m_Shifts[night].Cook = std::max(m_Shifts[night].Cook, performance);
}

int cFeasts::quality() const {
    return m_Weeks == 0 ? 0 : static_cast<int>(std::lround(m_Work / m_Weeks));
}

void cFeasts::week(cBuilding& house) {
    m_LastGrade = -1;
    m_LastFavour = 0;
    // the week's work: the three best hostesses of each shift, and the cook. With all three, the best one is your
    // companion: she leads the evening and counts twice
    double work = 0;
    bool worked = false;
    for (auto& shift : m_Shifts) {
        auto& hostesses = shift.Hostesses;
        worked |= !hostesses.empty();
        std::sort(hostesses.begin(), hostesses.end(), std::greater<>());
        if (hostesses.size() > HOSTESSES) hostesses.resize(HOSTESSES);
        double serving = std::accumulate(hostesses.begin(), hostesses.end(), 0.0);
        if (hostesses.size() == HOSTESSES) serving = (serving + hostesses.front()) / (HOSTESSES + 1);
        else serving /= HOSTESSES;
        const double food = std::max<double>(INN_FOOD, shift.Cook);
        work += (serving * (100 - COOK_PERCENT) + food * COOK_PERCENT) / 100 / 2;
        shift = {};
    }
    if (!worked) return;            // what is prepared keeps until somebody goes on with it
    if (m_Weeks < WEEKS) {
        ++m_Weeks;
        m_Work += work;
    }
    if (m_Weeks < WEEKS) return;

    m_Unpaid = !g_Game->gold().afford(COST);
    if (m_Unpaid) {
        house.AddMessage("The feast for the nobility is ready, but you do not have the " + std::to_string(COST) +
                         " gold for it. Your hostesses wait.", EVENT_WARNING);
        return;
    }
    g_Game->gold().misc_debit(COST);
    m_LastGrade = establishment::grade_of(quality());
    m_LastFavour = g_Game->factions().change(factions::EFaction::NOBILITY, favour(m_LastGrade), "your feasts");
    g_Game->patrons().feast(m_LastGrade);
    m_Weeks = 0;
    m_Work = 0;

    const char* told = m_LastGrade >= 5 ? "The nobility will talk about it for weeks."
                     : m_LastGrade >= 4 ? "The guests stayed until dawn, and none of them left without a kind word."
                     : m_LastGrade >= 3 ? "The guests were content."
                     : m_LastGrade >= 2 ? "The guests were polite about it and left early."
                                        : "The soup was cold, a tray went down a countess's back, and the guests fled before midnight.";
    const std::string result = std::string("You gave a feast for the nobility in your house (grade ") +
                               establishment::grade_letter(m_LastGrade) + ", " + std::to_string(COST) + " gold). " + told +
                               " Your favour with the nobility: " + (m_LastFavour > 0 ? "+" : "") +
                               std::to_string(m_LastFavour) + ".";
    house.AddMessage(result);
    // the picture of the evening: the best hostess in her finery
    sGirl* best = nullptr;
    double best_performance = 0;
    house.girls().apply([&](sGirl& girl) {
        if (girl.is_dead() || (girl.m_DayJob != JOB_HOSTESS && girl.m_NightJob != JOB_HOSTESS)) return;
        girl.fame(m_LastGrade >= 3 ? 1 : 0);
        const double performance = girl.job_performance(JOB_HOSTESS);
        if (!best || performance > best_performance) {
            best = &girl;
            best_performance = performance;
        }
    });
    if (best) best->AddMessage(result, EImageBaseType::FORMAL, m_LastGrade >= 2 ? EVENT_GOODNEWS : EVENT_WARNING);
}

void cFeasts::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Weeks", m_Weeks);
    el.SetAttribute("Work", m_Work);
    if (m_Unpaid) el.SetAttribute("Unpaid", true);
    if (m_LastGrade >= 0) {
        el.SetAttribute("LastGrade", m_LastGrade);
        el.SetAttribute("LastFavour", m_LastFavour);
    }
}

void cFeasts::load(const tinyxml2::XMLElement* el) {
    *this = {};
    if (!el) return;
    m_Weeks = std::clamp(el->IntAttribute("Weeks", 0), 0, WEEKS);
    m_Work = el->DoubleAttribute("Work", 0);
    m_Unpaid = el->BoolAttribute("Unpaid", false);
    m_LastGrade = el->IntAttribute("LastGrade", -1);
    m_LastFavour = el->IntAttribute("LastFavour", 0);
}

cFeasts* of(cBuilding& building) {
    auto* house = dynamic_cast<sHouse*>(&building);
    return house ? &house->feasts() : nullptr;
}

const cFeasts* of(const cBuilding& building) {
    const auto* house = dynamic_cast<const sHouse*>(&building);
    return house ? &house->feasts() : nullptr;
}

void week() {
    for (const auto& building : g_Game->buildings().buildings()) {
        if (auto* feasts = of(*building)) feasts->week(*building);
    }
}

std::string text(const cBuilding& house) {
    const auto* feasts = of(house);
    if (!feasts) return "";
    std::string text;
    if (feasts->last_grade() >= 0) {
        const int points = feasts->last_favour();
        text = std::string("Your feast last week, of grade ") + establishment::grade_letter(feasts->last_grade()) +
               (points >= 0 ? ", won you " : ", cost you ") + std::to_string(std::abs(points)) +
               (std::abs(points) == 1 ? " point" : " points") + " of favour with the nobility.";
    }
    const int hostesses = house.num_girls_on_job(JOB_HOSTESS, false) + house.num_girls_on_job(JOB_HOSTESS, true);
    if (hostesses == 0) return text;
    const int left = std::max(1, WEEKS - feasts->weeks());
    text += (text.empty() ? "" : " ") + std::string("The next feast for the nobility is in ") + std::to_string(left) +
            (left == 1 ? " week" : " weeks");
    if (feasts->weeks() > 0) {
        text += std::string(" and promises to be of grade ") + establishment::grade_letter(establishment::grade_of(feasts->quality()));
    }
    return text + ".";
}
}
