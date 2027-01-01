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

#include "Patrons.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <tinyxml2.h>
#include "Audience.h"
#include "Family.h"
#include "IGame.h"
#include "Races.h"
#include "Establishment.h"
#include "Feasts.h"
#include "Factions.h"
#include "Gladiators.h"
#include "cInventory.h"
#include "cRng.h"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/willingness.h"
#include "interface/constants.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "utils/DirPath.h"
#include "xml/util.h"
#include "xml/getattr.h"
#include "CLog.h"

extern cRng g_Dice;

namespace patrons {

namespace {
    const char* const EVENING_KEYS[NUM_EVENINGS] = {"company", "art", "show", "sport", "strip", "public", "bed"};
    const char* const EVENING_TEXTS[NUM_EVENINGS] = {"company", "music and dance", "a show at court", "sport",
                                                     "a striptease", "an evening in public", "the bed"};
    constexpr int NUM_FETISHES = 9;
    const char* const FETISH_KEYS[NUM_FETISHES] = {"", "maid", "peasant", "lady", "dancer", "leather", "lace",
                                                   "exposure", "feet"};

    int current_week() { return g_Game ? (int)g_Game->get_weeks_played() : 0; }

    const char* he(const sPatron& p) { return p.Female ? "she" : "he"; }
    const char* He(const sPatron& p) { return p.Female ? "She" : "He"; }
    const char* his(const sPatron& p) { return p.Female ? "her" : "his"; }
    const char* him(const sPatron& p) { return p.Female ? "her" : "him"; }

    factions::cFactions& town() { return g_Game->factions(); }

