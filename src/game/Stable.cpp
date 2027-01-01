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

#include "Stable.h"
#include <algorithm>
#include <cmath>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "Gladiators.h"
#include "League.h"
#include "Stamina.h"
#include "Transfers.h"
#include "IGame.h"
#include "Races.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "cRng.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace stable {
namespace {
    constexpr double PAY_PER_POINT = 1.4, IN_THE_ACCOUNTS = 0.75;   ///< as for the kit of the fighters (ArenaKit.cpp)
    constexpr int MOST_PAY = 100;
    constexpr int SETTLED = 6;              ///< races before the next horse of a pair is changed without asking
    constexpr int BETTER = 3;               ///< a free horse must be so much better for that

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    template<class F> void visit_girls(F function) {
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (!girl.is_dead()) function(girl); });
        }
    }

    sGirl* find_girl(std::uint64_t id) {
        sGirl* result = nullptr;
        visit_girls([&](sGirl& girl) { if (girl.GetID() == id) result = &girl; });
        return result;
    }

    cBuilding* an_arena() {
        for (const auto& building : g_Game->buildings().buildings()) if (building->type() == BuildingType::ARENA) return building.get();
        return nullptr;
    }

    std::string a_name(const std::vector<sHorse>& taken) {
        static const char* names[] = {
                "Storm", "Ash", "Ember", "Thistle", "Comet", "Juniper", "Sable", "Willow", "Hazel", "Falcon", "Briar", "Copper",
                "Midnight", "Saffron", "Tempest", "Clover", "Onyx", "Marigold", "Raven", "Bramble", "Frost", "Chestnut", "Zephyr",
                "Nettle", "Amber", "Shadow", "Heron", "Sorrel", "Flint", "Poppy", "Thunder", "Ivory", "Magpie", "Rowan", "Dusk",
                "Cinnamon", "Gale", "Pepper", "Lark", "Bronze", "Mist", "Acorn", "Blaze", "Swallow", "Cobalt", "Fennel", "Echo",
                "Russet"};
        constexpr int COUNT = sizeof names / sizeof *names;
        const int first = g_Dice.random(COUNT);
        for (int i = 0; i < COUNT; ++i) {
            const std::string name = names[(first + i) % COUNT];
            if (std::none_of(taken.begin(), taken.end(), [&](const sHorse& horse) { return horse.Name == name; })) return name;
        }
        return std::string(names[first]) + " the Younger";
    }

    double price(double quality) { return 400 * std::pow(2.0, (quality - 45) / 10); }

    bool is_team_healthy(const std::vector<const sHorse*>& horses) {
        int fit = 0;
        for (const auto* horse : horses) fit += !horse->Spare && !horse->hurt();
        return fit == 2;
    }
}

const sBreed& breed(int breed) {
    static const sBreed all[NUM_BREEDS] = {{"rented horse", 0, RENTED_QUALITY, RENTED_QUALITY}, {"sound horse", 800, 52, 58}, {"fine horse", 1600, 62, 65}};
    return all[std::clamp<int>(breed, NO_BREED, FINE)];
}

const sGear& gear(int what) {
    static const sGear all[NUM_GEAR] = {{"better chariot", JOB_BLACKSMITH, 600, 180, 52}, {"harness", JOB_COBBLER, 400, 120, 35}};
    return all[std::clamp<int>(what, CHARIOT, HARNESS_GEAR)];
}

double pair_quality(double first, double second) { return (first + second) / 2 - UNEVEN * std::abs(first - second); }

bool sHorse::hurt() const { return HealedWeek > this_week(); }

int sHorse::worth() const {
    // half of it goes in the three years of its service
    const double age = 1 - 0.5 * std::min(1.0, Weeks / static_cast<double>(SERVICE));
    return std::min(MOST_WORTH, static_cast<int>(price(Quality) * age * SELL_PERCENT / 100));
}

std::string sHorse::text() const { return Name + " " + std::to_string(std::lround(Quality)); }

