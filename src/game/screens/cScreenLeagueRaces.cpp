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
#include "interface/constants.h"
#include "Gladiators.h"
#include "IGame.h"
#include "HouseBets.h"
#include "League.h"
#include "Patrons.h"
#include "Transfers.h"
#include "Races.h"
#include "Stable.h"

using namespace screen_parts;

namespace {
    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string short_name(int league) {
        static const char* names[] = {"Gold", "Silver", "Bronze", "Qualification"};
        return names[league];
    }

    std::string weeks(int number) { return count(number, "week", "weeks"); }

    /// How often she was first, second, third and fourth.
    std::array<int, races::FIELD> place_counts(const races::sRacer& racer) {
        if (racer.League != races::QUALIFICATION) return racer.Places;
        std::array<int, races::FIELD> counts{};
        for (const char place : racer.Form) ++counts[place - '1'];
        return counts;
    }

    /// "1-0-3-2"
    std::string places(const races::sRacer& racer) {
        std::string text;
        for (const int number : place_counts(racer)) text += (text.empty() ? "" : "-") + std::to_string(number);
        return text;
    }

    /// The points of the season, or the average of the last races in the qualification.
    std::string points(const races::sRacer& racer) {
        if (racer.League != races::QUALIFICATION) return std::to_string(racer.Points);
        char text[16];
        std::snprintf(text, sizeof text, "%.1f", racer.average());
        return text;
    }

    std::string points_text(const races::sRacer& racer) {
        return racer.League == races::QUALIFICATION ? points(racer) + " points a race" : count(racer.Points, "point", "points");
    }

    std::string short_owner(const races::sRacer& racer) {
        switch (g_Game->races().owner(racer)) {
            case league::EOwner::FREE: return "Free";
            case league::EOwner::TOWN: return "Slave";
            case league::EOwner::PLAYER: return "Yours";
            default: return g_Game->races().owner_text(racer);
        }
    }
}

