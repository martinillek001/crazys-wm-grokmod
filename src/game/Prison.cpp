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

#include "Prison.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <tinyxml2.h>
#include "CLog.h"
#include "Establishment.h"
#include "Factions.h"
#include "Fear.h"
#include "Heist.h"
#include "Produce.h"
#include "RivalGirls.h"
#include "Household.h"
#include "IGame.h"
#include "Law.h"
#include "Poaching.h"
#include "RivalDiplomacy.h"
#include "Takeover.h"
#include "cRival.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace prison {

namespace {
    const char* const MOOD_KEYS[] = {"calm", "normal", "crackdown"};

    const sOffence OFFENCE_DATA[OFFENCES] = {
            {"debt",         "Debts",                   25, 8, 300, 15},
            {"theft",        "Theft",                   15, 6, 400, 0},
            {"prostitution", "Whoring without a permit", 15, 3, 150, 20},
            {"brawl",        "Brawling",                10, 4, 250, -5},
            {"held_slave",   "Held for her owner",      15, 4, 0, 0},
            {"runaway",      "Runaway, owner unknown",  10, 6, 0, 0},
            {"condemned",    "Sentenced to slavery",    10, 6, 0, 0},
            // these do not come from the town by themselves
            {"drugs",        "Drugs",                   0, PLAYER_WEEKS, 250, 0},
            {"court",        "Taken by the court",      0, COURT_WEEKS, 250, 0},
            {"no_papers",    "Held without papers",     0, PLAYER_WEEKS, 250, 0},
    };

    const char* const OWNERS[] = {"a merchant", "a noble house", "an innkeeper", "a ship owner", "a craftsman",
                                  "a farmer", "a retired officer"};

    const char* const DRUGS[] = {"Shroud Mushroom", "Fairy Dust", "Vira Blood"};

    /// An addict takes what she gets at once, so the guard goes by what it sees on her.
    bool takes_drugs(const sGirl& girl) {
        return girl.has_active_trait(traits::SHROUD_ADDICT) || girl.has_active_trait(traits::FAIRY_DUST_ADDICT) ||
               girl.has_active_trait(traits::VIRAS_BLOOD_ADDICT);
    }

    /// m_PrisonDebt of a girl who has just paid the last of it; settle_debts decides what she does
    constexpr int DEBT_PAID = -1;

    int week() {
        return (int)g_Game->get_weeks_played();
    }

    bool is_slave_offence(EOffence offence) {
        return offence == EOffence::HELD_SLAVE || offence == EOffence::RUNAWAY || offence == EOffence::CONDEMNED;
    }

    EOffence random_offence() {
        int roll = g_Dice.random(100);
        for (int i = 0; i < OFFENCES; ++i) {
            if (roll < OFFENCE_DATA[i].Share) return static_cast<EOffence>(i);
            roll -= OFFENCE_DATA[i].Share;
        }
        return EOffence::DEBT;
    }

    int percent_of(int amount, int percent) {
        return (amount * percent + 50) / 100;
    }

    /// The best class of the player's brothels, 0 to 2.
    int best_class() {
        int best = 0;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() != BuildingType::BROTHEL) continue;
            best = std::max(best, static_cast<int>(building->brothel_class()));
        }
        return best;
    }

    /// The average happiness of the player's girls; STAYS_HAPPINESS without any.
    double girls_happiness() {
        double sum = 0;
        int count = 0;
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().visit([&](const sGirl& girl) {
                if (girl.is_dead()) return;
                sum += girl.happiness();
                ++count;
            });
        }
        return count > 0 ? sum / count : STAYS_HAPPINESS;
    }

    /// Takes her out of the prison into the building, or into the dungeon if there is none or it is full. Returns where
    /// she is, "to The Golden Rose". `chosen`: the player picked the place, so the dungeon needs no excuse.
    std::string move_in(const sGirl& girl, cBuilding* destination, bool chosen = false) {
        auto freed = g_Game->GetPrison().TakeGirl(&girl);
        g_Game->prison().forget(girl);
        if (!freed) return "";
        freed->m_DayJob = freed->m_NightJob = JOB_RESTING;
        if (destination && destination->free_rooms() > 0) {
            destination->add_girl(std::move(freed));
            return "to " + destination->name();
        }
        const int reason = freed->is_slave() ? DUNGEON_NEWSLAVE : DUNGEON_NEWGIRL;
        if (const cBuilding* other = destination ? g_Game->household().free_home() : nullptr) {
            const std::string where = other->type() == BuildingType::HOUSE ? std::string("your house") : other->name();
            g_Game->household().arrive(std::move(freed), reason);
            return "to " + where + ", because " + destination->name() + " is full";
        }
        g_Game->dungeon().AddGirl(std::move(freed), reason);
        if (!destination && chosen) return "to your dungeon";
        return destination ? "to your dungeon, because " + destination->name() + " is full"
                           : std::string("to your dungeon, because none of your buildings has a free room");
    }

    /// Where a girl of the player goes back to: her building, else another one with a free room.
    cBuilding* home_of(const sRecord& record) {
        if (cBuilding* old = record.Lot.empty() ? nullptr : g_Game->buildings().building_on(record.Lot)) {
            if (old->free_rooms() > 0) return old;
        }
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->free_rooms() > 0) return building.get();
        }
        return nullptr;
    }

    std::string men_text(int men) {
        return std::to_string(men) + (men == 1 ? " man" : " men");
    }

    /// Takes a girl out of the prison and gives her back to her rival. If it has filled her room in the meantime, the
    /// girl who earns the least leaves the house: a slave for the market, a free one goes her own way.
    void back_to_rival(const sGirl& girl, cRival& rival) {
        if (rival.num_girls() >= rival.max_girls()) {
            if (sGirl* weak = rival_girls::weakest(rival.m_Girls, rival.m_Class)) {
                auto leaves = rival.m_Girls.TakeGirl(weak);
                if (leaves->is_slave()) g_Game->GetSlaveMarket().AddGirl(std::move(leaves));
                else g_Game->girl_pool().GiveGirl(std::move(leaves));
            }
        }
        auto freed = g_Game->GetPrison().TakeGirl(&girl);
        g_Game->prison().forget(girl);
        g_Game->rivals().give_girl(rival, std::move(freed));
    }

    sGang* players_gang(const std::string& name) {
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->name() == name) return gang.get();
        }
        return nullptr;
    }

    /// The men go back to their gang as far as it has room. Tells the player.
    void men_return(const sGangMen& men, const std::string& how) {
        sGang* gang = players_gang(men.Gang);
        const int back = gang ? std::max(0, std::min(men.Men, sGang::max_members() - gang->m_Num)) : 0;
        if (gang) gang->m_Num += back;
        const int gone = men.Men - back;
        std::string text = men_text(men.Men) + " of " + men.Gang + " " + how + ".";
        if (!gang) text += " The gang does not work for you any more, so they go their own way.";
        else if (gone > 0) text += " The gang has no place for " + std::to_string(gone) + " of them, who go their own way.";
        g_Game->push_message(text, gone > 0 ? COLOR_WARNING : COLOR_POSITIVE);
    }
}

const sOffence& data(EOffence offence) {
    return OFFENCE_DATA[static_cast<int>(offence)];
}

// ---- the records ------------------------------------------------------------------------------------------------------

void cPrison::reset() {
    *this = cPrison();
}

sRecord& cPrison::record(const sGirl& girl) {
    auto found = m_Records.find(girl.GetID());
    if (found != m_Records.end()) return found->second;
    sRecord record;
    if (girl.is_slave()) {
        record.Origin = EOrigin::PLAYER;
        record.Offence = EOffence::COURT;
        record.WeeksLeft = PLAYER_WEEKS;
    } else {
        record.WeeksLeft = 4;
    }
    return m_Records[girl.GetID()] = record;
}

