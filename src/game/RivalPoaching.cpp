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

// Stage 5c: girls change hands between the player and the rivals (Poaching.h). The rival's side of it: what the
// player can do to its girls, and what it does to his.

#include <algorithm>
#include <vector>
#include "ArenaWatch.h"
#include "cRival.h"
#include "Poaching.h"
#include "Bodyguard.h"
#include "Audience.h"
#include "Family.h"
#include "Church.h"
#include "Fear.h"
#include "RivalGirls.h"
#include "IGame.h"
#include "League.h"
#include "Prison.h"
#include "cGold.h"
#include "cTariff.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "cGirlGangFight.h"

extern cRng g_Dice;

namespace {
    /// at most this many girls a rival remembers that the player took from it
    constexpr std::size_t MAX_LOST_GIRLS = 10;
    /// how many of the girls it bought back a rival remembers
    constexpr std::size_t MAX_BOUGHT_BACK = 40;

    int week_now() { return g_Game ? static_cast<int>(g_Game->get_weeks_played()) : 0; }

    /// Her market price (which refreshes her ask price).
    int worth_of(sGirl& girl) { return std::max(1, g_Game->tariff().slave_buy_price(girl)); }

    std::string no_room(const cBuilding* target) {
        if (!target) return "Choose one of your buildings for her first.";
        if (target->free_rooms() <= 0) return target->name() + " has no free room.";
        return {};
    }

    std::string more_gold(long price) {
        return "You need " + std::to_string(price - std::max(0L, (long)g_Game->gold().ival())) + " more gold.";
    }

    /// The player's girls in his buildings (not in the dungeon) for whom `wanted` holds.
    template<class F>
    std::vector<sGirl*> player_girls(F&& wanted) {
        std::vector<sGirl*> found;
        for (auto& building : g_Game->buildings().buildings()) {
            auto& girls = building->girls();
            for (int i = 0; i < (int)girls.num(); ++i) {
                sGirl* girl = girls.get_girl(i);
                if (girl && !girl->is_dead() && wanted(*girl)) found.push_back(girl);
            }
        }
        return found;
    }

    sGirl* player_girl(std::uint64_t id) {
        auto found = player_girls([id](const sGirl& girl) { return girl.GetID() == id; });
        return found.empty() ? nullptr : found.front();
    }

    /// Takes the girl out of the player's building.
    std::shared_ptr<sGirl> take_from_player(sGirl& girl) {
        cBuilding* building = girl.m_Building;
        return building ? building->remove_girl(&girl) : nullptr;
    }

    /// The player's girl with the id in his buildings or in his dungeon (a girl his men took is there).
    sGirl* held_girl(std::uint64_t id) {
        if (sDungeonGirl* prisoner = g_Game->dungeon().GetGirlByID(id)) return prisoner->m_Girl.get();
        return player_girl(id);
    }

    bool in_dungeon(const sGirl& girl) { return g_Game->dungeon().GetGirlByID(girl.GetID()) != nullptr; }

    std::string where_is(const sGirl& girl) {
        if (in_dungeon(girl)) return "your dungeon";
        return girl.m_Building ? girl.m_Building->name() : std::string("your house");
    }

    /// Takes the girl out of the player's building or dungeon.
    std::shared_ptr<sGirl> take_held(sGirl& girl) {
        if (in_dungeon(girl)) return g_Game->dungeon().RemoveGirl(&girl);
        return take_from_player(girl);
    }

    /// She starts with the player: his share of her earnings, and the job of the building.
    void place_with_player(std::shared_ptr<sGirl> girl, cBuilding& target) {
        girl->set_default_house_percent();
        target.add_girl(std::move(girl));
    }
}

std::shared_ptr<sGirl> cRivalManager::lose_to_player(cRival& rival, sGirl& girl, bool remember)
{
    auto taken = rival.m_Girls.TakeGirl(&girl);
    if (!taken) return nullptr;
    // a girl it sold it does not want back
    if (remember) remember_lost(rival, *taken);
    return taken;
}

