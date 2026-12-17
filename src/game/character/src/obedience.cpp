/*
 * Copyright 2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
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

#include "character/obedience.h"
#include "character/sGirl.h"
#include "cRng.h"
#include "xml/util.h"
#include <algorithm>
#include <sstream>
#include <tinyxml2.h>

void sObedienceTracker::save(tinyxml2::XMLElement& parent) const {
    auto& el = PushNewElement(parent, "Obedience");
    el.SetAttribute("RefusedThisWeek", RefusedThisWeek);
    el.SetAttribute("RefusedLastWeek", RefusedLastWeek);
    el.SetAttribute("RefusedTwoWeeksAgo", RefusedTwoWeeksAgo);
    el.SetAttribute("WorkedThisWeek", WorkedThisWeek);
    el.SetAttribute("WorkedLastWeek", WorkedLastWeek);
    el.SetAttribute("AssignedThisWeek", AssignedThisWeek);
    el.SetAttribute("AssignedLastWeek", AssignedLastWeek);
    el.SetAttribute("Praised", Praised);
    el.SetAttribute("Rewarded", Rewarded);
    el.SetAttribute("Talked", Talked);
    el.SetAttribute("MatronChance", MatronChance);
}

void sObedienceTracker::load(const tinyxml2::XMLElement& parent) {
    *this = sObedienceTracker{};
    const auto* el = parent.FirstChildElement("Obedience");
    if(!el) return;     // saves from before the obedience rework
    RefusedThisWeek    = el->IntAttribute("RefusedThisWeek", 0);
    RefusedLastWeek    = el->IntAttribute("RefusedLastWeek", 0);
    RefusedTwoWeeksAgo = el->IntAttribute("RefusedTwoWeeksAgo", 0);
    WorkedThisWeek     = el->IntAttribute("WorkedThisWeek", 0);
    WorkedLastWeek     = el->IntAttribute("WorkedLastWeek", 0);
    AssignedThisWeek   = el->IntAttribute("AssignedThisWeek", 0);
    AssignedLastWeek   = el->IntAttribute("AssignedLastWeek", 0);
    Praised            = el->BoolAttribute("Praised", false);
    Rewarded           = el->BoolAttribute("Rewarded", false);
    Talked             = el->BoolAttribute("Talked", false);
    MatronChance       = el->IntAttribute("MatronChance", 0);
}

namespace obedience {
    int work_habit_gain(int obedience, cRng& rng) {
        if(obedience < HABIT_FULL_BELOW)  return 2;
        if(obedience < HABIT_ONE_BELOW)   return 1;
        if(obedience < HABIT_HALF_BELOW)  return rng.percent(50) ? 1 : 0;
        if(obedience < HABIT_FIFTH_BELOW) return rng.percent(20) ? 1 : 0;
        return 0;
    }

    void change(sGirl& girl, int amount, const std::string& reason) {
        if(amount == 0) return;
        girl.obedience(amount);
        girl.m_ObedienceTracker.Log.emplace_back(reason, amount);
    }

    void record_shift(sGirl& girl, bool refused, bool counts_as_work) {
        auto& t = girl.m_ObedienceTracker;
        if(refused) {
            ++t.RefusedThisWeek;
            ++t.AssignedThisWeek;
        } else if(counts_as_work) {
            ++t.WorkedThisWeek;
            ++t.AssignedThisWeek;
        }
    }

    void start_new_week(sGirl& girl) {
        auto& t = girl.m_ObedienceTracker;
        t.RefusedTwoWeeksAgo = t.RefusedLastWeek;
        t.RefusedLastWeek = t.RefusedThisWeek;
        t.RefusedThisWeek = 0;
        t.WorkedLastWeek = t.WorkedThisWeek;
        t.WorkedThisWeek = 0;
        t.AssignedLastWeek = t.AssignedThisWeek;
        t.AssignedThisWeek = 0;
        t.Praised = t.Rewarded = t.Talked = false;
        t.MatronChance = 0;
        t.Log.clear();
    }

    void update_weekly(sGirl& girl, cRng& rng) {
        auto& t = girl.m_ObedienceTracker;
        if(t.WorkedThisWeek > 0) {
            // use the base value, so that temporary boosts (matron, items) do not stop the habit from forming
            change(girl, work_habit_gain(girl.get_base_stat(STAT_OBEDIENCE), rng), "work habit");
        }
        // a matron keeps the girls in line; some of that sticks
        if(t.MatronChance > 0 && girl.get_base_stat(STAT_OBEDIENCE) < HABIT_FIFTH_BELOW && rng.percent(t.MatronChance)) {
            change(girl, 1, "matron");
        }

        std::string text = summary(t);
        if(!text.empty()) {
            girl.AddMessage(text, EImageBaseType::PROFILE, EVENT_SUMMARY);
        }
        start_new_week(girl);
    }

    std::string summary(const sObedienceTracker& tracker) {
        if(tracker.Log.empty()) return {};
        // merge entries with the same reason, keeping the order of first appearance
        std::vector<std::pair<std::string, int>> merged;
        int total = 0;
        for(auto& entry : tracker.Log) {
            total += entry.second;
            auto found = std::find_if(merged.begin(), merged.end(), [&](auto& m){ return m.first == entry.first; });
            if(found == merged.end()) {
                merged.push_back(entry);
            } else {
                found->second += entry.second;
            }
        }

        std::stringstream ss;
        auto signed_number = [&](int v) { if(v >= 0) ss << '+'; ss << v; };
        ss << "Obedience ";
        signed_number(total);
        ss << " this week (";
        bool first = true;
        for(auto& m : merged) {
            if(m.second == 0) continue;
            if(!first) ss << ", ";
            ss << m.first << ' ';
            signed_number(m.second);
            first = false;
        }
        ss << ").";
        return ss.str();
    }
}
