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
#include "Audience.h"
#include "cGold.h"
#include "cRival.h"
#include "Establishment.h"
#include "Factions.h"
#include "IGame.h"
#include "Patrons.h"
#include "Trophies.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/house/cHouse.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "images/sImageSpec.h"
#include "jobs/cJobManager.h"
#include "xml/util.h"

namespace feasts {
namespace {
    /// In the save.
    std::string key(const sInvitation& invitation) {
        switch (invitation.Guests) {
            case EGuests::CITY_HALL: return "city hall";
            case EGuests::CHURCH:    return "church";
            case EGuests::RIVAL:     return "rival " + invitation.Rival;
            default:                 return "nobility";
        }
    }

    sInvitation from_key(const std::string& key) {
        if (key == "city hall") return {EGuests::CITY_HALL, ""};
        if (key == "church") return {EGuests::CHURCH, ""};
        if (key.rfind("rival ", 0) == 0) return {EGuests::RIVAL, key.substr(6)};
        return {};
    }

    int now() { return (int)g_Game->get_weeks_played(); }

    std::string signed_text(int n) { return (n > 0 ? "+" : "") + std::to_string(n); }
}

std::string name(const sInvitation& invitation) {
    switch (invitation.Guests) {
        case EGuests::CITY_HALL: return "the city hall";
        case EGuests::CHURCH:    return "the poor of the church";
        case EGuests::RIVAL:     return invitation.Rival;
        default:                 return "the nobility";
    }
}

std::vector<sInvitation> everyone() {
    std::vector<sInvitation> all{{EGuests::NOBILITY, ""}, {EGuests::CITY_HALL, ""}, {EGuests::CHURCH, ""}};
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (!rival->is_defeated()) all.push_back({EGuests::RIVAL, rival->m_Name});
    }
    return all;
}

int cost(EGuests guests) { return guests == EGuests::CHURCH ? COST_CHURCH : COST; }

int cook_percent(EGuests guests) { return guests == EGuests::CHURCH ? COOK_PERCENT_CHURCH : COOK_PERCENT; }

std::string describe(const sInvitation& invitation, bool grand) {
    const std::string gold = "It costs " + std::to_string(cost(invitation.Guests) * (grand ? GRAND_COST : 1)) + " gold. ";
    switch (invitation.Guests) {
        case EGuests::CITY_HALL: return gold + "A good one wins you their favour.";
        case EGuests::CHURCH:    return gold + "A good one wins you the favour of the church. The cook matters most.";
        case EGuests::RIVAL:     return gold + "A good one makes them think better of you, and ends a war with a truce.";
        default:                 return gold + "A good one wins you their favour, and may bring a patron or a gift.";
    }
}

int favour(EGuests guests, int grade, bool grand) {
    // F to I. At grade B the favour of the city hall costs as much as with bribes
    static constexpr int POINTS[][8] = {
            {-5, -2, 1, 4, 6, 8, 10, 12},       // the nobility
            {-5, -2, 2, 6, 10, 12, 14, 16},     // the city hall
            {-3, 0, 3, 6, 9, 11, 13, 15},       // the church
            {-5, -2, 3, 8, 12, 15, 18, 20},     // a rival
    };
    const int points = POINTS[static_cast<int>(guests)][std::clamp(grade, 0, 7)];
    return grand ? static_cast<int>(std::lround(points * GRAND_PERCENT / 100.0)) : points;
}

bool cFeasts::may_come(const sInvitation& invitation, int in_weeks) const {
    if (invitation.Guests == EGuests::NOBILITY) return true;
    const auto last = m_LastWeeks.find(key(invitation));
    return last == m_LastWeeks.end() || now() + in_weeks - last->second >= PAUSE;
}

std::string cFeasts::why_not(const sInvitation& invitation) const {
    if (invitation.Guests == EGuests::RIVAL) {
        const cRival* rival = g_Game->rivals().rival_named(invitation.Rival);
        if (!rival || rival->is_defeated()) return invitation.Rival + " is gone.";
    }
    // the last week of the work is the week of the feast
    const int ready = WEEKS - 1 + (m_Weeks == 0 ? 0 : WEEKS - m_Weeks);
    const bool guests_before = m_Weeks > 0 && invitation == m_Guests && invitation.Guests != EGuests::NOBILITY;
    if (guests_before) return "The feast your hostesses prepare is for them already.";
    if (may_come(invitation, ready)) return "";
    return "They were your guests not long ago: once in " + std::to_string(PAUSE) + " weeks is enough.";
}

