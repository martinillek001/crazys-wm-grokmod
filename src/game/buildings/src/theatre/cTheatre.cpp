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

#include "theatre/cTheatre.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <sstream>
#include "IGame.h"
#include "cGold.h"
#include "cTariff.h"
#include "cRng.h"
#include "events.h"
#include "Establishment.h"
#include "character/sGirl.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace settings {
    extern const char* WORLD_ENCOUNTER_UNIQUE_STUDIO;
}

using namespace theatre;

namespace {
    std::string percent(double value) {
        return std::to_string(static_cast<int>(std::lround(value))) + "%";
    }

    std::function<bool(const sGirl&)> has_id(std::uint64_t id) {
        return [id](const sGirl& girl) { return girl.GetID() == id; };
    }

    std::string quoted(const sPlay& play) {
        return "\"" + play.Title + "\" (" + play.info().Name + ")";
    }
}

sTheatre::sTheatre() : cBuilding(BuildingType::THEATRE, "Theatre")
{
    m_FirstJob = JOB_EXECUTIVE;
    m_LastJob = JOB_ACTRESS;
    m_MatronJob = JOB_EXECUTIVE;
    m_MeetGirlData.Spawn = SpawnReason::STUDIO;
    m_MeetGirlData.Event = events::GIRL_MEET_STUDIO;
    m_MeetGirlData.UniqueChanceSetting = settings::WORLD_ENCOUNTER_UNIQUE_STUDIO;
    m_Fame = STARTING_FAME;
    // the player can choose the first play before the first week
    m_Offers = generate_offers(g_Dice);
}

sTheatre::~sTheatre() = default;

void sTheatre::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    message << "The Executive assigns " << target.FullName() << " to ";
    const sPlay* play = m_Current ? &*m_Current : (m_Next ? &*m_Next : nullptr);
    const int roles = play ? play->Roles : 4;
    const int crew = static_cast<int>(std::ceil(crew_need(roles, m_Seats) - 1e-6));
    auto set = [&](JOBS job, const char* text) {
        target.m_DayJob = target.m_NightJob = job;
        message << text;
    };
    if (num_girls_on_job(JOB_DIRECTOR, SHIFT_DAY) == 0 && target.intelligence() >= 40) {
        set(JOB_DIRECTOR, "direct the plays.");
    } else if (num_girls_on_job(JOB_LIGHTING, SHIFT_NIGHT) < crew && target.magic() >= 30) {
        set(JOB_LIGHTING, "light the stage.");
    } else if (num_girls_on_job(JOB_STAGEHAND, SHIFT_NIGHT) < crew) {
        set(JOB_STAGEHAND, "build and move the sets.");
    } else if (num_girls_on_job(JOB_HERALD, SHIFT_DAY) == 0 && target.charisma() >= 50) {
        set(JOB_HERALD, "cry the play in the streets.");
    } else {
        set(JOB_ACTRESS, "act in the plays.");
    }
}

std::string sTheatre::meet_no_luck() const {
    return g_Dice.select_text(
            {
                "You hold an audition, but the girls who come can neither sing nor stand still on a stage.",
                "The hopefuls at the stage door today are all married, all spoken for, or all terrible.",
                "A girl recites a whole monologue for you. Then she asks what a brothel keeper wants with a theatre, "
                "and leaves before you can answer.",
                "When the weather is bad, nobody comes to the auditions.",
                "Nobody at the stage door today is worth a second look."
            });
}

// ---- the hall ---------------------------------------------------------------------------------------------------

int sTheatre::expansion_cost() const {
    return g_Game->tariff().add_room_cost(EXPANSION_ROOMS) + EXPANSION_ROOMS * establishment::room_extra_cost(*this);
}

bool sTheatre::expand_hall() {
    if (!can_expand()) return false;
    if (!g_Game->gold().brothel_cost(expansion_cost())) return false;
    m_Seats = std::min(MAX_SEATS, m_Seats + SEATS_STEP);
    return true;
}

// ---- the repertoire ---------------------------------------------------------------------------------------------

