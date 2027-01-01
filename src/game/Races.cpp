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


#include "Races.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <sstream>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "CLog.h"
#include "Factions.h"
#include "HouseBets.h"
#include "IGame.h"
#include "Patrons.h"
#include "Stable.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "cRival.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "traits/ids.h"
#include "utils/DirPath.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace races {
namespace {
    constexpr double OWN_PART = 0.4, OTHER_PART = 0.2;      ///< how much the parts of the race count for her
    constexpr double DUEL = 25;                             ///< a lead of this much wins ten duels of eleven

    // what the women of the town are like, by league
    constexpr double TOWN_SKILLS[] = {78, 68, 58, 45}, TOWN_SPREAD = 6;
    constexpr double TOWN_EXPERIENCE[][2] = {{65, 92}, {40, 68}, {18, 45}, {0, 20}};
    constexpr double TOWN_HORSES[] = {75, 68, 60, 49}, HORSES_SPREAD = 4;
    constexpr double TOWN_CHARIOT[] = {7, 5, 3, 1}, TOWN_HARMONY[] = {4.5, 4, 3, 1.5};
    constexpr double PARTS_SPREAD = 5;
    constexpr int STAYS = 75;                               ///< percent a week, for a candidate who should give up
    constexpr int RETIRE = 2;                               ///< women of the town who leave the leagues after a season

    // the girls of the rivals
    constexpr int RIVAL_GIRLS = 2;
    constexpr double RIVAL_SKILLS = 58, RIVAL_SPREAD = 6, RIVAL_LIMIT = 70, RIVAL_TRAINING = 14;    ///< percent a week, for a point
    constexpr double RIVAL_HORSES = 58, RIVAL_HORSES_LIMIT = 74, RIVAL_BUYS = 6;
    constexpr double RIVAL_CHARIOT = 4, RIVAL_HARMONY = 3;

    // the points of the year
    constexpr int RATING[NUM_LEAGUES] = {15, 8, 4, 1};
    constexpr int BIG_RATING[] = {600, 400, 300, 200, 100, 50};

    constexpr int BIG_PLACES[] = {10, 4, 2};
    constexpr int BIG_FIELD = 16;

    // so much more the town puts on a woman whom it knows
    constexpr double STAR_KNOWN = 0.3, NICKNAME_KNOWN = 0.2;

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    /// The races roll their own dice while this lives: g_Dice are its dice. One in another one changes nothing.
    class sRaceDice {
    public:
        sRaceDice(cRng& dice, bool& rolling) : m_Dice(dice), m_Rolling(rolling), m_Outer(!rolling) {
            if (!m_Outer) return;
            m_Rolling = true;
            std::swap(g_Dice, m_Dice);
        }
        ~sRaceDice() {
            if (!m_Outer) return;
            m_Rolling = false;
            std::swap(g_Dice, m_Dice);
        }
        sRaceDice(const sRaceDice&) = delete;
        sRaceDice& operator=(const sRaceDice&) = delete;
    private:
        cRng& m_Dice;
        bool& m_Rolling;
        const bool m_Outer;
    };

    void center(std::array<double, PARTS>& parts) {
        const double mean = std::accumulate(parts.begin(), parts.end(), 0.0) / PARTS;
        for (double& part : parts) part -= mean;
    }

    int best_part(const std::array<double, PARTS>& parts, int without = -1) {
        int best = -1;
        for (int i = 0; i < PARTS; ++i) {
            if (i != without && (best < 0 || parts[i] > parts[best])) best = i;
        }
        return best;
    }

    void train(sGirl& girl) {
        girl.set_skill_direct(SKILL_ANIMALHANDLING, std::min(100, girl.get_base_skill(SKILL_ANIMALHANDLING) + 1));
        for (STATS stat : {STAT_AGILITY, STAT_CONFIDENCE, STAT_CONSTITUTION}) girl.set_stat(stat, std::min(100, girl.get_base_stat(stat) + 1));
    }

    /// The points a race. A few good races are not yet as good as many.
    double average_of(const std::string& form) {
        constexpr std::size_t LEAST = 4;
        int points = 0;
        for (const char place : form) points += POINTS[std::clamp(place - '1', 0, FIELD - 1)];
        return form.empty() ? 0 : points / static_cast<double>(std::max(LEAST, form.size()));
    }

    /// Whether a woman of the qualification has shown enough.
    bool qualified(const sRacer& racer) {
        return static_cast<int>(racer.Form.size()) >= league::ENOUGH && average_of(racer.Form) > QUALIFIED;
    }
}

const sWayData& data(int way) {
    static const sWayData all[NUM_WAYS] = {
        {"leads", "leads", "a front runner", "at the start", "She is gone before the home straight comes.", FINISHER},
        {"follows", "follows the leader", "a follower", "on the long straight", "She hides behind the leader and spares her horses.", LEADS},
        {"inside", "takes the inside track", "a driver of the inside track", "in the turns", "She shuts the way of whoever follows.", FOLLOWS},
        {"finishes", "waits for the finish", "a finisher", "on the home straight", "She passes the inside track on the outside.", INSIDE}};
    return all[std::clamp<int>(way, LEADS, FINISHER)];
}

int way_from(const std::string& name) {
    for (int way = 0; way < NUM_WAYS; ++way) if (name == data(way).Name) return way;
    return -1;
}

const char* effort_name(int effort) { return effort < 0 ? "careful" : effort > 0 ? "all out" : "normal"; }

// ---------------------------------------------------------------------------------------------------------------------
//  One race
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    double way_points(int hers, int other) {
        return data(hers).Beats == other ? WAY_POINTS : data(other).Beats == hers ? -WAY_POINTS : 0;
    }

    double weight(const sEntry& entry, int part) { return entry.Way == part ? OWN_PART : OTHER_PART; }

    double usual_strength(const Field& field) {
        double sum = 0;
        for (const auto& entry : field) sum += entry.Strength;
        return sum / FIELD;
    }

    /// Her place in a race without any luck.
    double expected(const Field& field, int who) {
        double result = field[who].Strength + advantage(field, who);
        for (int part = 0; part < PARTS; ++part) result += weight(field[who], part) * field[who].Parts[part];
        return result;
    }
}

double advantage(const Field& field, int who) {
    double result = 0;
    for (int i = 0; i < FIELD; ++i) if (i != who) result += way_points(field[who].Way, field[i].Way);
    return result;
}

void choose_ways(Field& field) {
    const Field first = field;
    for (int who = 0; who < FIELD; ++who) {
        if (first[who].Second < 0) continue;
        Field other = first;
        std::swap(other[who].Way, other[who].Second);
        if (expected(other, who) > expected(first, who)) field[who] = other[who];
    }
}

sRace run(const Field& field) {
    sRace race;
    const double luck = LUCK * usual_strength(field) / std::sqrt(static_cast<double>(PARTS));
    std::array<double, FIELD> far{};
    race.MomentPart = g_Dice.random(PARTS);
    for (int part = 0; part < PARTS; ++part) {
        for (int i = 0; i < FIELD; ++i) {
            far[i] += (field[i].Strength + advantage(field, i)) / PARTS + weight(field[i], part) * field[i].Parts[part] + gladiators::around(0, luck);
        }
        auto& order = race.After[part];
        const auto sort = [&] {
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return far[a] > far[b]; });
        };
        sort();
        if (part != race.MomentPart) continue;
        // two neighbours want the same place
        const int place = g_Dice.random(FIELD - 1);
        int a = order[place], b = order[place + 1];
        const double lead = field[a].Strength + field[a].Parts[part] - field[b].Strength - field[b].Parts[part];
        if (g_Dice.randomd(1.0) >= 1 / (1 + std::pow(10.0, -lead / DUEL))) std::swap(a, b);
        far[race.Gained = a] += MOMENT;
        far[race.Lost = b] -= MOMENT;
        sort();
    }
    return race;
}

std::array<double, FIELD> chances(const Field& field) {
    // the moment of the race meets every second woman
    const double luck = LUCK * usual_strength(field), spread = std::max(0.1, std::sqrt(luck * luck + MOMENT * MOMENT / 2));
    std::array<double, FIELD> mean{}, result{};
    for (int i = 0; i < FIELD; ++i) mean[i] = expected(field, i);
    constexpr int STEPS = 80;
    constexpr double WIDTH = 4;
    double sum = 0;
    for (int i = 0; i < FIELD; ++i) {
        for (int step = 0; step <= STEPS; ++step) {
            const double x = -WIDTH + 2 * WIDTH * step / STEPS;
            double part = std::exp(-x * x / 2);
            for (int other = 0; other < FIELD; ++other) {
                if (other != i) part *= std::erfc(-(mean[i] + x * spread - mean[other]) / spread / std::sqrt(2.0)) / 2;
            }
            result[i] += part;
        }
        sum += result[i];
    }
    for (double& chance : result) chance /= sum;
    return result;
}

