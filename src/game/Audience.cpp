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

#include "Audience.h"
#include "Bodyguard.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>
#include <tinyxml2.h>
#include "Applicants.h"
#include "CLog.h"
#include "Church.h"
#include "CustomerDebts.h"
#include "Household.h"
#include "IGame.h"
#include "Law.h"
#include "Patrons.h"
#include "Poaching.h"
#include "Residence.h"
#include "TownEvents.h"
#include "cGangManager.hpp"
#include "cGirls.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "scripting.h"
#include "scripting/IScriptManager.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitSpec.h"
#include "traits/ids.h"
#include "xml/util.h"

namespace audience {
namespace {
    using factions::EFaction;
    using factions::ETier;

    constexpr const char* KEYS[GUESTS] = {
            "town", "debtor", "applicant", "casino", "shelter", "runaway", "commission", "envoy", "gift"
    };
    constexpr const char* LORDS[] = {"a count", "a baron", "a marquis", "a viscount", "a duke's brother"};

    int now() { return (int)g_Game->get_weeks_played(); }
    int index(EGuest kind) { return static_cast<int>(kind); }
    int round10(double gold) { return (int)std::lround(gold / 10) * 10; }
    int round100(double gold) { return (int)std::lround(gold / 100) * 100; }
    std::string gold_text(int gold) { return std::to_string(gold) + " gold"; }
    std::string signed_text(int n) { return (n > 0 ? "+" : "") + std::to_string(n); }

    std::string capital(std::string text) {
        if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
        return text;
    }

    std::string list(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) text += i + 1 == names.size() ? " and " : ", ";
            text += names[i];
        }
        return text;
    }

    const char* with_whom(EFaction faction) {
        switch (faction) {
            case EFaction::GUARD:     return "with the guard";
            case EFaction::CITY_HALL: return "with the city hall";
            case EFaction::NOBILITY:  return "with the nobility";
            default:                  return "with the church";
        }
    }

    cRival* rival(const sGuest& guest) { return g_Game->rivals().rival_named(guest.Name); }

    /// The girl of a rival who seeks protection, still in his house; or nullptr.
    sGirl* rivals_girl(const sGuest& guest) {
        cRival* owner = guest.RivalGirl ? rival(guest) : nullptr;
        return owner ? owner->m_Girls.find_by_id(guest.RivalGirl) : nullptr;
    }

    /// A free girl of a rival who would rather be somewhere else; the rival has enough others.
    std::pair<cRival*, sGirl*> rivals_runaway() {
        std::vector<std::pair<cRival*, sGirl*>> found;
        for (auto& rival : g_Game->rivals().GetRivals()) {
            if (rival->is_defeated() || rival->num_girls() <= prison::RIVAL_KEEPS_GIRLS) continue;
            sGirl* saddest = nullptr;
            rival->m_Girls.apply([&](sGirl& girl) {
                if (girl.is_slave() || girl.is_dead() || girl.GetID() == rival->m_CourtGirl) return;
                if (!saddest || girl.happiness() < saddest->happiness()) saddest = &girl;
            });
            if (saddest) found.emplace_back(rival.get(), saddest);
        }
        return found.empty() ? std::pair<cRival*, sGirl*>{nullptr, nullptr} : found[g_Dice % (int)found.size()];
    }

    bool wants_truce(const cRival& rival) {
        return rival.at_war() && (rival.m_OffersTruce || rival.m_NumGangs <= g_Game->gang_manager().GetNumGangs());
    }

    /// Up to four traits that everybody in her street knows of.
    std::string known_traits(const sGirl& girl) {
        std::vector<std::string> names;
        for (const auto& info : girl.get_trait_info()) {
            if (info.active && std::find(names.begin(), names.end(), info.trait->display_name()) == names.end()) {
                names.push_back(info.trait->display_name());
            }
        }
        std::sort(names.begin(), names.end());
        if (names.size() > 4) names.resize(4);
        return list(names);
    }

    std::string looks(const sGirl& girl) {
        std::vector<SKILLS> skills;
        for (auto skill : SkillsRange) skills.push_back(skill);
        std::stable_sort(skills.begin(), skills.end(), [&](SKILLS a, SKILLS b) { return girl.get_skill(a) > girl.get_skill(b); });
        std::stringstream ss;
        ss << "Beauty " << girl.beauty() << ", charisma " << girl.charisma() << ", intelligence " << girl.intelligence()
           << ", constitution " << girl.constitution() << ". Best at: ";
        for (int i = 0; i < 3; ++i) ss << (i ? ", " : "") << get_skill_name(skills[i]) << " " << girl.get_skill(skills[i]);
        return ss.str() + ".";
    }

    /// The player's school, if it has room for one more girl.
    cBuilding* school_with_room() {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::SCHOOL && building->free_rooms() > 0) return building.get();
        }
        return nullptr;
    }

    /// The player's girl with this ID in one of his buildings, or nullptr.
    sGirl* at_work(std::uint64_t id) {
        for (const auto& building : g_Game->buildings().buildings()) {
            if (sGirl* girl = building->girls().find_by_id(id); girl && !girl->is_dead()) return girl;
        }
        return nullptr;
    }
}

const char* key(EGuest kind) { return KEYS[index(kind)]; }

int with_word(int points, int word) {
    if (points == 0) return 0;
    return points > 0 ? points + word : std::min(0, points + word);
}

int manners(const sGirl& girl) { return (girl.refinement() + girl.charisma()) / 2; }

const sPay& pay_for(int manners) {
    const sPay* pay = &PAY[0];
    for (const auto& step : PAY) if (manners >= step.Manners) pay = &step;
    return *pay;
}

bool is_ward(const sGirl& girl) {
    return g_Game && g_Game->audiences().ward().Girl != 0 && g_Game->audiences().ward().Girl == girl.GetID();
}

