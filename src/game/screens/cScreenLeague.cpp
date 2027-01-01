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


#include "cScreenLeague.h"
#include <cctype>
#include <cmath>
#include <iterator>
#include <sstream>
#include "character/sGirl.h"
#include "interface/TableCells.h"
#include "interface/constants.h"
#include "buildings/cBuilding.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Races.h"
#include "ArenaBusiness.h"
#include "Patrons.h"
#include "Transfers.h"
#include "cRival.h"
#include "cScreenRivalGirls.h"
#include "widgets/cButton.h"

namespace {
    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string short_name(int league) {
        static const char* names[] = {"Gold", "Silver", "Bronze", "Qualification"};
        return names[league];
    }

    std::string style_name(const league::sFighter& fighter) {
        const auto other = g_Game->league().as_opponent(fighter);
        return gladiators::data(gladiators::EStyle(other.Style)).Name;
    }

    std::string won_lost(const league::sFighter& fighter) {
        if (fighter.League == league::QUALIFICATION) {
            return std::to_string(fighter.recent_wins()) + "-" + std::to_string(fighter.Form.size() - fighter.recent_wins());
        }
        return std::to_string(fighter.Won) + "-" + std::to_string(fighter.Lost);
    }

    /// Whose slave she is stands in her details: a column has no room for it.
    std::string short_owner(const league::sFighter& fighter) {
        switch (g_Game->league().owner(fighter)) {
            case league::EOwner::FREE: return "Free";
            case league::EOwner::TOWN: return "Slave";
            case league::EOwner::PLAYER: return "Yours";
            default: return g_Game->league().owner_text(fighter);
        }
    }

    std::string weeks(int count) { return std::to_string(count) + (count == 1 ? " week" : " weeks"); }
}

void cScreenLeague::setup_callbacks() {
    const int buttons[] = {m_GoldBtn_id, m_SilverBtn_id, m_BronzeBtn_id, m_QualificationBtn_id, m_YearBtn_id, m_TournamentBtn_id, m_FameBtn_id};
    SetButtonCallback(m_RetireBtn_id, [this]() { retire(); });
    SetButtonCallback(m_OfferBtn_id, [this]() { offer(); });
    SetButtonCallback(m_ScoutBtn_id, [this]() { scout(); });
    SetButtonCallback(m_ContractBtn_id, [this]() { contract(); });
    SetButtonCallback(m_PeaceBtn_id, [this]() { make_peace(); });
    for (int tab = 0; tab < NUM_TABS; ++tab) SetButtonCallback(buttons[tab], [this, tab]() { show(tab); });
    SetListBoxSelectionCallback(m_OwnList_id, [this](int id) {
        const auto* fighter = g_Game->league().find(id);
        if (!fighter) return;
        m_Woman = id;
        show(fighter->League);
    });
    SetListBoxSelectionCallback(m_TableList_id, [this](int id) {
        if (!g_Game->league().find(id)) return;
        m_Woman = id;
        update_woman();
    });
    setup_race_callbacks();
}

void cScreenLeague::init(bool back) {
    Focused();
    set_races(m_Races);
    if (m_Races) {
        init_races();
        return;
    }
    auto& league = g_Game->league();
    league.sign_up();
    if (!league.find(m_Woman)) m_Woman = 0;
    update_season();
    update_own();
    // the first time: where the best girl of the player stands
    if (!m_Woman) {
        for (int tier = league::GOLD; tier <= league::QUALIFICATION && !m_Woman; ++tier) {
            for (const auto* fighter : league.table(tier)) {
                if (league.owner(*fighter) != league::EOwner::PLAYER) continue;
                m_Woman = fighter->Id;
                if (m_Tab != FAME) m_Tab = tier;            // a fighter who has just ended her career is there
                break;
            }
        }
        if (!m_Woman) m_Woman = league.table(league::GOLD).front()->Id;
    }
    show(m_Tab);
}