void cRivalManager::remember_lost(cRival& rival, const sGirl& girl)
{
    // nor one it paid for once already
    if (bought_back(rival, girl)) return;
    rival.m_LostGirls.push_back(girl.GetID());
    if (rival.m_LostGirls.size() > MAX_LOST_GIRLS) {
        auto& forced = rival.m_TakenGirls;
        forced.erase(std::remove(forced.begin(), forced.end(), rival.m_LostGirls.front()), forced.end());
        rival.m_LostGirls.erase(rival.m_LostGirls.begin());
    }
}

void cRivalManager::lost_in_prison(cRival& rival, const sGirl& girl, int points, const std::string& reason,
                                   bool by_force)
{
    rival.m_Attitude.offend(points, reason, rival.is(diplomacy::ECharacter::VENGEFUL));
    player_hit(rival, -1, reason);
    rival.m_HitGirls = true;
    remember_lost(rival, girl);
    if (by_force && !bought_back(rival, girl)) rival.m_TakenGirls.push_back(girl.GetID());
}

// --- the player buys a slave ---

std::string cRivalManager::why_not_buy_girl(const cRival& rival, sGirl& girl, const cBuilding* target) const
{
    std::string why = poaching::why_not_sell(rival, girl);
    if (!why.empty()) return why;
    if (const int weeks = no_deals_weeks()) {
        return "No rival deals with you for " + std::to_string(weeks) + (weeks == 1 ? " more week" : " more weeks") +
               ": you broke your word to " + m_BrokenWith + ".";
    }
    why = no_room(target);
    if (!why.empty()) return why;
    const int price = poaching::sale_price(rival, girl);
    if (!g_Game->gold().afford((double)price)) return more_gold(price);
    return {};
}

std::string cRivalManager::buy_girl(cRival& rival, sGirl& girl, cBuilding& target)
{
    if (!why_not_buy_girl(rival, girl, &target).empty()) return {};
    const int price = poaching::sale_price(rival, girl);
    // while she is still its girl: the pride of the house costs more of its attitude
    const int attitude = poaching::sale_attitude(rival, girl);
    const std::string name = girl.FullName();
    g_Game->gold().slave_cost((double)price);
    rival.m_Gold += price;
    rival.m_Attitude.change(attitude, "your purchases of its girls");
    rival.m_SoldWeek = (int)g_Game->get_weeks_played();
    place_with_player(lose_to_player(rival, girl, false), target);
    return "You bought " + name + " from " + rival.m_Name + " for " + std::to_string(price) + " gold. She is in " +
           target.name() + " now. " + rival.m_Name + " sells you the next girl in " +
           std::to_string(poaching::SALE_PAUSE_WEEKS) + " weeks.";
}

void cRivalManager::win_girl(cRival& rival, sGirl& girl, cBuilding& target)
{
    // it has lost her fairly and does not want her back
    if (auto won = lose_to_player(rival, girl, false)) place_with_player(std::move(won), target);
}

void cRivalManager::lose_girl(cRival& rival, sGirl& girl)
{
    auto lost = take_from_player(girl);
    if (!lost) return;
    lost->end_house_promise();
    lost->house(poaching::RIVAL_HOUSE_PERCENT);
    give_girl(rival, std::move(lost));
}

// --- the player courts a free girl (the study of 25 December) ---

namespace {
    std::string weeks_text(int weeks) { return std::to_string(weeks) + (weeks == 1 ? " week" : " weeks"); }

    /// The building of the player the girl comes to: the one he chose if it has a free room, or another that has.
    cBuilding* home_for(const std::string& chosen) {
        cBuilding* other = nullptr;
        for (auto& building : g_Game->buildings().buildings()) {
            if (building->free_rooms() <= 0) continue;
            if (building->name() == chosen) return building.get();
            if (!other) other = building.get();
        }
        return other;
    }

    void forget_courtship(cRival& rival) {
        rival.m_CourtGirl = 0;
        rival.m_CourtWeeks = 0;
        rival.m_CourtAsks = 0;
        rival.m_CourtPaid = 0;
        rival.m_CourtShare = 0;
        rival.m_CourtAnswered = false;
        rival.m_CourtTarget.clear();
    }