std::string why_not(const sGirl& girl, JOBS job, EActivity activity) {
    if (!is_ward(girl)) return "";
    if (job != JOB_TRAINING && activity != EActivity::FUCKING && activity != EActivity::TEASING &&
        activity != EActivity::SUBMISSION && activity != EActivity::FIGHTING) return "";
    return capital(g_Game->audiences().ward().Lord) + " sent her to learn manners, not this.";
}

// ---- the guests -----------------------------------------------------------------------------------------------------

void cAudiences::reset() { *this = cAudiences{}; }

sGuest& cAudiences::comes(EGuest kind, std::shared_ptr<sGirl> girl) {
    sGuest guest;
    guest.Kind = kind;
    guest.Id = m_NextId++;
    guest.Girl = std::move(girl);
    m_LastWeek[index(kind)] = now();
    m_Waiting.push_back(std::move(guest));
    return m_Waiting.back();
}

bool cAudiences::still_here(const sGuest& guest) const {
    switch (guest.Kind) {
        case EGuest::TOWN:      return g_Game->town_events().waits();
        case EGuest::DEBTOR:    return g_Game->debt_book().HasPending;
        case EGuest::APPLICANT: return g_Game->applicants().girl() && g_Game->applicants().building();
        case EGuest::SHELTER:   return guest.RivalGirl ? rivals_girl(guest) != nullptr : guest.Girl != nullptr;
        case EGuest::ENVOY: {
            const cRival* master = rival(guest);
            return master && !master->is_defeated() && master->at_war() == guest.Truce;
        }
        default:                return guest.Girl != nullptr;
    }
}

const std::vector<sGuest>& cAudiences::waiting() {
    m_Waiting.erase(std::remove_if(m_Waiting.begin(), m_Waiting.end(),
                                   [&](const sGuest& guest) { return !still_here(guest); }), m_Waiting.end());
    return m_Waiting;
}

const sGirl* cAudiences::girl_of(const sGuest& guest) {
    if (guest.Kind == EGuest::APPLICANT) return g_Game->applicants().girl().get();
    if (guest.Kind == EGuest::TOWN) return g_Game->town_events().girl();
    return guest.RivalGirl ? rivals_girl(guest) : guest.Girl.get();
}

std::string cAudiences::title(const sGuest& guest) {
    const sGirl* girl = girl_of(guest);
    const std::string name = girl ? girl->FullName() : "A woman";
    switch (guest.Kind) {
        case EGuest::TOWN:       return g_Game->town_events().visitor();
        case EGuest::DEBTOR: {
            const auto& debtor = g_Game->debt_book().Pending;
            return capital(debtor.Who) + " owes you " + gold_text(debtor.Amount);
        }
        case EGuest::APPLICANT:  return name + " asks for work";
        case EGuest::CASINO:     return name + " cannot pay what she lost";
        case EGuest::SHELTER:    return name + " asks for your protection";
        case EGuest::RUNAWAY:    return "A runaway slave asks you to hide her";
        case EGuest::COMMISSION: return capital(guest.Name) + " has a commission for you";
        case EGuest::ENVOY:      return "An envoy of " + guest.Name + " is here";
        case EGuest::GIFT:       return capital(guest.Name) + " sends you a gift";
    }
    return "";
}

std::string cAudiences::matter(const sGuest& guest) {
    switch (guest.Kind) {
        case EGuest::TOWN:       return g_Game->town_events().matter();
        case EGuest::DEBTOR:     return "He has not paid his note in time";
        case EGuest::APPLICANT: {
            const cBuilding* building = g_Game->applicants().building();
            return building ? "She would like to live at " + building->name() : std::string();
        }
        case EGuest::CASINO:     return "She offers herself as your debt slave";
        case EGuest::SHELTER:    return guest.RivalGirl ? "She ran away from " + guest.Name
                                                        : "A creditor wants " + gold_text(guest.Gold) + " from her";
        case EGuest::RUNAWAY:    return "She ran away from " + guest.Name;
        case EGuest::COMMISSION: return "His maid should learn the manners of a lady";
        case EGuest::ENVOY:      return guest.Truce ? "He asks for a truce" : "He asks for a loan of " + gold_text(guest.Gold);
        case EGuest::GIFT:       return "A slave, in thanks for your feast";
    }
    return "";
}

bool cAudiences::receive(int id) {
    if (m_Present) return false;
    waiting();
    const auto it = std::find_if(m_Waiting.begin(), m_Waiting.end(), [&](const sGuest& guest) { return guest.Id == id; });
    if (it == m_Waiting.end()) return false;
    m_Present = std::move(*it);
    m_Waiting.erase(it);
    m_Thinks = false;
    if (ask()) return true;
    m_Present.reset();
    return false;
}

bool cAudiences::ask() {
    const char* event = events::AUDIENCE;
    sGirl* girl = nullptr;
    switch (m_Present->Kind) {
        case EGuest::TOWN:
            event = g_Game->town_events().script_event();
            girl = g_Game->town_events().girl();
            break;
        case EGuest::DEBTOR:    event = events::DEBT_CUSTOMER; break;
        case EGuest::APPLICANT: event = events::APPLICANT; break;
        case EGuest::CASINO:
            event = events::GIRL_DEBT_OFFER_CASINO;
            girl = m_Present->Girl.get();
            break;
        default: break;
    }
    g_LogFile.info("audience", "The player receives: ", title(*m_Present));
    auto script = girl ? girl->TriggerEvent(event) : g_Game->script_manager().GetGlobalEventMapping()->RunAsync(event, {});
    if (!script) return false;
    script->SetDoneCallback([](const scripting::sScriptValue&) { if (g_Game) g_Game->audiences().over(); });
    return true;
}

void cAudiences::over() {
    if (!m_Present) return;
    if (m_Thinks) {
        // back to his place among the others
        const auto after = std::find_if(m_Waiting.begin(), m_Waiting.end(), [&](const sGuest& guest) { return guest.Id > m_Present->Id; });
        m_Waiting.insert(after, std::move(*m_Present));
    }
    m_Present.reset();
    m_Thinks = false;
}

