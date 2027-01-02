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
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <sstream>
#include "character/sGirl.h"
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

    std::string style_name(const league::sFighter& fighter) {
        const auto other = g_Game->league().as_opponent(fighter);
        return gladiators::data(gladiators::EStyle(other.Style)).Name;
    }

    std::pair<int, int> won_lost(const league::sFighter& fighter) {
        if (fighter.League == league::QUALIFICATION) return {fighter.recent_wins(), static_cast<int>(fighter.Form.size()) - fighter.recent_wins()};
        return {fighter.Won, fighter.Lost};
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

    std::string weeks(int number) { return count(number, "week", "weeks"); }
    std::string points_text(int number) { return count(number, "point", "points"); }
}

cScreenLeague::cScreenLeague() : cRmlScreen("League", "league.rml") {}

void cScreenLeague::bind(Rml::DataModelConstructor& model) {
    register_parts(model);
    if (auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("label", &sTab::label);
        tab.RegisterMember("tip_title", &sTab::tip_title);
        tab.RegisterMember("tip", &sTab::tip);
        tab.RegisterMember("on", &sTab::on);
    }
    model.RegisterArray<std::vector<sTab>>();
    if (auto own = model.RegisterStruct<sOwn>()) {
        own.RegisterMember("id", &sOwn::id);
        own.RegisterMember("name", &sOwn::name);
        own.RegisterMember("letters", &sOwn::letters);
        own.RegisterMember("place", &sOwn::place);
        own.RegisterMember("next", &sOwn::next);
        own.RegisterMember("chance", &sOwn::chance);
        own.RegisterMember("face", &sOwn::face);
        own.RegisterMember("chosen", &sOwn::chosen);
    }
    model.RegisterArray<std::vector<sOwn>>();
    if (auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("heat", &sRow::heat);
        row.RegisterMember("place", &sRow::place);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("style", &sRow::style);
        row.RegisterMember("strength", &sRow::strength);
        row.RegisterMember("record", &sRow::record);
        row.RegisterMember("points", &sRow::points);
        row.RegisterMember("owner", &sRow::owner);
        row.RegisterMember("own", &sRow::own);
        row.RegisterMember("star", &sRow::star);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    model.RegisterArray<std::vector<Rml::String>>();
    if (auto result = model.RegisterStruct<sResult>()) {
        result.RegisterMember("first", &sResult::first);
        result.RegisterMember("cells", &sResult::cells);
        result.RegisterMember("own", &sResult::own);
    }
    model.RegisterArray<std::vector<sResult>>();
    if (auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("more", &sFact::more);
    }
    model.RegisterArray<std::vector<sFact>>();
    if (auto part = model.RegisterStruct<sPart>()) {
        part.RegisterMember("head", &sPart::head);
        part.RegisterMember("text", &sPart::text);
    }
    model.RegisterArray<std::vector<sPart>>();

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"title", &v.title}, {"season", &v.season}, {"own_title", &v.own_title}, {"own_none", &v.own_none},
                               {"heading", &v.heading}, {"about", &v.about}, {"record_head", &v.record_head}, {"style_head", &v.style_head}, {"first_head", &v.first_head}, {"sort", &v.sort},
                               {"name", &v.name}, {"kind", &v.kind}, {"offer", &v.offer}, {"offer_not", &v.offer_not}, {"offer_tip", &v.offer_tip},
                               {"scout_not", &v.scout_not}, {"contract_not", &v.contract_not}, {"contract_tip", &v.contract_tip},
                               {"peace_not", &v.peace_not}, {"retire_not", &v.retire_not}, {"retire_tip", &v.retire_tip}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"races", &v.races}, {"down", &v.down}, {"stars", &v.stars}, {"has_woman", &v.has_woman}, {"own_woman", &v.own_woman}, {"has_picture", &v.has_picture}}) model.Bind(name, value);
    model.Bind("shown", &v.shown);
    model.Bind("effort", &v.effort);
    model.Bind("own", &v.own);
    model.Bind("tabs", &v.tabs);
    model.Bind("rows", &v.rows);
    model.Bind("result_heads", &v.result_heads);
    model.Bind("results", &v.results);
    model.Bind("chips", &v.chips);
    model.Bind("form", &v.form);
    model.Bind("facts", &v.facts);
    model.Bind("parts", &v.parts);
}

