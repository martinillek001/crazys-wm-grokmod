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


#include "Household.h"
#include <algorithm>
#include <functional>
#include <iterator>
#include <tinyxml2.h>
#include "CLog.h"
#include "Family.h"
#include "cGirls.h"
#include "IGame.h"
#include "Residence.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/house/Onboarding.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"

namespace household {
namespace {
    constexpr const char* STAYS = "house";      // instead of a lot: they stay in the house after the onboarding

    /// what the onboarding teaches (Training.cpp)
    constexpr SKILLS BASICS[] = {SKILL_NORMALSEX, SKILL_ANAL, SKILL_BDSM, SKILL_BEASTIALITY, SKILL_FOOTJOB, SKILL_HANDJOB,
                                 SKILL_LESBIAN, SKILL_TITTYSEX, SKILL_ORALSEX, SKILL_GROUP, SKILL_PERFORMANCE, SKILL_STRIP};

    /// The jobs she has, and those auto rest gives her back next week.
    std::vector<JOBS> jobs_of(const sGirl& girl) {
        std::vector<JOBS> jobs{girl.m_DayJob, girl.m_NightJob};
        if (girl.m_AutoRestDayJob != JOB_UNSET) jobs.push_back(girl.m_AutoRestDayJob);
        if (girl.m_AutoRestNightJob != JOB_UNSET) jobs.push_back(girl.m_AutoRestNightJob);
        return jobs;
    }

    bool has_job(const sGirl& girl, JOBS job) {
        const auto jobs = jobs_of(girl);
        return std::find(jobs.begin(), jobs.end(), job) != jobs.end();
    }

    void take_job(sGirl& girl, JOBS job) {
        if (girl.m_DayJob == job) girl.m_DayJob = JOB_RESTING;
        if (girl.m_NightJob == job) girl.m_NightJob = JOB_RESTING;
        if (girl.m_AutoRestDayJob == job) girl.m_AutoRestDayJob = JOB_UNSET;
        if (girl.m_AutoRestNightJob == job) girl.m_AutoRestNightJob = JOB_UNSET;
    }

    /// The performance of a week: a shift without her counts as nothing.
    double week_performance(const double (&shifts)[2]) {
        return (std::max(0.0, shifts[0]) + std::max(0.0, shifts[1])) / 2;
    }

    std::string list(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) text += i + 1 == names.size() ? " and " : ", ";
            text += names[i];
        }
        return text;
    }

    int skill_limit(const sGirl& girl, SKILLS skill, int limit) {
        return std::min(limit, g_Game->get_skill_cap(skill, girl));
    }
}

// ---- the onboarding -------------------------------------------------------------------------------------------------

bool can_learn(const sGirl& girl) {
    return std::any_of(std::begin(BASICS), std::end(BASICS), [&](SKILLS skill) {
        return girl.is_sex_type_allowed(skill) && girl.get_skill(skill) < skill_limit(girl, skill, onboarding::SKILL_CAP);
    });
}

bool needs_onboarding(const sGirl& girl) {
    if (is_your_daughter(girl) || girl.m_OnboardingWeeks != 0 || !can_learn(girl)) return false;
    return girl.obedience() < ONBOARDING_OBEDIENCE || cGirls::GetAverageOfSexSkills(girl) < onboarding::SKILL_CAP;
}

// ---- the positions --------------------------------------------------------------------------------------------------

EPosition position_of(JOBS job) {
    switch (job) {
        case JOB_HEADGIRL: return EPosition::HOUSEKEEPER;
        case JOB_MISTRESS: return EPosition::TEACHER;
        case JOB_HOSTESS:  return EPosition::COMPANION;
        case JOB_SCRIBE:   return EPosition::SCRIBE;
        case JOB_BODYGUARD: return EPosition::BODYGUARD;
        default:           return EPosition::NONE;
    }
}

namespace {
    std::vector<EPosition> positions_of(const cBuilding& house, const std::function<bool(const sGirl&)>& counts) {
        std::vector<EPosition> taken;
        house.girls().visit([&](const sGirl& girl) {
            if (girl.is_dead() || !counts(girl)) return;
            for (JOBS job : jobs_of(girl)) {
                const EPosition position = position_of(job);
                if (position == EPosition::NONE) continue;
                if (std::find(taken.begin(), taken.end(), position) == taken.end()) taken.push_back(position);
            }
        });
        return taken;
    }
}

std::vector<EPosition> positions(const cBuilding& house, const sGirl* without) {
    return positions_of(house, [without](const sGirl& girl) { return &girl != without; });
}

std::vector<EPosition> positions_beside_wife(const cBuilding& house, const sGirl* without) {
    return positions_of(house, [without](const sGirl& girl) { return &girl != without && !family::is_wife(girl); });
}

