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
#include <iterator>
#include <set>
#include <sstream>
#include "IGame.h"
#include "cGold.h"
#include "cTariff.h"
#include "cRng.h"
#include "events.h"
#include "Establishment.h"
#include "Factions.h"
#include "Gladiators.h"
#include "HeroPlay.h"
#include "WinnersEvening.h"
#include "League.h"
#include "TownEvents.h"
#include "CLog.h"
#include "character/sGirl.h"
#include "character/willingness.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "buildings/cBuildingManager.h"
#include "images/ids.h"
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

    std::string tenths_text(int tenths) {
        return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    }

    std::string quoted(const sPlay& play) {
        return "\"" + play.Title + "\" (" + play.kind() + ")";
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

bool sTheatre::may_choose(int index) const {
    if (index < 0 || index >= static_cast<int>(m_Offers.size())) return false;
    return !needs_licence(m_Offers[index]) || licence_available();
}

bool sTheatre::choose_offer(int index, bool guest) {
    if (!may_choose(index)) return false;
    const bool heroic = m_Offers[index].heroic();
    if (heroic && !heroplay::girl_of(m_Offers[index])) {
        if (!g_Game->gold().afford(heroplay::STORY_PRICE)) return false;
        g_Game->gold().misc_debit(heroplay::STORY_PRICE);
    }
    if (needs_licence(m_Offers[index]) && !m_Licensed) {
        m_Licensed = true;
        AddMessage("The city hall grants the theatre a licence for sex on the stage: " +
                   std::to_string(m_Offers[index].info().Licence) + " gold each week such a play is played.",
                   EVENT_SUMMARY);
    }
    sPlay play = m_Offers[index];
    play.Cast.assign(play.Roles, 0);
    play.Understudy = 0;
    play.Rehearsed = 0;
    play.Costumes = 0;
    play.Weeks = 0;
    play.Guest = heroic && guest;
    m_Next = std::move(play);
    if (heroic) {
        m_HeroicWeek = static_cast<int>(g_Game->get_weeks_played());
        m_Offers.erase(m_Offers.begin() + index);
        return true;
    }
    m_Offers[index] = generate_play(m_Offers[index].Genre, g_Dice);
    return true;
}

bool sTheatre::can_premiere() const {
    return m_Next && m_Next->Rehearsed >= PREMIERE_FROM && !m_Next->Cast.empty() && m_Next->Cast[0] != 0 &&
           may_play(*m_Next);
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
    // new plays on offer; the one about a champion stays
    std::vector<sPlay> offers = generate_offers(g_Dice);
    std::copy_if(m_Offers.begin(), m_Offers.end(), std::back_inserter(offers), [](const sPlay& play) { return play.heroic(); });
    m_Offers = std::move(offers);
    update_heroic_offer();
    AddMessage(quoted(*m_Current) + " opens this week, rehearsed to " + percent(m_Current->Rehearsed) + ".",
               EVENT_GOODNEWS);
    call_guest();
}

void sTheatre::update_heroic_offer() {
    const auto hero = heroplay::hero();
    const int week = static_cast<int>(g_Game->get_weeks_played());
    const bool wanted = hero && (m_HeroicWeek < 0 || week - m_HeroicWeek >= heroplay::EVERY);
    const auto offer = std::find_if(m_Offers.begin(), m_Offers.end(), [](const sPlay& play) { return play.heroic(); });
    if (offer != m_Offers.end()) {
        if (wanted && offer->About == hero->Name && offer->AboutGirl == hero->Girl) return;
        m_Offers.erase(offer);
    }
    if (!wanted) return;
    m_Offers.push_back(heroplay::play(*hero, g_Dice));
    AddMessage("The poets of the town write of " + hero->Name + ", who won the big tournament of the arena. Their play \"" + m_Offers.back().Title +
               "\" is among those on offer, and your theatre can rehearse one like it once a year.", EVENT_GOODNEWS);
}

void sTheatre::call_guest() {
    if (!m_Current || !m_Current->Guest || g_Game->league().cup_week()) return;
    sGirl* girl = heroplay::girl_of(*m_Current);
    if (girl && evening::tonight(*girl)) return;    // next week
    m_Current->Guest = false;
    if (!girl) return;
    girl->m_Gladiator.StageWeek = static_cast<int>(g_Game->get_weeks_played());
    AddMessage(girl->FullName() + " plays herself this week, so she does not fight in the arena.", EVENT_GOODNEWS);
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

sShowResult sTheatre::estimate(const sPlay& play) {
    // the performance of a shift is a whole number (cGirlShift::performance), as the jobs report it
    auto& jobs = g_Game->job_manager();
    const auto performance_of = [&](JOBS job, const sGirl& girl) {
        return std::max(0, static_cast<int>(jobs.get_job(job)->GetPerformance(girl, true)));
    };
    double director = -1, bonus = 0, herald = -1, light = 0, sets = 0;
    girls().apply([&](sGirl& girl) {
        if (girl.is_dead()) return;
        if (girl.m_NightJob == JOB_DIRECTOR && performance_of(JOB_DIRECTOR, girl) > director) {
            director = performance_of(JOB_DIRECTOR, girl);
            bonus = director_bonus(girl, director);
        }
        if (girl.m_DayJob == JOB_HERALD) herald = std::max<double>(herald, performance_of(JOB_HERALD, girl));
        if (girl.m_NightJob == JOB_LIGHTING) light += performance_of(JOB_LIGHTING, girl) / 100.0;
        if (girl.m_NightJob == JOB_STAGEHAND) sets += performance_of(JOB_STAGEHAND, girl) / 100.0;
    });

    std::vector<std::pair<double, sGirl*>> cast;
    for (sGirl* girl : actresses()) {
        cast.emplace_back(std::max(0, static_cast<int>(theatre_role_performance(*girl, play.Genre, true))), girl);
    }
    std::sort(cast.begin(), cast.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    sShowInput in;
    in.Genre = play.Genre;
    in.Roles = play.Roles;
    in.Effects = play.Effects;
    in.RoleQuality.assign(play.Roles, 0.0);
    double fame = 0;
    const int playing = std::min(play.Roles, static_cast<int>(cast.size()));
    for (int role = 0; role < playing; ++role) {
        in.RoleQuality[role] = role_quality(cast[role].first, cast[role].second->is_unpaid(), director);
        fame += cast[role].second->fame();
    }
    in.LightPoints = light;
    in.SetPoints = sets;
    in.Rehearsed = 100;
    in.DirectorBonus = bonus;
    in.CastFame = playing > 0 ? fame / playing : 0;
    in.TheatreFame = m_Fame;
    in.HeraldPerformance = herald;
    in.Seats = m_Seats;
    in.Costumes = double(play.Costumes) / std::max(1, play.Roles);
    in.Attraction = play.heroic() ? heroplay::INTEREST : 0;
    for (int role = 0; role < playing; ++role) if (heroplay::conjures(*cast[role].second)) in.LightPoints += heroplay::CONJURED;
    return evaluate_show(in);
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

// ---- censorship ---------------------------------------------------------------------------------------------------

namespace {
    int city_hall() {
        return g_Game ? g_Game->factions().standing(factions::EFaction::CITY_HALL) : 0;
    }
}

bool sTheatre::licence_available() const {
    return m_Licensed || city_hall() >= LICENCE_FROM;
}

void sTheatre::update_licence() {
    const bool needed = (m_Current && needs_licence(*m_Current)) || (m_Next && needs_licence(*m_Next));
    if (!needed) {
        m_Licensed = false;
        return;
    }
    const int standing = city_hall();
    if (m_Licensed && standing <= LICENCE_WITHDRAWN_AT) {
        m_Licensed = false;
        AddMessage("The city hall has turned against you and withdraws the licence for sex on the stage. Such a play "
                   "is not played until it grants the licence again (from a standing of " +
                   std::to_string(LICENCE_FROM) + "; now " + std::to_string(standing) + ").", EVENT_WARNING);
    } else if (!m_Licensed && standing >= LICENCE_FROM) {
        m_Licensed = true;
        AddMessage("The city hall grants the theatre the licence for sex on the stage again.", EVENT_GOODNEWS);
    }
}

void sTheatre::OnBeginWeek() {
    drop_missing_girls();
    update_licence();
    if (m_Next && m_Next->Rehearsed >= 100) {
        if (may_play(*m_Next)) {
            premiere();
        } else {
            AddMessage(quoted(*m_Next) + " is learned, but it cannot open without the licence of the city hall.",
                       EVENT_WARNING);
        }
    }
    if (m_Offers.size() < NUM_GENRES) m_Offers = generate_offers(g_Dice);
    update_heroic_offer();
    call_guest();
    m_HeraldPerformance = -1;
    m_LastWeek = sWeekReport{};
    // a question of last week that nobody answered is gone
    m_Patrons.clear_question();
}

void sTheatre::record_director(const sGirl& director, double performance) {
    m_DirectorPerformance = std::max(m_DirectorPerformance, performance);
    m_DirectorTempo = director_tempo(director, performance);
    m_DirectorBonus = director_bonus(director, performance);
}

void sTheatre::record_herald(double performance) {
    m_HeraldPerformance = std::max(m_HeraldPerformance, performance);
}

void sTheatre::record_light(const sGirl& girl, double points) {
    m_LightPoints += points;
    m_LightGirls.push_back(girl.GetID());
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
    m_LightGirls.clear();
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
    const int upkeep = hall_upkeep(m_Seats);
    m_Finance.theatre_cost(upkeep);
    m_LastWeek.Upkeep = upkeep;
    if (!m_Current) {
        patrons_week(false, {}, 0);
        return;
    }
    if (!may_play(*m_Current)) {
        AddMessage(quoted(*m_Current) + " was not played: the city hall has withdrawn the licence for sex on the "
                   "stage. Rehearse another play, or win the city hall back.", EVENT_WARNING);
        m_LastWeek.Suspended = true;
        patrons_week(false, {}, 0);
        return;
    }

    sPlay& play = *m_Current;
    play.Cast.resize(play.Roles, 0);

    // who played: an actress who did not play is replaced by the understudy, once
    std::vector<double> quality(play.Roles, 0.0);
    std::vector<std::uint64_t> performers;
    std::vector<std::uint64_t> role_players(play.Roles, 0);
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
        role_players[role] = id;
    }

    std::stringstream ss;
    if (quality[0] <= 0) {
        ss << "The lead of " << quoted(play) << " did not play and there was nobody to step in: the theatre "
              "stayed dark this week.";
        AddMessage(ss.str(), EVENT_WARNING);
        patrons_week(false, {}, 0);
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
    in.Review = play.Review;
    in.Costumes = double(play.Costumes) / play.Roles;
    sGirl* hero = heroplay::girl_of(play);
    const bool guest = hero && gladiators::on_stage(*hero);
    in.Attraction = (play.heroic() ? heroplay::INTEREST : 0) + (guest ? heroplay::GUEST : 0);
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
    const double fullness = fame_fullness(show.Spectators, show.Capacity);
    if (fullness >= 0.95) fame_change += FULL_HOUSE_FAME;
    else if (fullness < EMPTY_HOUSE) fame_change += EMPTY_HOUSE_FAME;
    if (premiere_week && fullness >= 0.9) fame_change += PREMIERE_FAME;
    if (premiere_week && play.heroic()) fame_change += heroplay::THEATRE_FAME;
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
    if (hero) {
        hero->fame(guest ? heroplay::GUEST_FAME : 1);
        ss << " The town talks of " << hero->FullName() << (guest ? ", who played herself." : ", and her fights draw more people.");
    }
    if (licence > 0) ss << " The licence from the city hall cost " << licence << " gold.";
    if (show.Demand < show.Capacity * 0.5) ss << " The town is losing interest in it.";
    // censorship: the church minds nudity and sex on the stage
    const int church = play.info().ChurchTenths;
    if (church > 0 && g_Game) {
        g_Game->factions().change_tenths(factions::EFaction::CHURCH, -church,
                                         play.info().Intensity >= 4 ? "sex on the stage" : "nudity on the stage");
        ss << " The church preaches against it.";
    }
    // the road to the nobility: a good cast is talked about at court, with or without a patron
    int noble = nobility_tenths(establishment::grade_of(2 * show.Quality), fullness < 0.5, play.info());
    // a play with a costume for every role is a feast for the eyes
    if (play.Costumes >= play.Roles) noble += noble * COSTUME_NOBILITY / 100;
    if (noble > 0 && g_Game) {
        m_LastWeek.Nobility += g_Game->factions().change_tenths(factions::EFaction::NOBILITY, noble,
                                                                "the plays of your theatre");
        ss << (play.Costumes >= play.Roles ? " The court talks of its cast and its costumes." : " The court talks of its cast.");
    }
    AddMessage(ss.str(), EVENT_SUMMARY);

    m_LastWeek.Premiere = premiere_week;
    m_LastWeek.Heroic = play.heroic();
    m_LastWeek.Guest = guest;
    m_LastWeek.Church = church;
    m_LastWeek.Cast = role_players;
    m_LastWeek.Lights = m_LightGirls;

    audience_gifts(role_players, show.Revenue);
    patrons_week(true, role_players, show.Quality);
    week_incident();
}

// ---- the patrons and the gifts of the audience ------------------------------------------------------------------

namespace {
    namespace tp = theatre::patrons;

    /// the patrons say that they tire of the play from this rating of its run on
    constexpr int STALE_NOTICE = -10;

    int current_week() { return g_Game ? static_cast<int>(g_Game->get_weeks_played()) : 0; }

    const char* He(const tp::sPatron& p) { return p.Female ? "She" : "He"; }
    const char* he(const tp::sPatron& p) { return p.Female ? "she" : "he"; }
    const char* him(const tp::sPatron& p) { return p.Female ? "her" : "him"; }

    const tp::sPatron* patron_at(int index) {
        const auto& list = tp::all();
        return index >= 0 && index < static_cast<int>(list.size()) ? &list[index] : nullptr;
    }

    const char* verdict(int rating) {
        if (rating >= 30) return "loved it";
        if (rating >= 10) return "liked it";
        if (rating > -10) return "found it so-so";
        if (rating > -30) return "did not like it";
        return "hated it";
    }

    /// All theatres of the player.
    std::vector<sTheatre*> player_theatres() {
        std::vector<sTheatre*> result;
        if (!g_Game) return result;
        auto& buildings = g_Game->buildings();
        for (int i = 0; i < buildings.num_buildings(); ++i) {
            if (auto* theatre = dynamic_cast<sTheatre*>(&buildings.get_building(i))) result.push_back(theatre);
        }
        return result;
    }

    sTheatre* theatre_with_question() {
        for (sTheatre* theatre : player_theatres()) {
            if (theatre->patrons().question().Kind != tp::EQuestion::NONE) return theatre;
        }
        return nullptr;
    }
}

sGirl* sTheatre::protegee_of(const tp::sPatron& patron) {
    if (!m_Current) return nullptr;
    for (std::uint64_t id : m_Current->Cast) {
        if (id == 0) continue;
        sGirl* girl = girls().get_first_girl(has_id(id));
        if (girl && !girl->is_dead() && girl->m_FetishTypes.count(patron.Likes)) return girl;
    }
    return nullptr;
}

void sTheatre::audience_gifts(const std::vector<std::uint64_t>& cast, int revenue) {
    std::vector<std::pair<sGirl*, double>> gifts;
    double total = 0;
    for (std::size_t role = 0; role < cast.size(); ++role) {
        if (cast[role] == 0) continue;
        sGirl* girl = girls().get_first_girl(has_id(cast[role]));
        if (!girl) continue;
        const double share = tp::audience_share(role == 0, girl->fame());
        if (share <= 0) continue;
        gifts.emplace_back(girl, share);
        total += share;
    }
    const double scale = total > tp::MAX_GIFTS ? tp::MAX_GIFTS / total : 1.0;
    int theatre_part = 0;
    for (auto& gift : gifts) {
        const int amount = static_cast<int>(std::lround(revenue * gift.second * scale));
        if (amount <= 0) continue;
        const int house = static_cast<int>(std::lround(amount * tp::THEATRE_SHARE));
        gift.first->m_Money += amount - house;
        theatre_part += house;
        std::stringstream ss;
        ss << "The audience showered ${name} with flowers and gifts worth " << amount << " gold. She keeps "
           << amount - house << "; the theatre takes " << house << ".";
        gift.first->AddMessage(ss.str(), EImageBaseType::PROFILE, EVENT_SUMMARY);
    }
    if (theatre_part > 0) m_Finance.theatre_income(theatre_part);
    m_LastWeek.AudienceGifts = theatre_part;
}

void sTheatre::patrons_week(bool played, const std::vector<std::uint64_t>& cast, double cast_quality) {
    const int week = current_week();
    std::stringstream ss;
    std::vector<int> leaving;
    int content = 0;
    int gifts = 0;

    std::vector<std::set<Fetishs>> types;
    for (std::uint64_t id : cast) {
        const sGirl* girl = id ? girls().get_first_girl(has_id(id)) : nullptr;
        types.push_back(girl ? girl->m_FetishTypes : std::set<Fetishs>{});
    }
    // the grade of the cast: the role quality is half the performance
    const int grade = establishment::grade_of(2 * cast_quality);

    for (auto& member : std::vector<tp::sMember>(m_Patrons.members())) {
        const tp::sPatron* p = patron_at(member.Patron);
        tp::sMember* m = m_Patrons.member(member.Patron);
        if (!p || !m) continue;
        if (played) {
            m->LastRating = tp::rate(*p, m_Current->Genre, grade, types, g_Dice.closed_uniform(-tp::MOOD, tp::MOOD),
                                     m_Current->Weeks - 1);
            m->Attitude = tp::next_attitude(m->Attitude, m->LastRating);
        } else {
            m->LastRating = tp::DARK_WEEK;
            m->Attitude = std::max(tp::MIN_ATTITUDE, m->Attitude + tp::DARK_WEEK);
        }
        if (m->Attitude < tp::LEAVES_BELOW) {
            leaving.push_back(m->Patron);
            continue;
        }
        m->LastGift = played ? tp::weekly_gift(*p, m->Attitude) : 0;
        gifts += m->LastGift;
        if (m->Attitude >= tp::CONTENT_FROM) ++content;

        if (!ss.str().empty()) ss << " ";
        ss << p->Name;
        if (played) ss << " " << verdict(m->LastRating) << " (" << (m->LastRating >= 0 ? "+" : "") << m->LastRating
                       << ")";
        else ss << " came to a dark theatre";
        ss << " and is " << tp::mood_text(m->Attitude) << " (" << m->Attitude << ")";
        if (m->LastGift > 0) ss << "; " << he(*p) << " gave " << m->LastGift << " gold";
        ss << ".";
    }

    if (gifts > 0) m_Finance.theatre_income(gifts);
    m_LastWeek.PatronGifts = gifts;
    if (played && !ss.str().empty() && tp::stale_points(m_Current->Genre, m_Current->Weeks - 1) <= STALE_NOTICE) {
        ss << " They have seen " << quoted(*m_Current) << " " << m_Current->Weeks
           << " weeks now, and it bores them more each week.";
    }
    if (!ss.str().empty()) AddMessage("The patrons of the theatre: " + ss.str(), EVENT_SUMMARY);

    for (int index : leaving) {
        const tp::sPatron* p = patron_at(index);
        m_Patrons.leave(index);
        if (!p) continue;
        std::stringstream left;
        left << p->Name << " has had enough of the theatre: " << he(*p) << " no longer supports it.";
        AddMessage(left.str(), EVENT_WARNING);
    }
    if (content > 0 && g_Game) {
        m_LastWeek.Nobility += 10 * g_Game->factions().change(factions::EFaction::NOBILITY,
                content * tp::CONTENT_NOBILITY, "the patrons of the theatre speak well of it at court");
    }
    if (m_LastWeek.Nobility > 0) {
        AddMessage("Your theatre won you " + tenths_text(m_LastWeek.Nobility) + " points with the nobility this week. Its standing with you is now " +
                   factions::standing_text(g_Game->factions().standing(factions::EFaction::NOBILITY)) + ".",
                   EVENT_SUMMARY);
    }
    maybe_ask(played);
}

void sTheatre::maybe_ask(bool played) {
    if (!played || !m_Current || m_Patrons.question().Kind != tp::EQuestion::NONE) return;
    const int week = current_week();

    // a new patron, who saw the play
    if (m_Patrons.may_offer(m_Fame, week) && g_Dice.percent(tp::OFFER_CHANCE)) {
        const int patron = m_Patrons.candidate(m_Current->Genre, week, g_Dice.closed_uniform(0, 999));
        if (patron >= 0) {
            m_Patrons.last_offer(week);
            m_Patrons.ask({tp::EQuestion::OFFER, patron, 0});
            if (g_Game) g_Game->PushEvent(events::THEATRE_PATRON);
            return;
        }
    }

    // a patron who wants to spend an evening with his protégée
    for (const auto& member : m_Patrons.members()) {
        const tp::sPatron* p = patron_at(member.Patron);
        if (!p || member.Attitude < tp::EVENING_FROM || week - member.LastEvening < tp::EVENING_EVERY_WEEKS) continue;
        sGirl* girl = protegee_of(*p);
        if (!girl || !g_Dice.percent(tp::EVENING_CHANCE)) continue;
        m_Patrons.member(member.Patron)->LastEvening = week;
        m_Patrons.ask({tp::EQuestion::EVENING, member.Patron, girl->GetID()});
        if (g_Game) g_Game->PushEvent(events::THEATRE_PATRON);
        return;
    }
}

std::string sTheatre::question_text() const {
    const auto& q = m_Patrons.question();
    const tp::sPatron* p = patron_at(q.Patron);
    if (!p) return {};
    std::stringstream ss;
    if (q.Kind == tp::EQuestion::OFFER) {
        ss << p->Intro << "\n\n" << p->Name << ", " << p->Description << ", " << tp::taste_text(*p) << ". "
           << He(*p) << " would give the theatre up to " << p->Budget << " gold a week, the more the better "
           << he(*p) << " likes the plays.";
    } else if (q.Kind == tp::EQuestion::EVENING) {
        const sGirl* girl = girls().get_first_girl(has_id(q.Girl));
        const std::string name = girl ? girl->FullName() : "your actress";
        ss << p->Name << " has not missed a single performance of " << name << ". " << He(*p) << " asks for "
           << tp::evening_text(*p) << ", with " << name << ", and promises a generous gift.";
    }
    return ss.str();
}

std::string sTheatre::yes_text() const {
    switch (m_Patrons.question().Kind) {
        case tp::EQuestion::OFFER: return "Welcome the patron";
        case tp::EQuestion::EVENING: return "Send her";
        default: return {};
    }
}

std::string sTheatre::no_text() const {
    switch (m_Patrons.question().Kind) {
        case tp::EQuestion::OFFER: return "Decline politely";
        case tp::EQuestion::EVENING: return "Decline";
        default: return {};
    }
}

std::string sTheatre::answer(bool yes) {
    const tp::sQuestion q = m_Patrons.question();
    m_Patrons.clear_question();
    const tp::sPatron* p = patron_at(q.Patron);
    if (!p) return {};
    const int week = current_week();
    std::stringstream ss;

    if (q.Kind == tp::EQuestion::OFFER) {
        if (yes) {
            m_Patrons.join(q.Patron, week);
            ss << p->Name << " becomes a patron of " << name() << ". " << He(*p) << " will give more the better "
               << he(*p) << " likes the plays, and leave if " << he(*p) << " is disappointed for long.";
        } else {
            m_Patrons.refuse(q.Patron, week);
            ss << p->Name << " takes the refusal coolly. Do not expect " << him(*p) << " back for half a year.";
        }
        return ss.str();
    }

    if (q.Kind != tp::EQuestion::EVENING) return {};
    tp::sMember* member = m_Patrons.member(q.Patron);
    sGirl* girl = girls().get_first_girl(has_id(q.Girl));
    if (!member) return {};
    if (!yes || !girl) {
        member->Attitude = std::max(tp::MIN_ATTITUDE, member->Attitude + tp::EVENING_REFUSED);
        ss << p->Name << " is offended that you refused " << him(*p) << ".";
        return ss.str();
    }

    willingness::sDemand demand;
    demand.Level = tp::evening_level(*p);
    const auto result = willingness::evaluate(*girl, demand);
    const bool forced = willingness::is_forced(*girl);
    if (!forced && g_Dice.percent(result.Chance)) {
        member->Attitude = std::max(tp::MIN_ATTITUDE, member->Attitude + tp::EVENING_REFUSED);
        ss << girl->FullName() << " refuses to go. " << p->Name << " is offended.";
        girl->AddMessage("${name} refused to spend the evening with " + p->Name + ", a patron of the theatre.",
                         EImageBaseType::REFUSE, EVENT_NOWORK);
        return ss.str();
    }
    if (forced) willingness::apply_forced_cost(*girl, result);

    const int gift = p->Budget * tp::EVENING_GIFT_WEEKS;
    const int house = static_cast<int>(std::lround(gift * tp::THEATRE_SHARE));
    girl->m_Money += gift - house;
    if (house > 0 && g_Game) g_Game->gold().misc_credit(house);
    girl->fame(tp::EVENING_FAME);
    if (demand.Level <= 1) girl->happiness(tp::EVENING_HAPPINESS);
    member->Attitude = std::min(tp::MAX_ATTITUDE, member->Attitude + tp::EVENING_THANKS);
    ss << girl->FullName() << " spends " << tp::evening_text(*p) << " with " << p->Name << ". " << He(*p)
       << " is delighted and gives " << gift << " gold: " << gift - house << " for her, " << house
       << " for the theatre. The town talks about her.";
    girl->AddMessage("${name} spent " + std::string(tp::evening_text(*p)) + " with " + p->Name +
                     ", a patron of the theatre, and came back with a gift of " + std::to_string(gift - house) +
                     " gold.", EImageBaseType::PROFILE, EVENT_SUMMARY);
    return ss.str();
}

namespace theatre {
namespace patrons {
    std::string script_question_text() {
        sTheatre* theatre = theatre_with_question();
        return theatre ? theatre->question_text() : std::string{};
    }
    std::string script_yes_text() {
        sTheatre* theatre = theatre_with_question();
        return theatre ? theatre->yes_text() : std::string{};
    }
    std::string script_no_text() {
        sTheatre* theatre = theatre_with_question();
        return theatre ? theatre->no_text() : std::string{};
    }
    std::string script_answer(bool yes) {
        sTheatre* theatre = theatre_with_question();
        return theatre ? theatre->answer(yes) : std::string{};
    }
}
}

// ---- the incidents ----------------------------------------------------------------------------------------------

namespace {
    namespace ti = theatre::incidents;

    /// the options of the incidents, by code
    enum EOption : int {
        OPT_HONEST = 0, OPT_DINNER, OPT_BRIBE,              // the critic
        OPT_TAME, OPT_STOP,                                 // the crystals
        OPT_SELL, OPT_HER_CHOICE, OPT_NOT_FOR_SALE,         // the admirer
        OPT_GIVE_LEAD, OPT_KEEP_CAST, OPT_PROMISE_LEAD,     // the jealousy
    };

    sTheatre* theatre_with_incident() {
        for (sTheatre* theatre : player_theatres()) {
            if (theatre->incident().Kind != ti::EIncident::NONE) return theatre;
        }
        return nullptr;
    }

    /// Pays what the theatre owes the audience: from the gold, into debt if there is not enough.
    void pay(int gold) {
        if (gold <= 0 || !g_Game) return;
        if (!g_Game->gold().misc_debit(gold)) g_Game->gold().fines(gold);
    }

    /// Whether she agrees to do something of this intensity; a slave who must obey goes at the cost of forcing her.
    bool agrees(sGirl& girl, int level) {
        willingness::sDemand demand;
        demand.Level = level;
        const auto result = willingness::evaluate(girl, demand);
        if (willingness::is_forced(girl)) {
            willingness::apply_forced_cost(girl, result);
            return true;
        }
        return !g_Dice.percent(result.Chance);
    }

    const char* review_text(int verdict) {
        switch (verdict) {
            case 2:  return " The gazette calls it the event of the season: the town will want to see it.";
            case 1:  return " The gazette finds it pleasant enough. The review changes nothing.";
            default: return " The gazette tears it apart: fewer will come to see it.";
        }
    }
}

bool sTheatre::incident_fits(ti::EIncident incident) const {
    if (!m_LastWeek.Played || !m_Current || m_LastWeek.Cast.empty()) return false;
    const auto girl_of = [this](std::uint64_t id) -> const sGirl* {
        return id ? girls().get_first_girl(has_id(id)) : nullptr;
    };
    const sGirl* lead = girl_of(m_LastWeek.Cast[0]);
    switch (incident) {
        case ti::EIncident::CRITIC:
            return m_LastWeek.Premiere && lead;
        case ti::EIncident::CRYSTALS:
            for (auto id : m_LastWeek.Lights) if (girl_of(id)) return true;
            return false;
        case ti::EIncident::ADMIRER:
            for (auto id : m_LastWeek.Cast) {
                const sGirl* girl = girl_of(id);
                if (girl && girl->fame() >= ti::ADMIRER_FAME) return true;
            }
            return false;
        case ti::EIncident::JEALOUSY: {
            if (!lead) return false;
            const double lead_performance = theatre_role_performance(*lead, m_Current->Genre, true);
            for (std::size_t role = 1; role < m_LastWeek.Cast.size(); ++role) {
                const sGirl* girl = girl_of(m_LastWeek.Cast[role]);
                if (girl && girl != lead && m_Current->role_of(girl->GetID()) > 0 &&
                    ti::wants_the_lead(theatre_role_performance(*girl, m_Current->Genre, true), girl->fame(),
                                       lead_performance, lead->fame())) {
                    return true;
                }
            }
            return false;
        }
        case ti::EIncident::NONE:
            break;
    }
    return false;
}

bool sTheatre::start_incident(ti::EIncident incident) {
    if (!incident_fits(incident)) return false;
    ti::sPending p;
    p.Kind = incident;
    m_IncidentOptions.clear();
    const auto girl_of = [this](std::uint64_t id) { return id ? girls().get_first_girl(has_id(id)) : nullptr; };
    sGirl* lead = girl_of(m_LastWeek.Cast[0]);
    switch (incident) {
        case ti::EIncident::CRITIC:
            p.Girl = lead->GetID();
            p.Verdict = ti::critic_verdict(establishment::grade_of(2 * m_LastWeek.Show.Quality), m_Current->Rehearsed);
            p.Chance = ti::dinner_chance(lead->charisma(), lead->refinement());
            m_IncidentOptions = {OPT_HONEST, OPT_DINNER};
            if (g_Game && g_Game->gold().ival() >= ti::CRITIC_BRIBE) m_IncidentOptions.push_back(OPT_BRIBE);
            break;
        case ti::EIncident::CRYSTALS: {
            // the crystal under the least skilled hand cracks
            sGirl* light = nullptr;
            for (auto id : m_LastWeek.Lights) {
                sGirl* girl = girl_of(id);
                if (girl && (!light || girl->get_skill(SKILL_MAGIC) < light->get_skill(SKILL_MAGIC))) light = girl;
            }
            p.Girl = light->GetID();
            p.Chance = ti::taming_chance(light->get_skill(SKILL_MAGIC));
            p.Gold = static_cast<int>(std::lround(static_cast<double>(m_LastWeek.Show.Revenue) / EVENINGS));
            m_IncidentOptions = {OPT_TAME, OPT_STOP};
            break;
        }
        case ti::EIncident::ADMIRER: {
            sGirl* admired = nullptr;
            for (auto id : m_LastWeek.Cast) {
                sGirl* girl = girl_of(id);
                if (girl && girl->fame() >= ti::ADMIRER_FAME && (!admired || girl->fame() > admired->fame())) {
                    admired = girl;
                }
            }
            p.Girl = admired->GetID();
            p.Gold = ti::admirer_offer(admired->fame(), admired->beauty());
            m_IncidentOptions = {OPT_SELL, OPT_HER_CHOICE, OPT_NOT_FOR_SALE};
            break;
        }
        case ti::EIncident::JEALOUSY: {
            const double lead_performance = theatre_role_performance(*lead, m_Current->Genre, true);
            sGirl* jealous = nullptr;
            double best = 0;
            for (std::size_t role = 1; role < m_LastWeek.Cast.size(); ++role) {
                sGirl* girl = girl_of(m_LastWeek.Cast[role]);
                if (!girl || girl == lead || m_Current->role_of(girl->GetID()) <= 0) continue;
                const double performance = theatre_role_performance(*girl, m_Current->Genre, true);
                if (!ti::wants_the_lead(performance, girl->fame(), lead_performance, lead->fame())) continue;
                const double margin = std::max(performance - lead_performance,
                                               static_cast<double>(girl->fame() - lead->fame()));
                if (!jealous || margin > best) {
                    jealous = girl;
                    best = margin;
                }
            }
            p.Girl = jealous->GetID();
            p.Other = lead->GetID();
            p.Chance = theatre_role_performance(*jealous, m_Current->Genre, true) >=
                       lead_performance + ti::JEALOUSY_MARGIN ? 1 : 0;      // 1: she plays better, 0: more famous
            p.NextPlay = m_Next.has_value();
            m_IncidentOptions = {OPT_GIVE_LEAD, OPT_KEEP_CAST};
            if (p.NextPlay) m_IncidentOptions.push_back(OPT_PROMISE_LEAD);
            break;
        }
        case ti::EIncident::NONE:
            return false;
    }
    m_Incident = p;
    m_IncidentLog.came(incident, current_week());
    g_LogFile.info("theatre", "Theatre incident: ", ti::key(incident));
    if (sGirl* girl = girl_of(p.Girl)) girl->TriggerEvent(events::GIRL_THEATRE_INCIDENT);
    return true;
}

void sTheatre::week_incident() {
    if (!g_Game || !g_Game->town_events().enabled()) return;
    if (!m_LastWeek.Played || m_Patrons.question().Kind != tp::EQuestion::NONE) return;
    if (m_Incident.Kind != ti::EIncident::NONE) return;
    const int week = current_week();
    if (incident_fits(ti::EIncident::CRITIC)) {
        if (g_Dice.percent(ti::CRITIC_CHANCE)) start_incident(ti::EIncident::CRITIC);
        return;
    }
    std::vector<ti::EIncident> fitting;
    for (ti::EIncident incident : ti::ALL) {
        if (incident != ti::EIncident::CRITIC && m_IncidentLog.may_come(incident, week) && incident_fits(incident)) {
            fitting.push_back(incident);
        }
    }
    if (fitting.empty() || !g_Dice.percent(ti::CHANCE)) return;
    start_incident(fitting[g_Dice.closed_uniform(0, static_cast<int>(fitting.size()) - 1)]);
}

std::string sTheatre::incident_text() const {
    const auto name_of = [this](std::uint64_t id) {
        const sGirl* girl = id ? girls().get_first_girl(has_id(id)) : nullptr;
        return girl ? girl->FullName() : std::string("the actress");
    };
    const std::string title = m_Current ? quoted(*m_Current) : std::string("the play");
    const std::string girl = name_of(m_Incident.Girl);
    std::stringstream ss;
    switch (m_Incident.Kind) {
        case ti::EIncident::CRITIC:
            ss << "The critic of the town gazette sat in the third row at the premiere of " << title << ". Tomorrow the "
               << "town will read what he thought of it, and the town listens to him.";
            break;
        case ti::EIncident::CRYSTALS:
            ss << "In the middle of " << title << " a crystal above the stage cracked and began to hum, louder and "
               << "louder. " << girl << ", at the lights, looks at you.";
            break;
        case ti::EIncident::ADMIRER:
            ss << "A gentleman who has not missed an evening of " << title << " sends " << girl << " roses and a note: "
               << "he offers " << m_Incident.Gold << " gold for a night with her.";
            break;
        case ti::EIncident::JEALOUSY:
            ss << girl << " storms into your office. "
               << (m_Incident.Chance ? "She plays better than " + name_of(m_Incident.Other) +
                                       ", and the whole cast knows it."
                                     : "The town comes to see her, not " + name_of(m_Incident.Other) + ".")
               << " She wants the lead of " << title << ".";
            break;
        case ti::EIncident::NONE:
            break;
    }
    return ss.str();
}

std::string sTheatre::incident_option(int index) const {
    if (index < 0 || index >= incident_options()) return {};
    const auto name_of = [this](std::uint64_t id) {
        const sGirl* girl = id ? girls().get_first_girl(has_id(id)) : nullptr;
        return girl ? girl->FullName() : std::string("her");
    };
    switch (m_IncidentOptions[index]) {
        case OPT_HONEST:        return "Let the play speak for itself";
        case OPT_DINNER:        return "Invite him to dine with " + name_of(m_Incident.Girl) + " (" +
                                       std::to_string(m_Incident.Chance) + "% she charms him)";
        case OPT_BRIBE:         return "Slip him " + std::to_string(ti::CRITIC_BRIBE) + " gold for a kind word";
        case OPT_TAME:          return "Let " + name_of(m_Incident.Girl) + " tame it (" +
                                       std::to_string(m_Incident.Chance) + "% with her magic)";
        case OPT_STOP:          return "Stop the show and refund the evening (" + std::to_string(m_Incident.Gold) +
                                       " gold)";
        case OPT_SELL:          return "Sell him the night (" + std::to_string(m_Incident.Gold) + " gold)";
        case OPT_HER_CHOICE:    return "Leave it to her";
        case OPT_NOT_FOR_SALE:  return "Tell him she is not for sale";
        case OPT_GIVE_LEAD:     return "Give her the lead";
        case OPT_KEEP_CAST:     return "Keep the cast as it is";
        case OPT_PROMISE_LEAD:  return "Give her the lead of " + (m_Next ? quoted(*m_Next) : std::string("the next play"));
        default:                return {};
    }
}

std::string sTheatre::answer_incident(int choice) {
    const ti::sPending p = m_Incident;
    m_Incident = {};
    if (choice < 0 || choice >= incident_options()) choice = 0;
    const int option = incident_options() > 0 ? m_IncidentOptions[choice] : -1;
    m_IncidentOptions.clear();
    sGirl* girl = p.Girl ? girls().get_first_girl(has_id(p.Girl)) : nullptr;
    if (!girl || !m_Current) return {};
    const auto fame = [this](int change) {
        m_Fame = static_cast<unsigned char>(std::max(0, std::min(100, static_cast<int>(m_Fame) + change)));
    };
    const std::string name = girl->FullName();
    std::stringstream ss;

    switch (option) {
        // the critic: his verdict sets the review of the play
        case OPT_HONEST:
        case OPT_DINNER:
        case OPT_BRIBE: {
            int verdict = p.Verdict;
            if (option == OPT_DINNER) {
                girl->tiredness(ti::DINNER_TIREDNESS);
                if (g_Dice.percent(p.Chance)) {
                    verdict = std::min(2, verdict + 1);
                    ss << name << " charms him over dinner.";
                } else {
                    ss << name << " does her best, but he has seen through charm before.";
                }
            } else if (option == OPT_BRIBE) {
                if (g_Dice.percent(ti::BRIBE_TAKEN_CHANCE)) {
                    pay(ti::CRITIC_BRIBE);
                    verdict = std::min(2, verdict + 1);
                    ss << "He pockets the " << ti::CRITIC_BRIBE << " gold with a bow.";
                } else {
                    verdict = 0;
                    fame(ti::BRIBE_EXPOSED_FAME);
                    ss << "He returns the purse, and the gazette tells the town that the theatre tried to buy its "
                          "critic.";
                }
            } else {
                ss << "He keeps his own counsel and writes what he saw.";
            }
            m_Current->Review = ti::review_of(verdict);
            if (verdict == 2) fame(ti::REVIEW_FAME);
            if (verdict == 0) fame(-ti::REVIEW_FAME);
            ss << review_text(verdict);
            if (verdict != 1) {
                ss << " The interest of the town in " << quoted(*m_Current) << " is " << (verdict == 2 ? "+" : "-")
                   << static_cast<int>(std::lround(REVIEW_EFFECT * 100)) << "% for its whole run, and the theatre "
                   << (verdict == 2 ? "gains " : "loses ") << ti::REVIEW_FAME << " fame.";
            }
            break;
        }

        // the crystals
        case OPT_TAME:
            if (g_Dice.percent(p.Chance)) {
                fame(ti::TAMED_FAME);
                girl->fame(ti::TAMED_FAME);
                girl->upd_skill(SKILL_MAGIC, 1);
                ss << name << " sings the crystal quiet. Its light turns gold, and the hall applauds what it takes for "
                      "part of the show. The theatre and " << name << " gain " << ti::TAMED_FAME << " fame.";
            } else {
                fame(ti::BURST_FAME);
                girl->health(ti::BURST_HEALTH);
                pay(p.Gold);
                ss << "The crystal bursts. " << name << " is burned, the hall is in uproar and the evening is lost: "
                   << "you refund " << p.Gold << " gold, and the theatre loses " << -ti::BURST_FAME << " fame.";
            }
            break;
        case OPT_STOP:
            fame(ti::STOPPED_FAME);
            pay(p.Gold);
            ss << "The audience goes home with its money back, " << p.Gold << " gold. Nobody is hurt, but the town "
               << "talks: the theatre loses " << -ti::STOPPED_FAME << " fame.";
            break;

        // the admirer
        case OPT_SELL:
            if (!agrees(*girl, 4)) {
                ss << name << " refuses to be sold like a girl of the street. The gentleman leaves disappointed.";
                girl->AddMessage("${name} refused to spend the night with an admirer of the theatre.",
                                 EImageBaseType::REFUSE, EVENT_NOWORK);
                break;
            }
            if (g_Game) g_Game->gold().misc_credit(p.Gold);
            girl->tiredness(ti::NIGHT_TIREDNESS);
            girl->happiness(girl->libido() >= ti::NIGHT_LIBIDO ? 3 : -5);
            ss << name << " spends the night with him, and you take his " << p.Gold << " gold.";
            break;
        case OPT_HER_CHOICE:
            if (girl->libido() >= ti::OWN_CHOICE_LIBIDO) {
                girl->m_Money += p.Gold;
                girl->tiredness(ti::NIGHT_TIREDNESS);
                girl->happiness(5);
                ss << name << " goes to him, and keeps the " << p.Gold << " gold herself.";
            } else {
                girl->happiness(2);
                ss << name << " sends him a polite note. She is flattered, and no more.";
            }
            break;
        case OPT_NOT_FOR_SALE:
            girl->happiness(3);
            ss << "You send the gentleman away. " << name << " is glad of it.";
            break;

        // the jealousy
        case OPT_GIVE_LEAD: {
            sGirl* lead = p.Other ? girls().get_first_girl(has_id(p.Other)) : nullptr;
            const int role = m_Current->role_of(girl->GetID());
            if (role <= 0) break;
            m_Current->cast(0, girl->GetID());
            if (lead && lead != girl) {
                m_Current->cast(role, lead->GetID());
                lead->happiness(-ti::LEAD_HAPPINESS);
            }
            girl->happiness(ti::LEAD_HAPPINESS);
            ss << name << " plays the lead from now on.";
            if (lead) ss << " " << lead->FullName() << " takes her role, and does not speak to her.";
            break;
        }
        case OPT_KEEP_CAST:
            girl->happiness(ti::KEPT_HAPPINESS);
            ss << name << " leaves slamming the door. She will play, but she will not forget it.";
            break;
        case OPT_PROMISE_LEAD: {
            if (!m_Next) break;
            const std::uint64_t old_lead = m_Next->Cast.empty() ? 0 : m_Next->Cast[0];
            const int role = m_Next->role_of(girl->GetID());
            const bool understudy = m_Next->Understudy == girl->GetID();
            m_Next->cast(0, girl->GetID());
            if (old_lead && old_lead != girl->GetID()) {
                if (role > 0) m_Next->cast(role, old_lead);
                else if (understudy) m_Next->Understudy = old_lead;
            }
            girl->happiness(ti::PROMISE_HAPPINESS);
            ss << name << " will play the lead of " << quoted(*m_Next) << ". She is cast already, and content for now.";
            break;
        }
        default:
            break;
    }
    return ss.str();
}

namespace theatre {
namespace incidents {
    std::string script_text() {
        sTheatre* theatre = theatre_with_incident();
        return theatre ? theatre->incident_text() : std::string{};
    }
    int script_options() {
        sTheatre* theatre = theatre_with_incident();
        return theatre ? theatre->incident_options() : 0;
    }
    std::string script_option(int index) {
        sTheatre* theatre = theatre_with_incident();
        return theatre ? theatre->incident_option(index) : std::string{};
    }
    std::string script_answer(int choice) {
        sTheatre* theatre = theatre_with_incident();
        return theatre ? theatre->answer_incident(choice) : std::string{};
    }
}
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
    m_Patrons.save(PushNewElement(stage, "Patrons"));
    if (m_Licensed) stage.SetAttribute("Licensed", true);
    if (m_HeroicWeek >= 0) stage.SetAttribute("HeroicWeek", m_HeroicWeek);
    m_IncidentLog.save(PushNewElement(stage, "Incidents"));
}

void sTheatre::load_xml(const tinyxml2::XMLElement& root) {
    cBuilding::load_xml(root);
    m_Current.reset();
    m_Next.reset();
    m_Offers.clear();
    m_Seats = START_SEATS;
    m_Patrons.load(nullptr);
    m_IncidentLog.load(nullptr);
    m_Licensed = false;
    m_HeroicWeek = -1;
    if (const auto* stage = root.FirstChildElement("Stage")) {
        m_Patrons.load(stage->FirstChildElement("Patrons"));
        m_IncidentLog.load(stage->FirstChildElement("Incidents"));
        m_Seats = std::max(START_SEATS, std::min(MAX_SEATS, stage->IntAttribute("Seats", START_SEATS)));
        m_HeroicWeek = stage->IntAttribute("HeroicWeek", -1);
        if (const auto* el = stage->FirstChildElement("Current")) m_Current = sPlay::load(*el);
        if (const auto* el = stage->FirstChildElement("Next")) m_Next = sPlay::load(*el);
        if (const auto* offers = stage->FirstChildElement("Offers")) {
            for (const auto& el : IterateChildElements(*offers, "Play")) m_Offers.push_back(sPlay::load(el));
        }
        // a theatre of stage 4a or 4b paid for the licence of its sex play without asking the city hall
        const bool sex_play = (m_Current && needs_licence(*m_Current)) || (m_Next && needs_licence(*m_Next));
        m_Licensed = stage->BoolAttribute("Licensed", sex_play && !stage->FirstChildElement("Incidents"));
    }
    // a theatre that was a film studio (save format 10) has no plays yet
    if (m_Offers.size() < NUM_GENRES) m_Offers = generate_offers(g_Dice);
}