void cScreenLeague::show(int tab) {
    m_Tab = tab;
    const int buttons[] = {m_GoldBtn_id, m_SilverBtn_id, m_BronzeBtn_id, m_QualificationBtn_id, m_YearBtn_id, m_TournamentBtn_id, m_FameBtn_id};
    for (int i = 0; i < NUM_TABS; ++i) DisableWidget(buttons[i], i == tab);
    if (m_Races) {
        HideWidget(m_RaceList_id, tab >= TOURNAMENT);
        HideWidget(m_FameList_id, tab != FAME);
        HideWidget(m_BigRaceList_id, tab != TOURNAMENT);
        if (tab == FAME) update_fame();
        else update_race_table();
        update_racer();
        return;
    }
    HideWidget(m_TableList_id, tab >= TOURNAMENT);
    HideWidget(m_FameList_id, tab != FAME);
    HideWidget(m_CupList_id, tab != TOURNAMENT);
    update_table();
    update_woman();
}

void cScreenLeague::update_season() {
    auto& league = g_Game->league();
    std::stringstream ss;
    const int round = league.round();
    const std::string organiser = league::organiser_name(league.organiser());
    if (league.cup_week()) {
        ss << "Season " << league.season() << ": this week the best sixteen women meet in the big tournament of " << organiser
           << ". The others rest.";
    } else {
        ss << "Season " << league.season() << ", round " << round << " of " << league::ROUNDS << ". The big tournament of "
           << organiser << " comes in " << weeks(league::SEASON_WEEKS - round) << ".";
    }
    ss << " The prize is " << league::PRIZES[0] << " gold, and the owner of the winner gets " << league::organiser_thanks(league.organiser()) << ".";
    if (const auto& best = league.best_fight(); !best.Winner.empty()) {
        ss << "\nThe fight of the last week: " << best.Winner << " beat " << best.Loser << " (strength " << best.WinnerStrength
           << " to " << best.LoserStrength << ").";
    }
    ss << "\nA star in the tables marks a free woman who finds with you what she wants most.";
    EditTextItem(ss.str(), m_SeasonTxt_id);
}

void cScreenLeague::update_own() {
    auto& league = g_Game->league();
    ClearListBox(m_OwnList_id);
    int count = 0;
    for (int tier = league::GOLD; tier <= league::QUALIFICATION; ++tier) {
        int place = 0;
        for (const auto* fighter : league.table(tier)) {
            ++place;
            if (league.owner(*fighter) != league::EOwner::PLAYER) continue;
            sGirl& girl = *league.girl(*fighter);
            ++count;
            std::string next;
            auto chance = mk_text("");
            if (const int out = league.weeks_wounded(*fighter)) {
                next = "wounded, " + weeks(out);
            } else if (!league::planned(girl)) {
                next = "does not fight now";
            } else if (const auto outlook = gladiators::outlook(girl, JOB_FIGHTARENAGIRLS); outlook.Rests) {
                next = "rests this week";
            } else {
                next = girl.m_Gladiator.Opponent.Name;
                chance = mk_percent(static_cast<int>(std::lround(100 * outlook.Wins)));
            }
            AddToListBox(m_OwnList_id, fighter->Id, std::vector<FormattedCellData>{
                    mk_text(girl.FullName()), FormattedCellData{tier, short_name(tier)}, mk_num(place), mk_num(fighter->score()),
                    mk_text(won_lost(*fighter)), mk_text(next), chance});
        }
    }
    EditTextItem(count ? "Your Fighters (" + std::to_string(count) + ")"
                       : std::string("Nobody Fights for You Yet: Give a Girl of the Arena the Job"), m_OwnHeading_id);
}

