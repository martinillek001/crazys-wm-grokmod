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


#include "League.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <sstream>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "ArenaKit.h"
#include "FreedomFight.h"
#include "HouseBets.h"
#include "Kitchen.h"
#include "ArenaPatients.h"
#include "CLog.h"
#include "cGirls.h"
#include "cInventory.h"
#include "cRival.h"
#include "Factions.h"
#include "IGame.h"
#include "Patrons.h"
#include "Races.h"
#include "Stamina.h"
#include "cGold.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "traits/ids.h"
#include "utils/DirPath.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace league {
namespace {
    constexpr int WOUND_LOSER = 4, WOUND_WINNER = 1;        ///< percent; most of them wear armor
    constexpr int RETIRE = 8;                               ///< women of the town who leave the leagues after a season
    constexpr int FIRST_CANDIDATES = 20;                    ///< in the qualification when the league begins
    constexpr int STAYS = 50;                               ///< percent a week, for a woman who should give up

    // the points of the year
    constexpr int WIN_RATING[NUM_LEAGUES] = {100, 50, 25, 5};
    constexpr int CUP_RATING[CUP_ROUNDS + 1] = {600, 350, 200, 100, 50};

    // the girls of the rivals
    constexpr int RIVAL_GIRLS_EACH = 4;                     ///< every fourth girl of the house fights
    constexpr int RIVAL_LEAST = 2, RIVAL_MOST = 8;
    constexpr double RIVAL_SKILLS = 56, RIVAL_SPREAD = 8;   ///< the first ones have been trained for it
    constexpr int RIVAL_LIMIT = 70, RIVAL_BEGINNER = 50;    ///< their training goes this far, and faster up to this
    constexpr double RIVAL_TRAINING = 14, RIVAL_BEGINNER_TRAINING = 50;     ///< percent a week, for a point
    constexpr double RIVAL_SAME_STYLE = 10;                 ///< the skills a style loses for each of them who has it
    constexpr double RIVAL_GEAR_STEP = 0.07, RIVAL_GEAR_LIMIT = 15;

    /// The seeds of a bracket: the best two can meet only in the final.
    constexpr int BRACKET[CUP_FIELD] = {0, 15, 7, 8, 3, 12, 4, 11, 1, 14, 6, 9, 2, 13, 5, 10};
    constexpr int SEEDED = 4;                               ///< by the ranking, the others are drawn

    const std::array<const char*, 8> OWNERS = {{"a merchant", "a usurer", "the captain of a ship", "a retired general",
                                                "the brewers of the harbour", "a widow of Upper Town", "a trader in horses",
                                                "the owner of a tavern"}};

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    gladiators::ELevel level_of(int league) { return gladiators::ELevel(QUALIFICATION - league); }

    /// The league rolls its own dice while this lives: g_Dice are its dice. One in another one changes nothing.
    class sLeagueDice {
    public:
        sLeagueDice(cRng& dice, bool& rolling) : m_Dice(dice), m_Rolling(rolling), m_Outer(!rolling) {
            if (!m_Outer) return;
            m_Rolling = true;
            std::swap(g_Dice, m_Dice);
        }
        ~sLeagueDice() {
            if (!m_Outer) return;
            m_Rolling = false;
            std::swap(g_Dice, m_Dice);
        }
        sLeagueDice(const sLeagueDice&) = delete;
        sLeagueDice& operator=(const sLeagueDice&) = delete;
    private:
        cRng& m_Dice;
        bool& m_Rolling;
        const bool m_Outer;
    };

    /// Always the same number from 0 to 1 for the same three: looking at an opponent must not change anything.
    double chance_of(std::uint64_t a, std::uint64_t b, std::uint64_t c) {
        std::uint64_t x = a * 0x9E3779B97F4A7C15ull ^ (b + 0x7F4A7C15u) * 0xBF58476D1CE4E5B9ull ^ (c + 77) * 0x94D049BB133111EBull;
        x ^= x >> 31;
        x *= 0xD6E8FEB86659FD93ull;
        x ^= x >> 32;
        return static_cast<double>(x % 1000003) / 1000003.0;
    }

    void learn(double& known, bool won, double lead) {
        known = std::min(100.0, known + gladiators::experience_gain(known, won, lead));
    }

    void train(sGirl& girl, int style) {
        const auto& s = gladiators::data(gladiators::EStyle(style));
        const SKILLS main = s.Magic ? SKILL_MAGIC : SKILL_COMBAT;
        girl.set_skill_direct(main, std::min(100, girl.get_base_skill(main) + 1));
        for (STATS stat : {s.First, s.Second, STAT_CONSTITUTION}) girl.set_stat(stat, std::min(100, girl.get_base_stat(stat) + 1));
    }

    std::string joined(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) text += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
        return text;
    }
}

void load_star(const tinyxml2::XMLElement& el, sWoman& woman, sStory& story) {
    const auto text = [&](const char* name) { return std::string(el.Attribute(name) ? el.Attribute(name) : ""); };
    woman.Star = true;
    woman.Name = text("Name");
    woman.Skills = el.DoubleAttribute("Skills", 80);
    woman.Experience = el.DoubleAttribute("Experience", 80);
    woman.Owner = text("Owner");
    auto& terms = woman.Terms;
    terms.Known = true;
    terms.Wish = transfers::wish_from(el.Attribute("Wish"));
    terms.Second = transfers::wish_from(el.Attribute("Second"));
    terms.Dislike = transfers::dislike_from(el.Attribute("Dislike"));
    terms.Friend = text("Friend");
    terms.Foe = text("Foe");
    story.Rival = text("Rival");
    std::istringstream traits(text("Traits"));
    for (std::string trait; std::getline(traits >> std::ws, trait, ',');) story.Traits.push_back(trait);
    // the lines of the file are no lines of the text
    std::istringstream words(el.GetText() ? el.GetText() : "");
    for (std::string word; words >> word;) story.Story += (story.Story.empty() ? "" : " ") + word;
}

const std::vector<sStar>& stars() {
    static const std::vector<sStar> all = [] {
        std::vector<sStar> result;
        try {
            const auto doc = LoadXMLDocument((DirPath() << "Resources" << "Data" << "ArenaStars.xml").str());
            for (const auto& el : IterateChildElements(*doc->RootElement(), "Star")) {
                sStar star;
                load_star(el, star.Fighter, star);
                star.Fighter.Kind = EKind::STAR;
                star.Fighter.Style = gladiators::style_from(el.Attribute("Style"));
                star.Fighter.Gear = el.DoubleAttribute("Gear", 14);
                if (star.Fighter.Name.empty() || star.Fighter.Style < 0) {
                    g_LogFile.error("arena", "A star of the arena has no name or no known style: ", star.Fighter.Name);
                    continue;
                }
                result.push_back(std::move(star));
            }
        } catch (std::exception& error) {
            g_LogFile.error("arena", "Can not read the stars of the arena: ", error.what());
        }
        return result;
    }();
    return all;
}

const sStar* star(const std::string& name) {
    const auto found = std::find_if(stars().begin(), stars().end(), [&](const sStar& one) { return one.Fighter.Name == name; });
    return found == stars().end() ? nullptr : &*found;
}

const char* an_owner(std::uint64_t number) { return OWNERS[number % OWNERS.size()]; }

bool planned(const sGirl& girl) {
    return !girl.is_dead() && !girl.m_Gladiator.Retired && girl.m_Building && girl.m_Building->type() == BuildingType::ARENA &&
           stamina::planned(girl, true) == JOB_FIGHTARENAGIRLS && gladiators::away(girl).empty();
}

const char* name(int league) {
    static const char* names[] = {"gold league", "silver league", "bronze league", "qualification"};
    return names[std::clamp<int>(league, GOLD, QUALIFICATION)];
}

const char* organiser_name(int organiser) {
    static const char* names[] = {"the city hall", "the guild of the merchants", "the nobility", "the church"};
    return names[std::clamp<int>(organiser, CITY_HALL, CHURCH)];
}

const char* organiser_thanks(int organiser) {
    static const char* thanks[] = {
        "the favour of the city hall and a quarter off your next licence of a brothel or an arena",
        "rare raw materials for two masterpieces",
        "the favour of the nobility, and a noble patron may come sooner",
        "the favour of the church and a blessing: the next wound of a fighter heals at once"};
    return thanks[std::clamp<int>(organiser, CITY_HALL, CHURCH)];
}

int sWoman::rating() const { return std::accumulate(Seasons.begin(), Seasons.end(), 0); }

int sFighter::recent_wins() const { return static_cast<int>(std::count(Form.begin(), Form.end(), 'W')); }

int sFighter::score() const { return League == QUALIFICATION ? WIN_POINTS * recent_wins() : Points; }

// ---------------------------------------------------------------------------------------------------------------------
//  Who is who
// ---------------------------------------------------------------------------------------------------------------------
cLeague::sPerson cLeague::who(const sWoman& fighter) const {
    if (!fighter.Girl) return {nullptr, fighter.Owner.empty() ? EOwner::FREE : EOwner::TOWN, nullptr};
    for (const auto& building : g_Game->buildings().buildings()) {
        if (auto* girl = building->girls().find_by_id(fighter.Girl)) {
            return {girl, girl->is_dead() ? EOwner::GONE : EOwner::PLAYER, nullptr};
        }
    }
    for (const auto& entry : g_Game->dungeon().girls()) {
        if (entry.m_Girl && entry.m_Girl->GetID() == fighter.Girl) return {entry.m_Girl.get(), EOwner::PLAYER, nullptr};
    }
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (auto* girl = rival->m_Girls.find_by_id(fighter.Girl)) return {girl, EOwner::RIVAL, rival.get()};
    }
    return {nullptr, EOwner::GONE, nullptr};
}

EOwner cLeague::owner(const sWoman& fighter) const { return who(fighter).Owner; }

sGirl* cLeague::girl(const sWoman& fighter) const { return who(fighter).Girl; }

std::string cLeague::owner_text(const sWoman& fighter) const {
    const auto person = who(fighter);
    switch (person.Owner) {
        case EOwner::PLAYER: return "yours";
        case EOwner::RIVAL: return person.Rival->m_Name;
        case EOwner::TOWN: return "a slave of " + fighter.Owner;
        case EOwner::FREE: return "free";
        default: return "gone";
    }
}

sFighter* cLeague::get(int id) {
    auto found = m_Fighters.find(id);
    return found == m_Fighters.end() ? nullptr : &found->second;
}

sFighter* cLeague::get(const sGirl& girl) {
    for (auto& [id, fighter] : m_Fighters) {
        if (fighter.Kind == EKind::GIRL && fighter.Girl == girl.GetID()) return &fighter;
    }
    return nullptr;
}