void cAudiences::receive_all() {
    std::vector<int> ids;
    for (const auto& guest : waiting()) ids.push_back(guest.Id);
    for (int id : ids) {
        receive(id);
        scripting::answer_headless_dialogs();
    }
}

// ---- the companion and the scribe -----------------------------------------------------------------------------------

int cAudiences::word(bool nobility) const { return m_Present ? household::companions_word(nobility) : 0; }

int cAudiences::favour(EFaction faction, int points) const {
    return with_word(points, word(faction == EFaction::NOBILITY));
}

int cAudiences::cheaper(int gold) const { return (int)std::lround(gold * (100 - WORD_PERCENT * word()) / 100.0); }

int cAudiences::dearer(int gold) const { return (int)std::lround(gold * (100 + WORD_PERCENT * word()) / 100.0); }

bool cAudiences::scribe_knows() const { return m_Present && household::scribe_finds_out(); }

std::string cAudiences::effect(EFaction faction, int points) const {
    if (!scribe_knows()) return "";
    return " (" + signed_text(favour(faction, points)) + " " + with_whom(faction) + ")";
}

std::string cAudiences::note() const {
    if (!scribe_knows()) return "";
    const sGirl* girl = girl_of(*m_Present);
    std::string text;
    switch (m_Present->Kind) {
        case EGuest::DEBTOR:
            text = g_Game->debt_book().Pending.HasGold ? "he has the gold, and keeps it at home." : "he has nothing anybody could take.";
            break;
        case EGuest::APPLICANT:
        case EGuest::CASINO:
        case EGuest::SHELTER:
        case EGuest::RUNAWAY:
        case EGuest::GIFT: {
            const std::string traits = girl ? known_traits(*girl) : "";
            text = traits.empty() ? "nobody has anything special to say about her." : "people say of her: " + traits + ".";
            break;
        }
        case EGuest::COMMISSION:
            if (girl) text = "her manners are at " + std::to_string(manners(*girl)) + " now.";
            break;
        case EGuest::ENVOY:
            if (const cRival* master = rival(*m_Present)) {
                text = m_Present->Name + " has " + std::to_string(master->m_NumGangs) + (master->m_NumGangs == 1 ? " gang" : " gangs") +
                       " and " + gold_text(std::max(0, master->m_Gold)) + " left.";
            }
            break;
        case EGuest::TOWN: break;
    }
    return text.empty() ? "" : "\n\nYour scribe has asked around: " + text;
}

// ---- when a new guest comes -----------------------------------------------------------------------------------------

bool cAudiences::fits(EGuest kind) {
    const bool girl = now() - m_GirlWeek >= GIRL_PAUSE;
    auto& town = g_Game->factions();
    switch (kind) {
        case EGuest::SHELTER:    return girl && town.tier(EFaction::CHURCH) >= ETier::NEUTRAL;
        case EGuest::RUNAWAY:    return girl;
        case EGuest::COMMISSION: return m_Ward.Girl == 0 && school_with_room() && town.tier(EFaction::NOBILITY) >= ETier::FAVOURABLE;
        case EGuest::ENVOY: {
            if (g_Game->rivals().no_deals_weeks() > 0) return false;
            for (const auto& rival : g_Game->rivals().GetRivals()) {
                if (rival->is_defeated()) continue;
                if (wants_truce(*rival)) return true;
                if (rival->at_war() || !rival->m_InTrouble) continue;
                if (std::none_of(m_Loans.begin(), m_Loans.end(), [&](const sLoan& loan) { return loan.Rival == rival->m_Name; })) return true;
            }
            return false;
        }
        case EGuest::GIFT:       return girl;
        default:                 return false;
    }
}

bool cAudiences::invite(EGuest kind) {
    if (!fits(kind)) return false;
    switch (kind) {
        case EGuest::SHELTER: {
            const int debt = 10 * g_Dice.closed_uniform(SHELTER_MIN_DEBT / 10, SHELTER_MAX_DEBT / 10);
            if (g_Dice.percent(SHELTER_FROM_RIVAL)) {
                if (auto [owner, girl] = rivals_runaway(); girl) {
                    sGuest& guest = comes(kind);
                    guest.Name = owner->m_Name;
                    guest.RivalGirl = girl->GetID();
                    guest.Gold = debt;
                    guest.Home = owner->home();
                    return true;
                }
            }
            auto girl = g_Game->CreateRandomGirl(SpawnReason::RECRUITED);
            if (!girl) return false;
            sGuest& guest = comes(kind, std::move(girl));
            guest.Gold = debt;
            guest.Home = districts::ALL[g_Dice % districts::COUNT];
            return true;
        }
        case EGuest::RUNAWAY: {
            auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            if (!girl) return false;
            const int reward = std::clamp(round10(g_Game->tariff().slave_sell_price(*girl) * REWARD_PERCENT / 100.0), REWARD_MIN, REWARD_MAX);
            sGuest& guest = comes(kind, std::move(girl));
            guest.Name = prison::random_owner();
            guest.Gold = reward;
            return true;
        }
        case EGuest::COMMISSION: {
            // she can lay a table, and not much more; a woman whose traits alone make her charming needs no school
            std::shared_ptr<sGirl> girl;
            for (int tries = 0; tries < 30; ++tries) {
                girl = g_Game->CreateRandomGirl(SpawnReason::RECRUITED);
                if (!girl) return false;
                auto start_at = [&](STATS stat, int value) {        // with what her traits add
                    girl->set_stat(stat, value);
                    girl->set_stat(stat, 2 * value - girl->get_stat(stat));
                    return girl->get_stat(stat) <= value;
                };
                const bool plain = start_at(STAT_REFINEMENT, g_Dice.closed_uniform(0, 10));
                if (start_at(STAT_CHARISMA, g_Dice.closed_uniform(25, 35)) && plain) break;
            }
            girl->set_stat(STAT_OBEDIENCE, 70);
            comes(kind, std::move(girl)).Name = LORDS[g_Dice % (int)std::size(LORDS)];
            return true;
        }
        case EGuest::ENVOY: {
            std::vector<cRival*> senders;
            for (auto& rival : g_Game->rivals().GetRivals()) {
                if (rival->is_defeated()) continue;
                const bool owes = std::any_of(m_Loans.begin(), m_Loans.end(), [&](const sLoan& loan) { return loan.Rival == rival->m_Name; });
                if (wants_truce(*rival)) { senders = {rival.get()}; break; }
                if (!rival->at_war() && rival->m_InTrouble && !owes) senders.push_back(rival.get());
            }
            if (senders.empty()) return false;
            cRival& sender = *senders[g_Dice % (int)senders.size()];
            sGuest& guest = comes(kind);
            guest.Name = sender.m_Name;
            guest.Truce = sender.at_war();
            guest.Gold = guest.Truce ? round10(std::min(g_Game->rivals().ransom(sender), std::max(0, sender.m_Gold)) / 2.0)
                                     : std::clamp(round100(sender.trouble_line()), LOAN_MIN, LOAN_MAX);
            return true;
        }
        case EGuest::GIFT: {
            auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            if (!girl) return false;
            girl->m_SlaveOrigin = ESlaveOrigin::MARKET;
            comes(kind, std::move(girl)).Name = LORDS[g_Dice % (int)std::size(LORDS)];
            return true;
        }
        default: return false;
    }
}