void cPrison::forget(const sGirl& girl) {
    m_Records.erase(girl.GetID());
}

int cPrison::thanks() {
    const int points = std::min(THANKS, THANKS_MAX - m_Thanks);
    m_Thanks += points;
    return points;
}

void cPrison::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Mood", MOOD_KEYS[static_cast<int>(m_Mood)]);
    el.SetAttribute("Thanks", m_Thanks);
    el.SetAttribute("AuctionIn", m_AuctionIn);
    if (m_Alert > 0) el.SetAttribute("Alert", m_Alert);
    if (m_Auction.Girl && g_Game->GetPrison().find_by_id(m_Auction.Girl)) {
        auto& node = PushNewElement(el, "Auction");
        node.SetAttribute("Girl", std::to_string(m_Auction.Girl).c_str());
        node.SetAttribute("Start", m_Auction.Start);
        node.SetAttribute("Step", m_Auction.Step);
        node.SetAttribute("Bid", m_Auction.Bid);
        if (!m_Auction.Leader.empty()) node.SetAttribute("Leader", m_Auction.Leader.c_str());
        for (const auto& bidder : m_Auction.Bidders) {
            auto& child = PushNewElement(node, "Bidder");
            child.SetAttribute("Rival", bidder.Rival.c_str());
            child.SetAttribute("Limit", bidder.Limit);
        }
    }
    for (const auto& entry : m_Records) {
        // a girl who died in prison leaves her record behind until the end of the week
        if (!g_Game->GetPrison().find_by_id(entry.first)) continue;
        const sRecord& record = entry.second;
        auto& node = PushNewElement(el, "Prisoner");
        node.SetAttribute("ID", std::to_string(entry.first).c_str());
        node.SetAttribute("Offence", data(record.Offence).Key);
        node.SetAttribute("Origin", record.players() ? "player" : record.rivals() ? "rival" : "town");
        if (!record.Owner.empty()) node.SetAttribute("Owner", record.Owner.c_str());
        node.SetAttribute("Weeks", record.WeeksLeft);
        node.SetAttribute("Home", districts::key(record.Home));
        if (!record.Lot.empty()) node.SetAttribute("Lot", record.Lot.c_str());
        if (!record.WorksAt.empty()) node.SetAttribute("WorksAt", record.WorksAt.c_str());
        if (record.Told) node.SetAttribute("Told", true);
        if (record.Refusals > 0) {
            node.SetAttribute("Refusals", record.Refusals);
            node.SetAttribute("LastRefusal", record.LastRefusal);
        }
    }
    for (const auto& men : m_GangMen) {
        auto& node = PushNewElement(el, "GangMen");
        node.SetAttribute("Gang", men.Gang.c_str());
        node.SetAttribute("Men", men.Men);
        node.SetAttribute("Weeks", men.WeeksLeft);
        if (!men.Rival.empty()) node.SetAttribute("Rival", men.Rival.c_str());
        if (men.Town) node.SetAttribute("Town", true);
    }
}

void cPrison::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    auto text = [](const tinyxml2::XMLElement& node, const char* name) {
        const char* value = node.Attribute(name);
        return std::string(value ? value : "");
    };
    for (int i = 0; i < 3; ++i) if (text(*el, "Mood") == MOOD_KEYS[i]) m_Mood = static_cast<EMood>(i);
    m_Thanks = el->IntAttribute("Thanks", 0);
    m_AuctionIn = std::max(1, el->IntAttribute("AuctionIn", AUCTION_EVERY));
    m_Alert = el->IntAttribute("Alert", 0);
    if (auto* node = el->FirstChildElement("Auction")) {
        m_Auction.Girl = node->Unsigned64Attribute("Girl", 0);
        m_Auction.Start = node->IntAttribute("Start", 0);
        m_Auction.Step = node->IntAttribute("Step", AUCTION_MIN_STEP);
        m_Auction.Bid = node->IntAttribute("Bid", 0);
        m_Auction.Leader = text(*node, "Leader");
        for (auto* child = node->FirstChildElement("Bidder"); child; child = child->NextSiblingElement("Bidder")) {
            m_Auction.Bidders.push_back({text(*child, "Rival"), child->IntAttribute("Limit", 0)});
        }
    }
    for (auto* node = el->FirstChildElement("Prisoner"); node; node = node->NextSiblingElement("Prisoner")) {
        const std::uint64_t id = node->Unsigned64Attribute("ID", 0);
        sRecord record;
        for (int i = 0; i < OFFENCES; ++i) {
            if (text(*node, "Offence") == OFFENCE_DATA[i].Key) record.Offence = static_cast<EOffence>(i);
        }
        const std::string origin = text(*node, "Origin");
        record.Origin = origin == "player" ? EOrigin::PLAYER : origin == "rival" ? EOrigin::RIVAL : EOrigin::TOWN;
        record.Owner = text(*node, "Owner");
        record.WeeksLeft = std::max(1, node->IntAttribute("Weeks", 4));
        districts::by_key(text(*node, "Home"), record.Home);
        record.Lot = text(*node, "Lot");
        record.WorksAt = text(*node, "WorksAt");
        record.Told = node->BoolAttribute("Told", false);
        record.Refusals = node->IntAttribute("Refusals", 0);
        record.LastRefusal = node->IntAttribute("LastRefusal", -1);
        m_Records[id] = record;
    }
    for (auto* node = el->FirstChildElement("GangMen"); node; node = node->NextSiblingElement("GangMen")) {
        m_GangMen.push_back({text(*node, "Gang"), node->IntAttribute("Men", 0), node->IntAttribute("Weeks", 1),
                             text(*node, "Rival"), node->BoolAttribute("Town", false)});
    }
}

// ---- the week ---------------------------------------------------------------------------------------------------------

void cPrison::week_end() {
    m_Thanks = 0;
    if (m_Alert > 0) --m_Alert;
    close_auction();
    change_mood();
    serve_time();
    rivals_pay();
    rivals_buy();
    rival_arrests();
    new_prisoners();
    new_brawlers();
    next_auction();
}

void cPrison::close_auction() {
    if (!m_Auction.Girl) return;
    const sAuction auction = m_Auction;
    m_Auction = sAuction();
    sGirl* girl = g_Game->GetPrison().find_by_id(auction.Girl);
    if (!girl) return;
    // the rivals bid on among themselves: the highest pays what the second would have paid
    const int floor = std::max(auction.Start, auction.Bid);
    cRival* winner = nullptr;
    int best = 0, second = floor;
    for (const auto& bidder : auction.Bidders) {
        cRival* rival = g_Game->rivals().rival_named(bidder.Rival);
        if (!rival) continue;
        const int limit = std::min(bidder.Limit, g_Game->rivals().can_spend_on(*rival, *girl));
        if (limit < floor) continue;
        if (limit > best) {
            if (winner) second = best;
            winner = rival;
            best = limit;
        } else {
            second = std::max(second, limit);
        }
    }
    const std::string name = girl->FullName();
    auto sold = g_Game->GetPrison().TakeGirl(girl);
    forget(*sold);
    if (!winner) {
        g_Game->rivals().add_news("Nobody bought " + name + " at the auction of the town prison. She is at the slave market.");
        g_Game->GetSlaveMarket().AddGirl(std::move(sold));
        return;
    }
    winner->m_Gold -= second;
    poaching::welcome(*sold, winner->m_Class);
    g_Game->rivals().give_girl(*winner, std::move(sold));
    g_Game->rivals().add_news(winner->m_Name + " bought " + name + " at the auction of the town prison for " +
                              std::to_string(second) + " gold.");
}

