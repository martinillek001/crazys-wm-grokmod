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

#include "jobs/EventActs.h"
#include "jobs/cGirlShift.h"
#include "character/sGirl.h"
#include "character/predicates.h"
#include "character/cCustomers.h"
#include "images/sImageSpec.h"
#include "buildings/cBuilding.h"
#include "IGame.h"

namespace event_acts {
const std::vector<sAct>& all() {
    // name, skill, activity, customer, pregnancy, release, extreme, needs experience
    static const std::vector<sAct> acts = {
            {"strip",   SKILL_STRIP,      EActivity::TEASING,    false, false, false, false, false},
            {"mast",    -1,               EActivity::TEASING,    false, false, true,  false, false},
            {"hand",    SKILL_HANDJOB,    EActivity::FUCKING,    true,  false, false, false, false},
            {"foot",    SKILL_FOOTJOB,    EActivity::FUCKING,    true,  false, false, false, false},
            {"titty",   SKILL_TITTYSEX,   EActivity::FUCKING,    true,  false, false, false, false},
            {"oral",    SKILL_ORALSEX,    EActivity::FUCKING,    true,  false, false, false, false},
            {"lesbian", SKILL_LESBIAN,    EActivity::FUCKING,    true,  false, true,  false, false},
            {"sex",     SKILL_NORMALSEX,  EActivity::FUCKING,    true,  true,  true,  false, true},
            {"anal",    SKILL_ANAL,       EActivity::FUCKING,    true,  false, true,  false, true},
            {"group",   SKILL_GROUP,      EActivity::FUCKING,    true,  true,  true,  false, true},
            {"bdsm",    SKILL_BDSM,       EActivity::SUBMISSION, true,  false, false, true,  false},
    };
    return acts;
}

const sAct* find(const std::string& name) {
    for (const auto& act : all()) {
        if (name == act.Name) return &act;
    }
    return nullptr;
}

bool possible(const sGirl& girl, const sAct& act) {
    if (act.Skill >= 0 && !girl.is_sex_type_allowed(static_cast<SKILLS>(act.Skill))) return false;
    return !(act.NeedsExperience && is_virgin(girl));
}

std::optional<SKILLS> allowed_act(cGirlShift& shift, SKILLS wanted, const std::vector<SKILLS>& others) {
    const sGirl& girl = shift.girl();
    if (girl.is_sex_type_allowed(wanted)) return wanted;
    std::vector<SKILLS> allowed;
    for (SKILLS act : others) {
        if (!girl.is_sex_type_allowed(act)) continue;
        if ((act == SKILL_NORMALSEX || act == SKILL_GROUP) && is_virgin(girl)) continue;
        allowed.push_back(act);
    }
    if (allowed.empty()) return std::nullopt;
    return allowed[shift.uniform(0, int(allowed.size()) - 1)];
}

namespace {
    sImagePreset image_of(const sAct& act) {
        const std::string name = act.Name;
        if (name == "strip") return EImageBaseType::STRIP;
        if (name == "mast") return EImagePresets::MASTURBATE;
        if (name == "hand") return EImageBaseType::HAND;
        if (name == "foot") return EImageBaseType::FOOT;
        if (name == "titty") return EImageBaseType::TITTY;
        if (name == "oral") return EImagePresets::BLOWJOB;
        if (name == "lesbian") return EImagePresets::LESBIAN;
        if (name == "anal") return EImageBaseType::ANAL;
        if (name == "group") return EImagePresets::GROUP;
        if (name == "bdsm") return EImageBaseType::BDSM;
        return EImageBaseType::VAGINAL;
    }
}

void risk_pregnancy(cGirlShift& shift, int partners) {
    sGirl& girl = shift.girl();
    sCustomer customer = g_Game->GetCustomer(shift.building());
    customer.m_Amount = partners;
    if (!girl.calc_group_pregnancy(customer, 1.0)) {
        g_Game->push_message(girl.FullName() + " has gotten pregnant.", 0);
    }
}

void perform(cGirlShift& shift, const sAct& act) {
    sGirl& girl = shift.girl();
    if (act.Skill >= 0) girl.upd_skill(act.Skill, 1);
    shift.set_image(image_of(act));
    if (act.Release) girl.lust_release_regular();
    if (act.Customer) girl.m_NumCusts++;
    if (act.Pregnancy) risk_pregnancy(shift, act.Skill == SKILL_GROUP ? 3 : 1);
}
}