void cAudiences::after_feast(int grade, bool grand) {
    if (grade >= GIFT_GRADE && fits(EGuest::GIFT) && g_Dice.percent(GIFT_CHANCE * (grand ? 2 : 1))) invite(EGuest::GIFT);
}

// ---- the letters ----------------------------------------------------------------------------------------------------

const char* addressee(EGuest kind) {
    switch (kind) {
        case EGuest::SHELTER:    return "the temple, for a woman who seeks protection";
        case EGuest::COMMISSION: return "a lord, for a maid your school can teach";
        default:                 return "the rivals, for an envoy with an offer";
    }
}

std::string cAudiences::why_no_letter(EGuest kind) {
    if (!residence::has(residence::STUDY)) return "you have no study";
    if (m_Letter) return "you wrote a letter this week";
    if (const int weeks = LETTER_PAUSE - (now() - m_LetterWeek); weeks > 0) {
        return "your next letter can go out in " + std::to_string(weeks) + (weeks == 1 ? " week" : " weeks");
    }
    if (std::find(std::begin(LETTERS), std::end(LETTERS), kind) == std::end(LETTERS)) return "nobody would answer";
    if (now() - m_LastWeek[index(kind)] >= NEW_REPEAT) {
        if (fits(kind)) {
            // a good scribe finds the words herself
            return g_Game->allow_cheats() || household::scribe_finds_out() || g_Game->GetTalkCount() > 0 ? "" : "you have no interaction left for it";
        }
        switch (kind) {
            case EGuest::SHELTER:
                if (g_Game->factions().tier(EFaction::CHURCH) < ETier::NEUTRAL) return "the church does not trust you with her";
                break;
            case EGuest::COMMISSION:
                if (m_Ward.Girl != 0) return "you teach a lord's maid already";
                return school_with_room() ? "the nobility does not like you enough" : "you have no school with a free room";
            default:
                return "no rival needs a truce or a loan";
        }
    }
    return "one came to you not long ago";
}

bool cAudiences::write_letter(EGuest kind) {
    if (!why_no_letter(kind).empty()) return false;
    if (!g_Game->allow_cheats() && !household::scribe_finds_out()) g_Game->AddTalkCount(-1);
    m_Letter = kind;
    m_LetterWeek = now();
    return true;
}

void cAudiences::letter_week() {
    if (!m_Letter) return;
    const EGuest kind = *m_Letter;
    m_Letter.reset();
    if (!invite(kind)) {
        g_Game->push_message(std::string("Nobody answered your letter to ") + addressee(kind) + ".", COLOR_WARNING);
    }
}

// ---- the new guests -------------------------------------------------------------------------------------------------

prison::sChance cAudiences::shelter_chance(const sGuest& guest) const {
    const sGirl* girl = girl_of(guest);
    if (!girl) return {};
    std::vector<std::pair<std::string, double>> more{{"she came to you for help", SHELTER_CAME}};
    if (const int points = word()) more.emplace_back("the word of your companion", WORD_PERCENT * points);
    if (guest.RivalGirl) more.emplace_back("how content she is with " + guest.Name, (50 - girl->happiness()) / (double)prison::RIVAL_CONTENT);
    return prison::willing(*girl, guest.Home, more);
}

int cAudiences::more_chance(const sGuest& guest) const {
    const cRival* master = rival(guest);
    if (!master) return 0;
    int chance = MORE_CHANCE + WORD_PERCENT * word() + (bodyguard::on_duty() ? bodyguard::ENVOY : 0);
    if (master->m_OffersTruce) chance += MORE_LOSING;
    if (master->is(diplomacy::ECharacter::CAUTIOUS)) chance += MORE_CAUTIOUS;
    if (master->is(diplomacy::ECharacter::VENGEFUL)) chance += MORE_VENGEFUL;
    return std::clamp(chance, 5, 95);
}

