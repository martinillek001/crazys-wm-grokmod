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

#ifndef WM_THEATRE_H
#define WM_THEATRE_H

#include <cstdint>
#include <string>
#include <vector>
#include "character/willingness.h"

namespace tinyxml2 {
    class XMLElement;
}
class sGirl;
class cRng;

/**
 * Stage 4: the theatre that replaced the film studio (the study of the theatre, chapters "Návrh divadla" and
 * "Ekonomika").
 *
 * The theatre plays one play at a time, six evenings a week, and rehearses the next one by day. A play is a genre
 * with a generated title, a number of roles (the first is the lead), how hard it is to learn and how much it needs
 * the effects. Only the girls who live in the theatre can be cast.
 *
 * Rehearsal: each week the next play gets 25 x the learning of its cast x the tempo of the director, against the work
 * it needs (100 for three roles, +10 % a role more, times its difficulty). The learning of an actress is
 * 0.5 + Intelligence / 100 and the trait modifier `theatre.learning`; an actress who did not rehearse that week counts
 * as 0. The tempo of the director is 0.75 + performance / 400 and the trait modifier `theatre.directing`. The play
 * can open from 60 % and opens by itself at 100 %; once it runs it keeps growing 10 % a week.
 *
 * The show: its strength is 3 x the quality of the cast (the lead counts twice) x (1 + 0.15 a role above two)
 * x the lighting x the sets x what is rehearsed x the director. Lighting adds up to the light weight of the genre
 * (scaled by the effects the play needs) at 120 % cover, sets take away up to 15 % without cover; the crew a play
 * needs is roles / 4, and above 50 seats (seats - 50) / 50 more. The interest of the town is a sigmoid of the
 * strength against the threshold of the genre, times what the fame of the cast adds, falling each week of the run.
 * The spectators are the pool of the genre (scaled by the fame of the theatre and the herald) times the interest, at
 * most the seats of the hall for six evenings. The ticket is the price of the genre, 0.7 to 1.2 times as the
 * strength meets the threshold.
 */
namespace theatre {
    enum class EGenre : int { FARCE = 0, ROMANCE, BURLESQUE, TABLEAUX, BACCHANALIA, BOUDOIR };
    constexpr int NUM_GENRES = 6;
    constexpr EGenre ALL_GENRES[NUM_GENRES] = {EGenre::FARCE, EGenre::ROMANCE, EGenre::BURLESQUE, EGenre::TABLEAUX,
                                               EGenre::BACCHANALIA, EGenre::BOUDOIR};

    struct sGenre {
        EGenre Genre;
        const char* Key;            ///< for the saves and the data: "farce"
        const char* Name;           ///< for the player: "Farce"
        const char* Description;    ///< what is played, one sentence
        int Intensity;              ///< the willingness level of its roles (see willingness.h)
        double Threshold;           ///< the strength at which half of its audience is interested
        double Pool;                ///< spectators a week it can draw at theatre fame 50 and full interest
        double Price;               ///< gold a ticket for a play that just meets the threshold
        int Licence;                ///< gold a week the city hall wants while it is played
        int ChurchTenths;           ///< tenths of a point of the church's standing that a week of it costs
        double LightWeight;         ///< how much full lighting adds to the strength
        double Decay;               ///< the share of the interest lost each week of the run
        int MinRoles;
        int MaxRoles;
    };
    const sGenre& genre(EGenre g);
    /// The genre with this key, or nullptr.
    const sGenre* genre_by_key(const std::string& key);

    // --- the hall ------------------------------------------------------------------------------------------------
    constexpr int START_SEATS = 30;
    constexpr int SEATS_STEP = 10;
    constexpr int MAX_SEATS = 100;
    constexpr int EVENINGS = 6;             ///< performances a week
    constexpr int FREE_SEATS = 50;          ///< the first seats cost no upkeep
    constexpr int SEAT_UPKEEP = 1;          ///< gold a week for each seat above FREE_SEATS
    /// The upkeep of a hall, in gold a week.
    constexpr int hall_upkeep(int seats) { return seats > FREE_SEATS ? (seats - FREE_SEATS) * SEAT_UPKEEP : 0; }
    constexpr int EXPANSION_ROOMS = 5;      ///< a step of the hall costs as much as this many rooms of the building
    constexpr int STARTING_FAME = 20;       ///< the fame of a new theatre