void cScreenLeague::update_fame() {
    const auto& league = g_Game->league();
    ClearListBox(m_FameList_id);
    int row = 0;
    auto add = [&](const league::sLegend& entry) {
        AddToListBox(m_FameList_id, row++, std::vector<FormattedCellData>{mk_num(entry.Season), mk_text(entry.Name), mk_text(capital(entry.Text))},
                     entry.Own ? COLOR_POSITIVE : COLOR_NEUTRAL);
    };
    // the streaks are the last ones; before them the newest first
    const auto& all = league.hall_of_fame();
    const auto streaks = std::find_if(all.begin(), all.end(), [](const auto& entry) { return entry.Kind == league::sLegend::STREAK; });
    std::for_each(streaks, all.end(), add);
    std::for_each(std::make_reverse_iterator(streaks), all.rend(), add);
    EditTextItem("The Hall of Fame", m_TableHeading_id);
    const int own = std::min(arena::LEGENDS, league.own_legends());
    std::string text = "The longest streaks of wins, the winners of the big tournaments and the big races, and your women who ended a great career. ";
    if (all.empty()) text += "Nobody is here yet.";
    else if (own == 0) text += "None of them won for you or ended her career as yours yet.";
    else text += "Your winners and veterans bring your arenas " + std::to_string(own) + " percent more.";
    EditTextItem(text, m_TableTxt_id);
}

const league::sWoman* cScreenLeague::woman() const { return g_Game->league().transfers().find(key()); }

void cScreenLeague::retire() {
    auto& league = g_Game->league();
    auto& races = g_Game->races();
    const auto* her = woman();
    const sGirl* girl = her && league.owner(*her) == league::EOwner::PLAYER ? league.girl(*her) : nullptr;
    if (!girl) return;
    if (const auto why_not = m_Races ? races.why_not_retire(*girl) : league.why_not_retire(*girl); !why_not.empty()) {
        push_message(why_not, COLOR_WARNING);
        return;
    }
    const std::string gold = std::to_string(m_Races ? races.farewell(*girl) : league.farewell(*girl));
    input_choice("Shall " + her->Name + " end her career? " +
                 (m_Races ? "She races once more, which brings " + gold + " gold and a place in the hall of fame. After that she never races or fights again, and "
                            "her horses go back to your stables. She is better as an announcer, a guard and a recruiter then."
                          : "She fights once more, which brings " + gold + " gold and a place in the hall of fame. After that she never fights again. As a Doctore she "
                            "teaches your fighters 40 percent more, and she is better as an announcer, a guard and a recruiter."),
                 {m_Races ? "One last race" : "One last fight", "Not yet"}, [this](int choice) {
        if (choice != 0) return;
        const auto* her = woman();
        sGirl* girl = her ? g_Game->league().girl(*her) : nullptr;
        if (!girl) return;
        push_message(m_Races ? g_Game->races().retire(*girl) : g_Game->league().retire(*girl), COLOR_POSITIVE);
        (m_Races ? m_Racer : m_Woman) = 0;
        m_Tab = FAME;
        init(false);
    });
}

void cScreenLeague::tell(const std::string& text, bool good) {
    init(false);
    push_message(text, good ? COLOR_POSITIVE : COLOR_WARNING);
}

