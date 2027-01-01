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

#ifndef WM_LEAGUE_H
#define WM_LEAGUE_H

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Gladiators.h"
#include "Transfers.h"
#include "Parade.h"
#include "cRng.h"

class cBuilding;
class cRival;
struct sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * \brief The league of the arena: three leagues, a qualification that takes everybody, and the big tournament.
 * \details A season has 12 rounds and then a week of the tournament. In a round everybody fights once, against somebody
 * with about as many points whom she has not met this season. A win is worth 2 points, a defeat none.
 *
 *  - After rounds 6 and 12 three women change between the gold and the silver league, and four between silver and bronze.
 *    Every fourth week the best four of the qualification take the places of the last four of the bronze league.
 *  - The qualification counts the last 8 fights. Newcomers come every week, and most who do not succeed leave again.
 *  - 16 women fight in the tournament: 10 of the gold league, 4 of the silver one and 2 of the bronze one.
 *
 * The women of the town are only records. The girls of the player and of his rivals are the real ones: a record points to
 * the girl, so she keeps her place when somebody lures her away. The player has nothing to do for all this: a girl who
 * has the job of a fighter takes part, and the arena chooses her next opponent a week ahead.
 *
 * What the player's women make of it by themselves: rivals, nicknames and noble patrons, and after a great career a place
 * in the hall of fame. How the women of others come to the player and his to them is in Transfers.h.
 *
 * The league has its own dice, so nothing else in the game goes another way because of it.
 */
namespace league {
    enum ELeague { GOLD, SILVER, BRONZE, QUALIFICATION, NUM_LEAGUES };
    const char* name(int league);                       ///< "gold league", "qualification"
    constexpr int PLACES[QUALIFICATION] = {24, 32, 48}; ///< the qualification has no limit

    constexpr int ROUNDS = 12;
    constexpr int SEASON_WEEKS = ROUNDS + 1;            ///< the last one is the week of the tournament
    constexpr int WIN_POINTS = 2;
    constexpr int CLOSE = 2;                            ///< the points between two women who are about equal
    constexpr int RECENT = 8;                           ///< the fights that the qualification counts
    constexpr int ENOUGH = 3;                           ///< the fights a woman needs there to move up
    constexpr int QUALIFYING_WEEKS = 4;                 ///< how often the qualification sends women up
    constexpr int MOVES[QUALIFICATION] = {3, 4, 4};     ///< between this league and the one below
    constexpr int PATIENCE = 13;                        ///< the weeks after which a woman gives up in the qualification
    constexpr int YEAR = 4;                             ///< the seasons that the ranking counts

    /// What a fight brings the player when his girl wins or loses it, after her share. The crowd adds or takes for her
    /// looks and fame and for her armor.
    struct sPay { int Win, Loss; };
    constexpr sPay PAY[NUM_LEAGUES] = {{1750, 820}, {1250, 570}, {700, 320}, {250, 110}};
    /// The prizes of the tournament, before her share: the winner, the finalist, the semifinal, the quarterfinal and the
    /// first round.
    constexpr int CUP_ROUNDS = 4;
    constexpr int CUP_FIELD = 16;
    constexpr int CUP_PLACES[QUALIFICATION] = {10, 4, 2};
    constexpr int PRIZES[CUP_ROUNDS + 1] = {16500, 11000, 6500, 4000, 2200};
    constexpr double CUP_TIRED = 4;                     ///< the strength a fight of the tournament costs its winner

    /// They hold the tournament in turns, and thank the owner of the winner in their own way.
    enum EOrganiser { CITY_HALL, MERCHANTS, NOBILITY, CHURCH, NUM_ORGANISERS };
    const char* organiser_name(int organiser);          ///< "the city hall"
    const char* organiser_thanks(int organiser);        ///< what the owner of the winner gets besides the gold
    constexpr int FAVOUR = 8;                           ///< the points of standing with the organiser
    constexpr int LICENCE_DISCOUNT = 25;                ///< percent of the next licence of a brothel or an arena

