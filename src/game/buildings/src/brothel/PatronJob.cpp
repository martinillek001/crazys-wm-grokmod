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

#include "BrothelJobs.h"

#include <algorithm>
#include <tinyxml2.h>
#include "IGame.h"
#include "Establishment.h"
#include "Factions.h"
#include "Patrons.h"
#include "buildings/cBuilding.h"
#include "character/sGirl.h"
#include "character/cCustomers.h"
#include "character/willingness.h"
#include "jobs/EventActs.h"
#include "traits/ids.h"
#include "xml/util.h"
#include "xml/getattr.h"

using namespace patrons;

namespace {
    /// The words of the patron's texts: ${patron}, ${he}, ${He}, ${his}, ${His}, ${him}, ${evening}, ${item}, ${pay},
    /// ${mood}.
    struct sWords {
        std::string Patron, he, He, his, His, him, Evening, Item, Pay, Mood;
    };

    sWords words_for(const sPatron& p) {
        sWords w;
        w.Patron = p.Name;
        w.he = p.Female ? "she" : "he";
        w.He = p.Female ? "She" : "He";
        w.his = p.Female ? "her" : "his";
        w.His = p.Female ? "Her" : "His";
        w.him = p.Female ? "her" : "him";
        return w;
    }

    void say(cGirlShift& shift, const std::string& key, const sWords& w) {
        shift.add_text(key, {{"patron", w.Patron}, {"he", w.he}, {"He", w.He}, {"his", w.his}, {"His", w.His},
                             {"him", w.him}, {"evening", w.Evening}, {"item", w.Item}, {"pay", w.Pay},
                             {"mood", w.Mood}});
        shift.add_literal(" ");
    }

    EActivity activity_of(EEvening evening) {
        switch (evening) {
            case EEvening::ART: return EActivity::PERFORMANCE;
            case EEvening::SPORT: return EActivity::PHYSICAL;
            case EEvening::STRIP:
            case EEvening::PUBLIC: return EActivity::TEASING;
            case EEvening::BED: return EActivity::FUCKING;
            default: return EActivity::SOCIAL;
        }
    }

    sImagePreset act_image(SKILLS act) {
        switch (act) {
            case SKILL_ANAL: return EImageBaseType::ANAL;
            case SKILL_BDSM: return EImageBaseType::BDSM;
            case SKILL_ORALSEX: return EImagePresets::BLOWJOB;
            case SKILL_LESBIAN: return EImagePresets::LESBIAN;
            case SKILL_GROUP: return EImagePresets::GROUP;
            case SKILL_HANDJOB: return EImageBaseType::HAND;
            case SKILL_FOOTJOB: return EImageBaseType::FOOT;
            case SKILL_TITTYSEX: return EImageBaseType::TITTY;
            default: return EImageBaseType::VAGINAL;
        }
    }

    sImagePreset evening_image(EEvening evening, SKILLS act, cGirlShift& shift) {
        switch (evening) {
            case EEvening::COMPANY: return EImageBaseType::DINNER;
            case EEvening::ART: return shift.chance(50) ? EImageBaseType::SINGING : EImageBaseType::DANCE;
            case EEvening::SHOW: return EImageBaseType::FORMAL;
            case EEvening::SPORT: return shift.chance(70) ? EImageBaseType::SPORT : EImageBaseType::SWIM;
            case EEvening::STRIP: return EImageBaseType::STRIP;
            case EEvening::PUBLIC: return EImageBaseType::ECCHI;
            case EEvening::BED: return act_image(act);
        }
        return EImageBaseType::PROFILE;
    }

    /// The fetish's own picture, where it has one (the peasant gown and the leather keep the evening's).
    bool fetish_image(EFetish fetish, sImagePreset& image) {
        switch (fetish) {
            case EFetish::MAID: image = EImageBaseType::MAID; return true;
            case EFetish::LADY: image = EImageBaseType::FORMAL; return true;
            case EFetish::DANCER: image = EImageBaseType::DANCE; return true;
            case EFetish::LACE: image = EImageBaseType::ECCHI; return true;
            case EFetish::EXPOSURE: image = EImageBaseType::NUDE; return true;
            case EFetish::FEET: image = EImageBaseType::FOOT; return true;
            default: return false;
        }
    }

    bool is_modest(const sGirl& girl) {
        return girl.dignity() > MODEST_DIGNITY || girl.has_active_trait(traits::SHY) ||
               girl.has_active_trait(traits::CHASTE);
    }