std::string cAudiences::text() const {
    if (!m_Present) return "";
    const sGuest& guest = *m_Present;
    const sGirl* girl = girl_of(guest);
    std::stringstream ss;
    switch (guest.Kind) {
        case EGuest::SHELTER:
            if (!girl) return "";
            ss << girl->FullName() << ", " << girl->age() << ", ";
            if (guest.RivalGirl) {
                ss << "ran away from " << guest.Name << " and asks you for protection. She still owes the house "
                   << gold_text(guest.Gold) << ".";
            } else {
                ss << "asks you for protection. A creditor wants " << gold_text(guest.Gold) << " from her and has threatened to take "
                   << "her to the slave market.";
            }
            ss << "\n" << looks(*girl);
            break;
        case EGuest::RUNAWAY:
            if (!girl) return "";
            ss << girl->FullName() << ", " << girl->age() << ", stands at your back door. She is a slave and ran away from "
               << guest.Name << ". \"Please hide me.\"\n" << looks(*girl)
               << "\nHer owner looks for her and pays " << gold_text(guest.Gold) << " to whoever brings her back.";
            break;
        case EGuest::COMMISSION:
            if (!girl) return "";
            ss << capital(guest.Name) << " wants to make a lady of " << girl->FullName() << ", his maid. You would have her for "
               << COMMISSION_WEEKS << " weeks. She should learn refinement and charisma, as in the service course of your school. "
               << "He pays by the average of the two at the end:";
            for (const auto& pay : PAY) if (pay.Gold > 0) ss << "\n" << pay.Manners << " or more: " << gold_text(pay.Gold);
            ss << "\nBelow " << PAY[1].Manners << " he pays nothing and will be displeased.";
            break;
        case EGuest::ENVOY: {
            const cRival* master = rival(guest);
            if (!master) return "";
            if (guest.Truce) {
                ss << "The envoy of " << guest.Name << " bows. \"This war costs us both. My master proposes a truce of "
                   << diplomacy::TRUCE_WEEKS << " weeks.\"";
                if (master->m_OffersTruce) ss << " For it he would give up a third of his businesses.";
            } else {
                ss << "The envoy of " << guest.Name << " bows less deeply than he should. \"My master is short of gold this season. Lend him "
                   << gold_text(guest.Gold) << " for " << LOAN_WEEKS << " weeks, and you have it back with " << LOAN_PERCENT
                   << " percent.\"";
            }
            break;
        }
        case EGuest::GIFT:
            if (!girl) return "";
            ss << capital(guest.Name) << " enjoyed your feast and sends you " << girl->FullName() << ", " << girl->age()
               << ", a slave with papers, as a gift.\n" << looks(*girl);
            break;
        default: return "";
    }
    return ss.str() + note();
}

std::vector<sOption> cAudiences::options() const {
    std::vector<sOption> list;
    if (!m_Present) return list;
    const sGuest& guest = *m_Present;
    auto add = [&](EAnswer answer, const std::string& label) { list.push_back({answer, label}); };
    auto afford = [](int gold) { return g_Game->gold().afford(gold); };
    auto percent = [](int chance) { return std::to_string(chance) + "%"; };
    switch (guest.Kind) {
        case EGuest::SHELTER: {
            const int debt = cheaper(guest.Gold);
            if (afford(debt)) {
                add(EAnswer::PAY, "Pay her debt of " + gold_text(debt) + " and offer her work (" +
                                  percent(shelter_chance(guest).Percent) + " that she stays)");
            }
            if (afford(TEMPLE_GOLD)) {
                add(EAnswer::TEMPLE, "Send her to the temple with " + gold_text(TEMPLE_GOLD) + effect(EFaction::CHURCH, TEMPLE_CHURCH));
            }
            add(EAnswer::REFUSE, "Send her away");
            break;
        }
        case EGuest::RUNAWAY:
            add(EAnswer::HIDE, "Hide her (the guard will notice)");
            add(EAnswer::SEND_BACK, "Send her back to her owner for " + gold_text(dearer(guest.Gold)));
            add(EAnswer::GUARD, "Hand her over to the guard" + effect(EFaction::GUARD, RUNAWAY_GUARD));
            break;
        case EGuest::COMMISSION:
            if (school_with_room()) add(EAnswer::TAKE, "Take the commission");
            add(EAnswer::REFUSE, "Decline politely");
            break;
        case EGuest::ENVOY: {
            const std::string chance = scribe_knows() ? " (" + percent(more_chance(guest)) + ")" : "";
            if (guest.Truce) {
                add(EAnswer::TRUCE, "Accept the truce");
                if (guest.Gold > 0) add(EAnswer::MORE, "\"And " + gold_text(guest.Gold) + " for my trouble.\"" + chance);
            } else if (afford(guest.Gold)) {
                add(EAnswer::LEND, "Lend him the " + gold_text(guest.Gold));
                add(EAnswer::MORE, "\"With " + std::to_string(LOAN_PERCENT_MORE) + " percent, then.\"" + chance);
            }
            add(EAnswer::REFUSE, "Throw him out");
            break;
        }
        case EGuest::GIFT:
            add(EAnswer::TAKE, "Accept the gift");
            add(EAnswer::REFUSE, "Decline politely");
            break;
        default: return list;
    }
    add(EAnswer::WAIT, "Let me think about it");
    return list;
}

std::string cAudiences::answer(EAnswer answer) {
    if (!m_Present) return "";
    if (answer == EAnswer::WAIT) {
        think_about_it();
        return "";
    }
    const sGuest& guest = *m_Present;
    if (!still_here(guest)) return "";
    switch (guest.Kind) {
        case EGuest::SHELTER:
            return answer == EAnswer::REFUSE ? girl_of(guest)->FullName() + " pulls up her hood and goes." : shelter(answer == EAnswer::TEMPLE);
        case EGuest::RUNAWAY:
            return runaway(answer);
        case EGuest::ENVOY:
            return envoy(answer);
        case EGuest::GIFT: {
            if (answer != EAnswer::TAKE) return "The servant takes her home again. " + capital(guest.Name) + " will not mind.";
            girl_came();
            const std::string name = guest.Girl->FullName();
            return name + " is yours now, with papers. " + g_Game->household().arrive(guest.Girl, DUNGEON_NEWSLAVE);
        }
        case EGuest::COMMISSION: {
            cBuilding* school = school_with_room();
            if (answer != EAnswer::TAKE || !school) return capital(guest.Name) + " will find another house for her.";
            auto girl = guest.Girl;
            girl->m_OnboardingWeeks = household::ONBOARDED;
            girl->set_default_house_percent();
            girl->FullJobReset(JOB_RESTING);
            m_Ward = {girl->GetID(), guest.Name, COMMISSION_WEEKS};
            school->add_girl(girl);
            g_Game->job_manager().assign_job(*girl, JOB_COURSE_SERVICE, EJobShift::FULL);
            return girl->FullName() + " takes a room in " + school->name() + " and starts the service course. In " +
                   std::to_string(COMMISSION_WEEKS) + " weeks her lord comes for her.";
        }
        default: return "";
    }
}