bool cFeasts::invite(const sInvitation& invitation) {
    if (!why_not(invitation).empty()) return false;
    (m_Weeks == 0 ? m_Guests : m_Later) = invitation;
    return true;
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

int cFeasts::extra() const {
    if (m_Guests.Guests == EGuests::CHURCH) return 0;
    const auto fighters = show::pair(m_Show);
    return trophies::quality() + (fighters ? fighters->quality() : 0);
}

void cFeasts::week(cBuilding& house) {
    m_LastGrade = -1;
    m_LastShow = false;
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
        const int cooking = cook_percent(m_Guests.Guests);
        work += (serving * (100 - cooking) + food * cooking) / 100 / 2;
        shift = {};
    }
    if (!worked) return;            // what is prepared keeps until somebody goes on with it
    if (m_Weeks < WEEKS) {
        ++m_Weeks;
        m_Work += work;
    }
    if (m_Weeks < WEEKS) return;

    const int gold = price();
    m_Unpaid = !g_Game->gold().afford(gold);
    if (m_Unpaid) {
        house.AddMessage("The feast for " + name(m_Guests) + " is ready, but you do not have the " + std::to_string(gold) +
                         " gold for it. Your hostesses wait.", EVENT_WARNING);
        return;
    }
    // instead of a rival who is gone, the nobility comes
    if (m_Guests.Guests == EGuests::RIVAL) {
        const cRival* rival = g_Game->rivals().rival_named(m_Guests.Rival);
        if (!rival || rival->is_defeated()) m_Guests = {};
    }
    g_Game->gold().misc_debit(gold);
    m_LastGrade = establishment::grade_of(quality() + extra());
    m_LastGuests = m_Guests;
    std::string result = hold(m_LastGrade);
    if (m_Guests.Guests != EGuests::CHURCH) {
        if (const auto fighters = show::pair(m_Show)) {
            result += show::fought(m_Show, *fighters, m_Guests.Guests == EGuests::NOBILITY);
            m_LastShow = true;
        }
    }
    house.AddMessage(result);
    m_Weeks = 0;
    m_Work = 0;
    m_LastWeeks[key(m_LastGuests)] = now();
    // the next one: for whom you chose, or for the nobility again
    m_Guests = m_Later;
    m_Later = {};
    if (!why_not(m_Guests).empty()) m_Guests = {};

    // the picture of the evening: the best hostess in her finery
    sGirl* best = nullptr;
    double best_performance = 0;
    house.girls().apply([&](sGirl& girl) {
        if (girl.is_dead() || (girl.m_DayJob != JOB_HOSTESS && girl.m_NightJob != JOB_HOSTESS)) return;
        girl.fame(m_LastGrade >= 3 ? (m_Grand ? 2 : 1) : 0);
        const double performance = girl.job_performance(JOB_HOSTESS);
        if (!best || performance > best_performance) {
            best = &girl;
            best_performance = performance;
        }
    });
    if (best) best->AddMessage(result, EImageBaseType::FORMAL, m_LastGrade >= 2 ? EVENT_GOODNEWS : EVENT_WARNING);
}

std::string cFeasts::hold(int grade) {
    const int points = favour(m_Guests.Guests, grade, m_Grand);
    std::string intro = std::string(m_Grand ? "You gave a grand feast for " : "You gave a feast for ") + name(m_Guests) +
                        (m_Grand ? " in your great hall" : " in your house");
    std::string who = "Your favour with " + name(m_Guests);
    const char* told[5] = {
            "The soup was cold, a tray went down a countess's back, and the guests fled before midnight.",
            "The guests were polite about it and left early.",
            "The guests were content.",
            "The guests stayed until dawn, and none of them left without a kind word.",
            "The nobility will talk about it for weeks."};
    std::string more;
    switch (m_Guests.Guests) {
        case EGuests::NOBILITY:
            m_LastFavour = g_Game->factions().change(factions::EFaction::NOBILITY, points, "your feasts");
            g_Game->patrons().feast(grade);
            g_Game->audiences().after_feast(grade, m_Grand);
            break;
        case EGuests::CITY_HALL:
            told[0] = "The soup was cold, a tray went down the mayor's back, and the councillors remembered other business.";
            told[4] = "The council was an hour late for its next session, and nobody minded.";
            m_LastFavour = g_Game->factions().change(factions::EFaction::CITY_HALL, points, "your feasts");
            break;
        case EGuests::CHURCH:
            intro = m_Grand ? "You fed the poor of the whole town in your great hall" : "You fed the poor of the parish in your house";
            who = "Your favour with the church";
            told[0] = "The soup was thin, the bread was old, and the priest saw it.";
            told[1] = "Most of them left hungry.";
            told[2] = "Everyone had enough to eat.";
            told[3] = "Everyone had enough to eat, and something to take home.";
            told[4] = "They sang on the way home, and the priest spoke of it on the temple steps.";
            m_LastFavour = g_Game->factions().change(factions::EFaction::CHURCH, points, "your feasts");
            break;
        case EGuests::RIVAL: {
            intro = std::string(m_Grand ? "You gave a grand dinner for " : "You gave a dinner for ") + m_Guests.Rival +
                    (m_Grand ? " in your great hall" : " in your house");
            who = "The attitude of " + m_Guests.Rival;
            told[0] = "The soup was cold, and your guests tasted each course as if it were poisoned.";
            told[1] = "Your guests were polite about it and left early.";
            told[2] = "Your guests ate well and said little.";
            told[3] = "Over the last bottle you all spoke as if there had never been a quarrel.";
            told[4] = "Your guests raised their glasses to you and kept your girls laughing until dawn.";
            auto& rivals = g_Game->rivals();
            cRival& rival = *rivals.rival_named(m_Guests.Rival);
            m_LastFavour = rival.m_Attitude.change(points, "your dinner");
            if (rival.at_war() && grade >= GOOD_GRADE && rivals.no_deals_weeks() == 0) {
                rivals.truce(rival);
                more = " You shook hands on a truce of " + std::to_string(diplomacy::TRUCE_WEEKS) + " weeks.";
            }
            break;
        }
    }
    return intro + " (grade " + establishment::grade_letter(grade) + ", " + std::to_string(price()) + " gold). " +
           told[std::clamp(grade - 1, 0, 4)] + " " + who + ": " + signed_text(m_LastFavour) + "." + more;
}