const sFighter* cLeague::find(int id) const { return const_cast<cLeague*>(this)->get(id); }

const sFighter* cLeague::find(const sGirl& girl) const { return const_cast<cLeague*>(this)->get(girl); }

const std::map<int, sFighter>& cLeague::fighters() {
    start();
    return m_Fighters;
}

sArenaOpponent cLeague::as_opponent(const sFighter& fighter, const sArenaOpponent* against) const {
    sArenaOpponent result;
    const auto person = who(fighter);
    result.Id = fighter.Id;
    result.Name = person.Girl ? person.Girl->FullName() : fighter.Name;
    result.Week = m_Week;
    if (person.Girl) {
        const auto style = against ? gladiators::style(*person.Girl, *against) : gladiators::style(*person.Girl);
        auto hers = gladiators::strength(*person.Girl, style);
        if (person.Owner == EOwner::RIVAL) {
            hers.Tired = 0;         // the rival looks after her
            hers.Weapon = std::max<int>(hers.Weapon + hers.Armor, std::lround(fighter.Gear));
            hers.Armor = 0;
        }
        result.Style = style;
        result.Skills = hers.Skills;
        result.Experience = hers.Experience;
        result.Gear = static_cast<int>(std::lround(hers.total() - hers.Skills * hers.used()));
        result.Free = person.Girl->is_free();
        result.Guarded = kit::guards(*person.Girl, style);
        result.SecondBreath = kit::has(*person.Girl, kit::TALISMAN);
    } else {
        result.Style = fighter.Style;
        result.Skills = fighter.Skills;
        result.Experience = fighter.Experience;
        result.Gear = static_cast<int>(std::lround(fighter.Gear));
        result.Free = person.Owner == EOwner::FREE;
    }
    return result;
}

double cLeague::strength(const sFighter& fighter) const { return gladiators::strength(as_opponent(fighter)); }

std::string cLeague::story(const sFighter& fighter) const {
    const auto* star = fighter.Star ? league::star(fighter.Name) : nullptr;
    return star ? star->Story : "";
}

int cLeague::weeks_wounded(const sFighter& fighter) const {
    const auto* her = girl(fighter);
    return std::max(0, std::max(fighter.HealedWeek, her ? her->m_Gladiator.HealedWeek : 0) - this_week());
}

std::vector<const sFighter*> cLeague::fresh_wounds() {
    start();
    std::vector<const sFighter*> result;
    const int week = this_week();
    for (int league = GOLD; league < NUM_LEAGUES; ++league) {
        for (const auto* fighter : sorted(league)) {
            const auto whose = owner(*fighter);
            if (whose == EOwner::PLAYER || whose == EOwner::GONE || fighter->HealedWeek != week + gladiators::WOUND_WEEKS + 1) continue;
            result.push_back(fighter);
        }
    }
    return result;
}

void cLeague::nursed(int id) {
    auto* fighter = get(id);
    if (!fighter) return;
    const int week = this_week();
    fighter->HealedWeek = week + patients::WEEKS + 1;
    if (auto* her = girl(*fighter)) her->m_Gladiator.HealedWeek = fighter->HealedWeek;
    fighter->Terms.NursedWeek = week;
    fighter->Terms.Scouted = true;
}

bool cLeague::healthy(const sFighter& fighter) const {
    const auto* her = girl(fighter);
    return std::max(fighter.HealedWeek, her ? her->m_Gladiator.HealedWeek : 0) <= m_Week;
}

int cLeague::round() {
    start();
    return std::clamp(this_week() - m_Start, 0, SEASON_WEEKS - 1) + 1;
}

std::vector<sFighter*> cLeague::sorted(int league) {
    std::vector<sFighter*> result;
    for (auto& [id, fighter] : m_Fighters) {
        if (fighter.League == league) result.push_back(&fighter);
    }
    std::stable_sort(result.begin(), result.end(), [](const sFighter* a, const sFighter* b) {
        if (a->score() != b->score()) return a->score() > b->score();
        if (a->League == QUALIFICATION && a->Form.size() != b->Form.size()) {
            // the same wins in fewer fights are better, but who has not fought yet is last
            if (a->score() > 0) return a->Form.size() < b->Form.size();
            return a->Form.size() > b->Form.size();
        }
        if (a->Opposition != b->Opposition) return a->Opposition > b->Opposition;
        return a->rating() > b->rating();
    });
    return result;
}

std::vector<const sFighter*> cLeague::table(int league) {
    start();
    const auto women = sorted(league);
    return {women.begin(), women.end()};
}

std::vector<const sFighter*> cLeague::ranking() {
    start();
    std::vector<const sFighter*> result;
    for (const auto& [id, fighter] : m_Fighters) result.push_back(&fighter);
    std::stable_sort(result.begin(), result.end(), [](auto* a, auto* b) { return a->rating() > b->rating(); });
    return result;
}

int cLeague::place(const sFighter& fighter) {
    const auto women = sorted(fighter.League);
    return static_cast<int>(std::find(women.begin(), women.end(), &fighter) - women.begin()) + 1;
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who comes
// ---------------------------------------------------------------------------------------------------------------------
sFighter& cLeague::add(sFighter fighter, int league) {
    fighter.Id = m_NextId++;
    fighter.League = league;
    m_Transfers.give_wishes(fighter);
    return m_Fighters.emplace(fighter.Id, std::move(fighter)).first->second;
}

/// A woman of the town, as good as this league asks for. Rolls g_Dice.
sFighter& cLeague::newcomer(int league) {
    auto taken = [&](const std::string& name) {
        return std::any_of(m_Fighters.begin(), m_Fighters.end(), [&](const auto& entry) { return entry.second.Name == name; });
    };
    auto woman = gladiators::draw_opponent(level_of(league));
    for (int tries = 0; tries < 20 && taken(woman.Name); ++tries) woman.Name = gladiators::draw_opponent(level_of(league)).Name;
    sFighter fighter;
    fighter.Name = woman.Name;
    fighter.Style = woman.Style;
    fighter.Skills = woman.Skills;
    fighter.Experience = woman.Experience;
    fighter.Gear = woman.Gear;
    if (!woman.Free) fighter.Owner = OWNERS[g_Dice.random(OWNERS.size())];
    return add(std::move(fighter), league);
}

sFighter& cLeague::enter(const sGirl& girl, int league) {
    if (auto* known = get(girl)) return *known;
    sFighter fighter;
    fighter.Kind = EKind::GIRL;
    fighter.Name = girl.FullName();
    fighter.Girl = girl.GetID();
    return add(std::move(fighter), league);
}

void cLeague::add_candidate(const sGirl& girl) {
    if (girl.IsUnique()) return;        // she is among the girls one can meet
    start();
    sFighter fighter;
    fighter.Name = girl.FullName();
    fighter.Style = gladiators::style(girl);
    fighter.Skills = gladiators::skills(girl, gladiators::EStyle(fighter.Style));
    fighter.Experience = gladiators::experience(girl);
    fighter.Gear = chance_of(gladiators::lot(girl), m_NextId, 5) * 5;
    if (girl.is_slave()) fighter.Owner = an_owner(gladiators::lot(girl));
    add(std::move(fighter), QUALIFICATION);
}

sFighter& cLeague::add_scholar(const sArenaOpponent& woman) {
    start();
    sFighter fighter;
    fighter.Name = woman.Name;
    fighter.Style = woman.Style;
    fighter.Skills = woman.Skills;
    fighter.Experience = woman.Experience;
    return add(std::move(fighter), QUALIFICATION);
}

void cLeague::leaves(int id) { m_Fighters.erase(id); }

void cLeague::reset() {
    m_Fighters.clear();
    m_NextId = 1;
    m_Season = 1;
    m_Start = 0;
    m_Cup = {};
    m_Bouts.clear();
    m_Runs.clear();
    m_Best = {};
    m_BestWeek = -1;
    m_News.clear();
    m_LicenceDiscount = 0;
    m_Blessings = 0;
    m_Parade = {};
    m_Legends.clear();
    m_Transfers.reset();
    cRng dice = g_Dice;         // the game goes on as if there were no league
    m_Dice.seed(static_cast<unsigned>(dice.random(1 << 30)));
}

/// The league begins when somebody wants to know about it, in a new game or in one from before the league.
void cLeague::start() {
    if (!m_Fighters.empty()) {
        m_Transfers.all_have_wishes();
        return;
    }
    const sLeagueDice dice(m_Dice, m_Rolling);
    m_Week = m_Start = this_week();
    for (const auto& star : stars()) {
        if (static_cast<int>(sorted(GOLD).size()) < PLACES[GOLD]) add(star.Fighter, GOLD);
    }
    rivals_enter(true);
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        for (int women = sorted(league).size(); women < PLACES[league]; ++women) newcomer(league);
    }
    for (int i = 0; i < FIRST_CANDIDATES; ++i) newcomer(QUALIFICATION);
    // they fought here before: the stronger, the more points of the last year
    for (auto& [id, fighter] : m_Fighters) {
        if (fighter.League == QUALIFICATION) continue;
        const double wins = ROUNDS * gladiators::win_chance(strength(fighter) - (fighter.League == GOLD ? 94 : fighter.League == SILVER ? 60 : 42));
        for (int season = 1; season < YEAR; ++season) fighter.Seasons[season] = static_cast<int>(wins * WIN_RATING[fighter.League]);
    }
    sign_up();
}

/// What a rival lets his girl learn: what suits her, but the crowd wants to see all styles. Most girls would make the best
/// swordswomen.
int cLeague::rival_style(const sGirl& girl) const {
    if (girl.m_Gladiator.Style != gladiators::NO_STYLE) return girl.m_Gladiator.Style;
    std::array<int, gladiators::NUM_STYLES> known{};
    for (const auto& [id, fighter] : m_Fighters) {
        const auto person = who(fighter);
        if (person.Owner == EOwner::RIVAL) ++known.at(gladiators::style(*person.Girl));
    }
    auto worth = [&](int style) {
        return gladiators::skills(girl, gladiators::EStyle(style)) - RIVAL_SAME_STYLE * known.at(style);
    };
    int best = 0;
    for (int style = 1; style < gladiators::NUM_STYLES; ++style) {
        if (worth(style) > worth(best)) best = style;
    }
    return best;
}