    /// She stays, and the rival knows that he tried: it holds it against him, and leaves her more of her earnings
    /// unless it did so already to keep her. Returns the sentence about her share, or nothing.
    std::string rival_keeps(cRival& rival, sGirl& girl) {
        rival.m_Attitude.change(poaching::OFFER_REFUSED, "your offers to its girls");
        if (rival.m_CourtAnswered || girl.house() <= poaching::MIN_RIVAL_HOUSE_PERCENT) return {};
        girl.house(std::max(poaching::MIN_RIVAL_HOUSE_PERCENT, girl.house() - poaching::KEEP_SHARE));
        return " To keep her, " + rival.m_Name + " now takes only " + std::to_string(girl.house()) +
               "% of her earnings.";
    }

    /// What taking her away costs the player of the rival's attitude, the vengeful rival's double counted in.
    int lure_attitude(const cRival& rival, const sGirl& girl) {
        return (poaching::is_pride(rival, girl) ? poaching::POACHED_PRIDE : poaching::POACHED) *
               (rival.is(diplomacy::ECharacter::VENGEFUL) ? diplomacy::VENGEFUL_FACTOR : 1);
    }
}

sGirl* cRivalManager::courted(const cRival& rival) const
{
    if (rival.m_CourtGirl == 0) return nullptr;
    return const_cast<cRival&>(rival).m_Girls.find_by_id(rival.m_CourtGirl);
}

int cRivalManager::court_weeks_left(const cRival& rival) const
{
    return std::max(0, poaching::COURT_WEEKS - rival.m_CourtWeeks);
}

std::string cRivalManager::why_not_court(const cRival& rival, const sGirl& girl, const cBuilding* target) const
{
    if (girl.is_slave()) return "She is a slave: buy her, or send a gang for her.";
    if (rival.m_CourtGirl == girl.GetID()) return "You court her already.";
    if (const sGirl* other = courted(rival)) {
        return "You court " + other->FullName() + " of this house: one girl of a house at a time.";
    }
    return no_room(target);
}

int cRivalManager::court_asks(const cRival& rival, sGirl& girl) const
{
    // she named her price when he began
    if (rival.m_CourtGirl == girl.GetID()) return rival.m_CourtAsks;
    const poaching::sCourtEnd end = poaching::court_end(rival, girl);
    // a fighter of the arena is worth more, and it counts whether she finds with the player what she wants (Transfers.h)
    const auto& transfers = g_Game->league().transfers();
    return poaching::gold_for(end.Happiness - transfers.court_points(girl), end.House, poaching::player_house_percent(),
                              static_cast<int>(static_cast<long long>(std::max(worth_of(girl), transfers.least_worth(girl))) * transfers.league_percent(girl) / 100),
                              poaching::is_pride(rival, girl));
}

std::string cRivalManager::court(cRival& rival, sGirl& girl, cBuilding& target)
{
    if (!why_not_court(rival, girl, &target).empty()) return {};
    const int asks = court_asks(rival, girl);
    rival.m_CourtGirl = girl.GetID();
    rival.m_CourtWeeks = 0;
    rival.m_CourtAsks = asks;
    rival.m_CourtPaid = 0;
    rival.m_CourtShare = poaching::player_house_percent();
    rival.m_CourtAnswered = false;
    rival.m_CourtTarget = target.name();
    return "You court " + girl.FullName() + " of " + rival.m_BrothelName + ": " +
           (asks > 0 ? std::to_string(asks) + " gold in " + std::to_string(poaching::COURT_WEEKS) + " weekly gifts"
                     : std::string("no gold")) +
           ", and you take " + std::to_string(rival.m_CourtShare) + "% of her earnings. She comes in " +
           weeks_text(poaching::COURT_WEEKS) + ".";
}