void cPrison::next_auction() {
    if (--m_AuctionIn > 0) {
        if (m_AuctionIn == 1) {
            g_Game->push_message("Next week the town auctions the best of the women sentenced to slavery, at the town "
                                 "prison.", COLOR_NEUTRAL);
        }
        return;
    }
    m_AuctionIn = AUCTION_EVERY;
    if (const sGirl* girl = open_auction()) {
        g_Game->push_message("The town auctions " + girl->FullName() + " this week, at the town prison. The bids begin at " +
                             std::to_string(m_Auction.Start) + " gold.", COLOR_ATTENTION);
    }
}

void cPrison::rival_gone(const std::string& name) {
    for (auto& entry : m_Records) {
        sRecord& record = entry.second;
        if (!record.rivals() || record.Owner != name) continue;
        record.Origin = EOrigin::TOWN;
        record.Owner.clear();
        if (record.Offence == EOffence::HELD_SLAVE) record.Offence = EOffence::RUNAWAY;
    }
    m_GangMen.erase(std::remove_if(m_GangMen.begin(), m_GangMen.end(),
                                   [&](const sGangMen& men) { return !men.Rival.empty() && men.Rival == name; }),
                    m_GangMen.end());
}

void cPrison::rivals_pay() {
    std::vector<sGirl*> paid;
    g_Game->GetPrison().apply([&](sGirl& girl) {
        cRival* rival = rival_of(girl);
        if (!rival || !rival->is(diplomacy::ECharacter::CAUTIOUS) || rival->m_InTrouble) return;
        if (!g_Dice.percent(CAUTIOUS_PAYS) || rival->m_Gold - SEND_BACK_COST < rival->trouble_line()) return;
        rival->m_Gold -= SEND_BACK_COST;
        paid.push_back(&girl);
    });
    for (sGirl* girl : paid) {
        cRival* rival = rival_of(*girl);
        g_Game->rivals().add_news(rival->m_Name + " paid the guard for " + girl->FullName() + ", who is back in " +
                                  rival->m_BrothelName + ".");
        back_to_rival(*girl, *rival);
    }
}

void cPrison::rivals_buy() {
    const bool ally = g_Game->factions().tier(factions::EFaction::GUARD) == factions::ETier::ALLY;
    const int after = ally ? RIVALS_BUY_AFTER_ALLY : RIVALS_BUY_AFTER;
    std::vector<sGirl*> offered;
    g_Game->GetPrison().apply([&](sGirl& girl) {
        if (for_sale(girl) && data(record(girl).Offence).Weeks - record(girl).WeeksLeft >= after) offered.push_back(&girl);
    });
    for (sGirl* girl : offered) {
        const auto id = girl->GetID();
        auto taken = g_Game->GetPrison().TakeGirl(girl);
        std::vector<std::shared_ptr<sGirl>> sold;
        if (g_Game->rivals().buy_from_market(taken, sold, BUY_PERCENT, "at the town prison")) m_Records.erase(id);
        else g_Game->GetPrison().AddGirl(std::move(taken));
        for (auto& weak : sold) g_Game->GetSlaveMarket().AddGirl(std::move(weak));
    }
}

void cPrison::rival_arrests() {
    for (auto& rival : g_Game->rivals().GetRivals()) {
        if (rival->is_defeated()) continue;
        const int chance = arrest_chance(*rival);
        if (rival->num_girls() > RIVAL_KEEPS_GIRLS && (int)g_Game->GetPrison().num() < CELLS && g_Dice.percent(chance)) {
            sGirl* girl = rival->m_Girls.get_girl(g_Dice % rival->num_girls());
            // not the one the player courts: his gifts would be lost
            if (girl && !girl->is_dead() && girl->GetID() != rival->m_CourtGirl) arrest_rival_girl(*rival, *girl);
        }
        // the men who guard the house stay out of trouble
        if (takeover::field_gangs(*rival) > 0 && g_Dice.percent(chance)) arrest_rival_gang(*rival);
    }
}

void cPrison::change_mood() {
    if (!g_Dice.percent(MOOD_CHANGE)) return;
    const EMood before = m_Mood;
    const int roll = g_Dice.random(100);
    m_Mood = roll < MOOD_CALM ? EMood::CALM : roll < MOOD_CALM + MOOD_NORMAL ? EMood::NORMAL : EMood::CRACKDOWN;
    if (m_Mood == EMood::CRACKDOWN && before != EMood::CRACKDOWN) {
        g_Game->push_message("The guard is cracking down on the streets: the town prison is filling up.", COLOR_NEUTRAL);
    }
}

void cPrison::serve_time() {
    std::vector<sGirl*> done;
    std::map<std::uint64_t, sRecord> present;       // a girl who died or was taken out otherwise has no record any more
    g_Game->GetPrison().apply([&](sGirl& girl) {
        sRecord& known = record(girl);
        if (--known.WeeksLeft <= 0) done.push_back(&girl);
        present[girl.GetID()] = known;
    });
    m_Records = std::move(present);

    for (sGirl* girl : done) {
        const sRecord known = record(*girl);
        const std::string name = girl->FullName();
        if (known.players()) {
            const std::string where = move_in(*girl, home_of(known));
            g_Game->push_message(name + " has served her time in the town prison and comes back " + where + ".",
                                 COLOR_POSITIVE);
            continue;
        }
        if (cRival* rival = rival_of(*girl)) {
            g_Game->rivals().add_news(name + " has served her time in the town prison and goes back to " +
                                      rival->m_Name + ".");
            back_to_rival(*girl, *rival);
            continue;
        }
        auto freed = g_Game->GetPrison().TakeGirl(girl);
        forget(*girl);
        freed->m_DayJob = freed->m_NightJob = JOB_RESTING;
        // a slave nobody owns is sold; everyone else goes home
        if (freed->is_slave() && known.Owner.empty()) g_Game->GetSlaveMarket().AddGirl(std::move(freed));
        else g_Game->girl_pool().GiveGirl(std::move(freed));
        if (known.Refusals > 0) {
            g_Game->push_message(name + " has served her time in the town prison and goes home.", COLOR_NEUTRAL);
        }
    }

    for (auto men = m_GangMen.begin(); men != m_GangMen.end();) {
        if (--men->WeeksLeft > 0) {
            ++men;
            continue;
        }
        if (!men->Rival.empty()) {
            cRival* rival = g_Game->rivals().rival_named(men->Rival);
            // it may have hired others in the meantime
            if (rival && rival->m_NumGangs < cRival::MAX_GANGS) ++rival->m_NumGangs;
            men = m_GangMen.erase(men);
            continue;
        }
        if (men->Town) {
            men = m_GangMen.erase(men);
            continue;
        }
        men_return(*men, men->Men == 1 ? "has served his time in the town prison"
                                    : "have served their time in the town prison");
        men = m_GangMen.erase(men);
    }
}

void cPrison::new_prisoners() {
    int count = 0;
    const int roll = g_Dice.random(100);
    switch (m_Mood) {
        case EMood::CALM:      count = roll < 75 ? 0 : 1; break;
        case EMood::NORMAL:    count = roll < 35 ? 0 : roll < 80 ? 1 : 2; break;
        case EMood::CRACKDOWN: count = g_Dice.closed_uniform(1, 4); break;
    }
    for (int i = 0; i < count && (int)g_Game->GetPrison().num() < CELLS; ++i) {
        add_from_town(random_offence());
    }
}

