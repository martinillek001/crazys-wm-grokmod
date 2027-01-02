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

#ifndef WM_TRANSFERS_H
#define WM_TRANSFERS_H

#include <map>
#include <memory>
#include <string>
#include <vector>

class DirPath;

class cBuilding;
struct sGirl;
struct sArenaOpponent;
namespace league {
    class cLeague;
    struct sFighter;
    struct sWoman;
    struct sStory;
}
namespace races { struct sRacer; }
namespace tinyxml2 {
    class XMLElement;
}

/*!
 * \brief Stage 6 of the arena: fighters change their owner.
 * \details Every woman of the league wants something, and what it is decides whether a free one comes to the player: one
 * of the 24 stars has a main wish, a second one and something she can not stand, any other woman only a main wish. The
 * player sees the main wish at once and learns the rest from a scout or when she meets one of his fighters.
 *  - A free woman signs a contract for half a year. She asks for gold when she signs, and she says yes or no by her wishes,
 *    by what the player is like and by the fear of his district. If a wish that he fulfilled is not fulfilled any more she
 *    waits four weeks and leaves.
 *  - A slave of somebody in the town costs her market price, times 1.5 in the bronze league, 2 in the silver one and 3 in
 *    the gold one, and a fighter of a league has a least market price. The player gets a tenth less for his own slaves, for
 *    one in a quarter of a year, who has fought for him for at least that long.
 *  - A girl of a rival is bought or courted in his house (Poaching.h), and her league and her wishes count there, too.
 *  - The rivals try to take the free fighters of the player whose wish is not fulfilled.
 * The same holds for the racers of the day (Races.h) and the 12 stars among them, but all of it costs less, because a race
 * brings less than a fight. Here the ID of a racer is below 0: it is that of the races with a minus.
 * The three best women of the year are not to be had. Nothing here has to be done, and contracts go on by themselves.
 */
namespace transfers {
    enum EWish { NO_WISH, HALF, GLORY, GEAR, TEACHER, SAFETY, ONLY_FIGHTS, FAITH, STRONG_OWNER, REVENGE, LEARNING, FRIEND, HORSE, NUM_WISHES };
    enum EDislike { NO_DISLIKE, FEAR, CRUELTY, BROKEN_WORD, ROBBERY, SLAVES, WEAK_STABLE, CHURCH, WAR, OTHER_WORK, WOMAN, NUM_DISLIKES };

    // ----- to win over a free woman, in points of 100
    constexpr int CHANCE = 20;
    constexpr int CHANCE_WISH = 35;
    constexpr int CHANCE_SECOND = 15;
    constexpr int CHANCE_BEATEN = 10;           ///< one of the player's fighters beat her in the last half year
    constexpr int CHANCE_FRIEND = 15;           ///< she has made peace with one of them
    constexpr int CHANCE_DISLIKE = -25;
    constexpr int CHANCE_LEAST = 5, CHANCE_MOST = 95;
    constexpr int DISPOSITION_PART = 5;         ///< of the player's disposition
    constexpr int FEAR_PART = 4;                ///< of the fear of his district

    constexpr int CONTRACT_WEEKS = 26;
    constexpr int GRACE_WEEKS = 4;              ///< she waits so long for a wish that is not fulfilled any more
    constexpr int NOTICE_WEEKS = 4;             ///< before the end of a contract
    constexpr int REFUSED_WEEKS = 8;            ///< she does not talk to the player
    constexpr int NEW_WEEKS = 4;                ///< between two women who come out of the leagues
    constexpr int UNTOUCHABLE = 3;              ///< the best of the year are not to be had
    constexpr int SIGNING[] = {15000, 6500, 3500, 1500};    ///< by the league
    constexpr int RACER_PERCENT = 60;           ///< of that and of WORTH for a racer
    constexpr int AGAIN_PERCENT = 50;           ///< of that for the next contract
    constexpr int SCOUT = 50;
    constexpr int PEACE = 300;

