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

#ifndef WM_RACES_H
#define WM_RACES_H

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Constants.h"
#include "cRng.h"
#include "Gladiators.h"
#include "League.h"

struct sGirl;
class cBuilding;
namespace tinyxml2 { class XMLElement; }

/**
 * The chariot races of the arena, by day what the fights (League.h) are at night: the same season, three leagues of 12, 16
 * and 20 women and a qualification for everybody. Four women race at a time, by their order in the table: the first four
 * in the main race, the next four in the second heat and so on. In the week of the big tournament the best sixteen meet
 * in the big race.
 *
 * What counts is the woman, her two horses and her chariot, how the four ways of driving meet, and luck: 15 percent of the
 * strength of the four, the same in all leagues. Nobody dies. A woman either races or fights.
 *
 * The player's women drive rented horses until they get some of their own (Stable.h).
 *
 * The first gold league are the 12 famous women of RaceStars.xml. How they and all others come to the player and go again is
 * in Transfers.h, the same as for the fighters. Rivals, nicknames, patrons and the end of a career are like there, too.
 */
namespace races {
    // ----- one race
    constexpr int FIELD = 4;            ///< women in a race
    constexpr int PARTS = 4;            ///< the start, the long straight, the turns and the home straight

    /// Each way is at its best in the part of the race with the same number.
    enum EWay { LEADS = 0, FOLLOWS, INSIDE, FINISHER, NUM_WAYS };
    enum EEffort { CAREFUL = -1, NORMAL = 0, ALL_OUT = 1 };

    struct sWayData {
        const char* Name;       ///< "inside", for the tables
        const char* Does;       ///< "takes the inside track"
        const char* Driver;     ///< "a front runner"
        const char* Part;       ///< "at the start"
        const char* Why;        ///< why it beats the other one
        EWay Beats;
    };
    const sWayData& data(int way);
    int way_from(const std::string& name);          ///< "inside"; below 0 for an unknown one
    const char* effort_name(int effort);

    constexpr double WAY_POINTS = 3;    ///< for each opponent whom her way beats, and as many less for each who beats it
    constexpr double LUCK = 0.15;       ///< the standard deviation of a race, as a part of the strength of the four
    constexpr double MOMENT = 3;        ///< what the moment of the race gives one woman and takes from another
    constexpr double EFFORT_POINTS = 2.5;
    constexpr double SECOND_WAY = 60;   ///< from this experience she can drive in two ways and takes the better one

    /// A woman at the start.
    struct sEntry {
        double Strength = 0;
        int Way = LEADS;
        int Second = -1;                            ///< her other way, below 0 for none
        std::array<double, PARTS> Parts{};          ///< how much better or worse she is in each part; the sum is 0
    };
    using Field = std::array<sEntry, FIELD>;

    struct sRace {
        std::array<std::array<int, FIELD>, PARTS> After{};  ///< who is first, second... after each part; the last is the result
        int MomentPart = 0;                         ///< in which two women met at the same place
        int Gained = 0, Lost = 0;                   ///< and who came out of it better and worse
        const std::array<int, FIELD>& order() const { return After[PARTS - 1]; }
    };

    /// Who has two ways takes the one that is better against the first ways of the others.
    void choose_ways(Field& field);
    /// What the ways of the others give her or take from her.
    double advantage(const Field& field, int who);
    /// Rolls g_Dice.
    sRace run(const Field& field);
    /// The chance of each to win, calculated and not rolled. They add up to 1.
    std::array<double, FIELD> chances(const Field& field);

    // ----- the women
    constexpr double WOMAN_PART = 0.55, HORSES_PART = 0.45;
    constexpr double RENTED_HORSES = 45;        ///< the quality of two rented horses
    constexpr int RENTED_CHARIOT = 2;           ///< and what the chariot that comes with them adds

    struct sStrength {
        double Skills = 0;          ///< 0..100
        double Experience = 0;      ///< 0..100
        double Horses = 0;          ///< 0..100, the two together
        double Chariot = 0;
        double Harmony = 0;         ///< 0..6, how well the two horses know each other
        double Effort = 0;
        double Tired = 0;
        double woman() const;
        double total() const;
        std::string text() const;   ///< "woman 31 + horses 20 + chariot 2"
    };

    /// 0..100: animal handling, agility, confidence and constitution.
    double skills(const sGirl& girl);
    sStrength strength(const sGirl& girl);          ///< of a girl of the player, with what she drives this week
    std::array<double, PARTS> parts(const sGirl& girl);
    int way(const sGirl& girl);                     ///< the one the player chose, or the one that suits her best
    int second_way(const sGirl& girl);              ///< below 0 without the experience for it
    /// What a race teaches; `place` is 0 for the winner.
    double experience_gain(double experience, int place);
    double wound_chance(int effort, bool won);
    double appeal(const sGirl& girl);               ///< what the crowd pays for her fame and her looks, 1 is the usual

    /// Whether she has the job and lives in an arena: she takes part in the races of this week.
    bool planned(const sGirl& girl);
    /// Why she can not get the job, or nothing: a woman either races or fights.
    std::string why_not_race(const sGirl& girl);
    std::string why_not_fight(const sGirl& girl);

