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
#include "HouseBets.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Races.h"
#include "Transfers.h"
#include "cGold.h"
#include "cRival.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "xml/util.h"

namespace houses {
namespace {
    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }
    std::string gold_text(long gold) { return std::to_string(gold) + " gold"; }

    /// What a slave is worth, as in the other deals with a rival (Poaching.h).
    int worth(sGirl& girl) {
        const auto& transfers = g_Game->league().transfers();
        const long long price = std::max({1, g_Game->tariff().slave_buy_price(girl), transfers.least_worth(girl)});
        return static_cast<int>(price * transfers.league_percent(girl) / 100);
    }

    /// The girls in the buildings of the player for whom this holds.
    template<class F> std::vector<sGirl*> own_girls(F&& wanted) {
        std::vector<sGirl*> found;
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (!girl.is_dead() && wanted(girl)) found.push_back(&girl); });
        }
        return found;
    }

    sGirl* own_girl(std::uint64_t id) {
        const auto found = own_girls([&](const sGirl& girl) { return girl.GetID() == id; });
        return found.empty() ? nullptr : found.front();
    }

    bool in_a_bet(const sGirl& girl) {
        for (const auto& rival : g_Game->rivals().GetRivals()) {
            const auto& bet = rival->m_Bet;
            if (bet.open() && (bet.Girl == girl.GetID() || bet.Own == girl.GetID())) return true;
        }
        return false;
    }

    /// The gold that the rival can put on a fight without getting into trouble.
    int gold_limit(const cRival& rival) { return std::max(0, rival.m_Gold - rival.trouble_line()) / GOLD_PART; }

    std::vector<const league::sFighter*> fighters_of(const cRival& rival) {
        auto& league = g_Game->league();
        std::vector<const league::sFighter*> all;
        for (const auto& [id, fighter] : league.fighters()) {
            if (fighter.Kind != league::EKind::GIRL || fighter.FoughtWeek == this_week() || league.weeks_wounded(fighter) > 0) continue;
            if (rival.m_Girls.find_by_id(fighter.Girl)) all.push_back(&fighter);
        }
        return all;
    }

    std::vector<sGirl*> own_fighters() {
        return own_girls([](const sGirl& girl) {
            // she fights this week, and does not rest from the job
            return league::planned(girl) && girl.get_job(true) == JOB_FIGHTARENAGIRLS && !gladiators::wounded(girl) && girl.health() >= gladiators::TOO_HURT &&
                   !(girl.m_Gladiator.Kit.WornWeek == this_week()) && !in_a_bet(girl);
        });
    }

    std::vector<const races::sRacer*> racers_of(const cRival& rival) {
        auto& races = g_Game->races();
        std::vector<const races::sRacer*> all;
        for (const auto& [id, racer] : races.racers()) {
            if (!racer.Girl || racer.RacedWeek == this_week() || races.weeks_wounded(racer) > 0) continue;
            if (rival.m_Girls.find_by_id(racer.Girl)) all.push_back(&racer);
        }
        return all;
    }

    std::vector<sGirl*> own_racers() {
        const auto& races = g_Game->races();
        return own_girls([&](const sGirl& girl) {
            const auto* racer = races.find(girl);
            return racer && races::planned(girl) && racer->RacedWeek != this_week() && !gladiators::wounded(girl) && girl.health() >= gladiators::TOO_HURT &&
                   !in_a_bet(girl);
        });
    }

    /// The rival's woman of the bet; nullptr if she is not in the league any more.
    const league::sWoman* other_woman(bool race, int id) {
        if (race) return g_Game->races().find(id);
        return g_Game->league().find(id);
    }

    /// The two slaves of the bet change their house.
    std::string hand_over(cRival& rival, const sBet& bet, bool won) {
        auto& rivals = g_Game->rivals();
        sGirl* own = own_girl(bet.Own);
        if (won) {
            sGirl* theirs = rival.m_Girls.find_by_id(bet.Theirs);
            cBuilding* home = own ? own->m_Building : nullptr;
            if (!home || home->free_rooms() <= 0) {
                home = nullptr;
                for (const auto& building : g_Game->buildings().buildings()) {
                    if (building->free_rooms() > 0 && (!home || building->free_rooms() > home->free_rooms())) home = building.get();
                }
            }
            if (theirs && home) {
                const std::string name = theirs->FullName();
                rivals.win_girl(rival, *theirs, *home);
                return name + " is yours now. She is in " + home->name() + ".";
            }
            // she is not there any more, or there is no bed for her
            const int gold = std::min(theirs ? worth(*theirs) : bet.Gold, std::max(0, rival.m_Gold));
            rival.m_Gold -= gold;
            g_Game->gold().misc_credit(gold);
            return std::string(theirs ? "You have no free room for " + theirs->FullName() : std::string("Its slave is not there any more")) +
                   ", so " + rival.m_Name + " pays you " + gold_text(gold) + ".";
        }
        if (own) {
            const std::string name = own->FullName();
            rivals.lose_girl(rival, *own);
            return name + " belongs to " + rival.m_Name + " now.";
        }
        g_Game->gold().misc_debit(bet.Gold);
        rival.m_Gold += bet.Gold;
        return "The slave you bet is not there any more, so you pay " + rival.m_Name + " " + gold_text(bet.Gold) + ".";
    }

    void give_back(cRival& rival) {
        auto& bet = rival.m_Bet;
        if (bet.Stake != SLAVE) g_Game->gold().misc_credit(bet.Gold);
        if (bet.Stake == GOLD) rival.m_Gold += bet.Gold;
        bet = {};
    }
}