    /// One evening with him; returns what it does to his satisfaction.
    int spend_evening(const cPatronJob& job, sGirl& girl, cGirlShift& shift, const sPatron& p, EEvening evening,
                      const willingness::sDemand& job_demand) {
        sWords w = words_for(p);
        w.Evening = evening_text(evening);
        const char* item_name = fetish_item(p.Fetish);
        if (item_name) w.Item = item_name;
        int delta = 0;

        // in bed he asks for one of his acts
        SKILLS act = SKILL_NORMALSEX;
        int bed_skill = -1;
        if (evening == EEvening::BED) {
            act = p.BedSkills.at(shift.uniform(0, (int)p.BedSkills.size() - 1));
        }
        // the rules of your building: in bed another of his acts, otherwise he goes home without it
        if (evening == EEvening::BED || evening == EEvening::STRIP) {
            const auto allowed = event_acts::allowed_act(shift, evening == EEvening::BED ? act : SKILL_STRIP,
                                                         evening == EEvening::BED ? p.BedSkills : std::vector<SKILLS>{});
            if (!allowed) {
                say(shift, "prohibited", w);
                shift.set_image(EImageBaseType::REFUSE);
                return grade_points(1);
            }
            if (evening == EEvening::BED) {
                act = *allowed;
                bed_skill = girl.get_skill(act);
            }
        }

        // his fetish: the outfit he gave her, if she still has it; a lover of feet only when he asks for them
        bool fetish = false;
        if (p.Fetish == EFetish::FEET) {
            fetish = evening == EEvening::BED && act == SKILL_FOOTJOB;
        } else if (p.Fetish != EFetish::NONE && fetish_applies(p.Fetish, evening)) {
            if (item_name && girl.has_item(item_name)) {
                fetish = true;
            } else {
                say(shift, "fetish.missing", w);
                delta -= FETISH_SATISFACTION;
            }
        }

        // his taste for it rough, like a fetish: some of his nights in bed
        const int rough_level = std::max(0, std::min(3, p.Rough));
        const bool rough = evening == EEvening::BED && rough_level > 0 && shift.chance(ROUGH_CHANCE[rough_level]);

        // will she? Only what goes beyond the job itself (company) asks her again
        willingness::sDemand demand;
        demand.Level = evening_level(evening);
        if (fetish) {
            if (demand.Level < willingness::NUM_LEVELS - 1) ++demand.Level;
            else demand.Extra += 10;
        }
        if (rough) demand.Extra += ROUGH_THRESHOLD;
        demand.Extreme = evening == EEvening::BED && act == SKILL_BDSM;
        demand.Primary = activity_of(evening);
        if (demand.Level > job_demand.Level || demand.Extreme) {
            auto result = willingness::evaluate(girl, demand);
            if (willingness::is_forced(girl)) {
                willingness::apply_forced_cost(girl, result);
            } else if (shift.chance(result.WillChance)) {
                say(shift, "refused", w);
                shift.set_image(EImageBaseType::REFUSE);
                return delta + grade_points(1);
            }
        }

        sImagePreset image = evening_image(evening, act, shift);
        if (fetish) {
            say(shift, item_name ? "fetish.wear" : "fetish.feet", w);
            delta += FETISH_SATISFACTION;
            if (girl.has_active_trait(traits::EXHIBITIONIST)) {
                girl.happiness(FETISH_HAPPINESS);
                say(shift, "fetish.likes", w);
            } else if (is_modest(girl)) {
                girl.happiness(-FETISH_HAPPINESS);
                say(shift, "fetish.modest", w);
            }
            fetish_image(p.Fetish, image);
        }
        if (evening == EEvening::BED) say(shift, std::string("act.") + get_skill_name(act), w);
        if (rough) {
            // he gets what he likes; she has a few bruises, and likes it or not
            say(shift, "rough", w);
            delta += FETISH_SATISFACTION;
            girl.health(-ROUGH_HEALTH[rough_level]);
            if (girl.has_active_trait(traits::MASOCHIST)) {
                girl.happiness(FETISH_HAPPINESS);
                say(shift, "rough.likes", w);
            } else {
                girl.happiness(-FETISH_HAPPINESS);
                say(shift, "rough.dislikes", w);
            }
            if (act != SKILL_BDSM) image = EImageBaseType::SPANKING;
        }

        const double performance = job.evening_performance(girl, evening, false, bed_skill);
        const int grade = establishment::grade_of(performance);
        delta += grade_points(grade);
        shift.data().DebugMessage << "Evening of " << evening_key(evening) << (fetish ? " (fetish)" : "") << ": performance "
                                  << (int)performance << ", grade " << establishment::grade_letter(grade)
                                  << ", satisfaction " << (delta >= 0 ? "+" : "") << delta << "\n";
        const char* outcome = grade >= 4 ? ".good" : grade == 3 ? ".ok" : ".bad";
        say(shift, std::string(evening_key(evening)) + outcome, w);

        auto& town = g_Game->factions();
        switch (evening) {
            case EEvening::ART:
                girl.upd_skill(SKILL_PERFORMANCE, 1);
                break;
            case EEvening::SHOW:
                if (grade >= 4) {
                    town.change(factions::EFaction::NOBILITY, SHOW_NOBILITY, "your girls at court");
                    girl.fame(1);
                } else if (grade < 3 && girl.refinement() < FAUX_PAS_REFINEMENT) {
                    town.change(factions::EFaction::NOBILITY, SHOW_FAUX_PAS, "your girls at court");
                    say(shift, "show.faux-pas", w);
                }
                break;
            case EEvening::SPORT:
                if (shift.chance(SPORT_INJURY_CHANCE)) {
                    girl.health(-SPORT_INJURY_HEALTH);
                    say(shift, "sport.injury", w);
                }
                break;
            case EEvening::STRIP:
                girl.upd_skill(SKILL_STRIP, 1);
                break;
            case EEvening::PUBLIC:
                town.change(factions::EFaction::CHURCH, PUBLIC_CHURCH, "your girls shown in the streets");
                say(shift, "public.church", w);
                break;
            case EEvening::BED: {
                girl.upd_skill(act, 2);
                girl.lust_release_regular();
                girl.m_NumCusts++;
                if (act == SKILL_NORMALSEX || act == SKILL_GROUP) {
                    if (act == SKILL_NORMALSEX && girl.lose_trait(traits::VIRGIN)) say(shift, "virgin", w);
                    sCustomer customer = g_Game->GetCustomer(shift.building());
                    customer.m_Amount = act == SKILL_GROUP ? 3 : 1;
                    const bool safe = act == SKILL_GROUP ? girl.calc_group_pregnancy(customer, 1.0)
                                                         : girl.calc_pregnancy(customer, 1.0);
                    if (!safe) g_Game->push_message(girl.FullName() + " is pregnant by " + p.Name + ".", 0);
                }
                break;
            }
            default:
                break;
        }
        shift.set_image(image);
        return delta;
    }
}