void cPrison::new_brawlers() {
    const int chance = m_Mood == EMood::CALM ? BRAWLERS_CALM : m_Mood == EMood::NORMAL ? BRAWLERS_NORMAL
                                                                                       : BRAWLERS_CRACKDOWN;
    if (!g_Dice.percent(chance)) return;
    m_GangMen.push_back({"Brawlers", g_Dice.closed_uniform(1, BRAWLERS_MAX), BRAWLERS_WEEKS, "", true});
}

// ---- who comes in -----------------------------------------------------------------------------------------------------

std::string random_owner() {
    return OWNERS[g_Dice % (int)(sizeof(OWNERS) / sizeof(OWNERS[0]))];
}

sGirl* add_from_town(EOffence offence) {
    auto girl = g_Game->CreateRandomGirl(is_slave_offence(offence) ? SpawnReason::SLAVE_MARKET : SpawnReason::RECRUITED);
    if (!girl) return nullptr;
    sRecord record;
    record.Offence = offence;
    record.WeeksLeft = data(offence).Weeks;
    record.Home = districts::ALL[g_Dice % districts::COUNT];
    if (offence == EOffence::HELD_SLAVE) record.Owner = random_owner();
    if (offence == EOffence::CONDEMNED) girl->m_SlaveOrigin = ESlaveOrigin::PENAL;
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
    sGirl* prisoner = girl.get();
    g_Game->GetPrison().AddGirl(std::move(girl));
    g_Game->prison().record(*prisoner) = record;
    return prisoner;
}

void lock_up(std::shared_ptr<sGirl> girl, EOffence offence, const std::string& lot) {
    if (!girl) return;
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
    sRecord record;
    record.Offence = offence;
    record.Origin = EOrigin::PLAYER;
    record.WeeksLeft = offence == EOffence::COURT ? COURT_WEEKS : PLAYER_WEEKS;
    record.Lot = lot;
    const sGirl& prisoner = *girl;
    g_Game->GetPrison().AddGirl(std::move(girl));
    g_Game->prison().record(prisoner) = record;
}

void lock_up_by_court(std::shared_ptr<sGirl> girl, bool freed, const std::string& lot) {
    if (!girl) return;
    const sGirl& prisoner = *girl;
    lock_up(std::move(girl), freed ? EOffence::NO_PAPERS : EOffence::COURT, lot);
    if (!freed) return;
    sRecord& record = g_Game->prison().record(prisoner);
    record.Origin = EOrigin::TOWN;
    districts::of_lot(lot, record.Home);
    record.Lot.clear();
}

sGirl* drug_possessor() {
    std::vector<sGirl*> found;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (girl.is_dead() || g_Dice.percent(girl.intelligence())) return;
            if (takes_drugs(girl)) {
                found.push_back(&girl);
                return;
            }
            for (const char* drug : DRUGS) {
                const auto* item = g_Game->inventory_manager().GetItem(drug);
                if (item && girl.has_item(item)) {
                    found.push_back(&girl);
                    return;
                }
            }
        });
    }
    return found.empty() ? nullptr : found[g_Dice % (int)found.size()];
}

void arrest_for_drugs(sGirl& girl) {
    if (!girl.m_Building) return;
    for (const char* drug : DRUGS) {
        const auto* item = g_Game->inventory_manager().GetItem(drug);
        // what she wears is taken off first (ICharacter::remove_item)
        while (item && girl.has_item(item) && girl.remove_item(item) > 0) {}
    }
    const std::string lot = girl.m_Building->lot();
    lock_up(girl.m_Building->remove_girl(&girl), EOffence::DRUGS, lot);
}

int arrest_chance(const cRival& rival) {
    return rival.at_war() || rival.m_Stance == diplomacy::EStance::REVENGE ? RIVAL_ARREST_FIGHTING : RIVAL_ARREST;
}

void arrest_rival_girl(cRival& rival, sGirl& girl) {
    sRecord record;
    const EOffence offences[] = {EOffence::THEFT, EOffence::PROSTITUTION, EOffence::BRAWL};
    record.Offence = girl.is_slave() ? EOffence::HELD_SLAVE : offences[g_Dice % 3];
    record.Origin = EOrigin::RIVAL;
    record.Owner = rival.m_Name;
    record.WeeksLeft = g_Dice.closed_uniform(RIVAL_MIN_WEEKS, RIVAL_MAX_WEEKS);
    record.Home = rival.home();
    auto taken = rival.m_Girls.TakeGirl(&girl);
    if (!taken) return;
    taken->m_DayJob = taken->m_NightJob = JOB_RESTING;
    g_Game->GetPrison().AddGirl(std::move(taken));
    g_Game->prison().record(girl) = record;
    g_Game->rivals().add_news("The guard has locked up " + girl.FullName() + " of " + rival.m_BrothelName + " for " +
                              std::to_string(record.WeeksLeft) + " weeks. You find her in the town prison.");
}

void arrest_rival_gang(cRival& rival) {
    if (rival.m_NumGangs <= 0) return;
    --rival.m_NumGangs;
    g_Game->prison().gang_men().push_back({"A gang", g_Dice.closed_uniform(5, 10), GANG_WEEKS,
                                           rival.m_Name, false});
    g_Game->rivals().add_news("The guard has locked up a gang of " + rival.m_Name + " for " +
                              std::to_string(GANG_WEEKS) + " weeks.");
}

void arrest_men(sGang& gang, int men) {
    men = std::min(men, gang.m_Num);
    if (men <= 0) return;
    g_Game->prison().gang_men().push_back({gang.name(), men, GANG_WEEKS, "", false});
    gang.m_Num -= men;
    if (gang.m_Num <= 0) g_Game->gang_manager().RemoveGang(&gang);
}

// ---- the fines --------------------------------------------------------------------------------------------------------

int fine_percent() {
    switch (g_Game->factions().tier(factions::EFaction::GUARD)) {
        case factions::ETier::ENEMY:      return 150;
        case factions::ETier::HOSTILE:    return 125;
        case factions::ETier::NEUTRAL:    return 100;
        case factions::ETier::FAVOURABLE: return 85;
        case factions::ETier::ALLY:       return 75;
    }
    return 100;
}

std::string why_no_access() {
    if (g_Game->factions().tier(factions::EFaction::GUARD) != factions::ETier::ENEMY) return "";
    return "The guard is your enemy: it does not let you near the prisoners who are not yours.";
}

// ---- a free woman -----------------------------------------------------------------------------------------------------

bool can_be_offered(const sGirl& girl) {
    return !girl.is_slave() && !g_Game->prison().record(girl).players();
}

int fine(const sGirl& girl) {
    return percent_of(data(g_Game->prison().record(girl).Offence).Fine, fine_percent());
}

std::string sChance::text() const {
    std::stringstream ss;
    ss << "Chance that she agrees: " << Percent << "%";
    for (const auto& reason : Reasons) {
        const int points = (int)std::lround(reason.second);
        if (points != 0) ss << "\n" << (points > 0 ? "+" : "") << points << "  " << reason.first;
    }
    return ss.str();
}

sChance willing(const sGirl& girl, districts::EDistrict home, const std::vector<std::pair<std::string, double>>& more) {
    sChance chance;
    double sum = START;
    auto add = [&](const std::string& reason, double points) {
        sum += points;
        chance.Reasons.emplace_back(reason, points);
    };
    add(std::string("the fear of you ") + districts::in(home), -g_Game->fear().value(home) / 4.0);
    add("your standing with the church", g_Game->factions().standing(factions::EFaction::CHURCH) / 8.0);
    add("your disposition", g_Game->player().disposition() / 10.0);
    add("the class of your best house", 5.0 * best_class());
    add("how happy your girls are", (girls_happiness() - STAYS_HAPPINESS) / 3.0);
    add("her spirit", -(girl.spirit() - 50) / 4.0);
    add("her dignity", -girl.dignity() / 5.0);
    add("her libido", (girl.libido() - 30) / 5.0);
    for (const auto& reason : more) add(reason.first, reason.second);
    std::stable_sort(chance.Reasons.begin(), chance.Reasons.end(), [](const auto& a, const auto& b) {
        return std::abs(a.second) > std::abs(b.second);
    });
    chance.Percent = std::max(MIN_CHANCE, std::min(MAX_CHANCE, (int)std::lround(sum)));
    return chance;
}

