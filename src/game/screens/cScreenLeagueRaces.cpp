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


// The races of the day on the screen of the league.

#include "cScreenLeague.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "character/sGirl.h"
#include "interface/TableCells.h"
#include "interface/constants.h"
#include "Gladiators.h"
#include "IGame.h"
#include "HouseBets.h"
#include "League.h"
#include "Patrons.h"
#include "Transfers.h"
#include "Races.h"
#include "Stable.h"

namespace {
    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string short_name(int league) {
        static const char* names[] = {"Gold", "Silver", "Bronze", "Qualification"};
        return names[league];
    }

    std::string weeks(int count) { return std::to_string(count) + (count == 1 ? " week" : " weeks"); }

    /// "1-0-3-2": how often she was first, second, third and fourth.
    std::string places(const races::sRacer& racer) {
        std::array<int, races::FIELD> counts = racer.Places;
        if (racer.League == races::QUALIFICATION) {
            counts = {};
            for (const char place : racer.Form) ++counts[place - '1'];
        }
        std::string text;
        for (const int count : counts) text += (text.empty() ? "" : "-") + std::to_string(count);
        return text;
    }

    /// The points of the season, or the average of the last races in the qualification.
    FormattedCellData points(const races::sRacer& racer) {
        if (racer.League != races::QUALIFICATION) return mk_num(racer.Points);
        char text[16];
        std::snprintf(text, sizeof text, "%.1f", racer.average());
        return FormattedCellData{static_cast<int>(std::lround(10 * racer.average())), text};
    }

    std::string short_owner(const races::sRacer& racer) {
        switch (g_Game->races().owner(racer)) {
            case league::EOwner::FREE: return "Free";
            case league::EOwner::TOWN: return "Slave";
            case league::EOwner::PLAYER: return "Yours";
            default: return g_Game->races().owner_text(racer);
        }
    }

    int color(const races::sRacer& racer) {
        const auto owner = g_Game->races().owner(racer);
        if (owner == league::EOwner::PLAYER) return COLOR_POSITIVE;
        // she would like it with him
        return owner == league::EOwner::FREE && racer.Terms.RefusedWeek < 0 && g_Game->league().transfers().fulfils(racer.Terms.Wish, racer) ? COLOR_EMPHASIS : COLOR_NEUTRAL;
    }

    constexpr int LINE = -1;            ///< the rows between two heats have IDs from here down
}

void cScreenLeague::setup_race_callbacks() {
    SetButtonCallback(m_FightsBtn_id, [this]() { m_Races = false; init(false); });
    SetButtonCallback(m_RacesBtn_id, [this]() { m_Races = true; init(false); });
    SetButtonCallback(m_WayBtn_id, [this]() { choose_way(); });
    SetButtonCallback(m_EffortBtn_id, [this]() { choose_effort(); });
    SetButtonCallback(m_RaceContractBtn_id, [this]() { contract(); });
    SetButtonCallback(m_RacePeaceBtn_id, [this]() { make_peace(); });
    SetButtonCallback(m_RaceRetireBtn_id, [this]() { retire(); });
    SetListBoxSelectionCallback(m_OwnRaceList_id, [this](int id) {
        const auto* racer = g_Game->races().find(id);
        if (!racer) return;
        m_Racer = id;
        show(racer->League);
    });
    SetListBoxSelectionCallback(m_RaceList_id, [this](int id) {
        if (!g_Game->races().find(id)) return;
        m_Racer = id;
        update_racer();
    });
}