    // ----- slaves
    constexpr int PRICE_PERCENT[] = {300, 200, 150, 100};   ///< of the market price, by the league
    /// The market looks at everything that a girl can, and most fighters can nothing but fight. So nobody takes a fighter of
    /// a league for a girl who costs less than this: times PRICE_PERCENT it is what she earns in about ten weeks.
    constexpr int WORTH[] = {6500, 4000, 3200, 2000};
    constexpr int RESALE_PERCENT = 90;          ///< of that when the player sells: nobody lives on buying and selling
    constexpr int SALE_WEEKS = 13;              ///< that she has fought for the player, and between two such sales

    // ----- the rivals
    constexpr int LURE_CHANCE = 10;             ///< percent a week, if there is somebody to lure
    constexpr int LURE_WEEKS = 13;              ///< between two of their offers
    constexpr int COURT_WISH = 20;              ///< of the happiness of a rival's free girl (Poaching.h)

    /// What a woman of the league wants, and what is between her and the player.
    struct sTerms {
        bool Known = false;                     ///< the wishes have been given out
        int Wish = NO_WISH, Second = NO_WISH, Dislike = NO_DISLIKE;
        std::string Friend, Foe;                ///< the names of FRIEND and WOMAN
        std::string House;                      ///< the rival of REVENGE
        bool Scouted = false;                   ///< the player knows all of it
        int BeatenWeek = -1;                    ///< when one of the player's women beat her last
        int RefusedWeek = -1;
        int NursedWeek = -1;                    ///< when the player's clinic healed her wound (ArenaPatients.h)
        int KeptWeek = -1;                      ///< when the player kept his word and set her free (FreedomFight.h)
        // while she is the player's
        int JoinedWeek = -1;                    ///< since when she fights for him
        int End = 0;                            ///< the week in which her contract ends; 0 for none
        bool Came = false;                      ///< out of the league: a free one goes if there is no new contract
        bool OnlyFights = false;                ///< the player gave his word
        bool Loyal = false;                     ///< the player set her free as he had promised, and she stays for good (FreedomFight.h)
        bool Met = false;                       ///< her wish was fulfilled in this contract
        int Unmet = 0;                          ///< for so many weeks it has not been any more
        int AskedWeek = -1;                     ///< a slave who won the big tournament asked for her freedom
        std::vector<int> Friends;               ///< the rivals of the arena with whom she has made peace

        void save(tinyxml2::XMLElement& fighter) const;
        void load(const tinyxml2::XMLElement& fighter);
        void left_player();                     ///< forgets what is only true for his women
    };

    /// What the player promises her with the contract.
    struct sPromise {
        bool Half = false;                      ///< she keeps half of what she earns
        bool OnlyFights = false;                ///< no other work
    };

    struct sAnswer {
        bool Yes = false;
        std::string Text;
    };

    /// The girl whom the player saw in the ring: her name, her style and what she can.
    std::shared_ptr<sGirl> come_alive(const sArenaOpponent& opponent);
    /// Where the girl files of the famous fighters and racers are, in the folder of the characters. config.xml can name another
    /// folder (folders.arena), which goes before this one. The game does not put these girls into the town: each of them is in
    /// a league already.
    constexpr const char* STARS_FOLDER = "Arena Stars";
    /// Whether the girl files in this folder are those of the stars.
    bool is_stars_folder(const DirPath& folder);
    /// Where the game itself has the files and the pictures of the stars. They go before all others. The tests use another folder.
    inline std::string game_stars_folder = "Resources/Characters/Arena Stars";
    /// The name of the famous fighter or racer who is called so, in small or capital letters; empty if nobody is.
    std::string star_named(const std::string& name);
    /// The pictures of a star: the folder of her name in that of the game, or else in the one that config.xml names
    /// (folders.arena). Empty if there are none.
    std::string star_pictures(const std::string& name);
    /// The file of a picture of her: she fights, or a racer races; if her folder has no such one, a portrait. A girl without pictures of her
    /// own gets one of the usual ones, and a woman who is only a record gets none ("").
    std::string portrait(const league::sWoman& woman);
    /// Files and pictures of stars in other folders, which the game does not use as it has its own: "Xena (D:/Girls/Xena.girlsx)".
    std::vector<std::string> ignored_star_files();
    /// The star as her file "<name>.girlsx" of the game describes her; nullptr if there is none.
    std::shared_ptr<sGirl> star_from_file(const std::string& name);