namespace {
    /// The chance that `a` comes in before `b`, as chances() reckons it.
    double ahead_of(const Field& field, int a, int b) {
        const double luck = LUCK * usual_strength(field), spread = std::max(0.1, std::sqrt(luck * luck + MOMENT * MOMENT / 2));
        return std::erfc((expected(field, b) - expected(field, a)) / (2 * spread)) / 2;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The women
// ---------------------------------------------------------------------------------------------------------------------
double sStrength::woman() const { return WOMAN_PART * Skills * (0.5 + 0.5 * Experience / 100); }

double sStrength::total() const { return std::max(1.0, woman() + HORSES_PART * Horses + Chariot + Harmony + Effort - Tired); }

std::string sStrength::text() const {
    // the rounded parts give the rounded total
    const double parts[] = {woman(), HORSES_PART * Horses, Chariot, Harmony, Effort, -Tired};
    static const char* names[] = {"woman", "horses", "chariot", "harmony", "effort", "tired"};
    std::stringstream ss;
    double sum = 0;
    for (int i = 0; i < 6; ++i) {
        const long points = std::lround(sum + parts[i]) - std::lround(sum);
        sum += parts[i];
        if (i == 0) ss << names[i] << " " << points;
        else if (points) ss << (points > 0 ? " + " : " - ") << names[i] << " " << std::abs(points);
    }
    return ss.str();
}

double skills(const sGirl& girl) {
    return 0.35 * girl.animalhandling() + 0.30 * girl.agility() + 0.20 * girl.confidence() + 0.15 * girl.constitution();
}

sStrength strength(const sGirl& girl) {
    sStrength result;
    result.Skills = skills(girl);
    result.Experience = girl.m_Racing.Experience;
    const auto drive = g_Game->stable().drive(girl);
    result.Horses = drive.Quality;
    result.Chariot = drive.Chariot;
    result.Harmony = drive.Harmony;
    result.Effort = EFFORT_POINTS * girl.m_Racing.Effort;
    result.Tired = std::max(0, girl.tiredness() - 50) / 5.0 + std::max(0, 60 - girl.health()) / 6.0;   // as a fighter
    return result;
}

std::array<double, PARTS> parts(const sGirl& girl) {
    std::array<double, PARTS> result{girl.confidence() / 3.0, girl.constitution() / 3.0, girl.agility() / 3.0, girl.strength() / 3.0};
    for (const auto* horse : g_Game->stable().drive(girl).Horses) result[horse->Talent] += stable::TALENT + 1;
    center(result);
    return result;
}

int way(const sGirl& girl) { return girl.m_Racing.Way >= 0 ? girl.m_Racing.Way : best_part(parts(girl)); }

int second_way(const sGirl& girl) { return girl.m_Racing.Experience >= SECOND_WAY ? best_part(parts(girl), way(girl)) : -1; }

double experience_gain(double experience, int place) {
    constexpr double LESSONS[FIELD] = {3, 2.5, 2.25, 2.25}, LEARNING = 1.25;
    return LEARNING * LESSONS[std::clamp(place, 0, FIELD - 1)] * (1 - std::clamp(experience, 0.0, 100.0) / 110);
}

double wound_chance(int effort, bool won) { return (won ? 0.01 : 0.05) * (effort > 0 ? 3 : effort < 0 ? 1.0 / 3 : 1); }

double appeal(const sGirl& girl) { return std::clamp(1.0 + (girl.fame() + girl.beauty() - 100) / 500.0, 0.5, 1.4); }

bool planned(const sGirl& girl) {
    return !girl.is_dead() && girl.m_Building && girl.m_Building->type() == BuildingType::ARENA && stamina::planned(girl, false) == JOB_RACER;
}

std::string why_not_race(const sGirl& girl) {
    if (girl.m_Racing.Retired) return "${name} has ended her career on the track. She does not race any more.";
    return gladiators::is_fight(stamina::planned(girl, true)) ? "${name} fights at night. A woman of the arena either races or fights." : "";
}

std::string why_not_fight(const sGirl& girl) {
    return stamina::planned(girl, false) == JOB_RACER ? "${name} races by day. A woman of the arena either races or fights." : "";
}

double sRacer::average() const { return average_of(Form); }

const std::vector<sStar>& stars() {
    static const std::vector<sStar> all = [] {
        std::vector<sStar> result;
        try {
            const auto doc = LoadXMLDocument((DirPath() << "Resources" << "Data" << "RaceStars.xml").str());
            for (const auto& el : IterateChildElements(*doc->RootElement(), "Star")) {
                sStar star;
                auto& racer = star.Racer;
                league::load_star(el, racer, star);
                racer.Horses = el.DoubleAttribute("Horses", TOWN_HORSES[GOLD]);
                racer.Chariot = el.DoubleAttribute("Chariot", TOWN_CHARIOT[GOLD]);
                racer.Harmony = el.DoubleAttribute("Harmony", TOWN_HARMONY[GOLD]);
                std::istringstream parts(el.Attribute("Parts") ? el.Attribute("Parts") : "");
                for (double& part : racer.Parts) parts >> part;
                center(racer.Parts);
                if (racer.Name.empty()) g_LogFile.error("arena", "A star of the races has no name.");
                else result.push_back(std::move(star));
            }
        } catch (std::exception& error) {
            g_LogFile.error("arena", "Can not read the stars of the races: ", error.what());
        }
        return result;
    }();
    return all;
}

const sStar* star(const std::string& name) {
    const auto found = std::find_if(stars().begin(), stars().end(), [&](const sStar& one) { return one.Racer.Name == name; });
    return found == stars().end() ? nullptr : &*found;
}

std::string heat_name(int league, int heat) {
    if (heat == 0 && league < QUALIFICATION) return "the main race";
    static const char* names[] = {"first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth"};
    return "the " + (heat < 10 ? std::string(names[heat]) + " heat" : "heat " + std::to_string(heat + 1));
}

const char* place_name(int place) {
    static const char* names[] = {"first", "second", "third", "fourth"};
    return names[std::clamp(place, 0, FIELD - 1)];
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is who
// ---------------------------------------------------------------------------------------------------------------------
league::EOwner cRaces::owner(const sRacer& racer) const { return g_Game->league().owner(racer); }

std::string cRaces::owner_text(const sRacer& racer) const { return g_Game->league().owner_text(racer); }

sGirl* cRaces::girl(const sRacer& racer) const { return racer.Girl ? g_Game->league().girl(racer) : nullptr; }

sRacer* cRaces::get(int id) {
    const auto found = m_Racers.find(id);
    return found == m_Racers.end() ? nullptr : &found->second;
}

sRacer* cRaces::get(const sGirl& girl) {
    for (auto& [id, racer] : m_Racers) if (racer.Girl == girl.GetID()) return &racer;
    return nullptr;
}

const sRacer* cRaces::find(int id) const { return const_cast<cRaces*>(this)->get(id); }

const sRacer* cRaces::find(const sGirl& girl) const { return const_cast<cRaces*>(this)->get(girl); }

const std::map<int, sRacer>& cRaces::racers() {
    start();
    return m_Racers;
}

sStrength cRaces::strength(const sRacer& racer) const {
    const auto* her = girl(racer);
    if (her && owner(racer) == league::EOwner::PLAYER) return races::strength(*her);
    sStrength result;
    result.Skills = her ? skills(*her) : racer.Skills;
    result.Experience = her ? her->m_Racing.Experience : racer.Experience;
    result.Horses = racer.Horses;
    result.Chariot = racer.Chariot;
    result.Harmony = racer.Harmony;
    result.Effort = EFFORT_POINTS * racer.Effort;
    return result;
}

int cRaces::way(const sRacer& racer) const {
    const auto* her = girl(racer);
    return her ? races::way(*her) : best_part(racer.Parts);
}

sEntry cRaces::entry(const sRacer& racer) const {
    const auto hers = strength(racer);
    const auto* her = girl(racer);
    sEntry result;
    result.Strength = hers.total();
    result.Parts = her ? parts(*her) : racer.Parts;
    result.Way = way(racer);
    result.Second = hers.Experience < SECOND_WAY ? -1 : her ? races::second_way(*her) : best_part(racer.Parts, result.Way);
    // what the player has given his racer since they made a bet, the rival gives its own one
    for (const auto* bet : houses::race_bets(this_week())) {
        if (bet->Other != racer.Id) continue;
        for (const auto& [id, other] : m_Racers) {
            if (other.Girl == bet->Girl) result.Strength += std::max(0.0, strength(other).total() - hers.total() - bet->Lead);
        }
    }
    return result;
}

int cRaces::weeks_wounded(const sRacer& racer) const {
    const auto* her = girl(racer);
    return std::max(0, std::max(racer.HealedWeek, her ? her->m_Gladiator.HealedWeek : 0) - this_week());
}

bool cRaces::healthy(const sRacer& racer) const { return weeks_wounded(racer) == 0; }

/// Whether she races this week. Without `present` it is what the player has planned.
bool cRaces::comes(const sRacer& racer, const league::Present* present) const {
    if (!healthy(racer)) return false;
    const auto whose = owner(racer);
    if (whose != league::EOwner::PLAYER) return whose != league::EOwner::GONE;
    const auto& her = *girl(racer);
    return her.health() >= gladiators::TOO_HURT && (present ? *present && (*present)(her) : planned(her));
}

std::vector<sRacer*> cRaces::sorted(int league) {
    struct sKey { sRacer* Who; double Strength; };
    std::vector<sKey> women;
    for (auto& [id, racer] : m_Racers) if (racer.League == league) women.push_back({&racer, strength(racer).total()});
    std::stable_sort(women.begin(), women.end(), [&](const sKey& a, const sKey& b) {
        if (league == QUALIFICATION) {
            const double first = average_of(a.Who->Form), second = average_of(b.Who->Form);
            if (first != second) return first > second;
        } else {
            if (a.Who->Points != b.Who->Points) return a.Who->Points > b.Who->Points;
            if (a.Who->Places != b.Who->Places) return a.Who->Places > b.Who->Places;
        }
        return a.Strength > b.Strength;
    });
    std::vector<sRacer*> result;
    for (const auto& key : women) result.push_back(key.Who);
    return result;
}

std::vector<const sRacer*> cRaces::table(int league) {
    start();
    const auto women = sorted(league);
    return {women.begin(), women.end()};
}

std::vector<const sRacer*> cRaces::ranking() {
    start();
    std::vector<const sRacer*> result;
    for (const auto& [id, racer] : m_Racers) result.push_back(&racer);
    std::stable_sort(result.begin(), result.end(), [](auto* a, auto* b) { return a->rating() > b->rating(); });
    return result;
}

int cRaces::place(const sRacer& racer) {
    const auto women = sorted(racer.League);
    return static_cast<int>(std::find(women.begin(), women.end(), &racer) - women.begin()) + 1;
}

/// The woman who changes the place with the opponent of a bet: the last one of the heat, but none of the player's if there
/// is another one, and nobody with a bet of her own. Below 0 for nobody.
int cRaces::makes_way(const std::vector<const sRacer*>& women, int racer) const {
    const auto bets = houses::race_bets(this_week());
    int own = -1;
    for (int i = static_cast<int>(women.size()) - 1; i >= 0; --i) {
        const auto* woman = women[i];
        if (!woman) return i;
        if (woman->Id == racer) continue;
        if (std::any_of(bets.begin(), bets.end(), [&](const auto* bet) { return bet->Other == woman->Id || (woman->Girl && bet->Girl == woman->Girl); })) continue;
        if (owner(*woman) != league::EOwner::PLAYER) return i;
        if (own < 0) own = i;
    }
    return own;
}

void cRaces::seat_bets(std::vector<sLineUp>& heats, std::vector<const sRacer*>& moved) {
    const auto place_of = [&](const auto& is_she) -> std::pair<sLineUp*, int> {
        for (auto& heat : heats) {
            for (int i = 0; i < static_cast<int>(heat.Women.size()); ++i) if (heat.Women[i] && is_she(*heat.Women[i])) return {&heat, i};
        }
        return {nullptr, -1};
    };
    for (const auto* bet : houses::race_bets(this_week())) {
        const auto [hers, place] = place_of([&](const sRacer& racer) { return racer.Girl == bet->Girl; });
        const auto [others, other] = place_of([&](const sRacer& racer) { return racer.Id == bet->Other; });
        if (!hers || !others || hers == others) continue;
        const int leaves = makes_way({hers->Women.begin(), hers->Women.end()}, hers->Women[place]->Id);
        if (leaves < 0) continue;
        std::swap(hers->Women[leaves], others->Women[other]);
        for (const auto* racer : {hers->Women[leaves], others->Women[other]}) if (racer) moved.push_back(racer);
    }
}

std::vector<sHeat> cRaces::heats(int league) {
    start();
    std::vector<sHeat> result;
    if (g_Game->league().cup_week()) return result;
    const bool bets = !houses::race_bets(this_week()).empty();
    std::vector<sLineUp> all;
    for (int from = GOLD; from < NUM_LEAGUES; ++from) {
        if (from != league && !bets) continue;
        std::vector<sRacer*> women;
        for (auto* racer : sorted(from)) {
            const bool races = comes(*racer, nullptr);
            if (races || from != QUALIFICATION) women.push_back(races ? racer : nullptr);
        }
        while (women.size() % FIELD) women.push_back(nullptr);
        for (std::size_t i = 0; i < women.size(); i += FIELD) {
            all.push_back({from, static_cast<int>(i / FIELD), {women.begin() + static_cast<long>(i), women.begin() + static_cast<long>(i) + FIELD}});
        }
    }
    std::vector<const sRacer*> moved;
    if (bets) seat_bets(all, moved);
    for (const auto& heat : all) {
        if (heat.League != league) continue;
        sHeat hers{{}, league};
        for (const auto* racer : heat.Women) hers.Women.push_back(racer ? racer->Id : 0);
        result.push_back(std::move(hers));
    }
    return result;
}

std::pair<int, sHeat> cRaces::heat_of(const sRacer& racer) {
    const auto find_in = [&](int league) -> std::pair<int, sHeat> {
        const auto all = heats(league);
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (std::count(all[i].Women.begin(), all[i].Women.end(), racer.Id)) return {static_cast<int>(i), all[i]};
        }
        return {-1, {}};
    };
    auto hers = find_in(racer.League);
    if (hers.first >= 0 || houses::race_bets(this_week()).empty()) return hers;
    for (int league = GOLD; league < NUM_LEAGUES && hers.first < 0; ++league) if (league != racer.League) hers = find_in(league);
    return hers;
}

/// Who is at the start, with the ways they choose. For a place that is still open it takes a usual candidate.
Field cRaces::line(const sHeat& heat) const {
    Field field;
    double candidates = 0;
    int count = 0;
    for (const auto& [id, other] : m_Racers) {
        if (other.League != QUALIFICATION) continue;
        candidates += strength(other).total();
        ++count;
    }
    for (int i = 0; i < FIELD; ++i) {
        const auto* other = i < static_cast<int>(heat.Women.size()) ? find(heat.Women[i]) : nullptr;
        if (other) field[i] = entry(*other);
        else field[i].Strength = count ? candidates / count : 1;
    }
    choose_ways(field);
    return field;
}

double cRaces::chance(const sRacer& racer, const sHeat& heat) const {
    const auto hers = std::find(heat.Women.begin(), heat.Women.end(), racer.Id);
    return hers == heat.Women.end() ? 0 : chances(line(heat))[hers - heat.Women.begin()];
}

double cRaces::ahead(const sRacer& racer, const sRacer& other) {
    auto [number, heat] = heat_of(racer);
    if (number < 0) return -1;
    auto& women = heat.Women;
    for (const auto* bet : houses::race_bets(this_week())) {
        if (std::any_of(women.begin(), women.end(), [&](int id) { const auto* woman = find(id); return woman && woman->Girl && woman->Girl == bet->Girl; })) return -1;
    }
    if (!std::count(women.begin(), women.end(), other.Id)) {
        std::vector<const sRacer*> there;
        for (const int id : women) there.push_back(find(id));
        const int leaves = makes_way(there, racer.Id);
        if (leaves < 0) return -1;
        women[leaves] = other.Id;
    }
    const auto place = [&](int id) { return static_cast<int>(std::find(women.begin(), women.end(), id) - women.begin()); };
    return ahead_of(line(heat), place(racer.Id), place(other.Id));
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who comes
// ---------------------------------------------------------------------------------------------------------------------
sRacer& cRaces::add(sRacer racer, int league) {
    racer.Id = m_NextId++;
    racer.League = league;
    return m_Racers.emplace(racer.Id, std::move(racer)).first->second;
}

/// A woman of the town, as good as this league asks for. Rolls g_Dice.
sRacer& cRaces::newcomer(int league) {
    const auto level = gladiators::ELevel(QUALIFICATION - league);
    auto woman = gladiators::draw_opponent(level);
    const auto taken = [&] {
        return std::any_of(m_Racers.begin(), m_Racers.end(), [&](const auto& entry) { return entry.second.Name == woman.Name; });
    };
    for (int tries = 0; tries < 20 && taken(); ++tries) woman.Name = gladiators::draw_opponent(level).Name;
    sRacer racer;
    racer.Name = woman.Name;
    if (!woman.Free) racer.Owner = league::an_owner(g_Dice.random(1000));
    racer.Skills = std::clamp(gladiators::around(TOWN_SKILLS[league], TOWN_SPREAD), 20.0, 98.0);
    racer.Experience = TOWN_EXPERIENCE[league][0] + g_Dice.randomd(TOWN_EXPERIENCE[league][1] - TOWN_EXPERIENCE[league][0]);
    racer.Horses = gladiators::around(TOWN_HORSES[league], HORSES_SPREAD);
    racer.Chariot = TOWN_CHARIOT[league];
    racer.Harmony = TOWN_HARMONY[league];
    for (double& part : racer.Parts) part = gladiators::around(0, PARTS_SPREAD);
    for (int horse = 0; horse < 2; ++horse) racer.Parts[g_Dice.random(PARTS)] += 4;       // what each of her horses is good at
    center(racer.Parts);
    constexpr int EFFORTS[] = {CAREFUL, NORMAL, NORMAL, ALL_OUT};
    racer.Effort = EFFORTS[g_Dice.random(4)];
    return add(std::move(racer), league);
}

void cRaces::reset() {
    m_Racers.clear();
    m_NextId = 1;
    m_Played = false;
    m_Stars = false;
    m_Results.clear();
    m_Wagers.clear();
    m_Big = {};
    m_News.clear();
    cRng dice = g_Dice;         // the game goes on as if there were no races, and the fights roll other dice
    dice.random(1 << 30);
    m_Dice.seed(static_cast<unsigned>(dice.random(1 << 30)));
}

/// The races begin when somebody wants to know about them, in a new game or in one from before them.
void cRaces::start() {
    g_Game->league().fighters();        // the league of the fights counts the rounds
    if (!m_Racers.empty()) {
        stars_come();
        return;
    }
    const sRaceDice dice(m_Dice, m_Rolling);
    stars_come();
    rivals_enter(true);
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        for (int women = static_cast<int>(sorted(league).size()); women < PLACES[league]; ++women) newcomer(league);
    }
    for (int i = 0; i < LEAST_CANDIDATES; ++i) newcomer(QUALIFICATION);
    sign_up();
    g_Game->league().transfers().all_racers_have_wishes(m_Racers);
}

void cRaces::stars_come() {
    if (m_Stars) return;
    m_Stars = true;
    const bool first = m_Racers.empty();
    // somebody may have one of them from a time when she fought
    const auto known = [&](const std::string& name) {
        for (const auto& [id, fighter] : g_Game->league().fighters()) if (fighter.Name == name) return true;
        return std::any_of(m_Racers.begin(), m_Racers.end(), [&](const auto& entry) { return entry.second.Name == name; });
    };
    std::vector<sRacer*> places;
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        for (auto* racer : sorted(league)) if (!racer->Girl) places.push_back(racer);
    }
    std::size_t next = 0;
    for (const auto& star : stars()) {
        if (known(star.Racer.Name)) continue;
        if (first) {
            if (static_cast<int>(sorted(GOLD).size()) < PLACES[GOLD]) add(star.Racer, GOLD);
            continue;
        }
        if (next == places.size()) break;
        // she keeps the points of the woman who makes way for her
        auto& place = *places[next++];
        auto racer = star.Racer;
        racer.Id = place.Id;
        racer.League = place.League;
        racer.Points = place.Points;
        racer.Places = place.Places;
        racer.Form = place.Form;
        racer.Seasons = place.Seasons;
        racer.RacedWeek = place.RacedWeek;
        place = std::move(racer);
    }
    if (!first) g_Game->league().transfers().all_racers_have_wishes(m_Racers);
}

void cRaces::becomes_record(sRacer& racer, const sGirl& girl) {
    const auto* famous = racer.Star ? star(racer.Name) : nullptr;
    racer.Skills = skills(girl);
    racer.Experience = girl.m_Racing.Experience;
    racer.Parts = parts(girl);
    racer.Effort = girl.m_Racing.Effort;
    racer.Horses = famous ? famous->Racer.Horses : TOWN_HORSES[racer.League];
    racer.Chariot = famous ? famous->Racer.Chariot : TOWN_CHARIOT[racer.League];
    racer.Harmony = famous ? famous->Racer.Harmony : TOWN_HARMONY[racer.League];
}

void cRaces::rivals_enter(bool first) {
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (rival->is_defeated()) continue;
        std::vector<sGirl*> others;
        int racing = 0;
        for (int i = 0; i < rival->num_girls(); ++i) {
            sGirl* girl = rival->m_Girls.get_girl(i);
            if (!girl || girl->is_dead()) continue;
            if (get(*girl)) ++racing;
            else if (!g_Game->league().find(*girl)) others.push_back(girl);
        }
        std::stable_sort(others.begin(), others.end(), [](auto* a, auto* b) { return skills(*a) > skills(*b); });
        for (sGirl* girl : others) {
            if (racing >= RIVAL_GIRLS) break;
            sRacer racer;
            racer.Name = girl->FullName();
            racer.Girl = girl->GetID();
            racer.Horses = gladiators::around(RIVAL_HORSES, HORSES_SPREAD);
            racer.Chariot = RIVAL_CHARIOT;
            racer.Harmony = RIVAL_HARMONY;
            if (first) {
                const double level = gladiators::around(RIVAL_SKILLS, RIVAL_SPREAD);
                for (int i = 0; i < 100 && skills(*girl) < level; ++i) train(*girl);
                girl->m_Racing.Experience = std::max<double>(girl->m_Racing.Experience, g_Dice.closed_uniform(20, 55));
            }
            add(std::move(racer), !first ? QUALIFICATION : racing == 0 && sorted(SILVER).size() < static_cast<std::size_t>(PLACES[SILVER]) ? SILVER : sorted(BRONZE).size() < static_cast<std::size_t>(PLACES[BRONZE]) ? BRONZE : QUALIFICATION);
            ++racing;
        }
    }
}