void sTheatre::choose_offer(int index) {
    if (index < 0 || index >= static_cast<int>(m_Offers.size())) return;
    sPlay play = m_Offers[index];
    play.Cast.assign(play.Roles, 0);
    play.Understudy = 0;
    play.Rehearsed = 0;
    play.Weeks = 0;
    m_Next = std::move(play);
    m_Offers[index] = generate_play(m_Offers[index].Genre, g_Dice);
}

bool sTheatre::can_premiere() const {
    return m_Next && m_Next->Rehearsed >= PREMIERE_FROM && !m_Next->Cast.empty() && m_Next->Cast[0] != 0;
}

void sTheatre::premiere() {
    if (!m_Next) return;
    if (m_Current) {
        std::stringstream ss;
        ss << quoted(*m_Current) << " closed after " << m_Current->Weeks << " week" << (m_Current->Weeks == 1 ? "" : "s")
           << ": " << m_Current->TotalSpectators << " spectators, " << m_Current->TotalRevenue << " gold.";
        AddMessage(ss.str(), EVENT_SUMMARY);
    }
    m_Current = std::move(*m_Next);
    m_Next.reset();
    m_Current->Weeks = 0;
    m_Current->Spectators = m_Current->Revenue = 0;
    m_Current->TotalSpectators = m_Current->TotalRevenue = 0;
    m_Offers = generate_offers(g_Dice);
    AddMessage(quoted(*m_Current) + " opens this week, rehearsed to " + percent(m_Current->Rehearsed) + ".",
               EVENT_GOODNEWS);
}

std::vector<sGirl*> sTheatre::actresses() {
    std::vector<sGirl*> result;
    girls().apply([&](sGirl& girl) {
        if (!girl.is_dead() && (girl.m_DayJob == JOB_ACTRESS || girl.m_NightJob == JOB_ACTRESS)) {
            result.push_back(&girl);
        }
    });
    return result;
}