void cScreenLeague::set_races(bool races) {
    DisableWidget(m_FightsBtn_id, !races);
    DisableWidget(m_RacesBtn_id, races);
    HideWidget(m_OwnList_id, races);
    HideWidget(m_OwnRaceList_id, !races);
    HideWidget(m_RaceList_id, true);            // show() brings back what belongs to the tab
    HideWidget(m_BigRaceList_id, true);
    HideWidget(m_WayBtn_id, true);
    for (const int id : {m_EffortBtn_id, m_RaceContractBtn_id, m_RacePeaceBtn_id, m_RaceRetireBtn_id}) HideWidget(id, true);
    HideWidget(m_KitBtn_id, races);
    HideWidget(m_StableBtn_id, !races);
    const auto size = [](int league) { return std::to_string(races::PLACES[league]); };
    const auto moves = [](int league) { return std::to_string(league::MOVES[league]); };
    SetWidgetTooltip(m_GoldBtn_id, "Gold league", races ? "The " + size(races::GOLD) + " best racers of the town." : "The " + std::to_string(league::PLACES[league::GOLD]) + " best women of the town.");
    const auto count = [&](int league) { return (races ? size(league) : std::to_string(league::PLACES[league])) + " women. "; };
    SetWidgetTooltip(m_SilverBtn_id, "Silver league", count(league::SILVER) + "The best " + moves(league::GOLD) + " change places with the last " + moves(league::GOLD) + " of the gold league twice in a season.");
    SetWidgetTooltip(m_BronzeBtn_id, "Bronze league", count(league::BRONZE) + "The best " + moves(league::SILVER) + " change places with the last " + moves(league::SILVER) + " of the silver league twice in a season.");
    SetWidgetTooltip(m_QualificationBtn_id, "Qualification", std::string("Everybody can ") + (races ? "race" : "fight") + " here. Every fourth week the best " + moves(league::BRONZE) + " move up into the bronze league.");
    SetWidgetTooltip(m_YearBtn_id, "Ranking of the year", races ? "The points of the last four seasons." : "The points of the last four seasons. The best four are seeded in the big tournament.");
    SetWidgetTooltip(m_TournamentBtn_id, races ? "Big race" : "Big tournament", races ? "The heats of the last big race." : "The fights of the last big tournament.");
    EditTextItem(races ? "The Races of the Arena" : "The League of the Arena", m_LeagueName_id);
    if (!races) return;
    for (const int id : {m_TableList_id, m_CupList_id, m_FameList_id, m_RetireBtn_id, m_ContractBtn_id, m_PeaceBtn_id, m_OfferBtn_id, m_ScoutBtn_id}) HideWidget(id, true);
}

void cScreenLeague::init_races() {
    auto& races = g_Game->races();
    races.sign_up();
    if (!races.find(m_Racer)) m_Racer = 0;
    update_race_season();
    update_own_racers();
    if (!m_Racer) {
        for (int tier = races::GOLD; tier <= races::QUALIFICATION && !m_Racer; ++tier) {
            for (const auto* racer : races.table(tier)) {
                if (races.owner(*racer) != league::EOwner::PLAYER) continue;
                m_Racer = racer->Id;
                if (m_Tab != FAME) m_Tab = tier;            // a racer who has just ended her career is there
                break;
            }
        }
        if (!m_Racer) m_Racer = races.table(races::GOLD).front()->Id;
    }
    show(m_Tab);
}

void cScreenLeague::update_race_season() {
    auto& league = g_Game->league();
    std::stringstream ss;
    const int round = league.round();
    const std::string organiser = league::organiser_name(league.organiser());
    if (league.cup_week()) {
        ss << "Season " << league.season() << ": this week the best sixteen racers meet in the big race of " << organiser << ". The others rest.";
    } else {
        ss << "Season " << league.season() << ", round " << round << " of " << league::ROUNDS << ". The big race of " << organiser
           << " comes in " << weeks(league::SEASON_WEEKS - round) << ".";
    }
    ss << " The prize is " << races::PRIZES[0] << " gold, and the owner of the winner gets " << league::organiser_thanks(league.organiser()) << "."
       << "\nFour women race by day, as the lines in the tables show it. Who has no horses of her own rents two for " << stable::RENT << " gold a race. "
       << "A star marks a free woman who finds with you what she wants most.";
    EditTextItem(ss.str(), m_SeasonTxt_id);
}

void cScreenLeague::update_own_racers() {
    auto& races = g_Game->races();
    ClearListBox(m_OwnRaceList_id);
    int count = 0;
    for (int tier = races::GOLD; tier <= races::QUALIFICATION; ++tier) {
        int place = 0;
        for (const auto* racer : races.table(tier)) {
            ++place;
            if (races.owner(*racer) != league::EOwner::PLAYER) continue;
            const sGirl& girl = *races.girl(*racer);
            ++count;
            std::string next;
            auto chance = mk_text("");
            if (const int out = races.weeks_wounded(*racer)) {
                next = "wounded, " + weeks(out);
            } else if (!races::planned(girl)) {
                next = "does not race now";
            } else if (g_Game->league().cup_week()) {
                next = "the week of the big race";
            } else if (const auto [number, heat] = races.heat_of(*racer); number < 0) {
                next = "rests this week";
            } else {
                next = capital(races::heat_name(heat.League, number).substr(4));
                chance = mk_percent(static_cast<int>(std::lround(100 * races.chance(*racer, heat))));
            }
            AddToListBox(m_OwnRaceList_id, racer->Id, std::vector<FormattedCellData>{
                    mk_text(girl.FullName()), FormattedCellData{tier, short_name(tier)}, mk_num(place), points(*racer), mk_text(next), chance});
        }
    }
    EditTextItem(count ? "Your Racers (" + std::to_string(count) + ")"
                       : std::string("Nobody Races for You Yet: Give a Girl of the Arena the Job"), m_OwnHeading_id);
}