int least_chance(diplomacy::ECharacter character) {
    switch (character) {
        case diplomacy::ECharacter::PREDATORY: return 20;
        case diplomacy::ECharacter::VENGEFUL:  return 30;
        default:                               return 40;
    }
}

void sBet::save(tinyxml2::XMLElement& rival) const {
    if (Week < 0) return;
    auto& node = PushNewElement(rival, "HouseBet");
    node.SetAttribute("Week", Week);
    if (!open()) return;
    node.SetAttribute("Girl", std::to_string(Girl).c_str());
    node.SetAttribute("Other", Other);
    node.SetAttribute("Stake", Stake);
    node.SetAttribute("Gold", Gold);
    node.SetAttribute("Lead", Lead);
    if (Race) node.SetAttribute("Race", true);
    if (Own) node.SetAttribute("Own", std::to_string(Own).c_str());
    if (Theirs) node.SetAttribute("Theirs", std::to_string(Theirs).c_str());
}

void sBet::load(const tinyxml2::XMLElement& rival) {
    *this = {};
    const auto* node = rival.FirstChildElement("HouseBet");
    if (!node) return;
    const auto id = [&](const char* name) {
        const char* text = node->Attribute(name);
        return text ? std::strtoull(text, nullptr, 10) : 0ull;
    };
    Week = node->IntAttribute("Week", -1);
    Girl = id("Girl");
    Other = node->IntAttribute("Other", 0);
    Stake = std::clamp<int>(node->IntAttribute("Stake", GOLD), GOLD, TRUCE);
    Gold = std::max(0, node->IntAttribute("Gold", 0));
    Lead = node->DoubleAttribute("Lead", 0);
    Own = id("Own");
    Theirs = id("Theirs");
    Race = node->BoolAttribute("Race", false);
}

bool possible() {
    for (const auto& building : g_Game->buildings().buildings()) if (building->type() == BuildingType::ARENA) return true;
    return false;
}

std::string why_not(const cRival& rival) {
    if (!possible()) return "You need an arena for a bet of the houses.";
    if (rival.m_Bet.open()) return "The bet is on: " + text(rival);
    if (rival.m_InTrouble) return rival.m_Name + " has no gold for a bet.";
    if (const int weeks = g_Game->rivals().no_deals_weeks()) {
        return "No rival bets with you for " + std::to_string(weeks) + (weeks == 1 ? " more week" : " more weeks") + ": you broke your word.";
    }
    if (const int weeks = rival.m_Bet.Week < 0 ? 0 : rival.m_Bet.Week + PAUSE_WEEKS - this_week(); weeks > 0) {
        return rival.m_Name + " bets once a season: again in " + std::to_string(weeks) + (weeks == 1 ? " week." : " weeks.");
    }
    if (g_Game->league().cup_week()) return "The big tournament is held this week, and the houses bet on the fights and races of the league.";
    const auto all = pairs(rival);
    if (all.empty()) {
        return own_fighters().empty() && own_racers().empty() ? "You have nobody who could fight or race for your house this week."
                                                              : rival.m_Name + " has nobody who could fight or race against your women this week.";
    }
    if (std::none_of(all.begin(), all.end(), [](const sPair& pair) { return pair.Taken; })) {
        return "Your women are too strong for the ones of " + rival.m_Name + ": it does not take the bet.";
    }
    return "";
}

