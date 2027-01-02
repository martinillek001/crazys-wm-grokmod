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


#include "ArenaWatch.h"
#include "Transfers.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <tinyxml2.h>
#include "ArenaKit.h"
#include "ArenaPatients.h"
#include "CLog.h"
#include "Trophies.h"
#include "Audience.h"
#include "Constants.h"
#include "Factions.h"
#include "Family.h"
#include "Fear.h"
#include "FreedomFight.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Poaching.h"
#include "ArenaBusiness.h"
#include "Prison.h"
#include "Races.h"
#include "Stable.h"
#include "Stamina.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/constants.h"
#include "images/cImageLookup.h"
#include "sConfig.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "utils/DirPath.h"
#include "utils/string.hpp"
#include "xml/util.h"

extern cRng g_Dice;
extern cConfig cfg;

namespace transfers {
using league::EKind;
using league::EOwner;
using league::sFighter;
using league::sWoman;

namespace {
    constexpr const char* WISHES[NUM_WISHES] = {"", "half", "glory", "gear", "teacher", "safety", "fights", "faith", "strong", "revenge", "learning", "friend", "horse"};
    constexpr const char* DISLIKES[NUM_DISLIKES] = {"", "fear", "cruelty", "word", "robbery", "slaves", "weak", "church", "war", "work", "woman"};

    constexpr int LATELY = 4;                   ///< weeks for what the player or his men did
    constexpr int BROKEN_WEEKS = 52;            ///< so long nobody forgets a broken word
    constexpr int BEATEN_WEEKS = 26;
    constexpr double TEACHER_KNOWS = 80;
    constexpr int GOOD_CHARIOT = 3;             ///< a step of the chariot (Stable.h)
    constexpr int STAR_AGE = 25;                ///< all of the stars are grown women
    constexpr double RECORD_GEAR[] = {14, 10, 6, 2};        ///< what her next owner gives her, by the league
    constexpr double GEAR_EXCELLENT = 15, GEAR_DECENT = 8, GEAR_WEAPON = 4;     ///< what of her gear comes with her
    constexpr int OBEDIENCE_WISH = 1, HAPPINESS_WISH = 2;   ///< a week, for a slave whose wish is fulfilled
    constexpr int OBEDIENCE_UNFREE = -15, HAPPINESS_UNFREE = -20;               ///< who won the tournament and stays a slave

    int this_week() { return static_cast<int>(g_Game->get_weeks_played()); }

    bool lately(int then, int weeks, int now = this_week()) { return then >= 0 && now - then < weeks; }

    int find_id(const char* const* ids, int count, const char* id) {
        for (int i = 1; id && i < count; ++i) if (std::string(ids[i]) == id) return i;
        return 0;
    }

    /// Always the same number for the same name.
    std::uint64_t number_of(const std::string& name, int which) {
        std::uint64_t number = 14695981039346656037ull;     // FNV-1a
        for (const unsigned char letter : name + char('a' + which)) number = (number ^ letter) * 1099511628211ull;
        number ^= number >> 32;
        number *= 0xD6E8FEB86659FD93ull;
        return number ^ number >> 32;
    }

    std::string weeks_text(int weeks) { return weeks == 1 ? "a week" : std::to_string(weeks) + " weeks"; }

    std::string gold_text(int gold) { return std::to_string(gold) + " gold"; }

    std::string times_text(int percent) {
        return percent == 100 ? "her market price" : percent == 150 ? "one and a half times her market price"
               : percent == 200 ? "twice her market price" : std::to_string(percent / 100) + " times her market price";
    }

    /// Whether this girl of the player does no other work than to fight.
    bool only_fights(const sGirl& girl) {
        for (const bool night : {false, true}) {
            const JOBS job = stamina::planned(girl, night);
            if (job != JOB_RESTING && job != JOB_UNSET && job != JOB_FIGHTTRAIN && job != JOB_GETHEALING && job != JOB_RACER && !gladiators::is_fight(job)) return false;
        }
        return true;
    }

    /// Some free girls are bound to the player by more than a contract.
    bool bound(const sGirl& girl) {
        return is_your_daughter(girl) || family::is_wife(girl) || audience::is_ward(girl) || prison::in_debt(girl);
    }

    template<class F> bool any_girl(F&& wanted) {
        for (const auto& building : g_Game->buildings().buildings()) {
            bool found = false;
            building->girls().visit([&](const sGirl& girl) { found = found || (!girl.is_dead() && wanted(girl)); });
            if (found) return true;
        }
        return false;
    }

    bool owns(BuildingType type) {
        const auto& all = g_Game->buildings().buildings();
        return std::any_of(all.begin(), all.end(), [&](const auto& building) { return building->type() == type; });
    }

    bool works_as(const sGirl& girl, JOBS job) { return stamina::planned(girl, false) == job || stamina::planned(girl, true) == job; }

    /// How much the people around his arena fear him.
    int fear_of_arena() {
        int most = 0;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::ARENA) most = std::max(most, g_Game->fear().value(fear::of_building(*building)));
        }
        return most;
    }

    bool feared() { return fear_of_arena() >= fear::FEARED; }

    bool church_likes_him() {
        return static_cast<int>(g_Game->factions().tier(factions::EFaction::CHURCH)) >= static_cast<int>(factions::ETier::FAVOURABLE);
    }

    /// The player gets what he saw in the ring, whatever her traits add.
    void set_skills(sGirl& girl, const sArenaOpponent& as) {
        const auto& style = gladiators::data(gladiators::EStyle(as.Style));
        const int skills = static_cast<int>(std::lround(as.Skills));
        const auto exactly = [&](auto id, auto&& set) {
            int value = skills;
            set(value);
            // more than once: nobody has more than 100, and what is above that can not be seen
            for (int i = 0; i < 4 && girl.get_attribute_bare(id) != skills; ++i) {
                value = std::clamp(value + skills - girl.get_attribute_bare(id), 0, 100);
                set(value);
            }
        };
        const SKILLS main = style.Magic ? SKILL_MAGIC : SKILL_COMBAT;
        exactly(main, [&](int value) { girl.set_skill_direct(main, value); });
        for (STATS stat : {style.First, style.Second, STAT_CONSTITUTION}) exactly(stat, [&](int value) { girl.set_stat(stat, value); });
    }

    /// The same for a racer. In what part of the race she is good comes from a few of her stats, and her hand with horses
    /// makes up for the difference.
    void set_racing(sGirl& girl, const races::sRacer& as) {
        const auto exactly = [&](auto id, double wanted, auto&& set) {
            const int goal = std::clamp(static_cast<int>(std::lround(wanted)), 0, 100);
            int value = goal;
            set(value);
            for (int i = 0; i < 4 && girl.get_attribute_bare(id) != goal; ++i) {
                value = std::clamp(value + goal - girl.get_attribute_bare(id), 0, 100);
                set(value);
            }
        };
        constexpr STATS STATS_OF[races::PARTS] = {STAT_CONFIDENCE, STAT_CONSTITUTION, STAT_AGILITY, STAT_STRENGTH};
        std::array<double, races::PARTS> wanted{};
        // 3 points of a stat are one in the race (Races.cpp), but nobody has more than 100: the best are good at everything
        for (double part = 3; part > 0; part -= 0.5) {
            const double over = std::max(0.0, as.Skills + part * *std::max_element(as.Parts.begin(), as.Parts.end()) - 100);
            for (int i = 0; i < races::PARTS; ++i) wanted[i] = as.Skills + part * as.Parts[i] - over;
            if (as.Skills - 0.20 * wanted[0] - 0.15 * wanted[1] - 0.30 * wanted[2] <= 35) break;
        }
        for (int i = 0; i < races::PARTS; ++i) exactly(STATS_OF[i], wanted[i], [&](int value) { girl.set_stat(STATS_OF[i], value); });
        for (int i = 0; i < 3; ++i) {
            const double missing = (as.Skills - races::skills(girl)) / 0.35;
            if (std::abs(missing) < 1) break;
            exactly(SKILL_ANIMALHANDLING, girl.animalhandling() + missing, [&](int value) { girl.set_skill_direct(SKILL_ANIMALHANDLING, value); });
        }
        girl.m_Racing.Experience = as.Experience;
    }

    const races::sRacer& racer(const sWoman& woman) { return static_cast<const races::sRacer&>(woman); }

    /// What the files say of her, if she is one of the stars.
    const league::sStory* story_of(const sWoman& woman) {
        if (!woman.Star) return nullptr;
        if (woman.Races) return races::star(woman.Name);
        return league::star(woman.Name);
    }

    const sWoman* star_of(const sWoman& woman) {
        if (!woman.Star) return nullptr;
        if (woman.Races) {
            const auto* star = races::star(woman.Name);
            return star ? &star->Racer : nullptr;
        }
        const auto* star = league::star(woman.Name);
        return star ? &star->Fighter : nullptr;
    }

    int key(const sWoman& woman) { return woman.Races ? -woman.Id : woman.Id; }

    const char* noun(const sWoman& woman) { return woman.Races ? "racer" : "fighter"; }

    /// The dice are these while it lives, so that the same woman is always the same girl.
    class sOwnDice {
    public:
        explicit sOwnDice(std::uint64_t seed) {
            m_Dice.seed(static_cast<unsigned>(seed));
            std::swap(g_Dice, m_Dice);
        }
        ~sOwnDice() { std::swap(g_Dice, m_Dice); }
        sOwnDice(const sOwnDice&) = delete;
        sOwnDice& operator=(const sOwnDice&) = delete;
    private:
        cRng m_Dice;
    };
}