/// The rivals send the girls of their houses who are best at it.
void cLeague::rivals_enter(bool first) {
    for (const auto& rival : g_Game->rivals().GetRivals()) {
        if (rival->is_defeated()) continue;
        const int wanted = std::min<int>(rival->num_girls(), std::clamp(rival->num_girls() / RIVAL_GIRLS_EACH, RIVAL_LEAST, RIVAL_MOST));
        std::vector<sGirl*> others;
        int fighting = 0;
        for (int i = 0; i < rival->num_girls(); ++i) {
            sGirl* girl = rival->m_Girls.get_girl(i);
            if (!girl || girl->is_dead()) continue;
            if (get(*girl)) ++fighting;
            else if (!g_Game->races().find(*girl)) others.push_back(girl);
        }
        auto skills = [](const sGirl* girl) { return gladiators::skills(*girl, gladiators::style(*girl)); };
        std::stable_sort(others.begin(), others.end(), [&](auto* a, auto* b) { return skills(a) > skills(b); });
        for (sGirl* girl : others) {
            if (fighting >= wanted) break;
            const int style = girl->m_Gladiator.Style = rival_style(*girl);
            gladiators::settle(*girl);
            auto& fighter = enter(*girl, !first ? QUALIFICATION : fighting == 0 ? SILVER : BRONZE);
            fighter.Gear = first ? g_Dice.closed_uniform(5, 10) : g_Dice.closed_uniform(0, 5);
            if (first) {
                const double level = gladiators::around(RIVAL_SKILLS, RIVAL_SPREAD);
                for (int i = 0; i < 100 && skills(girl) < level; ++i) train(*girl, style);
                girl->m_Gladiator.Experience = std::max<double>(girl->m_Gladiator.Experience, g_Dice.closed_uniform(10, 45));
            }
            ++fighting;
        }
    }
}

void cLeague::rivals_train() {
    for (auto& [id, fighter] : m_Fighters) {
        const auto person = who(fighter);
        if (person.Owner != EOwner::RIVAL) continue;
        sGirl& girl = *person.Girl;
        const int style = gladiators::style(girl);
        const double skills = gladiators::skills(girl, gladiators::EStyle(style));
        if (skills < RIVAL_LIMIT && g_Dice.percent(skills < RIVAL_BEGINNER ? RIVAL_BEGINNER_TRAINING : RIVAL_TRAINING)) train(girl, style);
        fighter.Gear = std::min(RIVAL_GEAR_LIMIT, fighter.Gear + RIVAL_GEAR_STEP);
    }
}

void cLeague::sign_up() {
    start();
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& girl) { if (planned(girl)) enter(girl, QUALIFICATION); });
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The round
// ---------------------------------------------------------------------------------------------------------------------
/// Whether the opponent whom the arena chose for her can still fight her.
bool cLeague::valid(const sGirl& girl, const sFighter* her, const Present& present) const {
    const auto& chosen = girl.m_Gladiator.Opponent;
    if (chosen.Name.empty() || chosen.Week != m_Week) return false;
    const auto* other = find(chosen.Id);
    if (!other || other->FoughtWeek == m_Week || !healthy(*other)) return false;
    const auto* bet = houses::agreed(girl, m_Week);
    if (other->League != (her ? her->League : QUALIFICATION) && !(bet && bet->Other == other->Id)) return false;
    const auto person = who(*other);
    if (person.Owner == EOwner::GONE) return false;
    if (person.Owner != EOwner::PLAYER) return true;
    // two girls of the player: only if the other one waits for her, too
    return her && person.Girl->m_Gladiator.Opponent.Id == her->Id && person.Girl->m_Gladiator.Opponent.Week == m_Week &&
           (present ? present(*person.Girl) : planned(*person.Girl));
}

/// The woman with the nearest points whom she has not met. The player's girls fight each other only if there is nobody
/// else with about as many points.
sFighter* cLeague::choose(const sGirl& girl, const sFighter* her, const Present& present) const {
    const int league = her ? her->League : QUALIFICATION;
    const int score = her ? her->score() : 0;
    std::set<int> reserved, busy;       // the opponents of the player's other girls, and those of them who have one
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().visit([&](const sGirl& other) {
            if (&other == &girl || !planned(other)) return;
            const auto* fighter = find(other);
            if (!valid(other, fighter, present)) return;
            reserved.insert(other.m_Gladiator.Opponent.Id);
            if (fighter) busy.insert(fighter->Id);
        });
    }
    const sFighter* best = nullptr;
    const sFighter* best_own = nullptr;
    double cost = 0, cost_own = 0;
    const auto lot = gladiators::lot(girl);
    // two rivals want each other: once a season, or more often if the announcer of her arena stirs it up
    const bool stirred = her && girl.m_Building && m_Week - her->RivalWeek >= RIVALS_AGAIN && arena::has_announcer(*girl.m_Building);
    for (const auto& [id, other] : m_Fighters) {
        if (other.League != league || &other == her || other.FoughtWeek == m_Week || reserved.count(id) || busy.count(id)) continue;
        if (!healthy(other)) continue;
        const auto person = who(other);
        if (person.Owner == EOwner::GONE) continue;
        const bool own = person.Owner == EOwner::PLAYER;
        if (own && (!her || person.Girl == &girl || !(present ? present(*person.Girl) : planned(*person.Girl)))) continue;
        const bool met = her && std::count(her->Met.begin(), her->Met.end(), id) > 0;
        if (her && id == her->Rival && (!met || stirred)) return const_cast<sFighter*>(&other);
        const double costs = std::abs(other.score() - score) + (met ? 1000 : 0) + chance_of(lot, id, m_Week);
        if (own ? !best_own || costs < cost_own : !best || costs < cost) {
            (own ? best_own : best) = &other;
            (own ? cost_own : cost) = costs;
        }
    }
    if (best_own && (!best || (cost > CLOSE + 1 && cost_own < cost))) best = best_own;
    return const_cast<sFighter*>(best);
}

/// Two houses have a bet on their fight, whatever their leagues are (HouseBets.h).
sFighter* cLeague::bet_against(const sGirl& girl) {
    const auto* bet = houses::agreed(girl, m_Week);
    auto* other = bet ? get(bet->Other) : nullptr;
    return other && other->FoughtWeek != m_Week && healthy(*other) && who(*other).Owner == EOwner::RIVAL ? other : nullptr;
}

/// Her opponent of this week; the arena chooses her if she has none.
sFighter* cLeague::opponent_of(sGirl& girl, const sFighter* her, const Present& present) {
    auto& chosen = girl.m_Gladiator.Opponent;
    sFighter* bet = bet_against(girl);
    sFighter* other = bet ? bet : valid(girl, her, present) ? get(chosen.Id) : choose(girl, her, present);
    // the qualification takes everybody, so somebody new comes
    if (!other && (her ? her->League : QUALIFICATION) == QUALIFICATION && (present || planned(girl))) {
        const sLeagueDice dice(m_Dice, m_Rolling);
        other = &newcomer(QUALIFICATION);
    }
    if (!other) {
        chosen = {};
        return nullptr;
    }
    const auto hers = her ? as_opponent(*her) : sArenaOpponent{};
    chosen = as_opponent(*other, her ? &hers : nullptr);
    if (const auto person = who(*other); her && person.Owner == EOwner::PLAYER) person.Girl->m_Gladiator.Opponent = as_opponent(*her, &chosen);
    if (bet) {
        // what the player has given his fighter since then, the rival gives its own one
        const double grown = gladiators::strength(girl, chosen).total() - gladiators::strength(chosen) - houses::agreed(girl, m_Week)->Lead;
        if (grown > 0) chosen.Gear += static_cast<int>(std::ceil(grown));
    }
    return other;
}

namespace {
    /// Somebody from outside of the league, as in a save from before it.
    bool guest(const sArenaOpponent& opponent, int week) {
        constexpr int GUEST_WAITS = 8;
        return opponent.Id == 0 && !opponent.Name.empty() && week - opponent.Week <= GUEST_WAITS;
    }
}

bool cLeague::draw(sGirl& girl) {
    start();
    m_Week = this_week();
    auto& chosen = girl.m_Gladiator.Opponent;
    if (guest(chosen, m_Week) && !bet_against(girl)) return true;
    if (!cup_week()) return opponent_of(girl, get(girl), {}) != nullptr;
    chosen = {};
    const auto* her = get(girl);
    if (!her || m_Cup.Played) return false;
    const auto place = std::find(m_Cup.Field.begin(), m_Cup.Field.end(), her->Id) - m_Cup.Field.begin();
    if (place >= static_cast<long>(m_Cup.Field.size())) return false;
    const auto* other = find(m_Cup.Field[place % 2 ? place - 1 : place + 1]);
    if (!other) return false;
    chosen = as_opponent(*other);
    return true;
}

bool cLeague::in_cup(const sGirl& girl) const {
    const auto* her = find(girl);
    return her && std::count(m_Cup.Field.begin(), m_Cup.Field.end(), her->Id) > 0;
}

void cLeague::record(sFighter& fighter, bool won, int others_points, int other) {
    if (won) fighter.Points += WIN_POINTS;
    fighter.Opposition += others_points;
    if (other) fighter.Met.push_back(other);
    fighter.Form += won ? 'W' : 'L';
    if (fighter.Form.size() > RECENT) fighter.Form.erase(0, 1);
    ++(won ? fighter.Won : fighter.Lost);
    ++(won ? fighter.Wins : fighter.Losses);
    if (won) fighter.Seasons[0] += WIN_RATING[fighter.League];
    fighter.FoughtWeek = m_Week;
    count_streak(fighter, won);
}

/// The longest streaks of wins in the leagues are in the hall of fame, one of each woman.
void cLeague::count_streak(sFighter& fighter, bool won) {
    fighter.Streak = won && fighter.League != QUALIFICATION ? fighter.Streak + 1 : 0;
    if (fighter.Streak < STREAK_FROM) return;
    const auto first = std::find_if(m_Legends.begin(), m_Legends.end(), [](const sLegend& entry) { return entry.Kind == sLegend::STREAK; });
    auto known = std::find_if(first, m_Legends.end(), [&](const sLegend& entry) { return entry.Id == fighter.Id; });
    if (known != m_Legends.end() && known->Count >= fighter.Streak) return;
    if (known != m_Legends.end()) m_Legends.erase(known);
    sLegend entry{sLegend::STREAK, fighter.Id, m_Season, fighter.full_name(),
                  "won " + std::to_string(fighter.Streak) + " fights in a row in the " + name(fighter.League), fighter.Streak,
                  owner(fighter) == EOwner::PLAYER};
    const auto from = std::find_if(m_Legends.begin(), m_Legends.end(), [](const sLegend& other) { return other.Kind == sLegend::STREAK; });
    m_Legends.insert(std::find_if(from, m_Legends.end(), [&](const sLegend& other) { return other.Count < entry.Count; }), std::move(entry));
    const auto streaks = std::count_if(m_Legends.begin(), m_Legends.end(), [](const sLegend& other) { return other.Kind == sLegend::STREAK; });
    if (streaks > STREAKS) m_Legends.pop_back();
}