void cScreenLeague::offer() {
    auto& league = g_Game->league();
    auto& transfers = league.transfers();
    const auto* fighter = woman();
    if (!fighter) return;
    const auto owner = league.owner(*fighter);
    if (owner == league::EOwner::RIVAL) {
        const auto* rival = g_Game->rivals().rival_named(league.owner_text(*fighter));
        if (!rival || rival->m_Lot.empty()) return;
        cScreenRivalGirls::show(rival->m_Lot);
        push_window("Rival Girls");
        return;
    }
    if (const auto why_not = transfers.why_not(*fighter); !why_not.empty()) {
        push_message(why_not, COLOR_WARNING);
        return;
    }
    const int id = key();
    if (owner == league::EOwner::TOWN) {
        const std::string gold = std::to_string(transfers.price(*fighter));
        input_choice("Shall " + fighter->Name + (fighter->Races ? " race" : " fight") + " for you? Her owner asks " + gold + " gold. She keeps her place in the " +
                     league::name(fighter->League) + ".", {"Buy her for " + gold + " gold", "Not now"}, [this, id](int choice) {
            if (choice != 0) return;
            const auto answer = g_Game->league().transfers().buy(id);
            tell(answer.Text, answer.Yes);
        });
        return;
    }
    // what he can promise her, if he knows that it helps
    std::vector<transfers::sPromise> promises;
    std::vector<std::string> options;
    const std::string work = fighter->Races ? "races" : "fights";
    for (const transfers::sPromise promise : {transfers::sPromise{}, {true, false}, {false, true}, {true, true}}) {
        const auto helps = [&](bool given, int wish) {
            return !given || (!transfers.fulfils(wish, *fighter) && (fighter->Terms.Wish == wish || (transfers.knows(*fighter) && fighter->Terms.Second == wish)));
        };
        if (!helps(promise.Half, transfers::HALF) || !helps(promise.OnlyFights, transfers::ONLY_FIGHTS)) continue;
        promises.push_back(promise);
        options.push_back(std::string(!promise.Half && !promise.OnlyFights ? "Only the gold" : promise.Half && promise.OnlyFights ? std::string("Half of what she earns, and only ") + work
                                      : promise.Half ? "Half of what she earns" : std::string("Your word that she only has to ") + (fighter->Races ? "race" : "fight")) + " (" + std::to_string(transfers.known_chance(*fighter, promise)) + " %)");
    }
    options.emplace_back("Not now");
    input_choice("What do you offer " + fighter->Name + " for " + std::to_string(transfers::CONTRACT_WEEKS) + " weeks? She asks for " +
                 std::to_string(transfers.signing(*fighter)) + " gold if she signs. If she says no she does not talk to you for " +
                 std::to_string(transfers::REFUSED_WEEKS) + " weeks. The chance that she says yes is in brackets" +
                 (transfers.knows(*fighter) ? "." : ", without what a scout could still find out."), options, [this, id, promises](int choice) {
        if (choice < 0 || choice >= static_cast<int>(promises.size())) return;
        const auto answer = g_Game->league().transfers().offer(id, promises[choice]);
        tell(answer.Text, answer.Yes);
    });
}

void cScreenLeague::scout() {
    auto& league = g_Game->league();
    const auto* fighter = woman();
    if (!fighter) return;
    if (const auto why_not = league.transfers().why_not_scout(*fighter); !why_not.empty()) push_message(why_not, COLOR_WARNING);
    else league.transfers().scout(key());
    show(m_Tab);
}

void cScreenLeague::contract() {
    auto& transfers = g_Game->league().transfers();
    const auto* fighter = woman();
    if (!fighter) return;
    const auto why_not = transfers.why_no_contract(*fighter);
    std::vector<std::string> options;
    if (why_not.empty()) options.push_back("A contract for " + std::to_string(transfers.again(*fighter)) + " gold");
    options.emplace_back(transfers.Keeps ? "Do not let contracts go on by themselves" : "Let all contracts go on by themselves");
    options.emplace_back("Leave it as it is");
    input_choice((why_not.empty() ? "With a contract for " + std::to_string(transfers::CONTRACT_WEEKS) + " weeks no rival can lure " + fighter->Name + " away."
                                  : why_not) +
                 (transfers.Keeps ? " Your contracts go on by themselves, and you outbid a rival who wants a woman of yours, as long as you have the gold."
                                  : " Your contracts do not go on by themselves, and you do not outbid a rival."), options,
                 [this, id = key(), signs = why_not.empty()](int choice) {
        auto& transfers = g_Game->league().transfers();
        if (signs && choice == 0) {
            if (transfers.sign(id)) tell(transfers.find(id)->Name + " has signed.", true);
        } else if (choice == (signs ? 1 : 0)) {
            transfers.Keeps = !transfers.Keeps;
            show(m_Tab);
        }
    });
}