void cScreenLeague::first_racer() {
    auto& races = g_Game->races();
    races.sign_up();
    if (!races.find(m_Racer)) m_Racer = 0;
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

void cScreenLeague::show_race_season() {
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
    ss << " The prize is " << gold_text(races::PRIZES[0]) << " gold, and the owner of the winner gets " << league::organiser_thanks(league.organiser()) << "."
       << "\nFour women race by day, as the lines in the tables show it. Who has no horses of her own rents two for " << stable::RENT << " gold a race.";
    m_View.season = ss.str();
}

void cScreenLeague::show_own_racers() {
    auto& races = g_Game->races();
    auto& v = m_View;
    v.own.clear();
    for (int tier = races::GOLD; tier <= races::QUALIFICATION; ++tier) {
        int place = 0;
        for (const auto* racer : races.table(tier)) {
            ++place;
            if (races.owner(*racer) != league::EOwner::PLAYER) continue;
            const sGirl& girl = *races.girl(*racer);
            sOwn row;
            row.id = racer->Id;
            row.name = girl.FullName();
            row.letters = initials(girl.FullName());
            row.face = static_cast<int>(girl.GetID() % NUM_FACES);
            row.chosen = racer->Id == m_Racer;
            row.place = (tier == races::QUALIFICATION ? "Qualify" : short_name(tier)) + " " + std::to_string(place) + ", " + (racer->Points == 1 && tier != races::QUALIFICATION ? "1 point" : points(*racer) + " points");
            if (const int out = races.weeks_wounded(*racer)) {
                row.next = "Wounded, " + weeks(out);
            } else if (!races::planned(girl)) {
                row.next = "Does not race now";
            } else if (g_Game->league().cup_week()) {
                row.next = "The week of the big race";
            } else if (const auto [number, heat] = races.heat_of(*racer); number < 0) {
                row.next = "Rests this week";
            } else {
                row.next = capital(races::heat_name(heat.League, number).substr(4));
                row.chance = std::to_string(std::lround(100 * races.chance(*racer, heat))) + " %";
            }
            v.own.push_back(std::move(row));
        }
    }
    v.own_title = "Your racers (" + std::to_string(v.own.size()) + ")";
    v.own_none = v.own.empty() ? "Nobody races for you yet. Give a girl of the arena the job." : "";
}

void cScreenLeague::show_big_race() {
    auto& v = m_View;
    const auto& big = g_Game->races().big_race();
    static const char* rounds[] = {"First round", "Second round", "Final"};
    // the final first
    for (auto heat = big.Heats.rbegin(); heat != big.Heats.rend(); ++heat) {
        sResult row;
        row.first = rounds[std::clamp(heat->Round, 0, 2)];
        for (int i = 0; i < races::FIELD; ++i) {
            row.cells.push_back(heat->Names[i]);
            row.own |= heat->Own[i];
        }
        v.results.push_back(std::move(row));
    }
    if (big.Heats.empty()) {
        v.heading = "The big race";
        v.about = "10 women of the gold league, 4 of the silver one and 2 of the bronze one. The first two of each heat go on.";
        return;
    }
    v.heading = "The big race of season " + std::to_string(big.Season);
    v.about = std::string("Held by ") + league::organiser_name(big.Organiser) + ". The winner was " + big.Champion + ". The first two of each heat went on.";
    v.first_head = "Round";
    v.result_heads = {"First", "Second", "Third", "Fourth"};
}

void cScreenLeague::show_race_table() {
    auto& races = g_Game->races();
    auto& v = m_View;
    const auto add = [&](const races::sRacer& racer, int place, const std::string& score, int value) {
        const auto owner = races.owner(racer);
        const int strength = static_cast<int>(std::lround(races.strength(racer).total()));
        const auto counts = place_counts(racer);
        sRow row;
        row.id = racer.Id;
        row.place = std::to_string(place);
        row.name = racer.Name;
        row.style = capital(races::data(races.way(racer)).Name);
        row.strength = std::to_string(strength);
        row.record = places(racer);
        row.points = score;
        row.owner = short_owner(racer);
        row.own = owner == league::EOwner::PLAYER;
        // she would like it with him
        row.star = owner == league::EOwner::FREE && racer.Terms.RefusedWeek < 0 && g_Game->league().transfers().fulfils(racer.Terms.Wish, racer);
        add_row(std::move(row), {place, strength, ((counts[0] * 100 + counts[1]) * 100 + counts[2]) * 100 - counts[3], value});
    };
    std::stringstream text;
    if (m_Tab == YEAR) {
        int place = 0;
        for (const auto* racer : races.ranking()) {
            if (racer->rating() <= 0) break;
            add(*racer, ++place, std::to_string(racer->rating()), racer->rating());
        }
        v.heading = "The ranking of the year";
        text << "The points of the last " << league::YEAR << " seasons. A race in a higher league brings more, and the big race the most.";
    } else {
        const auto women = races.table(m_Tab);
        const auto heats = races.heats(m_Tab);
        // the lines between the heats say who races whom next
        int place = 0, drawn = -1;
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
                sRow line;
                line.heat = capital(races::heat_name(m_Tab, heat));
                add_row(std::move(line), {});
            }
            if (races.weeks_wounded(*racer)) resting = true;
            add(*racer, place, points(*racer), m_Tab == races::QUALIFICATION ? static_cast<int>(std::lround(100 * racer->average())) : racer->Points);
        }
        v.heading = m_Tab == races::QUALIFICATION ? "The qualification" : "The " + lower(short_name(m_Tab)) + " league";
        v.heading += " (" + std::to_string(women.size()) + ")";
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
    v.about = text.str();
}