void sTheatre::auto_cast(sPlay& play) {
    play.Cast.resize(play.Roles, 0);
    std::vector<std::pair<double, sGirl*>> candidates;
    for (sGirl* girl : actresses()) {
        if (play.in_cast(girl->GetID())) continue;
        candidates.emplace_back(theatre_role_performance(*girl, play.Genre, true), girl);
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    std::size_t next = 0;
    for (int role = 0; role < play.Roles && next < candidates.size(); ++role) {
        if (play.Cast[role] == 0) play.Cast[role] = candidates[next++].second->GetID();
    }
    if (play.Understudy == 0 && next < candidates.size()) play.Understudy = candidates[next].second->GetID();
}

void sTheatre::drop_missing_girls() {
    std::set<std::uint64_t> here;
    girls().apply([&](const sGirl& girl) { if (!girl.is_dead()) here.insert(girl.GetID()); });
    for (sPlay* play : {current(), next()}) {
        if (!play) continue;
        for (auto id : std::vector<std::uint64_t>(play->Cast)) {
            if (id != 0 && here.count(id) == 0) play->remove_girl(id);
        }
        if (play->Understudy != 0 && here.count(play->Understudy) == 0) play->Understudy = 0;
    }
}

// ---- the week ---------------------------------------------------------------------------------------------------

void sTheatre::OnBeginWeek() {
    drop_missing_girls();
    if (m_Next && m_Next->Rehearsed >= 100) {
        premiere();
    }
    if (static_cast<int>(m_Offers.size()) != NUM_GENRES) {
        m_Offers = generate_offers(g_Dice);
    }
    m_HeraldPerformance = -1;
    m_LastWeek = sWeekReport{};
}

void sTheatre::record_director(const sGirl& director, double performance) {
    m_DirectorPerformance = std::max(m_DirectorPerformance, performance);
    m_DirectorTempo = director_tempo(director, performance);
    m_DirectorBonus = director_bonus(director, performance);
}

void sTheatre::record_herald(double performance) {
    m_HeraldPerformance = std::max(m_HeraldPerformance, performance);
}

void sTheatre::record_rehearsal(const sGirl& actress) {
    m_Rehearsed[actress.GetID()] = learning(actress);
}

void sTheatre::record_role(const sGirl& actress, double performance) {
    m_Played[actress.GetID()] = performance;
}

void sTheatre::OnEndShift(bool is_night) {
    if (is_night) {
        end_night();
    } else {
        end_day();
    }
    m_DirectorPerformance = -1;
    m_DirectorTempo = 0;
    m_DirectorBonus = 0;
    m_LightPoints = 0;
    m_SetPoints = 0;
    m_Rehearsed.clear();
    m_Played.clear();
}

void sTheatre::end_day() {
    if (!m_Next) {
        if (!m_Current) {
            AddMessage("Nothing is played or rehearsed at the theatre. Choose a play in the repertoire.", EVENT_WARNING);
        }
        return;
    }
    sPlay& play = *m_Next;
    std::stringstream ss;
    if (m_DirectorPerformance < 0) {
        ss << "There was no director, so nobody rehearsed " << quoted(play) << ".";
        AddMessage(ss.str(), EVENT_WARNING);
        return;
    }

    double sum = 0;
    int missing = 0;
    for (int role = 0; role < play.Roles; ++role) {
        auto id = role < static_cast<int>(play.Cast.size()) ? play.Cast[role] : 0;
        auto found = id ? m_Rehearsed.find(id) : m_Rehearsed.end();
        if (found != m_Rehearsed.end()) {
            sum += found->second;
        } else {
            ++missing;
        }
    }
    const double cast_learning = play.Roles > 0 ? sum / play.Roles : 0;
    const double gain = rehearsal_gain(play, cast_learning, m_DirectorTempo);
    play.Rehearsed = std::min(100.0, play.Rehearsed + gain);
    m_LastWeek.Rehearsal = gain;

    ss << "The rehearsals of " << quoted(play) << " went on: +" << percent(gain) << ", " << percent(play.Rehearsed)
       << " of the play is learned.";
    if (missing > 0) {
        ss << " " << missing << " of its " << play.Roles << " roles had nobody at the rehearsals.";
    }
    if (play.Rehearsed >= 100) {
        ss << " It opens next week.";
    } else if (play.Rehearsed >= PREMIERE_FROM) {
        ss << " It could open now.";
    }
    AddMessage(ss.str(), missing > 0 ? EVENT_WARNING : EVENT_SUMMARY);
}

void sTheatre::end_night() {
    const int upkeep = SEAT_UPKEEP * m_Seats;
    m_Finance.theatre_cost(upkeep);
    m_LastWeek.Upkeep = upkeep;
    if (!m_Current) return;

    sPlay& play = *m_Current;
    play.Cast.resize(play.Roles, 0);

    // who played: an actress who did not play is replaced by the understudy, once
    std::vector<double> quality(play.Roles, 0.0);
    std::vector<std::uint64_t> performers;
    bool understudy_free = play.Understudy != 0 && play.role_of(play.Understudy) < 0 &&
                           m_Played.count(play.Understudy) > 0;
    for (int role = 0; role < play.Roles; ++role) {
        std::uint64_t id = play.Cast[role];
        if (id == 0 || m_Played.count(id) == 0) {
            if (!understudy_free) continue;
            id = play.Understudy;
            understudy_free = false;
        }
        const sGirl* girl = girls().get_first_girl(has_id(id));
        quality[role] = role_quality(m_Played[id], girl && girl->is_unpaid(), m_DirectorPerformance);
        performers.push_back(id);
    }

    std::stringstream ss;
    if (quality[0] <= 0) {
        ss << "The lead of " << quoted(play) << " did not play and there was nobody to step in: the theatre "
              "stayed dark this week.";
        AddMessage(ss.str(), EVENT_WARNING);
        return;
    }

    double fame = 0;
    for (auto id : performers) {
        if (const sGirl* girl = girls().get_first_girl(has_id(id))) fame += girl->fame();
    }

    sShowInput in;
    in.Genre = play.Genre;
    in.Roles = play.Roles;
    in.Effects = play.Effects;
    in.RoleQuality = quality;
    in.LightPoints = m_LightPoints;
    in.SetPoints = m_SetPoints;
    in.Rehearsed = play.Rehearsed;
    in.DirectorBonus = m_DirectorBonus;
    in.CastFame = performers.empty() ? 0 : fame / performers.size();
    in.TheatreFame = m_Fame;
    in.HeraldPerformance = m_HeraldPerformance;
    in.Seats = m_Seats;
    in.Weeks = play.Weeks;
    const sShowResult show = evaluate_show(in);

    m_Finance.theatre_income(show.Revenue);
    const int licence = play.info().Licence;
    if (licence > 0) m_Finance.theatre_cost(licence);
    m_LastWeek.Played = true;
    m_LastWeek.Show = show;
    m_LastWeek.Licence = licence;

    const bool premiere_week = play.Weeks == 0;
    play.Weeks += 1;
    play.Spectators = show.Spectators;
    play.Revenue = show.Revenue;
    play.TotalSpectators += show.Spectators;
    play.TotalRevenue += show.Revenue;
    if (!premiere_week) play.Rehearsed = std::min(100.0, play.Rehearsed + POLISH_PER_WEEK);

    // the fame of the theatre (counted up to 100) and of the actresses
    int fame_change = 0;
    if (show.Spectators >= 0.95 * show.Capacity) fame_change += FULL_HOUSE_FAME;
    else if (show.Spectators < 0.5 * show.Capacity) fame_change += EMPTY_HOUSE_FAME;
    if (premiere_week && show.Spectators >= 0.9 * show.Capacity) fame_change += PREMIERE_FAME;
    if (fame_change > 0) m_Fame = static_cast<unsigned char>(std::min(100, m_Fame + fame_change));
    else if (fame_change < 0) change_fame(fame_change);
    for (std::size_t i = 0; i < performers.size(); ++i) {
        sGirl* girl = girls().get_first_girl(has_id(performers[i]));
        if (!girl) continue;
        const double chance = 100.0 * show.Spectators / SPECTATORS_PER_FAME * (play.Cast[0] == performers[i] ? 2 : 1);
        if (g_Dice.percent(chance)) girl->fame(1);
    }

    ss << quoted(play) << (premiere_week ? " opened" : " played its week " + std::to_string(play.Weeks)) << ": "
       << show.Spectators << " of " << show.Capacity << " seats sold";
    ss.precision(1);
    ss << std::fixed << " at " << show.Ticket << " gold, " << show.Revenue << " gold in all.";
    ss.precision(0);
    ss << " The show had a strength of " << show.Strength << " against the " << play.info().Threshold
       << " its audience asks for.";
    if (licence > 0) ss << " The licence from the city hall cost " << licence << " gold.";
    if (show.Demand < show.Capacity * 0.5) ss << " The town is losing interest in it.";
    AddMessage(ss.str(), EVENT_SUMMARY);
}

// ---- the save ---------------------------------------------------------------------------------------------------

void sTheatre::save_xml(tinyxml2::XMLElement& root) const {
    cBuilding::save_xml(root);
    auto& stage = PushNewElement(root, "Stage");
    stage.SetAttribute("Seats", m_Seats);
    if (m_Current) m_Current->save(PushNewElement(stage, "Current"));
    if (m_Next) m_Next->save(PushNewElement(stage, "Next"));
    auto& offers = PushNewElement(stage, "Offers");
    for (const auto& offer : m_Offers) offer.save(PushNewElement(offers, "Play"));
}

void sTheatre::load_xml(const tinyxml2::XMLElement& root) {
    cBuilding::load_xml(root);
    m_Current.reset();
    m_Next.reset();
    m_Offers.clear();
    m_Seats = START_SEATS;
    if (const auto* stage = root.FirstChildElement("Stage")) {
        m_Seats = std::max(START_SEATS, std::min(MAX_SEATS, stage->IntAttribute("Seats", START_SEATS)));
        if (const auto* el = stage->FirstChildElement("Current")) m_Current = sPlay::load(*el);
        if (const auto* el = stage->FirstChildElement("Next")) m_Next = sPlay::load(*el);
        if (const auto* offers = stage->FirstChildElement("Offers")) {
            for (const auto& el : IterateChildElements(*offers, "Play")) m_Offers.push_back(sPlay::load(el));
        }
    }
    // a theatre that was a film studio (save format 10) has no plays yet
    if (static_cast<int>(m_Offers.size()) != NUM_GENRES) m_Offers = generate_offers(g_Dice);
}