    sGirl* girl_by_id(std::uint64_t id) {
        auto found = g_Game->FindGirlByID(id);
        return found.get();
    }
}

const char* evening_key(EEvening evening) { return EVENING_KEYS[static_cast<int>(evening)]; }
const char* evening_text(EEvening evening) { return EVENING_TEXTS[static_cast<int>(evening)]; }

EEvening evening_id(const std::string& key) {
    for (int i = 0; i < NUM_EVENINGS; ++i) {
        if (key == EVENING_KEYS[i]) return static_cast<EEvening>(i);
    }
    throw std::runtime_error("Unknown kind of evening: " + key);
}

const char* fetish_key(EFetish fetish) { return FETISH_KEYS[static_cast<int>(fetish)]; }

EFetish fetish_id(const std::string& key) {
    for (int i = 0; i < NUM_FETISHES; ++i) {
        if (key == FETISH_KEYS[i]) return static_cast<EFetish>(i);
    }
    throw std::runtime_error("Unknown fetish: " + key);
}

const char* fetish_text(EFetish fetish) {
    switch (fetish) {
        case EFetish::MAID: return "likes the girl dressed as a maid";
        case EFetish::PEASANT: return "likes the girl dressed as a simple peasant girl";
        case EFetish::LADY: return "likes the girl dressed as a great lady";
        case EFetish::DANCER: return "likes the girl in a dancer's costume";
        case EFetish::LEATHER: return "likes the girl in tight leather";
        case EFetish::LACE: return "likes the girl to spend the evening in nothing but lace";
        case EFetish::EXPOSURE: return "likes to show the girl in public in clothes that hide nothing";
        case EFetish::FEET: return "has a weakness for a girl's feet";
        case EFetish::NONE: break;
    }
    return "";
}

const char* fetish_item(EFetish fetish) {
    switch (fetish) {
        case EFetish::MAID: return "Maid Uniform";
        case EFetish::PEASANT: return "Peasant Gown";
        case EFetish::LADY: return "Noble Gown";
        case EFetish::DANCER: return "Dancer Costume";
        case EFetish::LEATHER: return "Leather Catsuit";
        case EFetish::LACE: return "Lace Lingerie";
        case EFetish::EXPOSURE: return "Empress' New Clothes";
        case EFetish::FEET:
        case EFetish::NONE: break;
    }
    return nullptr;
}

bool fetish_applies(EFetish fetish, EEvening evening) {
    switch (fetish) {
        case EFetish::MAID:
        case EFetish::PEASANT: return evening == EEvening::COMPANY || evening == EEvening::BED;
        case EFetish::LADY: return evening == EEvening::COMPANY || evening == EEvening::SHOW;
        case EFetish::DANCER: return evening == EEvening::ART || evening == EEvening::STRIP;
        case EFetish::LEATHER: return evening == EEvening::SPORT || evening == EEvening::STRIP || evening == EEvening::BED;
        case EFetish::LACE: return evening == EEvening::COMPANY || evening == EEvening::ART || evening == EEvening::BED;
        case EFetish::EXPOSURE: return evening == EEvening::PUBLIC;
        case EFetish::FEET: return evening == EEvening::BED;
        case EFetish::NONE: break;
    }
    return false;
}

std::vector<sPatron> load(const tinyxml2::XMLElement& root) {
    std::vector<sPatron> result;
    for (const auto& el : IterateChildElements(root, "Patron")) {
        sPatron p;
        p.Name = GetStringAttribute(el, "Name");
        p.Description = el.Attribute("Description") ? el.Attribute("Description") : "";
        p.Female = el.BoolAttribute("Female", false);
        p.Fetish = fetish_id(el.Attribute("Fetish") ? el.Attribute("Fetish") : "");
        p.Rough = std::max(0, std::min(3, el.IntAttribute("Rough", 0)));
        p.Budget = el.IntAttribute("Budget", 500);
        std::istringstream styles(el.Attribute("Fighters") ? el.Attribute("Fighters") : "");
        for (std::string word; styles >> word;) {
            if (const int style = gladiators::style_from(word.c_str()); style >= 0) p.Fighters.push_back(style);
        }
        std::istringstream ways(el.Attribute("Drivers") ? el.Attribute("Drivers") : "");
        for (std::string word; ways >> word;) {
            if (const int way = races::way_from(word); way >= 0) p.Drivers.push_back(way);
        }
        if (const auto* evenings = el.FirstChildElement("Evenings")) {
            for (int i = 0; i < NUM_EVENINGS; ++i) p.Weights[i] = evenings->IntAttribute(EVENING_KEYS[i], 0);
        }
        if (const auto* bed = el.FirstChildElement("Bed")) {
            std::stringstream skills(bed->Attribute("Skills") ? bed->Attribute("Skills") : "");
            std::string skill;
            while (std::getline(skills, skill, ',')) {
                skill.erase(0, skill.find_first_not_of(' '));
                if (!skill.empty()) p.BedSkills.push_back(get_skill_id(skill));
            }
        }
        if (p.BedSkills.empty()) p.BedSkills.push_back(SKILL_NORMALSEX);
        if (const auto* intro = el.FirstChildElement("Intro")) p.Intro = intro->GetText() ? intro->GetText() : "";
        result.push_back(std::move(p));
    }
    return result;
}

const std::vector<sPatron>& all() {
    static std::vector<sPatron> patrons = []() {
        DirPath path = DirPath() << "Resources" << "Data" << "Patrons.xml";
        tinyxml2::XMLDocument doc;
        if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS || !doc.RootElement()) {
            g_LogFile.error("patrons", "Could not load ", path.str());
            return std::vector<sPatron>{};
        }
        return load(*doc.RootElement());
    }();
    return patrons;
}

int max_patrons(int nobility) {
    switch (factions::tier_of(nobility)) {
        case factions::ETier::ALLY: return 3;
        case factions::ETier::FAVOURABLE: return 2;
        case factions::ETier::NEUTRAL: return 1;
        default: return 0;
    }
}

int grade_points(int grade) {
    if (grade >= 5) return 10;
    switch (grade) {
        case 4: return 5;
        case 3: return 0;
        case 2: return -5;
        default: return -10;
    }
}

double grade_pay_factor(int grade) {
    if (grade >= 5) return 1.0;
    return std::max(0.0, 1.0 - 0.25 * (5 - grade));
}

