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

#include "Theatre.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <tinyxml2.h>
#include "cRng.h"
#include "CLog.h"
#include "Establishment.h"
#include "Outfits.h"
#include "character/sGirl.h"
#include "traits/ids.h"
#include "utils/DirPath.h"
#include "xml/util.h"

namespace theatre {
namespace {
    // the genres of the study, chapter "Ekonomika": regular genres have a high threshold and a large pool, erotic
    // ones a low threshold and a small pool, and their regulars come back, so their interest falls slower; the
    // chapter "Cenzura": a week of nudity costs the church's standing half a point, a week of sex two
    const std::array<sGenre, NUM_GENRES> GENRES = {{
        {EGenre::FARCE, "farce", "Farce",
         "A comedy of errors with songs and chases, for the whole town.",
         0, 250, 460, 5.5, 0, 0, 0.10, 0.05, 3, 6},
        {EGenre::ROMANCE, "romance", "Enchanted Romance",
         "A love story with a ball, kisses and magic on the stage.",
         1, 340, 380, 6.5, 0, 0, 0.40, 0.05, 3, 6},
        {EGenre::BURLESQUE, "burlesque", "Burlesque",
         "A dance revue that ends in nudity and caresses, among the dancers and with the guests of the first row.",
         3, 180, 330, 6.0, 0, 5, 0.25, 0.02, 3, 5},
        {EGenre::TABLEAUX, "tableaux", "Tableaux Vivants",
         "Naked actresses in scenes from the myths, caressing each other in the light of the crystals.",
         3, 200, 280, 6.5, 0, 5, 0.40, 0.02, 3, 5},
        {EGenre::BACCHANALIA, "bacchanalia", "Bacchanalia",
         "A rite of fire and wine that turns into group sex.",
         4, 180, 300, 7.0, 150, 20, 0.25, 0.02, 4, 6},
        {EGenre::BOUDOIR, "boudoir", "Boudoir Play",
         "An intimate story for two or three actresses that ends in sex on the stage.",
         4, 140, 200, 7.0, 150, 20, 0.10, 0.02, 2, 3},
    }};

    struct sNameLists {
        std::vector<std::string> First;
        std::vector<std::string> Second;
    };

    const std::array<sNameLists, NUM_GENRES>& name_lists() {
        static std::array<sNameLists, NUM_GENRES> lists = [] {
            std::array<sNameLists, NUM_GENRES> result;
            try {
                auto doc = LoadXMLDocument((DirPath() << "Resources" << "Data" << "TheatreNames.xml").str());
                if (doc && doc->RootElement()) {
                    for (auto& el : IterateChildElements(*doc->RootElement(), "Genre")) {
                        const char* key = el.Attribute("Key");
                        const sGenre* g = key ? genre_by_key(key) : nullptr;
                        if (!g) continue;
                        auto& target = result[static_cast<int>(g->Genre)];
                        for (auto& first : IterateChildElements(el, "First")) {
                            if (first.GetText()) target.First.emplace_back(first.GetText());
                        }
                        for (auto& second : IterateChildElements(el, "Second")) {
                            if (second.GetText()) target.Second.emplace_back(second.GetText());
                        }
                    }
                }
            } catch (std::exception& error) {
                g_LogFile.error("theatre", "Could not load TheatreNames.xml: ", error.what());
            }
            return result;
        }();
        return lists;
    }

    double clamp(double value, double low, double high) {
        return std::max(low, std::min(high, value));
    }
}

const sGenre& genre(EGenre g) {
    return GENRES.at(static_cast<int>(g));
}

const sGenre* genre_by_key(const std::string& key) {
    for (auto& g : GENRES) {
        if (key == g.Key) return &g;
    }
    return nullptr;
}

// ---- the play ---------------------------------------------------------------------------------------------------

int sPlay::role_of(std::uint64_t girl_id) const {
    if (girl_id == 0) return -1;
    for (std::size_t i = 0; i < Cast.size(); ++i) {
        if (Cast[i] == girl_id) return static_cast<int>(i);
    }
    return -1;
}

bool sPlay::fully_cast() const {
    return static_cast<int>(Cast.size()) == Roles &&
           std::none_of(Cast.begin(), Cast.end(), [](std::uint64_t id) { return id == 0; });
}

void sPlay::cast(int role, std::uint64_t girl_id) {
    if (role < 0 || role >= Roles) return;
    Cast.resize(Roles, 0);
    if (girl_id != 0) {
        for (auto& id : Cast) {
            if (id == girl_id) id = 0;
        }
        if (Understudy == girl_id) Understudy = 0;
    }
    Cast[role] = girl_id;
}

void sPlay::remove_girl(std::uint64_t girl_id) {
    if (girl_id == 0) return;
    for (auto& id : Cast) {
        if (id == girl_id) id = 0;
    }
    if (Understudy == girl_id) Understudy = 0;
}

void sPlay::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Genre", info().Key);
    el.SetAttribute("Title", Title.c_str());
    el.SetAttribute("Roles", Roles);
    el.SetAttribute("Difficulty", Difficulty);
    el.SetAttribute("Effects", Effects);
    el.SetAttribute("Rehearsed", Rehearsed);
    el.SetAttribute("Weeks", Weeks);
    if (Review != 0) el.SetAttribute("Review", Review);
    if (Costumes > 0) el.SetAttribute("Costumes", Costumes);
    el.SetAttribute("Spectators", Spectators);
    el.SetAttribute("Revenue", Revenue);
    el.SetAttribute("TotalSpectators", TotalSpectators);
    el.SetAttribute("TotalRevenue", TotalRevenue);
    if (Understudy != 0) el.SetAttribute("Understudy", Understudy);
    if (heroic()) {
        el.SetAttribute("About", About.c_str());
        if (AboutGirl) el.SetAttribute("AboutGirl", AboutGirl);
        if (Guest) el.SetAttribute("Guest", true);
    }
    for (auto id : Cast) {
        auto* role = el.GetDocument()->NewElement("Role");
        role->SetAttribute("Girl", id);
        el.InsertEndChild(role);
    }
}