    // ----- the leagues. Their names and numbers are those of the fights.
    using league::GOLD;
    using league::SILVER;
    using league::BRONZE;
    using league::QUALIFICATION;
    using league::NUM_LEAGUES;

    constexpr int PLACES[] = {12, 16, 20};
    constexpr int LEAST_CANDIDATES = 16;            ///< in the qualification
    constexpr int POINTS[FIELD] = {5, 3, 2, 1};
    constexpr int MAIN_POINTS[FIELD] = {2, 1, 0, 0};    ///< more in the main race of a league
    constexpr double QUALIFIED = 2.9;               ///< who has more points a race than this may move up into the bronze league
    constexpr double MAIN_PAY = 1.25;
    /// What the player keeps of the pay for each place, after her share and with a full crowd.
    constexpr int PAY[NUM_LEAGUES][FIELD] = {{1300, 800, 550, 400}, {850, 540, 370, 270}, {440, 290, 200, 150}, {200, 145, 110, 90}};
    /// The big race: the four of the final, who goes out in the second round and who in the first.
    constexpr int PRIZES[] = {8000, 5000, 3500, 2500, 1500, 900};

    // ----- rivals: two women who have raced against each other often and are about equal
    constexpr int RIVALS_FROM = 6;                  ///< races against each other
    constexpr int RIVALS_BEATEN = 2;                ///< how often each must have been ahead
    constexpr int RIVALS_CLOSE = 2;                 ///< the difference at the most
    constexpr int RIVALS_SETTLED = 5;               ///< and the one that ends it
    constexpr int PATRON_BEHIND = 4;                ///< so many races in a row as the third or the last are too many for a patron
    constexpr int RETIRE_RACES = 3;                 ///< her last race brings as much as so many wins in her league

    /// A woman of the leagues. What she shares with the fighters is in league::sWoman. Of a girl of a house only her place and her horses stand here, the rest is in her sGirl.
    struct sRacer : league::sWoman {
        sRacer() { league::sWoman::Races = true; }
        double Horses = 0;              ///< the horses, the chariot and the harmony of a woman who is not the player's
        double Chariot = 0;
        double Harmony = 0;
        std::array<double, PARTS> Parts{};
        int Effort = NORMAL;

        int Points = 0;                 ///< of this season
        std::array<int, FIELD> Places{};    ///< how often she was first, second... in this league and season
        std::string Form;               ///< her places in the last league::RECENT races, the newest last: '1' to '4'
        int Weeks = 0;                  ///< in the qualification
        int RacedWeek = -1;
        int Starts = 0;                 ///< races since she came

        double average() const;         ///< points a race in the qualification, as if fewer than four races were four
    };

    /// One of the 12 women of RaceStars.xml.
    struct sStar : league::sStory {
        sRacer Racer;
    };
    const std::vector<sStar>& stars();
    const sStar* star(const std::string& name);     ///< nullptr if there is no such one

    /// What a race was for a girl of the player.
    struct sResult {
        int League = QUALIFICATION;
        int Heat = 0;                   ///< 0 for the main race
        bool Substitute = false;        ///< she took the place of a wounded woman of a league
        int Place = 0;                  ///< 0 for the first
        int Points = 0;
        int Costs = 0;                  ///< of the horses and the chariot that day
        int Prize = 0;                  ///< of the big race, 0 for an ordinary one
        bool Champion = false;
        gladiators::sResult Wound;      ///< only what it says about a wound
        bool HorseHurt = false;         ///< an accident, and not she was hurt but a horse
        std::string Horse;              ///< its name, empty for a rented one
        bool First = false;             ///< her first race
        std::string Rival;              ///< who raced against her and is her rival
        std::string House;              ///< the rival house that has a bet with the player on this race (HouseBets.h)
        bool HouseWon = false;
        std::string Text;
    };

    /// A race as the table of the big race shows it.
    struct sHeatNote {
        int Round = 0;
        std::array<std::string, FIELD> Names;       ///< the first, the second...
        std::array<bool, FIELD> Own{};
    };

    struct sBigRace {
        int Season = 0;
        int Organiser = league::CITY_HALL;
        std::vector<sHeatNote> Heats;
        std::string Champion;
        bool Own = false;
    };

    /// A race on which the town has put gold (ArenaBets.h).
    struct sWager {
        int League = QUALIFICATION;
        bool Big = false;               ///< a heat of the big race
        double Favour = 0;              ///< so much more than by her chance the town had put on the winner, 0.1 is a tenth
        std::string Winner;
    };

    /// A heat of the coming round.
    struct sHeat {
        std::vector<int> Women;         ///< their IDs; 0 for a place that somebody from the qualification will take
        int League = QUALIFICATION;     ///< whose heat it is; a bet of the houses can bring a woman of another league here
    };

    std::string heat_name(int league, int heat);    ///< "the main race"
    const char* place_name(int place);              ///< "first" for 0