void cScreenLeague::make_peace() {
    auto& transfers = g_Game->league().transfers();
    const auto* fighter = woman();
    if (!fighter) return;
    if (const auto why_not = transfers.why_no_peace(*fighter); !why_not.empty()) {
        push_message(why_not, COLOR_WARNING);
        return;
    }
    const std::string other = transfers.find(fighter->Races ? -fighter->Rival : fighter->Rival)->Name;
    input_choice("Shall " + fighter->Name + " and " + other + " make peace at a feast for " + std::to_string(transfers::PEACE) +
                 " gold? The crowd pays no more to see them together after that. If " + other + " is free, she comes to you more easily.",
                 {"A feast for the two", "Let them quarrel"}, [this, id = key()](int choice) {
        if (choice == 0) tell(g_Game->league().transfers().make_peace(id), true);
    });
}

void cScreenLeague::update_table() {
    if (m_Tab == FAME) {
        update_fame();
        return;
    }
    auto& league = g_Game->league();
    std::stringstream heading, text;
    if (m_Tab == TOURNAMENT) {
        const auto& cup = league.cup();
        ClearListBox(m_CupList_id);
        static const char* rounds[] = {"First round", "Quarterfinal", "Semifinal", "Final"};
        // the final first
        int row = 0;
        for (auto fight = cup.Fights.rbegin(); fight != cup.Fights.rend(); ++fight) {
            AddToListBox(m_CupList_id, row++, std::vector<FormattedCellData>{
                    FormattedCellData{fight->Round, rounds[std::min(3, std::max(0, fight->Round))]}, mk_text(fight->Winner),
                    mk_num(fight->WinnerStrength), mk_text(fight->Loser), mk_num(fight->LoserStrength)},
                    fight->Own ? COLOR_POSITIVE : COLOR_NEUTRAL);
        }
        if (cup.Played) {
            heading << "The Tournament of Season " << cup.Season;
            text << "Held by " << league::organiser_name(cup.Organiser) << ". The winner was " << cup.Champion << ".";
        } else {
            heading << "The Big Tournament";
            text << "10 women of the gold league, 4 of the silver one and 2 of the bronze one fight in one evening. Each fight "
                    "costs the winner " << league::CUP_TIRED << " strength.";
            for (const int id : cup.Field) {
                if (const auto* fighter = league.find(id)) {
                    AddToListBox(m_CupList_id, row++, std::vector<FormattedCellData>{
                            mk_text("Takes part"), mk_text(fighter->Name),
                            mk_num(static_cast<int>(std::lround(league.strength(*fighter)))), mk_text(""), mk_text("")},
                            league.owner(*fighter) == league::EOwner::PLAYER ? COLOR_POSITIVE : COLOR_NEUTRAL);
                }
            }
        }
        EditTextItem(heading.str(), m_TableHeading_id);
        EditTextItem(text.str(), m_TableTxt_id);
        return;
    }

    ClearListBox(m_TableList_id);
    const auto women = m_Tab == YEAR ? league.ranking() : league.table(m_Tab);
    int place = 0;
    for (const auto* fighter : women) {
        ++place;
        if (m_Tab == YEAR && fighter->rating() <= 0) break;
        const auto owner = league.owner(*fighter);
        AddToListBox(m_TableList_id, fighter->Id, std::vector<FormattedCellData>{
                mk_num(place), mk_text(fighter->Name), mk_text(capital(style_name(*fighter))),
                mk_num(static_cast<int>(std::lround(league.strength(*fighter)))), mk_text(won_lost(*fighter)),
                mk_num(m_Tab == YEAR ? fighter->rating() : fighter->score()), mk_text(short_owner(*fighter))},
                owner == league::EOwner::PLAYER ? COLOR_POSITIVE
                // she would like it with him
                : owner == league::EOwner::FREE && fighter->Terms.RefusedWeek < 0 && league.transfers().fulfils(fighter->Terms.Wish, *fighter) ? COLOR_EMPHASIS
                                                                                                                                : COLOR_NEUTRAL);
    }
    if (m_Tab == YEAR) {
        heading << "The Ranking of the Year";
        text << "The points of the last " << league::YEAR << " seasons. A win in a higher league brings more, and a win in the "
                "tournament the most. The first four are seeded there.";
    } else {
        heading << "The " << (m_Tab == QUALIFICATION ? "Qualification" : short_name(m_Tab) + " League") << " (" << women.size() << ")";
        if (m_Tab == QUALIFICATION) {
            text << "The last " << league::RECENT << " fights count. Every " << league::QUALIFYING_WEEKS << " weeks the best "
                 << league::MOVES[league::BRONZE] << " with at least " << league::ENOUGH
                 << " fights and more wins than defeats move up.";
        } else {
            text << "A win is worth " << league::WIN_POINTS << " points. ";
            if (m_Tab == league::GOLD) text << "The last " << league::MOVES[league::GOLD] << " go down after rounds 6 and 12.";
            else {
                text << "After rounds 6 and 12 the best " << league::MOVES[m_Tab - 1] << " go up"
                     << (m_Tab == league::SILVER ? " and the last " + std::to_string(league::MOVES[m_Tab]) + " down."
                                                 : ". The last " + std::to_string(league::MOVES[m_Tab]) + " go down every " +
                                                   std::to_string(league::QUALIFYING_WEEKS) + " weeks.");
            }
            text << " Who comes from another league starts with the points of the women in the lower half of the table.";
        }
    }
    EditTextItem(heading.str(), m_TableHeading_id);
    EditTextItem(text.str(), m_TableTxt_id);
    if (league.find(m_Woman)) SetSelectedItemInList(m_TableList_id, m_Woman, false);
}