    std::string short_wish(int wish);           ///< "Half", "A teacher"
    int wish_from(const char* id);              ///< "half"; NO_WISH for an unknown one
    int dislike_from(const char* id);

    class cTransfers {
    public:
        explicit cTransfers(league::cLeague& league) : m_League(league) {}
        void reset();
        void save(tinyxml2::XMLElement& league) const;
        void load(const tinyxml2::XMLElement& league);

        /// A woman who has no wishes yet gets hers: always the same for the same name.
        void give_wishes(league::sWoman& fighter) const;
        /// The same for all women of a game from before the transfers.
        void all_have_wishes();
        void all_racers_have_wishes(std::map<int, races::sRacer>& racers);

        /// A fighter by her ID, or a racer by hers with a minus; nullptr if she is gone.
        const league::sWoman* find(int id) const;
        /// What a girl is in the leagues. Who changes from one to the other is for a while in both: then the better of the two.
        const league::sWoman* find(const sGirl& girl) const;

        // ----- what she wants
        /// Whether the player fulfils the wish, with what he promises her if she is not his yet.
        bool fulfils(int wish, const league::sWoman& fighter, sPromise promise = {}) const;
        bool stands(const league::sWoman& fighter) const;     ///< false: there is something she can not stand
        std::string wish_text(int wish, const league::sWoman& fighter) const;     ///< "half of what she earns"
        std::string dislike_text(const league::sWoman& fighter) const;            ///< "torture"
        /// Whether the player knows her second wish and what she can not stand.
        bool knows(const league::sWoman& fighter) const;
        /// All that the player knows about it, and what she costs, for the screen.
        std::string text(const league::sWoman& fighter) const;

        // ----- a free woman
        int chance(const league::sWoman& fighter, sPromise promise = {}) const;   ///< percent
        /// The same as far as the player knows what she wants.
        int known_chance(const league::sWoman& fighter, sPromise promise = {}) const;
        int signing(const league::sWoman& fighter) const;     ///< the gold she asks for
        // ----- a slave of the town
        int price(const league::sWoman& fighter) const;
        // ----- both
        bool untouchable(const league::sWoman& fighter) const;
        /// Empty if the player can make her or her owner an offer now.
        std::string why_not(const league::sWoman& fighter) const;
        /// The free woman decides; she comes at once if she says yes.
        sAnswer offer(int id, sPromise promise = {});
        /// The player buys the slave.
        sAnswer buy(int id);
        /// A woman of the player's school moves into his arena, with a contract for `weeks` (Scholarship.h). Returns the name
        /// of the arena, or nothing as long as none of them has a free room.
        std::string graduate(const sArenaOpponent& woman, int age, int weeks);
        std::string why_not_scout(const league::sWoman& fighter) const;
        bool scout(int id);
        void found_out(int id);                                 ///< the same by a gang of the player, for nothing (ArenaWatch.h)