void cRaces::rivals_train() {
    for (auto& [id, racer] : m_Racers) {
        if (owner(racer) != league::EOwner::RIVAL) continue;
        sGirl& her = *girl(racer);
        if (skills(her) < RIVAL_LIMIT && g_Dice.percent(RIVAL_TRAINING)) train(her);
        if (racer.Horses < RIVAL_HORSES_LIMIT && g_Dice.percent(RIVAL_BUYS)) racer.Horses += 1;
    }
}

void cRaces::sign_up() {
    start();
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& girl) {
            if (!planned(girl) || get(girl)) return;
            sRacer racer;
            racer.Name = girl.FullName();
            racer.Girl = girl.GetID();
            // what she drives if a rival gets her
            racer.Horses = RIVAL_HORSES;
            racer.Chariot = RIVAL_CHARIOT;
            add(std::move(racer), QUALIFICATION);
        });
    }
}

/// Who races gives up her place among the fighters. She keeps what she knows.
void cRaces::leave(const sGirl& girl) {
    auto& league = g_Game->league();
    const auto* fighter = league.find(girl);
    if (!fighter) return;
    if (fighter->League < QUALIFICATION) tell(girl.FullName() + " races now and has given up her place in the " + league::name(fighter->League) + " of the fighters.");
    league.leaves(fighter->Id);
}

