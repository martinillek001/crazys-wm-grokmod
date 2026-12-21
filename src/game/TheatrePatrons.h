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

#ifndef WM_THEATRE_PATRONS_H
#define WM_THEATRE_PATRONS_H

#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "Constants.h"
#include "Theatre.h"

namespace tinyxml2 { class XMLElement; }

/**
 * Stage 4b: the patrons of the theatre (the study of the theatre, "Mecenáši umění"). They are not the patrons of the
 * brothels (Patrons.h), who pay for a girl: a patron of the theatre pays the theatre for plays he likes.
 *
 * Each has a genre he loves, the most he will sit through (an intensity), a type of actress he likes and one he cannot
 * stand (the types the traits give a girl, `sGirl::m_FetishTypes`), the grade he expects of the cast and a budget.
 * Each week a play is performed he rates it: his genre +15, a genre beyond what he sits through -50; +10 for each grade
 * of the cast above what he expects, -15 for each below; +40 times the share of the roles his type plays and -30 times
 * the share of the type he cannot stand (the lead counts twice); and up to 25 either way, as the evening went. His
 * attitude (-100 to 100, 20 at the start) moves by a fifth of it. From attitude 20 he gives the theatre
 * budget x attitude / 100 a week; below -20 he leaves; a content patron (50) speaks well of the theatre at court.
 * A week the theatre stays dark costs 5 attitude.
 *
 * A new patron comes as an offer (an event with a choice) at most once in 4 weeks, when the theatre has fame 30 and
 * fewer than five patrons, after a week the play was performed. A patron at attitude 60 or more may invite his
 * protégée, the actress of his type with the best role, to a private evening (also an event with a choice).
 *
 * The audience gives the lead and the actresses with fame above 30 gifts of a few percent of the takings; the theatre
 * keeps half.
 */
namespace theatre {
namespace patrons {
    struct sPatron {
        std::string Name;                   ///< "Baron Evander Sallow"
        std::string Description;            ///< "a baron who weeps at love stories"
        bool Female = false;
        EGenre Genre = EGenre::FARCE;       ///< the genre he loves
        int MaxIntensity = 1;               ///< the most he sits through
        Fetishs Likes = FETISH_TRYANYTHING; ///< the type of actress he likes
        Fetishs Dislikes = FETISH_TRYANYTHING;
        int Grade = 3;                      ///< the grade he expects of the cast: 3 C, 4 B, 5 A
        int Budget = 0;                     ///< gold a week at attitude 100
        std::string Intro;                  ///< the words of his offer
    };
    /// The patrons of the game, from Resources/Data/TheatrePatrons.xml (loaded on first use).
    const std::vector<sPatron>& all();
    /// Reads the patrons from a <TheatrePatrons> element (for the data file and the tests).
    std::vector<sPatron> load(const tinyxml2::XMLElement& root);
    /// The patron of this name in `all()`, or -1.
    int index_of(const std::string& name);

    // --- the numbers ---------------------------------------------------------------------------------------------
    constexpr int MAX_PATRONS = 5;
    constexpr int OFFER_FAME = 30;          ///< the fame of the theatre a patron needs to hear of it
    constexpr int OFFER_EVERY_WEEKS = 4;
    constexpr int OFFER_CHANCE = 40;        ///< in a week an offer may come (one in about six weeks)
    constexpr int REFUSED_WEEKS = 26;       ///< a refused patron stays away this long
    constexpr int START_ATTITUDE = 20;
    constexpr int MIN_ATTITUDE = -100;
    constexpr int MAX_ATTITUDE = 100;
    constexpr int GIFT_FROM = 20;
    constexpr int LEAVES_BELOW = -20;
    constexpr int CONTENT_FROM = 50;
    constexpr int CONTENT_NOBILITY = 1;     ///< a week, each content patron
    constexpr int DARK_WEEK = -5;
    // the rating of a week
    constexpr int FAVOURITE_GENRE = 15;
    constexpr int BEYOND_LIMIT = -50;
    constexpr int GRADE_ABOVE = 10;
    constexpr int GRADE_BELOW = -15;
    constexpr int LIKED_CAST = 40;
    constexpr int DISLIKED_CAST = -30;
    constexpr int MOOD = 25;                ///< the evening adds -MOOD to MOOD
    /// A play he has seen too often: up to -STALE_PLAY, growing as the town loses interest in it (the decay of its
    /// genre), so that a run of half a year costs a farce or a romance -29 and the other genres -16.
    constexpr int STALE_PLAY = 40;
    constexpr int ATTITUDE_DIVISOR = 5;
    // the private evening with his protégée
    constexpr int EVENING_FROM = 60;
    constexpr int EVENING_EVERY_WEEKS = 8;  ///< each patron
    constexpr int EVENING_CHANCE = 30;      ///< in a week, for a patron who may ask
    constexpr int EVENING_GIFT_WEEKS = 1;   ///< the gift: this many weeks of his full budget
    constexpr int EVENING_THANKS = 5;       ///< attitude, when she spent the evening with him
    constexpr int EVENING_REFUSED = -15;    ///< attitude, when the player or she said no
    constexpr int EVENING_FAME = 2;         ///< her fame
    constexpr int EVENING_HAPPINESS = 3;    ///< hers, after a pleasant evening (level 0 or 1)
    // the gifts of the audience
    constexpr double LEAD_GIFT = 0.04;      ///< of the takings, plus her fame / 2500
    constexpr double STAR_GIFT = 0.01;      ///< each other actress with fame above STAR_FAME, plus her fame / 5000
    constexpr int STAR_FAME = 30;
    constexpr double MAX_GIFTS = 0.10;      ///< all gifts together
    constexpr double THEATRE_SHARE = 0.5;