std::string why_not(const sGirl& girl, JOBS job) {
    const EPosition position = position_of(job);
    if (position == EPosition::NONE || !girl.m_Building || girl.m_Building->type() != BuildingType::HOUSE) return "";
    auto among = [position](const std::vector<EPosition>& taken) {
        return std::find(taken.begin(), taken.end(), position) != taken.end();
    };
    // the hostesses hold one position together
    if (position != EPosition::COMPANION && among(positions(*girl.m_Building, &girl))) {
        return position == EPosition::HOUSEKEEPER ? "There can be only one Head Girl!"
             : position == EPosition::TEACHER ? "There can be only one Mistress in your house."
             : position == EPosition::SCRIBE ? "There can be only one Scribe."
                                             : "There can be only one Bodyguard.";
    }
    if (family::is_wife(girl)) return "";
    const auto taken = positions_beside_wife(*girl.m_Building, &girl);
    if (!among(taken) && (int)taken.size() >= residence::positions(*girl.m_Building)) {
        return "Your house has room for three positions, a residence for four.";
    }
    return "";
}

namespace {
    /// The best of the girls of your house who have this job, and what she performs.
    std::pair<const sGirl*, double> best_at(JOBS job) {
        std::pair<const sGirl*, double> best{nullptr, 0};
        const cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
        if (!house) return best;
        house->girls().visit([&](const sGirl& girl) {
            if (girl.is_dead() || !has_job(girl, job)) return;
            const double performance = girl.job_performance(job);
            if (!best.first || performance > best.second) best = {&girl, performance};
        });
        return best;
    }
}

const sGirl* companion() { return best_at(JOB_HOSTESS).first; }

int companions_word(bool nobility) {
    const auto [girl, performance] = best_at(JOB_HOSTESS);
    if (!girl) return 0;
    static constexpr int WORD[] = {0, 1, 1, 2, 2, 3};
    const int word = WORD[std::clamp(cBasicJob::get_performance_class((int)performance), 0, 5)];
    return std::max(0, word - (nobility && girl->is_slave() ? 1 : 0));
}

int saves_percent(double performance) {
    static constexpr int PERCENT[] = {0, 20, 30, 40, 50, 50};
    return PERCENT[std::clamp(cBasicJob::get_performance_class((int)performance), 0, 5)];
}

int talks(double performance) {
    const int level = cBasicJob::get_performance_class((int)performance);
    return level >= 3 ? 2 : level >= 1 ? 1 : 0;
}

bool scribe_finds_out() { return talks(best_at(JOB_SCRIBE).second) > 0; }

// ---- your lessons ---------------------------------------------------------------------------------------------------

std::vector<SKILLS> lesson_skills(const sGirl& girl) {
    std::vector<SKILLS> skills;
    for (SKILLS skill : BASICS) {
        if (skill == SKILL_BEASTIALITY || !girl.is_sex_type_allowed(skill)) continue;
        if (girl.get_skill(skill) < skill_limit(girl, skill, LESSON_LIMIT)) skills.push_back(skill);
    }
    std::stable_sort(skills.begin(), skills.end(), [&](SKILLS a, SKILLS b) { return girl.get_skill(a) < girl.get_skill(b); });
    return skills;
}

std::pair<int, int> lesson_gain(const sGirl& girl, SKILLS skill) {
    const int value = girl.get_skill(skill);
    const int room = std::max(0, skill_limit(girl, skill, LESSON_LIMIT) - value);
    int trait = 0;
    if (girl.has_active_trait(traits::QUICK_LEARNER)) trait = 2;
    else if (girl.has_active_trait(traits::SLOW_LEARNER)) trait = -2;
    auto gain = [&](int points) {
        points += trait;
        if (value >= LESSON_SLOW_ABOVE) points = (points + 1) / 2;
        return std::min(points, room);
    };
    return {gain(8), gain(12)};
}

std::string why_no_lesson(const sGirl& girl) {
    if (is_your_daughter(girl)) return "she is your daughter";
    if (!girl.m_Building) return "she is your prisoner";
    if (!g_Game->allow_cheats() && g_Game->GetTalkCount() <= 0) return "you have no interaction left for it";
    if (g_Game->household().lessons() >= LESSONS_A_WEEK) return "you have no more time this week";
    if (girl.m_LessonWeek == (int)g_Game->get_weeks_played()) return "she had her lesson this week";
    if (girl.tiredness() > 75) return "she is too tired";
    if (girl.health() < 40) return "she is too weak";
    if (lesson_skills(girl).empty()) return "there is nothing you may teach her now";
    return "";
}

int cHousehold::lessons() const {
    return m_LessonWeek == (int)g_Game->get_weeks_played() ? m_Lessons : 0;
}

void cHousehold::spend_time() {
    m_Lessons = lessons() + 1;
    m_LessonWeek = (int)g_Game->get_weeks_played();
}