void cRaces::drop_gone() {
    for (auto it = m_Racers.begin(); it != m_Racers.end();) {
        const auto whose = owner(it->second);
        bool leaves = whose == league::EOwner::GONE;
        if (const auto* famous = leaves && it->second.Star ? star(it->second.Name) : nullptr) {
            // she goes on alone
            auto& racer = it->second;
            racer.Girl = 0;
            racer.Skills = famous->Racer.Skills;
            racer.Experience = famous->Racer.Experience;
            racer.Parts = famous->Racer.Parts;
            racer.Horses = famous->Racer.Horses;
            racer.Chariot = famous->Racer.Chariot;
            racer.Harmony = famous->Racer.Harmony;
            racer.Terms.left_player();
            leaves = false;
        }
        if (whose == league::EOwner::PLAYER) {
            const auto& her = *girl(it->second);
            leaves = !planned(her) && league::planned(her);         // she fights now
        }
        it = leaves ? m_Racers.erase(it) : std::next(it);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The races of a week
// ---------------------------------------------------------------------------------------------------------------------
void cRaces::tell(const std::string& text) {
    m_News.push_back(text);
    g_Game->push_message(text, COLOR_EMPHASIS);
}

const sResult* cRaces::race(sGirl& girl, const league::Present& present) {
    start();
    if (!m_Played) play(&present);
    const auto found = m_Results.find(girl.GetID());
    return found == m_Results.end() ? nullptr : &found->second;
}

void cRaces::play_out() {
    start();
    if (m_Played) return;
    const league::Present nobody;
    play(&nobody);
}

void cRaces::play(const league::Present* present) {
    const sRaceDice dice(m_Dice, m_Rolling);
    sign_up();
    drop_gone();
    m_Played = true;
    m_News.clear();
    m_Results.clear();
    std::vector<const sGirl*> racing;
    for (const auto& [id, racer] : m_Racers) {
        if (owner(racer) == league::EOwner::PLAYER && comes(racer, present)) racing.push_back(girl(racer));
    }
    for (const auto* her : racing) leave(*her);
    if (g_Game->league().cup_week()) big(present);
    else round(present);
}

sRace cRaces::heat(const std::vector<sRacer*>& women, Field& field, int league, bool big) {
    for (int i = 0; i < FIELD; ++i) field[i] = entry(*women[i]);
    choose_ways(field);
    const auto race = run(field);
    // the town puts more on the women it knows: by this much more than by her chance on the winner
    const auto chance = chances(field);
    const auto known = [&](int who) { return 1 + (women[who]->Star ? STAR_KNOWN : 0) + (women[who]->Nickname.empty() ? 0 : NICKNAME_KNOWN); };
    double all = 0;
    for (int i = 0; i < FIELD; ++i) all += chance[i] * known(i);
    const int winner = race.order()[0];
    m_Wagers.push_back({league, big, known(winner) / all - 1, women[winner]->Name});
    return race;
}

void cRaces::learn(sRacer& racer, int place) {
    auto* her = girl(racer);
    double& known = her ? her->m_Racing.Experience : racer.Experience;
    known = std::min(100.0, known + experience_gain(known, place));
    racer.RacedWeek = this_week();
    ++racer.Starts;
    racer.Wins += place == 0;
    if (!her) return;
    ++her->m_Racing.Races;
    her->m_Racing.Wins += place == 0;
    if (owner(racer) == league::EOwner::PLAYER) g_Game->stable().raced(*her);
}

/// What the race did to her. `result` is there for a girl of the player.
void cRaces::hurt(sRacer& racer, int place, sResult* result) {
    auto* her = girl(racer);
    auto& stable = g_Game->stable();
    const double harness = result && stable.drive(*her).Harness ? stable::HARNESS : 1;
    if (!g_Dice.percent(100 * harness * wound_chance(result ? her->m_Racing.Effort : racer.Effort, place == 0))) return;
    if (result && g_Dice.percent(50)) {
        result->HorseHurt = true;
        result->Horse = stable.hurt(*her);
    } else if (result) {
        result->Wound.Wounded = true;
        gladiators::wound(*her, result->Wound);
    } else {
        racer.HealedWeek = this_week() + gladiators::WOUND_WEEKS + 1;
    }
}

std::string cRaces::tell_race(const std::vector<sRacer*>& women, const Field& field, const sRace& race, int who) const {
    std::stringstream ss;
    const auto chance = chances(field)[who];
    ss << "Strength " << std::lround(field[who].Strength) << ", " << data(field[who].Way).Driver << ", against ";
    for (int i = 0, others = 0; i < FIELD; ++i) {
        if (i == who) continue;
        ss << (others == 0 ? "" : others == 2 ? " and " : ", ") << women[i]->Name << " (" << std::lround(field[i].Strength) << ", "
           << data(field[i].Way).Name << ")";
        ++others;
    }
    ss << ". ";
    if (const long points = std::lround(advantage(field, who))) ss << "Her way of driving " << (points > 0 ? "gave her " : "cost her ") << std::abs(points) << " points. ";
    ss << "She had " << gladiators::percent_text(chance) << " to win.\n";

    static const char* where[] = {"At the start", "On the long straight", "In the turns", "On the home straight"};
    static const char* after[] = {" after the start", " on the long straight", " out of the turns", " at the finish"};
    const auto place = [&](int part) {
        const auto& order = race.After[part];
        return place_name(static_cast<int>(std::find(order.begin(), order.end(), who) - order.begin()));
    };
    ss << "She was " << place(0) << after[0] << ", " << place(1) << after[1] << ", " << place(2) << after[2] << " and " << place(3) << after[3] << ". ";

    ss << where[race.MomentPart] << " ";
    const std::string gained = race.Gained == who ? "she" : women[race.Gained]->Name;
    const std::string lost = race.Lost == who ? "her" : women[race.Lost]->Name;
    // the same for everybody who tells of this race
    switch ((women[race.Gained]->Id + women[race.Lost]->Id + this_week()) % 3) {
        case 0: ss << gained << " shot into a gap between two chariots and shut it in front of " << lost << "."; break;
        case 1: ss << "two wheels locked: " << gained << " tore free at once, and it held " << lost << " up."; break;
        default: ss << gained << " kept the inside line and forced " << lost << " out of it."; break;
    }
    ss << "\n";
    return ss.str();
}

void cRaces::round(const league::Present* present) {
    // who is wounded or does not come makes way for somebody from the qualification
    std::vector<sRacer*> candidates;
    for (auto* racer : sorted(QUALIFICATION)) if (comes(*racer, present)) candidates.push_back(racer);
    auto& transfers = g_Game->league().transfers();
    std::vector<sLineUp> heats;
    std::vector<const sRacer*> moved;       // by a bet of the houses: the race counts in their own league
    const auto run_heat = [&](int league, int number, const std::vector<sRacer*>& women) {
        Field field;
        const auto race = heat(women, field, league, false);
        for (int place = 0; place < FIELD; ++place) {
            const int who = race.order()[place];
            auto& racer = *women[who];
            const bool substitute = racer.League != league && !std::count(moved.begin(), moved.end(), &racer);
            const bool main = number == 0 && league < QUALIFICATION && racer.League == league;
            const int points = substitute ? 0 : POINTS[place] + (main ? MAIN_POINTS[place] : 0);
            if (!substitute) {
                racer.Points += racer.League < QUALIFICATION ? points : 0;
                ++racer.Places[place];
                racer.Form += static_cast<char>('1' + place);
                if (racer.Form.size() > league::RECENT) racer.Form.erase(0, 1);
                racer.Seasons[0] += points * RATING[racer.League];
            }
            sResult* result = nullptr;
            if (owner(racer) == league::EOwner::PLAYER) {
                result = &m_Results[racer.Girl];
                result->Costs = g_Game->stable().drive(*girl(racer)).cost();
                result->League = league;
                result->Heat = number;
                result->Substitute = substitute;
                result->Place = place;
                result->Points = points;
                result->First = girl(racer)->m_Racing.Races == 0;
                result->Text = tell_race(women, field, race, who);
                for (const auto* other : women) if (racer.Rival && other->Id == racer.Rival) result->Rival = other->Name;
                for (int behind = 0; behind < FIELD; ++behind) {
                    if (behind != place) transfers.fought(racer, *women[race.order()[behind]], behind > place, this_week());
                }
            }
            for (const auto* bet : houses::race_bets(this_week())) {
                if (!result || bet->Girl != racer.Girl) continue;
                for (int other = 0; other < FIELD; ++other) {
                    if (women[race.order()[other]]->Id != bet->Other) continue;
                    result->HouseWon = place < other;
                    result->House = houses::fought(*girl(racer), result->HouseWon);
                }
            }
            learn(racer, place);
            hurt(racer, place, result);
        }
        meet(women, race);
    };
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        auto women = sorted(league);
        for (auto*& racer : women) {
            if (comes(*racer, present)) continue;
            if (candidates.empty()) {
                racer = &newcomer(QUALIFICATION);
                continue;
            }
            const auto lucky = candidates.begin() + g_Dice.random(static_cast<int>(candidates.size()));
            racer = *lucky;
            candidates.erase(lucky);
        }
        for (std::size_t i = 0; i + FIELD <= women.size(); i += FIELD) {
            heats.push_back({league, static_cast<int>(i / FIELD), {women.begin() + static_cast<long>(i), women.begin() + static_cast<long>(i) + FIELD}});
        }
    }
    while (candidates.size() % FIELD) candidates.push_back(&newcomer(QUALIFICATION));
    for (std::size_t i = 0; i < candidates.size(); i += FIELD) {
        heats.push_back({QUALIFICATION, static_cast<int>(i / FIELD), {candidates.begin() + static_cast<long>(i), candidates.begin() + static_cast<long>(i) + FIELD}});
    }
    seat_bets(heats, moved);
    for (const auto& heat : heats) run_heat(heat.League, heat.Number, heat.Women);
}

/// Four heats, two of eight and a final: the first two go on.
/// The sixteen women of the big race, the best first.
std::vector<sRacer*> cRaces::big_field(const league::Present* present) {
    // the best of the leagues; if too few can come, more of the best ones
    std::vector<sRacer*> come[NUM_LEAGUES], field;
    for (int from = GOLD; from < NUM_LEAGUES; ++from) {
        for (auto* racer : sorted(from)) if (comes(*racer, present)) come[from].push_back(racer);
    }
    std::array<std::size_t, NUM_LEAGUES> places{};
    std::size_t taken = 0;
    for (int from = GOLD; from < QUALIFICATION; ++from) taken += places[from] = std::min<std::size_t>(BIG_PLACES[from], come[from].size());
    for (int from = GOLD; from < NUM_LEAGUES; ++from) {
        const auto more = std::min(BIG_FIELD - taken, come[from].size() - places[from]);
        places[from] += more;
        taken += more;
        field.insert(field.end(), come[from].begin(), come[from].begin() + static_cast<long>(places[from]));
    }
    return field;
}

/// Too many ways lead to the final to reckon it, so the race is run often. Nothing of it is left, not even a roll of the dice.
std::map<int, double> cRaces::title_chances() {
    constexpr int TIMES = 4000;
    start();
    std::map<int, double> result;
    const auto women = big_field(nullptr);
    if (women.size() < BIG_FIELD) return result;
    std::vector<sEntry> entries;
    for (const auto* racer : women) entries.push_back(entry(*racer));
    const cRng dice = g_Dice;
    for (int i = 0; i < TIMES; ++i) {
        std::vector<std::array<int, FIELD>> heats;
        for (int j = 0; j < 4; ++j) heats.push_back({j, 7 - j, 8 + j, 15 - j});
        while (true) {
            std::vector<int> next;
            int winner = 0;
            for (const auto& heat : heats) {
                Field field;
                for (int j = 0; j < FIELD; ++j) field[j] = entries[heat[j]];
                choose_ways(field);
                const auto race = run(field);
                winner = heat[race.order()[0]];
                next.push_back(winner);
                next.push_back(heat[race.order()[1]]);
            }
            if (heats.size() == 1) {
                result[women[winner]->Id] += 1.0 / TIMES;
                break;
            }
            heats.clear();
            for (std::size_t j = 0; j < next.size(); j += FIELD) heats.push_back({next[j], next[j + 1], next[j + 2], next[j + 3]});
        }
    }
    g_Dice = dice;
    return result;
}

void cRaces::big(const league::Present* present) {
    auto& league = g_Game->league();
    m_Big = {};
    m_Big.Season = league.season();
    m_Big.Organiser = league.organiser();
    auto field = big_field(present);
    while (field.size() < BIG_FIELD) field.push_back(&newcomer(QUALIFICATION));

    std::vector<std::vector<sRacer*>> heats;
    for (int i = 0; i < 4; ++i) heats.push_back({field[i], field[7 - i], field[8 + i], field[15 - i]});
    static const char* rounds[] = {"The first round: ", "The second round: ", "The final: "};
    for (int round = 0; round < 3; ++round) {
        std::vector<std::vector<sRacer*>> next;
        for (std::size_t number = 0; number < heats.size(); ++number) {
            const auto& women = heats[number];
            Field entries;
            const auto race = heat(women, entries, GOLD, true);
            sHeatNote note;
            note.Round = round;
            if (number % 2 == 0) next.emplace_back();
            for (int place = 0; place < FIELD; ++place) {
                const int who = race.order()[place];
                auto& racer = *women[who];
                note.Names[place] = racer.Name;
                note.Own[place] = owner(racer) == league::EOwner::PLAYER;
                const bool goes_on = round < 2 && place < 2;
                // the places of the final, then who went out in the second round and who in the first
                const int prize = round == 2 ? place : 5 - round;
                sResult* result = nullptr;
                if (note.Own[place]) {
                    result = &m_Results[racer.Girl];
                    result->First |= girl(racer)->m_Racing.Races == 0;
                    result->Costs = g_Game->stable().drive(*girl(racer)).cost();
                    result->League = racer.League;
                    result->Place = place;
                    result->Heat = round;
                    result->Text += rounds[round] + tell_race(women, entries, race, who);
                    if (!goes_on) result->Prize = PRIZES[prize];
                }
                learn(racer, place);
                if (goes_on) {
                    next.back().push_back(&racer);
                } else {
                    racer.Seasons[0] += BIG_RATING[prize];
                    hurt(racer, place, result);
                }
                if (round < 2 || place > 0) continue;
                m_Big.Champion = racer.Name;
                league.add_legend(league::sLegend::RACE_CHAMPION, -racer.Id, racer.full_name(),
                                  std::string("won the big race of ") + league::organiser_name(m_Big.Organiser), note.Own[place]);
                m_Big.Own = note.Own[place];
                if (result) result->Champion = true;
            }
            m_Big.Heats.push_back(std::move(note));
        }
        heats = std::move(next);
    }
    m_News.push_back(m_Big.Champion + " has won the big race of " + league::organiser_name(m_Big.Organiser) + ".");
    if (!m_Big.Own) {
        g_Game->push_message(m_News.back(), COLOR_NEUTRAL);
        return;
    }
    for (const auto& [id, result] : m_Results) {
        if (!result.Champion) continue;
        for (auto& [number, racer] : m_Racers) {
            if (racer.Girl != id) continue;
            league.thank(m_Big.Organiser, *girl(racer), "the big race");
            league.transfers().won_cup(racer, *girl(racer), this_week());
        }
    }
    league.double_laurel();
}

// ---------------------------------------------------------------------------------------------------------------------
//  The end of the week
// ---------------------------------------------------------------------------------------------------------------------
/// She starts in the other league with as many points as the woman at this part of its table, from below.
void cRaces::move(sRacer& racer, int league, double quantile) {
    racer.Points = 0;
    racer.Places = {};
    if (league != QUALIFICATION) {
        if (const auto women = sorted(league); !women.empty()) {
            racer.Points = women[static_cast<std::size_t>((women.size() - 1) * (1 - quantile))]->Points;
        }
    }
    racer.Form.clear();
    racer.League = league;
    racer.Weeks = 0;
}

/// The best of the league below and the last of this one change places.
void cRaces::exchange(int upper) {
    auto up = sorted(upper + 1), down = sorted(upper);
    std::reverse(down.begin(), down.end());
    // who does not race does not move up
    up.erase(std::remove_if(up.begin(), up.end(), [&](const sRacer* racer) {
        return this_week() - racer->RacedWeek > league::QUALIFYING_WEEKS || (upper + 1 == QUALIFICATION && !qualified(*racer));
    }), up.end());
    const std::size_t count = std::min({static_cast<std::size_t>(league::MOVES[upper]), up.size(), down.size()});
    for (std::size_t i = 0; i < count; ++i) {
        move(*up[i], upper, 0.25);
        move(*down[i], upper + 1, 0.5);
        if (owner(*up[i]) == league::EOwner::PLAYER) tell(up[i]->Name + " has moved up into the " + league::name(upper) + " of the races.");
        if (owner(*down[i]) == league::EOwner::PLAYER) {
            tell(down[i]->Name + " has gone down into the " + league::name(upper + 1) + " of the races.");
        }
    }
}

void cRaces::refill() {
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        while (static_cast<int>(sorted(league).size()) < PLACES[league]) {
            sRacer* next = nullptr;
            for (auto* racer : sorted(league + 1)) {
                if (this_week() - racer->RacedWeek > league::QUALIFYING_WEEKS || (league + 1 == QUALIFICATION && !qualified(*racer))) continue;
                next = racer;
                break;
            }
            if (!next) {
                move(newcomer(league), league, 0.25);
                continue;
            }
            move(*next, league, 0.25);
            if (owner(*next) == league::EOwner::PLAYER) {
                tell(next->Name + " has moved up into the " + league::name(league) + " of the races: there was a place free.");
            }
        }
    }
    int candidates = 0;
    for (const auto& [id, racer] : m_Racers) candidates += racer.League == QUALIFICATION && owner(racer) != league::EOwner::PLAYER;
    for (; candidates < LEAST_CANDIDATES; ++candidates) newcomer(QUALIFICATION);
}