sPlay sPlay::load(const tinyxml2::XMLElement& el) {
    sPlay play;
    const char* key = el.Attribute("Genre");
    const sGenre* g = key ? genre_by_key(key) : nullptr;
    play.Genre = g ? g->Genre : EGenre::FARCE;
    const char* title = el.Attribute("Title");
    play.Title = title ? title : "";
    play.Roles = std::max(1, el.IntAttribute("Roles", play.info().MinRoles));
    play.Difficulty = el.IntAttribute("Difficulty", 100);
    play.Effects = el.IntAttribute("Effects", 100);
    play.Rehearsed = clamp(el.DoubleAttribute("Rehearsed", 0), 0, 100);
    play.Weeks = el.IntAttribute("Weeks", 0);
    play.Costumes = std::max(0, std::min(play.Roles, el.IntAttribute("Costumes", 0)));
    play.Review = std::max(-1, std::min(1, el.IntAttribute("Review", 0)));
    play.Spectators = el.IntAttribute("Spectators", 0);
    play.Revenue = el.IntAttribute("Revenue", 0);
    play.TotalSpectators = el.IntAttribute("TotalSpectators", 0);
    play.TotalRevenue = el.IntAttribute("TotalRevenue", 0);
    el.QueryAttribute("Understudy", &play.Understudy);
    if (const char* about = el.Attribute("About")) play.About = about;
    el.QueryAttribute("AboutGirl", &play.AboutGirl);
    play.Guest = el.BoolAttribute("Guest", false);
    for (auto& role : IterateChildElements(el, "Role")) {
        std::uint64_t id = 0;
        role.QueryAttribute("Girl", &id);
        play.Cast.push_back(id);
    }
    play.Cast.resize(play.Roles, 0);
    return play;
}

// ---- rehearsals -------------------------------------------------------------------------------------------------

willingness::sDemand role_demand(EGenre g) {
    willingness::sDemand demand;
    demand.Level = genre(g).Intensity;
    if (demand.Level >= 4) {
        demand.Primary = EActivity::FUCKING;
        demand.Secondary = EActivity::PERFORMANCE;
    } else if (demand.Level >= 2) {
        demand.Primary = EActivity::TEASING;
        demand.Secondary = EActivity::PERFORMANCE;
    } else {
        demand.Primary = EActivity::PERFORMANCE;
        demand.Secondary = EActivity::SOCIAL;
    }
    return demand;
}

double work_needed(const sPlay& play) {
    return 100.0 * (1.0 + 0.1 * (play.Roles - 3)) * play.Difficulty / 100.0;
}

double learning(const sGirl& girl) {
    double base = 0.5 + girl.intelligence() / 100.0;
    return std::max(0.0, base * (1.0 + girl.get_trait_modifier(traits::modifiers::THEATRE_LEARNING) / 100.0));
}

double director_tempo(const sGirl& director, double performance) {
    double base = 0.75 + std::max(0.0, performance) / 400.0;
    return std::max(0.0, base * (1.0 + director.get_trait_modifier(traits::modifiers::THEATRE_DIRECTING) / 100.0));
}

double director_bonus(const sGirl& director, double performance) {
    int grade = establishment::grade_of(performance);
    double bonus = 0.05 * std::max(0, std::min(4, grade - 2));
    bonus += director.get_trait_modifier(traits::modifiers::THEATRE_DIRECTION) / 100.0;
    return std::max(0.0, bonus);
}

double rehearsal_gain(const sPlay& play, double cast_learning, double tempo) {
    double work = work_needed(play);
    if (work <= 0) return 100;
    return REHEARSAL_PER_WEEK * cast_learning * tempo / work * 100.0;
}

// ---- the show ---------------------------------------------------------------------------------------------------

double crew_need(int roles, int seats) {
    return roles / 4.0 + std::max(0, seats - 50) / 50.0;
}