std::string cRivalManager::give_up_courting(cRival& rival)
{
    if (rival.m_CourtGirl == 0) return {};
    sGirl* girl = courted(rival);
    const std::string name = girl ? girl->FullName() : std::string("her");
    std::string text = "You give " + name + " up.";
    // before the first week is over nobody knows of it
    if (rival.m_CourtWeeks > 0) {
        if (rival.m_CourtPaid > 0) text += " Your gifts of " + std::to_string(rival.m_CourtPaid) + " gold are lost.";
        text += " " + rival.m_Name + " takes your courting badly.";
        if (girl) text += rival_keeps(rival, *girl);
        else rival.m_Attitude.change(poaching::OFFER_REFUSED, "your offers to its girls");
    }
    forget_courtship(rival);
    return text;
}

std::string cRivalManager::court_text(const cRival& rival, sGirl& girl) const
{
    if (girl.is_slave()) return {};
    const int asks = court_asks(rival, girl);
    if (rival.m_CourtGirl == girl.GetID()) {
        const int left = court_weeks_left(rival);
        return "You court her: " + std::to_string(rival.m_CourtPaid) + " of " + std::to_string(asks) +
               " gold given. " +
               (left > 0 ? "She comes to you in " + weeks_text(left) + ", if she has all of it by then."
                         : std::string("She comes to you when one of your buildings has a free room.")) +
               " Its attitude falls by " + std::to_string(-lure_attitude(rival, girl)) + ".";
    }
    std::string text = asks > 0 ? "She leaves " + rival.m_BrothelName + " for " + std::to_string(asks) + " gold, given in " +
                                  std::to_string(poaching::COURT_WEEKS) + " weekly gifts"
                                : "She leaves " + rival.m_BrothelName + " for no gold, after " +
                                  weeks_text(poaching::COURT_WEEKS) + " of courting";
    text += ": you take " + std::to_string(poaching::player_house_percent()) + "% of her earnings, " + rival.m_Name +
            " takes " + std::to_string(girl.house()) + "%.";
    if (poaching::is_pride(rival, girl)) {
        text += poaching::answers(rival, girl)
                    ? " She is the pride of its house: it will leave her more to keep her, which is counted in."
                    : " She is the pride of its house.";
    }
    text += g_Game->league().transfers().court_text(girl);
    text += " Its attitude falls by " + std::to_string(-lure_attitude(rival, girl)) + ".";
    if (const sGirl* other = courted(rival)) {
        text += " You court " + other->FullName() + " of this house now: one girl at a time.";
    }
    return text;
}