    // ----- rivals: two women who have met often and have beaten each other
    constexpr int RIVALS_FROM = 3;                      ///< the fights that make them rivals
    constexpr int RIVALS_AGAIN = 4;                     ///< the weeks between two of their fights if an announcer stirs it up
    constexpr int RIVALS_SETTLED = 3;                   ///< so many more wins of one of them end it
    // ----- the nickname: from the gold league, or a year in the silver one
    constexpr int NICKNAME_WEEKS = 52;
    constexpr int NICKNAME_FAME = 10;
    // ----- the noble patron of a fighter of the silver or the gold league, whose style he likes to watch
    constexpr int PATRON_CHANCE = 20;                   ///< percent a week, for one who has won two of her last three fights
    constexpr int PATRON_LOSSES = 4;                    ///< so many defeats in a row are too many for him
    constexpr int PATRON_SHOW = 10;                     ///< percent a week that she shows her art at his ball
    constexpr int PATRON_NOBILITY = 1;                  ///< what a show brings with the nobility
    constexpr int PATRON_PAY[] = {33, 22};              ///< percent of his budget, in the gold and in the silver league
    // ----- the end of her career
    constexpr int RETIRE_FROM = 80;                     ///< the experience of a woman who can end it with honours
    constexpr int RETIRE_FIGHTS = 3;                    ///< her last fight brings as much as so many wins in her league
    constexpr int RETIRE_FAME = 20;
    // ----- the hall of fame
    constexpr int STREAKS = 5;                          ///< it keeps so many streaks of wins
    constexpr int STREAK_FROM = 5;                      ///< in a league, not in the qualification
    constexpr std::size_t CHAMPIONS = 40;               ///< ten years of tournaments

    enum class EKind { STAR, WOMAN, GIRL };
    enum class EOwner { FREE, TOWN, RIVAL, PLAYER, GONE };

    /// What the women of the fights and those of the chariot races (races::sRacer) have in common: whose they are, what
    /// they want and what the town tells of them.
    struct sWoman {
        int Id = 0;
        bool Races = false;                             ///< she is a races::sRacer, otherwise an sFighter
        std::string Name;
        std::uint64_t Girl = 0;                         ///< the ID of a real girl; 0 for a woman of the town
        // what she can, if she is no real girl
        double Skills = 0;
        double Experience = 0;
        std::string Owner;                              ///< in the town; empty for a free woman
        int League = QUALIFICATION;
        int HealedWeek = 0;
        int Wins = 0;                                   ///< since she came
        std::array<int, YEAR> Seasons{};                ///< the points of the year, the running season first

        // only for the player's girls
        struct sMet { int Wins = 0, Losses = 0; };
        std::map<int, sMet> Past;                       ///< how she did against each of the others who are still here
        int Rival = 0;                                  ///< the Id of her rival; 0 for none
        int RivalWeek = 0;                              ///< when they met last
        std::string Nickname;                           ///< "the Red Storm"
        int HighWeeks = 0;                              ///< in the silver and the gold league
        int Patron = -1;                                ///< patrons::all()

        bool Star = false;                              ///< one of the famous ones, also when she is a real girl now
        transfers::sTerms Terms;                        ///< what she wants from an owner

        int rating() const;                             ///< of the year
        std::string full_name() const;                  ///< with her nickname: "Runa Hale, the Red Storm"
        void save_story(tinyxml2::XMLElement& el) const;
        void load_story(const tinyxml2::XMLElement& el);
    };

    struct sFighter : sWoman {
        EKind Kind = EKind::WOMAN;
        int Style = 0;
        double Gear = 0;                                ///< for a girl of a rival: what the rival lends her

        int Points = 0;
        int Opposition = 0;                             ///< the points of those she fought; decides between equals
        std::vector<int> Met;                           ///< this season
        std::string Form;                               ///< the last fights, the newest last: "WLWW"
        int Won = 0, Lost = 0;                          ///< this season in this league
        int Losses = 0;                                 ///< since she came
        int Weeks = 0;                                  ///< in the qualification
        int FoughtWeek = -1;
        int Streak = 0;                                 ///< the wins since her last defeat

        int recent_wins() const;
        /// The points by which she is paired: those of the season, or in the qualification those of the last fights.
        int score() const;
    };