std::vector<sPair> pairs(const cRival& rival) {
    std::vector<sPair> all;
    if (const auto theirs = racers_of(rival); !theirs.empty()) {
        auto& races = g_Game->races();
        for (sGirl* girl : own_racers()) {
            const auto& racer = *races.find(*girl);
            sPair pair{girl};
            pair.Race = true;
            for (const auto* other : theirs) {
                const double chance = races.ahead(racer, *other);
                if (chance < 0 || (pair.Other && chance >= pair.Chance)) continue;
                pair.Other = other->Id;
                pair.Against = other->Name;
                pair.Chance = chance;
                pair.Lead = races.strength(racer).total() - races.strength(*other).total();
            }
            pair.Taken = 100 * (1 - pair.Chance) >= least_chance(rival.m_Character);
            if (pair.Other) all.push_back(pair);
        }
    }
    const auto theirs = fighters_of(rival);
    if (!theirs.empty()) for (sGirl* girl : own_fighters()) {
        sPair pair{girl};
        for (const auto* other : theirs) {
            const auto opponent = g_Game->league().as_opponent(*other);
            const double chance = gladiators::win_chance(*girl, opponent);
            if (pair.Other && chance >= pair.Chance) continue;
            pair.Other = other->Id;
            pair.Against = opponent.Name;
            pair.Chance = chance;
            pair.Lead = gladiators::strength(*girl, opponent).total() - gladiators::strength(opponent);
        }
        pair.Taken = 100 * (1 - pair.Chance) >= least_chance(rival.m_Character);
        all.push_back(pair);
    }
    std::stable_sort(all.begin(), all.end(), [](const sPair& a, const sPair& b) {
        return a.Taken != b.Taken ? a.Taken : a.Chance > b.Chance;
    });
    return all;
}

std::vector<sPair> choice(const cRival& rival) {
    auto all = pairs(rival);
    all.erase(std::remove_if(all.begin(), all.end(), [](const sPair& pair) { return !pair.Taken; }), all.end());
    for (std::size_t i = all.size(); i-- > 0 && all.size() > FIGHTERS;) {
        const auto same = std::count_if(all.begin(), all.end(), [&](const sPair& pair) { return pair.Race == all[i].Race; });
        if (same > FIGHTERS / 2) all.erase(all.begin() + static_cast<long>(i));
    }
    return all;
}