cPatronJob::cPatronJob() : cSimpleJob(JOB_PATRONMISTRESS, "PatronMistress.xml") {
}

void cPatronJob::load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) {
    cSimpleJob::load_from_xml_internal(source, file_name);
    const auto* evenings = source.FirstChildElement("Evenings");
    if (!evenings) throw std::runtime_error("PatronMistress.xml has no <Evenings>");
    for (const auto& el : IterateChildElements(*evenings, "Evening")) {
        const EEvening evening = evening_id(GetStringAttribute(el, "Name"));
        m_Evenings[static_cast<int>(evening)].load(el, "job." + file_name + "." + evening_key(evening));
    }
}

double cPatronJob::evening_performance(const sGirl& girl, EEvening evening, bool estimate, int bed_skill) const {
    const auto& data = m_Evenings[static_cast<int>(evening)];
    if (bed_skill >= 0) return data.eval(girl, estimate, (float)bed_skill, BED_SKILL_WEIGHT);
    return data.eval(girl, estimate);
}

void cPatronJob::make_summary_message(cGirlShift& shift) const {
    if (shift.is_night_shift()) cSimpleJob::make_summary_message(shift);
}

bool cPatronJob::CheckCanWork(cGirlShift& shift) const {
    auto& girl = shift.girl();
    if (g_Game->patrons().contract_of(girl.GetID())) return true;
    shift.add_text("no-patron");
    // nobody pays for her any more: she rests until you give her other work
    g_Game->patrons().end(girl.GetID());
    return false;
}

void cPatronJob::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    auto& book = g_Game->patrons();
    const sContract* contract = book.contract_of(girl.GetID());
    const sPatron* patron = contract ? cPatrons::patron(contract->Patron) : nullptr;
    if (!patron) return;
    sWords w = words_for(*patron);

    // the day: the baths, the dressmaker and some sleep
    if (!shift.is_night_shift()) {
        say(shift, "day", w);
        girl.tiredness(-shift.uniform(5, 15));
        shift.set_image(EImageBaseType::BATH);
        return;
    }

    int satisfaction = contract->Satisfaction;
    if (girl.health() < UNWELL_HEALTH) {
        say(shift, "unwell", w);
        satisfaction += ABSENT_SATISFACTION;
        book.record_week(girl.GetID(), satisfaction, 0);
        shift.set_image(EImageBaseType::BED);
        return;
    }

    // two or three evenings, each of a kind his taste picks
    int total = 0;
    for (int weight : patron->Weights) total += std::max(0, weight);
    const int evenings = 2 + (shift.chance(50) ? 1 : 0);
    for (int i = 0; i < evenings && total > 0; ++i) {
        int roll = shift.uniform(1, total);
        EEvening evening = EEvening::COMPANY;
        for (int k = 0; k < NUM_EVENINGS; ++k) {
            roll -= std::max(0, patron->Weights[k]);
            if (roll <= 0) { evening = static_cast<EEvening>(k); break; }
        }
        satisfaction += spend_evening(*this, girl, shift, *patron, evening, m_Demand);
        satisfaction = std::max(0, std::min(100, satisfaction));
        // each evening is a message of its own, with its picture; the last one also gets his verdict
        if (i + 1 < evenings) shift.generate_event();
    }

    const int grade = establishment::grade_of(expected_performance(girl, *patron));
    const int pay = weekly_pay(*patron, grade, satisfaction);
    shift.data().Earnings += pay;
    w.Pay = std::to_string(pay);
    w.Mood = mood_text(satisfaction);
    shift.add_literal("\n\n");
    say(shift, "summary", w);
    book.record_week(girl.GetID(), satisfaction, pay);
}