    // --- rehearsals ----------------------------------------------------------------------------------------------
    constexpr double REHEARSAL_PER_WEEK = 25;
    constexpr int PREMIERE_FROM = 60;       ///< percent rehearsed
    constexpr int POLISH_PER_WEEK = 10;     ///< percent a running play gains each week it is played
    constexpr int ROLE_CAP_BASE = 50;       ///< a role is at most this + the quality of the director

    // --- fame ----------------------------------------------------------------------------------------------------
    /// Fame is judged by at most this many seats: who fills fifty of a hundred seats is as famous as with a full hall of
    /// fifty, so a bigger hall never costs fame.
    constexpr int FAME_SEATS = 50;
    constexpr int FULL_HOUSE_FAME = 1;      ///< a week the hall is full
    constexpr double EMPTY_HOUSE = 1.0 / 3; ///< less than this and the town talks of an empty hall
    constexpr int EMPTY_HOUSE_FAME = -1;    ///< a week the hall is emptier than EMPTY_HOUSE
    /// How full the hall was for its fame, 0 to 1.
    double fame_fullness(int spectators, int capacity);
    constexpr int PREMIERE_FAME = 3;        ///< a premiere that fills the hall
    constexpr int SPECTATORS_PER_FAME = 400;    ///< an actress gains 1 fame with the chance spectators / this

    // --- censorship (stage 4c) -----------------------------------------------------------------------------------
    // A week of a genre costs the church's standing its ChurchTenths (nudity half a point, sex two). A sex genre needs
    // the licence of the city hall (its Licence, a week it is played): the city hall grants it from LICENCE_FROM on,
    // and withdraws it when it turns hostile; without it the play is not chosen, does not open and is not played.
    constexpr int LICENCE_FROM = 0;
    constexpr int LICENCE_WITHDRAWN_AT = -20;   ///< the standing of the city hall at which it takes the licence
    /// The critic's review of the premiere (stage 4c) raises or lowers the interest of the town for the whole run.
    constexpr double REVIEW_EFFECT = 0.15;

    /// A play of the repertoire: in the offers, rehearsed or running.
    struct sPlay {
        EGenre Genre = EGenre::FARCE;
        std::string Title;
        int Roles = 3;
        int Difficulty = 100;       ///< percent of the usual rehearsal work
        int Effects = 100;          ///< percent of the light weight of the genre
        std::vector<std::uint64_t> Cast;    ///< the girls (their IDs) by role, the lead first; 0 for nobody
        std::uint64_t Understudy = 0;       ///< steps in for an actress who does not play; 0 for nobody
        double Rehearsed = 0;       ///< percent, 0 to 100
        int Costumes = 0;           ///< how many roles have a costume (Outfits.h)
        int Weeks = 0;              ///< weeks played
        int Review = 0;             ///< the critic's review of its premiere: -1 a harsh one, 1 a rave, 0 none or fair
        int Spectators = 0;         ///< last week
        int Revenue = 0;            ///< last week
        int TotalSpectators = 0;
        int TotalRevenue = 0;
        // a heroic play (HeroPlay.h): a farce by its rules
        std::string About;          ///< the champion of whom it tells; empty for any other play
        std::uint64_t AboutGirl = 0;    ///< if she was the player's when the play was written
        bool Guest = false;         ///< she plays herself in the week of the premiere

        bool heroic() const { return !About.empty(); }
        const char* kind() const { return heroic() ? "Heroic Play" : info().Name; }     ///< for the player
        const sGenre& info() const { return genre(Genre); }
        /// The role she plays (0 the lead), or -1.
        int role_of(std::uint64_t girl_id) const;
        bool in_cast(std::uint64_t girl_id) const { return role_of(girl_id) >= 0 || (girl_id && Understudy == girl_id); }
        /// Every role has an actress.
        bool fully_cast() const;
        /// Gives her the role (0 the lead), taking her off any other role and the understudy.
        void cast(int role, std::uint64_t girl_id);
        /// She no longer plays here (she left the theatre): her roles are free again.
        void remove_girl(std::uint64_t girl_id);