void cScreenLeague::update_race_table() {
    auto& races = g_Game->races();
    std::stringstream heading, text;
    if (m_Tab == TOURNAMENT) {
        const auto& big = races.big_race();
        ClearListBox(m_BigRaceList_id);
        static const char* rounds[] = {"First round", "Second round", "Final"};
        // the final first
        int row = 0;
        for (auto heat = big.Heats.rbegin(); heat != big.Heats.rend(); ++heat) {
            std::vector<FormattedCellData> cells{FormattedCellData{heat->Round, rounds[std::clamp(heat->Round, 0, 2)]}};
            bool own = false;
            for (int i = 0; i < races::FIELD; ++i) {
                cells.push_back(mk_text(heat->Names[i]));
                own |= heat->Own[i];
            }
            AddToListBox(m_BigRaceList_id, row++, cells, own ? COLOR_POSITIVE : COLOR_NEUTRAL);
        }
        if (big.Heats.empty()) {
            heading << "The Big Race";
            text << "10 women of the gold league, 4 of the silver one and 2 of the bronze one. The first two of each heat go on.";
        } else {
            heading << "The Big Race of Season " << big.Season;
            text << "Held by " << league::organiser_name(big.Organiser) << ". The winner was " << big.Champion << ". The first two of each heat went on.";
        }
        EditTextItem(heading.str(), m_TableHeading_id);
        EditTextItem(text.str(), m_TableTxt_id);
        return;
    }

    ClearListBox(m_RaceList_id);
    const auto add = [&](const races::sRacer& racer, int place, const FormattedCellData& score) {
        AddToListBox(m_RaceList_id, racer.Id, std::vector<FormattedCellData>{
                mk_num(place), mk_text(racer.Name), mk_text(capital(races::data(races.way(racer)).Name)),
                mk_num(static_cast<int>(std::lround(races.strength(racer).total()))), mk_text(places(racer)), score, mk_text(short_owner(racer))},
                color(racer));
    };
    if (m_Tab == YEAR) {
        int place = 0;
        for (const auto* racer : races.ranking()) {
            if (racer->rating() <= 0) break;
            add(*racer, ++place, mk_num(racer->rating()));
        }
        heading << "The Ranking of the Year";
        text << "The points of the last " << league::YEAR << " seasons. A race in a higher league brings more, and the big race the most.";
    } else {
        const auto women = races.table(m_Tab);
        const auto heats = races.heats(m_Tab);
        // the lines between the heats say who races whom next
        int place = 0, line = LINE, drawn = -1;
        bool resting = false;
        for (const auto* racer : women) {
            ++place;
            // in the leagues everybody has her place, in the qualification only who races
            int heat = heats.empty() ? -1 : (place - 1) / races::FIELD;
            if (m_Tab == races::QUALIFICATION) {
                const auto hers = std::find_if(heats.begin(), heats.end(), [&](const auto& one) { return std::count(one.Women.begin(), one.Women.end(), racer->Id) > 0; });
                heat = hers == heats.end() ? -1 : static_cast<int>(hers - heats.begin());
            }
            if (heat > drawn) {
                drawn = heat;
                AddToListBox(m_RaceList_id, line--, std::vector<FormattedCellData>{mk_text(""), mk_text(capital(races::heat_name(m_Tab, heat))), mk_text(""), mk_text(""),
                                                                                   mk_text(""), mk_text(""), mk_text("")}, COLOR_EMPHASIS);
            }
            if (races.weeks_wounded(*racer)) resting = true;
            add(*racer, place, points(*racer));
        }
        heading << "The " << (m_Tab == races::QUALIFICATION ? "Qualification" : short_name(m_Tab) + " League") << " (" << women.size() << ")";
        if (m_Tab == races::QUALIFICATION) {
            text << "Points are the average of her last " << league::RECENT << " races, or of 4 if she has had fewer. Every " << league::QUALIFYING_WEEKS << " weeks the best "
                 << league::MOVES[league::BRONZE] << " with at least " << league::ENOUGH << " races and more than " << races::QUALIFIED << " points move up.";
        } else {
            text << "5, 3, 2 and 1 points; in the main race 7, 4, 2 and 1. ";
            if (m_Tab == races::GOLD) text << "The last " << league::MOVES[league::GOLD] << " go down after round 6 and the big race.";
            else {
                text << "After round 6 and the big race the best " << league::MOVES[m_Tab - 1] << " go up"
                     << (m_Tab == races::SILVER ? " and the last " + std::to_string(league::MOVES[m_Tab]) + " down."
                                                : ". The last " + std::to_string(league::MOVES[m_Tab]) + " can go down every " + std::to_string(league::QUALIFYING_WEEKS) + " weeks.");
            }
            if (!houses::race_bets(static_cast<int>(g_Game->get_weeks_played())).empty()) text << " For a bet of the houses two women change their heats this week.";
            if (resting) text << " Candidates race for the wounded.";
        }
    }
    EditTextItem(heading.str(), m_TableHeading_id);
    EditTextItem(text.str(), m_TableTxt_id);
    if (races.find(m_Racer)) SetSelectedItemInList(m_RaceList_id, m_Racer, false);
}