void cAudiences::girl_came() { m_GirlWeek = now(); }

std::string cAudiences::shelter(bool temple) {
    sGuest& guest = *m_Present;
    cRival* owner = guest.RivalGirl ? rival(guest) : nullptr;
    sGirl* girl = owner ? rivals_girl(guest) : guest.Girl.get();
    const std::string name = girl->FullName();
    if (temple) {
        if (!g_Game->gold().misc_debit(TEMPLE_GOLD)) return "";
        g_Game->factions().change(EFaction::CHURCH, favour(EFaction::CHURCH, TEMPLE_CHURCH), "a woman you sent to the temple");
        if (owner) g_Game->girl_pool().GiveGirl(owner->m_Girls.TakeGirl(girl));
        return "The priests take " + name + " in. Nobody dares to collect a debt at the altar.";
    }

    const int debt = cheaper(guest.Gold);
    if (!g_Dice.percent(shelter_chance(guest).Percent)) {
        return name + " hears what kind of work it is and shakes her head. She would rather take her chances. You pay nothing.";
    }
    if (!g_Game->gold().misc_debit(debt)) return "";
    std::shared_ptr<sGirl> comes = owner ? owner->m_Girls.TakeGirl(girl) : guest.Girl;
    if (owner) {
        const int points = poaching::is_pride(*owner, *comes) ? poaching::POACHED_PRIDE : poaching::POACHED;
        g_Game->rivals().lost_in_prison(*owner, *comes, points, "the girls you took in", false);
        comes->FullJobReset(JOB_RESTING);
    }
    comes->m_PrisonDebt = debt * prison::WORK_OFF_PERCENT / 100;
    comes->set_default_house_percent();
    girl_came();
    std::string text = "You pay the " + gold_text(debt) + ", and " + name + " works for you now. She works off " +
                       gold_text(comes->m_PrisonDebt) + ". ";
    text += g_Game->household().arrive(comes, DUNGEON_NEWGIRL);
    if (owner) text += " " + owner->m_Name + " will want revenge.";
    return text;
}

std::string cAudiences::runaway(EAnswer answer) {
    sGuest& guest = *m_Present;
    sGirl& girl = *guest.Girl;
    const std::string name = girl.FullName();
    switch (answer) {
        case EAnswer::HIDE:
            girl.m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
            girl.m_HidesFrom = guest.Name;
            girl.add_temporary_trait(traits::HIDDEN_SLAVE, HIDING_WEEKS);
            g_Game->player().disposition(HIDING_DISPOSITION);
            girl_came();
            return "You let her in and bolt the door. " + g_Game->household().arrive(guest.Girl, DUNGEON_NEWSLAVE) +
                   " In your house few people see her. After " + std::to_string(HIDING_WEEKS) + " weeks her owner will have given up.";
        case EAnswer::SEND_BACK: {
            const int reward = dearer(guest.Gold);
            g_Game->gold().misc_credit(reward);
            g_Game->player().disposition(-HIDING_DISPOSITION);
            return "The men of " + guest.Name + " come for " + name + " before dark, and leave " + gold_text(reward) + " on your table.";
        }
        case EAnswer::GUARD:
            g_Game->factions().change(EFaction::GUARD, favour(EFaction::GUARD, RUNAWAY_GUARD), "a runaway slave you handed over");
            return "The patrol leads " + name + " away. The sergeant thanks you for keeping the law.";
        default: return "";
    }
}

std::string cAudiences::envoy(EAnswer answer) {
    sGuest& guest = *m_Present;
    auto& rivals = g_Game->rivals();
    cRival& master = *rival(guest);
    if (answer == EAnswer::REFUSE) {
        master.m_Attitude.change(THROWN_OUT, "an envoy you threw out");
        return std::string("Your men throw him down the steps. ") + (guest.Truce ? "The war goes on." : guest.Name + " will remember it.");
    }
    const bool more = answer == EAnswer::MORE;
    if (more && !g_Dice.percent(more_chance(guest))) {
        master.m_Attitude.change(MORE_REFUSED, "an envoy you asked for too much");
        return std::string("\"My master expected a man of honour.\" The envoy turns on his heel. ") +
               (guest.Truce ? "The war goes on." : "There will be no loan.");
    }
    if (guest.Truce) {
        std::string text = guest.Name + " keeps the peace for " + std::to_string(diplomacy::TRUCE_WEEKS) + " weeks.";
        if (master.m_OffersTruce) {
            const int businesses = rivals.accept_truce(master);
            if (businesses > 0) text += " You get " + std::to_string(businesses) + (businesses == 1 ? " business" : " businesses") + " of its.";
        } else {
            rivals.truce(master);
        }
        if (more) {
            const int gold = std::min(guest.Gold, std::max(0, master.m_Gold));
            master.m_Gold -= gold;
            g_Game->gold().misc_credit(gold);
            text += " The envoy counts " + gold_text(gold) + " onto the table.";
        } else {
            master.m_Attitude.change(TRUCE_THANKS, "the truce you agreed to");
        }
        return text;
    }
    if (!g_Game->gold().misc_debit(guest.Gold)) return "";
    master.m_Gold += guest.Gold;
    master.m_Attitude.change(more ? LOAN_THANKS_MORE : LOAN_THANKS, "the gold you lent it");
    const int due = guest.Gold * (100 + (more ? LOAN_PERCENT_MORE : LOAN_PERCENT)) / 100;
    m_Loans.push_back({guest.Name, due, LOAN_WEEKS});
    return "The envoy signs for the " + gold_text(guest.Gold) + ". In " + std::to_string(LOAN_WEEKS) + " weeks " + guest.Name + " owes you " +
           gold_text(due) + ".";
}