std::string short_wish(int wish) {
    static const char* names[NUM_WISHES] = {"", "Half", "Glory", "Good arms", "A teacher", "Safety", "Only fights", "Faith", "A strong owner", "Revenge", "A school", "A friend", "A horse"};
    return names[std::clamp<int>(wish, NO_WISH, NUM_WISHES - 1)];
}

int wish_from(const char* id) { return find_id(WISHES, NUM_WISHES, id); }

int dislike_from(const char* id) { return find_id(DISLIKES, NUM_DISLIKES, id); }

namespace {
    /// Other folders where files or pictures of the stars can be.
    std::vector<DirPath> other_stars_folders() {
        std::vector<DirPath> folders;
        for (const auto& path : DirPath::split_search_path(cfg.arena())) folders.emplace_back(DirPath::expand_path(path).c_str());
        for (const auto& path : DirPath::split_search_path(cfg.characters())) {
            folders.push_back(DirPath(DirPath::expand_path(path).c_str()) << STARS_FOLDER);
        }
        return folders;
    }

    /// How far from what is asked for a picture of the right kind can be, as in cImageLookup.
    constexpr int MAX_PICTURE_COST = 250;

    /// The path in one way of writing it, to compare two of them.
    std::string plain_path(std::string path) {
        std::replace(path.begin(), path.end(), '\\', '/');
        while (path.rfind("./", 0) == 0) path.erase(0, 2);
        for (auto at = path.find("/./"); at != std::string::npos; at = path.find("/./")) path.erase(at, 2);
        while (path.size() > 1 && path.back() == '/') path.pop_back();
        return path;
    }
}

namespace {
    bool same_folder(const DirPath& a, const DirPath& b) {
        std::error_code error;
        return plain_path(a.str()) == plain_path(b.str()) || std::filesystem::equivalent(a.str(), b.str(), error);
    }
}

bool is_stars_folder(const DirPath& folder) {
    const auto others = other_stars_folders();
    return same_folder(DirPath(game_stars_folder.c_str()), folder) ||
           std::any_of(others.begin(), others.end(), [&](const DirPath& other) { return same_folder(other, folder); });
}

std::string star_named(const std::string& name) {
    const auto wanted = tolower(name);
    for (const auto& star : league::stars()) if (tolower(star.Fighter.Name) == wanted) return star.Fighter.Name;
    for (const auto& star : races::stars()) if (tolower(star.Racer.Name) == wanted) return star.Racer.Name;
    return "";
}

std::string star_pictures(const std::string& name) {
    std::vector<DirPath> folders{DirPath(game_stars_folder.c_str())};
    for (const auto& path : DirPath::split_search_path(cfg.arena())) folders.emplace_back(DirPath::expand_path(path).c_str());
    for (const auto& folder : folders) {
        const auto pictures = DirPath(folder) << name;
        if (pictures.is_directory()) return pictures.str();
    }
    return "";
}

std::vector<std::string> ignored_star_files() {
    std::vector<std::string> found;
    std::vector<DirPath> seen{DirPath(game_stars_folder.c_str())};
    std::vector<std::string> names;
    for (const auto& star : league::stars()) names.push_back(star.Fighter.Name);
    for (const auto& star : races::stars()) names.push_back(star.Racer.Name);
    for (const auto& folder : other_stars_folders()) {
        if (!folder.is_directory() || std::any_of(seen.begin(), seen.end(), [&](const DirPath& other) { return same_folder(other, folder); })) continue;
        seen.push_back(folder);
        for (const auto& name : names) {
            const auto file = DirPath(folder) << (name + ".girlsx"), pictures = DirPath(folder) << name;
            if (std::ifstream(file.str())) found.push_back(name + " (" + file.str() + ")");
            if (pictures.is_directory() && !same_folder(pictures, DirPath(star_pictures(name).c_str()))) found.push_back(name + ", pictures (" + pictures.str() + ")");
        }
    }
    return found;
}

std::string portrait(const league::sWoman& woman) {
    const sGirl* girl = g_Game->league().girl(woman);
    const std::string folder = girl ? girl->GetImageFolder().str() : woman.Star ? star_pictures(woman.Name) : "";
    if (folder.empty()) return "";
    const std::uint64_t seed = 1000 + (girl ? girl->GetID() : static_cast<std::uint64_t>(woman.Id));
    const auto spec = [girl](EImageBaseType image) {
        return girl ? girl->MakeImageSpec(image) : sImageSpec(image, ESexParticipants::ANY, ETriValue::Maybe, ETriValue::Maybe, ETriValue::Maybe);
    };
    auto& lookup = g_Game->image_lookup();
    const auto work = woman.Races ? EImageBaseType::RACE : EImageBaseType::COMBAT;
    // only pictures of exactly this kind: find_image() would take a profile now and then although there is one of a fight
    for (const auto image : {work, EImageBaseType::PORTRAIT, EImageBaseType::PROFILE, woman.Races ? EImageBaseType::COMBAT : EImageBaseType::RACE}) {
        std::vector<std::string> files;
        int best = 0;
        for (const auto& [record, cost] : lookup.find_images(folder, spec(image), MAX_PICTURE_COST)) {
            if (record->Attributes.BasicImage != image) continue;
            if (files.empty() || cost < best) {
                files.clear();
                best = cost;
            }
            if (cost == best) files.push_back(record->FileName);
        }
        if (!files.empty()) return (DirPath(folder.c_str()) << files[seed % files.size()]).str();
    }
    return girl ? lookup.find_image(folder, spec(work), seed) : "";
}

std::shared_ptr<sGirl> star_from_file(const std::string& name) {
    const DirPath folder(game_stars_folder.c_str());
    const std::string file = (DirPath(folder) << (name + ".girlsx")).str();
    if (!std::ifstream(file)) return nullptr;
    try {
        const auto doc = LoadXMLDocument(file);
        const auto* root = doc->RootElement();
        const auto* el = root ? root->FirstChildElement("Girl") : nullptr;
        if (!el) throw std::runtime_error("there is no girl in it");
        auto girl = sGirl::LoadFromTemplate(*el);
        // she is a woman of the league, and not one of the girls one can meet in town
        girl->SetUnique(false);
        const auto pictures = star_pictures(name);
        girl->SetImageFolder(pictures.empty() ? DirPath(folder) << name : DirPath(pictures.c_str()));
        cGirls::CalculateGirlType(*girl);
        return girl;
    } catch (const std::exception& error) {
        g_LogFile.error("arena", "Can not read the girl file '", file, "': ", error.what());
    }
    return nullptr;
}