int weekly_pay(const sPatron& patron, int grade, int satisfaction) {
    satisfaction = std::max(0, std::min(100, satisfaction));
    const double mood = 0.75 + satisfaction / 200.0;
    const double rough = 1.0 + ROUGH_PAY[std::max(0, std::min(3, patron.Rough))] / 100.0;
    return (int)std::lround(patron.Budget * grade_pay_factor(grade) * mood * rough);
}

int evening_level(EEvening evening) {
    switch (evening) {
        case EEvening::STRIP: return 2;
        case EEvening::PUBLIC: return 3;
        case EEvening::BED: return 4;
        default: return 1;
    }
}

std::string taste_text(const sPatron& patron) {
    std::vector<std::pair<int, int>> order;
    for (int i = 0; i < NUM_EVENINGS; ++i) {
        if (patron.Weights[i] > 0) order.emplace_back(patron.Weights[i], i);
    }
    std::sort(order.begin(), order.end(), [](auto a, auto b) { return a.first > b.first; });
    std::vector<std::string> often, sometimes, rarely;
    for (auto& entry : order) {
        const std::string text = EVENING_TEXTS[entry.second];
        if (entry.first >= 40) often.push_back(text);
        else if (entry.first >= 20) sometimes.push_back(text);
        else rarely.push_back(text);
    }
    auto list = [](const std::vector<std::string>& items) {
        std::string s;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i > 0) s += (i + 1 == items.size()) ? " and " : ", ";
            s += items[i];
        }
        return s;
    };
    std::vector<std::string> parts;
    if (!often.empty()) parts.push_back("mostly " + list(often));
    if (!sometimes.empty()) parts.push_back((often.empty() ? "" : "often ") + list(sometimes));
    if (!rarely.empty()) parts.push_back("now and then " + list(rarely));
    return list(parts);
}

double evening_performance(const sGirl& girl, EEvening evening, bool estimate) {
    if (!g_Game) return 0;
    const auto* evenings = dynamic_cast<const IEvenings*>(g_Game->job_manager().get_job(JOB_PATRONMISTRESS));
    return evenings ? evenings->evening_performance(girl, evening, estimate, -1) : 0;
}

double expected_performance(const sGirl& girl, const sPatron& patron) {
    if (!g_Game) return 0;
    const auto* evenings = dynamic_cast<const IEvenings*>(g_Game->job_manager().get_job(JOB_PATRONMISTRESS));
    if (!evenings) return 0;
    double total = 0, weights = 0;
    int bed_skill = 0;
    for (SKILLS skill : patron.BedSkills) bed_skill += girl.get_skill(skill);
    bed_skill /= std::max<int>(1, (int)patron.BedSkills.size());
    for (int i = 0; i < NUM_EVENINGS; ++i) {
        if (patron.Weights[i] <= 0) continue;
        const auto evening = static_cast<EEvening>(i);
        total += patron.Weights[i] * evenings->evening_performance(girl, evening, true,
                                                                   evening == EEvening::BED ? bed_skill : -1);
        weights += patron.Weights[i];
    }
    return weights > 0 ? total / weights : 0;
}

bool willing_for(const sGirl& girl, const sPatron& patron) {
    willingness::sDemand demand;
    const bool bed = patron.Weights[static_cast<int>(EEvening::BED)] > LOW_BED;
    demand.Level = bed ? evening_level(EEvening::BED) : 1;
    demand.Primary = bed ? EActivity::FUCKING : EActivity::SOCIAL;
    return willingness::evaluate(girl, demand).Chance < 50;
}

// --- the patrons of the game ---------------------------------------------------------------------------------------

void cPatrons::reset() {
    m_Contracts.clear();
    m_RefusedUntil.clear();
    m_LastOffer = -1000;
    m_Pending = {};
}

const sPatron* cPatrons::patron(int index) {
    const auto& list = all();
    if (index < 0 || index >= (int)list.size()) return nullptr;
    return &list[index];
}

sContract* cPatrons::contract_of(std::uint64_t girl) {
    for (auto& c : m_Contracts) if (c.Girl == girl) return &c;
    return nullptr;
}

const sContract* cPatrons::contract_of(std::uint64_t girl) const {
    for (auto& c : m_Contracts) if (c.Girl == girl) return &c;
    return nullptr;
}