void cRaces::season_ends() {
    // some of the women of the town have had enough, and others come
    for (int i = 0; i < RETIRE; ++i) {
        std::vector<std::pair<int, int>> women;
        for (const auto& [id, racer] : m_Racers) if (!racer.Girl && !racer.Star && racer.League < QUALIFICATION) women.emplace_back(id, racer.League);
        if (women.empty()) break;
        const auto [id, league] = women[g_Dice.random(static_cast<int>(women.size()))];
        m_Racers.erase(id);
        newcomer(league);
    }
    for (auto& [id, racer] : m_Racers) {
        racer.Points = 0;
        racer.Places = {};
        std::rotate(racer.Seasons.begin(), racer.Seasons.end() - 1, racer.Seasons.end());
        racer.Seasons[0] = 0;
    }
}

void cRaces::week_end() {
    play_out();
    const sRaceDice dice(m_Dice, m_Rolling);
    m_Played = false;
    m_Wagers.clear();
    m_Results.clear();
    drop_gone();
    rivals_train();

    // the qualification: who does not succeed gives up sooner or later, and others try it
    for (auto it = m_Racers.begin(); it != m_Racers.end();) {
        auto& racer = it->second;
        bool leaves = false;
        if (racer.League == QUALIFICATION && ++racer.Weeks >= league::PATIENCE) {
            if (!racer.Girl) leaves = !racer.Star && !g_Dice.percent(STAYS);
            else if (owner(racer) == league::EOwner::PLAYER) leaves = this_week() - racer.RacedWeek > league::PATIENCE && !planned(*girl(racer));
        }
        it = leaves ? m_Racers.erase(it) : std::next(it);
    }

    const int round = g_Game->league().round();
    if (round <= league::ROUNDS && round % league::QUALIFYING_WEEKS == 0) exchange(BRONZE);
    if (round == league::ROUNDS / 2 || round > league::ROUNDS) {
        exchange(GOLD);
        exchange(SILVER);
    }
    if (round > league::ROUNDS) season_ends();
    rivals_enter(false);
    sign_up();
    refill();
    stories();
}