        // ----- the player's own women
        int again(const league::sWoman& fighter) const;       ///< the gold for the next contract
        /// Empty if he can offer this free woman of his a contract, which keeps her from the rivals.
        std::string why_no_contract(const league::sWoman& fighter) const;
        bool sign(int id);
        bool contracted(const sGirl& girl) const;               ///< no rival can take her
        std::string why_no_peace(const league::sWoman& fighter) const;
        /// She and her rival become friends.
        std::string make_peace(int id);
        /// What a buyer pays for this slave now, in percent of her price at the market.
        int sale_percent(const sGirl& girl) const;
        /// What a sale of all of these slaves brings, one after the other.
        std::vector<int> sale_prices(const std::vector<sGirl*>& girls) const;
        /// Before the player's slave goes to her buyer: she goes on fighting for somebody of the town.
        void sold(const sGirl& girl);
        /// Before a free girl leaves the player for good: a fighter goes on in the league on her own account.
        void parted(sGirl& girl);
        /// The player set her free: she stays with a contract, or she goes. Returns the sentence about it, or nothing.
        std::string freed(sGirl& girl);
        /// She has won her freedom (FreedomFight.h): how likely it is that she stays with the player, and what she does.
        int stay_chance(const sGirl& girl) const;
        std::string won_freedom(sGirl& girl, bool stays);
        bool loyal(const sGirl& girl) const;
        /// She stays no longer for his sake, because of what he does to her.
        void not_loyal(const sGirl& girl);
        /// The player has broken his word, and for how many weeks nobody forgets it.
        void broke_word();
        int mistrust() const;
        /// Contracts go on by themselves and a rival is outbid, as long as there is gold for it.
        bool Keeps = true;

        // ----- the girls of the rivals
        int league_percent(const sGirl& girl) const;            ///< of her price, by her league; 100 if she has none
        int least_worth(const sGirl& girl) const;               ///< WORTH of her league; 0 for none and in the qualification
        int court_points(const sGirl& girl) const;              ///< what her wishes add to a courtship
        std::string court_text(const sGirl& girl) const;        ///< the sentence about them; empty for no fighter

        // ----- the week
        void week(int week);
        void tortured(int week) { m_CrueltyWeek = week; }       ///< somebody in the player's dungeon
        void won_cup(league::sWoman& her, sGirl& girl, int week);     ///< a slave asks for her freedom
        void fought(league::sWoman& her, league::sWoman& other, bool won, int week);    ///< one of the player's women

    private:
        league::sWoman* get(int id) const;
        league::sWoman* get(const sGirl& girl) const;
        /// The others in the same leagues.
        std::vector<const league::sWoman*> all_like(const league::sWoman& woman) const;
        double strength(const league::sWoman& woman) const;
        int chance(const league::sWoman& woman, sPromise promise, bool all) const;      ///< without `all` as far as the player knows
        void tell(const std::string& text) const;
        std::shared_ptr<sGirl> make(const league::sWoman& fighter) const;
        cBuilding* home() const;                                  ///< an arena with a free room
        void hire(league::sWoman& fighter, std::shared_ptr<sGirl> girl, cBuilding& arena);
        /// She is only a record again and has another owner; empty for a free woman.
        void becomes_record(league::sWoman& fighter, const sGirl& girl, const std::string& owner);
        void go(league::sWoman& fighter, sGirl& girl);        ///< a free woman leaves the player
        void contract_week(league::sWoman& fighter, sGirl& girl, int week);
        void slave_week(league::sWoman& fighter, sGirl& girl, int week);
        void lure_week(int week);

        league::cLeague& m_League;
        int m_OfferWeek = -1, m_NewWeek = -1, m_SaleWeek = -1;
        int m_WoundWeek = -1, m_CrueltyWeek = -1, m_RobberyWeek = -1, m_BrokenWeek = -1;
        int m_Lured = 0;                                        ///< the ID of the woman to whom a rival made an offer
        std::string m_LuredBy;
        int m_LureWeek = -1;
        bool m_AllHaveWishes = false;
        struct sPriced { bool Races = false; std::string Name; int Skills = -1, Experience = -1, Price = 0; };
        mutable sPriced m_Priced;                               ///< the last one for whom the player asked: it takes a while
    };
}

#endif // WM_TRANSFERS_H