void cLeague::remember(sFighter& fighter, bool won, sFighter& other) {
    if (owner(fighter) != EOwner::PLAYER) return;
    auto& past = fighter.Past[other.Id];
    ++(won ? past.Wins : past.Losses);
    if (fighter.Rival == other.Id) {
        fighter.RivalWeek = m_Week;
        if (std::abs(past.Wins - past.Losses) < RIVALS_SETTLED) return;
        fighter.Rival = 0;
        tell(past.Wins > past.Losses ? fighter.Name + " has beaten her rival " + other.Name + " for good. The quarrel is over."
                                     : other.Name + " has beaten her rival " + fighter.Name + " for good. The quarrel is over.");
    } else if (std::count(fighter.Terms.Friends.begin(), fighter.Terms.Friends.end(), other.Id)) {
        return;     // they have made peace
    } else if (!fighter.Rival && past.Wins > 0 && past.Losses > 0 && past.Wins + past.Losses >= RIVALS_FROM) {
        fighter.Rival = other.Id;
        fighter.RivalWeek = m_Week;
        // two girls of the player tell it once
        if (other.Rival != fighter.Id) {
            tell(fighter.Name + " and " + other.Name + " have met " + std::to_string(past.Wins + past.Losses) + " times in the arena, and "
                 "each has beaten the other. They are rivals now, and the crowd pays a quarter more to see them fight.");
        }
    }
}

void cLeague::after_fight(sFighter& fighter, bool won, double lead) {
    const auto person = who(fighter);
    if (person.Owner == EOwner::PLAYER || person.Owner == EOwner::GONE) return;
    if (person.Girl) {
        gladiators::learn(*person.Girl, won, lead);
        gladiators::practise_style(*person.Girl);
    } else if (fighter.Kind == EKind::STAR || fighter.League >= BRONZE) {
        learn(fighter.Experience, won, lead);
    }
    const sLeagueDice dice(m_Dice, m_Rolling);
    if (g_Dice.percent(won ? WOUND_WINNER : WOUND_LOSER)) {
        fighter.HealedWeek = m_Week + gladiators::WOUND_WEEKS + 1;
        if (person.Girl) person.Girl->m_Gladiator.HealedWeek = fighter.HealedWeek;
    }
}

/// `lead` is how much stronger the first one is, and `chance` her chance to win. Returns whether she wins.
bool cLeague::bout(sFighter& a, sFighter& b, double lead, double chance) {
    const sLeagueDice dice(m_Dice, m_Rolling);
    const bool won = g_Dice.randomd(1.0) < chance;
    after_fight(a, won, -lead);
    after_fight(b, !won, lead);
    return won;
}

/// The best fight of the week is the one between the strongest two.
void cLeague::note(const sFighter& winner, const sFighter& loser, double winners, double losers) {
    if (m_BestWeek == m_Week && winners + losers <= m_Best.WinnerStrength + m_Best.LoserStrength) return;
    m_BestWeek = m_Week;
    m_Best = {winner.League, 0, winner.Name, loser.Name, static_cast<int>(std::lround(winners)), static_cast<int>(std::lround(losers)),
              owner(winner) == EOwner::PLAYER || owner(loser) == EOwner::PLAYER};
}

void cLeague::bet_on(const sFighter& winner, const sFighter& loser, double chance, bool cup) {
    const auto known = [](const sFighter& fighter) { return (fighter.Star ? 0.15 : 0.0) + (fighter.Nickname.empty() ? 0.0 : 0.10); };
    m_Wagers.push_back({winner.League, cup, chance, known(winner) - known(loser), winner.Name, loser.Name});
}

std::optional<sBout> cLeague::fight(sGirl& girl, const Present& present) {
    start();
    m_Week = this_week();
    if (const auto done = m_Bouts.find(girl.GetID()); done != m_Bouts.end()) {
        sBout result = std::move(done->second);
        m_Bouts.erase(done);
        return result;
    }
    auto& her = enter(girl, QUALIFICATION);
    if (her.FoughtWeek == m_Week) return {};

    const bool stranger = guest(girl.m_Gladiator.Opponent, m_Week) && !bet_against(girl);
    sFighter* other = stranger ? nullptr : opponent_of(girl, &her, present);
    if (!stranger && !other) return {};
    sBout hers;
    hers.Opponent = girl.m_Gladiator.Opponent;
    hers.Owner = other ? owner(*other) : hers.Opponent.Free ? EOwner::FREE : EOwner::TOWN;
    hers.League = her.League;
    hers.First = her.Wins + her.Losses == 0;
    hers.Rivals = other && her.Rival == other->Id;
    hers.Strength = gladiators::strength(girl, hers.Opponent);
    auto standing = [&](const sFighter& fighter) {
        if (fighter.League == QUALIFICATION) {
            return "In the qualification she has won " + std::to_string(fighter.recent_wins()) + " of her last " +
                   std::to_string(fighter.Form.size()) + (fighter.Form.size() == 1 ? " fight." : " fights.");
        }
        return "She has " + std::to_string(fighter.Points) + " points in the " + name(fighter.League) + ".";
    };

    sGirl* second = hers.Owner == EOwner::PLAYER ? this->girl(*other) : nullptr;
    sBout others;
    if (second) {
        others.Opponent = as_opponent(her, &hers.Opponent);
        others.Owner = EOwner::PLAYER;
        others.League = her.League;
        others.Rivals = hers.Rivals || other->Rival == her.Id;
        hers.Rivals = others.Rivals;
        others.Strength = gladiators::strength(*second, gladiators::EStyle(hers.Opponent.Style), others.Opponent);
    }
    hers.Result = gladiators::fight(girl, hers.Opponent, false);
    const bool won = hers.Result.Won;
    const double lead = hers.Result.Hers - hers.Result.Others;
    if (other) {
        bet_on(won ? her : *other, won ? *other : her, won ? hers.Result.Chance : 1 - hers.Result.Chance);
        const int points = her.score(), others_points = other->score();
        record(her, won, others_points, other->Id);
        record(*other, !won, points, her.Id);
        remember(her, won, *other);
        remember(*other, !won, her);
        m_Transfers.fought(her, *other, won, m_Week);
        after_fight(*other, !won, lead);
        note(won ? her : *other, won ? *other : her, won ? hers.Result.Hers : hers.Result.Others,
             won ? hers.Result.Others : hers.Result.Hers);
        if (const auto* bet = houses::agreed(girl, m_Week); bet && bet->Other == other->Id) hers.House = houses::fought(girl, won);
    } else {
        record(her, won, 0, 0);
    }
    hers.Standing = standing(her);
    if (second) {
        auto& result = others.Result;
        result.Won = !won;
        result.Hers = others.Strength.total();
        result.Others = gladiators::strength(others.Opponent);
        result.Chance = 1 - hers.Result.Chance;
        result.Again = hers.Result.Again;
        second->m_Gladiator.FoughtStyle = result.Style = others.Strength.Style;
        gladiators::learn(*second, result.Won, lead);
        gladiators::suffer(*second, result);
        others.Standing = standing(*other);
        second->m_Gladiator.Opponent = {};
        m_Bouts[second->GetID()] = std::move(others);
    }
    girl.m_Gladiator.Opponent = {};     // the next one is somebody else
    return hers;
}