std::shared_ptr<sGirl> come_alive(const sArenaOpponent& opponent) {
    auto girl = g_Game->CreateRandomGirl(SpawnReason::ARENA);
    if (!girl) return girl;
    const auto space = opponent.Name.find(' ');
    girl->SetName(opponent.Name.substr(0, space), "", space == std::string::npos ? std::string() : opponent.Name.substr(space + 1));
    set_skills(*girl, opponent);
    girl->m_Gladiator.Style = opponent.Style;
    girl->m_Gladiator.Experience = opponent.Experience;
    return girl;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The terms
// ---------------------------------------------------------------------------------------------------------------------
void sTerms::left_player() {
    JoinedWeek = -1;
    End = 0;
    Came = OnlyFights = Loyal = Met = false;
    Unmet = 0;
    AskedWeek = -1;
    Friends.clear();
}

void sTerms::save(tinyxml2::XMLElement& el) const {
    if (!Known) return;
    el.SetAttribute("Wish", WISHES[Wish]);
    if (Second) el.SetAttribute("Second", WISHES[Second]);
    if (Dislike) el.SetAttribute("Dislike", DISLIKES[Dislike]);
    if (!Friend.empty()) el.SetAttribute("Friend", Friend.c_str());
    if (!Foe.empty()) el.SetAttribute("Foe", Foe.c_str());
    if (!House.empty()) el.SetAttribute("House", House.c_str());
    if (Scouted) el.SetAttribute("Scouted", true);
    if (BeatenWeek >= 0) el.SetAttribute("BeatenWeek", BeatenWeek);
    if (NursedWeek >= 0) el.SetAttribute("NursedWeek", NursedWeek);
    if (KeptWeek >= 0) el.SetAttribute("KeptWeek", KeptWeek);
    if (RefusedWeek >= 0) el.SetAttribute("RefusedWeek", RefusedWeek);
    if (JoinedWeek >= 0) el.SetAttribute("JoinedWeek", JoinedWeek);
    if (End) el.SetAttribute("ContractEnd", End);
    if (Came) el.SetAttribute("ByContract", true);
    if (OnlyFights) el.SetAttribute("OnlyFights", true);
    if (Loyal) el.SetAttribute("Loyal", true);
    if (Met) el.SetAttribute("WishMet", true);
    if (Unmet) el.SetAttribute("WishUnmet", Unmet);
    if (AskedWeek >= 0) el.SetAttribute("AskedWeek", AskedWeek);
    if (!Friends.empty()) {
        std::string ids;
        for (const int id : Friends) ids += (ids.empty() ? "" : " ") + std::to_string(id);
        el.SetAttribute("Friends", ids.c_str());
    }
}

void sTerms::load(const tinyxml2::XMLElement& el) {
    *this = {};
    const auto text = [&](const char* name) { return std::string(el.Attribute(name) ? el.Attribute(name) : ""); };
    Known = el.Attribute("Wish") != nullptr;
    Wish = wish_from(el.Attribute("Wish"));
    Second = wish_from(el.Attribute("Second"));
    Dislike = dislike_from(el.Attribute("Dislike"));
    Friend = text("Friend");
    Foe = text("Foe");
    House = text("House");
    Scouted = el.BoolAttribute("Scouted", false);
    BeatenWeek = el.IntAttribute("BeatenWeek", -1);
    NursedWeek = el.IntAttribute("NursedWeek", -1);
    KeptWeek = el.IntAttribute("KeptWeek", -1);
    RefusedWeek = el.IntAttribute("RefusedWeek", -1);
    JoinedWeek = el.IntAttribute("JoinedWeek", -1);
    End = el.IntAttribute("ContractEnd", 0);
    Came = el.BoolAttribute("ByContract", false);
    OnlyFights = el.BoolAttribute("OnlyFights", false);
    Loyal = el.BoolAttribute("Loyal", false);
    Met = el.BoolAttribute("WishMet", false);
    Unmet = el.IntAttribute("WishUnmet", 0);
    AskedWeek = el.IntAttribute("AskedWeek", -1);
    std::istringstream ids(text("Friends"));
    for (int id; ids >> id;) Friends.push_back(id);
}

void cTransfers::reset() {
    Keeps = true;
    m_OfferWeek = m_NewWeek = m_SaleWeek = m_WoundWeek = m_CrueltyWeek = m_RobberyWeek = m_BrokenWeek = m_LureWeek = -1;
    m_Lured = 0;
    m_LuredBy.clear();
    m_AllHaveWishes = false;
    m_Priced = {};
}

void cTransfers::save(tinyxml2::XMLElement& league) const {
    auto* el = league.GetDocument()->NewElement("Transfers");
    league.InsertEndChild(el);
    el->SetAttribute("Keeps", Keeps);
    const auto week = [&](const char* name, int value) { if (value >= 0) el->SetAttribute(name, value); };
    week("OfferWeek", m_OfferWeek);
    week("NewWeek", m_NewWeek);
    week("SaleWeek", m_SaleWeek);
    week("WoundWeek", m_WoundWeek);
    week("CrueltyWeek", m_CrueltyWeek);
    week("RobberyWeek", m_RobberyWeek);
    week("BrokenWeek", m_BrokenWeek);
    week("LureWeek", m_LureWeek);
    if (m_Lured) {
        el->SetAttribute("Lured", m_Lured);
        el->SetAttribute("LuredBy", m_LuredBy.c_str());
    }
}

void cTransfers::load(const tinyxml2::XMLElement& league) {
    reset();
    const auto* el = league.FirstChildElement("Transfers");
    if (!el) return;
    Keeps = el->BoolAttribute("Keeps", true);
    m_OfferWeek = el->IntAttribute("OfferWeek", -1);
    m_NewWeek = el->IntAttribute("NewWeek", -1);
    m_SaleWeek = el->IntAttribute("SaleWeek", -1);
    m_WoundWeek = el->IntAttribute("WoundWeek", -1);
    m_CrueltyWeek = el->IntAttribute("CrueltyWeek", -1);
    m_RobberyWeek = el->IntAttribute("RobberyWeek", -1);
    m_BrokenWeek = el->IntAttribute("BrokenWeek", -1);
    m_LureWeek = el->IntAttribute("LureWeek", -1);
    m_Lured = el->IntAttribute("Lured", 0);
    m_LuredBy = el->Attribute("LuredBy") ? el->Attribute("LuredBy") : "";
}

// ---------------------------------------------------------------------------------------------------------------------
//  Fighters and racers
// ---------------------------------------------------------------------------------------------------------------------
sWoman* cTransfers::get(int id) const {
    if (id < 0) return g_Game->races().get(-id);
    return m_League.get(id);
}

sWoman* cTransfers::get(const sGirl& girl) const {
    sWoman* fighter = m_League.get(girl);
    sWoman* racer = g_Game->races().get(girl);
    return fighter && racer ? (racer->League < fighter->League ? racer : fighter) : fighter ? fighter : racer;
}

const sWoman* cTransfers::find(int id) const { return get(id); }

const sWoman* cTransfers::find(const sGirl& girl) const { return get(girl); }

std::vector<const sWoman*> cTransfers::all_like(const sWoman& woman) const {
    std::vector<const sWoman*> result;
    if (woman.Races) for (const auto& [id, other] : g_Game->races().racers()) result.push_back(&other);
    else for (const auto& [id, other] : m_League.fighters()) result.push_back(&other);
    return result;
}

double cTransfers::strength(const sWoman& woman) const {
    return woman.Races ? g_Game->races().strength(racer(woman)).total() : m_League.strength(static_cast<const sFighter&>(woman));
}

void cTransfers::tell(const std::string& text) const { m_League.tell(text); }

// ---------------------------------------------------------------------------------------------------------------------
//  What she wants
// ---------------------------------------------------------------------------------------------------------------------
void cTransfers::give_wishes(sWoman& fighter) const {
    auto& terms = fighter.Terms;
    if (!terms.Known) {
        if (const auto* star = star_of(fighter)) {
            terms = star->Terms;
        } else {
            // every wish that the player can fulfil without a certain woman
            terms.Wish = 1 + static_cast<int>(number_of(fighter.Name, 0) % LEARNING);
        }
        terms.Known = true;
    }
    if ((terms.Wish != REVENGE && terms.Second != REVENGE) || !terms.House.empty()) return;
    std::vector<std::string> houses;
    for (const auto& rival : g_Game->rivals().GetRivals()) if (!rival->is_defeated()) houses.push_back(rival->m_Name);
    if (!houses.empty()) terms.House = houses[number_of(fighter.Name, 1) % houses.size()];
    else if (terms.Wish == REVENGE && !fighter.Star) terms.Wish = GLORY;
}

void cTransfers::all_have_wishes() {
    if (m_AllHaveWishes) return;
    m_AllHaveWishes = true;
    for (auto& [id, fighter] : m_League.m_Fighters) {
        if (fighter.Terms.Known) continue;
        // a game from before the transfers
        give_wishes(fighter);
        if (m_League.owner(fighter) == EOwner::PLAYER) fighter.Terms.JoinedWeek = std::max(0, this_week() - fighter.Wins - fighter.Losses);
    }
}

void cTransfers::all_racers_have_wishes(std::map<int, races::sRacer>& racers) {
    for (auto& [id, racer] : racers) {
        if (racer.Terms.Known) continue;
        give_wishes(racer);
        if (m_League.owner(racer) == EOwner::PLAYER) racer.Terms.JoinedWeek = std::max(0, this_week() - racer.Starts);
    }
}

bool cTransfers::fulfils(int wish, const sWoman& fighter, sPromise promise) const {
    const bool his = m_League.owner(fighter) == EOwner::PLAYER;
    const sGirl* girl = his ? m_League.girl(fighter) : nullptr;
    switch (wish) {
        case HALF: return girl ? girl->house() <= 50 : promise.Half || poaching::player_house_percent() <= 50;
        case ONLY_FIGHTS: return girl ? only_fights(*girl) : promise.OnlyFights;
        case GLORY:
            for (const auto* woman : all_like(fighter)) if (woman->League == league::GOLD && m_League.owner(*woman) == EOwner::PLAYER) return true;
            return false;
        case GEAR: {
            if (fighter.Races) return g_Game->stable().Wishes.Gear || (girl && g_Game->stable().team(*girl).Chariot >= GOOD_CHARIOT);
            const auto as = m_League.as_opponent(static_cast<const sFighter&>(fighter));
            const auto style = gladiators::EStyle(as.Style);
            if (girl && kit::grade(*girl, kit::WEAPON, style) >= kit::EXCELLENT) return true;
            const auto& armory = g_Game->armory();
            const bool magic = gladiators::data(style).Magic;
            return armory.Wishes.Grade >= kit::EXCELLENT ||
                   (!girl && (armory.spares(kit::WEAPON, magic, kit::EXCELLENT) > 0 || armory.spares(kit::WEAPON, magic, kit::MASTERLY) > 0));
        }
        case TEACHER:
            if (fighter.Races) return any_girl([&](const sGirl& other) { return &other != girl && races::planned(other) && other.m_Racing.Experience >= TEACHER_KNOWS; });
            return any_girl([](const sGirl& other) { return works_as(other, JOB_DOCTORE) && gladiators::experience(other) >= TEACHER_KNOWS; });
        case SAFETY: return owns(BuildingType::CLINIC) || !lately(m_WoundWeek, LATELY);
        case FAITH: return church_likes_him();
        case STRONG_OWNER: return feared();
        case REVENGE: {
            const auto* rival = fighter.Terms.House.empty() ? nullptr : g_Game->rivals().rival_named(fighter.Terms.House);
            return !rival || rival->is_defeated() || rival->at_war() ||
                   static_cast<int>(rival->m_Attitude.tier()) <= static_cast<int>(factions::ETier::HOSTILE);
        }
        case LEARNING:
            return any_girl([](const sGirl& other) {
                return works_as(other, JOB_TEACHER) && other.m_Building && other.m_Building->type() == BuildingType::SCHOOL;
            });
        case FRIEND: return any_girl([&](const sGirl& other) { return other.FullName() == fighter.Terms.Friend; });
        // one that stands in the stables is for her
        case HORSE:
            if (fighter.Races) return girl ? !g_Game->stable().horses(*girl).empty() : arena::any_has(arena::STABLES);
            return girl ? g_Game->stable().owns_horse(*girl) : g_Game->stable().free_horse();
        default: return false;
    }
}

bool cTransfers::stands(const sWoman& fighter) const {
    int own = 0, slaves = 0, high = 0, elsewhere = 0;
    for (const auto* other : all_like(fighter)) {
        if (other->Id == fighter.Id || m_League.owner(*other) != EOwner::PLAYER) continue;
        const auto* girl = m_League.girl(*other);
        ++own;
        slaves += girl->is_slave();
        high += other->League <= league::SILVER;
        elsewhere += girl->m_Building && girl->m_Building->type() != BuildingType::ARENA;
    }
    switch (fighter.Terms.Dislike) {
        case FEAR: return !feared();
        case CRUELTY: return !lately(m_CrueltyWeek, LATELY);
        case BROKEN_WORD: return !lately(m_BrokenWeek, BROKEN_WEEKS);
        case ROBBERY: return !lately(m_RobberyWeek, LATELY);
        case SLAVES: return 2 * slaves <= own;
        case WEAK_STABLE: return high > 0;
        case CHURCH: return !church_likes_him();
        case WAR: {
            const auto& rivals = g_Game->rivals().GetRivals();
            return std::none_of(rivals.begin(), rivals.end(), [](const auto& rival) { return !rival->is_defeated() && rival->at_war(); });
        }
        case OTHER_WORK: return elsewhere == 0;
        case WOMAN: return !any_girl([&](const sGirl& other) { return other.FullName() == fighter.Terms.Foe; });
        default: return true;
    }
}

std::string cTransfers::wish_text(int wish, const sWoman& fighter) const {
    if (fighter.Races) {
        switch (wish) {
            case GLORY: return "a stable with a racer in the gold league";
            case GEAR: return "a chariot of at least " + std::to_string(GOOD_CHARIOT * stable::STEP_POINTS) + " points, or an owner who buys better ones for all his racers";
            case TEACHER: return "to race beside a woman with an experience of at least " + std::to_string(std::lround(TEACHER_KNOWS));
            case ONLY_FIGHTS: return "the word that she only has to race";
            case HORSE: return "stables with horses of her own";
            default: break;
        }
    }
    switch (wish) {
        case HALF: return "half of what she earns";
        case GLORY: return "a stable with a fighter in the gold league";
        case GEAR: return std::string(gladiators::data(gladiators::EStyle(m_League.as_opponent(static_cast<const sFighter&>(fighter)).Style)).Magic ? "a focus" : "a weapon") +
                          " of excellent work";
        case TEACHER: return "a Doctore with an experience of at least " + std::to_string(std::lround(TEACHER_KNOWS));
        case SAFETY: return "a safe stable, with a clinic or without a wound in the last four weeks";
        case ONLY_FIGHTS: return "the word that she only has to fight";
        case FAITH: return "an owner whom the church likes";
        case STRONG_OWNER: return "a strong owner, whom the people around his arena fear";
        case REVENGE: return fighter.Terms.House.empty() ? "revenge on a rival" : "an enemy of " + fighter.Terms.House;
        case LEARNING: return "a school with a teacher";
        case FRIEND: return "to live with " + fighter.Terms.Friend;
        case HORSE: return "a horse of her own";
        default: return "nothing in particular";
    }
}

std::string cTransfers::dislike_text(const sWoman& fighter) const {
    switch (fighter.Terms.Dislike) {
        case FEAR: return "an owner whom the people around his arena fear";
        case CRUELTY: return "torture";
        case BROKEN_WORD: return "a broken word";
        case ROBBERY: return "robbers and kidnappers";
        case SLAVES: return "a stable with more slaves than free women";
        case WEAK_STABLE: return std::string("a stable without a ") + noun(fighter) + " in the silver or the gold league";
        case CHURCH: return "friends of the church";
        case WAR: return "a war with another house";
        case OTHER_WORK: return std::string("that ") + noun(fighter) + "s have to work elsewhere";
        case WOMAN: return "to live with " + fighter.Terms.Foe;
        default: return "";
    }
}

bool cTransfers::knows(const sWoman& fighter) const {
    if (fighter.Terms.Scouted || (!fighter.Terms.Second && !fighter.Terms.Dislike)) return true;
    // the lasso of the one and the raven of the other
    return any_girl([](const sGirl& girl) { return girl.FullName() == "Diana" || girl.FullName() == "Maleficent"; });
}

std::string cTransfers::text(const sWoman& fighter) const {
    const auto owner = m_League.owner(fighter);
    const auto& terms = fighter.Terms;
    const bool his = owner == EOwner::PLAYER;
    const sGirl* girl = his ? m_League.girl(fighter) : nullptr;
    std::stringstream ss;
    const auto wish = [&](int what) {
        const bool promise = !his && (what == HALF || what == ONLY_FIGHTS);
        return wish_text(what, fighter) + (promise && !fulfils(what, fighter) ? ". You can promise it."
                                           : fulfils(what, fighter) ? ". She has it with you." : ". She does not have it with you.");
    };
    if (terms.Wish) ss << "\nShe wants " << wish(terms.Wish);
    if (knows(fighter)) {
        if (terms.Second) ss << " She also wants " << wish(terms.Second);
        if (terms.Dislike) ss << " She can not stand " << dislike_text(fighter) << (stands(fighter) ? "." : ", and that speaks against you.");
    } else {
        ss << " A scout can find out what else she wants and what she can not stand.";
    }
    const int week = this_week();
    if (!his && lately(terms.NursedWeek, patients::NURSED_WEEKS)) ss << " She remembers how your clinic nursed her.";
    if (!his && lately(terms.KeptWeek, CONTRACT_WEEKS)) ss << " You kept your word and set her free, and she has not forgotten it.";
    if (girl && freedom::promised(*girl)) ss << "\n" << freedom::status(*girl) << " More people come to see her for it.";
    if (girl && girl->is_slave()) {
        const int percent = sale_percent(*girl);
        if (percent > 100) ss << "\nA buyer pays you " << gold_text(sale_prices({const_cast<sGirl*>(girl)}).front()) << " for her now.";
        else if (fighter.League < league::QUALIFICATION) {
            const int hers = terms.JoinedWeek >= 0 ? terms.JoinedWeek + SALE_WEEKS - week : SALE_WEEKS;
            const int last = m_SaleWeek >= 0 ? m_SaleWeek + SALE_WEEKS - week : 0;
            ss << "\nA buyer pays you " << times_text(PRICE_PERCENT[fighter.League]) << ", but only in " << weeks_text(std::max({1, hers, last})) << ".";
        }
        if (terms.AskedWeek >= 0) ss << " She won the big " << (fighter.Races ? "race" : "tournament") << " and asks you for her freedom.";
    } else if (girl && terms.Loyal) {
        ss << "\nYou kept your word and set her free, and she stays with you for good. She needs no contract and never refuses a fight.";
    } else if (girl && terms.End) {
        ss << "\nHer contract ends in " << weeks_text(std::max(1, terms.End - week)) << ". The next one costs " << gold_text(again(fighter)) << ".";
        if (terms.Unmet) ss << " She leaves in " << weeks_text(std::max(1, GRACE_WEEKS + 1 - terms.Unmet)) << " if you do not give her what she wants.";
    } else if (girl) {
        if (m_Lured == key(fighter)) {
            ss << "\n" << m_LuredBy << " has made her an offer. She leaves at the end of this week if she does not get what she wants or a contract.";
        }
    } else if (owner == EOwner::FREE) {
        const sPromise promise{terms.Wish == HALF, terms.Wish == ONLY_FIGHTS};
        ss << "\nFor " << gold_text(signing(fighter)) << " she signs a contract for " << weeks_text(CONTRACT_WEEKS) << ". The chance that she does is "
           << known_chance(fighter, promise) << " %" << (promise.Half || promise.OnlyFights ? " with your word." : ".");
    } else if (owner == EOwner::TOWN) {
        ss << "\nHer owner asks " << gold_text(price(fighter)) << " for her, as a " << noun(fighter) << " of the " << league::name(fighter.League) << ".";
    }
    return ss.str();
}

// ---------------------------------------------------------------------------------------------------------------------
//  The women of others
// ---------------------------------------------------------------------------------------------------------------------
int cTransfers::chance(const sWoman& fighter, sPromise promise) const { return chance(fighter, promise, true); }

int cTransfers::chance(const sWoman& fighter, sPromise promise, bool all) const {
    const auto& terms = fighter.Terms;
    int points = CHANCE + g_Game->player().disposition() / DISPOSITION_PART;
    if (fulfils(terms.Wish, fighter, promise)) points += CHANCE_WISH;
    if (all && fulfils(terms.Second, fighter, promise)) points += CHANCE_SECOND;
    if (all && !stands(fighter)) points += CHANCE_DISLIKE;
    if (lately(terms.BeatenWeek, BEATEN_WEEKS)) points += CHANCE_BEATEN;
    if (lately(terms.NursedWeek, patients::NURSED_WEEKS)) points += patients::CHANCE_NURSED;
    if (lately(terms.KeptWeek, CONTRACT_WEEKS)) points += freedom::CHANCE_KEPT;
    for (const auto* other : all_like(fighter)) {
        const auto& friends = other->Terms.Friends;
        if (std::count(friends.begin(), friends.end(), fighter.Id) && m_League.owner(*other) == EOwner::PLAYER) {
            points += CHANCE_FRIEND;
            break;
        }
    }
    points += trophies::CHANCE * trophies::shown();
    const int fear = fear_of_arena() / FEAR_PART;
    points += terms.Wish == STRONG_OWNER || (all && terms.Second == STRONG_OWNER) ? fear : -fear;
    return std::clamp(points, CHANCE_LEAST, CHANCE_MOST);
}

int cTransfers::known_chance(const sWoman& fighter, sPromise promise) const {
    return chance(fighter, promise, knows(fighter));
}

int cTransfers::signing(const sWoman& fighter) const { return SIGNING[fighter.League] * (fighter.Races ? RACER_PERCENT : 100) / 100; }

namespace {
    /// Without her file a star is a random girl with the traits and the story that the stars have.
    void make_star(sGirl& girl, const sWoman& fighter) {
        const auto* star = story_of(fighter);
        if (!star) return;
        std::vector<const char*> traits;
        for (const auto& info : girl.raw_traits().get_trait_info()) traits.push_back(info.trait->name().c_str());
        for (const char* trait : traits) {
            girl.raw_traits().remove_inherent_trait(trait);
            girl.raw_traits().remove_permanent_trait(trait);
        }
        girl.raw_traits().update();
        for (const auto& trait : star->Traits) girl.gain_trait(trait.c_str());
        girl.m_Desc = star->Story;
        girl.set_stat(STAT_AGE, std::max(STAR_AGE, girl.age()));
    }
}

std::shared_ptr<sGirl> cTransfers::make(const sWoman& fighter) const {
    sArenaOpponent as;
    if (!fighter.Races) as = m_League.as_opponent(static_cast<const sFighter&>(fighter));
    as.Name = fighter.Name;
    std::shared_ptr<sGirl> girl;
    {
        const sOwnDice dice(number_of(fighter.Name, 2));
        if (fighter.Star) girl = star_from_file(fighter.Name);
        if (!girl) {
            girl = come_alive(as);
            if (girl && fighter.Star) make_star(*girl, fighter);
        }
        if (girl) {
            if (fighter.Star) girl->set_stat(STAT_AGE, std::max(STAR_AGE, girl->age()));
            if (fighter.Races) {
                girl->m_Gladiator = {};
                set_racing(*girl, racer(fighter));
            } else {
                girl->m_Gladiator.Style = as.Style;
                girl->m_Gladiator.Experience = as.Experience;
                set_skills(*girl, as);
            }
        }
    }
    if (!girl) return girl;
    girl->remove_status(STATUS_ARENA);
    if (!fighter.Owner.empty()) girl->set_slave();
    girl->set_default_house_percent();
    girl->set_stat(STAT_HEALTH, 100);
    girl->set_stat(STAT_TIREDNESS, 0);
    girl->set_stat(STAT_HAPPINESS, 70);
    girl->set_stat(STAT_OBEDIENCE, std::max(50, girl->obedience()));
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
    return girl;
}

int cTransfers::price(const sWoman& fighter) const {
    // the same girl costs the same as long as nothing about her changes
    const int skills = static_cast<int>(std::lround(fighter.Skills)), experience = static_cast<int>(std::lround(fighter.Experience));
    if (m_Priced.Races != fighter.Races || m_Priced.Name != fighter.Name || m_Priced.Skills != skills || m_Priced.Experience != experience) {
        const auto girl = make(fighter);
        m_Priced = {fighter.Races, fighter.Name, skills, experience, girl ? g_Game->tariff().slave_buy_price(*girl) : 0};
    }
    return static_cast<int>(std::lround(std::max(m_Priced.Price, WORTH[fighter.League] * (fighter.Races ? RACER_PERCENT : 100) / 100) * PRICE_PERCENT[fighter.League] / 1000.0)) * 10;
}

bool cTransfers::untouchable(const sWoman& fighter) const {
    if (fighter.League == league::QUALIFICATION) return false;
    int better = 0;
    const double strength = this->strength(fighter);
    for (const auto* other : all_like(fighter)) {
        if (other->Id == fighter.Id || other->rating() < fighter.rating()) continue;
        if (other->rating() > fighter.rating() || this->strength(*other) > strength) ++better;
        if (better >= UNTOUCHABLE) return false;
    }
    return true;
}

cBuilding* cTransfers::home() const {
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() == BuildingType::ARENA && building->free_rooms() > 0) return building.get();
    }
    return nullptr;
}