void cRivalManager::court_week(cRival& rival)
{
    if (rival.m_CourtGirl == 0) return;
    sGirl* girl = courted(rival);
    if (!girl || girl->is_slave() || girl->is_dead()) {
        std::string text = "The girl you courted is no longer a free girl of " + rival.m_BrothelName + ".";
        if (rival.m_CourtPaid > 0) text += " Your gifts of " + std::to_string(rival.m_CourtPaid) + " gold are lost.";
        AddMessage(text, EVENT_WARNING);
        forget_courtship(rival);
        return;
    }
    const std::string name = girl->FullName();
    std::string text;
    // the gift of the week: what she has yet to get, in equal parts over the weeks that are left
    if (rival.m_CourtWeeks < poaching::COURT_WEEKS) {
        const int weeks_left = poaching::COURT_WEEKS - rival.m_CourtWeeks;
        const int gift = (std::max(0, rival.m_CourtAsks - rival.m_CourtPaid) + weeks_left - 1) / weeks_left;
        ++rival.m_CourtWeeks;
        text = "You court " + name + " of " + rival.m_BrothelName + ", week " + std::to_string(rival.m_CourtWeeks) +
               " of " + std::to_string(poaching::COURT_WEEKS) + ". ";
        if (gift > 0 && g_Game->gold().afford((double)gift)) {
            g_Game->gold().misc_debit((double)gift);
            rival.m_CourtPaid += gift;
            text += "Your gift: " + std::to_string(gift) + " gold (" + std::to_string(rival.m_CourtPaid) + " of " +
                    std::to_string(rival.m_CourtAsks) + " given). ";
        } else if (gift > 0) {
            text += "You had no " + std::to_string(gift) + " gold for this week's gift (" +
                    std::to_string(rival.m_CourtPaid) + " of " + std::to_string(rival.m_CourtAsks) + " given). ";
        }
    }
    // the rival fights for the pride of its house; what she asked had it counted in
    if (!rival.m_CourtAnswered && poaching::answers(rival, *girl)) {
        const int before = girl->house();
        girl->house(poaching::answered_house(before));
        rival.m_CourtAnswered = true;
        text += rival.m_Name + " fights for her, the pride of its house: it takes only " +
                std::to_string(girl->house()) + "% of her earnings now (" + std::to_string(before) +
                "% before). She asks no more of you for it. ";
    }
    const int owed = std::max(0, rival.m_CourtAsks - rival.m_CourtPaid);
    if (rival.m_CourtWeeks < poaching::COURT_WEEKS) {
        const int left = court_weeks_left(rival);
        text += "She comes to you in " + weeks_text(left);
        if (owed > 0) {
            text += left == 1 ? ", if she has the last " + std::to_string(owed) + " gold by then."
                              : ", if she has the other " + std::to_string(owed) + " gold by then.";
        } else {
            text += ".";
        }
        AddMessage(text, EVENT_RIVAL);
        return;
    }

    // the end: she comes if she has what she asked for
    if (owed > 0) {
        text += name + " stays with " + rival.m_BrothelName + ": she asked " + std::to_string(rival.m_CourtAsks) +
                " gold, and she has " + std::to_string(rival.m_CourtPaid) + " of you." +
                (rival.m_CourtPaid > 0 ? " Your gifts are lost." : "");
        text += rival_keeps(rival, *girl);
        AddMessage(text, EVENT_WARNING);
        forget_courtship(rival);
        return;
    }
    cBuilding* home = home_for(rival.m_CourtTarget);
    if (!home) {
        // she waits for a room; nothing more is due
        text += name + " would come to you, but none of your buildings has a free room. She waits a week.";
        AddMessage(text, EVENT_WARNING);
        return;
    }
    const int share = rival.m_CourtShare;
    const int paid = rival.m_CourtPaid;
    // while she is still its girl: the pride of the house costs more of its attitude
    const int points = poaching::is_pride(rival, *girl) ? poaching::POACHED_PRIDE : poaching::POACHED;
    rival.m_Attitude.offend(points, "the girls you lured away", rival.is(diplomacy::ECharacter::VENGEFUL));
    player_hit(rival, -1, "the girls you lured away");
    rival.m_HitGirls = true;
    forget_courtship(rival);
    std::shared_ptr<sGirl> came = lose_to_player(rival, *girl, true);
    sGirl* hers = came.get();
    place_with_player(std::move(came), *home);
    // he keeps his word: the share he promised her, for half a year
    hers->promise_house(share, week_now() + poaching::PROMISE_WEEKS);
    text += name + " leaves " + rival.m_BrothelName + " and comes to you" +
            (paid > 0 ? " for your gifts of " + std::to_string(paid) + " gold" : std::string()) + ". She works in " +
            home->name() + " now, and for " + std::to_string(poaching::PROMISE_WEEKS) +
            " weeks you take no more than the " + std::to_string(share) + "% of her earnings that you promised her. " +
            rival.m_Name + " will want revenge.";
    AddMessage(text, EVENT_GOODNEWS);
}

// --- the player's gang takes a girl ---

void cRivalManager::break_in(cRival& rival)
{
    const int week = week_now();
    auto& raids = rival.m_RaidWeeks;
    raids.erase(std::remove_if(raids.begin(), raids.end(),
                               [week](int raid) { return week - raid >= poaching::ALARM_WEEKS; }),
                raids.end());
    raids.push_back(week);
}