// ---------------------------------------------------------------------------------------------------------------------
//  The stories of the player's women
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    constexpr int NICKNAMES_EACH = 5;
    /// What the crowd calls her, by her way of driving.
    constexpr const char* NICKNAMES[NUM_WAYS][NICKNAMES_EACH] = {
            {"the Arrow", "the Comet", "the First Light", "the Runaway", "the North Wind"},
            {"the Shadow", "the Patient", "the Long Road", "the Grey Rider", "the Hawk"},
            {"the Needle's Eye", "the Gatekeeper", "the Razor", "the Inner Line", "the Cat"},
            {"the Late Storm", "the Last Word", "the Thunderbolt", "the Evening Star", "the Avalanche"},
    };

    const patrons::sPatron* noble(int index) { return patrons::cPatrons::patron(index); }
}

const sRacer* cRaces::rival(const sRacer& racer) const { return racer.Rival ? find(racer.Rival) : nullptr; }

std::string cRaces::story(const sRacer& racer) const {
    const auto* famous = racer.Star ? star(racer.Name) : nullptr;
    return famous ? famous->Story : "";
}

/// What a race makes of each two women in it for each other, if one of them is the player's.
void cRaces::meet(const std::vector<sRacer*>& women, const sRace& race) {
    const auto& order = race.order();
    for (int place = 0; place < FIELD; ++place) {
        auto& racer = *women[order[place]];
        if (owner(racer) != league::EOwner::PLAYER) continue;
        for (int others = 0; others < FIELD; ++others) {
            if (others == place) continue;
            const auto& other = *women[order[others]];
            auto& past = racer.Past[other.Id];
            ++(place < others ? past.Wins : past.Losses);
            const int lead = past.Wins - past.Losses;
            if (racer.Rival == other.Id) {
                racer.RivalWeek = this_week();
                if (std::abs(lead) < RIVALS_SETTLED) continue;
                racer.Rival = 0;
                tell(lead > 0 ? racer.Name + " has left her rival " + other.Name + " behind for good. The quarrel is over."
                              : other.Name + " has left her rival " + racer.Name + " behind for good. The quarrel is over.");
            } else if (!racer.Rival && past.Wins + past.Losses >= RIVALS_FROM && std::min(past.Wins, past.Losses) >= RIVALS_BEATEN &&
                       std::abs(lead) <= RIVALS_CLOSE && !std::count(racer.Terms.Friends.begin(), racer.Terms.Friends.end(), other.Id)) {
                racer.Rival = other.Id;
                racer.RivalWeek = this_week();
                // two women of the player tell it once
                if (other.Rival != racer.Id) {
                    tell(racer.Name + " and " + other.Name + " have raced against each other " + std::to_string(past.Wins + past.Losses) +
                         " times, and neither is the better one. They are rivals now, and the crowd pays a quarter more when both are in a race.");
                }
            }
        }
    }
}