void cScreenLeague::update_deals(const league::sWoman* fighter, const sGirl* own, int contract, int peace) {
    HideWidget(contract, !own);
    HideWidget(peace, !own);
    HideWidget(m_OfferBtn_id, !fighter || own);
    HideWidget(m_ScoutBtn_id, !fighter || own);
    auto& league = g_Game->league();
    auto& transfers = league.transfers();
    if (own) {
        const auto why_not = transfers.why_no_contract(*fighter);
        // while it goes on he can still change what happens at its end
        const bool useless = own->is_slave();
        DisableWidget(contract, useless);
        SetWidgetTooltip(contract, "Contracts", !why_not.empty() ? why_not : "With a contract for " + std::to_string(transfers.again(*fighter)) +
                         " gold no rival can lure her away for half a year.");
        const auto no_peace = transfers.why_no_peace(*fighter);
        DisableWidget(peace, !no_peace.empty());
        SetWidgetTooltip(peace, "Peace between rivals", !no_peace.empty() ? no_peace : "A feast for " + std::to_string(transfers::PEACE) +
                         " gold makes the two friends. The crowd pays no more to see them together after that.");
    } else if (fighter) {
        const auto owner = league.owner(*fighter);
        const bool house = owner == league::EOwner::RIVAL;
        GetButton(m_OfferBtn_id)->SetLabel(house ? "Go to her house" : owner == league::EOwner::TOWN ? "Buy her" : "Make an offer");
        const auto why_not = transfers.why_not(*fighter);
        DisableWidget(m_OfferBtn_id, !house && !why_not.empty());
        SetWidgetTooltip(m_OfferBtn_id, "An offer", !why_not.empty() ? why_not : owner == league::EOwner::TOWN
                         ? "Her owner asks " + std::to_string(transfers.price(*fighter)) + " gold. She keeps her place in the league."
                         : "She signs for half a year, if she wants to. Look at what you can promise her.");
        const auto no_scout = transfers.why_not_scout(*fighter);
        DisableWidget(m_ScoutBtn_id, !no_scout.empty());
        SetWidgetTooltip(m_ScoutBtn_id, "A scout", !no_scout.empty() ? no_scout : "For " + std::to_string(transfers::SCOUT) +
                         " gold he finds out what else she wants and what she can not stand.");
    }
}