int cHousehold::give_lesson(sGirl& girl, SKILLS skill) {
    const auto skills = lesson_skills(girl);
    if (!why_no_lesson(girl).empty() || std::find(skills.begin(), skills.end(), skill) == skills.end()) return 0;
    const auto range = lesson_gain(girl, skill);
    const int before = girl.get_skill(skill);
    girl.upd_skill(skill, g_Dice.in_range(range.first, range.second));
    girl.pclove(2);
    // it does not tire her: 10 points a lesson would send her to bed for more weeks than the lesson is worth
    obedience::change(girl, 1, "your lesson");

    spend_time();
    girl.m_LessonWeek = (int)g_Game->get_weeks_played();
    if (!g_Game->allow_cheats()) g_Game->AddTalkCount(-1);
    return girl.get_skill(skill) - before;
}

// ---- the household --------------------------------------------------------------------------------------------------

void cHousehold::reset() { *this = {}; }

void cHousehold::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    const char* after = el->Attribute("AfterOnboarding");
    m_After = after ? after : "";
    m_SavedLastWeek = el->IntAttribute("Saved", 0);
    m_Lessons = el->IntAttribute("Lessons", 0);
    m_LessonWeek = el->IntAttribute("LessonWeek", -1);
}

void cHousehold::save(tinyxml2::XMLElement& el) const {
    if (!m_After.empty()) el.SetAttribute("AfterOnboarding", m_After.c_str());
    if (m_SavedLastWeek > 0) el.SetAttribute("Saved", (int)m_SavedLastWeek);
    if (m_Lessons > 0) {
        el.SetAttribute("Lessons", m_Lessons);
        el.SetAttribute("LessonWeek", m_LessonWeek);
    }
}

cBuilding* cHousehold::after_onboarding() const {
    if (m_After == STAYS) return nullptr;
    auto* building = m_After.empty() ? nullptr : g_Game->buildings().building_on(m_After);
    if (!building || building->type() == BuildingType::HOUSE) {
        building = g_Game->buildings().building_with_type(BuildingType::BROTHEL);
    }
    return building;
}

void cHousehold::after_onboarding(const cBuilding* building) {
    m_After = building && building->type() != BuildingType::HOUSE ? building->lot() : STAYS;
}

bool cHousehold::has_room(const cBuilding& building) const {
    const auto coming = std::count_if(m_Arrivals.begin(), m_Arrivals.end(),
                                      [&](const sArrival& arrival) { return arrival.Building == &building; });
    return building.free_rooms() > coming;
}

cBuilding* cHousehold::free_home() const {
    cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
    if (house && has_room(*house)) return house;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::HOUSE && has_room(*building)) return building.get();
    }
    return nullptr;
}

std::string cHousehold::arrive(std::shared_ptr<sGirl> girl, int dungeon_reason) {
    const cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE);
    cBuilding* target = free_home();
    if (!target) {
        g_Game->dungeon().AddGirl(std::move(girl), dungeon_reason);
        return "None of your buildings has a free room, so she waits in your dungeon.";
    }

    std::string text;
    if (target != house) text = (house ? "Your house is full, so she" : "She") + std::string(" takes a room in ") + target->name() + ".";
    else if (is_your_daughter(*girl)) text = "She takes a room in your house.";
    else text = "She takes a room in your house and starts her onboarding.";

    m_Arrivals.push_back({std::move(girl), target});
    // the week in progress is not hers: she would work half of it, and lose the news of how she came
    if (!g_Game->processing_week()) move_in();
    return text;
}

void cHousehold::move_in() {
    auto arrivals = std::move(m_Arrivals);
    m_Arrivals.clear();
    for (auto& arrival : arrivals) {
        auto& girl = *arrival.Girl;
        arrival.Building->add_girl(arrival.Girl);
        if (arrival.Building->type() == BuildingType::HOUSE && !is_your_daughter(girl)) {
            girl.m_DayJob = girl.m_NightJob = JOB_TRAINING;
        }
    }
}

void cHousehold::begin_week() {
    std::fill(std::begin(m_Housekeeper), std::end(m_Housekeeper), -1);
    std::fill(std::begin(m_Scribe), std::end(m_Scribe), -1);
    m_Saved = 0;
    move_in();      // nobody should be left; but a week that ended with an error must not lose a girl

    // a girl who comes back from the clinic or from a child may find her position taken
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::HOUSE) continue;
        auto lose = [&](sGirl& girl, JOBS job, const std::string& why) {
            take_job(girl, job);
            g_Game->push_message(girl.FullName() + " is no longer your " + get_job_name(job) + ": " + why, COLOR_WARNING);
        };
        for (JOBS job : {JOB_HEADGIRL, JOB_MISTRESS, JOB_SCRIBE, JOB_BODYGUARD}) {
            bool held = false;
            building->girls().apply([&](sGirl& girl) {
                if (!has_job(girl, job)) return;
                if (held) lose(girl, job, "another girl has the position.");
                held = true;
            });
        }
        for (JOBS job : {JOB_SCRIBE, JOB_BODYGUARD}) {
            if ((int)positions_beside_wife(*building).size() <= residence::positions(*building)) break;
            building->girls().apply([&](sGirl& girl) {
                if (has_job(girl, job) && !family::is_wife(girl)) {
                    lose(girl, job, residence::is_residence(*building) ? "your residence has room for four positions."
                                                                      : "your house has room for three positions.");
                }
            });
        }
    }
}