    /// What the files tell of a famous woman.
    struct sStory {
        std::string Story;
        std::string Rival;                              ///< the name of the star with whom she has a quarrel
        std::vector<std::string> Traits;                ///< those she has as a girl of the player
    };
    /// Reads what the stars of the fights and of the races have in common.
    void load_star(const tinyxml2::XMLElement& el, sWoman& woman, sStory& story);

    /// One of the 24 women of ArenaStars.xml.
    struct sStar : sStory {
        sFighter Fighter;
    };
    const std::vector<sStar>& stars();
    const sStar* star(const std::string& name);         ///< nullptr if there is no such one
    /// Somebody of the town who keeps a fighter, always the same for the same number: "a merchant".
    const char* an_owner(std::uint64_t number);

    /// A fight of one of the player's girls, for the text of her shift.
    struct sBout {
        gladiators::sResult Result;
        gladiators::sStrength Strength;                 ///< before the fight
        sArenaOpponent Opponent;
        EOwner Owner = EOwner::FREE;                    ///< of the opponent
        int League = QUALIFICATION;
        bool First = false;                             ///< her first one in the league
        bool Rivals = false;                            ///< the two are rivals
        std::string House;                              ///< the rival who has a bet with the player on it (HouseBets.h)
        std::string Standing;                           ///< "She has 8 points in the bronze league."
    };

    /// A fight between two others, or the best one of the week, for the screen.
    struct sNote {
        int League = QUALIFICATION;
        int Round = 0;                                  ///< of the tournament
        std::string Winner, Loser;
        int WinnerStrength = 0, LoserStrength = 0;
        bool Own = false;                               ///< one of the two is the player's
    };

    /// A fight on which the town has put gold (ArenaBets.h).
    struct sWager {
        int League = QUALIFICATION;
        bool Cup = false;                               ///< of the big tournament
        double Chance = 0;                              ///< the winner had this chance, 0..1
        double Favour = 0;                              ///< the town knows the winner better (over 0) or the loser
        std::string Winner, Loser;
    };

    /// What one of the player's girls did in the tournament.
    struct sCupRun {
        int Fights = 0;
        int Prize = 0;                                  ///< in gold, after her share
        bool Won = false;                               ///< the whole tournament
        gladiators::sResult Last;
        std::string Text;
    };

    struct sCup {
        int Season = 0;
        int Organiser = CITY_HALL;
        std::vector<int> Field;                         ///< the bracket: the first two fight, the next two, ...
        std::vector<sNote> Fights;
        std::string Champion;
        bool Own = false;                               ///< the champion is the player's
        bool Played = false;
    };

    /// An entry of the hall of fame.
    struct sLegend {
        enum EKind { CHAMPION, STREAK, RETIRED, RACE_CHAMPION, RACE_RETIRED, LAUREL };
        int Kind = CHAMPION;
        int Id = 0;                                     ///< of the fighter; of a racer it is below 0, and 0 for both together
        int Season = 1;
        std::string Name;
        std::string Text;                               ///< "won the tournament of the city hall"
        int Count = 0;                                  ///< the wins of the streak
        bool Own = false;                               ///< she was the player's then
    };

    /// Whether the player wants her to fight in the league: she has the job, or goes back to it after a rest.
    bool planned(const sGirl& girl);

    /// Whether this girl of the player is here tonight.
    using Present = std::function<bool(const sGirl&)>;

    class cLeague {
    public:
        cLeague() : m_Transfers(*this) {}
        cLeague(const cLeague&) = delete;
        cLeague& operator=(const cLeague&) = delete;

        void reset();
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        // ----- the week
        /// The women who have not fought yet do it, once a week. The buildings close their books after that.
        void play_out();
        /// They do, and the league is ready for the next week. Before the date moves on.
        void week_end();
        /// All fights of this week, until week_end().
        const std::vector<sWager>& wagers() const { return m_Wagers; }
        /// Chooses the next opponent of the player's girl, unless she has one. False if she has none this week: it is the
        /// week of the tournament and she is not in it.
        bool draw(sGirl& girl);
        /// Whether she is one of the sixteen women of the coming tournament.
        bool in_cup(const sGirl& girl) const;
        /// Her fight of this week. Nothing if nobody was left for her.
        std::optional<sBout> fight(sGirl& girl, const Present& present);
        /// The tournament of this week, as it went for her. Nothing if she did not take part.
        std::optional<sCupRun> cup_fight(sGirl& girl, const Present& present);