std::vector<sStake> stakes(const cRival& rival, const sPair& pair) {
    std::vector<sStake> all;
    const auto& rivals = g_Game->rivals();
    if (!rival.at_war()) {
        for (const int gold : GOLD_STEPS) {
            if (gold <= gold_limit(rival) && g_Game->gold().afford(gold)) all.push_back({GOLD, gold, 0, 0, gold_text(gold) + " of each house"});
        }
        // for each slave of the player the one of the rival who is worth about the same; the best ones first
        auto own = own_girls([&](const sGirl& girl) {
            return girl.is_slave() && &girl != pair.Girl && !is_your_daughter(girl) && girl.m_Gladiator.FreedomFrom < 0 && !in_a_bet(girl);
        });
        std::vector<std::pair<int, sGirl*>> mine, its;
        for (sGirl* girl : own) mine.emplace_back(worth(*girl), girl);
        const auto* fighter = other_woman(pair.Race, pair.Other);
        for (int i = 0; i < rival.num_girls(); ++i) {
            sGirl* girl = const_cast<cRival&>(rival).m_Girls.get_girl(i);
            if (girl && !girl->is_dead() && girl->is_slave() && !(fighter && fighter->Girl == girl->GetID())) its.emplace_back(worth(*girl), girl);
        }
        const auto better = [](const auto& a, const auto& b) { return a.first > b.first; };
        std::stable_sort(mine.begin(), mine.end(), better);
        int found = 0;
        for (const auto& [value, girl] : mine) {
            if (found == SLAVES) break;
            const auto distance = [value = value](const auto& other) { return std::abs(other.first - value); };
            const auto best = std::min_element(its.begin(), its.end(), [&](const auto& a, const auto& b) { return distance(a) < distance(b); });
            if (best == its.end() || best->first < WORTH_FROM * value || best->first > WORTH_TO * value) continue;
            all.push_back({SLAVE, value, girl->GetID(), best->second->GetID(),
                           "Your slave " + girl->FullName() + " (worth " + std::to_string(value) + ") against " + best->second->FullName() + " (worth " +
                           std::to_string(best->first) + ")"});
            its.erase(best);
            ++found;
        }
    }
    if (rival.at_war() || rival.m_Relation == ERivalRelation::NEUTRAL) {
        const int gold = rivals.ransom(rival);
        if (g_Game->gold().afford(gold)) {
            all.push_back({TRUCE, gold, 0, 0, "A truce of " + std::to_string(diplomacy::TRUCE_WEEKS) + " weeks against " + gold_text(gold) + " of yours"});
        }
    }
    return all;
}

std::string question(const cRival& rival) {
    std::string text = "Who fights or races for your house? " + rival.m_Name + " sends the woman with the best chance against her. The two meet in the league "
                       "this week, and it counts there as always. In a race the one who comes in before the other wins the bet. " + rival.m_Name +
                       " bets once a season, and only if its woman wins at least " + std::to_string(least_chance(rival.m_Character)) + " of 100 such meetings.";
    std::string refused;
    int more = 0;
    constexpr int NAMES = 4;
    for (const auto& pair : pairs(rival)) {
        if (pair.Taken) continue;
        if (more++ < NAMES) refused += (refused.empty() ? "" : ", ") + pair.Girl->FullName();
    }
    if (more > NAMES) refused += " and " + std::to_string(more - NAMES) + " more";
    if (more > 0) text += "\n\nToo strong for it: " + refused + ".";
    return text;
}

std::string question(const cRival& rival, const sPair& pair) {
    return pair.Girl->FullName() + (pair.Race ? " comes in before " + pair.Against : std::string(" wins")) + " with a chance of " + gladiators::percent_text(pair.Chance) + ". What do you bet with " + rival.m_Name +
           "? What you give her from now on, its " + (pair.Race ? "racer" : "fighter") + " gets, too. If she cannot " + (pair.Race ? "race" : "fight") +
           ", everybody keeps what is his.";
}

std::string text(const sPair& pair) {
    return pair.Girl->FullName() + (pair.Race ? " in a race" : "") + " against " + pair.Against + " (" + gladiators::percent_text(pair.Chance) + ")";
}

std::string make(cRival& rival, const sPair& pair, const sStake& stake) {
    if (!pair.Girl || !why_not(rival).empty()) return "";
    if (stake.Kind != SLAVE) g_Game->gold().misc_debit(stake.Gold);
    if (stake.Kind == GOLD) rival.m_Gold -= stake.Gold;
    rival.m_Bet = {this_week(), pair.Girl->GetID(), pair.Other, stake.Kind, stake.Gold, stake.Own, stake.Theirs, pair.Lead, -1, pair.Race};
    // the arena shows her new opponent at once
    if (!pair.Race) {
        pair.Girl->m_Gladiator.Opponent = {};
        g_Game->league().draw(*pair.Girl);
    }
    return rival.m_Name + " takes the bet. " + text(rival);
}

