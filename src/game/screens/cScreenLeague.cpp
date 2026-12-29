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
#include "ArenaBusiness.h"
#include "Patrons.h"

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
}

void cScreenLeague::init(bool back) {
    Focused();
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
    std::string text = "The longest streaks of wins, the winners of the big tournaments and your women who ended a great career. ";
    if (all.empty()) text += "Nobody is here yet.";
    else if (own == 0) text += "None of them won a tournament or ended her career as yours yet.";
    else text += "Your winners and veterans bring your arenas " + std::to_string(own) + " percent more.";
    EditTextItem(text, m_TableTxt_id);
}

void cScreenLeague::retire() {
    auto& league = g_Game->league();
    const auto* fighter = league.find(m_Woman);
    sGirl* girl = fighter ? league.girl(*fighter) : nullptr;
    if (!girl || league.owner(*fighter) != league::EOwner::PLAYER) return;
    if (const auto why_not = league.why_not_retire(*girl); !why_not.empty()) {
        push_message(why_not, COLOR_WARNING);
        return;
    }
    input_choice("Shall " + fighter->Name + " end her career? She fights once more, which brings " + std::to_string(league.farewell(*girl)) +
                 " gold and a place in the hall of fame. After that she never fights again. As a Doctore she teaches your fighters 40 percent "
                 "more, and she is better as an announcer, a guard and a recruiter.", {"One last fight", "Not yet"}, [this](int choice) {
        if (choice != 0) return;
        auto& league = g_Game->league();
        const auto* fighter = league.find(m_Woman);
        sGirl* girl = fighter ? league.girl(*fighter) : nullptr;
        if (!girl) return;
        push_message(league.retire(*girl), COLOR_POSITIVE);
        m_Woman = 0;
        m_Tab = FAME;
        init(false);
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
                owner == league::EOwner::PLAYER ? COLOR_POSITIVE : COLOR_NEUTRAL);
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
            ss << "\nHer rival is " << league::cLeague::full_name(*rival) << ": " << past.Wins << " won, " << past.Losses
               << " lost. The crowd pays a quarter more to see them fight.";
        }
        if (const int pay = league.patron_pay(*fighter)) {
            ss << "\nHer patron " << patrons::cPatrons::patron(fighter->Patron)->Name << " pays you " << pay << " gold a week.";
        }
    }
    if (const std::string story = league.story(*fighter); !story.empty()) ss << "\n\n" << story;
    EditTextItem(league::cLeague::full_name(*fighter), m_WomanHeading_id);
    EditTextItem(ss.str(), m_WomanTxt_id);
}

std::shared_ptr<cInterfaceWindow> screens::cLeagueScreenBase::create() {
    return std::make_shared<cScreenLeague>();
}
