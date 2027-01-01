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
#include "IGame.h"
#include "Stable.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cRival.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/constants.h"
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
    constexpr int FAVOURITES = 9;                           ///< in the first gold league, a little better than the others
    constexpr double FAVOURITE_SKILLS = 4;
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

    /// The same woman for the league of the fights, which knows where every girl is.
    league::sFighter as_fighter(const sRacer& racer) {
        league::sFighter result;
        result.Kind = racer.Girl ? league::EKind::GIRL : league::EKind::WOMAN;
        result.Girl = racer.Girl;
        result.Owner = racer.Owner;
        return result;
    }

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
    return gladiators::is_fight(stamina::planned(girl, true)) ? "${name} fights at night. A woman of the arena either races or fights." : "";
}

std::string why_not_fight(const sGirl& girl) {
    return stamina::planned(girl, false) == JOB_RACER ? "${name} races by day. A woman of the arena either races or fights." : "";
}

double sRacer::average() const { return average_of(Form); }

int sRacer::rating() const { return std::accumulate(Seasons.begin(), Seasons.end(), 0); }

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
league::EOwner cRaces::owner(const sRacer& racer) const { return g_Game->league().owner(as_fighter(racer)); }

std::string cRaces::owner_text(const sRacer& racer) const { return g_Game->league().owner_text(as_fighter(racer)); }

sGirl* cRaces::girl(const sRacer& racer) const { return racer.Girl ? g_Game->league().girl(as_fighter(racer)) : nullptr; }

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

std::vector<sHeat> cRaces::heats(int league) {
    start();
    std::vector<sHeat> result;
    if (g_Game->league().cup_week()) return result;
    std::vector<int> women;
    for (const auto* racer : sorted(league)) {
        const bool races = comes(*racer, nullptr);
        if (races || league != QUALIFICATION) women.push_back(races ? racer->Id : 0);
    }
    while (women.size() % FIELD) women.push_back(0);
    for (std::size_t i = 0; i < women.size(); i += FIELD) result.push_back({{women.begin() + i, women.begin() + i + FIELD}});
    return result;
}

std::pair<int, sHeat> cRaces::heat_of(const sRacer& racer) {
    const auto all = heats(racer.League);
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (std::count(all[i].Women.begin(), all[i].Women.end(), racer.Id)) return {static_cast<int>(i), all[i]};
    }
    return {-1, {}};
}

double cRaces::chance(const sRacer& racer, const sHeat& heat) const {
    Field field;
    int hers = -1;
    double candidates = 0;
    int count = 0;
    for (const auto& [id, other] : m_Racers) {
        if (other.League != QUALIFICATION) continue;
        candidates += strength(other).total();
        ++count;
    }
    for (int i = 0; i < FIELD && i < static_cast<int>(heat.Women.size()); ++i) {
        const auto* other = find(heat.Women[i]);
        if (other) field[i] = entry(*other);
        else field[i].Strength = count ? candidates / count : 1;
        if (other && other->Id == racer.Id) hers = i;
    }
    if (hers < 0) return 0;
    choose_ways(field);
    return chances(field)[hers];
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
    m_Results.clear();
    m_Big = {};
    m_News.clear();
    cRng dice = g_Dice;         // the game goes on as if there were no races, and the fights roll other dice
    dice.random(1 << 30);
    m_Dice.seed(static_cast<unsigned>(dice.random(1 << 30)));
}

/// The races begin when somebody wants to know about them, in a new game or in one from before them.
void cRaces::start() {
    g_Game->league().fighters();        // the league of the fights counts the rounds
    if (!m_Racers.empty()) return;
    const sRaceDice dice(m_Dice, m_Rolling);
    for (int i = 0; i < FAVOURITES; ++i) {
        auto& best = newcomer(GOLD);
        best.Skills = std::min(98.0, best.Skills + FAVOURITE_SKILLS);
    }
    rivals_enter(true);
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        for (int women = static_cast<int>(sorted(league).size()); women < PLACES[league]; ++women) newcomer(league);
    }
    for (int i = 0; i < LEAST_CANDIDATES; ++i) newcomer(QUALIFICATION);
    sign_up();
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