// ---- the week -------------------------------------------------------------------------------------------------------

void cAudiences::leaves(sGuest& guest, std::vector<std::string>& told) {
    switch (guest.Kind) {
        case EGuest::TOWN:      told.push_back(g_Game->town_events().refused()); break;
        case EGuest::DEBTOR:    told.push_back(g_Game->debt_book().resolve(customer_debts::SELL)); break;
        case EGuest::APPLICANT:
            told.push_back(g_Game->applicants().girl()->FullName() + " asked you for work, waited, and went home.");
            g_Game->applicants().answer(false);
            break;
        case EGuest::CASINO:
            told.push_back("The guard took " + guest.Girl->FullName() + " away for what she lost at your casino.");
            break;
        default:                told.push_back(title(guest) + ". You had no time, and the matter is closed."); break;
    }
}

void cAudiences::close() {
    waiting();
    auto guests = std::move(m_Waiting);
    m_Waiting.clear();
    std::vector<std::string> told;
    for (auto& guest : guests) leaves(guest, told);
    for (const auto& line : told) if (!line.empty()) g_Game->push_message(line, COLOR_NEUTRAL);
}

void cAudiences::building_sold(int index) {
    g_Game->town_events().building_sold(index);
    g_Game->applicants().building_sold(index);
}

void cAudiences::week_end() {
    ward_week();
    hiding_week();
    loans_week();
    letter_week();

    // a new guest only comes when nobody else did
    const bool quiet = waiting().empty() && g_Game->town_events().last_week() != now() &&
                       g_Game->patrons().pending().Kind == patrons::EPending::NONE;
    if (g_Game->town_events().enabled() && quiet) {
        constexpr EGuest NEW[] = {EGuest::SHELTER, EGuest::RUNAWAY, EGuest::COMMISSION, EGuest::ENVOY};
        int last = -1000;
        std::vector<EGuest> guests;
        for (EGuest kind : NEW) {
            last = std::max(last, m_LastWeek[index(kind)]);
            if (now() - m_LastWeek[index(kind)] >= NEW_REPEAT && fits(kind)) guests.push_back(kind);
        }
        if (now() - last >= NEW_PAUSE && !guests.empty() && g_Dice.percent(NEW_CHANCE)) {
            invite(guests[g_Dice % (int)guests.size()]);
        }
    }

    if (m_Waiting.empty()) return;
    std::string text = m_Waiting.size() == 1 ? "Somebody waits in your house to talk to you: "
                                             : std::to_string(m_Waiting.size()) + " people wait in your house to talk to you: ";
    std::vector<std::string> titles;
    for (const auto& guest : m_Waiting) titles.push_back(title(guest));
    for (std::size_t i = 0; i < titles.size(); ++i) text += (i > 0 ? "; " : "") + titles[i];
    g_Game->push_message(text + ". Receive them in your office before you end the next week.", COLOR_EMPHASIS);
}

void cAudiences::ward_week() {
    if (m_Ward.Girl == 0) return;
    const std::string lord = capital(m_Ward.Lord);
    sGirl* girl = at_work(m_Ward.Girl);
    if (!girl || girl->is_slave()) {
        g_Game->factions().change(EFaction::NOBILITY, COMMISSION_LOST, "a lord's maid you lost");
        g_Game->push_message(lord + " asks for his maid, and you cannot say where she is. Your favour with the nobility: " +
                             std::to_string(COMMISSION_LOST) + ".", COLOR_WARNING);
        m_Ward = {};
        return;
    }
    if (--m_Ward.WeeksLeft > 0) return;
    const int value = manners(*girl);
    const sPay& pay = pay_for(value);
    const std::string name = girl->FullName();
    auto gone = girl->m_Building->remove_girl(girl);
    m_Ward = {};
    g_Game->factions().change(EFaction::NOBILITY, pay.Nobility, "the maid you taught manners");
    if (pay.Gold > 0) g_Game->gold().misc_credit(pay.Gold);
    g_Game->push_message(lord + " comes for " + name + ". Her manners are at " + std::to_string(value) + ". " +
                         (pay.Gold > 0 ? "He is pleased and pays you " + gold_text(pay.Gold) + "."
                                       : "\"I could have left her in the kitchen.\" He pays nothing.") +
                         " Your favour with the nobility: " + signed_text(pay.Nobility) + ".",
                         pay.Gold > 0 ? COLOR_POSITIVE : COLOR_WARNING);
}

void cAudiences::hiding_week() {
    std::vector<sGirl*> hidden;
    for (sGirl* girl : law::illegal_slaves()) if (!girl->m_HidesFrom.empty()) hidden.push_back(girl);
    for (sGirl* girl : hidden) {
        const std::string name = girl->FullName();
        if (!girl->has_active_trait(traits::HIDDEN_SLAVE)) {
            g_Game->push_message(capital(girl->m_HidesFrom) + " has given up looking for " + name + ". She counts as your lawful slave now.",
                                 COLOR_POSITIVE);
            law::forget_brand(*girl);
            continue;
        }
        const bool seen = girl->m_Building && girl->m_Building->type() != BuildingType::HOUSE;
        // nobody looks for her near the altar
        const bool sanctuary = girl->m_Building && !seen && residence::has(residence::CHAPEL);
        if (!sanctuary) g_Game->player().suspicion(seen ? HIDING_SUSPICION_WORK : HIDING_SUSPICION, "hiding a runaway slave");
        if (!g_Dice.percent(sanctuary ? FOUND_CHANCE_CHAPEL : seen ? FOUND_CHANCE_WORK : FOUND_CHANCE)) continue;
        const std::string where = !girl->m_Building ? "your dungeon"
                                : seen ? girl->m_Building->name() : std::string("your house");
        const std::string owner = girl->m_HidesFrom;
        auto gone = girl->m_Building ? girl->m_Building->remove_girl(girl) : g_Game->dungeon().RemoveGirl(girl);
        g_Game->gold().fines(law::CONFISCATION_FINE);
        g_Game->factions().change(EFaction::GUARD, factions::CONFISCATION_GUARD, "a runaway slave you hid");
        g_Game->push_message("Somebody told " + owner + " about " + name + " in " + where + ". The guard takes her back to her owner and fines you " +
                             gold_text(law::CONFISCATION_FINE) + ".", COLOR_WARNING);
    }
}