/// Everybody who has not fought this week: the first of the table against the nearest whom she has not met, and so on.
void cLeague::play_rest() {
    for (int league = GOLD; league < NUM_LEAGUES; ++league) {
        std::vector<sFighter*> women;
        for (auto* fighter : sorted(league)) {
            const auto whose = owner(*fighter);
            if (whose == EOwner::PLAYER || whose == EOwner::GONE || fighter->FoughtWeek == m_Week || !healthy(*fighter)) continue;
            women.push_back(fighter);
        }
        std::stable_sort(women.begin(), women.end(), [&](const sFighter* a, const sFighter* b) {
            if (a->score() != b->score()) return a->score() > b->score();
            return chance_of(a->Id, m_Week, m_Season) < chance_of(b->Id, m_Week, m_Season);
        });
        while (women.size() > 1) {
            auto& a = *women.front();
            women.erase(women.begin());
            const auto rival = who(a).Rival;
            auto fits = [&](const sFighter* b, bool strict) {
                return std::count(a.Met.begin(), a.Met.end(), b->Id) == 0 && !(strict && rival && who(*b).Rival == rival);
            };
            auto partner = std::find_if(women.begin(), women.end(), [&](auto* b) { return fits(b, true); });
            if (partner == women.end()) partner = std::find_if(women.begin(), women.end(), [&](auto* b) { return fits(b, false); });
            if (partner == women.end()) partner = women.begin();
            auto& b = **partner;
            women.erase(partner);
            const auto first = as_opponent(a), second = as_opponent(b);
            const double advantage = gladiators::advantage(first, second);
            const double hers = gladiators::strength(first) + advantage, others = gladiators::strength(second);
            const int points = a.score(), others_points = b.score();
            const double chance = gladiators::win_chance(hers - others);
            const bool won = bout(a, b, hers - others, chance);
            bet_on(won ? a : b, won ? b : a, won ? chance : 1 - chance);
            record(a, won, others_points, b.Id);
            record(b, !won, points, a.Id);
            note(won ? a : b, won ? b : a, won ? hers : others, won ? others : hers);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The tournament
// ---------------------------------------------------------------------------------------------------------------------
/// The best of the three leagues who can come. `present`: tonight; otherwise the healthy ones of the coming week.
std::vector<sFighter*> cLeague::cup_field(const Present* present) {
    std::vector<sFighter*> field;
    int missing = 0;
    auto take = [&](int league, int places) {
        for (auto* fighter : sorted(league)) {
            if (places == 0) break;
            if (std::count(field.begin(), field.end(), fighter)) continue;
            const auto person = who(*fighter);
            if (person.Owner == EOwner::GONE || !healthy(*fighter)) continue;
            if (person.Owner == EOwner::PLAYER &&
                (person.Girl->health() < gladiators::TOO_HURT || !(present ? *present && (*present)(*person.Girl) : planned(*person.Girl)))) continue;
            field.push_back(fighter);
            --places;
        }
        return places;
    };
    for (int league = GOLD; league < QUALIFICATION; ++league) missing += take(league, CUP_PLACES[league]);
    for (int league = BRONZE; league >= GOLD && missing > 0; --league) missing = take(league, missing);
    if (missing > 0) take(QUALIFICATION, missing);
    return field;
}

std::map<int, double> cLeague::title_chances() const {
    // the chance of each to come so far; the blocks of the bracket that meet grow from round to round
    const auto& field = m_Cup.Field;
    const std::size_t size = field.size();
    std::vector<double> comes(size);
    std::vector<sArenaOpponent> women(size);
    for (std::size_t i = 0; i < size; ++i) {
        const auto* fighter = find(field[i]);
        if (!fighter || who(*fighter).Owner == EOwner::GONE) continue;
        comes[i] = 1;
        women[i] = as_opponent(*fighter);
    }
    const auto beats = [&](std::size_t a, std::size_t b) {
        return gladiators::win_chance(gladiators::strength(women[a]) + gladiators::advantage(women[a], women[b]) - gladiators::strength(women[b]),
                                      women[a].SecondBreath, women[b].SecondBreath);
    };
    for (std::size_t block = 1; block < size; block *= 2) {
        std::vector<double> next(size);
        for (std::size_t i = 0; i < size; ++i) {
            if (comes[i] <= 0) continue;
            const std::size_t others = (i / block ^ 1) * block;
            double wins = 0, somebody = 0;
            for (std::size_t j = others; j < std::min(size, others + block); ++j) {
                if (comes[j] <= 0) continue;
                somebody += comes[j];
                wins += comes[j] * beats(i, j);
            }
            next[i] = comes[i] * (wins + 1 - somebody);
        }
        comes = std::move(next);
    }
    std::map<int, double> result;
    for (std::size_t i = 0; i < size; ++i) if (comes[i] > 0) result[field[i]] = comes[i];
    return result;
}

void cLeague::invite() {
    m_Cup = {};
    m_Cup.Season = m_Season;
    m_Cup.Organiser = organiser();
    auto field = cup_field(nullptr);
    std::stable_sort(field.begin(), field.end(), [](auto* a, auto* b) { return a->rating() > b->rating(); });
    for (int i = static_cast<int>(field.size()) - 1; i > SEEDED; --i) std::swap(field[i], field[SEEDED + g_Dice.random(i - SEEDED + 1)]);
    for (const int seed : BRACKET) {
        if (seed < static_cast<int>(field.size())) m_Cup.Field.push_back(field[seed]->Id);
    }
    std::vector<std::string> own;
    for (const int id : m_Cup.Field) {
        if (owner(m_Fighters.at(id)) == EOwner::PLAYER) own.push_back(m_Fighters.at(id).Name);
    }
    if (own.empty()) return;
    tell(joined(own) + (own.size() == 1 ? " takes" : " take") + " part in the big tournament of the arena next week. " +
         "It is held by " + organiser_name(m_Cup.Organiser) + ". The prize is " + std::to_string(PRIZES[0]) +
         " gold, and the owner of the winner gets " + organiser_thanks(m_Cup.Organiser) + ".");
}

void cLeague::play_cup(const Present& present) {
    m_Cup.Played = true;
    m_Cup.Season = m_Season;
    m_Cup.Organiser = organiser();
    // whoever can not come makes way for the next in the table
    const auto best = cup_field(&present);
    std::vector<sFighter*> field;
    std::vector<sFighter*> others;
    for (auto* fighter : best) {
        if (!std::count(m_Cup.Field.begin(), m_Cup.Field.end(), fighter->Id)) others.push_back(fighter);
    }
    for (int& id : m_Cup.Field) {
        auto* fighter = get(id);
        if (!fighter || !std::count(best.begin(), best.end(), fighter)) {
            // she might be here although somebody better has come back since the invitation
            const auto person = fighter ? who(*fighter) : sPerson{nullptr, EOwner::GONE, nullptr};
            const bool comes = person.Owner != EOwner::GONE && healthy(*fighter) &&
                               (person.Owner != EOwner::PLAYER || (present && present(*person.Girl)));
            if (!comes && !others.empty()) {
                fighter = others.front();
                others.erase(others.begin());
            } else if (!comes) {
                fighter = nullptr;
            }
        }
        if (fighter && std::count(field.begin(), field.end(), fighter)) fighter = nullptr;
        id = fighter ? fighter->Id : 0;
        if (fighter) field.push_back(fighter);
    }

    std::map<const sFighter*, double> tired;
    for (int round = 0; field.size() > 1; ++round) {
        std::vector<sFighter*> next;
        for (std::size_t i = 0; i + 1 < field.size(); i += 2) {
            auto &a = *field[i], &b = *field[i + 1];
            const auto usual = as_opponent(b);
            const auto first = as_opponent(a, &usual), second = as_opponent(b, &first);
            const int advantage = gladiators::advantage(first, second);
            const double hers = gladiators::strength(first) - tired[&a], others = gladiators::strength(second) - tired[&b];
            const double lead = hers + advantage - others;
            const double chance = gladiators::win_chance(lead, first.SecondBreath, second.SecondBreath);
            const bool won = bout(a, b, lead, chance);
            auto &winner = won ? a : b, &loser = won ? b : a;
            bet_on(winner, loser, won ? chance : 1 - chance, true);
            const auto* own = who(winner).Girl;
            tired[&winner] += CUP_TIRED - (own && kitchen::hearty(*own) ? kitchen::LESS_TIRED : 0);
            const bool final_fight = field.size() == 2;
            const int left = static_cast<int>(field.size());        // 16, 8, 4, 2
            const int out = left > 8 ? 4 : left > 4 ? 3 : left > 2 ? 2 : 1;
            loser.Seasons[0] += CUP_RATING[out];
            if (final_fight) winner.Seasons[0] += CUP_RATING[0];
            for (auto* fighter : {&a, &b}) {
                ++((fighter == &winner) ? fighter->Wins : fighter->Losses);
                fighter->FoughtWeek = m_Week;
                count_streak(*fighter, fighter == &winner);
            }
            // what she drew the crowd with counts the style for the one who has the advantage
            const double shown_a = hers + std::max(0, advantage), shown_b = others + std::max(0, -advantage);
            m_Cup.Fights.push_back({GOLD, round, winner.Name, loser.Name, static_cast<int>(std::lround(won ? shown_a : shown_b)),
                                    static_cast<int>(std::lround(won ? shown_b : shown_a)),
                                    owner(a) == EOwner::PLAYER || owner(b) == EOwner::PLAYER});
            for (const bool is_first : {true, false}) {
                auto& fighter = is_first ? a : b;
                const auto person = who(fighter);
                if (person.Owner != EOwner::PLAYER) continue;
                m_Transfers.fought(fighter, is_first ? b : a, is_first == won, m_Week);
                sGirl& girl = *person.Girl;
                auto& run = m_Runs[girl.GetID()];
                const bool wins = is_first == won;
                ++run.Fights;
                run.Last.Won = wins;
                run.Last.Hers = is_first ? hers + advantage : others - advantage;
                run.Last.Others = is_first ? others : hers;
                run.Last.Chance = is_first ? chance : 1 - chance;
                girl.m_Gladiator.FoughtStyle = run.Last.Style = gladiators::EStyle((is_first ? first : second).Style);
                gladiators::learn(girl, wins, run.Last.Others - run.Last.Hers);
                static const char* rounds[] = {"In the first round", "In the quarterfinal", "In the semifinal", "In the final"};
                const auto& other = is_first ? second : first;
                run.Text += std::string(left > 8 ? rounds[0] : left > 4 ? rounds[1] : left > 2 ? rounds[2] : rounds[3]) +
                            (wins ? " she beat " : " she lost to ") + other.Name + ", " +
                            gladiators::with_article(gladiators::EStyle(other.Style)) + " of strength " +
                            std::to_string(std::lround(run.Last.Others)) + ", with a chance of " +
                            gladiators::percent_text(run.Last.Chance) + ".\n";
                if (wins && !final_fight) continue;
                run.Won = wins;
                run.Prize = PRIZES[wins ? 0 : out];
                gladiators::suffer(girl, run.Last);
                girl.m_Gladiator.Opponent = {};
            }
            next.push_back(&winner);
        }
        if (field.size() % 2) next.push_back(field.back());
        field = std::move(next);
    }
    if (field.empty()) return;
    m_Cup.Champion = field.front()->Name;
    const auto champion = who(*field.front());
    m_Cup.Own = champion.Owner == EOwner::PLAYER;
    add_legend(sLegend::CHAMPION, field.front()->Id, field.front()->full_name(), std::string("won the big tournament of ") + organiser_name(m_Cup.Organiser), m_Cup.Own);
    if (m_Cup.Own) {
        thank(m_Cup.Organiser, *champion.Girl);
        champion.Girl->m_Gladiator.EveningOffer = true;
        m_Parade.Girl = champion.Girl->GetID();
        m_Transfers.won_cup(*field.front(), *champion.Girl, m_Week);
        double_laurel();
    }
}

void cLeague::add_legend(int kind, int id, const std::string& name, const std::string& text, bool own) {
    m_Legends.insert(std::find_if(m_Legends.begin(), m_Legends.end(), [](const sLegend& entry) { return entry.Kind == sLegend::STREAK; }),
                     {kind, id, m_Season, name, text, 0, own});
    // the oldest champion of somebody else makes way
    if (kind != sLegend::CHAMPION && kind != sLegend::RACE_CHAMPION) return;
    const auto same = [&](const sLegend& entry) { return entry.Kind == kind; };
    if (std::count_if(m_Legends.begin(), m_Legends.end(), same) <= static_cast<long>(CHAMPIONS)) return;
    const auto old = std::find_if(m_Legends.begin(), m_Legends.end(), [&](const sLegend& entry) { return same(entry) && !entry.Own; });
    if (old != m_Legends.end()) m_Legends.erase(old);
}

void cLeague::double_laurel() {
    const auto& race = g_Game->races().big_race();
    if (!m_Cup.Played || !m_Cup.Own || m_Cup.Season != m_Season || !race.Own || race.Season != m_Season) return;
    for (const auto& entry : m_Legends) if (entry.Kind == sLegend::LAUREL && entry.Season == m_Season) return;
    const std::string names = m_Cup.Champion + " and " + race.Champion;
    add_legend(sLegend::LAUREL, 0, names, "won the double laurel: the big tournament and the big race of one season", true);
    tell("The double laurel is yours! " + names + " have won the big tournament and the big race of season " + std::to_string(m_Season) +
         " for your house, and the hall of fame will tell of it for ever.");
}

std::optional<sCupRun> cLeague::cup_fight(sGirl& girl, const Present& present) {
    start();
    m_Week = this_week();
    if (!m_Cup.Played) {
        const auto* her = get(girl);
        // she might be the next in line for somebody who does not come
        if (!her) return {};
        play_cup(present);
    }
    const auto run = m_Runs.find(girl.GetID());
    if (run == m_Runs.end()) return {};
    return run->second;
}

bool cLeague::use_blessing() {
    if (m_Blessings <= 0) return false;
    --m_Blessings;
    return true;
}

void cLeague::thank(int organiser, sGirl& champion, const std::string& won) {
    auto& factions = g_Game->factions();
    std::string text = champion.FullName() + " has won " + won + " of the arena! ";
    switch (organiser) {
        case CITY_HALL:
            factions.change(factions::EFaction::CITY_HALL, FAVOUR, "the tournament of the arena");
            m_LicenceDiscount = LICENCE_DISCOUNT;
            text += "The city hall is proud of her and gives you a quarter off your next licence of a brothel or an arena.";
            break;
        case MERCHANTS: {
            constexpr int MATERIALS = 2;
            g_Game->armory().add_rare(MATERIALS);
            text += "The guild of the merchants sent the rare raw materials for " + std::to_string(MATERIALS) +
                    " masterpieces. Your workshop can make them for a fighter.";
            break;
        }
        case NOBILITY:
            factions.change(factions::EFaction::NOBILITY, FAVOUR, "the tournament of the arena");
            g_Game->patrons().offer_soon();
            text += "The nobility talks of nothing else, and a patron may come to you sooner.";
            break;
        default:
            factions.change(factions::EFaction::CHURCH, FAVOUR, "the tournament of the arena");
            ++m_Blessings;
            text += "The church has blessed your arena: the next wound of a fighter heals at once.";
    }
    g_Game->push_message(text, COLOR_POSITIVE);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The end of the week
// ---------------------------------------------------------------------------------------------------------------------
void cLeague::tell(const std::string& text) {
    m_News.push_back(text);
    g_Game->push_message(text, COLOR_EMPHASIS);
}

/// She starts in the other league with as many points as the woman at this part of its table, from below. Her fights in
/// the old league no longer count.
void cLeague::move(sFighter& fighter, int league, double quantile) {
    fighter.Points = fighter.Opposition = fighter.Won = fighter.Lost = 0;
    if (league != QUALIFICATION) {
        const auto women = sorted(league);
        if (!women.empty()) {
            const auto* like = women[static_cast<std::size_t>((women.size() - 1) * (1 - quantile))];
            fighter.Points = like->Points;
            fighter.Opposition = like->Opposition;
        }
    } else {
        fighter.Form.clear();
    }
    fighter.League = league;
    fighter.Met.clear();
    fighter.Weeks = 0;
}

namespace {
    /// Whether a woman of the qualification has shown enough.
    bool qualified(const sFighter& fighter) {
        return static_cast<int>(fighter.Form.size()) >= ENOUGH && 2 * fighter.recent_wins() > static_cast<int>(fighter.Form.size());
    }
}

/// The best of the league below and the last of this one change places.
void cLeague::exchange(int upper) {
    auto up = sorted(upper + 1), down = sorted(upper);
    std::reverse(down.begin(), down.end());
    // who does not fight does not move up
    up.erase(std::remove_if(up.begin(), up.end(), [&](const sFighter* fighter) {
        return m_Week - fighter->FoughtWeek > QUALIFYING_WEEKS || (upper + 1 == QUALIFICATION && !qualified(*fighter));
    }), up.end());
    const std::size_t count = std::min({static_cast<std::size_t>(MOVES[upper]), up.size(), down.size()});
    std::vector<std::string> promoted, relegated;
    for (std::size_t i = 0; i < count; ++i) {
        if (owner(*up[i]) == EOwner::PLAYER) promoted.push_back(up[i]->Name);
        if (owner(*down[i]) == EOwner::PLAYER) relegated.push_back(down[i]->Name);
        move(*up[i], upper, 0.25);
        move(*down[i], upper + 1, 0.5);
    }
    if (!promoted.empty()) {
        tell(joined(promoted) + (promoted.size() == 1 ? " has" : " have") + " moved up into the " + name(upper) + " of the arena.");
    }
    if (!relegated.empty()) {
        tell(joined(relegated) + (relegated.size() == 1 ? " has" : " have") + " gone down into the " + name(upper + 1) + " of the arena.");
    }
}

/// Somebody left a league: the best from below takes her place, or a woman of the town comes.
void cLeague::refill() {
    for (int league = GOLD; league < QUALIFICATION; ++league) {
        while (static_cast<int>(sorted(league).size()) < PLACES[league]) {
            sFighter* next = nullptr;
            for (auto* fighter : sorted(league + 1)) {
                if (m_Week - fighter->FoughtWeek > QUALIFYING_WEEKS || (league + 1 == QUALIFICATION && !qualified(*fighter))) continue;
                next = fighter;
                break;
            }
            if (!next) {
                auto& woman = newcomer(league);
                move(woman, league, 0.25);
                continue;
            }
            move(*next, league, 0.25);
            if (owner(*next) == EOwner::PLAYER) {
                tell(next->Name + " has moved up into the " + std::string(name(league)) + " of the arena: there was a place free.");
            }
        }
    }
}

void cLeague::season_ends() {
    // some of the women of the town have had enough, and others come
    for (int i = 0; i < RETIRE; ++i) {
        constexpr int FROM[] = {GOLD, SILVER, SILVER, BRONZE, BRONZE};
        const int league = FROM[g_Dice.random(5)];
        std::vector<int> women;
        for (const auto* fighter : sorted(league)) {
            if (fighter->Kind == EKind::WOMAN) women.push_back(fighter->Id);
        }
        if (women.empty()) continue;
        m_Fighters.erase(women[g_Dice.random(static_cast<int>(women.size()))]);
        newcomer(league);
    }
    for (auto& [id, fighter] : m_Fighters) {
        fighter.Points = fighter.Opposition = fighter.Won = fighter.Lost = 0;
        fighter.Met.clear();
        std::rotate(fighter.Seasons.begin(), fighter.Seasons.end() - 1, fighter.Seasons.end());
        fighter.Seasons[0] = 0;
    }
    ++m_Season;
    m_Start = m_Week + 1;
}

/// Who is nobody's any more goes, except for a star: she goes on alone.
void cLeague::drop_gone() {
    for (auto it = m_Fighters.begin(); it != m_Fighters.end();) {
        auto& fighter = it->second;
        const auto person = who(fighter);
        const auto* famous = person.Owner == EOwner::GONE && !person.Girl && fighter.Star ? star(fighter.Name) : nullptr;
        if (famous) {
            // she had enough of her owner, or he of her, and fights on her own account
            const auto& before = famous->Fighter;
            fighter.Kind = EKind::STAR;
            fighter.Girl = 0;
            fighter.Style = before.Style;
            fighter.Skills = before.Skills;
            fighter.Experience = before.Experience;
            fighter.Gear = before.Gear;
            fighter.Owner.clear();
            fighter.Terms.left_player();
        }
        it = person.Owner == EOwner::GONE && !famous ? m_Fighters.erase(it) : std::next(it);
    }
    for (auto& [id, fighter] : m_Fighters) {
        if (const auto* her = girl(fighter)) fighter.Name = her->FullName();
    }
}

void cLeague::play_out() {
    start();
    const sLeagueDice dice(m_Dice, m_Rolling);
    m_Week = this_week();
    drop_gone();
    if (m_PlayedOut) return;
    m_PlayedOut = true;
    m_News.clear();
    if (m_Week - m_Start < ROUNDS) {
        play_rest();
        return;
    }
    // the player had nobody there
    if (!m_Cup.Played) {
        if (m_Cup.Field.empty()) invite();
        play_cup({});
    }
    if (!m_Cup.Fights.empty()) m_Best = m_Cup.Fights.back();
    m_News.push_back(m_Cup.Champion + " has won the big tournament of " + organiser_name(m_Cup.Organiser) + ".");
    if (!m_Cup.Own) g_Game->push_message(m_News.back(), COLOR_NEUTRAL);
}

void cLeague::week_end() {
    start();
    const sLeagueDice dice(m_Dice, m_Rolling);
    play_out();
    m_PlayedOut = false;
    m_Wagers.clear();
    const int round = std::clamp(m_Week - m_Start, 0, SEASON_WEEKS - 1) + 1;
    m_Bouts.clear();
    m_Runs.clear();
    rivals_train();

    // the qualification: who does not succeed gives up sooner or later, and others try it
    for (auto it = m_Fighters.begin(); it != m_Fighters.end();) {
        auto& fighter = it->second;
        bool leaves = false;
        if (fighter.League == QUALIFICATION && ++fighter.Weeks >= PATIENCE) {
            const auto person = who(fighter);
            if (person.Owner == EOwner::PLAYER) leaves = m_Week - fighter.FoughtWeek > PATIENCE && !planned(*person.Girl);
            else if (fighter.Kind == EKind::WOMAN) leaves = !g_Dice.percent(STAYS);
        }
        it = leaves ? m_Fighters.erase(it) : std::next(it);
    }
    for (int i = g_Dice.closed_uniform(1, 3); i > 0; --i) newcomer(QUALIFICATION);

    if (round <= ROUNDS && round % QUALIFYING_WEEKS == 0) exchange(BRONZE);
    if (round == ROUNDS / 2 || round > ROUNDS) {
        exchange(GOLD);
        exchange(SILVER);
    }
    if (round > ROUNDS) season_ends();
    rivals_enter(false);
    sign_up();
    refill();
    stories();
    m_Transfers.week(m_Week);

    // the next week
    ++m_Week;
    if (round == ROUNDS) {
        invite();
        return;
    }
    std::vector<sFighter*> own;
    for (auto& [id, fighter] : m_Fighters) {
        const auto person = who(fighter);
        if (person.Owner == EOwner::PLAYER && planned(*person.Girl) && healthy(fighter)) own.push_back(&fighter);
    }
    std::stable_sort(own.begin(), own.end(), [](auto* a, auto* b) { return a->score() > b->score(); });
    for (auto* fighter : own) {
        sGirl& her = *girl(*fighter);
        if (!guest(her.m_Gladiator.Opponent, m_Week)) opponent_of(her, fighter, {});
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The stories of the player's women
// ---------------------------------------------------------------------------------------------------------------------
const sFighter* cLeague::rival(const sFighter& fighter) const { return fighter.Rival ? find(fighter.Rival) : nullptr; }

std::string sWoman::full_name() const {
    return Nickname.empty() ? Name : Name + ", " + Nickname;
}

namespace {
    constexpr int NICKNAMES_EACH = 5;
    /// What the crowd calls her, by her style.
    constexpr const char* NICKNAMES[gladiators::NUM_STYLES][NICKNAMES_EACH] = {
            {"the Silver Blade", "the Swift", "the Dancing Sword", "the Duelist", "the Needle"},
            {"the Iron Wall", "the Anvil", "the Unbroken", "the Tower", "the Iron Rose"},
            {"the Spider", "the Fisher", "the Tide", "the Huntress", "the Snare"},
            {"the She-Wolf", "the Red Storm", "the Untamed", "the Bear", "the Thunder"},
            {"the Flame", "the Red Star", "the Salamander", "the Ember", "the Firebird"},
            {"the Ice Queen", "the Winter", "the White Lady", "the Frost", "the Snow Leopard"},
            {"the Untouchable", "the Guardian", "the Rune", "the Lantern", "the Stone Circle"},
            {"the Mirage", "the Thousand Faces", "the Moth", "the Mirror", "the Night Fox"},
    };

    const patrons::sPatron* noble(int index) { return patrons::cPatrons::patron(index); }
}

int cLeague::patron_pay(const sFighter& fighter) const {
    const auto* patron = noble(fighter.Patron);
    if (!patron || fighter.League > SILVER) return 0;
    return static_cast<int>(std::lround(patron->Budget * PATRON_PAY[fighter.League] / 1000.0)) * 10;
}

int cLeague::patrons_pay(cBuilding& building) {
    int gold = 0;
    building.girls().apply([&](sGirl& girl) {
        const auto* fighter = find(girl);
        const int pay = fighter ? patron_pay(*fighter) : 0;
        if (pay <= 0) return;
        gold += pay;
        girl.AddMessage("Her patron in the arena, " + noble(fighter->Patron)->Name + ", paid " + std::to_string(pay) + " gold for her this week.",
                        EImageBaseType::PROFILE, EVENT_SUMMARY);
    });
    return gold;
}

void cLeague::find_patron(sFighter& fighter, sGirl& girl, int percent) {
    const auto& form = fighter.Form;
    if (fighter.League > SILVER || form.size() < 3 || std::count(form.end() - 3, form.end(), 'W') < 2) return;
    int patrons = 0;
    std::set<int> taken;
    for (const auto& [id, other] : m_Fighters) {
        if (other.Patron < 0) continue;
        ++patrons;
        taken.insert(other.Patron);
    }
    for (const auto& [id, racer] : g_Game->races().racers()) if (racer.Patron >= 0) taken.insert(racer.Patron);
    if (patrons >= (arena::any_has(arena::BOXES) ? 2 : 1) || !g_Dice.percent(percent)) return;
    const int style = gladiators::style(girl);
    std::vector<int> fans;
    for (int i = 0; i < static_cast<int>(patrons::all().size()); ++i) {
        const auto& likes = noble(i)->Fighters;
        if (std::count(likes.begin(), likes.end(), style) && !taken.count(i) && !g_Game->patrons().engaged(i)) fans.push_back(i);
    }
    if (fans.empty()) return;
    fighter.Patron = fans[g_Dice.random(static_cast<int>(fans.size()))];
    tell(noble(fighter.Patron)->Name + " likes to watch " + fighter.Name + " fight and has become her patron: " +
         std::to_string(patron_pay(fighter)) + " gold a week, as long as she stays in the " + name(fighter.League) +
         (fighter.League == SILVER ? " or rises" : " or the one below") + " and does not lose " + std::to_string(PATRON_LOSSES) + " fights in a row.");
}

bool cLeague::seen_by_nobles(sGirl& girl, int percent) {
    auto* fighter = get(girl);
    if (!fighter || fighter->Patron >= 0) return false;
    find_patron(*fighter, girl, percent);
    return fighter->Patron >= 0;
}

void cLeague::stories() {
    for (auto& [id, fighter] : m_Fighters) {
        const auto person = who(fighter);
        if (person.Owner != EOwner::PLAYER) {
            // she has another owner now
            fighter.Patron = -1;
            fighter.Rival = 0;
            fighter.Past.clear();
            continue;
        }
        sGirl& girl = *person.Girl;
        for (auto it = fighter.Past.begin(); it != fighter.Past.end();) it = m_Fighters.count(it->first) ? std::next(it) : fighter.Past.erase(it);
        if (fighter.Rival && !m_Fighters.count(fighter.Rival)) fighter.Rival = 0;

        if (fighter.League <= SILVER) ++fighter.HighWeeks;
        if (fighter.Nickname.empty() && (fighter.League == GOLD || fighter.HighWeeks >= NICKNAME_WEEKS)) {
            fighter.Nickname = NICKNAMES[gladiators::style(girl)][gladiators::lot(girl) % NICKNAMES_EACH];
            girl.fame(NICKNAME_FAME);
            tell("The crowd has given " + fighter.Name + " a name of her own: " + fighter.Nickname + ".");
        }

        if (fighter.Patron < 0) {
            find_patron(fighter, girl);
            continue;
        }
        const std::string patron = noble(fighter.Patron) ? noble(fighter.Patron)->Name : "";
        const auto& form = fighter.Form;
        const bool beaten = form.size() >= PATRON_LOSSES && std::count(form.end() - PATRON_LOSSES, form.end(), 'L') == PATRON_LOSSES;
        if (patron.empty() || fighter.League > SILVER || beaten) {
            fighter.Patron = -1;
            tell(patron + " is no longer the patron of " + fighter.Name + (beaten ? ": she lost " + std::to_string(PATRON_LOSSES) + " fights in a row."
                                                                                  : ": she has gone down into the " + std::string(name(fighter.League)) + "."));
        } else if (!gladiators::wounded(girl) && g_Dice.percent(PATRON_SHOW)) {
            g_Game->factions().change(factions::EFaction::NOBILITY, PATRON_NOBILITY, "a show of your fighter at a ball");
            girl.fame(2);
            tell(patron + " asked " + fighter.Name + " to show her art at a ball, against one of the guards of the house. The nobility liked it.");
        }
    }
}

std::string cLeague::why_not_retire(const sGirl& girl) const {
    if (girl.m_Gladiator.Retired) return "She has ended her career.";
    if (!find(girl)) return "She does not fight in the league.";
    const int experience = static_cast<int>(gladiators::experience(girl));
    if (experience < RETIRE_FROM) {
        return "A career ends with honours from an experience of " + std::to_string(RETIRE_FROM) + ". She has " + std::to_string(experience) + ".";
    }
    if (freedom::promised(girl)) return "She fights for her freedom. You have promised it to her.";
    if (gladiators::wounded(girl)) return "She is wounded. Her last fight has to wait.";
    return "";
}

int cLeague::farewell(const sGirl& girl) const {
    const auto* her = find(girl);
    return her ? RETIRE_FIGHTS * PAY[her->League].Win : 0;
}

std::string cLeague::retire(sGirl& girl) {
    if (const auto why_not = why_not_retire(girl); !why_not.empty()) return why_not;
    const auto& her = *get(girl);
    const int gold = farewell(girl);
    add_legend(sLegend::RETIRED, her.Id, her.full_name(), "retired from the " + std::string(name(her.League)) + ", " + std::to_string(her.Wins) + " won, " +
               std::to_string(her.Losses) + " lost", true);
    const std::string text = her.full_name() + " fought for the last time, and the whole town came to see it. It brought " + std::to_string(gold) +
                             " gold, and her name is in the hall of fame. Now she can be the Doctore or the announcer of your arena, a guard, "
                             "your own bodyguard, or a recruiter.";
    leaves(her.Id);
    for (auto& [id, other] : m_Fighters) {
        if (other.Rival && !m_Fighters.count(other.Rival)) other.Rival = 0;
    }
    g_Game->gold().misc_credit(gold);
    kit::take_off(girl);
    girl.fame(RETIRE_FAME);
    girl.gain_trait(traits::ARENA_LEGEND);
    girl.m_Gladiator.Retired = true;
    girl.m_Gladiator.Opponent = {};
    for (JOBS* job : {&girl.m_DayJob, &girl.m_NightJob}) {
        if (gladiators::is_fight(*job)) *job = JOB_RESTING;
    }
    return text;
}

int cLeague::own_legends() const {
    std::set<int> women;
    for (const auto& entry : m_Legends) {
        if (entry.Own && entry.Kind != sLegend::STREAK) women.insert(entry.Id);
    }
    return static_cast<int>(women.size());
}

// ---------------------------------------------------------------------------------------------------------------------
//  Saves
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    constexpr const char* LEGEND_KINDS[] = {"champion", "streak", "retired", "race champion", "retired racer", "laurel"};

    const char* kind_id(EKind kind) { return kind == EKind::STAR ? "star" : kind == EKind::GIRL ? "girl" : "woman"; }

    template<class Container>
    std::string numbers(const Container& list) {
        std::string text;
        for (const int number : list) text += (text.empty() ? "" : " ") + std::to_string(number);
        return text;
    }

    std::vector<int> numbers(const tinyxml2::XMLElement& el, const char* attribute) {
        std::vector<int> result;
        std::istringstream words(el.Attribute(attribute) ? el.Attribute(attribute) : "");
        for (int number; words >> number;) result.push_back(number);
        return result;
    }

    std::string text_of(const tinyxml2::XMLElement& el, const char* attribute) {
        return el.Attribute(attribute) ? el.Attribute(attribute) : "";
    }

    void save_note(tinyxml2::XMLElement& el, const sNote& note) {
        el.SetAttribute("League", note.League);
        el.SetAttribute("Round", note.Round);
        el.SetAttribute("Winner", note.Winner.c_str());
        el.SetAttribute("Loser", note.Loser.c_str());
        el.SetAttribute("WinnerStrength", note.WinnerStrength);
        el.SetAttribute("LoserStrength", note.LoserStrength);
        if (note.Own) el.SetAttribute("Own", true);
    }

    sNote load_note(const tinyxml2::XMLElement& el) {
        return {el.IntAttribute("League", QUALIFICATION), el.IntAttribute("Round", 0), text_of(el, "Winner"), text_of(el, "Loser"),
                el.IntAttribute("WinnerStrength", 0), el.IntAttribute("LoserStrength", 0), el.BoolAttribute("Own", false)};
    }
}

void sWoman::save_story(tinyxml2::XMLElement& el) const {
    if (!Past.empty()) {
        std::vector<int> past;
        for (const auto& [other, met] : Past) past.insert(past.end(), {other, met.Wins, met.Losses});
        el.SetAttribute("Past", numbers(past).c_str());
    }
    if (Rival) {
        el.SetAttribute("Rival", Rival);
        el.SetAttribute("RivalWeek", RivalWeek);
    }
    if (!Nickname.empty()) el.SetAttribute("Nickname", Nickname.c_str());
    if (HighWeeks) el.SetAttribute("HighWeeks", HighWeeks);
    if (const auto* patron = noble(Patron)) el.SetAttribute("Patron", patron->Name.c_str());
    if (Star) el.SetAttribute("Star", true);
    Terms.save(el);
}

void sWoman::load_story(const tinyxml2::XMLElement& el) {
    const auto past = numbers(el, "Past");
    for (std::size_t i = 0; i + 2 < past.size(); i += 3) Past[past[i]] = {past[i + 1], past[i + 2]};
    Rival = el.IntAttribute("Rival", 0);
    RivalWeek = el.IntAttribute("RivalWeek", 0);
    Nickname = text_of(el, "Nickname");
    HighWeeks = el.IntAttribute("HighWeeks", 0);
    if (const std::string patron = text_of(el, "Patron"); !patron.empty()) {
        const auto& all = patrons::all();
        const auto found = std::find_if(all.begin(), all.end(), [&](const auto& noble) { return noble.Name == patron; });
        if (found != all.end()) Patron = static_cast<int>(found - all.begin());
    }
    Star = el.BoolAttribute("Star", false);
    Terms.load(el);
}

void cLeague::save(tinyxml2::XMLElement& el) const {
    if (m_Fighters.empty()) return;
    el.SetAttribute("Season", m_Season);
    el.SetAttribute("Start", m_Start);
    el.SetAttribute("NextId", m_NextId);
    if (m_LicenceDiscount) el.SetAttribute("LicenceDiscount", m_LicenceDiscount);
    if (m_Blessings) el.SetAttribute("Blessings", m_Blessings);
    for (const auto& [id, fighter] : m_Fighters) {
        auto& node = PushNewElement(el, "Fighter");
        node.SetAttribute("Id", id);
        node.SetAttribute("Kind", kind_id(fighter.Kind));
        node.SetAttribute("Name", fighter.Name.c_str());
        if (fighter.Kind == EKind::GIRL) {
            node.SetAttribute("Girl", std::to_string(fighter.Girl).c_str());
        } else {
            node.SetAttribute("Style", gladiators::style_id(fighter.Style));
            node.SetAttribute("Skills", fighter.Skills);
            node.SetAttribute("Experience", fighter.Experience);
            if (!fighter.Owner.empty()) node.SetAttribute("Owner", fighter.Owner.c_str());
        }
        if (fighter.Gear > 0) node.SetAttribute("Gear", fighter.Gear);
        node.SetAttribute("League", fighter.League);
        if (fighter.Points) node.SetAttribute("Points", fighter.Points);
        if (fighter.Opposition) node.SetAttribute("Opposition", fighter.Opposition);
        if (!fighter.Met.empty()) node.SetAttribute("Met", numbers(fighter.Met).c_str());
        if (!fighter.Form.empty()) node.SetAttribute("Form", fighter.Form.c_str());
        if (fighter.Won) node.SetAttribute("Won", fighter.Won);
        if (fighter.Lost) node.SetAttribute("Lost", fighter.Lost);
        if (fighter.Wins) node.SetAttribute("Wins", fighter.Wins);
        if (fighter.Losses) node.SetAttribute("Losses", fighter.Losses);
        if (fighter.rating()) node.SetAttribute("Seasons", numbers(fighter.Seasons).c_str());
        if (fighter.Weeks) node.SetAttribute("Weeks", fighter.Weeks);
        if (fighter.HealedWeek) node.SetAttribute("HealedWeek", fighter.HealedWeek);
        if (fighter.FoughtWeek >= 0) node.SetAttribute("FoughtWeek", fighter.FoughtWeek);
        if (fighter.Streak) node.SetAttribute("Streak", fighter.Streak);
        fighter.save_story(node);
    }
    if (m_Cup.Season > 0) {
        auto& cup = PushNewElement(el, "Tournament");
        cup.SetAttribute("Season", m_Cup.Season);
        cup.SetAttribute("Organiser", m_Cup.Organiser);
        cup.SetAttribute("Field", numbers(m_Cup.Field).c_str());
        cup.SetAttribute("Champion", m_Cup.Champion.c_str());
        cup.SetAttribute("Own", m_Cup.Own);
        cup.SetAttribute("Played", m_Cup.Played);
        for (const auto& fight : m_Cup.Fights) save_note(PushNewElement(cup, "Fight"), fight);
    }
    if (!m_Best.Winner.empty()) save_note(PushNewElement(el, "BestFight"), m_Best);
    for (const auto& entry : m_Legends) {
        auto& node = PushNewElement(el, "Legend");
        node.SetAttribute("Kind", LEGEND_KINDS[entry.Kind]);
        node.SetAttribute("Id", entry.Id);
        node.SetAttribute("Season", entry.Season);
        node.SetAttribute("Name", entry.Name.c_str());
        node.SetAttribute("Text", entry.Text.c_str());
        if (entry.Count) node.SetAttribute("Count", entry.Count);
        if (entry.Own) node.SetAttribute("Own", true);
    }
    for (const auto& text : m_News) PushNewElement(el, "News").SetText(text.c_str());
    m_Parade.save(el);
    m_Transfers.save(el);
}

/// Who was one of the stars when the game was saved and is not any more makes way for the one who came instead of her.
void cLeague::change_stars() {
    const auto known = [&](const std::string& name) {
        return std::any_of(m_Fighters.begin(), m_Fighters.end(), [&](const auto& entry) { return entry.second.Name == name; });
    };
    std::vector<const sStar*> missing;
    for (const auto& one : stars()) if (!known(one.Fighter.Name)) missing.push_back(&one);
    std::vector<int> old;
    for (const auto& [id, fighter] : m_Fighters) if (fighter.Star && !star(fighter.Name)) old.push_back(id);
    for (const int id : old) {
        auto& before = m_Fighters.at(id);
        const sStar* next = missing.empty() ? nullptr : missing.front();
        if (next) missing.erase(missing.begin());
        if (before.Girl) {
            // she belongs to somebody and stays with him, and the new one begins where everybody does
            before.Star = false;
            if (next) add(next->Fighter, QUALIFICATION);
            continue;
        }
        if (!next) continue;
        auto after = before;
        after.Name = next->Fighter.Name;
        after.Style = next->Fighter.Style;
        after.Skills = next->Fighter.Skills;
        after.Experience = next->Fighter.Experience;
        after.Gear = next->Fighter.Gear;
        after.Owner = next->Fighter.Owner;
        after.Terms = next->Fighter.Terms;
        before = std::move(after);
    }
}

void cLeague::load(const tinyxml2::XMLElement* el) {
    reset();
    if (!el) return;
    m_Season = std::max(1, el->IntAttribute("Season", 1));
    m_Start = el->IntAttribute("Start", 0);
    m_NextId = el->IntAttribute("NextId", 1);
    m_LicenceDiscount = el->IntAttribute("LicenceDiscount", 0);
    m_Blessings = el->IntAttribute("Blessings", 0);
    m_Parade.load(*el);
    for (const auto& node : IterateChildElements(*el, "Fighter")) {
        sFighter fighter;
        fighter.Id = node.IntAttribute("Id", 0);
        const std::string kind = text_of(node, "Kind");
        fighter.Kind = kind == "star" ? EKind::STAR : kind == "girl" ? EKind::GIRL : EKind::WOMAN;
        fighter.Name = text_of(node, "Name");
        if (fighter.Id <= 0) continue;
        if (fighter.Kind == EKind::GIRL) fighter.Girl = std::strtoull(text_of(node, "Girl").c_str(), nullptr, 10);
        fighter.Style = std::max<int>(0, gladiators::style_from(node.Attribute("Style")));
        fighter.Skills = node.DoubleAttribute("Skills", 0);
        fighter.Experience = node.DoubleAttribute("Experience", 0);
        fighter.Gear = node.DoubleAttribute("Gear", 0);
        fighter.Owner = text_of(node, "Owner");
        fighter.League = std::clamp<int>(node.IntAttribute("League", QUALIFICATION), GOLD, QUALIFICATION);
        fighter.Points = node.IntAttribute("Points", 0);
        fighter.Opposition = node.IntAttribute("Opposition", 0);
        fighter.Met = numbers(node, "Met");
        fighter.Form = text_of(node, "Form");
        fighter.Won = node.IntAttribute("Won", 0);
        fighter.Lost = node.IntAttribute("Lost", 0);
        fighter.Wins = node.IntAttribute("Wins", 0);
        fighter.Losses = node.IntAttribute("Losses", 0);
        const auto seasons = numbers(node, "Seasons");
        for (std::size_t i = 0; i < seasons.size() && i < fighter.Seasons.size(); ++i) fighter.Seasons[i] = seasons[i];
        fighter.Weeks = node.IntAttribute("Weeks", 0);
        fighter.HealedWeek = node.IntAttribute("HealedWeek", 0);
        fighter.FoughtWeek = node.IntAttribute("FoughtWeek", -1);
        fighter.Streak = node.IntAttribute("Streak", 0);
        fighter.load_story(node);
        fighter.Star |= fighter.Kind == EKind::STAR;
        m_NextId = std::max(m_NextId, fighter.Id + 1);
        m_Fighters[fighter.Id] = std::move(fighter);
    }
    change_stars();
    if (const auto* cup = el->FirstChildElement("Tournament")) {
        m_Cup.Season = cup->IntAttribute("Season", 0);
        m_Cup.Organiser = cup->IntAttribute("Organiser", CITY_HALL);
        m_Cup.Field = numbers(*cup, "Field");
        m_Cup.Champion = text_of(*cup, "Champion");
        m_Cup.Own = cup->BoolAttribute("Own", false);
        m_Cup.Played = cup->BoolAttribute("Played", false);
        for (const auto& fight : IterateChildElements(*cup, "Fight")) m_Cup.Fights.push_back(load_note(fight));
    }
    if (const auto* best = el->FirstChildElement("BestFight")) m_Best = load_note(*best);
    for (const auto& node : IterateChildElements(*el, "Legend")) {
        const std::string kind = text_of(node, "Kind");
        const int id = static_cast<int>(std::find(std::begin(LEGEND_KINDS), std::end(LEGEND_KINDS), kind) - std::begin(LEGEND_KINDS));
        if (id > sLegend::LAUREL) continue;
        m_Legends.push_back({id, node.IntAttribute("Id", 0), node.IntAttribute("Season", 1), text_of(node, "Name"), text_of(node, "Text"),
                             node.IntAttribute("Count", 0), node.BoolAttribute("Own", false)});
    }
    for (const auto& text : IterateChildElements(*el, "News")) {
        if (text.GetText()) m_News.emplace_back(text.GetText());
    }
    m_Transfers.load(*el);
}
} // namespace league
