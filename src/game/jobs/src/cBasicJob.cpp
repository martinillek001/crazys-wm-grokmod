/*
 * Copyright 2019-2023, The Pink Petal Development Team.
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

#include <cstdlib>
#include <sstream>
#include "cBasicJob.h"
#include "xml/util.h"
#include "traits/ITraitsManager.h"
#include "character/sGirl.h"
#include "cGirls.h"
#include "FreedomFight.h"
#include "Gladiators.h"
#include "League.h"
#include "CLog.h"
#include "utils/string.hpp"
#include "IGame.h"
#include "cJobManager.h"
#include "character/lust.h"
#include "buildings/cBuilding.h"
#include "combat/combat.h"
#include "character/cCustomers.h"
#include "xml/getattr.h"

namespace settings {
    extern const char* USER_SHOW_NUMBERS;
}

double cBasicJob::GetPerformance(const sGirl& girl, bool estimate) const {
    if(get_info().FreeOnly && girl.is_slave()) return -1000;
    return m_PerformanceData.eval(girl, estimate);
}

cBasicJob::cBasicJob(JOBS job, std::string xml_file) :
    cGenericJob(job, std::move(xml_file)) {
}

cBasicJob::~cBasicJob() = default;

namespace {
    /// a shift has to be this much better or worse than an ordinary one before she learns from it
    constexpr int ENJOYMENT_LEARN_MARGIN = 15;
}

void cBasicJob::update_enjoyment_of(cGirlShift& shift, EActivity action, int change_chance) const {
    // She learns from the shifts that stand out: one she enjoyed clearly more than an ordinary shift of this job
    // (happy, rested, well done, a good event) makes her like the activity more, one she enjoyed clearly less
    // (tired, unhappy, badly done, a bad event) makes her like it less. An ordinary shift changes nothing, so the job's
    // base enjoyment and the gap between her happiness and 75 no longer drag every girl down shift by shift.
    auto& girl = shift.girl();
    int old_enjoyment = girl.enjoyment(action);
    int enjoyment = shift.data().Enjoyment;
    int ordinary = NeutralEnjoyment(girl);
    int gap = enjoyment - ordinary;
    shift.data().DebugMessage << "Enjoyment of " << get_activity_name(action) << ": " << enjoyment << " [ordinary "
                              << ordinary << ", likes it " << old_enjoyment << "]\n";
    if(std::abs(gap) <= ENJOYMENT_LEARN_MARGIN) return;

    int delta = std::min(4, 1 + (std::abs(gap) - ENJOYMENT_LEARN_MARGIN) / 4);
    change_chance += 5 * delta;
    bool better = gap > 0;
    shift.data().DebugMessage << " Chance to " << (better ? "increase" : "decrease") << ": " << change_chance
                              << "%, range " << std::max(1, delta / 2) << " - " << delta * 2 << "\n";
    if(!shift.chance(change_chance)) return;

    int amount = shift.uniform(std::max(1, delta / 2), delta * 2);
    girl.enjoyment(action, better ? amount : -amount);
    if(girl.enjoyment(action) == old_enjoyment) return;      // already at the limit

    std::stringstream msg;
    msg << "${name} " << (better ? "had fun" : "disliked") << " working today";
    if(get_setting_bool(settings::USER_SHOW_NUMBERS)) msg << " (" << enjoyment << ")";
    msg << ", and now enjoys " << get_activity_descr(action) << " a little " << (better ? "more" : "less");
    if(get_setting_bool(settings::USER_SHOW_NUMBERS)) msg << " (" << old_enjoyment << " -> " << girl.enjoyment(action) << ")";
    msg << ".\n";
    girl.AddMessage(msg.str(), EImageBaseType::PROFILE, better ? EEventType::EVENT_GOODNEWS : EEventType::EVENT_WARNING);
}

void cBasicJob::apply_gains(cGirlShift& shift) const {
    auto& girl = shift.girl();

    m_Gains.apply(shift, shift_practice(shift));

    // add messages for how much she enjoys the job
    if (shift.data().Enjoyment <= -66 && has_text("enjoy.hate")) {
        shift.add_line("enjoy.hate");
    } else if (shift.data().Enjoyment <= -33) {
        if(has_text("enjoy.dislike")) { shift.add_line("enjoy.dislike"); }
    } else if (shift.data().Enjoyment <= 33) {
        if(has_text("enjoy.neutral")) { shift.add_line("enjoy.neutral"); }
    } else if (shift.data().Enjoyment > 66 && has_text("enjoy.love")) {
        shift.add_line("enjoy.love");
    } else if(has_text("enjoy.like")) {
        shift.add_line("enjoy.like");
    }

    if (get_setting_bool(settings::USER_SHOW_NUMBERS)) {
        shift.data().EventMessage << "(Shift Enjoyment: " << shift.data().Enjoyment << ")\n";
    }

    // gain/lose happiness based on enjoyment. Enjoyment is centred on 0 and takes happiness 75 as neutral
    // (EstimateBasicEnjoyment), so it is compared with her happiness on the same scale. (Compared with the happiness
    // itself, nearly every shift of a happy girl cost 2 happiness.)
    int mood = girl.happiness() - 75;
    if(shift.data().Enjoyment > mood + 25) {
        if(shift.data().Enjoyment > mood + 50) {
            shift.data().DebugMessage << " +3 happy due to enjoyment.\n";
            girl.happiness(3);
        } else {
            shift.data().DebugMessage << " +2 happy due to enjoyment.\n";
            girl.happiness(2);
        }
    } else if(shift.data().Enjoyment < mood - 33) {
        shift.data().DebugMessage << " -2 happy due to enjoyment.\n";
        girl.happiness(-2);
    }

    if(shift.data().Enjoyment < -50) {
        shift.data().DebugMessage << " -1 love due to enjoyment.\n";
        girl.pclove(-1);
    } else if(shift.data().Enjoyment > 80 && girl.pclove() < 50) {
        shift.data().DebugMessage << " +1 love due to enjoyment.\n";
        girl.pclove(1);
    }

    if(m_Info.PrimaryAction != EActivity::GENERIC) {
        if(m_Info.SecondaryAction != EActivity::GENERIC) {
            update_enjoyment_of(shift, m_Info.PrimaryAction, 25);
            update_enjoyment_of(shift, m_Info.SecondaryAction, 5);
        } else {
            update_enjoyment_of(shift, m_Info.PrimaryAction, 33);
        }
    } else {
        shift.data().DebugMessage << " No primary action, so no enjoyment based updates.\n";
    }
}

void cBasicJob::load_from_xml_internal(const tinyxml2::XMLElement& job_data, const std::string& file_name) {
    std::string prefix = "job." + file_name;

    // Performance Criteria
    const auto* performance_el = job_data.FirstChildElement("Performance");
    if (performance_el) {
        m_PerformanceData.load(*performance_el, prefix);
    }

    // Gains
    const auto* gains_el = job_data.FirstChildElement("Gains");
    if (gains_el) {
        m_Gains.load(*gains_el);
    }

    // Modifiers
    const auto* modifiers_el = job_data.FirstChildElement("Modifiers");
    if (modifiers_el) {
        // TODO automatically prefix with the jobs name, and allow for loading "local" modifiers
        // which start with .
        g_Game->traits().load_modifiers(*modifiers_el, prefix);
    }

    const auto* config_el = job_data.FirstChildElement("Config");
    if (config_el) {
        // what the job asks of her (see willingness.h): intensity level 0..4, extra threshold, extreme, danger
        const auto* will_el = config_el->FirstChildElement("Willingness");
        if(will_el) {
            m_Demand.Level = will_el->IntAttribute("Level", 0);
            m_Demand.Extra = will_el->IntAttribute("Threshold", 0);
            m_Demand.Extreme = will_el->BoolAttribute("Extreme", false);
            m_Demand.Danger = will_el->IntAttribute("Danger", 0);
        }

        const auto* li_el = config_el->FirstChildElement("Pleasure");
        if(li_el) {
            m_Pleasure.Amount = GetIntAttribute(*li_el, "Amount");
            m_Pleasure.SkillMin = li_el->IntAttribute("SkillMin", 0);
            m_Pleasure.BaseValue = GetIntAttribute(*li_el, "BaseValue");
            m_Pleasure.Skill = get_skill_id(GetStringAttribute(*li_el, "Skill"));
        }

        load_from_xml_callback(*config_el);
    }
}

void cBasicJob::InitWork(cGirlShift& shift) const {
    auto& girl = shift.girl();
    shift.data().Performance = GetPerformance(girl, false);
    shift.data().Enjoyment = CalculateBasicEnjoyment(shift);

    shift.data().DebugMessage <<  "Initial Performance: " <<  shift.data().Performance  << "\n";
    shift.data().DebugMessage <<  "Initial Enjoyment: " <<  shift.data().Enjoyment << "\n";

    // TODO Salary-based enjoyment
    int delta_enjoy = 0;
    if(shift.performance() < 50) {
        delta_enjoy -= shift.uniform(4, 10);
    } else if(shift.performance() < 100) {
        delta_enjoy -= shift.uniform(2, 6);
    } else if(shift.performance() >= 185) {         // grade A and better
        delta_enjoy += shift.uniform(2, 6);
    } else if(shift.performance() >= 145) {         // grade B
        delta_enjoy += shift.uniform(1, 3);
    }

    shift.data().Enjoyment += delta_enjoy;
    // TODO modification of performance based on salary, obedience, and enjoyment
    // TODO modification based on whether she only does this because she is afraid of you
}

bool cBasicJob::check_refuse_action(cGirlShift& shift, EActivity action) const {
    if (shift.girl().disobey_check(action, job()))
    {
        shift.add_text("refuse");
        return true;
    }
    return false;
}

void cBasicJob::add_performance_text(cGirlShift& shift, cGirlShift::LocalSubstitutions subs) const {
    shift.add_text(performance_based_lookup(
            shift, "work.worst", "work.bad", "work.ok", "work.good", "work.great", "work.perfect"), std::move(subs)
            );
    shift.add_literal("\n\n");
}

int cBasicJob::get_performance_class(int performance) {
    if (performance >= 245) { return 5; }
    else if (performance >= 185) { return 4; }
    else if (performance >= 145) { return 3; }
    else if (performance >= 100) { return 2; }
    else if (performance >= 70) { return 1; }
    else { return 0;}
}

void cBasicJob::shift_enjoyment(cGirlShift& shift, bool security) const {
    shift.add_literal("\n");
    int roll = shift.d100();
    if(security) {
        roll -= std::min(10, shift.building().m_SecurityLevel / 10);
        if (roll <= 8 && shift.chance(50)) {
            //roll += shift.consume_resource(SecurityAmountId, 9 - roll);
        }
    }

    if (roll <= 8) {
        if(has_text("shift.bad")) {
            shift.add_text("shift.bad");
        }
        shift.data().Enjoyment -= shift.uniform(1, 4);
        if(security) {
            //shift.provide_resource(TroubleAmountId, 5);
        }
    } else if (roll <= 80) {
        if(has_text("shift.neutral")) {
            shift.add_text("shift.neutral");
        }
    } else {
        if(has_text("shift.good")) {
            shift.add_text("shift.good");
        }
        shift.data().Enjoyment += shift.uniform(1, 4);
    }
}

void cBasicJob::on_post_shift(cGirlShift& shift) const {
    if (shift.data().Refused == ECheckWorkResult::REFUSES) {
        shift.girl().AddMessage("${name} refused to work so she made no money.", EImageBaseType::PROFILE, EVENT_SUMMARY);
    } else if (shift.data().Refused != ECheckWorkResult::ACCEPTS) {
        shift.girl().AddMessage("${name} did not work so she made no money.", EImageBaseType::PROFILE, EVENT_SUMMARY);
    } else {
        make_summary_message(shift);
        apply_gains(shift);
        shift.generate_event();
    }
}


void cBasicJob::make_summary_message(cGirlShift& shift) const {
// TODO check that there is no partial event left.
    auto& ss = shift.data().EventMessage;
    shift.data().EventImage = EImageBaseType::PROFILE;
    shift.data().EventType = EEventType::EVENT_SUMMARY;
    //brothel->m_Fame += girl.fame();
    auto money_data = job_manager().CalculatePay(shift.data());

    if(money_data.Earnings > 0 || money_data.Tips > 0) {
        ss << "${name} made " << money_data.Earnings;
        if (money_data.Tips != 0) {
            ss << " and " << money_data.Tips << " in tips. ";
        } else {
            ss << " gold. ";
        }
    }

    if(shift.data().Cost > 0) {
        ss << "She spent " << shift.data().Cost << " gold on supplies and ingredients. ";
    }
    if (money_data.Wages > 0) ss << "You paid her a salary of " << money_data.Wages << ". ";
    ss << "In total, she got " << money_data.GirlGets << " gold and you ";
    if(money_data.PlayerGets > 0) {
        ss << "got " << money_data.PlayerGets << " gold.";
    } else {
        ss << "spent " << -money_data.PlayerGets << " gold.";
    }

    ss << "\n\n";
}


int sigmoid(int value, int threshold, int width, int amount) {
    auto v = static_cast<float>(value - threshold) / static_cast<float>(width);
    return static_cast<int>(static_cast<float>(amount) / (std::exp(-v) + 1.f));
}

willingness::sResult cBasicJob::evaluate_willingness(const sGirl& girl) const {
    auto demand = demand_for(girl);
    if(demand.Primary == EActivity::GENERIC) {
        demand.Primary = m_Info.PrimaryAction;
        demand.Secondary = m_Info.SecondaryAction;
    }
    return willingness::evaluate(girl, demand);
}

float cBasicJob::horny_refuse_chance(const sGirl& girl) const {
    // a very horny girl may masturbate instead of working, unless the job itself is about sex
    if(m_Info.PrimaryAction == EActivity::FUCKING || m_Info.SecondaryAction == EActivity::FUCKING)
        return 0.f;
    if(girl.lust() <= 80)
        return 0.f;
    return 0.33f * chance_horny_private(girl, ESexParticipants::SOLO, SKILL_LESBIAN, true).as_ratio();
}

int cBasicJob::EstimateRefuseChance(const sGirl& girl) const {
    return EstimateRefusal(girl).Chance;
}

IGenericJob::sRefusalEstimate cBasicJob::EstimateRefusal(const sGirl& girl) const {
    auto result = evaluate_willingness(girl);
    sRefusalEstimate estimate;
    if (never_refuses(girl)) {
        estimate.Chance = 0;
        estimate.Reason = freedom::promised(girl) ? "fights for her freedom" : "loyal to you";
        return estimate;
    }
    float horny = horny_refuse_chance(girl);
    if(willingness::is_forced(girl)) {
        // she does not refuse, but working against her will makes her unhappy
        estimate.Chance = static_cast<int>(std::lround(100.f * horny));
        double missing = result.MissingExact + result.FearMissing;
        estimate.Forced = missing > 0;
        if(estimate.Forced) {
            std::stringstream text;
            text.precision(1);
            text << std::fixed << "forced, -" << 0.2 * missing << " happiness a shift";
            estimate.Reason = text.str();
        }
        return estimate;
    }
    float obey = (1.f - result.Chance / 100.f) * (1.f - horny);
    estimate.Chance = static_cast<int>(std::lround(100.f * (1.f - obey)));
    if(result.Chance > 0) {
        estimate.Reason = willingness::reason_text(result.Reason);
    } else if(estimate.Chance > 0) {
        estimate.Reason = "too horny (lust)";
    }
    return estimate;
}

bool cBasicJob::never_refuses(const sGirl& girl) const {
    return gladiators::is_fight(job()) && (freedom::promised(girl) || g_Game->league().transfers().loyal(girl));
}

void cBasicJob::disobey_check(cGirlShift& shift) const {
    auto& girl = shift.girl();
    if (never_refuses(girl)) {
        shift.set_result(ECheckWorkResult::ACCEPTS);
        return;
    }
    auto result = evaluate_willingness(girl);

    if(get_setting_bool(settings::USER_SHOW_NUMBERS)) {
        auto& dbg = shift.data().DebugMessage;
        dbg << "Willingness: " << result.Score << " / " << result.Threshold << " (level " << demand_for(girl).Level << ")\n";
        dbg << " obedience " << result.Obedience << ", happiness " << result.Happiness << ", love/fear " << result.Bond
            << ", spirit " << result.Spirit << ", enjoyment " << result.Enjoyment << ", lust " << result.Lust
            << ", traits " << result.Traits << ", exhausted " << result.Exhausted << "; dignity +" << result.Dignity << "\n";
        dbg << " Refuse: " << result.WillChance << "%";
        if(m_Demand.Danger > 0) {
            dbg << ", fear: " << result.FearChance << "% [courage " << result.Courage << " / danger " << m_Demand.Danger << "]";
        }
        dbg << ", horny: " << static_cast<int>(100.f * horny_refuse_chance(girl)) << "%\n";
    }

    if(willingness::is_forced(girl) && result.MissingExact + result.FearMissing > 0) {
        int lost = willingness::apply_forced_cost(girl, result);
        shift.data().DebugMessage << "Forced to work against her will: -" << lost << " happiness.\n";
        shift.add_literal("${name} did not want to work as a ${job-title}, but you made her. ");
    } else if(shift.chance(result.FearChance)) {
        shift.set_result(ECheckWorkResult::REFUSE_FEAR);
        shift.data().DebugMessage << "Disobey due to fear.\n";
        if(shift.chance(10)) {
            girl.pclove(-2);
            girl.pcfear(-1);
        }
        return;
    } else if(shift.chance(result.WillChance)) {
        switch(result.Reason) {
            case willingness::EReason::DIGNITY:
                shift.set_result(ECheckWorkResult::REFUSE_DIGNITY);
                if(shift.chance(10)) {
                    girl.dignity(-1);
                    girl.pclove(-2);
                }
                girl.happiness(-1);
                break;
            case willingness::EReason::HATE:
                shift.set_result(ECheckWorkResult::REFUSE_HATE);
                if(shift.chance(10)) {
                    girl.pclove(1);
                }
                girl.happiness(1);
                break;
            default:
                shift.set_result(ECheckWorkResult::REFUSES);
                if(shift.chance(10)) {
                    girl.pclove(-1);
                }
                break;
        }
        shift.data().DebugMessage << "Disobey: " << willingness::reason_text(result.Reason) << "\n";
        return;
    }

    if(shift.chance(100.f * horny_refuse_chance(girl))) {
        // Her lust got the better of her
        shift.data().DebugMessage << "Disobey due to horniness.\n";
        shift.set_result(ECheckWorkResult::REFUSE_HORNY);
        return;
    }

    // Note: obedience is not changed here any more. Refusing does not lower it, and working builds up
    // her work habit, which is applied once per week (see obedience::update_weekly).
    // doing things against her wishes uses up pc-love
    if(!willingness::is_forced(girl) && shift.chance(result.WillChance + result.FearChance)) {
        girl.pclove(-1);
    }
    shift.set_result(ECheckWorkResult::ACCEPTS);
}

bool cBasicJob::CheckRefuseWork(cGirlShift& shift) const {
    disobey_check(shift);

    auto refuse_with_text = [&](const char* text, const char* fallback){
        if(has_text(text)) {
            shift.add_text(text);
        } else if (has_text("refuse")) {
            shift.add_text("refuse");
        } else {
            shift.add_literal(fallback);
        }
    };

    switch(shift.data().Refused) {
        case ECheckWorkResult::REFUSE_FEAR:
            refuse_with_text("refuse.fear", "${name} refused to work as a ${job-title} to${shift} because she is afraid of this job.");
            break;
        case ECheckWorkResult::REFUSE_DIGNITY:
            refuse_with_text("refuse.dignity", "${name} refused to work as a ${job-title} to${shift} because she thinks this job is beneath her.");
            break;
        case ECheckWorkResult::REFUSE_HATE:
            refuse_with_text("refuse.hate", "${name} refused to do what you ordered and work as a ${job-title} to${shift} because she hates you.");
            break;
        case ECheckWorkResult::REFUSE_HORNY:
            refuse_with_text("refuse.horny", "${name}'s lust got the better of her to${shift}, and she masturbated instead of working as a ${job-title} .");
            shift.girl().lust_release_regular();
            shift.set_image(EImagePresets::MASTURBATE);
            break;
        case ECheckWorkResult::REFUSES:
            refuse_with_text("refuse.generic", "${name} refused to work as a ${job-title} to${shift}.");
            break;
        default:
            break;
    }

    return shift.data().Refused != ECheckWorkResult::ACCEPTS;
}

/*
void cBasicJob::customer_attempts_violence() const {
    if(chance_capped(sigmoid(active_shift().building().TroubleLevel(), 100, 20, 20))) {
        // bad event initiated
        // first possibility: dissuade by mere presence
        if(chance(50) && try_consume_resource(SecurityAmountId, 25)) {
            add_text("security.dissuaded");
        } else if(auto SecGuard = request_interaction(SecurityInteractionId)) {
            // security guard helps
            // Most of the rest of this is a copy-paste from customer_rape
            // TODO figure out customer handling here
            sCustomer Attacker;
            Combat combat(ECombatObjective::CAPTURE, ECombatObjective::KILL);
            combat.add_combatant(ECombatSide::ATTACKER, Attacker);
            combat.add_combatant(ECombatSide::DEFENDER, *SecGuard);
            auto result = combat.run(10);

            SecGuard->exp(10);
            if (result == ECombatResult::DEFEAT)  // Security guard wins
            {
                cJobManager::sec_guard_wins_1vs1(active_girl(), SecGuard);
            } else if(result == ECombatResult::DRAW) {
                SecGuard->gain_attribute(SKILL_COMBAT, 1, 2, 50);
                SecGuard->gain_attribute(STAT_CONFIDENCE, 1, 2, 33);
            } else {

            }

        } else {
            // no help
        }
    }
}
 */