bool cPatrons::engaged(int patron) const {
    return std::any_of(m_Contracts.begin(), m_Contracts.end(), [&](const sContract& c) { return c.Patron == patron; });
}

int cPatrons::refused_until(int patron) const {
    return patron >= 0 && patron < (int)m_RefusedUntil.size() ? m_RefusedUntil[patron] : -1000;
}

bool cPatrons::may_have_patron(const sGirl& girl) {
    if (girl.is_dead() || !girl.m_Building) return false;
    const cBuilding& building = *girl.m_Building;
    if (building.type() != BuildingType::BROTHEL) return false;
    if (building.brothel_class() == establishment::EClass::DIVE) return false;
    if (girl.m_DayJob == JOB_PATRONMISTRESS || girl.m_NightJob == JOB_PATRONMISTRESS) return false;
    return !girl.is_pregnant() && !audience::is_ward(girl) && !family::is_wife(girl);
}

int cPatrons::best_patron_for(const sGirl& girl) const {
    if (!may_have_patron(girl) || contract_of(girl.GetID())) return -1;
    const int week = current_week();
    int best = -1;
    double best_fit = 0;
    for (int i = 0; i < (int)all().size(); ++i) {
        if (engaged(i) || refused_until(i) > week) continue;
        const sPatron& p = all()[i];
        if (!willing_for(girl, p)) continue;
        const double fit = expected_performance(girl, p);
        if (establishment::grade_of(fit) < OFFER_GRADE) continue;
        if (fit > best_fit) { best_fit = fit; best = i; }
    }
    return best;
}

void cPatrons::trigger(sGirl& girl) {
    girl.TriggerEvent(m_Pending.Kind == EPending::OFFER ? events::GIRL_PATRON_OFFER : events::GIRL_PATRON_DEMAND);
}

void cPatrons::offer(sGirl& girl, int patron) {
    m_Pending = {};
    m_Pending.Kind = EPending::OFFER;
    m_Pending.Patron = patron;
    m_Pending.Girl = girl.GetID();
    m_LastOffer = current_week();
    trigger(girl);
}

void cPatrons::week_update() {
    // an offer or a demand of last week that nobody answered is gone
    m_Pending = {};
    check_contracts();
    maybe_demand();
    maybe_offer();
}