void cAudiences::loans_week() {
    for (auto& loan : m_Loans) {
        cRival* rival = g_Game->rivals().rival_named(loan.Rival);
        if (!rival || rival->is_defeated()) {
            g_Game->push_message(loan.Rival + " is gone, and with it the " + gold_text(loan.Due) + " it owed you.", COLOR_WARNING);
            loan.Due = 0;
            continue;
        }
        if (--loan.WeeksLeft > 0) continue;
        // it does not pay more than half of what it has in a week
        const int pays = std::min(loan.Due, std::max(0, rival->m_Gold) / 2);
        rival->m_Gold -= pays;
        loan.Due -= pays;
        if (pays > 0) g_Game->gold().misc_credit(pays);
        g_Game->push_message(loan.Due == 0 ? loan.Rival + " pays back the last " + gold_text(pays) + " of your loan."
                                           : loan.Rival + " cannot pay your loan at once. It sends " + gold_text(pays) + " and still owes you " +
                                             gold_text(loan.Due) + ".", loan.Due == 0 ? COLOR_POSITIVE : COLOR_NEUTRAL);
    }
    m_Loans.erase(std::remove_if(m_Loans.begin(), m_Loans.end(), [](const sLoan& loan) { return loan.Due <= 0; }), m_Loans.end());
}

// ---- the save -------------------------------------------------------------------------------------------------------

void cAudiences::save(tinyxml2::XMLElement& el) const {
    for (int i = 0; i < GUESTS; ++i) {
        if (m_LastWeek[i] > -1000) el.SetAttribute((std::string("Week-") + KEYS[i]).c_str(), m_LastWeek[i]);
    }
    if (m_GirlWeek > -1000) el.SetAttribute("GirlWeek", m_GirlWeek);
    if (m_LetterWeek > -1000) el.SetAttribute("LetterWeek", m_LetterWeek);
    if (m_Letter) el.SetAttribute("Letter", key(*m_Letter));
    auto write = [&](const sGuest& guest) {
        auto& g = PushNewElement(el, "Guest");
        g.SetAttribute("Kind", key(guest.Kind));
        if (guest.RivalGirl) g.SetAttribute("RivalGirl", std::to_string(guest.RivalGirl).c_str());
        if (!guest.Name.empty()) g.SetAttribute("Name", guest.Name.c_str());
        if (guest.Gold) g.SetAttribute("Gold", guest.Gold);
        if (guest.Truce) g.SetAttribute("Truce", true);
        g.SetAttribute("Home", districts::key(guest.Home));
        if (guest.Girl) guest.Girl->SaveGirlXML(g);
    };
    if (m_Present) write(*m_Present);
    for (const auto& guest : m_Waiting) write(guest);
    if (m_Ward.Girl != 0) {
        auto& w = PushNewElement(el, "Ward");
        w.SetAttribute("Girl", std::to_string(m_Ward.Girl).c_str());
        w.SetAttribute("Lord", m_Ward.Lord.c_str());
        w.SetAttribute("WeeksLeft", m_Ward.WeeksLeft);
    }
    for (const auto& loan : m_Loans) {
        auto& l = PushNewElement(el, "Loan");
        l.SetAttribute("Rival", loan.Rival.c_str());
        l.SetAttribute("Due", loan.Due);
        l.SetAttribute("WeeksLeft", loan.WeeksLeft);
    }
}

void cAudiences::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    auto text = [](const tinyxml2::XMLElement& e, const char* name) {
        const char* value = e.Attribute(name);
        return std::string(value ? value : "");
    };
    auto id = [&](const tinyxml2::XMLElement& e, const char* name) -> std::uint64_t {
        const std::string value = text(e, name);
        return value.empty() ? 0 : std::strtoull(value.c_str(), nullptr, 10);
    };
    for (int i = 0; i < GUESTS; ++i) el->QueryIntAttribute((std::string("Week-") + KEYS[i]).c_str(), &m_LastWeek[i]);
    m_GirlWeek = el->IntAttribute("GirlWeek", -1000);
    m_LetterWeek = el->IntAttribute("LetterWeek", -1000);
    for (EGuest kind : LETTERS) if (text(*el, "Letter") == key(kind)) m_Letter = kind;
    for (const auto& g : IterateChildElements(*el, "Guest")) {
        const std::string kind = text(g, "Kind");
        const auto found = std::find_if(std::begin(KEYS), std::end(KEYS), [&](const char* k) { return kind == k; });
        if (found == std::end(KEYS)) continue;
        sGuest guest;
        guest.Kind = static_cast<EGuest>(found - std::begin(KEYS));
        guest.Id = m_NextId++;
        guest.RivalGirl = id(g, "RivalGirl");
        guest.Name = text(g, "Name");
        guest.Gold = g.IntAttribute("Gold", 0);
        guest.Truce = g.BoolAttribute("Truce", false);
        districts::by_key(text(g, "Home"), guest.Home);
        if (const auto* girl_el = g.FirstChildElement("Girl")) {
            auto girl = std::make_shared<sGirl>(false);
            if (girl->LoadGirlXML(girl_el)) guest.Girl = std::move(girl);
        }
        m_Waiting.push_back(std::move(guest));
    }
    if (const auto* w = el->FirstChildElement("Ward")) m_Ward = {id(*w, "Girl"), text(*w, "Lord"), w->IntAttribute("WeeksLeft", 1)};
    for (const auto& l : IterateChildElements(*el, "Loan")) {
        m_Loans.push_back({text(l, "Rival"), l.IntAttribute("Due", 0), l.IntAttribute("WeeksLeft", 0)});
    }
}
}
