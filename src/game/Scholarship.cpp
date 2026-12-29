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

#include "Scholarship.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <tinyxml2.h>
#include "cGold.h"
#include "cRng.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/school/cSchool.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace scholarship {
namespace {
    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    bool has_arena() {
        const auto& all = g_Game->buildings().buildings();
        return std::any_of(all.begin(), all.end(), [](const auto& building) { return building->type() == BuildingType::ARENA; });
    }

    std::string weeks_text(int weeks) { return std::to_string(weeks) + (weeks == 1 ? " week" : " weeks"); }

    std::string style_name(const sWoman& woman) { return gladiators::data(gladiators::EStyle(woman.Style)).Name; }

    /// Somebody whom nobody knows yet. The first is a mage and the second fights with a weapon.
    sWoman draw(const std::vector<sWoman>& others) {
        auto known = [&](const std::string& name) {
            const auto& league = g_Game->league().fighters();
            return std::any_of(others.begin(), others.end(), [&](const auto& woman) { return woman.Name == name; }) ||
                   std::any_of(league.begin(), league.end(), [&](const auto& entry) { return entry.second.Name == name; });
        };
        auto fits = [&](const sArenaOpponent& woman) {
            const bool magic = gladiators::data(gladiators::EStyle(woman.Style)).Magic;
            return !known(woman.Name) && (others.empty() ? magic : others.size() > 1 || !magic);
        };
        auto seen = gladiators::draw_opponent(gladiators::NEWCOMER);
        for (int tries = 0; tries < 50 && !fits(seen); ++tries) seen = gladiators::draw_opponent(gladiators::NEWCOMER);
        return {seen.Name, seen.Style, g_Dice.closed_uniform(YOUNGEST, OLDEST), LEAST_SKILLS + g_Dice.randomd(MOST_SKILLS - LEAST_SKILLS)};
    }

    void save_woman(tinyxml2::XMLElement& el, const sWoman& woman) {
        el.SetAttribute("Name", woman.Name.c_str());
        el.SetAttribute("Style", gladiators::style_id(woman.Style));
        el.SetAttribute("Age", woman.Age);
        el.SetAttribute("Skills", woman.Skills);
    }

    sWoman load_woman(const tinyxml2::XMLElement& el) {
        sWoman woman;
        if (const char* name = el.Attribute("Name")) woman.Name = name;
        woman.Style = std::max<int>(gladiators::SWORD, gladiators::style_from(el.Attribute("Style")));
        woman.Age = std::max(YOUNGEST, el.IntAttribute("Age", YOUNGEST));
        woman.Skills = std::clamp(el.DoubleAttribute("Skills", LEAST_SKILLS), 0.0, 100.0);
        return woman;
    }

    int students(const cBuilding& school, bool night) {
        int count = 0;
        for (const JOBS course : {JOB_COURSE_SERVICE, JOB_COURSE_MEDICINE, JOB_COURSE_STAGE, JOB_COURSE_CRAFTS, JOB_COURSE_MAGIC}) {
            count += school.num_girls_on_job(course, night);
        }
        return count;
    }
}

void sGrant::save(tinyxml2::XMLElement& school) const {
    if (SeenWeek < 0 && !active() && Fighters == 0) return;
    auto& el = PushNewElement(school, "Scholarship");
    el.SetAttribute("SeenWeek", SeenWeek);
    if (Fighters) el.SetAttribute("Fighters", Fighters);
    for (const auto& woman : Candidates) save_woman(PushNewElement(el, "Candidate"), woman);
    if (!active()) return;
    auto& pupil = PushNewElement(el, "Pupil");
    save_woman(pupil, Pupil);
    pupil.SetAttribute("WeeksLeft", WeeksLeft);
    pupil.SetAttribute("LastGain", LastGain);
    pupil.SetAttribute("Paid", Paid);
}