void cPatrons::check_contracts() {
    auto& f = town();
    const auto contracts = m_Contracts;
    for (const sContract& c : contracts) {
        const sPatron* p = patron(c.Patron);
        if (!p) { end(c.Girl); continue; }
        sGirl* girl = girl_by_id(c.Girl);
        std::stringstream ss;
        auto finish = [&](int nobility, int city_hall, const std::string& reason, int color) {
            if (nobility) f.change(factions::EFaction::NOBILITY, nobility, reason);
            if (city_hall) f.change(factions::EFaction::CITY_HALL, city_hall, reason);
            end(c.Girl);
            g_Game->push_message(ss.str(), color);
        };
        if (!girl) {
            ss << p->Name << " learns that the girl " << he(*p) << " kept at your house was sold or given away. "
               << "The scandal is the talk of the nobility.";
            finish(SCANDAL_NOBILITY, SCANDAL_CITY_HALL, "a scandal with a patron's girl", COLOR_WARNING);
            continue;
        }
        const std::string name = girl->FullName();
        if (girl->is_dead()) {
            ss << p->Name << " mourns " << name << ". " << He(*p) << " will not come to your house again.";
            finish(0, 0, "", COLOR_NEUTRAL);
            continue;
        }
        if (g_Game->dungeon().GetGirlByID(c.Girl)) {
            ss << p->Name << " hears that " << name << " is in your dungeon. The scandal is the talk of the nobility.";
            finish(SCANDAL_NOBILITY, SCANDAL_CITY_HALL, "a scandal with a patron's girl", COLOR_WARNING);
            continue;
        }
        if (!girl->m_Building || girl->m_RunAway > 0) {
            ss << name << " is gone, and " << p->Name << " with her: " << he(*p) << " feels made a fool of.";
            finish(LEFT_NOBILITY, 0, "a patron who left you", COLOR_WARNING);
            continue;
        }
        const bool on_job = girl->m_DayJob == JOB_PATRONMISTRESS && girl->m_NightJob == JOB_PATRONMISTRESS;
        // resting after a birth or an injury, she goes back to him (the resting job brings her back)
        const bool on_leave = !on_job && girl->m_DayJob == JOB_RESTING && girl->m_NightJob == JOB_RESTING &&
                              (girl->m_PrevDayJob == JOB_PATRONMISTRESS || girl->m_PrevNightJob == JOB_PATRONMISTRESS);
        if (on_leave) {
            if (sContract* live = contract_of(c.Girl)) {
                live->Satisfaction = std::max(0, live->Satisfaction + ABSENT_SATISFACTION);
                live->LastPay = 0;
            }
        }
        if (!on_job && !on_leave) {
            ss << "You gave " << name << " other work, and " << p->Name << " takes it as an insult. " << He(*p)
               << " will not come again.";
            finish(LEFT_NOBILITY, 0, "a patron who left you", COLOR_WARNING);
            continue;
        }
        if (establishment::grade_of(expected_performance(*girl, *p)) < MIN_GRADE) {
            ss << p->Name << " has lost interest in " << name << " and ends the arrangement politely.";
            finish(0, 0, "", COLOR_NEUTRAL);
            continue;
        }
        const sContract* now = contract_of(c.Girl);
        const int satisfaction = now ? now->Satisfaction : c.Satisfaction;
        if (satisfaction < LEAVES_BELOW) {
            ss << p->Name << " is tired of " << name << " and leaves your house in a bad temper.";
            finish(LEFT_NOBILITY, 0, "a patron who left you", COLOR_WARNING);
            continue;
        }
        if (on_leave) continue;
        if (satisfaction >= CONTENT_FROM) f.change(factions::EFaction::NOBILITY, CONTENT_NOBILITY, "content patrons");
        f.change(factions::EFaction::CITY_HALL, CITY_HALL_PER_PATRON, "your patrons' good word");
    }
}

void cPatrons::maybe_demand() {
    if (m_Pending.Kind != EPending::NONE) return;
    for (const sContract& c : m_Contracts) {
        if (!g_Dice.percent(DEMAND_CHANCE)) continue;
        sGirl* girl = girl_by_id(c.Girl);
        if (!girl || !girl->m_Building) continue;
        std::vector<EPending> kinds = {EPending::BALL, EPending::BALL};
        if (girl->m_AccLevel < girl->m_Building->max_accommodation()) kinds.push_back(EPending::ROOM);
        if (current_week() - c.Since >= BUYOUT_AFTER_WEEKS) kinds.push_back(EPending::BUYOUT);
        demand(*girl, kinds[g_Dice % kinds.size()]);
        return;
    }
}

void cPatrons::demand(sGirl& girl, EPending kind) {
    const sContract* c = contract_of(girl.GetID());
    const sPatron* p = c ? patron(c->Patron) : nullptr;
    if (!p || kind == EPending::NONE || kind == EPending::OFFER) return;
    m_Pending = {};
    m_Pending.Kind = kind;
    m_Pending.Patron = c->Patron;
    m_Pending.Girl = c->Girl;
    if (kind == EPending::BUYOUT) {
        const int pay = c->LastPay > 0 ? c->LastPay
                : weekly_pay(*p, establishment::grade_of(expected_performance(girl, *p)), c->Satisfaction);
        m_Pending.Gold = pay * BUYOUT_WEEKS;
    }
    trigger(girl);
}

void cPatrons::feast(int grade) {
    const int change = grade >= feasts::GOOD_GRADE ? FEAST_SATISFACTION : grade < MIN_GRADE - 1 ? -FEAST_SATISFACTION : 0;
    for (auto& contract : m_Contracts) contract.Satisfaction = std::clamp(contract.Satisfaction + change, 0, 100);
    if (grade >= feasts::GOOD_GRADE) offer_soon();
}

void cPatrons::offer_soon() { m_LastOffer = std::min(m_LastOffer, current_week() - OFFER_EVERY_WEEKS); }