    // --- the rules -----------------------------------------------------------------------------------------------
    /// What the genre of the play is to him: his genre +15, one he sits through 0, one beyond his limit -50.
    int genre_points(const sPatron& patron, EGenre genre);
    /// What the grade of the cast is to him: +10 for each grade above what he expects, -15 for each below.
    int grade_points(const sPatron& patron, int grade);
    /// The share of the roles that actresses of this type play, the lead counted twice; `cast` holds the types of the
    /// actress of each role, the lead first (an empty set for a role nobody played).
    double type_share(const std::vector<std::set<Fetishs>>& cast, Fetishs type);
    /// What a play of this genre that ran `weeks` weeks before this one costs him: -STALE_PLAY x the interest the
    /// town lost in it, 0 in the week of the premiere.
    int stale_points(EGenre genre, int weeks);
    /// His rating of a week of the play; `mood` is -MOOD to MOOD, `weeks` the weeks the play ran before this one.
    int rate(const sPatron& patron, EGenre genre, int grade, const std::vector<std::set<Fetishs>>& cast, int mood,
             int weeks = 0);
    /// The attitude after a rating.
    int next_attitude(int attitude, int rating);
    /// What he gives the theatre a week at this attitude: budget x attitude / 100 from attitude 20, else nothing.
    int weekly_gift(const sPatron& patron, int attitude);
    /// The willingness level of the private evening he asks for: dinner (1) for a patron of the clean genres, a dance
    /// in his house (3), or the night (4), as far as he goes.
    int evening_level(const sPatron& patron);
    /// "dinner and a quiet evening at his house", ...
    const char* evening_text(const sPatron& patron);
    /// The gift of the audience to an actress: the lead gets LEAD_GIFT and her fame / 2500 of the takings, another
    /// actress with fame above STAR_FAME gets STAR_GIFT and her fame / 5000, any other nothing.
    double audience_share(bool lead, int fame);

    /// "Elegant", "Cute", "Big Boobs": the type for the player.
    const char* type_name(Fetishs type);
    /// The types of an actress that a patron of the theatre can care about, for the player: "Elegant, Tall".
    std::string types_text(const std::set<Fetishs>& types);
    /// "delighted", "pleased", "content", "doubtful", "displeased"
    const char* mood_text(int attitude);
    /// "loves Enchanted Romance and elegant actresses, cannot stand freaky ones, expects grade B"
    std::string taste_text(const sPatron& patron);

    // --- the patrons of one theatre ------------------------------------------------------------------------------
    struct sMember {
        int Patron = -1;                    ///< index in `all()`
        int Attitude = START_ATTITUDE;
        int Since = 0;                      ///< the week he came
        int LastRating = 0;
        int LastGift = 0;
        int LastEvening = -1000;            ///< the week he last asked for an evening
    };

    enum class EQuestion : int { NONE = 0, OFFER, EVENING };

    struct sQuestion {
        EQuestion Kind = EQuestion::NONE;
        int Patron = -1;
        std::uint64_t Girl = 0;             ///< the protégée, for an evening
    };

    class cBoard {
    public:
        const std::vector<sMember>& members() const { return m_Members; }
        sMember* member(int patron);
        bool is_member(int patron) const;
        /// The patron joins (the player accepted his offer).
        void join(int patron, int week);
        /// The patron leaves.
        void leave(int patron);
        /// The player turned him away: he stays away for REFUSED_WEEKS.
        void refuse(int patron, int week);
        int refused_until(int patron) const;
        /// Whether a new patron may make an offer this week.
        bool may_offer(int fame, int week) const;
        /// The patron who comes to a theatre that plays this genre: one who is neither a member nor turned away and
        /// sits through the genre; those who love it are three times as likely. -1 for nobody. Uses `roll` (0 to
        /// 999) to pick.
        int candidate(EGenre genre, int week, int roll) const;
        /// The patrons who could still come to a theatre that plays this genre (as `candidate` picks them); with
        /// `loving`, only those whose genre it is.
        int could_come(EGenre genre, int week, bool loving) const;
        int last_offer() const { return m_LastOffer; }
        void last_offer(int week) { m_LastOffer = week; }

        const sQuestion& question() const { return m_Question; }
        void ask(const sQuestion& question) { m_Question = question; }
        void clear_question() { m_Question = {}; }

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

    private:
        /// Neither a member nor turned away, and sits through the genre.
        bool may_come(int patron, EGenre genre, int week) const;

        std::vector<sMember> m_Members;
        std::vector<std::pair<int, int>> m_Refused;     ///< patron, the week from which he comes again
        int m_LastOffer = -1000;
        sQuestion m_Question;
    };

    // --- for the scripts (TheatrePatrons.lua): the question of a theatre of the player -----------------------------
    std::string script_question_text();
    std::string script_yes_text();
    std::string script_no_text();
    std::string script_answer(bool yes);
}
}

#endif //WM_THEATRE_PATRONS_H