sChance offer_chance(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    std::vector<std::pair<std::string, double>> more{
            {"what she sits for", data(record.Offence).Agrees},
            {"the weeks she still has to sit", 3.0 * (record.WeeksLeft - 3)}};
    if (const cRival* rival = rival_of(girl)) {
        more.emplace_back("how content she is with " + rival->m_Name, (50 - girl.happiness()) / (double)RIVAL_CONTENT);
        if (poaching::is_pride(*rival, girl)) more.emplace_back("she is the pride of its house", -RIVAL_PRIDE);
    }
    more.emplace_back("she has refused you before", -(double)REFUSAL_PENALTY * record.Refusals);
    return willing(girl, record.Home, more);
}

std::string why_not_offer(const sGirl& girl, const cBuilding* destination) {
    if (!can_be_offered(girl)) return "She is not free to choose.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    const sRecord& record = g_Game->prison().record(girl);
    if (record.Refusals > 0) {
        const int wait = record.LastRefusal + REFUSAL_WEEKS - week();
        if (wait > 0) {
            return "She has just refused you. Ask her again in " + std::to_string(wait) + (wait == 1 ? " week." : " weeks.");
        }
    }
    if (!destination) return "She would work for you, but not in your dungeon.";
    if (destination->free_rooms() <= 0) return "There is no free room in " + destination->name() + ".";
    if (!g_Game->gold().afford(fine(girl))) return "You cannot pay her fine of " + std::to_string(fine(girl)) + " gold.";
    return "";
}

bool make_offer(sGirl& girl, cBuilding* destination) {
    if (!why_not_offer(girl, destination).empty()) return false;
    const std::string name = girl.FullName();
    if (!g_Dice.percent(offer_chance(girl).Percent)) {
        sRecord& record = g_Game->prison().record(girl);
        ++record.Refusals;
        record.LastRefusal = week();
        g_Game->push_message(name + " would rather sit out her time. You pay nothing.", COLOR_NEUTRAL);
        return false;
    }
    const int paid = fine(girl);
    g_Game->gold().item_cost(paid);
    cRival* rival = rival_of(girl);
    if (rival) {
        const int points = poaching::is_pride(*rival, girl) ? poaching::POACHED_PRIDE : poaching::POACHED;
        g_Game->rivals().lost_in_prison(*rival, girl, points, "the girls you lured away", false);
    }
    girl.m_PrisonDebt = percent_of(paid, WORK_OFF_PERCENT);
    const std::string where = move_in(girl, destination, true);
    girl.set_default_house_percent();
    g_Game->push_message(name + " agrees. You pay her fine of " + std::to_string(paid) + " gold and she comes " + where +
                         ". She works off " + std::to_string(girl.m_PrisonDebt) + " gold." +
                         (rival ? " " + rival->m_Name + " will want revenge." : ""), COLOR_POSITIVE);
    return true;
}

bool in_debt(const sGirl& girl) {
    return girl.m_PrisonDebt > 0 && !girl.is_slave();
}

int work_off(sGirl& girl, int pay) {
    if (!in_debt(girl) || pay <= 0) return 0;
    const int taken = std::min(pay, girl.m_PrisonDebt);
    girl.m_PrisonDebt -= taken;
    if (girl.m_PrisonDebt == 0) girl.m_PrisonDebt = DEBT_PAID;
    return taken;
}

void settle_debts() {
    std::vector<sGirl*> leaving;
    for (auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (girl.is_slave()) girl.m_PrisonDebt = 0;
            if (girl.m_PrisonDebt != DEBT_PAID || girl.is_dead()) return;
            girl.m_PrisonDebt = 0;
            if (girl.happiness() >= STAYS_HAPPINESS) {
                g_Game->push_message(girl.FullName() + " has worked off what you paid for her. She likes it here and stays.",
                                     COLOR_POSITIVE);
            } else {
                leaving.push_back(&girl);
            }
        });
    }
    for (sGirl* girl : leaving) {
        g_Game->push_message(girl->FullName() + " has worked off what you paid for her. She is not happy with you and leaves.",
                             COLOR_WARNING);
        g_Game->girl_pool().GiveGirl(girl->m_Building->remove_girl(girl));
    }
}

// ---- a rival's girl ---------------------------------------------------------------------------------------------------

cRival* rival_of(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    return record.rivals() ? g_Game->rivals().rival_named(record.Owner) : nullptr;
}

int send_back_cost() {
    return percent_of(SEND_BACK_COST, fine_percent());
}

std::string why_not_send_back(const sGirl& girl) {
    if (!rival_of(girl)) return "She does not belong to a rival.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    if (!g_Game->gold().afford(send_back_cost())) return "You cannot pay " + std::to_string(send_back_cost()) + " gold.";
    return "";
}

bool send_back(sGirl& girl) {
    if (!why_not_send_back(girl).empty()) return false;
    cRival& rival = *rival_of(girl);
    g_Game->gold().item_cost(send_back_cost());
    rival.m_Attitude.change(SEND_BACK_THANKS, "its girls you got out of prison");
    g_Game->push_message("You pay the guard " + std::to_string(send_back_cost()) + " gold and send " + girl.FullName() +
                         " back to " + rival.m_Name + ", who thinks better of you for it.", COLOR_POSITIVE);
    back_to_rival(girl, rival);
    return true;
}

// ---- what she knows ---------------------------------------------------------------------------------------------------

bool knows_something(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    if (record.players()) return false;
    return rival_of(girl) || record.Offence == EOffence::THEFT || record.Offence == EOffence::BRAWL;
}

std::string why_not_ask(const sGirl& girl) {
    if (g_Game->prison().record(girl).players()) return "She is one of your own.";
    if (!knows_something(girl)) return "She knows nothing you could use. Ask a thief, a brawler or a rival's girl.";
    if (g_Game->prison().record(girl).Told) return "She has told you all she knows.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    if (!rival_of(girl)) {
        if (g_Game->gang_manager().GetPlayerGangs().empty()) return "She knows the rich houses, but you have no gang to rob one.";
        const std::string why = g_Game->gang_manager().heist().why_no_tip();
        if (!why.empty()) return why;
    }
    if (!g_Game->gold().afford(ASK_COST)) return "You cannot pay " + std::to_string(ASK_COST) + " gold.";
    return "";
}