void cPatrons::maybe_offer() {
    if (m_Pending.Kind != EPending::NONE) return;
    const int week = current_week();
    if (week - m_LastOffer < OFFER_EVERY_WEEKS) return;
    if ((int)m_Contracts.size() >= max_patrons(town().standing(factions::EFaction::NOBILITY))) return;
    if (!g_Dice.percent(OFFER_CHANCE)) return;
    // every girl who fits a free patron; one of them at random, so that different patrons come
    std::vector<std::pair<sGirl*, int>> candidates;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            const int best = best_patron_for(girl);
            if (best >= 0) candidates.emplace_back(&girl, best);
        });
    }
    if (candidates.empty()) return;
    auto& chosen = candidates[g_Dice % candidates.size()];
    offer(*chosen.first, chosen.second);
}

std::string cPatrons::pending_text() const {
    const sPatron* p = patron(m_Pending.Patron);
    sGirl* girl = m_Pending.Kind == EPending::NONE ? nullptr : girl_by_id(m_Pending.Girl);
    if (!p || !girl) return "";
    const std::string name = girl->FullName();
    std::stringstream ss;
    switch (m_Pending.Kind) {
        case EPending::OFFER: {
            const int grade = establishment::grade_of(expected_performance(*girl, *p));
            if (!p->Intro.empty()) ss << p->Intro << "\n\n";
            ss << p->Name << ", " << p->Description << ", has seen " << name << " and wants her for " << him(*p)
               << "self alone. " << He(*p) << " would spend two or three evenings a week with her: "
               << taste_text(*p) << ".";
            if (p->Fetish != EFetish::NONE) {
                ss << " " << He(*p) << " " << fetish_text(p->Fetish);
                if (fetish_item(p->Fetish)) ss << " and will bring her the " << fetish_item(p->Fetish) << " " << him(*p) << "self";
                ss << ".";
            }
            if (p->Rough > 0) ss << " " << rough_text(*p);
            ss << "\n\n" << He(*p) << " offers about " << weekly_pay(*p, grade, START_SATISFACTION)
               << " gold a week while " << he(*p) << " is pleased with her. She would take no other guests.";
            break;
        }
        case EPending::BALL:
            ss << p->Name << " wants to take " << name << " to a ball at court this week, to show her to the nobility.";
            break;
        case EPending::ROOM:
            ss << p->Name << " finds " << name << "'s room beneath her. " << He(*p)
               << " wants her in a better one, at your expense.";
            break;
        case EPending::BUYOUT:
            ss << p->Name << " offers " << m_Pending.Gold << " gold to take " << name << " away from your house for good.";
            if (!girl->is_slave()) ss << " She is free, so in the end she decides herself.";
            break;
        case EPending::NONE:
            break;
    }
    return ss.str();
}

std::string cPatrons::yes_text() const {
    switch (m_Pending.Kind) {
        case EPending::OFFER: return "\"She is yours.\"";
        case EPending::BALL: return "\"Take her to the ball.\"";
        case EPending::ROOM: return "Give her a better room";
        case EPending::BUYOUT: return "Accept the gold";
        case EPending::NONE: break;
    }
    return "";
}

std::string cPatrons::no_text() const {
    switch (m_Pending.Kind) {
        case EPending::OFFER: return "\"She is not for sale.\"";
        case EPending::BALL: return "\"She stays here.\"";
        case EPending::ROOM: return "\"Her room is good enough.\"";
        case EPending::BUYOUT: return "\"She stays with me.\"";
        case EPending::NONE: break;
    }
    return "";
}