    /// The IDs of the women are those of this class and not those of cLeague.
    class cRaces {
    public:
        void reset();
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        // ----- the week
        /// The race of this girl. The first who asks starts all races of the week: `present` says which girls of the player
        /// have come. Nothing if she did not race.
        const sResult* race(sGirl& girl, const league::Present& present);
        /// The races of the week, if no girl of the player has started them. cRaces::week_end does it if nobody else has.
        void play_out();
        /// Promotions, new women and the season. Before cLeague::week_end, which counts the rounds of both.
        void week_end();
        /// The player's girls with the job are in the table.
        void sign_up();

        // ----- to look at
        const std::map<int, sRacer>& racers();
        const sRacer* find(int id) const;
        const sRacer* find(const sGirl& girl) const;
        std::vector<const sRacer*> table(int league);
        std::vector<const sRacer*> ranking();
        int place(const sRacer& racer);
        /// The heats of the league as they stand now. In the week of the big race there are none.
        std::vector<sHeat> heats(int league);
        /// Her heat of this week. The number is below 0 if she does not race.
        std::pair<int, sHeat> heat_of(const sRacer& racer);
        /// The chance that she comes in before the other one, if the two are brought together in her heat for a bet. Below 0 if
        /// that can not be: she does not race, or there is a bet on her heat already.
        double ahead(const sRacer& racer, const sRacer& other);
        /// The chance of each to win the coming big race, as the tables stand now.
        std::map<int, double> title_chances();
        /// All races of this week, until week_end().
        const std::vector<sWager>& wagers() const { return m_Wagers; }
        /// Her chance to win this heat, as it looks now. For a place that is still open it takes a usual candidate.
        double chance(const sRacer& racer, const sHeat& heat) const;
        league::EOwner owner(const sRacer& racer) const;
        std::string owner_text(const sRacer& racer) const;
        sGirl* girl(const sRacer& racer) const;
        sStrength strength(const sRacer& racer) const;
        int way(const sRacer& racer) const;
        int weeks_wounded(const sRacer& racer) const;
        const sBigRace& big_race() const { return m_Big; }
        const std::vector<std::string>& news() const { return m_News; }
        const sRacer* rival(const sRacer& racer) const;     ///< nullptr for none
        std::string story(const sRacer& racer) const;

        // ----- the patrons of the player's racers, as those of his fighters
        int patron_pay(const sRacer& racer) const;          ///< gold a week
        int patrons_pay(cBuilding& building);

        // ----- the end of a career
        /// Empty if she can end her career with honours.
        std::string why_not_retire(const sGirl& girl) const;
        int farewell(const sGirl& girl) const;              ///< the gold of her last race
        std::string retire(sGirl& girl);

    private:
        friend class transfers::cTransfers;

        void start();
        void stars_come();                          ///< in a game from before them they take the places of the best women of the town
        void becomes_record(sRacer& racer, const sGirl& girl);      ///< she is a woman of the town again
        void meet(const std::vector<sRacer*>& women, const sRace& race);
        void find_patron(sRacer& racer);
        void stories();                             ///< the nicknames, the rivals and the patrons of the week
        sRacer* get(int id);
        sRacer* get(const sGirl& girl);
        sRacer& add(sRacer racer, int league);
        sRacer& newcomer(int league);
        void leave(const sGirl& girl);
        std::vector<sRacer*> sorted(int league);
        bool healthy(const sRacer& racer) const;
        bool comes(const sRacer& racer, const league::Present* present) const;
        sEntry entry(const sRacer& racer) const;
        /// The women of a heat in this week, in the order of the table. Without a woman the place is still open.
        struct sLineUp { int League; int Number; std::vector<sRacer*> Women; };
        void seat_bets(std::vector<sLineUp>& heats, std::vector<const sRacer*>& moved);     ///< who has a bet against whom is in the same one
        int makes_way(const std::vector<const sRacer*>& women, int racer) const;            ///< for the opponent of this one
        std::vector<sRacer*> big_field(const league::Present* present);
        Field line(const sHeat& heat) const;
        void play(const league::Present* present);
        void round(const league::Present* present);
        void big(const league::Present* present);
        sRace heat(const std::vector<sRacer*>& women, Field& field, int league, bool big);
        void learn(sRacer& racer, int place);
        void hurt(sRacer& racer, int place, sResult* result);
        std::string tell_race(const std::vector<sRacer*>& women, const Field& field, const sRace& race, int who) const;
        void move(sRacer& racer, int league, double quantile);
        void exchange(int upper);
        void refill();
        void season_ends();
        void rivals_enter(bool first);
        void rivals_train();
        void drop_gone();
        void tell(const std::string& text);

        std::map<int, sRacer> m_Racers;
        int m_NextId = 1;
        bool m_Played = false;                      ///< the races of this week are over
        std::map<std::uint64_t, sResult> m_Results; ///< of the running week, for the girls of the player
        std::vector<sWager> m_Wagers;
        sBigRace m_Big;
        std::vector<std::string> m_News;
        cRng m_Dice;
        bool m_Rolling = false;
        bool m_Stars = false;                       ///< the famous women are there
    };
}

#endif // WM_RACES_H