void cScreenLeague::update_woman() {
    auto& league = g_Game->league();
    const auto* fighter = league.find(m_Woman);
    const sGirl* own = fighter && league.owner(*fighter) == league::EOwner::PLAYER ? league.girl(*fighter) : nullptr;
    HideWidget(m_RetireBtn_id, !own);
    if (own) {
        const auto why_not = league.why_not_retire(*own);
        DisableWidget(m_RetireBtn_id, !why_not.empty());
        SetWidgetTooltip(m_RetireBtn_id, "The end of her career", why_not.empty() ? "One last fight for " + std::to_string(league.farewell(*own)) +
                         " gold and a place in the hall of fame. After that she never fights again." : why_not);
    }
    update_deals(fighter, own, m_ContractBtn_id, m_PeaceBtn_id);
    if (!fighter) {
        EditTextItem("", m_WomanHeading_id);
        EditTextItem("", m_WomanTxt_id);
        return;
    }
    const auto as = league.as_opponent(*fighter);
    const auto style = gladiators::EStyle(as.Style);
    const auto owner = league.owner(*fighter);
    std::stringstream ss;
    ss << capital(gladiators::with_article(style)) << " who fights with " << gladiators::data(style).Fights << ". ";
    if (owner == league::EOwner::RIVAL) ss << "She belongs to the house of " << league.owner_text(*fighter) << ".";
    else ss << "She is " << league.owner_text(*fighter) << ".";
    ss << "\nStrength " << std::lround(gladiators::strength(as)) << ": skills " << std::lround(as.Skills) << ", experience "
       << std::lround(as.Experience) << ", gear " << (as.Gear < 0 ? "and form " : "") << as.Gear << ".\n";
    ss << capital(league::name(fighter->League)) << ", place " << league.place(*fighter) << ", " << fighter->score() << " points";
    if (!fighter->Form.empty()) {
        ss << "; her last fights: ";
        for (std::size_t i = 0; i < fighter->Form.size(); ++i) ss << (i ? ", " : "") << (fighter->Form[i] == 'W' ? "won" : "lost");
    }
    ss << ".\n" << fighter->rating() << " points of the year";
    if (fighter->Wins + fighter->Losses > 0) ss << "; " << fighter->Wins << " won and " << fighter->Losses << " lost in all";
    ss << ".";
    if (const int out = league.weeks_wounded(*fighter)) ss << " She is wounded and misses " << weeks(out) << ".";
    if (owner == league::EOwner::PLAYER) {
        sGirl& girl = *league.girl(*fighter);
        if (league::planned(girl) && !gladiators::wounded(girl)) {
            const auto& other = gladiators::opponent(girl);
            if (!other.Name.empty()) {
                const auto hers = gladiators::strength(girl, other);
                ss << "\nShe meets " << other.Name << ", " << gladiators::with_article(gladiators::EStyle(other.Style))
                   << " of strength " << std::lround(gladiators::strength(other)) << ". The match of the styles is "
                   << gladiators::advantage_text(hers.Advantage) << ". She has "
                   << gladiators::percent_text(gladiators::win_chance(girl, other)) << " to win.";
            }
        }
        if (const auto* rival = league.rival(*fighter)) {
            const auto& past = fighter->Past.at(rival->Id);
            ss << "\nHer rival is " << rival->full_name() << ": " << past.Wins << " won, " << past.Losses
               << " lost. The crowd pays a quarter more to see them fight.";
        }
        if (const int pay = league.patron_pay(*fighter)) {
            ss << "\nHer patron " << patrons::cPatrons::patron(fighter->Patron)->Name << " pays you " << pay << " gold a week.";
        }
    }
    ss << league.transfers().text(*fighter);
    if (const std::string story = league.story(*fighter); !story.empty()) ss << "\n\n" << story;
    EditTextItem(fighter->full_name(), m_WomanHeading_id);
    EditTextItem(ss.str(), m_WomanTxt_id);
}

std::shared_ptr<cInterfaceWindow> screens::cLeagueScreenBase::create() {
    return std::make_shared<cScreenLeague>();
}