std::string cPatrons::answer(bool yes) {
    const sPending pending = m_Pending;
    m_Pending = {};
    const sPatron* p = patron(pending.Patron);
    sGirl* girl = pending.Kind == EPending::NONE ? nullptr : girl_by_id(pending.Girl);
    if (!p || !girl) return "";
    const std::string name = girl->FullName();
    std::stringstream ss;
    sContract* contract = contract_of(pending.Girl);
    auto satisfy = [&](int amount) {
        if (contract) contract->Satisfaction = std::max(0, std::min(100, contract->Satisfaction + amount));
    };
    switch (pending.Kind) {
        case EPending::OFFER: {
            if (!yes) {
                if ((int)m_RefusedUntil.size() < (int)all().size()) m_RefusedUntil.resize(all().size(), -1000);
                m_RefusedUntil[pending.Patron] = current_week() + REFUSED_WEEKS;
                ss << p->Name << " bows and leaves. " << He(*p) << " will not ask again for half a year.";
                break;
            }
            if (!may_have_patron(*girl) || contract) {
                ss << name << " is no longer free for " << p->Name << ".";
                break;
            }
            sContract c;
            c.Patron = pending.Patron;
            c.Girl = pending.Girl;
            c.Since = current_week();
            m_Contracts.push_back(c);
            girl->m_DayJob = girl->m_NightJob = JOB_PATRONMISTRESS;
            girl->m_PrevDayJob = girl->m_PrevNightJob = JOB_PATRONMISTRESS;
            ss << p->Name << " is " << name << "'s patron now. She will see no other guests.";
            if (const char* item_name = fetish_item(p->Fetish)) {
                if (const sInventoryItem* item = g_Game->inventory_manager().GetItem(item_name)) {
                    if (!girl->has_item(item)) girl->add_item(item);
                    ss << " " << He(*p) << " gives her the " << item_name << " as " << his(*p) << " first gift.";
                }
            }
            break;
        }
        case EPending::BALL: {
            if (!yes) {
                satisfy(REFUSED_DEMAND);
                ss << p->Name << " goes to the ball alone, and is not pleased.";
                break;
            }
            const int grade = establishment::grade_of(evening_performance(*girl, EEvening::SHOW, false));
            if (grade >= 4) {
                town().change(factions::EFaction::NOBILITY, BALL_NOBILITY, "a ball at court");
                girl->fame(3);
                satisfy(ROOM_SATISFACTION);
                ss << name << " is the belle of the ball. The nobility talks of her, and of your house.";
            } else if (grade < 3 && girl->refinement() < FAUX_PAS_REFINEMENT) {
                town().change(factions::EFaction::NOBILITY, BALL_FAUX_PAS, "a ball at court");
                satisfy(-ROOM_SATISFACTION);
                ss << name << " embarrasses " << p->Name << " at the ball. The court laughs at them both.";
            } else {
                satisfy(FETISH_SATISFACTION);
                ss << name << " spends a pleasant evening at the ball on " << p->Name << "'s arm.";
            }
            break;
        }
        case EPending::ROOM: {
            if (!yes || !girl->m_Building) {
                satisfy(REFUSED_DEMAND);
                ss << p->Name << " thinks you a miser.";
                break;
            }
            girl->m_AccLevel = std::min(girl->m_AccLevel + 1, girl->m_Building->max_accommodation());
            satisfy(ROOM_SATISFACTION);
            ss << name << " moves into a better room, and " << p->Name << " is pleased.";
            break;
        }
        case EPending::BUYOUT: {
            if (!yes) {
                satisfy(REFUSED_DEMAND / 2);
                ss << p->Name << " accepts your answer, a little stiffly.";
                break;
            }
            if (!girl->is_slave() && girl->pclove() >= BUYOUT_LOVE) {
                ss << name << " will not go with " << p->Name << ": she would rather stay with you. " << He(*p)
                   << " keeps paying for her, for now.";
                break;
            }
            g_Game->gold().misc_credit(pending.Gold);
            town().change(factions::EFaction::NOBILITY, BUYOUT_NOBILITY, "a patron's buyout");
            end(pending.Girl);
            ss << p->Name << " pays you " << pending.Gold << " gold and takes " << name << " away from your house.";
            if (girl->m_Building) {
                auto gone = girl->m_Building->remove_girl(girl);
            }
            break;
        }
        case EPending::NONE:
            break;
    }
    return ss.str();
}

void cPatrons::record_week(std::uint64_t girl, int satisfaction, int pay) {
    if (sContract* c = contract_of(girl)) {
        c->Satisfaction = std::max(0, std::min(100, satisfaction));
        c->LastPay = pay;
    }
}