std::string ask(sGirl& girl) {
    if (!why_not_ask(girl).empty()) return "";
    std::stringstream ss;
    if (const cRival* rival = rival_of(girl)) {
        const int net = rival_girls::weekly_income(rival->m_Girls, rival->m_Class) + districts::income(rival->m_Businesses) -
                        rival->weekly_upkeep();
        ss << girl.FullName() << " tells you about " << rival->m_Name << ": it has " << std::max(0, rival->m_Gold)
           << " gold and " << (net >= 0 ? "earns about " : "loses about ") << std::abs(net) << " a week. ";
        if (rival->m_InTrouble) ss << "It is in trouble and would sell its house. ";
        else ss << "Below " << rival->trouble_line() << " gold it would be in trouble and sell its house. ";
        ss << "It has " << rival->num_girls() << " girls and " << rival->m_NumGangs
           << (rival->m_NumGangs == 1 ? " gang." : " gangs.");
        const auto best = rival_girls::best(rival->m_Girls, rival->m_Class, 1);
        if (!best.empty()) ss << " Its best girl is " << best.front()->FullName() << ".";
    } else {
        auto& plan = g_Game->gang_manager().heist();
        plan.tip();
        ss << girl.FullName() << " knows " << heist::target(plan.target()).Name
           << " and tells you about the doors and the guards: your men need a week less of scouting.";
    }
    g_Game->gold().item_cost(ASK_COST);
    g_Game->prison().record(girl).Told = true;
    g_Game->push_message(ss.str(), COLOR_POSITIVE);
    return ss.str();
}

// ---- hired out --------------------------------------------------------------------------------------------------------

namespace {
    bool takes_prisoners(const cBuilding& building) {
        return (building.type() == BuildingType::FARM || building.type() == BuildingType::WORKSHOP) &&
               !building.lot().empty();
    }

    bool has_place(const cBuilding& building) {
        const int hired = hired_at(building);
        return takes_prisoners(building) && hired < HIRED_MAX && building.free_rooms() > hired;
    }
}

int hired_at(const cBuilding& building) {
    int count = 0;
    g_Game->GetPrison().visit([&](const sGirl& girl) {
        if (!building.lot().empty() && g_Game->prison().record(girl).WorksAt == building.lot()) ++count;
    });
    return count;
}

cBuilding* workplace(const cBuilding* wanted) {
    cBuilding* found = nullptr;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (!has_place(*building)) continue;
        if (building.get() == wanted) return building.get();
        if (!found) found = building.get();
    }
    return found;
}

int work_worth(const sGirl& girl, const cBuilding& building) {
    const int skill = building.type() == BuildingType::FARM ? girl.farming() : girl.crafting();
    return 40 + girl.constitution() / 2 + skill;
}

int escape_chance(const sGirl& girl) {
    return girl.spirit() >= SPIRITED_FROM ? ESCAPE_CHANCE_SPIRITED : ESCAPE_CHANCE;
}

bool is_hired(const sGirl& girl) {
    return !g_Game->prison().record(girl).WorksAt.empty();
}

std::string why_not_hire(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    if (record.players()) return "She is one of your own.";
    if (!record.Owner.empty()) return "She belongs to " + record.Owner + ", and the guard does not hire her out.";
    if (on_auction(girl)) return "The town auctions her this week.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    bool any = false;
    for (const auto& building : g_Game->buildings().buildings()) any = any || takes_prisoners(*building);
    if (!any) return "You need a farm or a workshop.";
    if (!workplace()) return "Your farm and your workshop have no free room for her, or enough prisoners already.";
    return "";
}

bool hire(sGirl& girl, const cBuilding* wanted) {
    if (is_hired(girl) || !why_not_hire(girl).empty()) return false;
    const cBuilding* place = workplace(wanted);
    g_Game->prison().record(girl).WorksAt = place->lot();
    g_Game->push_message(girl.FullName() + " works in " + place->name() + " from this week on, for " +
                         std::to_string(HIRE_COST) + " gold a week.", COLOR_POSITIVE);
    return true;
}

void end_hire(sGirl& girl) {
    g_Game->prison().record(girl).WorksAt.clear();
}

void hired_week() {
    std::vector<sGirl*> escaped;
    std::map<cBuilding*, int> worked;
    g_Game->GetPrison().apply([&](sGirl& girl) {
        sRecord& record = g_Game->prison().record(girl);
        if (record.WorksAt.empty()) return;
        cBuilding* place = g_Game->buildings().building_on(record.WorksAt);
        // the building is gone, or its own girls need the room
        if (!place || !takes_prisoners(*place) || worked[place] >= std::max(0, place->free_rooms())) {
            record.WorksAt.clear();
            g_Game->push_message(girl.FullName() + " is back in her cell: there is no room for her at work any more.",
                                 COLOR_NEUTRAL);
            return;
        }
        if (g_Dice.percent(escape_chance(girl))) {
            escaped.push_back(&girl);
            return;
        }
        ++worked[place];
        place->m_Finance.staff_wages(HIRE_COST);
        const auto what = place->type() == BuildingType::FARM ? produce::FOOD : produce::TOYS;
        const int amount = (int)std::lround(work_worth(girl, *place) / produce::price(what));
        produce::store(*place, what, amount);
        place->AddMessage(girl.FullName() + " from the town prison made " + produce::text(what, amount) + ". You pay the "
                          "guard " + std::to_string(HIRE_COST) + " gold.");
    });
    for (sGirl* girl : escaped) {
        g_Game->gold().fines(ESCAPE_FINE);
        g_Game->factions().change(factions::EFaction::GUARD, ESCAPE_GUARD, "prisoners who got away from you");
        g_Game->push_message(girl->FullName() + " got away from her work for you. The guard fines you " +
                             std::to_string(ESCAPE_FINE) + " gold.", COLOR_WARNING);
        g_Game->prison().forget(*girl);
        g_Game->girl_pool().GiveGirl(g_Game->GetPrison().TakeGirl(girl));
    }
}

// ---- the church's shelter ---------------------------------------------------------------------------------------------

std::string why_not_church(const sGirl& girl) {
    if (girl.is_slave()) return "The church takes in free women only.";
    if (!can_be_offered(girl)) return "She is one of your own.";
    if (rival_of(girl)) return "She works for " + rival_of(girl)->m_Name + ".";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    if (!g_Game->gold().afford(fine(girl))) return "You cannot pay her fine of " + std::to_string(fine(girl)) + " gold.";
    return "";
}

bool send_to_church(sGirl& girl) {
    if (!why_not_church(girl).empty()) return false;
    const int paid = fine(girl);
    g_Game->gold().item_cost(paid);
    g_Game->factions().change(factions::EFaction::CHURCH, SHELTER_CHURCH, "women you got into its shelter");
    g_Game->player().disposition(SHELTER_DISPOSITION);
    g_Game->push_message("You pay the fine of " + girl.FullName() + ", " + std::to_string(paid) + " gold, and the church "
                         "takes her in.", COLOR_POSITIVE);
    auto freed = g_Game->GetPrison().TakeGirl(&girl);
    g_Game->prison().forget(girl);
    g_Game->girl_pool().GiveGirl(std::move(freed));
    return true;
}

// ---- a rigged trial ---------------------------------------------------------------------------------------------------

int rig_chance() {
    return law::judge_bribe_chance();
}

int rig_church() {
    return -(13 - rig_chance() / 10);
}

int rig_price(sGirl& girl) {
    return std::max(1, g_Game->tariff().slave_buy_price(girl));
}

int rig_bribe(sGirl& girl) {
    return std::max(RIG_MIN_BRIBE, percent_of(rig_price(girl), RIG_BRIBE_PERCENT));
}

std::string why_not_rig(sGirl& girl) {
    if (girl.is_slave()) return "She is a slave already.";
    if (!can_be_offered(girl)) return "She works for you.";
    if (g_Game->factions().standing(factions::EFaction::GUARD) < factions::FAVOURABLE_FROM) {
        return "The guard must be at least favourable to you.";
    }
    const cRival* rival = rival_of(girl);
    if (rival && cRivalManager::spared(*rival)) return "You gave " + rival->m_Name + " your word.";
    const int gold = rig_bribe(girl) + rig_price(girl);
    if (!g_Game->gold().afford(gold)) return "You need " + std::to_string(gold) + " gold for the bribe and for her.";
    return "";
}