void cScreenLeague::show_racer() {
    auto& races = g_Game->races();
    auto& v = m_View;
    const auto* racer = races.find(m_Racer);
    if (!racer) return;
    const auto owner = races.owner(*racer);
    const sGirl* own = owner == league::EOwner::PLAYER ? races.girl(*racer) : nullptr;
    v.has_woman = true;
    v.own_woman = own != nullptr;
    if (own) {
        v.retire_not = races.why_not_retire(*own);
        v.retire_tip = "One last race for " + gold_text(races.farewell(*own)) + " gold and a place in the hall of fame. After that she never races again.";
        v.effort = own->m_Racing.Effort;
    }
    show_deals(*racer, own);

    const auto& way = races::data(races.way(*racer));
    const auto strength = races.strength(*racer);
    v.name = racer->full_name();
    v.kind = capital(way.Driver) + ", at her best " + way.Part + ". " + (owner == league::EOwner::RIVAL ? "She belongs to the house of " : "She is ") + races.owner_text(*racer) + ".";
    if (const int out = races.weeks_wounded(*racer)) v.chips.push_back({"Wounded, " + weeks(out), "bad", "She does not race until she is well again."});
    v.facts.push_back({"Strength", std::to_string(std::lround(strength.total())), strength.text()});
    v.facts.push_back({"Skills", std::to_string(std::lround(strength.Skills)), "experience " + std::to_string(std::lround(strength.Experience))});
    v.facts.push_back({"League", short_name(racer->League) + ", place " + std::to_string(races.place(*racer)), points_text(*racer)});
    if (racer->Starts) v.facts.push_back({"In all", std::to_string(racer->Wins) + " won", "of " + count(racer->Starts, "race", "races")});
    for (const char place : racer->Form) v.form.push_back({std::string(1, place), place == '1' ? "won" : place == '4' ? "lost" : "", std::string("She came in ") + races::place_name(place - '1') + "."});

    if (own) {
        std::stringstream ss;
        if (const auto [number, heat] = races.heat_of(*racer); number >= 0) {
            ss << capital(races::heat_name(heat.League, number))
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
            v.parts.push_back({"Her next race", ss.str()});
            ss.str("");
        }
        const auto drive = g_Game->stable().drive(*own);
        ss << "She drives " << g_Game->stable().horses_text(*own);
        if (drive.Harmony > 0) ss << ", who have raced together " << std::lround(g_Game->stable().team(*own).Together) << " of " << stable::TOGETHER << " times";
        ss << ". A race costs " << drive.cost() << " gold.";
        const int second = races::second_way(*own);
        ss << "\nWay of driving: she " << way.Does << (own->m_Racing.Way < 0 ? ", chosen by the game" : ", chosen by you")
           << (second >= 0 ? std::string(", or ") + races::data(second).Does + " if that is better in a race" : "") << ".";
        const auto why_not = races::why_not_race(*own);
        if (!races::planned(*own) && !why_not.empty()) ss << "\nShe fights at night now and gives up her place here with her next fight.";
        v.parts.push_back({"Horses and driving", ss.str()});
        ss.str("");
        if (const auto* rival = races.rival(*racer)) {
            const auto& past = racer->Past.at(rival->Id);
            ss << "Her rival is " << rival->full_name() << ": " << count(past.Wins, "time", "times") << " she was ahead, " << count(past.Losses, "time", "times")
               << " behind. The crowd pays a quarter more when both are in a race.";
        }
        if (const int pay = races.patron_pay(*racer)) {
            ss << (ss.str().empty() ? "" : "\n") << "Her patron " << patrons::cPatrons::patron(racer->Patron)->Name << " pays you " << gold_text(pay) << " gold a week.";
        }
        if (!ss.str().empty()) v.parts.push_back({"Rival and patron", ss.str()});
    }
    add_wishes(*racer);
    if (const std::string story = races.story(*racer); !story.empty()) v.parts.push_back({"Her story", story});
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

void cScreenLeague::choose_effort(int effort) {
    const auto* racer = g_Game->races().find(m_Racer);
    sGirl* girl = racer ? g_Game->races().girl(*racer) : nullptr;
    if (!girl || effort < races::CAREFUL || effort > races::ALL_OUT) return;
    girl->m_Racing.Effort = effort;
    refresh();
}