double fame_fullness(int spectators, int capacity) {
    const int judged = std::min(capacity, FAME_SEATS * EVENINGS);
    return judged > 0 ? clamp(double(spectators) / judged, 0, 1) : 0;
}

int nobility_tenths(int grade, bool half_empty, const sGenre& genre) {
    if (genre.Licence > 0) return 0;
    const int tenths = grade >= 5 ? 15 : grade == 4 ? 10 : grade == 3 ? 5 : 0;
    return half_empty ? tenths / 2 : tenths;
}

double herald_reach(double performance) {
    if (performance < 0) return 0.8;
    return clamp(0.8 + 0.2 * performance / 100.0, 0.8, 1.2);
}

double fame_reach(int fame) {
    return 0.5 + clamp(fame, 0, 100) / 100.0;
}

double role_quality(double performance, bool unpaid, double director_performance) {
    double quality = std::max(0.0, performance) / 2.0;
    if (unpaid) quality *= 0.9;
    double cap = ROLE_CAP_BASE + std::max(0.0, director_performance) / 2.0;
    return std::min(quality, cap);
}

sShowResult evaluate_show(const sShowInput& in) {
    const sGenre& g = genre(in.Genre);
    sShowResult result;
    result.Capacity = in.Seats * EVENINGS;

    // the quality of the cast: the lead counts twice, a role nobody played counts 0
    double sum = 0, weights = 0;
    for (int role = 0; role < in.Roles; ++role) {
        double q = role < static_cast<int>(in.RoleQuality.size()) ? in.RoleQuality[role] : 0.0;
        double w = role == 0 ? 2.0 : 1.0;
        sum += q * w;
        weights += w;
    }
    result.Quality = weights > 0 ? sum / weights : 0;

    double need = crew_need(in.Roles, in.Seats);
    double light_cover = need > 0 ? clamp(in.LightPoints / need, 0, 1.2) : 1.2;
    double set_cover = need > 0 ? clamp(in.SetPoints / need, 0, 1.0) : 1.0;
    double light = 1.0 + g.LightWeight * in.Effects / 100.0 * light_cover;
    double sets = 0.85 + 0.15 * set_cover;
    double rehearsed = 0.7 + 0.3 * clamp(in.Rehearsed, 0, 100) / 100.0;
    double size = 1.0 + 0.15 * (in.Roles - 2);

    result.Strength = 3.0 * result.Quality * size * light * sets * rehearsed * (1.0 + in.DirectorBonus) *
                      (1.0 + outfits::BONUS / 100.0 * clamp(in.Costumes, 0, 1));
    result.Ratio = g.Threshold > 0 ? result.Strength / g.Threshold : 0;

    double hype = clamp(in.CastFame / 100.0, 0, 1);
    double sigmoid = 1.0 / (1.0 + std::exp(-5.0 * (result.Ratio - 1.0)));
    result.Interest = sigmoid * (0.8 + 0.2 * hype) * std::pow(1.0 - g.Decay, std::max(0, in.Weeks)) *
                      (1.0 + REVIEW_EFFECT * std::max(-1, std::min(1, in.Review))) * (1.0 + in.Attraction);

    double pool = g.Pool * fame_reach(in.TheatreFame) * herald_reach(in.HeraldPerformance);
    result.Demand = pool * result.Interest;
    result.Spectators = static_cast<int>(std::lround(std::min<double>(result.Capacity, result.Demand)));
    result.Ticket = g.Price * clamp(0.7 + 0.3 * result.Ratio, 0.7, 1.2);
    result.Revenue = static_cast<int>(std::lround(result.Spectators * result.Ticket));
    return result;
}

// ---- new plays --------------------------------------------------------------------------------------------------

std::string generate_title(EGenre genre_id, cRng& rng) {
    const auto& lists = name_lists()[static_cast<int>(genre_id)];
    if (lists.First.empty() || lists.Second.empty()) {
        return std::string(genre(genre_id).Name) + " No. " + std::to_string(rng.closed_uniform(1, 99));
    }
    const auto& first = lists.First[rng.random(static_cast<int>(lists.First.size()))];
    const auto& second = lists.Second[rng.random(static_cast<int>(lists.Second.size()))];
    return first + " " + second;
}

sPlay generate_play(EGenre genre_id, cRng& rng) {
    const sGenre& g = genre(genre_id);
    sPlay play;
    play.Genre = genre_id;
    play.Title = generate_title(genre_id, rng);
    play.Roles = rng.closed_uniform(g.MinRoles, g.MaxRoles);
    play.Difficulty = 80 + 5 * rng.closed_uniform(0, 8);
    play.Effects = 50 + 10 * rng.closed_uniform(0, 10);
    play.Cast.assign(play.Roles, 0);
    return play;
}

std::vector<sPlay> generate_offers(cRng& rng) {
    std::vector<sPlay> offers;
    for (EGenre g : ALL_GENRES) {
        offers.push_back(generate_play(g, rng));
    }
    return offers;
}
}
