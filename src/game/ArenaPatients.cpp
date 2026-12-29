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

#include "ArenaPatients.h"
#include <algorithm>
#include <sstream>
#include <tinyxml2.h>
#include "IGame.h"
#include "League.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/clinic/cClinic.h"
#include "cRival.h"
#include "character/sGirl.h"
#include "xml/util.h"

namespace patients {
namespace {
    std::string count_text(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

    std::string joined(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) text += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
        return text;
    }

    int nurses(const cBuilding& clinic) { return clinic.num_girls_on_job(JOB_NURSE, false) + clinic.num_girls_on_job(JOB_NURSE, true); }

    /// The rival whose girl she is; nullptr for a woman of the town.
    cRival* house_of(const league::sFighter& fighter) {
        for (auto& rival : g_Game->rivals().GetRivals()) if (rival->m_Girls.find_by_id(fighter.Girl)) return rival.get();
        return nullptr;
    }

    /// Whether she wants to be nursed by the player at all.
    bool comes(const league::sFighter& fighter) {
        const auto& league = g_Game->league();
        if (!league.transfers().stands(fighter)) return false;
        if (league.owner(fighter) != league::EOwner::RIVAL) return true;
        const auto* rival = house_of(fighter);
        return rival && !rival->at_war() && static_cast<int>(rival->m_Attitude.tier()) > static_cast<int>(factions::ETier::HOSTILE);
    }
}

void sWard::save(tinyxml2::XMLElement& root) const {
    auto& el = PushNewElement(root, "Fighters");
    el.SetAttribute("Beds", Beds);
    if (LastOwn) el.SetAttribute("Own", LastOwn);
    if (Fees) el.SetAttribute("Fees", Fees);
    if (TurnedAway) el.SetAttribute("TurnedAway", TurnedAway);
    for (const auto& name : Strangers) PushNewElement(el, "Patient").SetAttribute("Name", name.c_str());
}

void sWard::load(const tinyxml2::XMLElement& root) {
    *this = {};
    const auto* el = root.FirstChildElement("Fighters");
    if (!el) return;
    Beds = std::clamp<int>(el->IntAttribute("Beds", BEST), NOBODY, EVERYBODY);
    LastOwn = el->IntAttribute("Own", 0);
    Fees = el->IntAttribute("Fees", 0);
    TurnedAway = el->IntAttribute("TurnedAway", 0);
    for (const auto* node = el->FirstChildElement("Patient"); node; node = node->NextSiblingElement("Patient")) {
        if (const char* name = node->Attribute("Name")) Strangers.emplace_back(name);
    }
}

sWard* of(cBuilding& building) {
    auto* clinic = dynamic_cast<sClinic*>(&building);
    return clinic ? &clinic->ward() : nullptr;
}

const sWard* of(const cBuilding& building) { return of(const_cast<cBuilding&>(building)); }

bool works(const cBuilding& clinic) { return nurses(clinic) > 0 && (clinic.has_doctor(false) || clinic.has_doctor(true)); }

int fee(const league::sFighter& fighter) { return fighter.Star ? FEE_STAR : FEE[fighter.League]; }

bool takes(const sGirl&) {
    for (const auto& building : g_Game->buildings().buildings()) {
        auto* ward = of(*building);
        // a nurse has time for one of them in a shift
        if (!ward || !works(*building) || ward->Own >= nurses(*building)) continue;
        ++ward->Own;
        return true;
    }
    return false;
}

int week(sClinic& clinic, int care) {
    auto& ward = clinic.ward();
    care = std::max(0, care - ward.Own * CARE);
    ward.LastOwn = ward.Own;
    ward.Own = ward.Fees = ward.TurnedAway = 0;
    ward.Strangers.clear();
    auto& league = g_Game->league();
    if (ward.Beds != NOBODY && works(clinic)) {
        for (const auto* fighter : league.fresh_wounds()) {
            if ((ward.Beds == BEST && fighter->League > league::SILVER) || !comes(*fighter)) continue;
            if (care < CARE) {
                ++ward.TurnedAway;
                continue;
            }
            care -= CARE;
            ward.Fees += fee(*fighter);
            ward.Strangers.push_back(fighter->Name + " of the " + league::name(fighter->League));
            if (auto* rival = house_of(*fighter)) rival->m_Attitude.change(RIVAL_THANKS, "a fighter your clinic nursed");
            league.nursed(fighter->Id);
        }
    }
    if (ward.Fees > 0) clinic.m_Finance.clinic_income(ward.Fees);
    std::string text;
    if (ward.LastOwn > 0) text = "Your clinic nurses " + count_text(ward.LastOwn, "wounded fighter", "wounded fighters") + " of yours.";
    if (!ward.Strangers.empty()) {
        text += (text.empty() ? "" : " ") + joined(ward.Strangers) + (ward.Strangers.size() == 1 ? " was" : " were") +
                " wounded in the arena and came to your clinic for " + std::to_string(ward.Fees) + " gold. They will remember it.";
        if (ward.Strangers.size() == 1) text.replace(text.rfind("They will"), 9, "She will");
    }
    if (ward.TurnedAway > 0) {
        text += (text.empty() ? "" : " ") + std::string("Your nurses had no time for ") + count_text(ward.TurnedAway, "more fighter", "more fighters") + ".";
    }
    if (!text.empty()) clinic.AddMessage(text);
    return care;
}

const char* beds_text(int beds) {
    return beds == NOBODY ? "your own fighters only" : beds == BEST ? "yours, the gold and the silver league" : "every wounded fighter";
}

std::string ward_text(const cBuilding& clinic) {
    const auto& ward = *of(clinic);
    std::stringstream ss;
    ss << "Beds for " << beds_text(ward.Beds) << ". A wound heals a week sooner.";
    if (!works(clinic)) ss << " It needs a doctor and a nurse.";
    return ss.str();
}

std::string last_week(const cBuilding& clinic) {
    const auto* ward = of(clinic);
    if (!ward || (ward->LastOwn == 0 && ward->Strangers.empty())) return "";
    std::string text = "Last week it took in ";
    if (ward->LastOwn > 0) text += count_text(ward->LastOwn, "wounded fighter", "wounded fighters") + " of yours";
    if (!ward->Strangers.empty()) {
        const int others = static_cast<int>(ward->Strangers.size());
        text += (ward->LastOwn > 0 ? " and " + std::to_string(others) : count_text(others, "wounded fighter", "wounded fighters")) + " of others, for " +
                std::to_string(ward->Fees) + " gold";
    }
    return text + ".";
}

} // namespace patients