int cRaces::patron_pay(const sRacer& racer) const {
    const auto* patron = noble(racer.Patron);
    if (!patron || racer.League > SILVER) return 0;
    return static_cast<int>(std::lround(patron->Budget * league::PATRON_PAY[racer.League] / 1000.0)) * 10;
}

int cRaces::patrons_pay(cBuilding& building) {
    int gold = 0;
    building.girls().apply([&](sGirl& girl) {
        const auto* racer = find(girl);
        const int pay = racer ? patron_pay(*racer) : 0;
        if (pay <= 0) return;
        gold += pay;
        girl.AddMessage("Her patron at the races, " + noble(racer->Patron)->Name + ", paid " + std::to_string(pay) + " gold for her this week.",
                        EImageBaseType::PROFILE, EVENT_SUMMARY);
    });
    return gold;
}

void cRaces::find_patron(sRacer& racer) {
    const auto& form = racer.Form;
    if (racer.League > SILVER || form.size() < 3 || std::count_if(form.end() - 3, form.end(), [](char place) { return place <= '2'; }) < 2) return;
    int patrons = 0;
    std::vector<int> taken;
    for (const auto& [id, other] : m_Racers) {
        if (other.Patron < 0) continue;
        ++patrons;
        taken.push_back(other.Patron);
    }
    for (const auto& [id, fighter] : g_Game->league().fighters()) if (fighter.Patron >= 0) taken.push_back(fighter.Patron);
    if (patrons >= (arena::any_has(arena::BOXES) ? 2 : 1) || !g_Dice.percent(league::PATRON_CHANCE)) return;
    std::vector<int> fans;
    for (int i = 0; i < static_cast<int>(patrons::all().size()); ++i) {
        const auto& likes = noble(i)->Drivers;
        if (std::count(likes.begin(), likes.end(), way(racer)) && !std::count(taken.begin(), taken.end(), i) && !g_Game->patrons().engaged(i)) fans.push_back(i);
    }
    if (fans.empty()) return;
    racer.Patron = fans[g_Dice.random(static_cast<int>(fans.size()))];
    tell(noble(racer.Patron)->Name + " likes the way in which " + racer.Name + " drives and has become her patron: " + std::to_string(patron_pay(racer)) +
         " gold a week, as long as she stays in the gold or the silver league and is not the third or the last " + std::to_string(PATRON_BEHIND) + " times in a row.");
}

void cRaces::stories() {
    for (auto& [id, racer] : m_Racers) {
        if (owner(racer) != league::EOwner::PLAYER) {
            // she has another owner now
            racer.Patron = -1;
            racer.Rival = 0;
            racer.Past.clear();
            continue;
        }
        sGirl& her = *girl(racer);
        for (auto it = racer.Past.begin(); it != racer.Past.end();) it = m_Racers.count(it->first) ? std::next(it) : racer.Past.erase(it);
        if (racer.Rival && !m_Racers.count(racer.Rival)) racer.Rival = 0;

        if (racer.League <= SILVER) ++racer.HighWeeks;
        if (racer.Nickname.empty() && (racer.League == GOLD || racer.HighWeeks >= league::NICKNAME_WEEKS)) {
            racer.Nickname = NICKNAMES[way(racer)][gladiators::lot(her) % NICKNAMES_EACH];
            her.fame(league::NICKNAME_FAME);
            tell("The crowd of the races has given " + racer.Name + " a name of her own: " + racer.Nickname + ".");
        }

        if (racer.Patron < 0) {
            find_patron(racer);
            continue;
        }
        const std::string patron = noble(racer.Patron) ? noble(racer.Patron)->Name : "";
        const auto& form = racer.Form;
        const bool beaten = form.size() >= PATRON_BEHIND && std::all_of(form.end() - PATRON_BEHIND, form.end(), [](char place) { return place > '2'; });
        if (patron.empty() || racer.League > SILVER || beaten) {
            racer.Patron = -1;
            tell(patron + " is no longer the patron of " + racer.Name + (beaten ? ": she was the third or the last " + std::to_string(PATRON_BEHIND) + " times in a row."
                                                                                : ": she has gone down into the " + std::string(league::name(racer.League)) + "."));
        } else if (!gladiators::wounded(her) && g_Dice.percent(league::PATRON_SHOW)) {
            g_Game->factions().change(factions::EFaction::NOBILITY, league::PATRON_NOBILITY, "a drive with your racer");
            her.fame(2);
            tell(patron + " had " + racer.Name + " drive the guests of a ball through the park. The nobility liked it.");
        }
    }
}

std::string cRaces::why_not_retire(const sGirl& girl) const {
    if (girl.m_Racing.Retired) return "She has ended her career.";
    if (!find(girl)) return "She does not race in the league.";
    const int experience = static_cast<int>(girl.m_Racing.Experience);
    if (experience < league::RETIRE_FROM) {
        return "A career ends with honours from an experience of " + std::to_string(league::RETIRE_FROM) + ". She has " + std::to_string(experience) + ".";
    }
    if (gladiators::wounded(girl)) return "She is wounded. Her last race has to wait.";
    return "";
}

int cRaces::farewell(const sGirl& girl) const {
    const auto* her = find(girl);
    return her ? RETIRE_RACES * PAY[her->League][0] : 0;
}