        // ----- the season
        int season() const { return m_Season; }         ///< 1 for the first one
        int round();                                    ///< 1..13, of the coming week
        bool cup_week() { return round() > ROUNDS; }
        const sCup& cup() const { return m_Cup; }       ///< the coming or the last one
        int organiser() const { return (m_Season - 1) % NUM_ORGANISERS; }   ///< of the tournament of this season
        /// The invitations to the tournament are out, and it has not been held yet.
        bool invited() const { return !m_Cup.Played && !m_Cup.Field.empty(); }
        /// The chance of each woman in the field to win the tournament, 0..1, as they are today.
        std::map<int, double> title_chances() const;

        // ----- the women
        const std::map<int, sFighter>& fighters();
        const sFighter* find(int id) const;
        const sFighter* find(const sGirl& girl) const;
        /// The women of a league, the best first.
        std::vector<const sFighter*> table(int league);
        /// The women with the most points of the year, the best first.
        std::vector<const sFighter*> ranking();
        int place(const sFighter& fighter);             ///< 1 for the first of her league
        EOwner owner(const sWoman& woman) const;
        std::string owner_text(const sWoman& woman) const;     ///< "yours", "free", "a slave of an arms dealer"
        sGirl* girl(const sWoman& woman) const;     ///< nullptr if she is only a record
        double strength(const sFighter& fighter) const; ///< against nobody in particular
        /// A girl of the player with two styles comes in the better one `against` this opponent, or else in her own.
        sArenaOpponent as_opponent(const sFighter& fighter, const sArenaOpponent* against = nullptr) const;
        std::string story(const sFighter& fighter) const;
        int weeks_wounded(const sFighter& fighter) const;
        /// Those who were wounded this week and are not the player's, the best league first.
        std::vector<const sFighter*> fresh_wounds();
        /// The clinic of the player has nursed her: she is back a week sooner, and does not forget it (ArenaPatients.h).
        void nursed(int id);
        const sFighter* rival(const sFighter& fighter) const;       ///< nullptr for none

        // ----- the patrons of the player's fighters
        /// What her patron pays the player a week; 0 without one.
        int patron_pay(const sFighter& fighter) const;
        /// What the patrons of the girls of this building pay this week; tells it the girls.
        int patrons_pay(cBuilding& building);
        /// She has fought in front of nobles (ShowFight.h): true if one of them is her patron now. Who does not win in the
        /// silver or the gold league finds none.
        bool seen_by_nobles(sGirl& girl, int percent);

        // ----- the end of a career and the hall of fame
        /// Empty if she can end her career with honours.
        std::string why_not_retire(const sGirl& girl) const;
        int farewell(const sGirl& girl) const;                      ///< the gold of her last fight
        /// She fights once more for the crowd and never again. Returns what happens, for the player.
        std::string retire(sGirl& girl);
        const std::vector<sLegend>& hall_of_fame() const { return m_Legends; }
        /// The player's winners of the big race and his racers who ended their careers are there, too (Races.h).
        void add_legend(int kind, int id, const std::string& name, const std::string& text, bool own);
        /// Whoever wins the big tournament and the big race of one season wins the double laurel for the house.
        void double_laurel();
        int own_legends() const;                        ///< the player's champions and women who ended their careers there

        // ----- who comes and goes
        /// The girls who have the job of a fighter and are not in the league yet start in the qualification. The league does
        /// this itself every week.
        void sign_up();
        /// A woman who was at the try-outs and did not get a place tries it on her own.
        void add_candidate(const sGirl& girl);
        /// A free woman of the player's school enters the qualification (Scholarship.h).
        sFighter& add_scholar(const sArenaOpponent& woman);
        /// She is no record any more: she has joined the player as a girl.
        void leaves(int id);

        // ----- the women who change their owner, and what they want
        transfers::cTransfers& transfers() { return m_Transfers; }
        const transfers::cTransfers& transfers() const { return m_Transfers; }

