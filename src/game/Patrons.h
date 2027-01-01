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

#ifndef WM_PATRONS_H
#define WM_PATRONS_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Constants.h"

class sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 3b: the noble patrons. A patron is a named noble who takes one girl of a townhouse or a salon for himself and
 * pays a steady sum for her each week. He spends 2 to 3 evenings a week with her, each of one of seven kinds (company,
 * art, a show at court, sport, a striptease, an evening in public, the bed) as his taste says; every patron wants the
 * bed, some often, some rarely. Each evening is graded like a job; the grades move his satisfaction, and the
 * satisfaction his pay and the standing with the nobility. Some patrons like it rough in bed (a taste like a fetish:
 * it costs her a little health and he pays a little more), most have a fetish: they give her an outfit the game knows
 * and want her in it at some evenings. Each evening shows her picture
 * of its kind (the fetish's, where it has one). The 15 patrons are in Resources/Data/Patrons.xml.
 *
 * An offer comes as an event with a choice, at most once in 4 weeks; the nobility's standing says how many patrons the
 * player may have. The patron leaves when the player takes the girl from him, when she falls below grade C, when his
 * satisfaction falls below 20, or with a scandal (she is sold, given away or put in the dungeon).
 */
namespace patrons {
    enum class EEvening : int { COMPANY = 0, ART, SHOW, SPORT, STRIP, PUBLIC, BED };
    constexpr int NUM_EVENINGS = 7;
    constexpr EEvening ALL_EVENINGS[NUM_EVENINGS] = {EEvening::COMPANY, EEvening::ART, EEvening::SHOW, EEvening::SPORT,
                                                     EEvening::STRIP, EEvening::PUBLIC, EEvening::BED};
    /// "company", "art", "show", "sport", "strip", "public", "bed": the keys of the data and of the texts
    const char* evening_key(EEvening evening);
    /// "company", "music and dance", "a show at court", "sport", "a striptease", "an evening in public", "the bed"
    const char* evening_text(EEvening evening);
    EEvening evening_id(const std::string& key);

    enum class EFetish : int { NONE = 0, MAID, PEASANT, LADY, DANCER, LEATHER, LACE, EXPOSURE, FEET };
    /// "maid", "peasant", ...: the keys of the data
    const char* fetish_key(EFetish fetish);
    EFetish fetish_id(const std::string& key);
    /// What he wants, for the offer: "likes his girl dressed as a maid", ...
    const char* fetish_text(EFetish fetish);
    /// The outfit he gives her when the contract begins, an item of the game; nullptr for the feet.
    const char* fetish_item(EFetish fetish);
    /// Whether the fetish plays a part in this kind of evening.
    bool fetish_applies(EFetish fetish, EEvening evening);

    struct sPatron {
        std::string Name;                           ///< "Baron Aldric Venmoor"
        std::string Description;                    ///< "a lover of music"
        bool Female = false;
        std::array<int, NUM_EVENINGS> Weights{};    ///< how often each kind of evening, in percent
        std::vector<SKILLS> BedSkills;              ///< what he asks for in bed
        EFetish Fetish = EFetish::NONE;
        int Rough = 0;                              ///< how rough he likes the bed, 0 to 3
        std::vector<int> Fighters;                  ///< the styles he likes to watch in the arena (gladiators::EStyle)
        std::vector<int> Drivers;                   ///< the ways of driving he likes in the races (races::EWay)
        int Budget = 0;                             ///< gold a week for a girl of grade A at satisfaction 50
        std::string Intro;                          ///< the first words of his offer
    };
    /// The patrons of the game, from Resources/Data/Patrons.xml (loaded on first use).
    const std::vector<sPatron>& all();
    /// Reads the patrons from a <Patrons> element (for the data file and the tests).
    std::vector<sPatron> load(const tinyxml2::XMLElement& root);

    // --- the numbers ---------------------------------------------------------------------------------------------
    constexpr int START_SATISFACTION = 50;
    constexpr int CONTENT_FROM = 50;            ///< the nobility gains from a patron this satisfied
    constexpr int LEAVES_BELOW = 20;            ///< a patron this unhappy leaves
    constexpr int MIN_GRADE = 3;                ///< below grade C at her job he loses interest
    constexpr int OFFER_GRADE = 4;              ///< an offer needs the expected grade B for his evenings
    constexpr int OFFER_EVERY_WEEKS = 4;
    constexpr int OFFER_CHANCE = 50;            ///< in a week an offer may come
    constexpr int REFUSED_WEEKS = 26;           ///< a refused patron stays away this long
    constexpr int LOW_BED = 20;                 ///< a patron who wants the bed this rarely also comes to an escort
    constexpr int DEMAND_CHANCE = 10;           ///< each patron, each week
    constexpr int BUYOUT_AFTER_WEEKS = 8;       ///< he offers to buy her out only after this long
    constexpr int BUYOUT_WEEKS = 20;            ///< he offers this many weeks of his pay
    constexpr int BUYOUT_LOVE = 50;             ///< a free girl who loves the player this much stays
    // the nobility and the city hall
    constexpr int CONTENT_NOBILITY = 2;         ///< a week, each content patron
    constexpr int CITY_HALL_PER_PATRON = 1;     ///< a week, each patron
    constexpr int LEFT_NOBILITY = -5;           ///< he left unhappy, or the player took her from him
    constexpr int SCANDAL_NOBILITY = -20;
    constexpr int SCANDAL_CITY_HALL = -10;
    constexpr int BUYOUT_NOBILITY = 5;
    constexpr int BALL_NOBILITY = 3;
    constexpr int BALL_FAUX_PAS = -5;
    constexpr int SHOW_NOBILITY = 1;            ///< a show at court she does well at
    constexpr int SHOW_FAUX_PAS = -2;           ///< ... and one she spoils
    constexpr int FAUX_PAS_REFINEMENT = 40;     ///< below this refinement a show at court may go wrong
    constexpr int PUBLIC_CHURCH = -1;           ///< each evening in public offends the church
    constexpr int ROOM_SATISFACTION = 10;       ///< he got her a better room
    constexpr int FEAST_SATISFACTION = 5;       ///< a good feast in your house pleases your patrons, a bad one annoys them
    constexpr int FETISH_SATISFACTION = 5;      ///< an evening she spends in his fetish
    constexpr int REFUSED_DEMAND = -15;
    constexpr int SPORT_INJURY_CHANCE = 5;
    constexpr int ROUGH_CHANCE[4] = {0, 25, 50, 75};    ///< percent of his nights in bed he wants it rough
    constexpr int ROUGH_PAY[4] = {0, 5, 10, 15};        ///< percent more he pays for his taste
    constexpr int ROUGH_HEALTH[4] = {0, 2, 3, 5};       ///< the bruises of a rough night
    constexpr int ROUGH_THRESHOLD = 10;                 ///< a rough night asks this much more of her willingness
    constexpr int MODEST_DIGNITY = 50;          ///< a girl this proud minds a fetish
    constexpr int UNWELL_HEALTH = 30;           ///< below this health she spends no evenings with him
    constexpr int ABSENT_SATISFACTION = -5;     ///< a week he does not see her (unwell, or resting)
    constexpr int FETISH_HAPPINESS = 2;         ///< what a fetish evening does to a modest (-) or a shameless (+) girl
    constexpr int SPORT_INJURY_HEALTH = 10;

    /// How many patrons the nobility allows: an ally 3, favourable 2, neutral 1, else none.
    int max_patrons(int nobility);
    /// What an evening of this grade does to his satisfaction: A and better +10, B +5, C 0, D -5, E and F -10.
    int grade_points(int grade);
    /// What he pays for her grade: A and better in full, a quarter less for each grade below, nothing below D.
    double grade_pay_factor(int grade);
    /// His weekly pay: his budget, times `grade_pay_factor`, times 75% to 125% by his satisfaction, plus his taste for
    /// it rough (`ROUGH_PAY`).
    int weekly_pay(const sPatron& patron, int grade, int satisfaction);
    /// The demand of a kind of evening on her willingness (level 1 company to level 4 the bed).
    int evening_level(EEvening evening);
    /// "mostly company and music, now and then the bed", from his weights.
    std::string taste_text(const sPatron& patron);
    /// "delighted", "satisfied", "restless" or "unhappy"
    const char* mood_text(int satisfaction);
    /// "In bed he likes it rough." for his taste; empty for a gentle patron.
    std::string rough_text(const sPatron& patron);

    /// The performance of a girl at one kind of evening, as the patron's job sees it (the job's data). Without the
    /// job (a test without the game), 0.
    double evening_performance(const sGirl& girl, EEvening evening, bool estimate);
    /// The performance a patron expects of her: the weighted average of his evenings.
    double expected_performance(const sGirl& girl, const sPatron& patron);
    /// Whether she would do what he asks: the bed (or only company, for a patron who rarely wants the bed).
    bool willing_for(const sGirl& girl, const sPatron& patron);

    /// What the patron's job needs from the patrons: the evenings' performance.
    class IEvenings {
    public:
        virtual ~IEvenings() = default;
        /// `bed_skill` (0 to 100) is the skill of the act he asks for in bed; -1 for the other evenings.
        virtual double evening_performance(const sGirl& girl, EEvening evening, bool estimate, int bed_skill) const = 0;
    };

    struct sContract {
        int Patron = -1;                ///< index in `all()`
        std::uint64_t Girl = 0;
        int Since = 0;                  ///< the week it began
        int Satisfaction = START_SATISFACTION;
        int LastPay = 0;                ///< what he paid last week
    };

    enum class EPending : int { NONE = 0, OFFER, BALL, ROOM, BUYOUT };

    struct sPending {
        EPending Kind = EPending::NONE;
        int Patron = -1;
        std::uint64_t Girl = 0;
        int Gold = 0;                   ///< the buyout
    };

    class cPatrons {
    public:
        void reset();

        const std::vector<sContract>& contracts() const { return m_Contracts; }
        sContract* contract_of(std::uint64_t girl);
        const sContract* contract_of(std::uint64_t girl) const;
        bool engaged(int patron) const;
        /// A patron in `all()`, or nullptr.
        static const sPatron* patron(int index);

        /// The end of the week: the contracts are checked, the patrons move the nobility and the city hall, and a
        /// demand or an offer may come (as an event of the girl).
        void week_update();

        /// The patron who would take her now, or -1: the best fit among those who are free, if she is good enough.
        int best_patron_for(const sGirl& girl) const;
        /// Whether she could have a patron now: in a townhouse or a salon of the player, without a patron.
        static bool may_have_patron(const sGirl& girl);
        /// Makes the offer: the patron wants her (the event asks the player).
        void offer(sGirl& girl, int patron);
        /// You gave a feast of this grade in your house (see Feasts.h): your patrons were among the guests, and after a
        /// good one a new patron need not wait the usual weeks with his offer.
        void feast(int grade);
        /// A new patron need not wait the usual weeks with his offer.
        void offer_soon();
        /// Her patron asks for something (a ball, a better room, to buy her out); the event asks the player.
        void demand(sGirl& girl, EPending kind);
        /// The words of the pending offer or demand, and the two choices.
        const sPending& pending() const { return m_Pending; }
        std::string pending_text() const;
        std::string yes_text() const;
        std::string no_text() const;
        /// The player's answer to the pending offer or demand; returns what happens, for the player.
        std::string answer(bool yes);

        /// The job reports the week of evenings: the new satisfaction and the pay.
        void record_week(std::uint64_t girl, int satisfaction, int pay);
        /// Ends a contract (the patron leaves), without any change of standing; a girl still on his job rests.
        void end(std::uint64_t girl);

        /// "Baron Aldric Venmoor, satisfied (65), 640 gold a week" for the girl's details; empty without a patron.
        std::string describe(std::uint64_t girl) const;

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        /// The week an offer last came (for the tests).
        int last_offer() const { return m_LastOffer; }
        void last_offer(int week) { m_LastOffer = week; }
        int refused_until(int patron) const;

    private:
        void check_contracts();
        void maybe_demand();
        void maybe_offer();
        void trigger(sGirl& girl);

        std::vector<sContract> m_Contracts;
        std::vector<int> m_RefusedUntil;    ///< by patron: the week from which he comes again
        int m_LastOffer = -1000;
        sPending m_Pending;
    };
}

#endif //WM_PATRONS_H