void cFeasts::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Weeks", m_Weeks);
    el.SetAttribute("Work", m_Work);
    if (m_Unpaid) el.SetAttribute("Unpaid", true);
    if (m_Grand) el.SetAttribute("Grand", true);
    if (m_Show != show::NOBODY) el.SetAttribute("Show", show::key(m_Show));
    if (m_LastGrade >= 0) {
        el.SetAttribute("LastGrade", m_LastGrade);
        el.SetAttribute("LastFavour", m_LastFavour);
        el.SetAttribute("LastGuests", key(m_LastGuests).c_str());
        if (m_LastShow) el.SetAttribute("LastShow", true);
    }
    if (m_Guests != sInvitation{}) el.SetAttribute("For", key(m_Guests).c_str());
    if (m_Later != sInvitation{}) el.SetAttribute("Later", key(m_Later).c_str());
    for (const auto& last : m_LastWeeks) {
        if (now() - last.second >= PAUSE) continue;
        auto& g = PushNewElement(el, "Guests");
        g.SetAttribute("Who", last.first.c_str());
        g.SetAttribute("Week", last.second);
    }
}

void cFeasts::load(const tinyxml2::XMLElement* el) {
    *this = {};
    if (!el) return;
    m_Weeks = std::clamp(el->IntAttribute("Weeks", 0), 0, WEEKS);
    m_Work = el->DoubleAttribute("Work", 0);
    m_Unpaid = el->BoolAttribute("Unpaid", false);
    m_Grand = el->BoolAttribute("Grand", false);
    m_Show = show::from_key(el->Attribute("Show"));
    m_LastShow = el->BoolAttribute("LastShow", false);
    m_LastGrade = el->IntAttribute("LastGrade", -1);
    m_LastFavour = el->IntAttribute("LastFavour", 0);
    auto guests = [](const tinyxml2::XMLElement& e, const char* attribute) {
        const char* value = e.Attribute(attribute);
        return std::string(value ? value : "");
    };
    m_LastGuests = from_key(guests(*el, "LastGuests"));
    m_Guests = from_key(guests(*el, "For"));
    m_Later = from_key(guests(*el, "Later"));
    for (const auto& g : IterateChildElements(*el, "Guests")) m_LastWeeks[guests(g, "Who")] = g.IntAttribute("Week", 0);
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
        const auto& guests = feasts->last_guests();
        const std::string whom = guests.Guests == EGuests::CHURCH ? "the church" : name(guests);
        text = std::string("Your feast last week, of grade ") + establishment::grade_letter(feasts->last_grade()) +
               (feasts->last_show() ? " and with a show fight" : "") +
               (points >= 0 ? ", won you " : ", cost you ") + std::to_string(std::abs(points)) +
               (std::abs(points) == 1 ? " point" : " points") + " of favour with " + whom + ".";
    }
    const int hostesses = house.num_girls_on_job(JOB_HOSTESS, false) + house.num_girls_on_job(JOB_HOSTESS, true);
    if (hostesses == 0) return text;
    const int left = std::max(1, WEEKS - feasts->weeks());
    text += std::string(text.empty() ? "" : " ") + "The next feast, for " + name(feasts->guests()) + ", is in " + std::to_string(left) +
            (left == 1 ? " week" : " weeks");
    if (feasts->weeks() > 0) {
        text += std::string(" and promises to be of grade ") + establishment::grade_letter(establishment::grade_of(feasts->quality() + feasts->extra()));
    }
    return text + ".";
}
}