bool rig_trial(sGirl& girl, cBuilding* destination) {
    if (!why_not_rig(girl).empty()) return false;
    const std::string name = girl.FullName();
    const int bribe = rig_bribe(girl), cost = rig_price(girl);
    cRival* rival = rival_of(girl);
    const bool worked = g_Dice.percent(rig_chance());

    g_Game->gold().fines(bribe);
    g_Game->player().evil(RIG_EVIL);
    g_Game->factions().change(factions::EFaction::CHURCH, rig_church(), "rigged trials");
    const std::string angry = rival ? " " + rival->m_Name + " takes it as an attack." : "";
    if (!worked) {
        g_Game->player().suspicion(RIG_SUSPICION, "a rigged trial");
        g_Game->factions().change(factions::EFaction::CITY_HALL, RIG_CITY_HALL, "rigged trials");
        g_Game->push_message("The judge keeps your " + std::to_string(bribe) + " gold, but the trial of " + name +
                             " falls apart and she goes free. People talk about who was behind it." + angry, COLOR_WARNING);
        if (rival) {
            rival->m_Attitude.offend(RIG_RIVAL, "your rigged trials", rival->is(diplomacy::ECharacter::VENGEFUL));
            g_Game->rivals().player_hit(*rival, -1, "your rigged trials");
            back_to_rival(girl, *rival);
        } else {
            auto freed = g_Game->GetPrison().TakeGirl(&girl);
            g_Game->prison().forget(girl);
            g_Game->girl_pool().GiveGirl(std::move(freed));
        }
        return false;
    }
    g_Game->gold().slave_cost(cost);
    if (rival) g_Game->rivals().lost_in_prison(*rival, girl, RIG_RIVAL, "your rigged trials", true);
    cGirls::SetSlaveStats(girl);
    girl.m_SlaveOrigin = ESlaveOrigin::PENAL;
    girl.m_FromPrison = true;
    const std::string where = move_in(girl, destination, true);
    g_Game->push_message("The judge sentences " + name + " to slavery. The bribe and her price come to " +
                         std::to_string(bribe + cost) + " gold, and she goes " + where + ", with papers." + angry,
                         COLOR_WARNING);
    return true;
}

// ---- a slave ----------------------------------------------------------------------------------------------------------

bool for_sale(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    return girl.is_slave() && !record.players() && record.Owner.empty() && !on_auction(girl);
}

int price(sGirl& girl) {
    return g_Game->tariff().slave_buy_price(girl) * BUY_PERCENT / 100;
}

std::string why_not_buy(sGirl& girl) {
    if (on_auction(girl)) return "The town auctions her this week.";
    if (!for_sale(girl)) {
        const sRecord& record = g_Game->prison().record(girl);
        if (record.Owner.empty() || !girl.is_slave()) return "She is not for sale.";
        return "She belongs to " + record.Owner + ", who takes her back when her time is over.";
    }
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    if (!g_Game->gold().afford(price(girl))) return "You cannot pay " + std::to_string(price(girl)) + " gold.";
    return "";
}

bool buy_slave(sGirl& girl, cBuilding* destination) {
    if (!why_not_buy(girl).empty()) return false;
    const int cost = price(girl);
    const std::string name = girl.FullName();
    if (!g_Game->gold().slave_cost(cost)) return false;
    girl.m_FromPrison = true;
    girl.set_default_house_percent();
    const std::string where = move_in(girl, destination, true);
    g_Game->push_message("You buy " + name + " for " + std::to_string(cost) + " gold, with papers. She goes " + where +
                         ".", COLOR_POSITIVE);
    return true;
}

// ---- the auction ------------------------------------------------------------------------------------------------------

sGirl* open_auction() {
    std::shared_ptr<sGirl> best;
    int worth = 0;
    for (int i = 0; i < AUCTION_POOL; ++i) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        if (!girl) continue;
        const int price = g_Game->tariff().slave_buy_price(*girl);
        if (best && price <= worth) continue;
        best = std::move(girl);
        worth = price;
    }
    if (!best) return nullptr;
    sGirl& girl = *best;
    girl.m_SlaveOrigin = ESlaveOrigin::PENAL;
    girl.m_DayJob = girl.m_NightJob = JOB_RESTING;
    sRecord record;
    record.Offence = EOffence::CONDEMNED;
    record.WeeksLeft = 1;
    record.Home = districts::ALL[g_Dice % districts::COUNT];

    sAuction auction;
    auction.Girl = girl.GetID();
    auction.Start = std::max(1, percent_of(worth, BUY_PERCENT));
    auction.Step = std::max(AUCTION_MIN_STEP, percent_of(worth, AUCTION_STEP));
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        int percent = g_Dice.closed_uniform(BIDDER_MIN, BIDDER_MAX);
        if (rival->is(diplomacy::ECharacter::PREDATORY)) percent += BIDDER_CHARACTER;
        if (rival->is(diplomacy::ECharacter::CAUTIOUS)) percent -= BIDDER_CHARACTER;
        const int limit = std::min(percent_of(worth, percent), g_Game->rivals().can_spend_on(*rival, girl));
        if (limit >= auction.Start) auction.Bidders.push_back({rival->m_Name, limit});
    }
    g_Game->GetPrison().AddGirl(std::move(best));
    g_Game->prison().record(girl) = record;
    g_Game->prison().auction() = auction;
    return &girl;
}

bool on_auction(const sGirl& girl) {
    const auto id = g_Game->prison().auction().Girl;
    return id != 0 && girl.GetID() == id;
}

std::string why_not_bid(const sGirl& girl) {
    if (!on_auction(girl)) return "She is not at auction.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    const int next = g_Game->prison().auction().next();
    if (!g_Game->gold().afford(next)) return "You cannot pay " + std::to_string(next) + " gold.";
    return "";
}

bool bid(sGirl& girl, cBuilding* destination) {
    if (!why_not_bid(girl).empty()) return false;
    sAuction& auction = g_Game->prison().auction();
    const int offered = auction.next(), answer = offered + auction.Step;
    std::vector<std::string> answers;
    for (const auto& bidder : auction.Bidders) {
        const cRival* rival = g_Game->rivals().rival_named(bidder.Rival);
        if (rival && std::min(bidder.Limit, g_Game->rivals().can_spend_on(*rival, girl)) >= answer) {
            answers.push_back(bidder.Rival);
        }
    }
    if (!answers.empty()) {
        auction.Leader = answers[g_Dice % (int)answers.size()];
        auction.Bid = answer;
        g_Game->push_message("You bid " + std::to_string(offered) + " gold for " + girl.FullName() + ". " + auction.Leader +
                             " bids " + std::to_string(answer) + ".", COLOR_WARNING);
        return false;
    }
    if (!g_Game->gold().slave_cost(offered)) return false;
    auction = sAuction();
    const std::string name = girl.FullName();
    girl.m_FromPrison = true;
    girl.set_default_house_percent();
    const std::string where = move_in(girl, destination, true);
    g_Game->push_message("Nobody bids more than your " + std::to_string(offered) + " gold: " + name +
                         " is yours, with papers. She goes " + where + ".", COLOR_POSITIVE);
    return true;
}

// ---- the player's own people --------------------------------------------------------------------------------------------

int release_cost(const sGirl& girl) {
    const sRecord& record = g_Game->prison().record(girl);
    const int per_week = record.Offence == EOffence::COURT ? COURT_RELEASE_PER_WEEK : RELEASE_PER_WEEK;
    return percent_of(per_week * record.WeeksLeft, fine_percent());
}