std::shared_ptr<sGirl> cRivalManager::girl_captured(cRival& rival, sGirl& girl)
{
    // while she is still its girl: the pride of the house costs more of its attitude
    const int points = poaching::is_pride(rival, girl) ? poaching::CAPTURED_PRIDE : poaching::CAPTURED;
    rival.m_Attitude.offend(points, "the girls your men took", rival.is(diplomacy::ECharacter::VENGEFUL));
    player_hit(rival, -1, "the girls your men took");
    rival.m_HitGirls = true;
    auto taken = lose_to_player(rival, girl, true);
    // if it asks for her back and he keeps her, he keeps what he stole
    if (taken && !bought_back(rival, *taken)) rival.m_TakenGirls.push_back(taken->GetID());
    return taken;
}

// --- the rival takes girls from the player ---

void cRivalManager::poach_week(cRival& rival)
{
    const int week = week_now();
    // the girl it made an offer to decides
    if (rival.m_PoachGirl != 0 && week > rival.m_PoachWeek) {
        sGirl* girl = player_girl(rival.m_PoachGirl);
        const int house_then = rival.m_PoachHouse;
        rival.m_PoachGirl = 0;
        if (girl && !girl->is_slave()) {
            const std::string name = girl->FullName();
            if (girl->happiness() >= poaching::UNHAPPY_BELOW || girl->house() <= house_then - poaching::LOWER_SHARE) {
                AddMessage(name + " turned down the offer of " + rival.m_Name + " and stays with you.", EVENT_GOODNEWS);
            } else {
                const std::string from = girl->m_Building ? girl->m_Building->name() : std::string("you");
                auto gone = take_from_player(*girl);
                if (gone) {
                    gone->end_house_promise();
                    gone->house(std::max(poaching::MIN_RIVAL_HOUSE_PERCENT, house_then - poaching::LOWER_SHARE));
                    give_girl(rival, std::move(gone));
                    AddMessage(name + " left " + from + " for " + rival.m_Name + ", who offered her a bigger share "
                               "of her earnings.", EVENT_DANGER);
                }
            }
        }
    }

    // a new offer: to the player's best free girl who is unhappy, at most one in POACH_WEEKS weeks
    if (rival.m_PoachGirl != 0 || rival.is_defeated() || rival.m_InTrouble || rival.at_peace_by_word() ||
        rival.m_Stance == diplomacy::EStance::RETREAT || player_safe_from(rival) ||
        rival.num_girls() >= rival.max_girls())
        return;
    if (rival.m_PoachWeek >= 0 && week - rival.m_PoachWeek < poaching::POACH_WEEKS) return;
    std::vector<std::uint64_t> wanted_by_others;
    for (auto& other : m_Rivals) if (other->m_PoachGirl != 0) wanted_by_others.push_back(other->m_PoachGirl);
    sGirl* best = nullptr;
    int best_worth = -1;
    // it wants a girl who earns her room in its house (stage 5b), or it would let her go again
    for (sGirl* girl : player_girls([&](sGirl& g) {
        // a girl who works off her fine from the prison is not free to go
        // and a fighter of the arena with a contract stays until it ends
        return !g.is_slave() && !g_Game->league().transfers().contracted(g) && !prison::in_debt(g) && !audience::is_ward(g) && !family::is_wife(g) && !arena_watch::is_escorted(g) && g.happiness() < poaching::UNHAPPY_BELOW &&
               std::find(wanted_by_others.begin(), wanted_by_others.end(), g.GetID()) == wanted_by_others.end() &&
               rival_girls::net_income(g, rival.m_Class) > 0;
    })) {
        const int worth = worth_of(*girl);
        if (worth > best_worth) {
            best = girl;
            best_worth = worth;
        }
    }
    if (!best) return;
    rival.m_PoachGirl = best->GetID();
    rival.m_PoachWeek = week;
    rival.m_PoachHouse = best->house();
    AddMessage(rival.m_Name + " has made " + best->FullName() + " an offer to work for it. She leaves at the end of "
               "next week, unless she is happier by then (happiness " + std::to_string(poaching::UNHAPPY_BELOW) +
               " or more) or you take at least " + std::to_string(poaching::LOWER_SHARE) +
               " points less of her earnings.", EVENT_WARNING);
}