std::string cTransfers::why_not(const sWoman& fighter) const {
    const auto owner = m_League.owner(fighter);
    const int week = this_week();
    if (owner == EOwner::PLAYER) return "She is yours.";
    if (owner == EOwner::RIVAL) return "She belongs to the house of " + m_League.owner_text(fighter) + ". You can buy or court her there.";
    if (untouchable(fighter)) return "She is one of the three best women of the year. They are not to be had.";
    if (const int left = fighter.Terms.RefusedWeek + REFUSED_WEEKS - week; fighter.Terms.RefusedWeek >= 0 && left > 0) {
        return "She does not talk to you for " + weeks_text(left) + ".";
    }
    if (fighter.League < league::QUALIFICATION) {
        if (const int left = m_NewWeek + NEW_WEEKS - week; m_NewWeek >= 0 && left > 0) {
            return "A woman of the leagues has just come to you. The next one can come in " + weeks_text(left) + ".";
        }
        if (m_OfferWeek == week) return "You have made an offer this week already.";
    }
    if (!home()) return "You need an arena with a free room.";
    const int gold = owner == EOwner::FREE ? signing(fighter) : price(fighter);
    if (!g_Game->gold().afford(static_cast<double>(gold))) return "You do not have " + gold_text(gold) + ".";
    return "";
}