void sGrant::load(const tinyxml2::XMLElement& school) {
    *this = {};
    const auto* el = school.FirstChildElement("Scholarship");
    if (!el) return;
    SeenWeek = el->IntAttribute("SeenWeek", -1);
    Fighters = el->IntAttribute("Fighters", 0);
    for (const auto* woman = el->FirstChildElement("Candidate"); woman; woman = woman->NextSiblingElement("Candidate")) {
        Candidates.push_back(load_woman(*woman));
    }
    const auto* pupil = el->FirstChildElement("Pupil");
    if (!pupil) return;
    Pupil = load_woman(*pupil);
    WeeksLeft = std::clamp(pupil->IntAttribute("WeeksLeft", WEEKS), 0, WEEKS);
    LastGain = pupil->DoubleAttribute("LastGain", 0);
    Paid = pupil->IntAttribute("Paid", 0);
}

sGrant* of(cBuilding& building) {
    auto* school = dynamic_cast<sSchool*>(&building);
    return school ? &school->grant() : nullptr;
}

const sGrant* of(const cBuilding& building) { return of(const_cast<cBuilding&>(building)); }

bool taught(const cBuilding& school) {
    for (const bool night : {false, true}) {
        if (school.num_girls_on_job(JOB_TEACHER, night) * school::STUDENTS_PER_TEACHER > students(school, night)) return true;
    }
    return false;
}

const std::vector<sWoman>& candidates(cBuilding& school) {
    auto& grant = *of(school);
    if (grant.active()) return grant.Candidates;
    if (grant.SeenWeek < 0 || this_week() - grant.SeenWeek >= WEEKS) {
        grant.Candidates.clear();
        while (static_cast<int>(grant.Candidates.size()) < CANDIDATES) grant.Candidates.push_back(draw(grant.Candidates));
        grant.SeenWeek = this_week();
    }
    return grant.Candidates;
}

std::string why_not(const cBuilding& school) {
    const auto* grant = of(school);
    if (!grant) return "Only a school gives scholarships.";
    if (!has_arena()) return "You have no arena where she could fight.";
    if (grant->active()) return "The school pays for " + grant->Pupil.Name + " already.";
    const int left = grant->SeenWeek + WEEKS - this_week();
    if (grant->SeenWeek >= 0 && left > 0 && grant->Candidates.empty()) return "The school hears of the next gifted women in " + weeks_text(left) + ".";
    if (!g_Game->gold().afford(FEE)) return "You do not have " + std::to_string(FEE) + " gold for the first week.";
    return "";
}

bool give(cBuilding& school, int index) {
    if (!why_not(school).empty()) return false;
    auto& grant = *of(school);
    if (index < 0 || index >= static_cast<int>(grant.Candidates.size())) return false;
    grant.Pupil = grant.Candidates[index];
    grant.Candidates.clear();
    grant.WeeksLeft = WEEKS;
    grant.LastGain = 0;
    grant.Paid = 0;
    return true;
}

void end(cBuilding& school) {
    auto& grant = *of(school);
    grant.Pupil = {};
    grant.WeeksLeft = grant.Paid = 0;
    grant.LastGain = 0;
}