bool cRivalManager::take_player_slave(cRival& rival, const std::string& revenge_for)
{
    // nobody tries to carry off the bodyguard of the player
    auto slaves = player_girls([](const sGirl& girl) { return girl.is_slave() && girl.m_DayJob != JOB_BODYGUARD && girl.m_NightJob != JOB_BODYGUARD; });
    if (slaves.empty()) return false;
    sGirl* girl = slaves[g_Dice % slaves.size()];
    std::string text = revenge_for;
    // stage 5d: where the player is feared, its men may not dare (a vengeful rival does not care)
    if (girl->m_Building && fear::deters(rival, fear::of_building(*girl->m_Building), true)) {
        text += "The men of " + rival.m_Name + " came for your slaves in " + girl->m_Building->name() +
                ", but they fear you there and turn back.";
        AddMessage(text, EVENT_GANG);
        return true;
    }
    if (sGang* guard = g_Game->gang_manager().GetGangOnMission(MISS_GUARDING)) {
        sGang theirs = g_Game->gang_manager().GetTempGang(rival.m_Power);
        theirs.give_potions(10);
        text += "Your guards meet the men of " + rival.m_Name + ", who came for your slaves.";
        if (GangBrawl(*guard, theirs) != EFightResult::DEFEAT) {
            if (theirs.m_Num == 0) rival.m_NumGangs--;
            text += " They drive them off.";
            guard->AddMessage(text);
            AddMessage(text, EVENT_GANG);
            return true;
        }
        if (guard->m_Num == 0) g_Game->gang_manager().RemoveGang(guard);
        text += " Your men are beaten.";
    } else {
        text += "The men of " + rival.m_Name + " came for your slaves, and you had no guard.";
    }
    // one of the best fighters of the arena has an escort of her own
    if (sGang* escort = arena_watch::is_escorted(*girl) ? g_Game->gang_manager().GetGangOnMission(MISS_ESCORT) : nullptr) {
        sGang theirs = g_Game->gang_manager().GetTempGang(rival.m_Power);
        theirs.give_potions(10);
        text += " They wanted " + girl->FullName() + ", and her escort stood in their way.";
        if (GangBrawl(*escort, theirs) != EFightResult::DEFEAT) {
            if (theirs.m_Num == 0) rival.m_NumGangs--;
            text += " She is safe.";
            escort->AddMessage(text);
            AddMessage(text, EVENT_GANG);
            return true;
        }
        text += " " + escort->name() + " could not hold them.";
        if (escort->m_Num == 0) g_Game->gang_manager().RemoveGang(escort);
    }
    const auto met = bodyguard::stands(false);
    text += met.Text;
    if (met.What == bodyguard::EMet::STOPPED) {
        AddMessage(text, EVENT_GANG);
        return true;
    }
    const std::string name = girl->FullName();
    const std::string from = girl->m_Building ? girl->m_Building->name() : std::string("your house");
    auto taken = take_from_player(*girl);
    if (taken) {
        taken->end_house_promise();
        taken->house(poaching::RIVAL_HOUSE_PERCENT);
        give_girl(rival, std::move(taken));
        text += " They took " + name + " from " + from + ".";
        // stage 5d: the church judges a kidnapping as it judges the player's
        church::judge_rival(rival, church::KIDNAPPING);
    }
    AddMessage(text, EVENT_DANGER);
    return true;
}

// --- a cautious rival buys back a girl ---

bool cRivalManager::bought_back(const cRival& rival, const sGirl& girl) const
{
    const auto& ids = rival.m_BoughtBack;
    return std::find(ids.begin(), ids.end(), girl.GetID()) != ids.end();
}

