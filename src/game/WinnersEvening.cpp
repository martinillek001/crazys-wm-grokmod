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

#include "WinnersEvening.h"
#include <algorithm>
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "events.h"

namespace evening {
namespace {
    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    template<class F> sGirl* find(F&& wanted) {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (auto* girl = building->girls().get_first_girl([&](const sGirl& one) { return !one.is_dead() && wanted(one); })) return girl;
        }
        return nullptr;
    }

    sGirl* winner() { return find([](const sGirl& girl) { return girl.m_Gladiator.EveningOffer; }); }

    /// The largest brothels first.
    std::vector<cBuilding*> brothels() {
        std::vector<cBuilding*> all;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::BROTHEL && building->num_girls() > 0) all.push_back(building.get());
        }
        std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->num_girls() > b->num_girls(); });
        if (all.size() > BROTHELS) all.resize(BROTHELS);
        return all;
    }

    bool wants_only_fights(const sGirl& girl) {
        const auto* fighter = g_Game->league().find(girl);
        return fighter && (fighter->Terms.OnlyFights || fighter->Terms.Wish == transfers::ONLY_FIGHTS || fighter->Terms.Second == transfers::ONLY_FIGHTS);
    }
}

void ask() {
    sGirl* girl = winner();
    if (!girl) return;
    if (is_your_daughter(*girl) || brothels().empty()) girl->m_Gladiator.EveningOffer = false;
    else g_Game->PushEvent(events::ARENA_EVENING);
}

std::string text() {
    const sGirl* girl = winner();
    if (!girl) return "";
    std::string text = girl->FullName() + " has won the big tournament, and the whole town wants to see her.\n\nShe can give an evening in a brothel of "
                       "yours this week. About " + std::to_string(guests_for(*girl)) + " rich guests come more, and each pays " +
                       std::to_string(SEAT) + " gold for a seat at her table. She tells them of the final "
                       "and goes home alone, and the rest of the night is up to the girls who work there. She becomes more famous, but she does not "
                       "fight in the league this week.";
    if (wants_only_fights(*girl)) text += " She wants only to fight, and she would not like it.";
    return text;
}

std::vector<std::string> options() {
    std::vector<std::string> all;
    if (!winner()) return all;
    for (const auto* brothel : brothels()) all.push_back("An evening in " + brothel->name());
    all.emplace_back("Let her rest");
    return all;
}

std::string answer(int option) {
    sGirl* girl = winner();
    if (!girl) return "";
    const auto houses = brothels();
    auto& her = girl->m_Gladiator;
    her.EveningOffer = false;
    if (option < 0 || option >= static_cast<int>(houses.size())) {
        girl->tiredness(REST_TIREDNESS);
        girl->happiness(REST_HAPPINESS);
        return girl->FullName() + " sleeps until noon for three days, and nobody disturbs her.";
    }
    her.EveningWeek = this_week();
    her.EveningAt = houses[option]->name();
    return "The criers tell the whole town that " + girl->FullName() + " is in " + her.EveningAt + " this week.";
}

bool tonight(const sGirl& girl) { return girl.m_Gladiator.EveningWeek == this_week() && !girl.m_Gladiator.EveningAt.empty(); }

int guests_for(const sGirl& girl) { return GUESTS + girl.fame() / FAME_PART; }

int guests(cBuilding& brothel, bool night) {
    if (!night || brothel.type() != BuildingType::BROTHEL) return 0;
    const sGirl* girl = find([&](const sGirl& one) { return tonight(one) && one.m_Gladiator.EveningAt == brothel.name(); });
    if (!girl) return 0;
    const int number = guests_for(*girl);
    brothel.m_Given.Admirers += number;
    brothel.m_Given.Winner = girl->FullName();
    brothel.AddMessage(std::to_string(number) + " rich guests came to see " + girl->FullName() + ", who won the big tournament. They paid " + std::to_string(SEAT * number) +
                       " gold for the seats at her table.", EVENT_GOODNEWS);
    return number;
}

void week() {
    sGirl* girl = find([](const sGirl& one) { return tonight(one); });
    if (!girl) return;
    const auto& all = g_Game->buildings().buildings();
    const auto brothel = std::find_if(all.begin(), all.end(), [&](const auto& one) { return one->name() == girl->m_Gladiator.EveningAt; });
    if (brothel == all.end()) return;
    std::string text = "She gave an evening in " + (*brothel)->name() + ". The guests wanted to hear of the final again and again";
    girl->tiredness(TIREDNESS);
    if (wants_only_fights(*girl)) {
        girl->happiness(HAPPINESS_ONLY_FIGHTS);
        text += ", and she would rather have fought it a second time.";
    } else {
        text += ", and she enjoyed it.";
    }
    girl->AddMessage(text, EImageBaseType::FORMAL, EVENT_GOODNEWS);
    (*brothel)->m_Finance.brothel_work(SEAT * guests_for(*girl));
    (*brothel)->change_fame(BROTHEL_FAME);
    girl->fame(FAME);
    g_Game->factions().change(factions::EFaction::NOBILITY, NOBILITY, "the evening of a winner");
}
}
