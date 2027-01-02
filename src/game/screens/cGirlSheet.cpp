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
#include "cGirlSheet.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <sstream>
#include "Audience.h"
#include "Admirers.h"
#include "ArenaBusiness.h"
#include "Family.h"
#include "ArenaKit.h"
#include "FreedomFight.h"
#include "Gladiators.h"
#include "Kitchen.h"
#include "League.h"
#include "Races.h"
#include "Stable.h"
#include "IGame.h"
#include "Stamina.h"
#include "Prison.h"
#include "cGirls.h"
#include "cTariff.h"
#include "cGangManager.hpp"
#include "Patrons.h"
#include "buildings/cBuilding.h"
#include "character/sGirl.h"
#include "character/predicates.h"
#include "jobs/cJobManager.h"
#include "interface/cNineSlice.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "interface/cInterfaceObject.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"

using namespace kit_color;

namespace settings {
    extern const char* USER_SHOW_NUMBERS;
}

sColor sheet_tone_color(ESheetTone tone) {
    switch (tone) {
        case ESheetTone::GOOD:    return GAIN;
        case ESheetTone::WARNING: return WARN;
        case ESheetTone::DANGER:  return LOSS;
        case ESheetTone::INFO:    return INFO;
        case ESheetTone::BRASS:   return BRASS;
        case ESheetTone::MUTED:   return TEXT_500;
        case ESheetTone::NEUTRAL: break;
    }
    return TEXT_100;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Filling in the sheet
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    const char* const DOT = " \xC2\xB7 ";

    std::string capitalized(std::string text) {
        if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
        return text;
    }

    std::string weeks(int count) {
        return std::to_string(count) + (count == 1 ? " week" : " weeks");
    }

    /// How full a bar is. A value that may be below zero counts from zero, on both sides.
    float fraction_of(int value, int min, int max) {
        if (min < 0 && max > 0) return std::clamp((float)value / (float)(value < 0 ? min : max), 0.f, 1.f);
        if (max <= min) return 0.f;
        return std::clamp((float)(value - min) / (float)(max - min), 0.f, 1.f);
    }

    int change_of(const sGirl& girl, STATS stat) {
        auto found = girl.m_last_stats.find(stat);
        return found == girl.m_last_stats.end() ? 0 : girl.get_stat(stat) - found->second;
    }

    int change_of(const sGirl& girl, SKILLS skill) {
        auto found = girl.m_last_skills.find(skill);
        return found == girl.m_last_skills.end() ? 0 : girl.get_skill(skill) - found->second;
    }

    /// Health and happiness: low is bad.
    ESheetTone level_tone(int value) {
        if (value <= 30) return ESheetTone::DANGER;
        if (value <= 60) return ESheetTone::WARNING;
        return ESheetTone::GOOD;
    }

    sSheetRow fact(std::string label, std::string value, ESheetTone tone = ESheetTone::NEUTRAL,
                   std::string tooltip = {}) {
        sSheetRow row;
        row.kind = sSheetRow::FACT;
        row.label = std::move(label);
        row.value = std::move(value);
        row.tone = tone;
        row.tooltip = std::move(tooltip);
        return row;
    }

    sSheetRow text_row(std::string text) {
        sSheetRow row;
        row.kind = sSheetRow::TEXT;
        row.label = std::move(text);
        return row;
    }

    sSheetRow stat_bar(const sGirl& girl, STATS stat, std::string label, ESheetTone tone = ESheetTone::INFO) {
        const auto& info = get_all_stats()[stat];
        const int value = girl.get_stat(stat);
        sSheetRow row;
        row.kind = sSheetRow::BAR;
        row.label = std::move(label);
        row.value = std::to_string(value);
        row.change = change_of(girl, stat);
        row.fraction = fraction_of(value, info.Min, info.Max);
        row.tone = value < 0 ? ESheetTone::MUTED : tone;     // a darker bar
        return row;
    }

    sSheetRow skill_bar(const sGirl& girl, SKILLS skill, std::string label, ESheetTone tone) {
        const auto& info = get_all_skills()[skill];
        const int value = girl.get_skill(skill);
        const int cap = g_Game->get_skill_cap(skill, girl);
        sSheetRow row;
        row.kind = sSheetRow::BAR;
        row.label = std::move(label);
        row.value = std::to_string(value);
        row.change = change_of(girl, skill);
        row.fraction = fraction_of(value, info.Min, info.Max);
        row.tone = tone;
        if (cap < info.Max) {
            row.cap = fraction_of(cap, info.Min, info.Max);
            row.tooltip = "Her cap is " + std::to_string(cap) + ": training and events cannot make her better at this "
                          "for now. The cap depends on her level, other stats, skills and traits. Practice in a job "
                          "whose main skill this is still raises it, up to 90.";
        }
        return row;
    }

    sSheetSection overview_status(sGirl& girl, bool purchase) {
        sSheetSection status;
        if (girl.is_illegal_slave()) {
            status.chips.push_back({"Slave", ESheetTone::INFO, "She is branded a slave."});
            status.chips.push_back({"No papers", ESheetTone::DANGER,
                                    girl.m_HidesFrom.empty()
                                    ? "You branded her yourself, against the law. A raid may set her free and fine you; "
                                      "she sells for half. Papers cost half her price at the slave market."
                                    : "A raid may find her and fine you; she sells for half. Papers cost half her price at "
                                      "the slave market, and settle the matter with her owner."});
            if (!girl.m_HidesFrom.empty()) {
                status.chips.push_back({"Runaway", ESheetTone::DANGER, "She ran away from " + girl.m_HidesFrom + ", who looks for her. "
                                        "Fewer people see her in your house than in another building."});
            }
        } else if (girl.is_slave()) {
            const char* why = girl.m_SlaveOrigin == ESlaveOrigin::DEBT ? "She is a debt slave, for good, with papers."
                            : girl.m_SlaveOrigin == ESlaveOrigin::PENAL ? "She was sentenced to slavery for a crime, with papers."
                            : "She is branded a slave, with papers.";
            status.chips.push_back({"Slave", ESheetTone::INFO, why});
        }
        else status.chips.push_back({"Free", ESheetTone::MUTED, "She is not a slave."});
        if (girl.is_slave() && girl.m_FromPrison) {
            status.chips.push_back({"From prison", ESheetTone::MUTED,
                                    "You bought her in the town prison. She sells for three quarters of her price."});
        }
        if (audience::is_ward(girl)) {
            const auto& ward = g_Game->audiences().ward();
            status.chips.push_back({"A lord's maid", ESheetTone::INFO, "She belongs to the household of " + ward.Lord +
                                    ", who comes for her in " + std::to_string(ward.WeeksLeft) + (ward.WeeksLeft == 1 ? " week" : " weeks") +
                                    " and pays you by her manners, the average of refinement and charisma. They are at " +
                                    std::to_string(audience::manners(girl)) + " now."});
        }
        if (!purchase) {
            const std::string evenings = "You have spent " + std::to_string(girl.m_Evenings) +
                                         (girl.m_Evenings == 1 ? " evening" : " evenings") + " together.";
            if (family::is_wife(girl)) {
                status.chips.push_back({"Your wife", ESheetTone::BRASS, evenings + " Her position in your house is beside the others. "
                                        "If she works for customers, you lose her love and the church. To part, talk to her about it."});
            }
            if (family::is_favourite(girl)) {
                status.chips.push_back({"Your favourite", ESheetTone::BRASS, evenings + " She has the best room of your house, and an evening "
                                        "with her costs you no more than the talk."});
            } else if (girl.m_Evenings > 0 && !family::is_wife(girl)) {
                status.chips.push_back({std::to_string(girl.m_Evenings) + (girl.m_Evenings == 1 ? " evening" : " evenings") + " with you",
                                        ESheetTone::MUTED, "After " + std::to_string(family::FAVOURITE_EVENINGS) + " she may be your "
                                        "favourite, after " + std::to_string(family::WEDDING_EVENINGS) + " a free girl may marry you."});
            }
            if (g_Game->family().leaving(girl)) {
                status.chips.push_back({"Leaves you", ESheetTone::WARNING, "She has packed her things and leaves at the end of the week."});
            }
        }
        if (prison::in_debt(girl)) {
            status.chips.push_back({"Works off " + std::to_string(girl.m_PrisonDebt) + " gold", ESheetTone::WARNING,
                                    "You paid her fine or her debt. Her wage and her share of the earnings go to "
                                    "you until she has worked it off. Then she stays if her happiness is at least " +
                                    std::to_string(prison::STAYS_HAPPINESS) + ", or leaves."});
        }
        if (girl.m_TimesTortured > 0) {
            status.chips.push_back({"Tortured " + std::to_string(girl.m_TimesTortured) + "\u00d7", ESheetTone::DANGER,
                                    "From the third time on, torture may leave lasting harm; from the sixth her will "
                                    "stays broken for good."});
        }
        if (is_virgin(girl)) status.chips.push_back({"Virgin", ESheetTone::INFO, ""});
        if (purchase) {
            // what a buyer sees, as in the old text
            if (is_addict(girl)) status.chips.push_back({"Addicted", ESheetTone::DANGER, "She has an addiction."});
            if (has_disease(girl)) status.chips.push_back({"Diseased", ESheetTone::DANGER, "She has a disease."});
            return status;
        }

        const int to_go = girl.get_preg_duration() - girl.m_WeeksPreg;
        if (girl.has_status(STATUS_PREGNANT)) {
            status.chips.push_back({std::string("Pregnant") + DOT + "due in " + weeks(to_go), ESheetTone::WARNING, ""});
        } else if (girl.has_status(STATUS_PREGNANT_BY_PLAYER)) {
            status.chips.push_back({std::string("Pregnant with your child") + DOT + "due in " + weeks(to_go),
                                    ESheetTone::WARNING, ""});
        } else if (girl.m_PregCooldown != 0) {
            status.chips.push_back({std::string("Can't get pregnant") + DOT + weeks(girl.m_PregCooldown),
                                    ESheetTone::MUTED, ""});
        }

        if (is_addict(girl)) status.chips.push_back({"Addicted", ESheetTone::DANGER, "She has an addiction."});
        if (has_disease(girl)) status.chips.push_back({"Diseased", ESheetTone::DANGER, "She has a disease."});
        if (girl.has_status(STATUS_BADLY_POISONED)) status.chips.push_back({"Badly poisoned", ESheetTone::DANGER, ""});
        else if (girl.has_status(STATUS_POISONED)) status.chips.push_back({"Poisoned", ESheetTone::DANGER, ""});
        if (girl.is_resting() && !girl.was_resting() && girl.m_PrevDayJob != 255 && girl.m_PrevNightJob != 255) {
            status.chips.push_back({"Resting", ESheetTone::WARNING,
                                    "Off work, resting due to tiredness. Stored day job: " +
                                    g_Game->job_manager().get_job_name(girl.m_PrevDayJob) + ". Stored night job: " +
                                    g_Game->job_manager().get_job_name(girl.m_PrevNightJob) + "."});
        }

        const int level = girl.level();
        const int exp = girl.exp();
        const int needed = cGirls::GetRequiredXP(girl);
        sSheetRow row;
        row.kind = sSheetRow::BAR;
        row.label = "Level " + std::to_string(level);
        row.value = std::to_string(exp) + " / " + std::to_string(needed) + " XP";
        row.fraction = needed > 0 ? std::clamp((float)exp / (float)needed, 0.f, 1.f) : 0.f;
        row.tone = ESheetTone::BRASS;
        row.tooltip = "She needs " + std::to_string(std::max(0, needed - exp)) + " more experience for level " +
                      std::to_string(level + 1) + ".";
        status.rows.push_back(row);
        return status;
    }

    /// Her traits as chips, for screens without a list of their own.
    sSheetSection traits_section(const sGirl& girl) {
        sSheetSection traits;
        traits.title = "Traits";
        traits.icon = "star";
        for (const auto& info : girl.get_trait_info()) {
            if (!info.active || !info.trait) continue;
            std::string label = info.trait->display_name();
            if (info.remaining_time > 0) label += " (" + std::to_string(info.remaining_time) + ")";
            traits.chips.push_back({label, info.type == sTraitInfo::DYNAMIC ? ESheetTone::INFO : ESheetTone::MUTED,
                                    info.trait->desc()});
        }
        if (traits.chips.empty()) traits.rows.push_back(text_row("None."));
        return traits;
    }

    /// How she fights in the arena: for a girl who lives there or who has fought there.
    /// What a woman of the fights or of the races wants, and her contract.
    void add_terms(sSheetSection& section, const league::sWoman& woman, const sGirl& girl) {
        const auto& league = g_Game->league();
        if (const auto& terms = woman.Terms; league.owner(woman) == league::EOwner::PLAYER && terms.Wish) {
            const auto& transfers = league.transfers();
            const bool has = transfers.fulfils(terms.Wish, woman);
            section.rows.push_back(fact("Wants", transfers::short_wish(terms.Wish) + (has ? ": has it" : ": does not have it"), has ? ESheetTone::GOOD : ESheetTone::NEUTRAL,
                                      capitalized(transfers.wish_text(terms.Wish, woman)) + (girl.is_slave()
                                      ? ". A slave out of the leagues who has it obeys more and is happier each week."
                                      : ". A free woman of the silver or the gold league who does not have it and has no contract can be lured away by a rival.")));
            if (terms.End) {
                const int left = std::max(1, terms.End - static_cast<int>(g_Game->get_weeks_played()));
                section.rows.push_back(fact("Contract", std::to_string(left) + (left == 1 ? " week left" : " weeks left"), left <= transfers::NOTICE_WEEKS ? ESheetTone::WARNING : ESheetTone::NEUTRAL,
                                          "No rival can lure her away until it ends. The League screen says what the next one costs."));
            }
        }
    }

    /// A racer: what the arena section says of a fighter.
    sSheetSection races_section(const sGirl& girl) {
        auto& races = g_Game->races();
        const auto& her = girl.m_Racing;
        const auto& way = races::data(races::way(girl));
        sSheetSection section;
        section.title = "Races";
        section.icon = "b-arena";
        section.columns = 2;
        sSheetRow experience;
        experience.kind = sSheetRow::BAR;
        experience.label = "Experience";
        experience.value = std::to_string(std::lround(her.Experience));
        experience.fraction = std::clamp(static_cast<float>(her.Experience) / 100.f, 0.f, 1.f);
        experience.tone = ESheetTone::BRASS;
        experience.tooltip = "With no experience she uses half of what she can, with 100 all of it. She learns it only in races, most from a win.";
        section.rows.push_back(experience);
        const auto strength = races::strength(girl);
        section.rows.push_back(fact("Strength", std::to_string(std::lround(strength.total())), ESheetTone::NEUTRAL, strength.text()));
        section.rows.push_back(fact("Drives", capitalized(way.Name), ESheetTone::NEUTRAL, "She " + std::string(way.Does) + " and is at her best " + way.Part + ". It beats who " + races::data(way.Beats).Does + ": " + way.Why));
        section.rows.push_back(fact("Effort", capitalized(races::effort_name(her.Effort))));
        const auto drive = g_Game->stable().drive(girl);
        section.rows.push_back(fact("Horses", drive.Horses.empty() ? "Rented" : std::to_string(std::lround(drive.Quality)), drive.Substitute ? ESheetTone::DANGER : ESheetTone::NEUTRAL,
                                    "She drives " + g_Game->stable().horses_text(girl) + ". The Stables button among the races of the league shows what there is for her."));
        if (her.Races) section.rows.push_back(fact("Races", std::to_string(her.Races) + DOT + std::to_string(her.Wins) + " won"));
        if (const auto* place = races.find(girl)) {
            section.rows.push_back(fact("League", capitalized(league::name(place->League)) + ", " + std::to_string(races.place(*place)) + ".",
                                        place->League < league::QUALIFICATION ? ESheetTone::GOOD : ESheetTone::NEUTRAL,
                                        "Her place among the racers. The League button among the girls of the arena shows all tables."));
            if (!place->Nickname.empty()) section.rows.push_back(fact("Known as", capitalized(place->Nickname), ESheetTone::BRASS, "The crowd calls her so."));
            if (const auto* rival = races.rival(*place)) {
                section.rows.push_back(fact("Rival", rival->Name, ESheetTone::NEUTRAL, "The crowd pays a quarter more when both are in a race."));
            }
            add_terms(section, *place, girl);
            if (const int pay = races.patron_pay(*place)) {
                section.rows.push_back(fact("Patron", patrons::cPatrons::patron(place->Patron)->Name, ESheetTone::GOOD, "Likes her way of driving and pays you " + std::to_string(pay) +
                                            " gold a week, until she goes down into the bronze league or is the third or the last " + std::to_string(races::PATRON_BEHIND) + " times in a row."));
            }
            if (const auto [number, heat] = races.heat_of(*place); number >= 0) {
                section.rows.push_back(fact("Chance", std::to_string(std::max(1L, std::lround(100 * races.chance(*place, heat)))) + " %", ESheetTone::NEUTRAL,
                                            "To win " + races::heat_name(heat.League, number) + " this week. Four women race."));
            }
        }
        if (const int out = gladiators::weeks_wounded(girl)) {
            section.rows.push_back(fact("Wounded", weeks(out) + " more", ESheetTone::DANGER, "The healer does not let her race before."));
        }
        return section;
    }

    bool has_races_section(const sGirl& girl) { return races::planned(girl) || girl.m_Racing.Races > 0; }

    sSheetSection arena_section(sGirl& girl, bool purchase) {
        namespace g = gladiators;
        const auto& her = girl.m_Gladiator;
        const auto style = g::style(girl);
        const double known = g::experience(girl);
        sSheetSection arena;
        arena.title = "Arena";
        arena.icon = "b-arena";
        arena.columns = 2;

        sSheetRow experience;
        experience.kind = sSheetRow::BAR;
        experience.label = "Experience";
        experience.value = std::to_string(std::lround(known));
        experience.fraction = std::clamp((float)known / 100.f, 0.f, 1.f);
        experience.tone = ESheetTone::BRASS;
        experience.tooltip = "With no experience she uses half of what she can, with 100 all of it. She learns in fights, most "
                             "from a win over somebody stronger. Training brings her up to " +
                             std::to_string((int)g::TRAINING_LIMIT) + ".";
        arena.rows.push_back(experience);

        auto strength = g::strength(girl);
        const auto second = g::second_style(girl);
        arena.rows.push_back(fact("Style", capitalized(g::data(style).Name), ESheetTone::NEUTRAL,
                                  "She fights with " + std::string(g::data(style).Fights) + ". Her skills for it are " +
                                  std::to_string(std::lround(strength.Skills)) + " of 100."));
        if (second != g::NO_STYLE) {
            arena.rows.push_back(fact("Also", capitalized(g::data(second).Name), ESheetTone::NEUTRAL,
                                      "Her second style: " + std::string(g::data(second).Fights) + ". Her skills for it are " +
                                      std::to_string(std::lround(g::skills(girl, second))) + " of 100. She takes the better of the two into each fight."));
        }
        if (her.Wins + her.Losses > 0) {
            arena.rows.push_back(fact("Fights", std::to_string(her.Wins) + " won" + DOT + std::to_string(her.Losses) + " lost"));
        }
        if (her.Retired) {
            arena.rows.push_back(fact("Career", "Ended with honours", ESheetTone::BRASS,
                                      "She is in the hall of fame of the arena and does not fight any more. She is a better announcer, "
                                      "guard and recruiter than before, and the best Doctore."));
            return arena;
        }
        if (purchase || !girl.m_Building || girl.m_Building->type() != BuildingType::ARENA) {
            arena.rows.push_back(fact("Strength", std::to_string(std::lround(strength.total())), ESheetTone::NEUTRAL, strength.text()));
            return arena;
        }

        const auto percent = [](double chance) { return std::to_string(std::max(1L, std::lround(100 * chance))) + " %"; };
        auto& league = g_Game->league();
        const auto& other = g::opponent(girl);
        if (const auto* place = league.find(girl)) {
            arena.rows.push_back(fact("League", capitalized(league::name(place->League)) + ", " + std::to_string(league.place(*place)) + ".",
                                      place->League < league::QUALIFICATION ? ESheetTone::GOOD : ESheetTone::NEUTRAL,
                                      "Her place, with " + std::to_string(place->score()) + " points. The League button among the "
                                      "girls of the arena shows all tables."));
            if (!place->Nickname.empty()) arena.rows.push_back(fact("Known as", capitalized(place->Nickname), ESheetTone::BRASS, "The crowd calls her so."));
            if (const auto* rival = league.rival(*place)) {
                arena.rows.push_back(fact("Rival", rival->Name, ESheetTone::NEUTRAL, "The crowd pays a quarter more to see the two fight. An announcer "
                                          "brings them together every fourth week."));
            }
            add_terms(arena, *place, girl);
            if (const int pay = league.patron_pay(*place)) {
                const auto& patron = *patrons::cPatrons::patron(place->Patron);
                const std::string who = patron.Female ? "She" : "He";
                arena.rows.push_back(fact("Patron", patron.Name, ESheetTone::GOOD,
                                          who + " likes her style and pays you " + std::to_string(pay) + " gold a week. " + who + " leaves when she goes down into the "
                                          "bronze league or loses " + std::to_string(league::PATRON_LOSSES) + " fights in a row."));
            }
        }
        if (freedom::promised(girl)) {
            arena.rows.push_back(fact("Freedom", std::to_string(freedom::wins(girl)) + " of " + std::to_string(freedom::WINS) + " wins", ESheetTone::BRASS,
                                      "You have promised her that she is free after so many wins over other women. She never refuses a fight, and all that "
                                      "she earns is yours."));
        }
        if (league.transfers().loyal(girl)) {
            arena.rows.push_back(fact("Freedom", "Won, and loyal to you", ESheetTone::GOOD, "You kept your word and set her free. She stays for good, needs no contract and never refuses a fight."));
        }
        if (kitchen::hearty(girl)) {
            arena.rows.push_back(fact("Food", "Hearty", ESheetTone::GOOD, "Your farm feeds her well: " + std::to_string(kitchen::STRENGTH) + " points of strength, a fifth fewer wounds and bruises, and the big tournament tires her less."));
        }
        if (const int fans = admirers::count(girl)) {
            const auto* business = girl.m_Building ? arena::of(*girl.m_Building) : nullptr;
            const std::string whom = admirers::text(girl), why_not = admirers::why_not(girl);
            const bool goes = business && business->Admirers != admirers::NOBODY && why_not.empty();
            arena.rows.push_back(fact("Admirers", std::to_string(fans), goes ? ESheetTone::GOOD : ESheetTone::NEUTRAL,
                                      (!why_not.empty() ? "She does not meet them now. " + why_not : "After her fight she can meet them: " + whom + ".") +
                                      (business && business->Admirers == admirers::NOBODY ? " You decide it in the setup of the arena." : "")));
        }
        const bool rests = other.Name.empty();
        const auto others = g::EStyle(other.Style);
        if (!rests) strength = g::strength(girl, other);
        const auto fight = g::outlook(girl, JOB_FIGHTARENAGIRLS);
        const auto tone = strength.Advantage > 0 ? ESheetTone::GOOD : strength.Advantage < 0 ? ESheetTone::WARNING : ESheetTone::NEUTRAL;
        arena.rows.push_back(fact("Strength", std::to_string(std::lround(strength.total())), ESheetTone::NEUTRAL,
                                  rests ? strength.text() : "In her next fight."));
        if (rests) {
            arena.rows.push_back(fact("Opponent", "None this week", ESheetTone::NEUTRAL,
                                      "It is the week of the big tournament, and she is not one of the sixteen. She has a rest."));
        } else {
            arena.rows.push_back(fact("Opponent", other.Name + ", " + std::to_string(std::lround(g::strength(other))), tone,
                                      capitalized(g::with_article(others)) + ", " + g::advantage_text(strength.Advantage) + "."));
            arena.rows.push_back(fact("Chance", percent(fight.Wins), ESheetTone::NEUTRAL, "Every fight has a winner."));
        }
        arena.rows.push_back(fact("Tactics", capitalized(g::tactics_text(her.Tactics))));
        static const char* places[] = {"Weapon", "Armor", "Accessory"};
        for (int slot = 0; slot < kit::NUM_SLOTS; ++slot) {
            const std::string order = kit::order_text(girl, kit::ESlot(slot));
            const bool lasts = slot == kit::ACCESSORY && her.Kit.Evenings > 0;
            arena.rows.push_back(fact(places[slot], capitalized(kit::short_text(girl, kit::ESlot(slot))), ESheetTone::NEUTRAL,
                                      capitalized(kit::text(girl, kit::ESlot(slot))) + ". " + (lasts ? "It lasts for " + std::to_string(her.Kit.Evenings) + " more evenings of fights. " : "") +
                                      (order.empty() ? "The Kit button among the girls of the arena shows what there is for her."
                                                     : "Ordered: " + order + ".")));
        }
        if (const int out = g::weeks_wounded(girl)) {
            arena.rows.push_back(fact("Wounded", weeks(out) + " more", ESheetTone::DANGER, "The healer does not let her fight before."));
        } else if (!rests) {
            arena.rows.push_back(fact("Wound risk", percent(fight.Wound), ESheetTone::NEUTRAL,
                                      "A wound keeps her out of the arena for " + weeks(g::WOUND_WEEKS) + ". Nobody dies there."));
        }
        arena.text = "Her strength: " + strength.text() + ".";
        if (!rests && second != g::NO_STYLE) arena.text += " She fights as " + g::with_article(strength.Style) + " this week.";
        const std::string why = rests ? "" : strength.Advantage > 0 ? g::reason(strength.Style, others) : g::reason(others, strength.Style);
        if (!why.empty()) arena.text += "\n" + why;
        if (her.NewStyle >= 0) {
            arena.text += "\nShe learns to be " + g::with_article(g::EStyle(her.NewStyle)) + ": " + weeks(her.StyleWeeks) +
                          " more of fights or training.";
        }
        if (her.Second >= 0 && her.SecondWeeks > 0) {
            const std::string waits = g::second_waits(girl);
            arena.text += "\nShe learns to be " + g::with_article(g::EStyle(her.Second)) + ", too: " + weeks(her.SecondWeeks) + " more of fights or training." +
                          (waits.empty() ? "" : " " + waits);
        }
        return arena;
    }

    bool has_arena_section(const sGirl& girl) {
        // a racer is no fighter, unless she has been one
        return (girl.m_Building && girl.m_Building->type() == BuildingType::ARENA && !races::planned(girl)) || gladiators::experience(girl) > 0;
    }

    sSheetPage overview_page(sGirl& girl, bool purchase) {
        sSheetPage page;
        page.name = "Overview";
        page.sections.push_back(overview_status(girl, purchase));

        if (purchase) {
            sSheetSection glance;
            glance.title = "At a glance";
            glance.icon = "list";
            glance.columns = 2;
            glance.rows.push_back(fact("Level", std::to_string(girl.level())));
            glance.rows.push_back(fact("Age", girl.age() == 100 ? "Unknown" : std::to_string(girl.age())));
            glance.rows.push_back(fact("Looks", std::to_string((girl.beauty() + girl.charisma()) / 2),
                                       ESheetTone::NEUTRAL, "Her beauty and charisma together."));
            glance.rows.push_back(fact("Obedience", std::to_string(girl.obedience())));
            glance.rows.push_back(fact("Constitution", std::to_string(girl.constitution())));
            glance.rows.push_back(fact("Worth", std::to_string(int(g_Game->tariff().slave_price(girl, true))) + " gold"));
            cGirls::UpdateAskPrice(girl, false);
            glance.rows.push_back(fact("Pay per customer", std::to_string(girl.askprice()) + " gold",
                                       ESheetTone::NEUTRAL, "What a customer would pay her on average."));
            page.sections.push_back(glance);
            if (has_races_section(girl)) page.sections.push_back(races_section(girl));
            if (has_arena_section(girl)) page.sections.push_back(arena_section(girl, purchase));
            page.sections.push_back(traits_section(girl));
        }

        if (!purchase) {
        sSheetSection condition;
        condition.title = "Condition";
        condition.icon = "health";
        condition.columns = 2;
        condition.rows.push_back(stat_bar(girl, STAT_HEALTH, "Health", level_tone(girl.health())));
        condition.rows.push_back(stat_bar(girl, STAT_HAPPINESS, "Happiness", level_tone(girl.happiness())));
        const int tired = girl.tiredness();
        sSheetRow tiredness = stat_bar(girl, STAT_TIREDNESS, "Tiredness",
                                       tired >= 80 ? ESheetTone::DANGER : tired >= 60 ? ESheetTone::WARNING
                                                                                      : ESheetTone::GOOD);
        tiredness.rising_is_bad = true;
        condition.rows.push_back(tiredness);
        condition.rows.push_back(stat_bar(girl, STAT_OBEDIENCE, "Obedience"));
        page.sections.push_back(condition);
        if (has_races_section(girl)) page.sections.push_back(races_section(girl));
        if (has_arena_section(girl)) page.sections.push_back(arena_section(girl, purchase));

        sSheetSection glance;
        glance.title = "At a glance";
        glance.icon = "list";
        glance.columns = 2;
        glance.rows.push_back(fact("Age", girl.age() == 100 ? "Unknown" : std::to_string(girl.age())));
        glance.rows.push_back(fact("Looks", std::to_string((girl.beauty() + girl.charisma()) / 2), ESheetTone::NEUTRAL,
                                   "Her beauty and charisma together."));
        sSheetRow constitution = fact("Constitution", std::to_string(girl.constitution()));
        constitution.change = change_of(girl, STAT_CONSTITUTION);
        glance.rows.push_back(constitution);
        const int worth = int(g_Game->tariff().slave_price(girl, false));
        glance.rows.push_back(fact("Worth", std::to_string(worth) + " gold"));
        cGirls::UpdateAskPrice(girl, false);
        glance.rows.push_back(fact("Pay per customer", std::to_string(girl.askprice()) + " gold", ESheetTone::NEUTRAL,
                                   "What a customer pays her on average."));
        glance.rows.push_back(fact("Customers", std::to_string(girl.m_NumCusts), ESheetTone::NEUTRAL,
                                   "How many customers she has slept with."));
        // whether she can stand her two shifts, and what would suit her better
        if (girl.m_Building) {
            const auto advice = stamina::advice(girl);
            glance.rows.push_back(fact("Two shifts", advice.Short,
                                       advice.Verdict == stamina::EVerdict::TOO_MUCH ? ESheetTone::DANGER
                                       : advice.Verdict == stamina::EVerdict::TIRES ? ESheetTone::WARNING : ESheetTone::GOOD,
                                       advice.Long));
        }
        const int refuse = girl.job_refuse_chance();
        glance.rows.push_back(fact("Refuse chance", std::to_string(refuse) + "%",
                                   refuse >= 50 ? ESheetTone::DANGER : refuse >= 25 ? ESheetTone::WARNING
                                                                                    : ESheetTone::NEUTRAL,
                                   "How likely she is to refuse her current jobs in a shift."));
        glance.rows.push_back(fact("Refused shifts", std::to_string(girl.m_ObedienceTracker.recent_refusals()) +
                                   " in 2 weeks", ESheetTone::NEUTRAL, "Shifts she refused to work in the last two weeks."));
        page.sections.push_back(glance);
        }

        struct sSkill { SKILLS skill; const char* label; };
        const sSkill skills[] = {
            {SKILL_MAGIC, "Magic"}, {SKILL_COMBAT, "Combat"}, {SKILL_SERVICE, "Service"}, {SKILL_MEDICINE, "Medicine"},
            {SKILL_PERFORMANCE, "Performance"}, {SKILL_CRAFTING, "Crafting"}, {SKILL_HERBALISM, "Herbalism"},
            {SKILL_FARMING, "Farming"}, {SKILL_BREWING, "Brewing"}, {SKILL_ANIMALHANDLING, "Animal Handling"},
            {SKILL_COOKING, "Cooking"}};
        const sSkill sex_skills[] = {
            {SKILL_STRIP, "Stripping"}, {SKILL_ORALSEX, "Oral"}, {SKILL_TITTYSEX, "Titty"}, {SKILL_HANDJOB, "Hand Job"},
            {SKILL_FOOTJOB, "Foot Job"}, {SKILL_ANAL, "Anal"}, {SKILL_NORMALSEX, "Normal"}, {SKILL_LESBIAN, "Lesbian"},
            {SKILL_BDSM, "BDSM"}, {SKILL_BEASTIALITY, "Bestiality"}, {SKILL_GROUP, "Group"}};

        sSheetSection general;
        general.title = "Skills";
        general.icon = "star";
        general.columns = 3;
        for (const auto& s : skills) general.rows.push_back(skill_bar(girl, s.skill, s.label, ESheetTone::BRASS));
        page.sections.push_back(general);

        sSheetSection sex;
        sex.title = "Sex skills";
        sex.icon = "star";
        sex.columns = 3;
        for (const auto& s : sex_skills) sex.rows.push_back(skill_bar(girl, s.skill, s.label, ESheetTone::BRASS));
        page.sections.push_back(sex);
        return page;
    }

    std::string children_of_kind(int all, int yours, int others) {
        std::string text = std::to_string(all);
        if (all == yours) text += all == 1 ? std::string(DOT) + "yours" : std::string(DOT) + "all yours";
        else if (all == others) text += std::string(DOT) + "none yours";
        else text += std::string(DOT) + std::to_string(yours) + " yours";
        return text;
    }

    sSheetPage stats_page(sGirl& girl, bool purchase) {
        sSheetPage page;
        page.name = "Stats";

        sSheetSection stats;
        stats.title = "Stats";
        stats.icon = "list";
        stats.columns = 2;
        struct sStat { STATS stat; const char* label; };
        const sStat shown[] = {
            {STAT_CHARISMA, "Charisma"}, {STAT_BEAUTY, "Beauty"}, {STAT_LIBIDO, "Libido"}, {STAT_LUST, "Lust"},
            {STAT_MANA, "Mana"}, {STAT_INTELLIGENCE, "Intelligence"}, {STAT_CONFIDENCE, "Confidence"},
            {STAT_OBEDIENCE, "Obedience"}, {STAT_SPIRIT, "Spirit"}, {STAT_AGILITY, "Agility"},
            {STAT_STRENGTH, "Strength"}, {STAT_FAME, "Fame"}, {STAT_DIGNITY, "Dignity"}, {STAT_LACTATION, "Lactation"},
            {STAT_PCFEAR, "Fear of you"}};
        for (const auto& s : shown) stats.rows.push_back(stat_bar(girl, s.stat, s.label));
        stats.rows.back().tooltip = "How much she fears you.";
        page.sections.push_back(stats);

        if (!purchase) {
        sSheetSection home;
        home.title = "Home and money";
        home.icon = "rooms";
        if (g_Game->gang_manager().GetGangOnMission(MISS_SPYGIRLS)) {
            home.rows.push_back(fact("Her gold", std::to_string(girl.m_Money) + " gold"));
        } else {
            home.rows.push_back(fact("Her gold", "Unknown", ESheetTone::MUTED,
                                     "A gang on the Watching Girls mission finds out how much gold she has."));
        }
        home.rows.push_back(fact("Accommodation", cGirls::Accommodation(girl.m_AccLevel)));
        home.rows.push_back(fact("Costs", std::to_string(cGirls::AccommodationCost(girl)) + " gold a week"));
        if (girl.m_Building) {
            home.rows.push_back(fact("Best room", cGirls::Accommodation(girl.m_Building->max_accommodation()),
                                     ESheetTone::NEUTRAL, "The rooms of her building allow no better accommodation. "
                                     "Refit them in the building setup."));
        }
        home.rows.push_back(fact("She prefers", cGirls::Accommodation(cGirls::PreferredAccom(girl)),
                                 ESheetTone::NEUTRAL, "The marker on the accommodation slider."));
        page.sections.push_back(home);

        // stage 3b: her noble patron
        const patrons::sContract* contract = g_Game->patrons().contract_of(girl.GetID());
        if (const patrons::sPatron* patron = contract ? patrons::cPatrons::patron(contract->Patron) : nullptr) {
            sSheetSection keeper;
            keeper.title = "Patron";
            keeper.icon = "rooms";
            keeper.rows.push_back(fact("Patron", patron->Name));
            const int satisfaction = contract->Satisfaction;
            const ESheetTone mood = satisfaction >= patrons::CONTENT_FROM ? ESheetTone::GOOD
                                  : satisfaction >= 35 ? ESheetTone::WARNING : ESheetTone::DANGER;
            keeper.rows.push_back(fact("Mood", std::string(patrons::mood_text(satisfaction)) + " (" +
                                       std::to_string(satisfaction) + ")", mood,
                                       "Below " + std::to_string(patrons::LEAVES_BELOW) + " he leaves; from " +
                                       std::to_string(patrons::CONTENT_FROM) + " the nobility likes you better."));
            if (contract->LastPay > 0) {
                keeper.rows.push_back(fact("Pays", std::to_string(contract->LastPay) + " gold a week"));
            }
            keeper.text = std::string("Wants ") + patrons::taste_text(*patron) + ".";
            if (patron->Fetish != patrons::EFetish::NONE) {
                keeper.text += std::string(patron->Female ? " She " : " He ") + patrons::fetish_text(patron->Fetish) + ".";
            }
            if (patron->Rough > 0) keeper.text += " " + patrons::rough_text(*patron);
            page.sections.push_back(keeper);
        }

        if (girl.is_resting() && !girl.was_resting() && girl.m_PrevDayJob != 255 && girl.m_PrevNightJob != 255) {
            sSheetSection resting;
            resting.title = "Resting";
            resting.icon = "tiredness";
            resting.rows.push_back(text_row("Off work, resting due to tiredness."));
            resting.rows.push_back(fact("Stored day job", g_Game->job_manager().get_job_name(girl.m_PrevDayJob)));
            resting.rows.push_back(fact("Stored night job", g_Game->job_manager().get_job_name(girl.m_PrevNightJob)));
            page.sections.push_back(resting);
        }

        sSheetSection family;
        family.title = "Family";
        family.icon = "girls";
        const int to_go = girl.get_preg_duration() - girl.m_WeeksPreg;
        if (girl.has_status(STATUS_PREGNANT)) family.rows.push_back(fact("Pregnant", "due in " + weeks(to_go), ESheetTone::WARNING));
        else if (girl.has_status(STATUS_PREGNANT_BY_PLAYER)) family.rows.push_back(fact("Pregnant with your child", "due in " + weeks(to_go), ESheetTone::WARNING));
        else if (girl.m_PregCooldown != 0) family.rows.push_back(fact("Can't get pregnant", "for " + weeks(girl.m_PregCooldown)));
        const int* count = girl.m_ChildrenCount;
        if (count[CHILD00_TOTAL_BIRTHS] > 0) family.rows.push_back(fact("Births", std::to_string(count[CHILD00_TOTAL_BIRTHS])));
        if (count[CHILD02_ALL_GIRLS] > 0) {
            family.rows.push_back(fact("Daughters", children_of_kind(count[CHILD02_ALL_GIRLS], count[CHILD06_YOUR_GIRLS],
                                                                     count[CHILD04_CUSTOMER_GIRLS])));
        }
        if (count[CHILD03_ALL_BOYS] > 0) {
            family.rows.push_back(fact("Sons", children_of_kind(count[CHILD03_ALL_BOYS], count[CHILD07_YOUR_BOYS],
                                                                count[CHILD05_CUSTOMER_BOYS])));
        }
        if (count[CHILD01_ALL_BEASTS] > 0) family.rows.push_back(fact("Beasts", std::to_string(count[CHILD01_ALL_BEASTS])));
        if (count[CHILD08_MISCARRIAGES] > 0) family.rows.push_back(fact("Miscarriages", std::to_string(count[CHILD08_MISCARRIAGES])));
        if (count[CHILD09_ABORTIONS] > 0) family.rows.push_back(fact("Abortions", std::to_string(count[CHILD09_ABORTIONS])));
        if (family.rows.empty()) family.rows.push_back(text_row("No children."));
        page.sections.push_back(family);
        }

        sSheetSection fetish;
        fetish.title = "Fetish categories";
        fetish.icon = "filter";
        for (auto& label : cGirls::GetFetishLabels(girl)) fetish.chips.push_back({label, ESheetTone::INFO, ""});
        if (fetish.chips.empty()) fetish.rows.push_back(text_row("None."));
        page.sections.push_back(fetish);

        if (!purchase) {
        sSheetSection likes;
        likes.title = "Likes and dislikes";
        likes.icon = "happiness";
        std::vector<std::pair<int, EActivity>> felt;
        for (auto activity : ActivityRange) {
            const int e = girl.enjoyment(activity);
            if (cGirls::EnjoymentWords(e)) felt.emplace_back(e, activity);
        }
        std::stable_sort(felt.begin(), felt.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (const auto& [e, activity] : felt) {
            const ESheetTone tone = e > 0 ? ESheetTone::GOOD : e < -50 ? ESheetTone::DANGER : ESheetTone::WARNING;
            likes.rows.push_back(fact(capitalized(get_activity_descr(activity)), capitalized(cGirls::EnjoymentWords(e)), tone));
        }
        if (felt.empty()) likes.rows.push_back(text_row("At the moment, she is indifferent to all tasks."));
        else likes.note = "She is indifferent to all other tasks.";
        page.sections.push_back(likes);

        sSheetSection training;
        training.title = "Training";
        training.icon = "train";
        for (int i = 0; i < NUM_TRAININGTYPES; ++i) {
            if (std::strcmp(sGirl::training_jobs[i], "") == 0) continue;
            const char* words = cGirls::TrainingWords(girl.get_training(i));
            if (!words) continue;
            training.rows.push_back(fact(capitalized(sGirl::training_jobs[i]), capitalized(words)));
        }
        if (training.rows.empty()) training.rows.push_back(text_row("She hasn't started any special training."));
        page.sections.push_back(training);
        }

        sSheetSection progress;
        progress.title = "Traits in progress";
        progress.icon = "bolt";
        for (auto& trait : girl.get_trait_progress()) {
            const int percent = trait.second / 10;
            sSheetRow row;
            row.kind = sSheetRow::BAR;
            row.label = trait.first;
            row.value = (trait.second > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::abs(percent)) + "%";
            row.fraction = std::clamp((float)std::abs(percent) / 100.f, 0.f, 1.f);
            row.tone = trait.second > 0 ? ESheetTone::GOOD : ESheetTone::DANGER;
            row.tooltip = trait.second > 0 ? "At 100% she gains this trait." : "At 100% she loses this trait.";
            progress.rows.push_back(row);
        }
        if (progress.rows.empty()) progress.rows.push_back(text_row("No traits are coming or going."));
        progress.note = "Based on: " + girl.m_FileName;
        page.sections.push_back(progress);
        return page;
    }

    const char* building_icon(BuildingType type) {
        switch (type) {
            case BuildingType::BROTHEL: return "b-brothel";
            case BuildingType::THEATRE: return "b-studio";
            case BuildingType::ARENA:   return "b-arena";
            case BuildingType::CASINO:  return "b-centre";
            case BuildingType::CLINIC:  return "b-clinic";
            case BuildingType::FARM:    return "b-farm";
            case BuildingType::HOUSE:   return "b-house";
            case BuildingType::SCHOOL:  return "b-school";
            case BuildingType::WORKSHOP: return "b-workshop";
        }
        return "buildings";
    }

    ESheetTone grade_tone(const std::string& grade) {
        if (grade == "I" || grade == "S") return ESheetTone::BRASS;
        if (grade == "A" || grade == "B") return ESheetTone::GOOD;
        if (grade == "C") return ESheetTone::INFO;
        if (grade == "D") return ESheetTone::WARNING;
        if (grade == "E") return ESheetTone::DANGER;
        return ESheetTone::MUTED;
    }

    sSheetPage jobs_page(const sGirl& girl) {
        sSheetPage page;
        page.name = "Job ratings";
        const bool numbers = g_Game->settings().get_bool(settings::USER_SHOW_NUMBERS);
        for (const auto& building : cGirls::GetJobRatings(girl)) {
            sSheetSection section;
            section.title = building.title;
            section.icon = building_icon(building.building);
            section.columns = 2;
            for (const auto& group : building.groups) {
                for (const auto& rating : group) {
                    sSheetRow row;
                    row.kind = sSheetRow::GRADE;
                    row.label = g_Game->job_manager().get_job_name(rating.job);
                    row.grade = cGirls::JobRatingGrade(rating.value);
                    row.tone = grade_tone(row.grade);
                    if (row.grade == "0") row.grade = "\xE2\x80\x93";
                    if (rating.mark == '?') {
                        row.value = "estimate";
                        row.tooltip = "An estimate: this job does not really use her performance.";
                    } else if (rating.mark == '!') {
                        row.value = "need";
                        row.tooltip = "How much she needs the service of this job, not how well she would do it.";
                    }
                    if (numbers) row.value += (row.value.empty() ? "" : "  ") + std::to_string((int)rating.value);
                    section.rows.push_back(row);
                }
            }
            page.sections.push_back(section);
        }
        sSheetSection legend;
        legend.title = "How to read this";
        legend.icon = "info";
        legend.note = "I is the best, then S (superior) and A to E, E being the worst.\n"
                      "X: she can not do the job.\n"
                      "estimate: the job does not really use her performance.\n"
                      "need: how much she needs the service of the job.";
        page.sections.push_back(legend);
        return page;
    }
}

sGirlSheet build_girl_sheet(sGirl& girl, bool purchase) {
    sGirlSheet sheet;
    sheet.pages.push_back(overview_page(girl, purchase));
    sheet.pages.push_back(stats_page(girl, purchase));
    sheet.pages.push_back(jobs_page(girl));
    return sheet;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The view
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    // sizes in layout pixels
    constexpr int TAB_H = 40;
    constexpr int TAB_PAD = 14;
    constexpr int TAB_GAP = 4;
    constexpr int CONTENT_GAP = 14;
    constexpr int SCROLL_W = 8;
    constexpr int SCROLL_GAP = 12;
    constexpr int COL_GAP = 24;
    constexpr int SECTION_HEAD_H = 30;
    constexpr int SECTION_GAP = 22;
    constexpr int CHIP_H = 26;
    constexpr int CHIP_GAP = 6;
    constexpr int CHIP_PAD = 10;
    constexpr int NOTE_LINE_H = 19;
    constexpr int TEXT_LINE_H = 22;
    constexpr int WHEEL_STEP = 64;

    int row_height(sSheetRow::EKind kind) {
        switch (kind) {
            case sSheetRow::BAR:   return 38;
            case sSheetRow::GRADE: return 30;
            case sSheetRow::TEXT:  return 26;
            case sSheetRow::FACT:  break;
        }
        return 28;
    }

    bool inside(const SDL_Rect& r, int x, int y) {
        return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    std::string upper(std::string text) {
        for (auto& c : text) c = (char)std::toupper((unsigned char)c);
        return text;
    }

    std::vector<std::string> lines_of(const std::string& text) {
        std::vector<std::string> lines;
        std::stringstream in(text);
        std::string line;
        while (std::getline(in, line)) lines.push_back(line);
        return lines;
    }

    std::string signed_number(int value) {
        return value > 0 ? "+" + std::to_string(value) : "\xE2\x88\x92" + std::to_string(-value);
    }
}

void cGirlSheetView::SetArea(const SDL_Rect& area) {
    m_Area = area;
    layout();
}

void cGirlSheetView::FollowWidget(cUIWidget* widget) {
    if (!widget) return;
    if (!widget->IsHidden()) widget->SetHidden(true);
    const SDL_Rect area{widget->GetXPos(), widget->GetYPos(), widget->GetWidth(), widget->GetHeight()};
    if (area.x != m_Area.x || area.y != m_Area.y || area.w != m_Area.w || area.h != m_Area.h) SetArea(area);
}

void cGirlSheetView::SetSheet(sGirlSheet sheet, bool same_girl) {
    m_Sheet = std::move(sheet);
    if (!same_girl) m_Scroll = 0;
    if (m_Page >= (int)m_Sheet.pages.size()) m_Page = 0;
    layout();
}

void cGirlSheetView::SetPage(int page) {
    if (m_Sheet.pages.empty()) return;
    page = std::clamp(page, 0, (int)m_Sheet.pages.size() - 1);
    if (page == m_Page) return;
    m_Page = page;
    m_Scroll = 0;
    m_HoverSection = m_HoverRow = -1;
    layout();
}

void cGirlSheetView::NextPage() {
    if (m_Sheet.pages.empty()) return;
    SetPage((m_Page + 1) % (int)m_Sheet.pages.size());
}

int cGirlSheetView::MaxScroll() const {
    return std::max(0, m_ContentHeight - ContentRect().h);
}

SDL_Rect cGirlSheetView::TabRect(int page) const {
    if (page < 0 || page >= (int)m_Tabs.size()) return SDL_Rect{0, 0, 0, 0};
    return m_Tabs[page];
}

SDL_Rect cGirlSheetView::ContentRect() const {
    const int top = kit_px(TAB_H) + kit_px(CONTENT_GAP);
    return SDL_Rect{m_Area.x, m_Area.y + top, m_Area.w, std::max(0, m_Area.h - top)};
}

SDL_Rect cGirlSheetView::RowRect(int section, int row) const {
    if (section < 0 || section >= (int)m_Rows.size() || row < 0 || row >= (int)m_Rows[section].size()) {
        return SDL_Rect{0, 0, 0, 0};
    }
    const SDL_Rect content = ContentRect();
    SDL_Rect r = m_Rows[section][row];
    r.x += content.x;
    r.y += content.y - m_Scroll;
    return r;
}

SDL_Rect cGirlSheetView::SectionRect(int section) const {
    if (section < 0 || section >= (int)m_Sections.size()) return SDL_Rect{0, 0, 0, 0};
    const SDL_Rect content = ContentRect();
    SDL_Rect r = m_Sections[section];
    r.x += content.x;
    r.y += content.y - m_Scroll;
    return r;
}

int cGirlSheetView::change_width() const {
    return m_Paint.Width("+00", m_Paint.Font(EFontWeight::REGULAR, 12)) + kit_px(8);
}

std::vector<std::string> cGirlSheetView::wrap(const std::string& text, cFont& font, int width) const {
    std::vector<std::string> lines;
    for (const auto& paragraph : lines_of(text)) {
        std::string line;
        std::stringstream words(paragraph);
        std::string word;
        bool any = false;
        while (words >> word) {
            any = true;
            std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && m_Paint.Width(candidate, font) > width) {
                lines.push_back(line);
                line = word;
            } else {
                line = std::move(candidate);
            }
        }
        if (!line.empty() || !any) lines.push_back(line);
    }
    return lines;
}

void cGirlSheetView::layout() {
    m_Tabs.clear();
    m_Sections.clear();
    m_Rows.clear();
    m_Chips.clear();
    m_ContentHeight = 0;
    if (m_Area.w <= 0 || m_Area.h <= 0) return;

    cFont& tab_font = m_Paint.Font(EFontWeight::SEMIBOLD, 15);
    int x = m_Area.x;
    for (const auto& page : m_Sheet.pages) {
        const int w = m_Paint.Width(page.name, tab_font) + 2 * kit_px(TAB_PAD);
        m_Tabs.push_back(SDL_Rect{x, m_Area.y, w, kit_px(TAB_H)});
        x += w + kit_px(TAB_GAP);
    }
    if (m_Sheet.pages.empty()) return;

    const int width = std::max(1, m_Area.w - kit_px(SCROLL_W) - kit_px(SCROLL_GAP));
    cFont& chip_font = m_Paint.Font(EFontWeight::SEMIBOLD, 13);
    int y = 0;
    const auto& sections = m_Sheet.pages[m_Page].sections;
    for (const auto& section : sections) {
        const int top = y;
        if (!section.title.empty()) y += kit_px(SECTION_HEAD_H) + kit_px(8);

        std::vector<SDL_Rect> chips;
        int cx = 0;
        int line = y;
        for (const auto& chip : section.chips) {
            const int w = m_Paint.Width(chip.label, chip_font) + 2 * kit_px(CHIP_PAD);
            if (cx > 0 && cx + w > width) {
                cx = 0;
                line += kit_px(CHIP_H) + kit_px(CHIP_GAP);
            }
            chips.push_back(SDL_Rect{cx, line, std::min(w, width), kit_px(CHIP_H)});
            cx += w + kit_px(CHIP_GAP);
        }
        if (!chips.empty()) y = line + kit_px(CHIP_H) + kit_px(12);

        std::vector<SDL_Rect> rows;
        const int n = (int)section.rows.size();
        if (n > 0) {
            const int columns = std::max(1, std::min(section.columns, n));
            const int per_column = (n + columns - 1) / columns;
            int h = 0;
            for (const auto& row : section.rows) h = std::max(h, kit_px(row_height(row.kind)));
            const int gap = kit_px(COL_GAP);
            const int col_w = (width - (columns - 1) * gap) / columns;
            for (int k = 0; k < n; ++k) {
                const int c = k / per_column;
                const int r = k % per_column;
                rows.push_back(SDL_Rect{c * (col_w + gap), y + r * h, col_w, h});
            }
            y += per_column * h;
        }

        if (!section.text.empty()) {
            if (n > 0 || !chips.empty()) y += kit_px(8);
            y += (int)wrap(section.text, m_Paint.Font(EFontWeight::REGULAR, 14), width).size() * kit_px(TEXT_LINE_H);
        }
        if (!section.note.empty()) {
            y += kit_px(6) + (int)wrap(section.note, m_Paint.Font(EFontWeight::REGULAR, 12), width).size() *
                             kit_px(NOTE_LINE_H);
        }
        m_Sections.push_back(SDL_Rect{0, top, width, y - top});
        m_Rows.push_back(std::move(rows));
        m_Chips.push_back(std::move(chips));
        y += kit_px(SECTION_GAP);
    }
    m_ContentHeight = std::max(0, y - kit_px(SECTION_GAP));
    m_Scroll = std::clamp(m_Scroll, 0, MaxScroll());
}

int cGirlSheetView::tab_at(int x, int y) const {
    for (int i = 0; i < (int)m_Tabs.size(); ++i) {
        if (inside(m_Tabs[i], x, y)) return i;
    }
    return -1;
}

bool cGirlSheetView::row_at(int x, int y, int& section, int& row) const {
    if (!inside(ContentRect(), x, y)) return false;
    for (int s = 0; s < (int)m_Rows.size(); ++s) {
        for (int r = 0; r < (int)m_Rows[s].size(); ++r) {
            if (inside(RowRect(s, r), x, y)) {
                section = s;
                row = r;
                return true;
            }
        }
    }
    return false;
}

void cGirlSheetView::Draw() {
    if (m_Area.w <= 0 || m_Area.h <= 0) return;
    m_Paint.BeginFrame();
    if (m_Sheet.pages.empty()) {
        if (!m_EmptyText.empty()) {
            cFont& font = m_Paint.Font(EFontWeight::REGULAR, 15);
            m_Paint.DrawText(m_Paint.Fit(m_EmptyText, font, m_Area.w), font, TEXT_500, m_Area.x, m_Area.y + kit_px(8));
        }
        return;
    }
    draw_tabs();

    const SDL_Rect content = ContentRect();
    {
        cKitClip clip(content);
        const auto& sections = m_Sheet.pages[m_Page].sections;
        for (int i = 0; i < (int)sections.size() && i < (int)m_Sections.size(); ++i) {
            const SDL_Rect r = SectionRect(i);
            if (r.y + r.h < content.y || r.y > content.y + content.h) continue;
            draw_section(i, sections[i], r.y);
        }
    }

    const int max_scroll = MaxScroll();
    if (max_scroll > 0) {
        const SDL_Rect track{content.x + content.w - kit_px(SCROLL_W), content.y, kit_px(SCROLL_W), content.h};
        cUIKit& kit = window_manager().GetUIKit();
        const float scale = kit_theme().ui_scale();
        const int thumb_h = std::max(kit_px(24), track.h * track.h / std::max(1, m_ContentHeight));
        const int thumb_y = track.y + (track.h - thumb_h) * m_Scroll / max_scroll;
        if (const cNineSlice& t = kit.get("scroll_track")) t.Draw(track.x, track.y, track.w, track.h, scale);
        else m_Paint.Fill(track, TRACK);
        if (const cNineSlice& t = kit.get("scroll_thumb_normal")) t.Draw(track.x, thumb_y, track.w, thumb_h, scale);
        else m_Paint.Fill(SDL_Rect{track.x, thumb_y, track.w, thumb_h}, TEXT_500);
    }
}

void cGirlSheetView::draw_tabs() {
    cFont& font = m_Paint.Font(EFontWeight::SEMIBOLD, 15);
    const int bottom = m_Area.y + kit_px(TAB_H);
    m_Paint.Fill(SDL_Rect{m_Area.x, bottom - std::max(1, kit_px(1)), m_Area.w, std::max(1, kit_px(1))}, RULE);
    for (int i = 0; i < (int)m_Tabs.size(); ++i) {
        const SDL_Rect& r = m_Tabs[i];
        const bool current = i == m_Page;
        const bool hover = i == m_HoverTab;
        if (hover && !current) m_Paint.Fill(SDL_Rect{r.x, r.y, r.w, r.h - kit_px(2)}, ROW_HOVER_BG);
        const sColor& color = current ? TEXT_100 : hover ? TEXT_200 : TEXT_300;
        const std::string& name = m_Sheet.pages[i].name;
        m_Paint.DrawTextMid(name, font, color, r.x + (r.w - m_Paint.Width(name, font)) / 2, r.y + r.h / 2);
        if (current) m_Paint.Fill(SDL_Rect{r.x, bottom - kit_px(3), r.w, kit_px(3)}, BRASS);
    }

    // the key that turns the pages, if there are pages to turn and room for it
    if (m_Tabs.size() > 1) {
        cFont& small = m_Paint.Font(EFontWeight::REGULAR, 12);
        const std::string hint = "next page";
        const int kw = m_Paint.KeyWidth("S");
        const int need = kw + kit_px(6) + m_Paint.Width(hint, small);
        const int right = m_Area.x + m_Area.w;
        const SDL_Rect& last = m_Tabs.back();
        if (right - need > last.x + last.w + kit_px(16)) {
            const int mid = m_Area.y + kit_px(TAB_H) / 2;
            const int x = right - need;
            m_Paint.DrawKey("S", x, mid - kit_px(10));
            m_Paint.DrawTextMid(hint, small, TEXT_500, x + kw + kit_px(6), mid);
        }
    }
}

void cGirlSheetView::draw_section(int index, const sSheetSection& section, int top) {
    const SDL_Rect content = ContentRect();
    const int x = content.x;
    const int width = m_Sections[index].w;
    if (!section.title.empty()) {
        const int mid = top + kit_px(SECTION_HEAD_H) / 2;
        int after = x;
        if (!section.icon.empty()) {
            const int size = kit_px(15);
            m_Paint.Icon(section.icon, x, mid - size / 2, size, BRASS);
            after += size + kit_px(10);
        }
        m_Paint.DrawTextMid(upper(section.title), m_Paint.Font(EFontWeight::BOLD, 12), TEXT_300, after, mid);
        m_Paint.Fill(SDL_Rect{x, top + kit_px(SECTION_HEAD_H) - 1, width, std::max(1, kit_px(1))}, RULE);
    }

    cFont& chip_font = m_Paint.Font(EFontWeight::SEMIBOLD, 13);
    for (int c = 0; c < (int)section.chips.size() && c < (int)m_Chips[index].size(); ++c) {
        SDL_Rect r = m_Chips[index][c];
        r.x += content.x;
        r.y += content.y - m_Scroll;
        const sSheetChip& chip = section.chips[c];
        const sColor color = chip.tone == ESheetTone::MUTED ? TEXT_300 : sheet_tone_color(chip.tone);
        m_Paint.FillAlpha(r, chip.tone == ESheetTone::MUTED ? RULE : color, chip.tone == ESheetTone::MUTED ? 255 : 46);
        m_Paint.DrawTextMid(m_Paint.Fit(chip.label, chip_font, r.w - 2 * kit_px(CHIP_PAD)), chip_font, color,
                            r.x + kit_px(CHIP_PAD), r.y + r.h / 2);
    }

    for (int r = 0; r < (int)section.rows.size() && r < (int)m_Rows[index].size(); ++r) {
        draw_row(section.rows[r], RowRect(index, r), index == m_HoverSection && r == m_HoverRow);
    }

    cFont& small = m_Paint.Font(EFontWeight::REGULAR, 12);
    const auto note = section.note.empty() ? std::vector<std::string>{} : wrap(section.note, small, width);
    const int note_top = top + m_Sections[index].h - (int)note.size() * kit_px(NOTE_LINE_H);
    if (!section.text.empty()) {
        cFont& body = m_Paint.Font(EFontWeight::REGULAR, 14);
        const auto lines = wrap(section.text, body, width);
        int y = note_top - (note.empty() ? 0 : kit_px(6)) - (int)lines.size() * kit_px(TEXT_LINE_H);
        for (const auto& line : lines) {
            m_Paint.DrawText(m_Paint.Fit(line, body, width), body, TEXT_200, x, y);
            y += kit_px(TEXT_LINE_H);
        }
    }
    int y = note_top;
    for (const auto& line : note) {
        m_Paint.DrawText(m_Paint.Fit(line, small, width), small, TEXT_500, x, y);
        y += kit_px(NOTE_LINE_H);
    }
}

void cGirlSheetView::draw_change(const sSheetRow& row, int right, int mid) {
    if (row.change == 0) return;
    const bool good = row.rising_is_bad ? row.change < 0 : row.change > 0;
    m_Paint.DrawTextRightMid(signed_number(row.change), m_Paint.Font(EFontWeight::REGULAR, 12), good ? GAIN : LOSS,
                             right, mid);
}

void cGirlSheetView::draw_row(const sSheetRow& row, const SDL_Rect& r, bool hover) {
    if (hover && !row.tooltip.empty()) {
        m_Paint.Fill(SDL_Rect{r.x - kit_px(6), r.y, r.w + kit_px(12), r.h}, ROW_HOVER_BG);
    }
    cFont& label = m_Paint.Font(EFontWeight::REGULAR, 14);
    cFont& value = m_Paint.Font(EFontWeight::SEMIBOLD, 14);
    const sColor tone = sheet_tone_color(row.tone);
    const int right = r.x + r.w;

    switch (row.kind) {
        case sSheetRow::BAR: {
            const int mid = r.y + kit_px(12);
            const int cw = change_width();
            draw_change(row, right, mid);
            const int vw = m_Paint.DrawTextRightMid(row.value, value, TEXT_100, right - cw, mid);
            m_Paint.DrawTextMid(m_Paint.Fit(row.label, label, std::max(0, r.w - cw - vw - kit_px(8))), label, TEXT_200,
                                r.x, mid);
            const SDL_Rect bar{r.x, r.y + kit_px(24), r.w, std::max(2, kit_px(6))};
            m_Paint.Bar(bar, row.fraction, tone);
            if (row.cap >= 0.f) {
                const int cx = bar.x + (int)((float)bar.w * std::clamp(row.cap, 0.f, 1.f));
                m_Paint.FillAlpha(SDL_Rect{cx, bar.y, bar.x + bar.w - cx, bar.h}, BG_900, 150);
                m_Paint.Fill(SDL_Rect{cx - 1, bar.y - kit_px(3), std::max(2, kit_px(2)), bar.h + kit_px(6)}, TEXT_300);
            }
            break;
        }
        case sSheetRow::FACT: {
            const int mid = r.y + r.h / 2;
            int value_right = right;
            if (row.change != 0) {
                draw_change(row, right, mid);
                value_right -= change_width();
            }
            const sColor& color = row.tone == ESheetTone::NEUTRAL ? TEXT_100 : tone;
            const std::string& shown = m_Paint.Fit(row.value, value, r.w * 2 / 3);
            const int vw = m_Paint.DrawTextRightMid(shown, value, color, value_right, mid);
            m_Paint.DrawTextMid(m_Paint.Fit(row.label, label, std::max(0, value_right - r.x - vw - kit_px(10))), label,
                                TEXT_300, r.x, mid);
            break;
        }
        case sSheetRow::GRADE: {
            const int mid = r.y + r.h / 2;
            const SDL_Rect badge{r.x, mid - kit_px(11), kit_px(28), kit_px(22)};
            m_Paint.FillAlpha(badge, tone, row.tone == ESheetTone::MUTED ? 40 : 56);
            m_Paint.DrawTextMid(row.grade, value, tone, badge.x + (badge.w - m_Paint.Width(row.grade, value)) / 2, mid);
            cFont& small = m_Paint.Font(EFontWeight::REGULAR, 12);
            const int vw = row.value.empty() ? 0 : m_Paint.DrawTextRightMid(row.value, small, TEXT_500, right, mid);
            const int x = badge.x + badge.w + kit_px(10);
            m_Paint.DrawTextMid(m_Paint.Fit(row.label, label, std::max(0, right - x - vw - kit_px(8))), label, TEXT_200,
                                x, mid);
            break;
        }
        case sSheetRow::TEXT: {
            m_Paint.DrawTextMid(m_Paint.Fit(row.label, label, r.w), label, TEXT_300, r.x, r.y + r.h / 2);
            break;
        }
    }
}

bool cGirlSheetView::MouseDown(int x, int y) {
    m_PressedTab = tab_at(x, y);
    return m_PressedTab >= 0;
}

bool cGirlSheetView::MouseUp(int x, int y) {
    if (m_PressedTab < 0) return false;
    const int tab = tab_at(x, y);
    if (tab == m_PressedTab) SetPage(tab);
    m_PressedTab = -1;
    return true;
}

void cGirlSheetView::MouseMove(int x, int y) {
    m_HoverTab = tab_at(x, y);
    m_HoverSection = m_HoverRow = -1;
    int section, row;
    if (row_at(x, y, section, row)) {
        m_HoverSection = section;
        m_HoverRow = row;
    }
}

bool cGirlSheetView::Wheel(int x, int y, bool down) {
    if (!inside(m_Area, x, y)) return false;
    const int max_scroll = MaxScroll();
    if (max_scroll <= 0) return false;
    m_Scroll = std::clamp(m_Scroll + (down ? 1 : -1) * kit_px(WHEEL_STEP), 0, max_scroll);
    return true;
}

bool cGirlSheetView::TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const {
    if (m_Sheet.pages.empty()) return false;
    const auto& sections = m_Sheet.pages[m_Page].sections;
    int section, row;
    if (row_at(x, y, section, row) && section < (int)sections.size()) {
        const sSheetRow& line = sections[section].rows[row];
        if (line.tooltip.empty()) return false;
        key = &line;
        content.title = line.label;
        content.body = line.tooltip;
        return true;
    }
    if (!inside(ContentRect(), x, y)) return false;
    const SDL_Rect area = ContentRect();
    for (int s = 0; s < (int)m_Chips.size() && s < (int)sections.size(); ++s) {
        for (int c = 0; c < (int)m_Chips[s].size(); ++c) {
            SDL_Rect r = m_Chips[s][c];
            r.x += area.x;
            r.y += area.y - m_Scroll;
            const sSheetChip& chip = sections[s].chips[c];
            if (!inside(r, x, y) || chip.tooltip.empty()) continue;
            key = &chip;
            content.title = chip.label;
            content.body = chip.tooltip;
            return true;
        }
    }
    return false;
}