void cRivalManager::buyback_week(cRival& rival)
{
    if (!rival.is(diplomacy::ECharacter::CAUTIOUS) || rival.at_war() || rival.m_InTrouble || buyback_pending() ||
        rival.m_LostGirls.empty() || rival.num_girls() >= rival.max_girls())
        return;
    const int week = week_now();
    if (rival.m_BuybackWeek >= 0 && week - rival.m_BuybackWeek < poaching::BUYBACK_WEEKS) return;
    for (std::uint64_t id : rival.m_LostGirls) {
        sGirl* girl = held_girl(id);
        if (!girl) continue;
        const int price = worth_of(*girl);
        if (rival.m_Gold - price < rival.trouble_line()) return;
        rival.m_BuybackWeek = week;
        m_BuybackRival = rival.m_Name;
        m_BuybackGirl = id;
        m_BuybackPrice = price;
        g_Game->PushEvent(events::RIVAL_BUYBACK);
        return;
    }
}

std::string cRivalManager::buyback_text() const
{
    if (!buyback_pending()) return {};
    const sGirl* girl = held_girl(m_BuybackGirl);
    if (!girl) return {};
    // a girl his men took: keeping her makes an enemy
    bool forced = false;
    for (auto& rival : m_Rivals) {
        if (rival->m_Name != m_BuybackRival) continue;
        const auto& ids = rival->m_TakenGirls;
        forced = std::find(ids.begin(), ids.end(), m_BuybackGirl) != ids.end();
    }
    const int points = forced ? poaching::KEPT_CAPTIVE : poaching::BUYBACK_REFUSED;
    return m_BuybackRival + " sends word: it wants " + girl->FullName() + " back, and offers " +
           std::to_string(m_BuybackPrice) + " gold for her. She is in " + where_is(*girl) + " now. If you keep her, " +
           m_BuybackRival + (forced ? " will take it as an insult, for your men took her by force" : " will take it badly") +
           " (its attitude falls by " + std::to_string(-points) + "), and she is yours for good: it will not ask "
           "again. If you sell her, it will not buy her a second time.";
}

std::string cRivalManager::buyback_answer(bool sell)
{
    const std::string rival_name = m_BuybackRival;
    const std::uint64_t id = m_BuybackGirl;
    const int price = m_BuybackPrice;
    m_BuybackRival.clear();
    m_BuybackGirl = 0;
    m_BuybackPrice = 0;
    cRival* rival = nullptr;
    for (auto& r : m_Rivals) if (r->m_Name == rival_name && !r->is_defeated()) rival = r.get();
    sGirl* girl = held_girl(id);
    if (!rival || !girl) return {};
    // either way it does not ask for her again
    auto& lost = rival->m_LostGirls;
    lost.erase(std::remove(lost.begin(), lost.end(), id), lost.end());
    auto& taken = rival->m_TakenGirls;
    const bool forced = std::find(taken.begin(), taken.end(), id) != taken.end();
    taken.erase(std::remove(taken.begin(), taken.end(), id), taken.end());
    const std::string name = girl->FullName();
    if (!sell) {
        // she stays for good, and the rival holds it against the player: much more if his men took her by force
        rival->m_Attitude.change(forced ? poaching::KEPT_CAPTIVE : poaching::BUYBACK_REFUSED,
                                 forced ? "you kept the girl your men took" : "you kept its girl");
        const std::string text = rival_name + (forced ? " takes it as an insult. " : " takes it badly. ") + name +
                                 " is yours for good: it will not ask again.";
        AddMessage("You kept " + name + ". " + text);
        return text;
    }
    auto back = take_held(*girl);
    if (!back) return {};
    g_Game->gold().slave_sales((double)price);
    rival->m_Gold -= price;
    rival->m_Attitude.change(poaching::BUYBACK_THANKS, "you sold its girls back");
    // it pays for a girl once: if he takes her again, it does not ask for her
    rival->m_BoughtBack.push_back(id);
    if (rival->m_BoughtBack.size() > MAX_BOUGHT_BACK) rival->m_BoughtBack.erase(rival->m_BoughtBack.begin());
    back->end_house_promise();
    back->house(poaching::RIVAL_HOUSE_PERCENT);
    give_girl(*rival, std::move(back));
    std::string text = name + " goes back to " + rival_name + ", and you get " + std::to_string(price) + " gold.";
    AddMessage(text);
    return text;
}