void cPatrons::end(std::uint64_t girl) {
    m_Contracts.erase(std::remove_if(m_Contracts.begin(), m_Contracts.end(),
                                     [&](const sContract& c) { return c.Girl == girl; }), m_Contracts.end());
    // without a patron his job is empty: she rests until the player gives her work
    if (sGirl* found = g_Game ? girl_by_id(girl) : nullptr) {
        for (JOBS* job : {&found->m_DayJob, &found->m_NightJob}) {
            if (*job == JOB_PATRONMISTRESS) *job = JOB_RESTING;
        }
        for (JOBS* job : {&found->m_PrevDayJob, &found->m_PrevNightJob}) {
            if (*job == JOB_PATRONMISTRESS) *job = JOB_UNSET;
        }
    }
}

std::string rough_text(const sPatron& patron) {
    static const char* const HOW[4] = {"", "a little rough", "rough", "very rough"};
    const int rough = std::max(0, std::min(3, patron.Rough));
    if (rough == 0) return "";
    return std::string("In bed ") + he(patron) + " likes it " + HOW[rough] + ".";
}

const char* mood_text(int satisfaction) {
    return satisfaction >= 75 ? "delighted" : satisfaction >= CONTENT_FROM ? "satisfied"
         : satisfaction >= 35 ? "restless" : "unhappy";
}

std::string cPatrons::describe(std::uint64_t girl) const {
    const sContract* c = contract_of(girl);
    const sPatron* p = c ? patron(c->Patron) : nullptr;
    if (!p) return "";
    std::stringstream ss;
    ss << p->Name << ", " << mood_text(c->Satisfaction) << " (" << c->Satisfaction << ")";
    if (c->LastPay > 0) ss << ", " << c->LastPay << " gold a week";
    return ss.str();
}

void cPatrons::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("LastOffer", m_LastOffer);
    for (const sContract& c : m_Contracts) {
        const sPatron* p = patron(c.Patron);
        if (!p) continue;
        auto* child = el.GetDocument()->NewElement("Contract");
        child->SetAttribute("Patron", p->Name.c_str());
        child->SetAttribute("Girl", c.Girl);
        child->SetAttribute("Since", c.Since);
        child->SetAttribute("Satisfaction", c.Satisfaction);
        child->SetAttribute("LastPay", c.LastPay);
        el.InsertEndChild(child);
    }
    for (int i = 0; i < (int)m_RefusedUntil.size(); ++i) {
        const sPatron* p = patron(i);
        if (!p || m_RefusedUntil[i] <= current_week()) continue;
        auto* child = el.GetDocument()->NewElement("Refused");
        child->SetAttribute("Patron", p->Name.c_str());
        child->SetAttribute("Until", m_RefusedUntil[i]);
        el.InsertEndChild(child);
    }
}

void cPatrons::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    auto index_of = [](const char* name) {
        if (!name) return -1;
        const auto& list = all();
        for (int i = 0; i < (int)list.size(); ++i) if (list[i].Name == name) return i;
        return -1;
    };
    m_LastOffer = el->IntAttribute("LastOffer", -1000);
    for (const auto& child : IterateChildElements(*el, "Contract")) {
        sContract c;
        c.Patron = index_of(child.Attribute("Patron"));
        if (c.Patron < 0) continue;
        child.QueryAttribute("Girl", &c.Girl);
        c.Since = child.IntAttribute("Since", 0);
        c.Satisfaction = child.IntAttribute("Satisfaction", START_SATISFACTION);
        c.LastPay = child.IntAttribute("LastPay", 0);
        m_Contracts.push_back(c);
    }
    for (const auto& child : IterateChildElements(*el, "Refused")) {
        const int index = index_of(child.Attribute("Patron"));
        if (index < 0) continue;
        if ((int)m_RefusedUntil.size() < (int)all().size()) m_RefusedUntil.resize(all().size(), -1000);
        m_RefusedUntil[index] = child.IntAttribute("Until", -1000);
    }
}

}