int sDrive::cost() const {
    return (Horses.empty() ? RENT : Horses.size() == 1 ? RENT_ONE : 0) + REPAIRS + Chariot;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who has what
// ---------------------------------------------------------------------------------------------------------------------
void cStable::reset() { *this = cStable{}; }

sHorse* cStable::get(int id) {
    for (auto& horse : m_Horses) if (horse.Id == id) return &horse;
    return nullptr;
}

const sHorse* cStable::find(int id) const { return const_cast<cStable*>(this)->get(id); }

sTeam* cStable::get_team(std::uint64_t girl) {
    for (auto& team : m_Teams) if (team.Girl == girl) return &team;
    return nullptr;
}

sTeam& cStable::make_team(const sGirl& girl) {
    if (auto* team = get_team(girl.GetID())) return *team;
    sTeam team;
    team.Girl = girl.GetID();
    // the best chariot and the harness that nobody uses
    for (int step = STEPS; step > 1; --step) {
        if (m_Chariots[step] == 0) continue;
        --m_Chariots[step];
        team.Chariot = step;
        break;
    }
    if (m_Harness > 0) {
        --m_Harness;
        team.Harness = true;
    }
    m_Teams.push_back(team);
    return m_Teams.back();
}

std::vector<const sHorse*> cStable::horses(const sGirl& girl) const {
    std::vector<const sHorse*> result;
    for (const auto& horse : m_Horses) if (horse.Girl == girl.GetID() && !horse.Gift) result.push_back(&horse);
    std::stable_sort(result.begin(), result.end(), [](auto* a, auto* b) { return a->Spare < b->Spare; });
    return result;
}

sTeam cStable::team(const sGirl& girl) const {
    const auto* team = const_cast<cStable*>(this)->get_team(girl.GetID());
    return team ? *team : sTeam{girl.GetID()};
}

sDrive cStable::drive(const sGirl& girl) const {
    sDrive result;
    const auto hers = team(girl);
    result.Chariot = STEP_POINTS * hers.Chariot;
    result.Harness = hers.Harness;
    bool spare = false;
    int own = 0;
    for (const auto* horse : horses(girl)) {
        own += !horse->Spare;
        if (horse->hurt()) {
            result.Substitute |= !horse->Spare;
            continue;
        }
        // without a pair the spare one runs as well
        if (result.Horses.size() == 2) continue;
        result.Horses.push_back(horse);
        spare |= horse->Spare;
    }
    const auto quality = [&](std::size_t i) { return i < result.Horses.size() ? result.Horses[i]->Quality : RENTED_QUALITY; };
    result.Quality = pair_quality(quality(0), quality(1));
    if (own == 2 && result.Horses.size() == 2) result.Harmony = HARMONY * hers.Together / TOGETHER * (spare ? 0.5 : 1);
    return result;
}

bool cStable::has_anything(const sGirl& girl) const {
    return std::any_of(m_Teams.begin(), m_Teams.end(), [&](const sTeam& team) { return team.Girl == girl.GetID(); });
}

std::string cStable::horses_text(const sGirl& girl) const {
    std::string text;
    int count = 0;
    for (const auto* horse : horses(girl)) {
        if (horse->Spare) continue;
        text += (count++ ? " and " : "") + horse->text() + (horse->hurt() ? " (hurt)" : "");
    }
    return count == 0 ? "two rented horses" : count == 1 ? text + " and a rented one" : text;
}

bool cStable::wants_horse(const sGirl& girl) const {
    const auto* fighter = g_Game->league().find(girl);
    return fighter && fighter->Terms.Known && (fighter->Terms.Wish == transfers::HORSE || fighter->Terms.Second == transfers::HORSE);
}

bool cStable::owns_horse(const sGirl& girl) const {
    return std::any_of(m_Horses.begin(), m_Horses.end(), [&](const sHorse& horse) { return horse.Gift && horse.Girl == girl.GetID(); });
}

bool cStable::free_horse() const {
    return std::any_of(m_Horses.begin(), m_Horses.end(), [](const sHorse& horse) { return horse.Girl == 0; });
}

// ---------------------------------------------------------------------------------------------------------------------
//  The herd
// ---------------------------------------------------------------------------------------------------------------------
const sGirl* cStable::herder() const {
    const sGirl* best = nullptr;
    double performance = 0;
    visit_girls([&](const sGirl& girl) {
        if (!girl.m_Building || girl.m_Building->type() != BuildingType::FARM) return;
        if (stamina::planned(girl, false) != JOB_RANCHER && stamina::planned(girl, true) != JOB_RANCHER) return;
        const double hers = girl.job_performance(JOB_RANCHER);
        if (best && hers <= performance) return;
        best = &girl;
        performance = hers;
    });
    return best;
}

bool cStable::tend(const sGirl& rancher, double performance) {
    if (!Wishes.Breeding || m_TendedWeek == this_week() || herder() != &rancher) return false;
    m_TendedWeek = this_week();
    ++m_Tended;
    m_Skill += std::clamp(performance / 2, 0.0, 100.0);
    return true;
}

/// Her present comes first: a fighter goes if her wish is not fulfilled.
void cStable::give_gifts() {
    visit_girls([&](const sGirl& girl) {
        if (!wants_horse(girl) || owns_horse(girl) || races::planned(girl)) return;
        // she does not ask for a fast one
        sHorse* gift = nullptr;
        for (auto& horse : m_Horses) if (horse.Girl == 0 && (!gift || horse.worth() < gift->worth())) gift = &horse;
        if (!gift) return;
        gift->Girl = girl.GetID();
        gift->Gift = true;
        g_Game->push_message(girl.FullName() + " wished for a horse of her own, and now she has " + gift->Name + ".", COLOR_POSITIVE);
    });
}

void cStable::sell(int id, cBuilding& building) {
    const auto horse = std::find_if(m_Horses.begin(), m_Horses.end(), [&](const sHorse& other) { return other.Id == id; });
    const int worth = horse->worth();
    if (building.type() == BuildingType::FARM) building.m_Finance.farm_income(worth);
    else building.m_Finance.arena_income(worth);
    building.AddMessage("The town bought the horse " + horse->text() + " for " + std::to_string(worth) + " gold.");
    m_Horses.erase(horse);
}

void cStable::place_young(int id, cBuilding& farm) {
    give_gifts();
    if (get(id)->Girl) return;
    const sGirl* next = nullptr;
    double gain = BETTER;
    if (arena::any_has(arena::STABLES)) {
        visit_girls([&](const sGirl& girl) {
            if (!races::planned(girl) || !why_no_horse(girl).empty()) return;
            double worst = 100;
            int own = 0;
            for (const auto* horse : horses(girl)) {
                if (horse->Spare) continue;
                ++own;
                worst = std::min(worst, horse->old() ? 0 : horse->Quality);
            }
            if (own < 2) worst = 0;             // a rented one
            // among those who need it as much the most experienced
            const double hers = get(id)->Quality - worst;
            if (hers < gain || (hers == gain && next && next->m_Racing.Experience >= girl.m_Racing.Experience)) return;
            next = &girl;
            gain = hers;
        });
    }
    std::vector<int> free_before;
    for (const auto& horse : m_Horses) if (horse.Girl == 0) free_before.push_back(horse.Id);
    if (next) {
        put(*next, *get(id), false);
        farm.AddMessage("The young horse " + get(id)->text() + " went to " + next->FullName() + ".");
    }
    give_gifts();
    // the one that made way, or the young one if nobody needs it
    std::vector<int> left;
    for (const auto& horse : m_Horses) {
        const bool was_free = horse.Id != id && std::count(free_before.begin(), free_before.end(), horse.Id);
        if (horse.Girl == 0 && !was_free) left.push_back(horse.Id);
    }
    for (const int horse : left) {
        // a racer who should have a spare one takes it
        const sGirl* taker = nullptr;
        if (Wishes.Spare && !get(horse)->old()) visit_girls([&](const sGirl& girl) {
            const auto hers = horses(girl);
            if (!taker && races::planned(girl) && hers.size() == 2 && !hers.back()->Spare) taker = &girl;
        });
        if (taker) put(*taker, *get(horse), true);
        else sell(horse, farm);
    }
}

void cStable::breed_week() {
    if (!Wishes.Breeding) return;
    cBuilding* farm = nullptr;
    for (const auto& building : g_Game->buildings().buildings()) if (!farm && building->type() == BuildingType::FARM) farm = building.get();
    if (!farm) return;
    farm->m_Finance.building_upkeep(HERD);
    if (m_Tended < SEASON) return;
    const double best = HERD_LEAST + HERD_SKILL * m_Skill / m_Tended;
    m_Herd += (best - m_Herd) * HERD_GROWS;
    m_Tended = 0;
    m_Skill = 0;
    sHorse young;
    young.Id = m_NextId++;
    young.Name = a_name(m_Horses);
    young.Quality = std::round(std::clamp(gladiators::around(m_Herd + YOUNG, YOUNG_SPREAD), 40.0, 90.0));
    young.Talent = g_Dice.random(races::PARTS);
    m_Horses.push_back(young);
    const std::string text = "Your farm has bred a horse: " + young.text() + ", best " + races::data(young.Talent).Part + ".";
    farm->AddMessage(text);
    g_Game->push_message(text, COLOR_POSITIVE);
    if (Wishes.Young) place_young(young.Id, *farm);
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the player does
// ---------------------------------------------------------------------------------------------------------------------
std::string cStable::why_no_horse(const sGirl& girl) const {
    if (wants_horse(girl) && !races::planned(girl)) return owns_horse(girl) ? "She has her horse." : "";
    if (!girl.m_Building || girl.m_Building->type() != BuildingType::ARENA) return "She does not live in an arena.";
    if (!arena::any_has(arena::STABLES)) {
        return "Your arena has no stables. They cost " + std::to_string(arena::equipment_data(arena::STABLES).Price) + " gold in its setup.";
    }
    return "";
}

std::string cStable::why_no_gear(const sGirl& girl, int what) const {
    if (wants_horse(girl) && !races::planned(girl)) return "She does not race.";
    if (const std::string why = why_no_horse(girl); !why.empty()) return why;
    const auto hers = team(girl);
    if (what == CHARIOT && hers.Chariot >= STEPS) return "There is no better chariot.";
    if (what == HARNESS_GEAR && hers.Harness) return "She has one.";
    return "";
}

sHorse& cStable::new_horse(int kind) {
    sHorse horse;
    horse.Id = m_NextId++;
    horse.Name = a_name(m_Horses);
    horse.Quality = g_Dice.closed_uniform(breed(kind).Least, breed(kind).Most);
    horse.Talent = g_Dice.random(races::PARTS);
    m_Horses.push_back(std::move(horse));
    return m_Horses.back();
}

void cStable::put(const sGirl& girl, sHorse& horse, bool spare) {
    if (!races::planned(girl) && wants_horse(girl)) {
        horse.Girl = girl.GetID();
        horse.Gift = true;
        horse.Spare = false;
        return;
    }
    auto& team = make_team(girl);
    std::vector<sHorse*> same;
    for (auto& other : m_Horses) if (other.Girl == team.Girl && other.Spare == spare && other.Id != horse.Id) same.push_back(&other);
    if (static_cast<int>(same.size()) >= (spare ? 1 : 2)) {
        auto& worse = **std::min_element(same.begin(), same.end(), [](auto* a, auto* b) { return a->Quality < b->Quality; });
        // her spare horse and one of the pair change places
        const bool swaps = horse.Girl == team.Girl;
        worse.Girl = swaps ? team.Girl : 0;
        worse.Spare = swaps && !spare;
    }
    if (!spare || horse.Girl == team.Girl) team.Together /= 3;
    horse.Girl = team.Girl;
    horse.Spare = spare;
}

bool cStable::buy_horse(sGirl& girl, int kind, bool spare) {
    if (kind <= NO_BREED || kind >= NUM_BREEDS || !why_no_horse(girl).empty()) return false;
    if (!g_Game->gold().afford(breed(kind).Price) || !g_Game->gold().item_cost(breed(kind).Price)) return false;
    put(girl, new_horse(kind), spare);
    return true;
}

void cStable::bring(const sGirl& girl, double quality) {
    const int talent = races::way(girl);
    for (int i = 0; i < 2; ++i) {
        auto& horse = new_horse(FINE);
        horse.Quality = std::clamp(quality, 0.0, 100.0);
        if (i == 0) horse.Talent = talent;
        put(girl, horse, false);
    }
    make_team(girl).Together = TOGETHER;
}

bool cStable::give(const sGirl& girl, int id, bool spare) {
    auto* horse = get(id);
    if (!horse || !why_no_horse(girl).empty()) return false;
    if (horse->Gift || (horse->Girl != 0 && horse->Girl != girl.GetID())) return false;
    if (horse->Girl == girl.GetID() && horse->Spare == spare) return false;
    put(girl, *horse, spare);
    return true;
}

bool cStable::sell(int id) {
    const auto* horse = find(id);
    if (!horse || horse->Girl != 0 || horse->hurt()) return false;
    g_Game->gold().misc_credit(horse->worth());
    m_Horses.erase(std::find_if(m_Horses.begin(), m_Horses.end(), [&](const sHorse& other) { return other.Id == id; }));
    return true;
}

void cStable::finish(sTeam& team, int what) {
    if (what == CHARIOT) {
        team.Chariot = std::min(STEPS, team.Chariot + 1);
        team.ChariotWork = -1;
    } else {
        team.Harness = true;
        team.HarnessWork = -1;
    }
}

bool cStable::buy_gear(sGirl& girl, int what) {
    if (!why_no_gear(girl, what).empty()) return false;
    if (!g_Game->gold().afford(gear(what).Price) || !g_Game->gold().item_cost(gear(what).Price)) return false;
    finish(make_team(girl), what);
    return true;
}

void cStable::order(const sGirl& girl, int what) {
    if (!why_no_gear(girl, what).empty()) return;
    auto& team = make_team(girl);
    int& work = what == CHARIOT ? team.ChariotWork : team.HarnessWork;
    work = std::max(0, work);
}

void cStable::cancel(const sGirl& girl, int what) {
    if (auto* team = get_team(girl.GetID())) (what == CHARIOT ? team->ChariotWork : team->HarnessWork) = -1;
}

void cStable::release(std::uint64_t girl) {
    for (auto& horse : m_Horses) {
        if (horse.Girl != girl || horse.Gift) continue;
        horse.Girl = 0;
        horse.Spare = false;
    }
    const auto team = std::find_if(m_Teams.begin(), m_Teams.end(), [&](const sTeam& other) { return other.Girl == girl; });
    if (team == m_Teams.end()) return;
    if (team->Chariot > 1) ++m_Chariots[team->Chariot];
    m_Harness += team->Harness;
    m_Teams.erase(team);
}

void cStable::release(const sGirl& girl) { release(girl.GetID()); }

// ---------------------------------------------------------------------------------------------------------------------
//  The races
// ---------------------------------------------------------------------------------------------------------------------
void cStable::raced(const sGirl& girl) {
    auto* team = get_team(girl.GetID());
    if (team && is_team_healthy(horses(girl))) team->Together = std::min<double>(TOGETHER, team->Together + 1);
}

std::string cStable::hurt(const sGirl& girl) {
    const auto drives = drive(girl).Horses;
    const std::size_t which = g_Dice.random(2);
    if (which >= drives.size()) return "";
    auto& horse = *get(drives[which]->Id);
    horse.HealedWeek = this_week() + WEEKS_HURT + 1;
    return horse.Name;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The week
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    /// The racers of the player, the most experienced first.
    std::vector<sGirl*> racers() {
        std::vector<sGirl*> result;
        visit_girls([&](sGirl& girl) { if (races::planned(girl)) result.push_back(&girl); });
        std::stable_sort(result.begin(), result.end(), [](auto* a, auto* b) { return a->m_Racing.Experience > b->m_Racing.Experience; });
        return result;
    }
}

/// Whoever has left the houses of the player or fights now leaves her horses here.
void cStable::drop_gone() {
    std::vector<std::uint64_t> gone;
    for (const auto& team : m_Teams) {
        const auto* girl = find_girl(team.Girl);
        if (!girl || !girl->m_Building || girl->m_Building->type() != BuildingType::ARENA || (!races::planned(*girl) && league::planned(*girl))) gone.push_back(team.Girl);
    }
    for (const auto girl : gone) release(girl);
    // her own horse goes with her
    m_Horses.erase(std::remove_if(m_Horses.begin(), m_Horses.end(), [](const sHorse& horse) { return horse.Gift && !find_girl(horse.Girl); }), m_Horses.end());
}

void cStable::begin_week() {
    drop_gone();
    give_gifts();
    if (!arena::any_has(arena::STABLES)) return;
    if (Wishes.Breed == NO_BREED && !Wishes.Spare && !Wishes.Gear) return;
    for (const auto* girl : racers()) {
        // what stands in the stables first
        const auto best_free = [&]() -> sHorse* {
            sHorse* best = nullptr;
            for (auto& horse : m_Horses) if (horse.Girl == 0 && !horse.hurt() && !horse.old() && (!best || horse.Quality > best->Quality)) best = &horse;
            return best;
        };
        if (Wishes.Breed != NO_BREED) {
            for (int i = 0; i < 2; ++i) {
                auto* free = best_free();
                if (!free) break;
                int own = 0;
                double worst = 100;
                for (const auto* horse : horses(*girl)) {
                    if (horse->Spare) continue;
                    ++own;
                    worst = std::min(worst, horse->Quality);
                }
                if (own == 2 && (free->Quality < worst + BETTER || team(*girl).Together < SETTLED)) break;
                put(*girl, *free, false);
            }
        }
        if (Wishes.Spare) {
            const auto hers = horses(*girl);
            auto* free = best_free();
            if (free && hers.size() == 2 && !hers.back()->Spare) put(*girl, *free, true);
        }
        if (!Wishes.Gear) continue;
        for (int what = 0; what < NUM_GEAR; ++what) order(*girl, what);
    }
}

void cStable::week_end() {
    drop_gone();
    breed_week();
    auto* arena = an_arena();
    if (!arena) return;
    if (!m_Horses.empty()) arena->m_Finance.arena_costs(FODDER * static_cast<double>(m_Horses.size()));
    for (auto& horse : m_Horses) {
        ++horse.Weeks;
        if (horse.Gift) continue;
        if (horse.old() && (horse.Weeks - SERVICE) % FADES == 0) horse.Quality = std::max(20.0, horse.Quality - 1);
        if (horse.Weeks != SERVICE - WARNING || Wishes.Breed != NO_BREED) continue;
        g_Game->push_message("The horse " + horse.Name + " has raced for nearly three years and will soon grow weaker. Look for another one.", COLOR_WARNING);
    }
    if (!arena::any_has(arena::STABLES)) return;

    int purse = std::max(0, g_Game->gold().ival() - RESERVE);   // the arena pays at the end of the week
    const auto pays = [&](sGirl& girl, int cost, const std::string& what) {
        if (cost > purse) return false;
        purse -= cost;
        girl.m_Building->m_Finance.arena_costs(cost);
        girl.m_Building->AddMessage("Bought in the town for " + girl.FullName() + ": " + what + " for " + std::to_string(cost) + " gold.");
        return true;
    };
    for (auto* girl : racers()) {
        if (!why_no_horse(*girl).empty()) continue;
        if (Wishes.Breed != NO_BREED) {
            const auto& kind = breed(Wishes.Breed);
            for (int i = 0; i < 2; ++i) {
                std::vector<const sHorse*> pair;
                for (const auto* horse : horses(*girl)) if (!horse->Spare) pair.push_back(horse);
                int goes = 0;
                if (pair.size() == 2) {
                    // one that is too old or too weak makes way, but not both at once
                    const auto* worse = pair[0]->old() != pair[1]->old() ? pair[pair[1]->old()] : pair[pair[1]->Quality < pair[0]->Quality];
                    if (!worse->old() && (worse->Quality >= kind.Least || team(*girl).Together < SETTLED)) break;
                    if (worse->old() && team(*girl).Together < SETTLED) break;
                    goes = worse->Id;
                }
                if (!pays(*girl, kind.Price, std::string("a ") + kind.Name)) break;
                if (goes) {
                    get(goes)->Girl = 0;
                    give_gifts();
                    if (get(goes)->Girl == 0) sell(goes, *girl->m_Building);
                }
                put(*girl, new_horse(Wishes.Breed), false);
            }
        }
        if (Wishes.Spare) {
            const auto hers = horses(*girl);
            if (hers.size() == 2 && !hers.back()->Spare && pays(*girl, breed(SOUND).Price, "a spare horse")) put(*girl, new_horse(SOUND), true);
        }
        if (!Wishes.Buys) continue;
        for (int what = 0; what < NUM_GEAR; ++what) {
            auto* team = get_team(girl->GetID());
            if (!team || (what == CHARIOT ? team->ChariotWork : team->HarnessWork) < 0) continue;
            if (kit::makers(gear(what).Craft) > 0 || !pays(*girl, gear(what).Price, std::string("a ") + gear(what).Name)) continue;
            finish(*team, what);
        }
    }
}

int cStable::orders(JOBS craft) const {
    int count = 0;
    for (const auto& team : m_Teams) {
        count += craft == gear(CHARIOT).Craft && team.ChariotWork >= 0;
        count += craft == gear(HARNESS_GEAR).Craft && team.HarnessWork >= 0;
    }
    return count;
}

kit::sWorked cStable::work(cBuilding& workshop, JOBS craft, int& points) {
    kit::sWorked result;
    int used = 0;
    double worth = 0;
    for (auto& team : m_Teams) {
        for (int what = 0; what < NUM_GEAR; ++what) {
            const auto& piece = gear(what);
            int& done = what == CHARIOT ? team.ChariotWork : team.HarnessWork;
            if (piece.Craft != craft || done < 0 || points <= 0) continue;
            const auto* girl = find_girl(team.Girl);
            if (!girl) continue;
            const int now = std::clamp(piece.Work - done, 0, points);
            // the materials are paid when it is finished
            if (done + now >= piece.Work && !g_Game->gold().consumable_cost(piece.Materials)) continue;
            done += now;
            points -= now;
            used += now;
            if (done < piece.Work) continue;
            finish(team, what);
            result.Cost += piece.Materials;
            worth += IN_THE_ACCOUNTS * piece.Price;
            ++result.Pieces;
            result.Text += std::string("\n") + piece.Name + " for " + girl->FullName();
        }
    }
    result.Pay = std::min(static_cast<int>(std::lround(used * PAY_PER_POINT)), MOST_PAY);
    workshop.m_CraftCost += result.Cost;
    workshop.m_KitMade += result.Pieces;
    workshop.m_KitWorth += static_cast<int>(std::lround(worth));
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
void cStable::save(tinyxml2::XMLElement& el) const {
    if (Wishes.Breed) el.SetAttribute("Breed", Wishes.Breed);
    if (Wishes.Spare) el.SetAttribute("SpareHorses", true);
    if (Wishes.Gear) el.SetAttribute("Gear", true);
    if (Wishes.Buys) el.SetAttribute("Buys", true);
    if (Wishes.Breeding) el.SetAttribute("Breeding", true);
    if (!Wishes.Young) el.SetAttribute("Young", false);
    el.SetAttribute("Herd", m_Herd);
    if (m_Tended) el.SetAttribute("Tended", m_Tended);
    if (m_Skill > 0) el.SetAttribute("TendedSkill", m_Skill);
    if (m_TendedWeek >= 0) el.SetAttribute("TendedWeek", m_TendedWeek);
    el.SetAttribute("NextId", m_NextId);
    if (m_Harness) el.SetAttribute("Harness", m_Harness);
    for (int step = 2; step <= STEPS; ++step) {
        if (m_Chariots[step]) el.SetAttribute(("Chariots" + std::to_string(step)).c_str(), m_Chariots[step]);
    }
    for (const auto& horse : m_Horses) {
        auto& her = PushNewElement(el, "Horse");
        her.SetAttribute("Id", horse.Id);
        her.SetAttribute("Name", horse.Name.c_str());
        her.SetAttribute("Quality", horse.Quality);
        her.SetAttribute("Talent", horse.Talent);
        her.SetAttribute("Weeks", horse.Weeks);
        if (horse.HealedWeek) her.SetAttribute("HealedWeek", horse.HealedWeek);
        if (horse.Girl) her.SetAttribute("Girl", std::to_string(horse.Girl).c_str());
        if (horse.Spare) her.SetAttribute("Spare", true);
        if (horse.Gift) her.SetAttribute("Gift", true);
    }
    for (const auto& team : m_Teams) {
        auto& hers = PushNewElement(el, "Team");
        hers.SetAttribute("Girl", std::to_string(team.Girl).c_str());
        hers.SetAttribute("Together", team.Together);
        hers.SetAttribute("Chariot", team.Chariot);
        if (team.Harness) hers.SetAttribute("Harness", true);
        if (team.ChariotWork >= 0) hers.SetAttribute("ChariotWork", team.ChariotWork);
        if (team.HarnessWork >= 0) hers.SetAttribute("HarnessWork", team.HarnessWork);
    }
}

void cStable::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    Wishes.Breed = std::clamp<int>(el->IntAttribute("Breed", 0), NO_BREED, FINE);
    Wishes.Spare = el->BoolAttribute("SpareHorses", false);
    Wishes.Gear = el->BoolAttribute("Gear", false);
    Wishes.Buys = el->BoolAttribute("Buys", false);
    Wishes.Breeding = el->BoolAttribute("Breeding", false);
    Wishes.Young = el->BoolAttribute("Young", true);
    m_Herd = std::clamp(el->DoubleAttribute("Herd", HERD_START), HERD_LEAST, 100.0);
    m_Tended = std::clamp(el->IntAttribute("Tended", 0), 0, SEASON);
    m_Skill = std::max(0.0, el->DoubleAttribute("TendedSkill", 0));
    m_TendedWeek = el->IntAttribute("TendedWeek", -1);
    m_NextId = std::max(1, el->IntAttribute("NextId", 1));
    m_Harness = std::max(0, el->IntAttribute("Harness", 0));
    for (int step = 2; step <= STEPS; ++step) m_Chariots[step] = std::max(0, el->IntAttribute(("Chariots" + std::to_string(step)).c_str(), 0));
    for (const auto& her : IterateChildElements(*el, "Horse")) {
        sHorse horse;
        horse.Id = her.IntAttribute("Id", 0);
        const char* name = her.Attribute("Name");
        if (horse.Id <= 0 || !name || find(horse.Id)) continue;
        horse.Name = name;
        horse.Quality = std::clamp(her.DoubleAttribute("Quality", RENTED_QUALITY), 20.0, 100.0);
        horse.Talent = std::clamp(her.IntAttribute("Talent", 0), 0, races::PARTS - 1);
        horse.Weeks = std::max(0, her.IntAttribute("Weeks", 0));
        horse.HealedWeek = her.IntAttribute("HealedWeek", 0);
        horse.Girl = her.Unsigned64Attribute("Girl", 0);
        horse.Spare = her.BoolAttribute("Spare", false);
        horse.Gift = her.BoolAttribute("Gift", false);
        m_NextId = std::max(m_NextId, horse.Id + 1);
        m_Horses.push_back(std::move(horse));
    }
    for (const auto& hers : IterateChildElements(*el, "Team")) {
        sTeam team;
        team.Girl = hers.Unsigned64Attribute("Girl", 0);
        if (team.Girl == 0 || get_team(team.Girl)) continue;
        team.Together = std::clamp(hers.DoubleAttribute("Together", 0), 0.0, static_cast<double>(TOGETHER));
        team.Chariot = std::clamp(hers.IntAttribute("Chariot", 1), 1, STEPS);
        team.Harness = hers.BoolAttribute("Harness", false);
        team.ChariotWork = std::max(-1, hers.IntAttribute("ChariotWork", -1));
        team.HarnessWork = std::max(-1, hers.IntAttribute("HarnessWork", -1));
        m_Teams.push_back(team);
    }
}
} // namespace stable