void cTransfers::hire(sWoman& fighter, std::shared_ptr<sGirl> girl, cBuilding& arena) {
    const int week = this_week();
    sGirl& her = *girl;
    if (fighter.League < league::QUALIFICATION) m_NewWeek = week;
    her.m_Gladiator.HealedWeek = fighter.HealedWeek;
    if (fighter.Races) {
        const auto& before = racer(fighter);
        her.m_Racing.Wins = before.Wins;
        her.m_Racing.Races = before.Starts;
        her.m_Racing.Effort = before.Effort;
        // her horses come with her if there is a place for them
        if (arena::any_has(arena::STABLES)) g_Game->stable().bring(her, before.Horses);
    } else {
        auto& before = static_cast<sFighter&>(fighter);
        her.m_Gladiator.Wins = before.Wins;
        her.m_Gladiator.Losses = before.Losses;
        // what she has fought with until now
        const bool magic = gladiators::data(gladiators::style(her)).Magic;
        const int grade = before.Gear >= GEAR_EXCELLENT ? kit::EXCELLENT : before.Gear >= GEAR_WEAPON ? kit::DECENT : kit::NO_GRADE;
        if (grade) her.m_Gladiator.Kit.Pieces[kit::WEAPON] = {grade, magic};
        if (grade && before.Gear >= GEAR_DECENT) her.m_Gladiator.Kit.Pieces[kit::ARMOR] = {grade, magic};
        before.Kind = EKind::GIRL;
        before.Gear = 0;
    }
    fighter.Girl = her.GetID();
    fighter.Owner.clear();
    fighter.Terms.left_player();
    fighter.Terms.JoinedWeek = week;
    fighter.Terms.Scouted = true;
    fighter.Terms.Came = true;
    // two women who were rivals before she came
    if (const auto* star = story_of(fighter)) {
        for (const auto* other : all_like(fighter)) {
            const int id = other->Id;
            if (other->Name != star->Rival || id == fighter.Id) continue;
            fighter.Rival = id;
            fighter.RivalWeek = week;
            if (!fighter.Past.count(id)) fighter.Past[id] = {1, 1};
        }
    }
    arena.add_girl(std::move(girl));
    her.m_DayJob = fighter.Races ? JOB_RACER : JOB_RESTING;
    her.m_NightJob = fighter.Races ? JOB_RESTING : JOB_FIGHTARENAGIRLS;
}