sRace cRaces::heat(const std::vector<sRacer*>& women, Field& field) {
    for (int i = 0; i < FIELD; ++i) field[i] = entry(*women[i]);
    choose_ways(field);
    return run(field);
}

void cRaces::learn(sRacer& racer, int place) {
    auto* her = girl(racer);
    double& known = her ? her->m_Racing.Experience : racer.Experience;
    known = std::min(100.0, known + experience_gain(known, place));
    racer.RacedWeek = this_week();
    ++racer.Races;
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
    const auto run_heat = [&](int league, int number, const std::vector<sRacer*>& women) {
        Field field;
        const auto race = heat(women, field);
        const bool main = number == 0 && league < QUALIFICATION;
        for (int place = 0; place < FIELD; ++place) {
            const int who = race.order()[place];
            auto& racer = *women[who];
            const bool substitute = racer.League != league;
            const int points = substitute ? 0 : POINTS[place] + (main ? MAIN_POINTS[place] : 0);
            if (!substitute) {
                racer.Points += league < QUALIFICATION ? points : 0;
                ++racer.Places[place];
                racer.Form += static_cast<char>('1' + place);
                if (racer.Form.size() > league::RECENT) racer.Form.erase(0, 1);
                racer.Seasons[0] += points * RATING[league];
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
            }
            learn(racer, place);
            hurt(racer, place, result);
        }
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
            run_heat(league, static_cast<int>(i / FIELD), {women.begin() + i, women.begin() + i + FIELD});
        }
    }
    while (candidates.size() % FIELD) candidates.push_back(&newcomer(QUALIFICATION));
    for (std::size_t i = 0; i < candidates.size(); i += FIELD) {
        run_heat(QUALIFICATION, static_cast<int>(i / FIELD), {candidates.begin() + i, candidates.begin() + i + FIELD});
    }
}

/// Four heats, two of eight and a final: the first two go on.
void cRaces::big(const league::Present* present) {
    auto& league = g_Game->league();
    m_Big = {};
    m_Big.Season = league.season();
    m_Big.Organiser = league.organiser();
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
    while (field.size() < BIG_FIELD) field.push_back(&newcomer(QUALIFICATION));

    std::vector<std::vector<sRacer*>> heats;
    for (int i = 0; i < 4; ++i) heats.push_back({field[i], field[7 - i], field[8 + i], field[15 - i]});
    static const char* rounds[] = {"The first round: ", "The second round: ", "The final: "};
    for (int round = 0; round < 3; ++round) {
        std::vector<std::vector<sRacer*>> next;
        for (std::size_t number = 0; number < heats.size(); ++number) {
            const auto& women = heats[number];
            Field entries;
            const auto race = heat(women, entries);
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
        for (const auto& [number, racer] : m_Racers) if (racer.Girl == id) league.thank(m_Big.Organiser, *girl(racer), "the big race");
    }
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
        for (const auto& [id, racer] : m_Racers) if (!racer.Girl && racer.League < QUALIFICATION) women.emplace_back(id, racer.League);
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
    m_Results.clear();
    drop_gone();
    rivals_train();

    // the qualification: who does not succeed gives up sooner or later, and others try it
    for (auto it = m_Racers.begin(); it != m_Racers.end();) {
        auto& racer = it->second;
        bool leaves = false;
        if (racer.League == QUALIFICATION && ++racer.Weeks >= league::PATIENCE) {
            if (!racer.Girl) leaves = !g_Dice.percent(STAYS);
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
        if (racer.Races) node.SetAttribute("Races", racer.Races);
        if (racer.Wins) node.SetAttribute("Wins", racer.Wins);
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
        racer.Races = node.IntAttribute("Races", 0);
        racer.Wins = node.IntAttribute("Wins", 0);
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
    if (Way < 0 && Experience <= 0 && Effort == 0 && Races == 0) return;
    auto& element = PushNewElement(girl, "Racing");
    if (Way >= 0) element.SetAttribute("Way", Way);
    if (Experience > 0) element.SetAttribute("Experience", Experience);
    if (Effort) element.SetAttribute("Effort", Effort);
    if (Races) element.SetAttribute("Races", Races);
    if (Wins) element.SetAttribute("Wins", Wins);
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
}