void cScreenLeague::setup() {
    m_View.sort = "place";
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("switch", [this](action a) { switch_to(a.number() == 1); });
    page().OnAction("gear", [this](action) { push_window(m_Races ? "Stable" : "Kit"); });
    page().OnAction("tab", [this](action a) { show(a.number()); });
    page().OnAction("sort_by", [this](action a) { sort_by(a.text()); });
    page().OnAction("woman", [this](action a) { choose(a.number()); });
    page().OnAction("own_woman", [this](action a) { choose_own(a.number()); });
    page().OnAction("offer", [this](action) { offer(); });
    page().OnAction("scout", [this](action) { scout(); });
    page().OnAction("contract", [this](action) { contract(); });
    page().OnAction("peace", [this](action) { make_peace(); });
    page().OnAction("retire", [this](action) { retire(); });
    page().OnAction("way", [this](action) { choose_way(); });
    page().OnAction("effort", [this](action a) { choose_effort(a.number()); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for (int tab = 0; tab < NUM_TABS; ++tab) on_key(SDLK_1 + tab, [this, tab]() { show(tab); });
    for (auto key : {SDLK_UP, SDLK_W}) on_key(key, [this]() { step(-1); });
    for (auto key : {SDLK_DOWN, SDLK_S}) on_key(key, [this]() { step(1); });
    on_key(SDLK_R, [this]() { switch_to(!m_Races); });
    on_key(SDLK_K, [this]() { push_window(m_Races ? "Stable" : "Kit"); });
}

void cScreenLeague::init(bool back) {
    page().Blur();
    if (m_Races) {
        first_racer();
    } else {
        auto& league = g_Game->league();
        league.sign_up();
        if (!league.find(m_Woman)) m_Woman = 0;
        // the first time: where the best girl of the player stands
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
    refresh();
    page().ScrollTo("#woman-" + std::to_string(chosen()));
}

void cScreenLeague::switch_to(bool races) {
    if (races == m_Races) return;
    m_Races = races;
    init(false);
}

void cScreenLeague::show(int tab) {
    if (tab < 0 || tab >= NUM_TABS) return;
    if (tab != m_Tab) {
        m_View.sort = "place";
        m_View.down = false;
    }
    m_Tab = tab;
    refresh();
    page().ScrollTo("#woman-" + std::to_string(chosen()));
}

void cScreenLeague::choose(int id) {
    (m_Races ? m_Racer : m_Woman) = id;
    refresh();
}

void cScreenLeague::choose_own(int id) {
    const league::sWoman* her = m_Races ? static_cast<const league::sWoman*>(g_Game->races().find(id)) : g_Game->league().find(id);
    if (!her) return;
    (m_Races ? m_Racer : m_Woman) = id;
    show(her->League);
}

void cScreenLeague::step(int direction) {
    if (m_View.shown) return;
    std::vector<int> ids;
    for (const auto& row : m_View.rows) if (row.id) ids.push_back(row.id);
    if (ids.empty()) return;
    const auto found = std::find(ids.begin(), ids.end(), chosen());
    const int at = found == ids.end() ? 0 : static_cast<int>(found - ids.begin()) + direction;
    const int id = ids[std::clamp(at, 0, static_cast<int>(ids.size()) - 1)];
    choose(id);
    page().ScrollTo("#woman-" + std::to_string(id));
}

void cScreenLeague::sort_by(const std::string& column) {
    auto& v = m_View;
    const bool best_first = column == "strength" || column == "record" || column == "points";
    v.down = v.sort == column ? !v.down : best_first;
    v.sort = column;
    refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the page shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenLeague::refresh() {
    auto& v = m_View;
    v.races = m_Races;
    v.title = m_Races ? "The Races" : "The League";
    v.record_head = m_Races ? "1-2-3-4" : "Won-lost";
    v.style_head = m_Races ? "Drives" : "Style";
    v.shown = m_Tab >= TOURNAMENT ? m_Tab : 0;
    v.rows.clear();
    v.results.clear();
    v.result_heads.clear();
    v.stars = false;
    m_Keys.clear();
    show_tabs();
    if (m_Races) {
        show_race_season();
        show_own_racers();
    } else {
        show_season();
        show_own();
    }
    if (m_Tab == FAME) show_fame();
    else if (m_Tab == TOURNAMENT) m_Races ? show_big_race() : show_cup();
    else {
        m_Races ? show_race_table() : show_table();
        sort_rows();
    }
    v.has_woman = v.own_woman = false;
    v.chips.clear();
    v.form.clear();
    v.facts.clear();
    v.parts.clear();
    m_Races ? show_racer() : show_woman();
    const auto* her = v.has_woman ? woman() : nullptr;
    m_Picture = her ? transfers::portrait(*her) : "";
    v.has_picture = !m_Picture.empty();
    page().Refresh();
    show_picture();
}

void cScreenLeague::show_picture() {
    place_picture();            // hides it if the page has no place for it
    if (m_Picture.empty()) return;
    UpdateImage(m_Picture);
    HideWidget(m_MainImageId, false);
}

void cScreenLeague::show_tabs() {
    const auto size = [this](int league) { return std::to_string(m_Races ? races::PLACES[league] : league::PLACES[league]); };
    const auto moves = [](int league) { return std::to_string(league::MOVES[league]); };
    const auto change = [&](int league, const char* above) {
        return size(league) + " women. The best " + moves(league - 1) + " change places with the last " + moves(league - 1) + " of the " + above + " league twice in a season.";
    };
    m_View.tabs = {
        {"Gold", "Gold league", "The " + size(league::GOLD) + (m_Races ? " best racers of the town." : " best women of the town.")},
        {"Silver", "Silver league", change(league::SILVER, "gold")},
        {"Bronze", "Bronze league", change(league::BRONZE, "silver")},
        {"Qualify", "Qualification", std::string("Everybody can ") + (m_Races ? "race" : "fight") + " here. Every fourth week the best " + moves(league::BRONZE) + " move up into the bronze league."},
        {"Year", "Ranking of the year", m_Races ? "The points of the last four seasons." : "The points of the last four seasons. The best four are seeded in the big tournament."},
        {"Finals", m_Races ? "Big race" : "Big tournament", m_Races ? "The heats of the last big race." : "The fights of the last big tournament."},
        {"Fame", "Hall of fame", "Winners of the big tournaments and races, the longest streaks of wins and your women who ended a great career. Each of yours brings your arenas 1 percent more, up to five."}};
    m_View.tabs[m_Tab].on = true;
}

void cScreenLeague::show_season() {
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
    ss << " The prize is " << gold_text(league::PRIZES[0]) << " gold, and the owner of the winner gets " << league::organiser_thanks(league.organiser()) << ".";
    if (const auto& best = league.best_fight(); !best.Winner.empty()) {
        ss << "\nThe fight of the last week: " << best.Winner << " beat " << best.Loser << " (strength " << best.WinnerStrength
           << " to " << best.LoserStrength << ").";
    }
    m_View.season = ss.str();
}

void cScreenLeague::show_own() {
    auto& league = g_Game->league();
    auto& v = m_View;
    v.own.clear();
    for (int tier = league::GOLD; tier <= league::QUALIFICATION; ++tier) {
        int place = 0;
        for (const auto* fighter : league.table(tier)) {
            ++place;
            if (league.owner(*fighter) != league::EOwner::PLAYER) continue;
            sGirl& girl = *league.girl(*fighter);
            sOwn row;
            row.id = fighter->Id;
            row.name = girl.FullName();
            row.letters = initials(girl.FullName());
            row.face = static_cast<int>(girl.GetID() % NUM_FACES);
            row.chosen = fighter->Id == m_Woman;
            row.place = short_name(tier) + " " + std::to_string(place) + ", " + points_text(fighter->score());
            if (const int out = league.weeks_wounded(*fighter)) {
                row.next = "Wounded, " + weeks(out);
            } else if (!league::planned(girl)) {
                row.next = "Does not fight now";
            } else if (const auto outlook = gladiators::outlook(girl, JOB_FIGHTARENAGIRLS); outlook.Rests) {
                row.next = "Rests this week";
            } else {
                row.next = "Against " + girl.m_Gladiator.Opponent.Name;
                row.chance = std::to_string(std::lround(100 * outlook.Wins)) + " %";
            }
            v.own.push_back(std::move(row));
        }
    }
    v.own_title = "Your fighters (" + std::to_string(v.own.size()) + ")";
    v.own_none = v.own.empty() ? "Nobody fights for you yet. Give a girl of the arena the job." : "";
}

void cScreenLeague::add_row(sRow row, const sKeys& keys) {
    row.chosen = row.id && row.id == chosen();
    m_View.stars |= row.star;
    m_View.rows.push_back(std::move(row));
    m_Keys.push_back(keys);
}

void cScreenLeague::sort_rows() {
    auto& v = m_View;
    if (v.sort == "place" && !v.down) return;               // as they come, with the lines between the heats
    std::vector<std::pair<sRow, sKeys>> all;
    for (std::size_t i = 0; i < v.rows.size(); ++i) if (v.rows[i].id) all.emplace_back(std::move(v.rows[i]), m_Keys[i]);
    std::stable_sort(all.begin(), all.end(), [&v](const auto& left, const auto& right) {
        const auto& a = v.down ? right : left;
        const auto& b = v.down ? left : right;
        if (v.sort == "name") return a.first.name < b.first.name;
        if (v.sort == "style") return a.first.style < b.first.style;
        if (v.sort == "owner") return a.first.owner < b.first.owner;
        if (v.sort == "strength") return a.second.strength < b.second.strength;
        if (v.sort == "record") return a.second.record < b.second.record;
        if (v.sort == "points") return a.second.points < b.second.points;
        return a.second.place < b.second.place;
    });
    v.rows.clear();
    for (auto& entry : all) v.rows.push_back(std::move(entry.first));
}

void cScreenLeague::show_table() {
    auto& league = g_Game->league();
    auto& v = m_View;
    const auto women = m_Tab == YEAR ? league.ranking() : league.table(m_Tab);
    int place = 0;
    for (const auto* fighter : women) {
        ++place;
        if (m_Tab == YEAR && fighter->rating() <= 0) break;
        const auto owner = league.owner(*fighter);
        const int strength = static_cast<int>(std::lround(league.strength(*fighter)));
        const int points = m_Tab == YEAR ? fighter->rating() : fighter->score();
        const auto [won, lost] = won_lost(*fighter);
        sRow row;
        row.id = fighter->Id;
        row.place = std::to_string(place);
        row.name = fighter->Name;
        row.style = capital(style_name(*fighter));
        row.strength = std::to_string(strength);
        row.record = std::to_string(won) + "-" + std::to_string(lost);
        row.points = std::to_string(points);
        row.owner = short_owner(*fighter);
        row.own = owner == league::EOwner::PLAYER;
        // she would like it with him
        row.star = owner == league::EOwner::FREE && fighter->Terms.RefusedWeek < 0 && league.transfers().fulfils(fighter->Terms.Wish, *fighter);
        add_row(std::move(row), {place, strength, 1000 * won - lost, points});
    }
    std::stringstream text;
    if (m_Tab == YEAR) {
        v.heading = "The ranking of the year";
        text << "The points of the last " << league::YEAR << " seasons. A win in a higher league brings more, and a win in the "
                "tournament the most. The first four are seeded there.";
    } else if (m_Tab == QUALIFICATION) {
        v.heading = "The qualification (" + std::to_string(women.size()) + ")";
        text << "The last " << league::RECENT << " fights count. Every " << league::QUALIFYING_WEEKS << " weeks the best "
             << league::MOVES[league::BRONZE] << " with at least " << league::ENOUGH
             << " fights and more wins than defeats move up.";
    } else {
        v.heading = "The " + lower(short_name(m_Tab)) + " league (" + std::to_string(women.size()) + ")";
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
    v.about = text.str();
}

void cScreenLeague::show_cup() {
    auto& league = g_Game->league();
    auto& v = m_View;
    const auto& cup = league.cup();
    static const char* rounds[] = {"First round", "Quarterfinal", "Semifinal", "Final"};
    // the final first
    for (auto fight = cup.Fights.rbegin(); fight != cup.Fights.rend(); ++fight) {
        v.results.push_back({rounds[std::clamp(fight->Round, 0, 3)], {fight->Winner + " (" + std::to_string(fight->WinnerStrength) + ")",
                             fight->Loser + " (" + std::to_string(fight->LoserStrength) + ")"}, fight->Own});
    }
    if (cup.Played) {
        v.heading = "The tournament of season " + std::to_string(cup.Season);
        v.about = std::string("Held by ") + league::organiser_name(cup.Organiser) + ". The winner was " + cup.Champion + ". The strength is in brackets.";
        v.first_head = "Round";
        v.result_heads = {"Winner", "Beat"};
        return;
    }
    v.heading = "The big tournament";
    v.about = "10 women of the gold league, 4 of the silver one and 2 of the bronze one fight in one evening. Each fight costs the winner " +
              std::to_string(static_cast<int>(league::CUP_TIRED)) + " strength.";
    v.first_head = "";
    v.result_heads = {"Name", "Strength"};
    for (const int id : cup.Field) {
        if (const auto* fighter = league.find(id)) {
            v.results.push_back({"Takes part", {fighter->Name, std::to_string(std::lround(league.strength(*fighter)))}, league.owner(*fighter) == league::EOwner::PLAYER});
        }
    }
}

void cScreenLeague::show_fame() {
    const auto& league = g_Game->league();
    auto& v = m_View;
    const auto add = [&v](const league::sLegend& entry) {
        v.results.push_back({"Season " + std::to_string(entry.Season), {entry.Name, capital(entry.Text)}, entry.Own});
    };
    // the streaks are the last ones; before them the newest first
    const auto& all = league.hall_of_fame();
    const auto streaks = std::find_if(all.begin(), all.end(), [](const auto& entry) { return entry.Kind == league::sLegend::STREAK; });
    std::for_each(streaks, all.end(), add);
    std::for_each(std::make_reverse_iterator(streaks), all.rend(), add);
    v.heading = "The hall of fame";
    v.first_head = "";
    v.result_heads = {"Name", "What she did"};
    const int own = std::min(arena::LEGENDS, league.own_legends());
    v.about = "The longest streaks of wins, the winners of the big tournaments and the big races, and your women who ended a great career. ";
    if (all.empty()) v.about += "Nobody is here yet.";
    else if (own == 0) v.about += "None of them won for you or ended her career as yours yet.";
    else v.about += "Your winners and veterans bring your arenas " + std::to_string(own) + " percent more.";
}

void cScreenLeague::show_deals(const league::sWoman& fighter, const sGirl* own) {
    auto& v = m_View;
    auto& league = g_Game->league();
    auto& transfers = league.transfers();
    if (own) {
        const auto why_not = transfers.why_no_contract(fighter);
        // while it goes on he can still change what happens at its end
        v.contract_not = own->is_slave() ? (why_not.empty() ? "A slave needs no contract." : why_not) : "";
        v.contract_tip = !why_not.empty() ? why_not : "With a contract for " + gold_text(transfers.again(fighter)) + " gold no rival can lure her away for half a year.";
        v.peace_not = transfers.why_no_peace(fighter);
        return;
    }
    const auto owner = league.owner(fighter);
    const bool house = owner == league::EOwner::RIVAL;
    const auto why_not = transfers.why_not(fighter);
    v.offer = house ? "Go to her house" : owner == league::EOwner::TOWN ? "Buy her" : "Make an offer";
    v.offer_not = house ? "" : why_not;
    v.offer_tip = !why_not.empty() ? why_not : owner == league::EOwner::TOWN
                ? "Her owner asks " + gold_text(transfers.price(fighter)) + " gold. She keeps her place in the league."
                : "She signs for half a year, if she wants to. Look at what you can promise her.";
    v.scout_not = transfers.why_not_scout(fighter);
}

void cScreenLeague::add_wishes(const league::sWoman& fighter) {
    std::string text = g_Game->league().transfers().text(fighter);
    while (!text.empty() && (text.front() == '\n' || text.front() == ' ')) text.erase(text.begin());
    if (!text.empty()) m_View.parts.push_back({"What she wants", text});
}

void cScreenLeague::show_woman() {
    auto& league = g_Game->league();
    auto& v = m_View;
    const auto* fighter = league.find(m_Woman);
    if (!fighter) return;
    const auto owner = league.owner(*fighter);
    sGirl* own = owner == league::EOwner::PLAYER ? league.girl(*fighter) : nullptr;
    v.has_woman = true;
    v.own_woman = own != nullptr;
    if (own) {
        v.retire_not = league.why_not_retire(*own);
        v.retire_tip = "One last fight for " + gold_text(league.farewell(*own)) + " gold and a place in the hall of fame. After that she never fights again.";
    }
    show_deals(*fighter, own);

    const auto as = league.as_opponent(*fighter);
    const auto style = gladiators::EStyle(as.Style);
    v.name = fighter->full_name();
    v.kind = capital(gladiators::with_article(style)) + " who fights with " + gladiators::data(style).Fights + ". " +
             (owner == league::EOwner::RIVAL ? "She belongs to the house of " : "She is ") + league.owner_text(*fighter) + ".";
    if (const int out = league.weeks_wounded(*fighter)) v.chips.push_back({"Wounded, " + weeks(out), "bad", "She does not fight until she is well again."});

    std::stringstream parts;
    parts << "skills " << std::lround(as.Skills) << ", experience " << std::lround(as.Experience) << ", gear " << (as.Gear < 0 ? "and form " : "") << as.Gear;
    v.facts.push_back({"Strength", std::to_string(std::lround(gladiators::strength(as))), parts.str()});
    v.facts.push_back({"League", short_name(fighter->League) + ", place " + std::to_string(league.place(*fighter)), points_text(fighter->score())});
    v.facts.push_back({"This year", points_text(fighter->rating()), ""});
    if (fighter->Wins + fighter->Losses > 0) v.facts.push_back({"In all", std::to_string(fighter->Wins) + " won", std::to_string(fighter->Losses) + " lost"});
    for (const char result : fighter->Form) v.form.push_back({result == 'W' ? "W" : "L", result == 'W' ? "won" : "lost", result == 'W' ? "She won." : "She lost."});

    if (own) {
        if (league::planned(*own) && !gladiators::wounded(*own)) {
            const auto& other = gladiators::opponent(*own);
            if (!other.Name.empty()) {
                const auto hers = gladiators::strength(*own, other);
                v.parts.push_back({"Her next fight", "She meets " + other.Name + ", " + gladiators::with_article(gladiators::EStyle(other.Style)) + " of strength " +
                                   std::to_string(std::lround(gladiators::strength(other))) + ". The match of the styles is " + gladiators::advantage_text(hers.Advantage) +
                                   ". She has " + gladiators::percent_text(gladiators::win_chance(*own, other)) + " to win."});
            }
        }
        std::string others;
        if (const auto* rival = league.rival(*fighter)) {
            const auto& past = fighter->Past.at(rival->Id);
            others = "Her rival is " + rival->full_name() + ": " + std::to_string(past.Wins) + " won, " + std::to_string(past.Losses) + " lost. The crowd pays a quarter more to see them fight.";
        }
        if (const int pay = league.patron_pay(*fighter)) {
            others += (others.empty() ? "" : "\n") + std::string("Her patron ") + patrons::cPatrons::patron(fighter->Patron)->Name + " pays you " + gold_text(pay) + " gold a week.";
        }
        if (!others.empty()) v.parts.push_back({"Rival and patron", others});
    }
    add_wishes(*fighter);
    if (const std::string story = league.story(*fighter); !story.empty()) v.parts.push_back({"Her story", story});
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the player can do
// ---------------------------------------------------------------------------------------------------------------------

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
    refresh();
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
            refresh();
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