sAnswer cTransfers::offer(int id, sPromise promise) {
    auto* fighter = get(id);
    if (!fighter) return {false, "She is not in the league any more."};
    if (const auto problem = why_not(*fighter); !problem.empty()) return {false, problem};
    if (m_League.owner(*fighter) != EOwner::FREE) return {false, "She is not free."};
    const int week = this_week();
    const int hers = chance(*fighter, promise);
    if (fighter->League < league::QUALIFICATION) m_OfferWeek = week;
    if (!g_Dice.percent(hers)) {
        fighter->Terms.RefusedWeek = week;
        return {false, fighter->Name + " turned you down. She does not talk to you for " + weeks_text(REFUSED_WEEKS) + "."};
    }
    auto girl = make(*fighter);
    if (!girl) return {false, "She has left the town."};
    const int gold = signing(*fighter);
    g_Game->gold().misc_debit(static_cast<double>(gold));
    sGirl& her = *girl;
    cBuilding& arena = *home();
    hire(*fighter, std::move(girl), arena);
    auto& terms = fighter->Terms;
    terms.End = week + CONTRACT_WEEKS;
    terms.OnlyFights = promise.OnlyFights;
    if (promise.Half) her.promise_house(std::min(50, her.house()), terms.End);
    terms.Met = fulfils(terms.Wish, *fighter);
    return {true, fighter->Name + " has signed for " + weeks_text(CONTRACT_WEEKS) + " and got " + gold_text(gold) + ". She lives in " + arena.name() +
                  " now and keeps her place in the " + league::name(fighter->League) + "." +
                  (terms.Met ? "" : " You do not give her what she wants, so she leaves when the contract ends, unless that changes.")};
}

sAnswer cTransfers::buy(int id) {
    auto* fighter = get(id);
    if (!fighter) return {false, "She is not in the league any more."};
    if (const auto problem = why_not(*fighter); !problem.empty()) return {false, problem};
    if (m_League.owner(*fighter) != EOwner::TOWN) return {false, "She is not a slave."};
    const int gold = price(*fighter);
    auto girl = make(*fighter);
    if (!girl) return {false, "She has left the town."};
    const std::string owner = fighter->Owner;
    if (fighter->League < league::QUALIFICATION) m_OfferWeek = this_week();
    g_Game->gold().slave_cost(static_cast<double>(gold));
    cBuilding& arena = *home();
    hire(*fighter, std::move(girl), arena);
    return {true, "You bought " + fighter->Name + " from " + owner + " for " + gold_text(gold) + ". She lives in " + arena.name() +
                  " now and keeps her place in the " + league::name(fighter->League) + "."};
}

std::string cTransfers::graduate(const sArenaOpponent& woman, int age, int weeks) {
    cBuilding* arena = home();
    if (!arena) return "";
    auto& fighter = m_League.add_scholar(woman);
    auto girl = make(fighter);
    if (!girl) {
        m_League.leaves(fighter.Id);
        return "";
    }
    girl->set_stat(STAT_AGE, age);
    set_skills(*girl, woman);
    sGirl& her = *girl;
    hire(fighter, std::move(girl), *arena);
    auto& terms = fighter.Terms;
    terms.End = this_week() + weeks;
    // what a contract can give her stands in it
    if (terms.Wish == HALF) her.promise_house(std::min(50, her.house()), terms.End);
    terms.OnlyFights = terms.Wish == ONLY_FIGHTS;
    terms.Met = fulfils(terms.Wish, fighter);
    return arena->name();
}

std::string cTransfers::why_not_scout(const sWoman& fighter) const {
    if (m_League.owner(fighter) == EOwner::PLAYER || knows(fighter)) return "You know what she wants.";
    if (!g_Game->gold().afford(static_cast<double>(SCOUT))) return "A scout costs " + gold_text(SCOUT) + ".";
    return "";
}

bool cTransfers::scout(int id) {
    auto* fighter = get(id);
    if (!fighter || !why_not_scout(*fighter).empty()) return false;
    g_Game->gold().misc_debit(static_cast<double>(SCOUT));
    return fighter->Terms.Scouted = true;
}