void week(sSchool& school) {
    auto& grant = school.grant();
    if (!grant.active()) return;
    auto& her = grant.Pupil;
    if (grant.WeeksLeft > 0) {
        grant.LastGain = 0;
        if (!g_Game->gold().consumable_cost(FEE)) {
            school.AddMessage("You did not have the " + std::to_string(FEE) + " gold for the scholarship of " + her.Name + ", and she had no lessons this week.", EVENT_WARNING);
            return;
        }
        grant.Paid += FEE;
        grant.LastGain = (taught(school) ? TAUGHT : ALONE) * (her.Skills >= SLOW_ABOVE ? 0.5 : 1.0);
        her.Skills = std::min(100.0, her.Skills + grant.LastGain);
        if (--grant.WeeksLeft > 0) return;
    }
    // she has learned all that the school can teach her
    sArenaOpponent fighter;
    fighter.Name = her.Name;
    fighter.Style = her.Style;
    fighter.Skills = her.Skills;
    fighter.Experience = gladiators::TRAINING_LIMIT;
    fighter.Free = true;
    const std::string arena = g_Game->league().transfers().graduate(fighter, her.Age, CONTRACT_WEEKS);
    if (arena.empty()) {
        school.AddMessage(her.Name + " has finished the school and waits for a free room in your arena.", EVENT_WARNING);
        return;
    }
    const std::string text = her.Name + " has finished the school on your scholarship of " + std::to_string(grant.Paid) + " gold. She is " +
                             gladiators::with_article(gladiators::EStyle(her.Style)) + " with skills of " + std::to_string(std::lround(her.Skills)) +
                             ", lives in " + arena + " now and has a contract for " + weeks_text(CONTRACT_WEEKS) + ".";
    school.AddMessage(text, EVENT_GOODNEWS);
    g_Game->push_message(text, COLOR_POSITIVE);
    ++grant.Fighters;
    end(school);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The texts
// ---------------------------------------------------------------------------------------------------------------------
std::string woman_text(const sWoman& woman) {
    return woman.Name + ", " + std::to_string(woman.Age) + ", " + style_name(woman) + ", skills " + std::to_string(std::lround(woman.Skills));
}

std::string wish_text(const sWoman& woman) {
    const auto& transfers = g_Game->league().transfers();
    league::sFighter record;
    record.Name = woman.Name;
    record.Style = woman.Style;
    transfers.give_wishes(record);
    std::string wish = transfers::short_wish(record.Terms.Wish);
    if (!wish.empty()) wish[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(wish[0])));
    transfers::sPromise contract;
    contract.Half = contract.OnlyFights = true;
    const bool has = transfers.fulfils(record.Terms.Wish, record), gets = transfers.fulfils(record.Terms.Wish, record, contract);
    return "wants " + wish + (has ? ": you have it" : gets ? ": it is in her contract" : ": you do not have it");
}

std::string status(const cBuilding& school) {
    const auto& grant = *of(school);
    if (grant.active()) {
        std::string text = woman_text(grant.Pupil) + ", " + wish_text(grant.Pupil) + ". ";
        if (grant.WeeksLeft == 0) return text + "She has learned everything and waits for a free room in your arena.";
        text += weeks_text(grant.WeeksLeft) + " more for " + std::to_string(FEE) + " gold each.";
        const auto tenths = [](double points) { return std::to_string(std::lround(points * 10) / 10) + "." + std::to_string(std::lround(points * 10) % 10); };
        if (grant.LastGain > 0) text += " She learned " + tenths(grant.LastGain) + " last week.";
        return text + (taught(school) ? "" : " A teacher with a free place would teach her more.");
    }
    const std::string why = why_not(school);
    return "Pay " + std::to_string(FEE) + " gold a week for a gifted girl. After " + weeks_text(WEEKS) + " of lessons she fights in your arena." +
           (why.empty() ? "" : " " + why);
}

std::string magic_text(const cBuilding& school) {
    int learning = 0;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& girl) {
            const auto& her = girl.m_Gladiator;
            if (!girl.is_dead() && her.Second >= 0 && her.SecondWeeks > 0 && gladiators::data(gladiators::EStyle(her.Second)).Magic) ++learning;
        });
    }
    return "The magic course trains mages for the ring, up to an experience of " + std::to_string(int(gladiators::TRAINING_LIMIT)) +
           ". A fighter with " + std::to_string(gladiators::SECOND_FROM) + " learns a second style of magic without leaving the arena" +
           (learning == 0 ? std::string(".") : learning == 1 ? std::string(": one does now.") : ": " + std::to_string(learning) + " do now.") +
           (gladiators::magic_is_free() ? " Your teacher asks nothing for it." : " The mage from the town asks " + std::to_string(gladiators::MAGIC_FEE) + " gold a week.");
}
}