std::string text(const cRival& rival) {
    const auto& bet = rival.m_Bet;
    if (!bet.open()) return "";
    const sGirl* girl = own_girl(bet.Girl);
    const auto* other = other_woman(bet.Race, bet.Other);
    const std::string kind = bet.Race ? "racer" : "fighter";
    std::string text = (girl ? girl->FullName() : "your " + kind) + (bet.Race ? " races against " : " meets ") + (other ? other->Name : "its " + kind) + " this week, ";
    if (bet.Stake == GOLD) return text + "for " + gold_text(bet.Gold) + " of each house.";
    if (bet.Stake == TRUCE) return text + "for a truce against " + gold_text(bet.Gold) + ".";
    const sGirl* own = own_girl(bet.Own);
    const sGirl* theirs = rival.m_Girls.find_by_id(bet.Theirs);
    return text + "for " + (own ? own->FullName() : std::string("your slave")) + " against " + (theirs ? theirs->FullName() : std::string("its slave")) + ".";
}

std::string status() {
    std::string bets, takes;
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (rival->m_Bet.open()) bets += (bets.empty() ? "" : " ") + std::string("A bet with ") + rival->m_Name + ": " + text(*rival);
        else if (takes.empty() && why_not(*rival).empty()) takes = rival->m_Name + " would bet with you on a fight or a race: see its card on the map.";
    }
    return bets.empty() ? takes : bets;
}

const sBet* agreed(const sGirl& girl, int week) {
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        const auto& bet = rival->m_Bet;
        if (bet.open() && !bet.Race && bet.Week == week && bet.Girl == girl.GetID()) return &bet;
    }
    return nullptr;
}

std::vector<const sBet*> race_bets(int week) {
    std::vector<const sBet*> all;
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (rival->m_Bet.open() && rival->m_Bet.Race && rival->m_Bet.Week == week) all.push_back(&rival->m_Bet);
    }
    return all;
}

std::string fought(const sGirl& girl, bool won) {
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        auto& bet = rival->m_Bet;
        if (!bet.open() || bet.Girl != girl.GetID()) continue;
        bet.Result = won ? 1 : 0;
        return rival->m_Name;
    }
    return "";
}

void week() {
    for (const auto& entry : g_Game->rivals().GetRivals()) {
        cRival& rival = *entry;
        if (!rival.m_Bet.open()) continue;
        const sBet bet = rival.m_Bet;
        const sGirl* girl = own_girl(bet.Girl);
        const auto* other = other_woman(bet.Race, bet.Other);
        const std::string kind = bet.Race ? "racer" : "fighter";
        const std::string name = girl ? girl->FullName() : "Your " + kind, others = other ? other->Name : "its " + kind;
        if (bet.Result < 0) {
            give_back(rival);
            g_Game->push_message("The bet with " + rival.m_Name + " is off: " + name + " and " + others +
                                 (bet.Race ? " have not raced against each other." : " have not fought.") + " Everybody keeps what is his.", COLOR_NEUTRAL);
            continue;
        }
        const bool won = bet.Result > 0;
        rival.m_Bet = {bet.Week};
        std::string text = "The bet of the houses: " + name + (bet.Race ? won ? " came in before " : " came in after " : won ? " has beaten " : " has lost to ") + others + " of " + rival.m_Name + ". ";
        switch (bet.Stake) {
            case GOLD:
                if (won) g_Game->gold().misc_credit(2 * bet.Gold);
                else rival.m_Gold += 2 * bet.Gold;
                text += won ? "You win " + gold_text(bet.Gold) + "." : "You lose " + gold_text(bet.Gold) + ".";
                break;
            case TRUCE:
                if (won) {
                    g_Game->gold().misc_credit(bet.Gold);
                    // an ally or a tributary leaves him alone anyway
                    if (!rival.at_peace_by_word()) g_Game->rivals().truce(rival);
                    text += "It keeps its word: a truce for " + std::to_string(diplomacy::TRUCE_WEEKS) + " weeks, and your gold is yours again.";
                } else {
                    rival.m_Gold += bet.Gold;
                    text += "There is no truce, and it keeps your " + gold_text(bet.Gold) + ".";
                }
                break;
            default: text += hand_over(rival, bet, won);
        }
        rival.m_Attitude.change(won ? WON : LOST, won ? "a bet you won" : "a bet it won");
        g_Game->rivals().add_news(text);
        g_Game->push_message(text, won ? COLOR_POSITIVE : COLOR_WARNING);
    }
}

void call_off(cRival& rival) { if (rival.m_Bet.open()) give_back(rival); }
}