void cTransfers::found_out(int id) {
    if (auto* fighter = get(id)) fighter->Terms.Scouted = true;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The women of the player
// ---------------------------------------------------------------------------------------------------------------------
int cTransfers::again(const sWoman& fighter) const { return signing(fighter) * AGAIN_PERCENT / 100; }

std::string cTransfers::why_no_contract(const sWoman& fighter) const {
    const auto* girl = m_League.owner(fighter) == EOwner::PLAYER ? m_League.girl(fighter) : nullptr;
    if (!girl) return "She is not yours.";
    if (girl->is_slave()) return "She is a slave and needs no contract.";
    if (bound(*girl) || fighter.Terms.Loyal) return "She stays with you without a contract.";
    if (fighter.Terms.End) {
        return fighter.Terms.Came ? "She has a contract. It goes on by itself, if she wants to stay and you have the gold."
                                  : "She has a contract, and no rival can lure her away until it ends.";
    }
    if (!g_Game->gold().afford(static_cast<double>(again(fighter)))) return "A contract with her costs " + gold_text(again(fighter)) + ".";
    return "";
}

bool cTransfers::sign(int id) {
    auto* fighter = get(id);
    if (!fighter || !why_no_contract(*fighter).empty()) return false;
    g_Game->gold().misc_debit(static_cast<double>(again(*fighter)));
    fighter->Terms.End = this_week() + CONTRACT_WEEKS;
    if (m_Lured == id) {
        m_Lured = 0;
        m_LuredBy.clear();
    }
    return true;
}

bool cTransfers::contracted(const sGirl& girl) const {
    const auto* fighter = find(girl);
    return fighter && !girl.is_slave() && (fighter->Terms.End > 0 || fighter->Terms.Loyal);
}

std::string cTransfers::why_no_peace(const sWoman& fighter) const {
    if (m_League.owner(fighter) != EOwner::PLAYER || !fighter.Rival || !find(fighter.Races ? -fighter.Rival : fighter.Rival)) return "She has no rival.";
    if (!g_Game->gold().afford(static_cast<double>(PEACE))) return "A feast for the two costs " + gold_text(PEACE) + ".";
    return "";
}

std::string cTransfers::make_peace(int id) {
    auto* fighter = get(id);
    if (!fighter || !why_no_peace(*fighter).empty()) return "";
    g_Game->gold().misc_debit(static_cast<double>(PEACE));
    auto& other = *get(fighter->Races ? -fighter->Rival : fighter->Rival);
    fighter->Rival = 0;
    fighter->Terms.Friends.push_back(other.Id);
    if (m_League.owner(other) == EOwner::PLAYER) {
        if (other.Rival == fighter->Id) other.Rival = 0;
        other.Terms.Friends.push_back(fighter->Id);
        for (const auto* woman : {fighter, &other}) if (auto* girl = m_League.girl(*woman)) girl->happiness(10);
        return fighter->Name + " and " + other.Name + " have made peace at your feast. They are friends now and not rivals any more.";
    }
    return fighter->Name + " and " + other.Name + " have made peace at your feast. They are friends now, and " + other.Name +
           " comes to you more easily.";
}

int cTransfers::sale_percent(const sGirl& girl) const {
    const auto* fighter = find(girl);
    const int week = this_week();
    if (!fighter || !girl.is_slave() || fighter->Terms.JoinedWeek < 0 || lately(fighter->Terms.JoinedWeek, SALE_WEEKS, week) ||
        lately(m_SaleWeek, SALE_WEEKS, week)) return 100;
    return PRICE_PERCENT[fighter->League];
}

std::vector<int> cTransfers::sale_prices(const std::vector<sGirl*>& girls) const {
    std::vector<int> result;
    bool star = false;
    for (std::size_t i = 0; i < girls.size(); ++i) {
        sGirl& girl = *girls[i];
        const int percent = star ? 100 : sale_percent(girl);
        int price = g_Game->tariff().slave_sale_price(girl, static_cast<int>(i));
        if (percent > 100) {
            star = true;
            // but one without papers or from the prison is worth no more than she is
            if (!girl.is_illegal_slave() && !girl.m_FromPrison) {
                price = std::max(price, least_worth(girl) * RESALE_PERCENT / 100 *
                                        cTariff::slave_demand(g_Game->player().slaves_sold() + static_cast<int>(i)) / 100);
            }
            price = price * percent / 100;
        }
        result.push_back(price);
    }
    return result;
}

void cTransfers::sold(const sGirl& girl) {
    auto* fighter = get(girl);
    if (!fighter) return;
    if (sale_percent(girl) > 100) m_SaleWeek = this_week();
    // a girl one can meet goes back to the town
    if (!girl.IsUnique() && !girl.is_dead()) becomes_record(*fighter, girl, league::an_owner(number_of(fighter->Name, 3)));
}

void cTransfers::parted(sGirl& girl) {
    freedom::forget(girl);
    auto* fighter = get(girl);
    if (!fighter || girl.IsUnique() || girl.is_dead()) return;
    kit::take_off(girl);
    becomes_record(*fighter, girl, "");
}

std::string cTransfers::freed(sGirl& girl) {
    auto* fighter = get(girl);
    if (!fighter || m_League.owner(*fighter) != EOwner::PLAYER) return "";
    fighter->Terms.AskedWeek = -1;
    if (!fighter->Terms.Came || bound(girl) || !girl.m_Building || g_Game->family().leaving(girl)) return "";
    auto& terms = fighter->Terms;
    terms.End = this_week() + CONTRACT_WEEKS;
    terms.Unmet = 0;
    terms.Met = true;
    if (fulfils(terms.Wish, *fighter)) {
        return fighter->Name + " stays with you and signs a contract for " + weeks_text(CONTRACT_WEEKS) + ", because she has what she wants: " +
               wish_text(terms.Wish, *fighter) + ".";
    }
    return fighter->Name + " wants " + wish_text(terms.Wish, *fighter) + ". She waits " + weeks_text(GRACE_WEEKS) + " for it and leaves if she does not get it.";
}

int cTransfers::stay_chance(const sGirl& girl) const {
    const auto* fighter = find(girl);
    if (!fighter || bound(girl)) return 100;
    int points = chance(*fighter) + freedom::CHANCE_KEPT + girl.pclove() / freedom::CHANCE_LOVE;
    // until now she got nothing of what she earned, but from now on she gets what every free girl gets
    if (girl.house() > 50 && poaching::player_house_percent() <= 50) {
        if (fighter->Terms.Wish == HALF) points += CHANCE_WISH;
        if (fighter->Terms.Second == HALF) points += CHANCE_SECOND;
    }
    return std::clamp(points, CHANCE_LEAST, CHANCE_MOST);
}

std::string cTransfers::won_freedom(sGirl& girl, bool stays) {
    auto* fighter = get(girl);
    if (!fighter || bound(girl) || !girl.m_Building) return "She stays with you.";
    auto& terms = fighter->Terms;
    terms.AskedWeek = -1;
    terms.Scouted = true;
    if (!stays) {
        terms.KeptWeek = this_week();
        kit::take_off(girl);
        parted(girl);
        g_Game->girl_pool().GiveGirl(girl.m_Building->remove_girl(&girl));
        return "Then she goes out through the gate, and she does not look back. She fights on her own account now, and she will not forget "
               "that you kept your word.";
    }
    terms.Came = false;
    terms.End = 0;
    terms.Loyal = true;
    girl.house(freedom::LOYAL_HOUSE);
    return "She walks to the gate, stops and comes back: she stays with you for good. She needs no contract, asks only for a fifth of what she earns, "
           "and never refuses a fight.";
}

bool cTransfers::loyal(const sGirl& girl) const {
    const auto* fighter = find(girl);
    return fighter && fighter->Terms.Loyal && !girl.is_slave();
}

void cTransfers::not_loyal(const sGirl& girl) {
    if (auto* fighter = get(girl)) fighter->Terms.Loyal = false;
}

void cTransfers::broke_word() { m_BrokenWeek = this_week(); }

int cTransfers::mistrust() const { return lately(m_BrokenWeek, BROKEN_WEEKS) ? BROKEN_WEEKS - (this_week() - m_BrokenWeek) : 0; }

void cTransfers::becomes_record(sWoman& fighter, const sGirl& girl, const std::string& owner) {
    fighter.Name = girl.FullName();
    fighter.Girl = 0;
    fighter.HealedWeek = std::max(fighter.HealedWeek, girl.m_Gladiator.HealedWeek);
    if (fighter.Races) {
        g_Game->races().becomes_record(static_cast<races::sRacer&>(fighter), girl);
    } else {
        auto& her = static_cast<sFighter&>(fighter);
        const auto style = gladiators::style(girl);
        const auto* star = her.Star ? league::star(her.Name) : nullptr;
        her.Kind = her.Star ? EKind::STAR : EKind::WOMAN;
        her.Style = style;
        her.Skills = gladiators::skills(girl, style);
        her.Experience = gladiators::experience(girl);
        her.Gear = star ? star->Fighter.Gear : RECORD_GEAR[her.League];
    }
    fighter.Owner = owner;
    fighter.Patron = -1;
    fighter.Rival = 0;
    fighter.Past.clear();
    fighter.Terms.left_player();
}

void cTransfers::go(sWoman& fighter, sGirl& girl) {
    if (!girl.m_Building) return;
    parted(girl);
    fighter.Terms.RefusedWeek = this_week();
    girl.m_Building->remove_girl(&girl);
}

void cTransfers::contract_week(sWoman& fighter, sGirl& girl, int week) {
    auto& terms = fighter.Terms;
    if (terms.Loyal) return;
    if (bound(girl)) {
        // she is his wife or his ward now
        terms.End = 0;
        terms.Came = false;
        return;
    }
    const int left = terms.End - week - 1;
    if (!terms.Came) {
        // a woman of his own does not leave because of it, only a rival can try it again
        if (left > 0) return;
        terms.End = 0;
        tell("The contract of " + fighter.Name + " is over. She stays with you, but a rival can make her an offer now.");
        return;
    }
    const bool word = !terms.OnlyFights || only_fights(girl);
    const bool happy = fulfils(terms.Wish, fighter) && word;
    if (happy) {
        terms.Met = true;
        terms.Unmet = 0;
    } else if (terms.Met || !word) {
        ++terms.Unmet;
        const std::string what = word ? wish_text(terms.Wish, fighter) : wish_text(ONLY_FIGHTS, fighter);
        if (terms.Unmet > GRACE_WEEKS && girl.m_Building) {
            if (!word) m_BrokenWeek = week;
            tell(fighter.Name + " has left you: she did not get what she wanted, " + what + "." + (word ? "" : " You have broken your word."));
            go(fighter, girl);
            return;
        }
        if (terms.Unmet == 1) {
            tell(fighter.Name + " wants " + what + ", and you do not give it to her any more. She leaves in " +
                          weeks_text(GRACE_WEEKS) + " if it stays like this.");
        }
    }
    const int gold = again(fighter);
    const bool pays = Keeps && g_Game->gold().afford(static_cast<double>(gold));
    if (left == NOTICE_WEEKS) {
        tell("The contract of " + fighter.Name + " ends in " + weeks_text(NOTICE_WEEKS) + ". " +
                      (!happy ? "She will leave, because you do not give her what she wants: " + wish_text(terms.Wish, fighter) + "."
                       : Keeps ? "She signs the next one by herself if you have " + gold_text(gold) + " for her then."
                               : "She will leave, because you do not want to go on with the contracts."));
    }
    if (left > 0) return;
    if (happy && pays) {
        g_Game->gold().misc_debit(static_cast<double>(gold));
        terms.End = week + 1 + CONTRACT_WEEKS;
        if (girl.house_promised()) girl.promise_house(girl.house(), terms.End);
        tell(fighter.Name + " has signed again for " + weeks_text(CONTRACT_WEEKS) + " and got " + gold_text(gold) + ".");
    } else if (girl.m_Building) {
        tell("The contract of " + fighter.Name + " is over, and she has left you.");
        go(fighter, girl);
    }
}

void cTransfers::slave_week(sWoman& fighter, sGirl& girl, int week) {
    auto& terms = fighter.Terms;
    terms.End = 0;
    if (terms.Came && fulfils(terms.Wish, fighter)) {
        girl.obedience(OBEDIENCE_WISH);
        girl.happiness(HAPPINESS_WISH);
    }
    if (terms.AskedWeek >= 0 && week - terms.AskedWeek >= GRACE_WEEKS) {
        terms.AskedWeek = -1;
        girl.obedience(OBEDIENCE_UNFREE);
        girl.happiness(HAPPINESS_UNFREE);
        tell(fighter.Name + (fighter.Races ? " won the big race" : " won the big tournament") + " for you and is still a slave. She obeys you less now.");
    }
}

void cTransfers::won_cup(sWoman& her, sGirl& girl, int week) {
    if (!girl.is_slave()) return;
    her.Terms.AskedWeek = week;
    tell(her.Name + " asks you for her freedom: she has won the big " + (her.Races ? "race" : "tournament") + " for you. If you do not set her free in the next " +
                  weeks_text(GRACE_WEEKS) + ", she will obey you less.");
}

void cTransfers::fought(sWoman& her, sWoman& other, bool won, int week) {
    (void)her;
    other.Terms.Scouted = true;
    if (won) other.Terms.BeatenWeek = week;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The girls of the rivals
// ---------------------------------------------------------------------------------------------------------------------
int cTransfers::league_percent(const sGirl& girl) const {
    const auto* fighter = find(girl);
    return fighter ? PRICE_PERCENT[fighter->League] : 100;
}

int cTransfers::least_worth(const sGirl& girl) const {
    const auto* fighter = find(girl);
    return fighter && fighter->League < league::QUALIFICATION ? WORTH[fighter->League] * (fighter->Races ? RACER_PERCENT : 100) / 100 : 0;
}

int cTransfers::court_points(const sGirl& girl) const {
    const auto* fighter = find(girl);
    if (!fighter) return 0;
    const auto& terms = fighter->Terms;
    return (fulfils(terms.Wish, *fighter) ? COURT_WISH : 0) - (stands(*fighter) ? 0 : COURT_WISH) +
           (lately(terms.NursedWeek, patients::NURSED_WEEKS) ? patients::CHANCE_NURSED : 0);
}

std::string cTransfers::court_text(const sGirl& girl) const {
    const auto* fighter = find(girl);
    if (!fighter) return "";
    const int points = court_points(girl);
    return std::string(" As a ") + noun(*fighter) + " of the " + league::name(fighter->League) + " she " +
           (points > 0 ? "likes you" : points < 0 ? "does not like you" : "does not care about you") + ": the League tells why.";
}

void cTransfers::lure_week(int week) {
    auto& rivals = g_Game->rivals();
    const auto wants_more = [&](const sWoman& fighter) {
        const auto* girl = m_League.owner(fighter) == EOwner::PLAYER ? m_League.girl(fighter) : nullptr;
        return girl && girl->m_Building && !girl->is_slave() && !bound(*girl) && !g_Game->family().leaving(*girl) && !fighter.Terms.End && !fighter.Terms.Loyal;
    };
    if (m_Lured) {
        auto* fighter = get(m_Lured);
        auto* rival = rivals.rival_named(m_LuredBy);
        m_Lured = 0;
        m_LuredBy.clear();
        if (!fighter || !rival || rival->is_defeated() || !wants_more(*fighter)) return;
        sGirl& girl = *m_League.girl(*fighter);
        if (fulfils(fighter->Terms.Wish, *fighter)) {
            tell(fighter->Name + " turned down the offer of " + rival->m_Name + ": she has what she wants with you.");
        } else if (Keeps && sign(key(*fighter))) {
            tell("You outbid " + rival->m_Name + ": " + fighter->Name + " got " + gold_text(again(*fighter)) + " and stays for " +
                          weeks_text(CONTRACT_WEEKS) + ".");
        } else {
            tell(fighter->Name + " has left you for " + rival->m_Name + ".");
            kit::take_off(girl);
            girl.end_house_promise();
            if (!fighter->Races) static_cast<sFighter*>(fighter)->Gear = RECORD_GEAR[fighter->League];
            fighter->Terms.left_player();
            // for a fighter of the high leagues it makes room
            if (rival->num_girls() >= rival->max_girls()) rivals.lose_weakest(*rival);
            rivals.give_girl(*rival, girl.m_Building->remove_girl(&girl));
        }
        return;
    }
    if (lately(m_LureWeek, LURE_WEEKS, week)) return;
    const sWoman* best = nullptr;
    std::vector<const sWoman*> all;
    for (const auto& [id, fighter] : m_League.fighters()) all.push_back(&fighter);
    for (const auto& [id, racer] : g_Game->races().racers()) all.push_back(&racer);
    for (const auto* fighter : all) {
        if (fighter->League > league::SILVER || !wants_more(*fighter) || fulfils(fighter->Terms.Wish, *fighter)) continue;
        if (arena_watch::is_escorted(*m_League.girl(*fighter))) continue;       // no envoy gets near her
        if (!best || strength(*fighter) > strength(*best)) best = fighter;
    }
    if (!best || !g_Dice.percent(LURE_CHANCE)) return;
    std::vector<cRival*> bidders;
    for (const auto& rival : rivals.GetRivals()) {
        if (!rival->is_defeated() && !rival->m_InTrouble && !rival->at_peace_by_word() && !rivals.player_safe_from(*rival)) bidders.push_back(rival.get());
    }
    if (bidders.empty()) return;
    auto& rival = *bidders[g_Dice.random(static_cast<int>(bidders.size()))];
    m_Lured = key(*best);
    m_LuredBy = rival.m_Name;
    m_LureWeek = week;
    tell(rival.m_Name + " wants " + best->Name + (best->Races ? " to race" : " to fight") + " for it. She wants " + wish_text(best->Terms.Wish, *best) +
                  ", and you do not give it to her. " +
                  (Keeps ? "At the end of next week you outbid the offer for " + gold_text(again(*best)) + ", if you have them."
                         : "She leaves at the end of next week, unless she gets it or a contract for " + gold_text(again(*best)) + "."));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The week
// ---------------------------------------------------------------------------------------------------------------------
void cTransfers::week(int week) {
    for (const auto& gang : g_Game->gang_manager().GetPlayerGangs()) {
        const int mission = gang->m_MissionID;
        for (const int robbery : {MISS_PETYTHEFT, MISS_GRANDTHEFT, MISS_KIDNAPP, MISS_CAPTURE_RIVAL_GIRL, MISS_HEIST}) if (mission == robbery) m_RobberyWeek = week;
    }
    std::vector<int> ids;
    for (const auto& [id, fighter] : m_League.fighters()) ids.push_back(id);
    for (const auto& [id, racer] : g_Game->races().racers()) ids.push_back(-id);
    for (const int id : ids) {
        auto& fighter = *get(id);
        give_wishes(fighter);           // a rival for her revenge may be new
        if (m_League.owner(fighter) != EOwner::PLAYER) {
            if (fighter.Terms.JoinedWeek >= 0 || fighter.Terms.End) fighter.Terms.left_player();
            continue;
        }
        sGirl& girl = *m_League.girl(fighter);
        if (fighter.Terms.JoinedWeek < 0) fighter.Terms.JoinedWeek = week;
        if (girl.m_Gladiator.HealedWeek > week) m_WoundWeek = std::max(m_WoundWeek, std::min(week, girl.m_Gladiator.HealedWeek - gladiators::WOUND_WEEKS - 1));
    }
    for (const int id : ids) {
        auto& fighter = *get(id);
        if (m_League.owner(fighter) != EOwner::PLAYER) continue;
        sGirl& girl = *m_League.girl(fighter);
        if (girl.is_slave()) slave_week(fighter, girl, week);
        else if (fighter.Terms.End) contract_week(fighter, girl, week);
    }
    lure_week(week);
}
}