std::string cRaces::retire(sGirl& girl) {
    if (const auto why_not = why_not_retire(girl); !why_not.empty()) return why_not;
    const auto& her = *get(girl);
    const int gold = farewell(girl), id = her.Id;
    g_Game->league().add_legend(league::sLegend::RACE_RETIRED, -id, her.full_name(), "retired from the " + std::string(league::name(her.League)) + " of the races, " +
                                std::to_string(her.Wins) + " of " + std::to_string(her.Starts) + " won", true);
    const std::string text = her.full_name() + " raced for the last time, and the whole town came to see it. It brought " + std::to_string(gold) +
                             " gold, and her name is in the hall of fame. Her horses go back to your stables. Now she can be the announcer of your arena, "
                             "a guard, your own bodyguard, or a recruiter.";
    m_Racers.erase(id);
    for (auto& [other, racer] : m_Racers) if (racer.Rival == id) racer.Rival = 0;
    g_Game->gold().misc_credit(gold);
    g_Game->stable().release(girl);
    girl.fame(league::RETIRE_FAME);
    girl.gain_trait(traits::ARENA_LEGEND);
    girl.m_Racing.Retired = true;
    girl.m_Gladiator.Retired = true;            // the town treats her like a veteran of the sand
    if (girl.m_DayJob == JOB_RACER) girl.m_DayJob = JOB_RESTING;
    return text;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    template<class Container> std::string numbers(const Container& list) {
        std::stringstream ss;
        for (const auto number : list) ss << (ss.tellp() > 0 ? " " : "") << number;
        return ss.str();
    }

    template<class Container> void read(const tinyxml2::XMLElement& el, const char* attribute, Container& list) {
        std::istringstream words(el.Attribute(attribute) ? el.Attribute(attribute) : "");
        for (auto& number : list) if (!(words >> number)) number = 0;
    }

    std::string text_of(const tinyxml2::XMLElement& el, const char* attribute) { return el.Attribute(attribute) ? el.Attribute(attribute) : ""; }

    constexpr const char* NAMES[FIELD] = {"First", "Second", "Third", "Fourth"};
}

void cRaces::save(tinyxml2::XMLElement& el) const {
    if (m_Racers.empty()) return;
    el.SetAttribute("NextId", m_NextId);
    if (m_Stars) el.SetAttribute("Stars", true);
    for (const auto& [id, racer] : m_Racers) {
        auto& node = PushNewElement(el, "Racer");
        node.SetAttribute("Id", id);
        node.SetAttribute("Name", racer.Name.c_str());
        if (racer.Girl) {
            node.SetAttribute("Girl", std::to_string(racer.Girl).c_str());
        } else {
            node.SetAttribute("Skills", racer.Skills);
            node.SetAttribute("Experience", racer.Experience);
            node.SetAttribute("Parts", numbers(racer.Parts).c_str());
            if (!racer.Owner.empty()) node.SetAttribute("Owner", racer.Owner.c_str());
        }
        node.SetAttribute("Horses", racer.Horses);
        node.SetAttribute("Chariot", racer.Chariot);
        node.SetAttribute("Harmony", racer.Harmony);
        if (racer.Effort) node.SetAttribute("Effort", racer.Effort);
        node.SetAttribute("League", racer.League);
        if (racer.Points) node.SetAttribute("Points", racer.Points);
        node.SetAttribute("Places", numbers(racer.Places).c_str());
        if (!racer.Form.empty()) node.SetAttribute("Form", racer.Form.c_str());
        if (racer.rating()) node.SetAttribute("Seasons", numbers(racer.Seasons).c_str());
        if (racer.Weeks) node.SetAttribute("Weeks", racer.Weeks);
        if (racer.RacedWeek >= 0) node.SetAttribute("RacedWeek", racer.RacedWeek);
        if (racer.HealedWeek) node.SetAttribute("HealedWeek", racer.HealedWeek);
        if (racer.Starts) node.SetAttribute("Races", racer.Starts);
        if (racer.Wins) node.SetAttribute("Wins", racer.Wins);
        racer.save_story(node);
    }
    if (m_Big.Heats.empty()) return;
    auto& big = PushNewElement(el, "BigRace");
    big.SetAttribute("Season", m_Big.Season);
    big.SetAttribute("Organiser", m_Big.Organiser);
    big.SetAttribute("Champion", m_Big.Champion.c_str());
    big.SetAttribute("Own", m_Big.Own);
    for (const auto& heat : m_Big.Heats) {
        auto& node = PushNewElement(big, "Heat");
        node.SetAttribute("Round", heat.Round);
        for (int i = 0; i < FIELD; ++i) node.SetAttribute(NAMES[i], heat.Names[i].c_str());
        node.SetAttribute("Own", numbers(heat.Own).c_str());
    }
}

void cRaces::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    m_Stars = el->BoolAttribute("Stars", false);
    for (const auto& node : IterateChildElements(*el, "Racer")) {
        sRacer racer;
        racer.Id = node.IntAttribute("Id", 0);
        if (racer.Id <= 0) continue;
        racer.Name = text_of(node, "Name");
        racer.Girl = node.Unsigned64Attribute("Girl", 0);
        racer.Skills = node.DoubleAttribute("Skills", 0);
        racer.Experience = node.DoubleAttribute("Experience", 0);
        read(node, "Parts", racer.Parts);
        racer.Owner = text_of(node, "Owner");
        racer.Horses = node.DoubleAttribute("Horses", RENTED_HORSES);
        racer.Chariot = node.DoubleAttribute("Chariot", RENTED_CHARIOT);
        racer.Harmony = node.DoubleAttribute("Harmony", 0);
        racer.Effort = std::clamp<int>(node.IntAttribute("Effort", NORMAL), CAREFUL, ALL_OUT);
        racer.League = std::clamp<int>(node.IntAttribute("League", QUALIFICATION), GOLD, QUALIFICATION);
        racer.Points = node.IntAttribute("Points", 0);
        read(node, "Places", racer.Places);
        for (const char place : text_of(node, "Form")) if (place >= '1' && place < '1' + FIELD) racer.Form += place;
        read(node, "Seasons", racer.Seasons);
        racer.Weeks = node.IntAttribute("Weeks", 0);
        racer.RacedWeek = node.IntAttribute("RacedWeek", -1);
        racer.HealedWeek = node.IntAttribute("HealedWeek", 0);
        racer.Starts = node.IntAttribute("Races", 0);
        racer.Wins = node.IntAttribute("Wins", 0);
        racer.load_story(node);
        m_NextId = std::max(m_NextId, racer.Id + 1);
        m_Racers[racer.Id] = std::move(racer);
    }
    m_NextId = std::max(m_NextId, el->IntAttribute("NextId", 1));
    const auto* big = el->FirstChildElement("BigRace");
    if (!big) return;
    m_Big.Season = big->IntAttribute("Season", 0);
    m_Big.Organiser = big->IntAttribute("Organiser", league::CITY_HALL);
    m_Big.Champion = text_of(*big, "Champion");
    m_Big.Own = big->BoolAttribute("Own", false);
    for (const auto& node : IterateChildElements(*big, "Heat")) {
        sHeatNote heat;
        heat.Round = node.IntAttribute("Round", 0);
        for (int i = 0; i < FIELD; ++i) heat.Names[i] = text_of(node, NAMES[i]);
        std::array<int, FIELD> own{};
        read(node, "Own", own);
        for (int i = 0; i < FIELD; ++i) heat.Own[i] = own[i] != 0;
        m_Big.Heats.push_back(std::move(heat));
    }
}
} // namespace races

void sRacing::save(tinyxml2::XMLElement& girl) const {
    // most girls never drive a chariot
    if (Way < 0 && Experience <= 0 && Effort == 0 && Races == 0 && !Retired) return;
    auto& element = PushNewElement(girl, "Racing");
    if (Way >= 0) element.SetAttribute("Way", Way);
    if (Experience > 0) element.SetAttribute("Experience", Experience);
    if (Effort) element.SetAttribute("Effort", Effort);
    if (Races) element.SetAttribute("Races", Races);
    if (Wins) element.SetAttribute("Wins", Wins);
    if (Retired) element.SetAttribute("Retired", true);
}

void sRacing::load(const tinyxml2::XMLElement& girl) {
    *this = sRacing{};
    const auto* element = girl.FirstChildElement("Racing");
    if (!element) return;
    Way = std::clamp<int>(element->IntAttribute("Way", -1), -1, races::NUM_WAYS - 1);
    Experience = std::clamp(element->DoubleAttribute("Experience", 0), 0.0, 100.0);
    Effort = std::clamp<int>(element->IntAttribute("Effort", 0), races::CAREFUL, races::ALL_OUT);
    Races = std::max(0, element->IntAttribute("Races", 0));
    Wins = std::max(0, element->IntAttribute("Wins", 0));
    Retired = element->BoolAttribute("Retired", false);
}