        // ----- what the player hears of it
        const sNote& best_fight() const { return m_Best; }          ///< the best one of the last week
        const std::vector<std::string>& news() const { return m_News; }

        // ----- the thanks of the organisers
        int licence_discount() const { return m_LicenceDiscount; }  ///< percent
        void licence_bought() { m_LicenceDiscount = 0; }
        int blessings() const { return m_Blessings; }
        /// The organiser thanks the owner of the winner of the big tournament or of the big race (Races.h).
        void thank(int organiser, sGirl& champion, const std::string& won = "the big tournament");
        bool use_blessing();                            ///< a wound heals at once
        /// How the player's winner of the tournament goes through the town (Parade.h).
        parade::sParade& parade() { return m_Parade; }

        /// For the tests and the measurements: the league starts with these dice.
        void seed(unsigned value) { m_Dice.seed(value); }

    private:
        friend class transfers::cTransfers;

        struct sPerson {
            sGirl* Girl = nullptr;
            EOwner Owner = EOwner::FREE;
            const cRival* Rival = nullptr;
        };

        void start();
        void change_stars();
        sPerson who(const sWoman& fighter) const;
        sFighter* get(int id);
        sFighter* get(const sGirl& girl);
        sFighter& add(sFighter fighter, int league);
        sFighter& enter(const sGirl& girl, int league);
        sFighter& newcomer(int league);
        bool healthy(const sFighter& fighter) const;
        std::vector<sFighter*> sorted(int league);

        // the round
        bool valid(const sGirl& girl, const sFighter* her, const Present& present) const;
        sFighter* choose(const sGirl& girl, const sFighter* her, const Present& present) const;
        sFighter* bet_against(const sGirl& girl);       ///< the one she meets because of a bet of the houses
        sFighter* opponent_of(sGirl& girl, const sFighter* her, const Present& present);
        void record(sFighter& fighter, bool won, int others_points, int other);
        /// What she takes from a fight, if she is not the player's.
        void after_fight(sFighter& fighter, bool won, double lead);
        bool bout(sFighter& a, sFighter& b, double lead, double chance);
        void note(const sFighter& winner, const sFighter& loser, double winners, double losers);
        void play_rest();
        void drop_gone();
        void bet_on(const sFighter& winner, const sFighter& loser, double chance, bool cup = false);
        /// What a fight makes of the two for each other, if she is the player's.
        void remember(sFighter& fighter, bool won, sFighter& other);
        void count_streak(sFighter& fighter, bool won);

        // the tournament
        void invite();
        void play_cup(const Present& present);
        std::vector<sFighter*> cup_field(const Present* present);

        // the end of the week
        void exchange(int upper);
        void move(sFighter& fighter, int league, double quantile);
        void refill();
        void season_ends();
        void rivals_train();
        int rival_style(const sGirl& girl) const;
        void rivals_enter(bool first);
        void stories();                                 ///< the nicknames, the rivals and the patrons of the week
        void find_patron(sFighter& fighter, sGirl& girl, int percent = PATRON_CHANCE);
        void tell(const std::string& text);

        std::map<int, sFighter> m_Fighters;
        int m_NextId = 1;
        int m_Season = 1;
        int m_Start = 0;                                ///< the week of the first round
        int m_Week = 0;                                 ///< the week of which the functions speak
        sCup m_Cup;
        std::map<std::uint64_t, sBout> m_Bouts;         ///< fought already, for the girl who works later in the shift
        std::map<std::uint64_t, sCupRun> m_Runs;
        sNote m_Best;
        int m_BestWeek = -1;
        std::vector<std::string> m_News;
        std::vector<sWager> m_Wagers;
        bool m_PlayedOut = false;                       ///< this week, until week_end()
        int m_LicenceDiscount = 0;
        parade::sParade m_Parade;
        int m_Blessings = 0;
        std::vector<sLegend> m_Legends;                 ///< the champions and the ended careers by time, then the streaks
        transfers::cTransfers m_Transfers;
        cRng m_Dice;
        bool m_Rolling = false;                         ///< g_Dice are the dice of the league now
    };
}

#endif // WM_LEAGUE_H