void cScreenLeague::update_racer() {
    auto& races = g_Game->races();
    const auto* racer = races.find(m_Racer);
    const auto owner = racer ? races.owner(*racer) : league::EOwner::GONE;
    const sGirl* own = owner == league::EOwner::PLAYER ? races.girl(*racer) : nullptr;
    HideWidget(m_WayBtn_id, !own);
    HideWidget(m_EffortBtn_id, !own);
    HideWidget(m_RaceRetireBtn_id, !own);
    update_deals(racer, own, m_RaceContractBtn_id, m_RacePeaceBtn_id);
    if (own) {
        const auto why_not = races.why_not_retire(*own);
        DisableWidget(m_RaceRetireBtn_id, !why_not.empty());
        SetWidgetTooltip(m_RaceRetireBtn_id, "The end of her career", why_not.empty() ? "One last race for " + std::to_string(races.farewell(*own)) +
                         " gold and a place in the hall of fame. After that she never races again." : why_not);
    }
    if (!racer) {
        EditTextItem("", m_WomanHeading_id);
        EditTextItem("", m_WomanTxt_id);
        return;
    }
    const auto& way = races::data(races.way(*racer));
    const auto strength = races.strength(*racer);
    std::stringstream ss;
    ss << capital(way.Driver) << ", at her best " << way.Part << ". ";
    if (owner == league::EOwner::RIVAL) ss << "She belongs to the house of " << races.owner_text(*racer) << ".";
    else ss << "She is " << races.owner_text(*racer) << ".";
    ss << "\nStrength " << std::lround(strength.total()) << ": " << strength.text() << ". Her skills are " << std::lround(strength.Skills)
       << " and her experience " << std::lround(strength.Experience) << ".";
    ss << "\n" << capital(league::name(racer->League)) << ", place " << races.place(*racer) << ", " << points(*racer).fmt_
       << (racer->League == races::QUALIFICATION ? " points a race" : racer->Points == 1 ? " point" : " points");
    if (!racer->Form.empty()) {
        ss << "; her last places: ";
        for (std::size_t i = 0; i < racer->Form.size(); ++i) ss << (i ? ", " : "") << racer->Form[i];
    }
    ss << ".";
    if (racer->Starts) ss << "\n" << racer->Wins << " of " << racer->Starts << " races won in all.";
    if (const int out = races.weeks_wounded(*racer)) ss << " She is wounded and misses " << weeks(out) << ".";
    if (own) {
        if (const auto [number, heat] = races.heat_of(*racer); number >= 0) {
            ss << "\n\nNext: " << races::heat_name(heat.League, number)
               << (heat.League != racer->League ? " of the " + std::string(league::name(heat.League)) : "") << ", with";
            int others = 0;
            for (const int id : heat.Women) {
                if (id == racer->Id) continue;
                const auto* other = races.find(id);
                ss << (others == 0 ? " " : others == 2 ? " and " : ", ");
                ++others;
                if (!other) {
                    ss << "somebody from the qualification";
                    continue;
                }
                const int theirs = races.way(*other), hers = races.way(*racer);
                ss << other->Name << " (" << std::lround(races.strength(*other).total()) << ", " << races::data(theirs).Name
                   << (races::data(hers).Beats == theirs ? ", +" : races::data(theirs).Beats == hers ? ", -" : "");
                if (races::data(hers).Beats == theirs || races::data(theirs).Beats == hers) ss << races::WAY_POINTS;
                ss << ")";
            }
            ss << ". She has " << gladiators::percent_text(races.chance(*racer, heat)) << " to win.";
        }
        const auto drive = g_Game->stable().drive(*own);
        ss << "\n\nShe drives " << g_Game->stable().horses_text(*own);
        if (drive.Harmony > 0) ss << ", who have raced together " << std::lround(g_Game->stable().team(*own).Together) << " of " << stable::TOGETHER << " times";
        ss << ". A race costs " << drive.cost() << " gold.";
        const int second = races::second_way(*own);
        ss << "\nWay of driving: she " << way.Does << (own->m_Racing.Way < 0 ? ", chosen by the game" : ", chosen by you")
           << (second >= 0 ? std::string(", or ") + races::data(second).Does + " if that is better in a race" : "") << ". Effort: " << races::effort_name(own->m_Racing.Effort) << ".";
        const auto why_not = races::why_not_race(*own);
        if (!races::planned(*own) && !why_not.empty()) ss << " She fights at night now and gives up her place here with her next fight.";
        if (const auto* rival = races.rival(*racer)) {
            const auto& past = racer->Past.at(rival->Id);
            ss << "\nHer rival is " << rival->full_name() << ": " << past.Wins << " times she was ahead, " << past.Losses
               << " times behind. The crowd pays a quarter more when both are in a race.";
        }
        if (const int pay = races.patron_pay(*racer)) ss << "\nHer patron " << patrons::cPatrons::patron(racer->Patron)->Name << " pays you " << pay << " gold a week.";
    }
    ss << g_Game->league().transfers().text(*racer);
    if (const std::string story = races.story(*racer); !story.empty()) ss << "\n\n" << story;
    EditTextItem(racer->full_name(), m_WomanHeading_id);
    EditTextItem(ss.str(), m_WomanTxt_id);
}