long cHousehold::save_on(long bill) {
    const long saved = std::clamp(bill * saves_percent(week_performance(m_Housekeeper)) / 100, 0L, SAVES_AT_MOST - m_Saved);
    m_Saved += saved;
    return saved;
}

void cHousehold::shifts_done() {
    const int more = talks(week_performance(m_Scribe));
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (girl.is_dead() || (girl.m_DayJob != JOB_SCRIBE && girl.m_NightJob != JOB_SCRIBE)) return;
            girl.AddMessage(more == 0 ? "${name} keeps your letters and your calendar, but she does not save you any time yet."
                            : "${name} keeps your letters and your calendar. That leaves you time for " +
                              std::string(more == 1 ? "one more interaction" : "two more interactions") + " next week.",
                            EImageBaseType::PROFILE, EVENT_SUMMARY);
        });
    }
    if (more > 0) g_Game->AddTalkCount(more);
}

void cHousehold::week_end() {
    m_SavedLastWeek = m_Saved;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::HOUSE) continue;
        if (m_Saved > 0) {
            building->girls().apply([&](sGirl& girl) {
                if (girl.m_DayJob != JOB_HEADGIRL && girl.m_NightJob != JOB_HEADGIRL) return;
                girl.AddMessage("${name} went through your bills and saved you " + std::to_string(m_Saved) +
                                " gold of the food and the profit tax this week.", EImageBaseType::PROFILE, EVENT_SUMMARY);
            });
        }
        onboarding_week(*building);
    }
    move_in();
}

void cHousehold::onboarding_week(cBuilding& house) {
    std::vector<sGirl*> done;
    house.girls().apply([&](sGirl& girl) {
        if (girl.is_dead()) return;
        int& weeks = girl.m_OnboardingWeeks;
        if (girl.m_DayJob == JOB_TRAINING || girl.m_NightJob == JOB_TRAINING) {
            weeks = std::max(0, weeks) + 1;
            if (weeks >= ONBOARDING_MAX_WEEKS || !can_learn(girl) ||
                (weeks >= ONBOARDING_MIN_WEEKS && girl.obedience() >= ONBOARDING_OBEDIENCE)) done.push_back(&girl);
        } else if (weeks == WAITS_FOR_ROOM) {
            if (girl.is_resting()) done.push_back(&girl);
            else weeks = ONBOARDED;
        } else if (weeks > 0 && !has_job(girl, JOB_TRAINING)) {
            weeks = 0;      // the player gave her something else to do
        }
    });
    if (done.empty()) return;

    cBuilding* target = after_onboarding();
    std::vector<std::string> go, stay, wait;
    for (sGirl* girl : done) {
        const bool waited = girl->m_OnboardingWeeks == WAITS_FOR_ROOM;
        girl->m_OnboardingWeeks = ONBOARDED;
        take_job(*girl, JOB_TRAINING);
        // a girl with other work in the house on her other shift keeps it
        if (!target || !girl->is_resting()) {
            if (!waited) stay.push_back(girl->FullName());
            continue;
        }
        girl->FullJobReset(JOB_RESTING);
        if (!has_room(*target)) {
            girl->m_OnboardingWeeks = WAITS_FOR_ROOM;
            if (!waited) wait.push_back(girl->FullName());
            continue;
        }
        go.push_back(girl->FullName());
        target->add_girl(house.remove_girl(girl));
    }
    auto have = [](const std::vector<std::string>& names) {
        return list(names) + (names.size() == 1 ? " has finished her onboarding" : " have finished their onboarding");
    };
    if (!go.empty()) {
        g_Game->push_message(have(go) + (go.size() == 1 ? " and goes to " : " and go to ") + target->name() + ".", COLOR_POSITIVE);
    }
    if (!stay.empty()) {
        g_Game->push_message(have(stay) + (stay.size() == 1 ? " and stays in your house." : " and stay in your house."), COLOR_POSITIVE);
    }
    if (!wait.empty()) {
        g_Game->push_message(have(wait) + ", but " + target->name() + " is full. " + (wait.size() == 1 ? "She rests" : "They rest") +
                             " in your house until there is a room.", COLOR_WARNING);
    }
}
}