bool buy_release(sGirl& girl, cBuilding* destination) {
    if (!g_Game->prison().record(girl).players()) return false;
    const int cost = release_cost(girl);
    if (!g_Game->gold().afford(cost)) return false;
    // paid once, right away; this used to be charged a second time at the end of the week as girl support
    g_Game->gold().item_cost(cost);
    const std::string name = girl.FullName();
    const std::string where = move_in(girl, destination, true);
    g_Game->push_message("You pay " + std::to_string(cost) + " gold and " + name + " comes back " + where + ".",
                         COLOR_POSITIVE);
    return true;
}

namespace {
    /// The player's gang with the fewest men, if it has room.
    sGang* smallest_gang() {
        sGang* found = nullptr;
        for (auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
            if (gang->m_Num < sGang::max_members() && (!found || gang->m_Num < found->m_Num)) found = gang.get();
        }
        return found;
    }
}

int recruits(const sGangMen& men) {
    const sGang* gang = men.Town ? smallest_gang() : nullptr;
    return gang ? std::min(men.Men, sGang::max_members() - gang->m_Num) : 0;
}

int recruit_cost(const sGangMen& men) {
    const int joining = recruits(men);
    return percent_of(RECRUIT_PER_MAN * (joining > 0 ? joining : men.Men), fine_percent());
}

std::string why_not_recruit(const sGangMen& men) {
    if (!men.Town) return "They have a gang already.";
    const std::string closed = why_no_access();
    if (!closed.empty()) return closed;
    if (g_Game->gang_manager().GetPlayerGangs().empty()) return "You have no gang they could join.";
    if (recruits(men) <= 0) return "Your gangs have no place for them.";
    if (!g_Game->gold().afford(recruit_cost(men))) return "You cannot pay " + std::to_string(recruit_cost(men)) + " gold.";
    return "";
}

bool recruit(int index) {
    auto& all = g_Game->prison().gang_men();
    if (index < 0 || index >= (int)all.size() || !why_not_recruit(all[index]).empty()) return false;
    sGang& gang = *smallest_gang();
    const int joining = recruits(all[index]), cost = recruit_cost(all[index]);
    g_Game->gold().item_cost(cost);
    gang.m_Num += joining;
    all[index].Men -= joining;
    if (all[index].Men <= 0) all.erase(all.begin() + index);
    g_Game->push_message("You pay " + std::to_string(cost) + " gold and " + men_text(joining) +
                         (joining == 1 ? " joins " : " join ") + gang.name() + ".", COLOR_POSITIVE);
    return true;
}

int bail(const sGangMen& men) {
    return percent_of(BAIL_PER_MAN * men.Men, fine_percent());
}

std::string why_not_bail(const sGangMen& men) {
    if (men.Town) return "They are not your men.";
    if (!men.Rival.empty()) return "They belong to " + men.Rival + " and go back when their time is over.";
    const sGang* gang = players_gang(men.Gang);
    if (!gang) return "Their gang does not work for you any more. They go their own way when their time is over.";
    if (gang->m_Num + men.Men > sGang::max_members()) return "Their gang has no place for them now.";
    if (!g_Game->gold().afford(bail(men))) return "You cannot pay " + std::to_string(bail(men)) + " gold.";
    return "";
}

bool buy_bail(int index) {
    auto& all = g_Game->prison().gang_men();
    if (index < 0 || index >= (int)all.size() || !why_not_bail(all[index]).empty()) return false;
    const sGangMen men = all[index];
    g_Game->gold().item_cost(bail(men));
    all.erase(all.begin() + index);
    men_return(men, men.Men == 1 ? "is out of prison and back with you" : "are out of prison and back with you");
    return true;
}

// ---- breaking out -----------------------------------------------------------------------------------------------------

namespace {
    int chance_of(const sGang& gang) {
        int chance = BREAK_START + (gang.combat() + gang.agility() + gang.intelligence()) / 6 + BREAK_PER_MAN * gang.m_Num;
        if (g_Game->prison().mood() == EMood::CALM) chance += BREAK_CALM;
        if (g_Game->prison().mood() == EMood::CRACKDOWN) chance += BREAK_CRACKDOWN;
        return std::max(BREAK_MIN, std::min(BREAK_MAX, chance));
    }

    std::string why_nobody_goes() {
        const int alert = g_Game->prison().alert();
        if (alert > 0) {
            return "The guard keeps a double watch for " + std::to_string(alert) + (alert == 1 ? " more week." : " more weeks.");
        }
        if (!break_out_gang()) return "You need a gang of at least " + std::to_string(BREAK_MIN_MEN) + " men.";
        return "";
    }

    /// Whether the men get in and out. If they do not, half of them stay there. `whom` is for the message.
    bool try_break_out(const std::string& whom) {
        sGang& gang = *break_out_gang();
        const std::string name = gang.name();
        const bool worked = g_Dice.percent(break_out_chance());
        g_Game->prison().alert(ALERT_WEEKS);
        g_Game->player().suspicion(worked ? BREAK_SUSPICION : BREAK_SUSPICION_FAILED, "a break-in at the prison");
        if (worked) {
            g_Game->push_message(name + " climb the wall at night and get " + whom + " out of the town prison.", COLOR_POSITIVE);
            return true;
        }
        const int caught = std::max(1, gang.m_Num / 2);
        g_Game->factions().change(factions::EFaction::GUARD, BREAK_GUARD, "a break-in at the prison");
        g_Game->push_message("The guard is waiting for " + name + " at the prison wall. " + men_text(caught) + " of the gang " +
                             (caught == 1 ? "is" : "are") + " locked up, and " + whom + " must sit " +
                             std::to_string(BREAK_WEEKS) + " weeks longer.", COLOR_WARNING);
        arrest_men(gang, caught);
        return false;
    }
}

sGang* break_out_gang() {
    sGang* best = nullptr;
    for (const auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
        if (gang->m_Num >= BREAK_MIN_MEN && (!best || chance_of(*gang) > chance_of(*best))) best = gang.get();
    }
    return best;
}

int break_out_chance() {
    const sGang* gang = break_out_gang();
    return gang ? chance_of(*gang) : 0;
}

std::string why_not_break_out(const sGirl& girl) {
    if (!g_Game->prison().record(girl).players()) return "Your men risk their necks only for your own people.";
    return why_nobody_goes();
}

std::string why_not_break_out(const sGangMen& men) {
    if (!men.players()) return "Your men risk their necks only for your own people.";
    const sGang* gang = players_gang(men.Gang);
    if (!gang) return "Their gang does not work for you any more.";
    if (gang->m_Num + men.Men > sGang::max_members()) return "Their gang has no place for them now.";
    return why_nobody_goes();
}

bool break_out(sGirl& girl) {
    if (!why_not_break_out(girl).empty()) return false;
    sRecord& record = g_Game->prison().record(girl);
    if (!try_break_out(girl.FullName())) {
        record.WeeksLeft += BREAK_WEEKS;
        return false;
    }
    const std::string name = girl.FullName();
    const std::string where = move_in(girl, home_of(record));
    g_Game->push_message(name + " comes back " + where + ".", COLOR_POSITIVE);
    return true;
}

bool break_out_men(int index) {
    auto& all = g_Game->prison().gang_men();
    if (index < 0 || index >= (int)all.size() || !why_not_break_out(all[index]).empty()) return false;
    const sGangMen men = all[index];
    // a failure adds the men who were caught to the list
    if (!try_break_out(men_text(men.Men) + " of " + men.Gang)) {
        all[index].WeeksLeft += BREAK_WEEKS;
        return false;
    }
    all.erase(all.begin() + index);
    men_return(men, men.Men == 1 ? "is back with you" : "are back with you");
    return true;
}
}