void cScreenLeague::choose_way() {
    const auto* racer = g_Game->races().find(m_Racer);
    const sGirl* girl = racer ? g_Game->races().girl(*racer) : nullptr;
    if (!girl) return;
    const auto parts = races::parts(*girl);
    std::vector<std::string> options{"The game chooses what suits her best"};
    for (int way = 0; way < races::NUM_WAYS; ++way) {
        const auto& data = races::data(way);
        const long points = std::lround(parts[way]);
        options.push_back("She " + std::string(data.Does) + ": best " + data.Part + ", beats who " + races::data(data.Beats).Does +
                          (points ? std::string(points < 0 ? " (" : " (+") + std::to_string(points) + " for her)" : ""));
    }
    input_choice("How shall " + racer->Name + " drive? Each way is best in one part of the race. It gains " + std::to_string(static_cast<int>(races::WAY_POINTS)) +
                 " points against each woman whose way it beats, and loses as many against each whose way beats it. From an experience of " +
                 std::to_string(static_cast<int>(races::SECOND_WAY)) + " she takes her second best way if it is better in a race.", options, [this, id = m_Racer](int choice) {
        const auto* racer = g_Game->races().find(id);
        sGirl* girl = racer ? g_Game->races().girl(*racer) : nullptr;
        if (!girl || choice < 0 || choice > races::NUM_WAYS) return;
        girl->m_Racing.Way = choice - 1;
        init(false);
    });
}

void cScreenLeague::choose_effort() {
    const auto* racer = g_Game->races().find(m_Racer);
    if (!racer || !g_Game->races().girl(*racer)) return;
    input_choice("How shall " + racer->Name + " drive from now on?", {"Careful: 2.5 points less, a third of the wounds", "Normal", "All out: 2.5 points more, three times the wounds"},
                 [this, id = m_Racer](int choice) {
        const auto* racer = g_Game->races().find(id);
        sGirl* girl = racer ? g_Game->races().girl(*racer) : nullptr;
        if (!girl || choice < 0 || choice > 2) return;
        girl->m_Racing.Effort = choice - 1;
        init(false);
    });
}