        void save(tinyxml2::XMLElement& el) const;
        static sPlay load(const tinyxml2::XMLElement& el);
    };

    /// What a role of the genre asks of an actress: its intensity, and the activities whose enjoyment counts.
    willingness::sDemand role_demand(EGenre genre);

    /// The work the rehearsal of the play needs.
    double work_needed(const sPlay& play);
    /// How fast she learns a role: 0.5 + Intelligence / 100, and the trait modifier `theatre.learning` in percent.
    double learning(const sGirl& girl);
    /// How fast the director rehearses: 0.75 + performance / 400, and the trait modifier `theatre.directing`.
    double director_tempo(const sGirl& director, double performance);
    /// What the director adds to the strength of the show: 5 % at grade C up to 20 % at S, and the trait modifier
    /// `theatre.direction` in percent.
    double director_bonus(const sGirl& director, double performance);
    /// Percent of the play rehearsed in a week with this learning of the cast and tempo of the director.
    double rehearsal_gain(const sPlay& play, double cast_learning, double tempo);

    /// The crew (lighting or sets) a play needs: roles / 4, and above 50 seats (seats - 50) / 50 more.
    double crew_need(int roles, int seats);
    /// What a week of a play is worth with the nobility, in tenths of a point: 5 for a cast of grade C, 10 for B and 15
    /// for A or better, half of it in a hall that is less than half full. Nothing for sex on the stage.
    int nobility_tenths(int grade, bool half_empty, const sGenre& genre);
    constexpr int COSTUME_NOBILITY = 20;    ///< percent more with a costume for every role (Outfits.h)
    /// How far the herald carries the play: 0.8 without her (performance < 0), 1 at 100, at most 1.2.
    double herald_reach(double performance);
    /// The share of the pool of a genre the theatre reaches at this fame: 0.5 + fame / 100 (fame up to 100).
    double fame_reach(int fame);

    /// Everything that goes into a week of performances.
    struct sShowInput {
        EGenre Genre = EGenre::FARCE;
        int Roles = 3;
        int Effects = 100;
        std::vector<double> RoleQuality;    ///< by role, the lead first; 0 for a role nobody played
        double LightPoints = 0;             ///< performance / 100 of each lighting girl, summed
        double SetPoints = 0;               ///< the same for the stagehands
        double Rehearsed = 100;             ///< percent
        double DirectorBonus = 0;
        double CastFame = 0;                ///< the average fame of the girls who played
        int TheatreFame = STARTING_FAME;
        double HeraldPerformance = -1;      ///< -1: no herald
        int Seats = START_SEATS;
        int Weeks = 0;                      ///< weeks the play ran before this one
        int Review = 0;                     ///< the critic's review: the interest x (1 + REVIEW_EFFECT x review)
        double Attraction = 0;              ///< the interest x (1 + this): a heroic play (HeroPlay.h)
        double Costumes = 0;                ///< the part of the roles in costume, 0 to 1: +10 % for all of them
    };

    struct sShowResult {
        double Quality = 0;         ///< of the cast, the lead counted twice
        double Strength = 0;
        double Ratio = 0;           ///< strength / threshold
        double Interest = 0;
        double Demand = 0;          ///< spectators who would come
        int Capacity = 0;           ///< seats x evenings
        int Spectators = 0;
        double Ticket = 0;
        int Revenue = 0;
    };
    sShowResult evaluate_show(const sShowInput& in);

    /// A new play of this genre with a generated title.
    sPlay generate_play(EGenre genre, cRng& rng);
    /// "The Jealous Baker": two word lists for each genre from Resources/Data/TheatreNames.xml.
    std::string generate_title(EGenre genre, cRng& rng);
    /// One offer of each genre.
    std::vector<sPlay> generate_offers(cRng& rng);

    /// The quality of a role from the performance of the actress: half of it (a slave works 10 % worse), at most
    /// 50 + the quality of the director (half her performance; 0 without a director).
    double role_quality(double performance, bool unpaid, double director_performance);
}

#endif //WM_THEATRE_H
