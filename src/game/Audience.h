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


#ifndef WM_AUDIENCE_H
#define WM_AUDIENCE_H

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Constants.h"
#include "Districts.h"
#include "Factions.h"
#include "Prison.h"

class cRival;
class sGirl;
namespace tinyxml2 { class XMLElement; }

/*!
 * The audiences (stage 2 of the changes to the player's house, December 2026).
 *
 * Who wants to talk to the player comes to his house at the end of a week and waits there; no window opens. The office
 * lists the guests, and the player receives them when he likes, until he ends the next week. Then those he did not
 * receive leave.
 *
 * The visitors the game had before come here too: the councillor, the mayor's secretary, the lord with a complaint and
 * the priest (TownEvents.h), the customer in debt (CustomerDebts.h), the woman who asks for work (Applicants.h) and the
 * woman in debt to the casino (Moneylender.h). What they want and what comes of it is as it was; one the player does not
 * receive counts as refused.
 *
 * In a week in which nobody else came, one of four new guests may: a woman who seeks protection, a runaway slave, a lord
 * with a commission for the player's school or the envoy of a rival. Not receiving them has no consequences. And after an
 * excellent feast the nobility may send a slave as a gift.
 *
 * The companion of the house (the best hostess) sits with the player: her word makes every change of favour, every
 * chance and every sum a little better. The scribe finds out beforehand what each answer would bring.
 */
namespace audience {
    enum class EGuest : int { TOWN = 0, DEBTOR, APPLICANT, CASINO, SHELTER, RUNAWAY, COMMISSION, ENVOY, GIFT };
    constexpr int GUESTS = 9;
    /// "town", "debtor", ... (for the save)
    const char* key(EGuest kind);

    // --- when a new guest comes ---
    constexpr int NEW_CHANCE = 50;          ///< percent, in a week in which nobody else came
    constexpr int NEW_PAUSE = 2;            ///< weeks after the last new guest
    constexpr int NEW_REPEAT = 8;           ///< weeks after the last one of the same kind
    constexpr int GIRL_PAUSE = 6;           ///< weeks after a girl came to the player through his house

    // --- the companion and the scribe ---
    constexpr int WORD_PERCENT = 5;         ///< a point of the companion's word: of a chance, and of a sum
    /// The favour of a faction after her word: a point more for each of hers; a loss never becomes a gain.
    int with_word(int points, int word);

    // --- a woman who seeks protection ---
    constexpr int SHELTER_MIN_DEBT = 100;
    constexpr int SHELTER_MAX_DEBT = 450;
    constexpr int SHELTER_FROM_RIVAL = 33;  ///< percent: she ran away from a rival, if one has a girl for it
    constexpr int SHELTER_CAME = 15;        ///< of the chance that she takes the offer: she came by herself
    constexpr int TEMPLE_GOLD = 50;
    constexpr int TEMPLE_CHURCH = 2;

    // --- a runaway slave ---
    constexpr int HIDING_WEEKS = 26;        ///< then her owner gives up
    constexpr int HIDING_SUSPICION = 2;     ///< a week in the player's house or dungeon
    constexpr int HIDING_SUSPICION_WORK = 4;///< a week in another building, where the customers see her
    constexpr int FOUND_CHANCE = 2;         ///< percent a week, in the house or the dungeon
    constexpr int FOUND_CHANCE_WORK = 5;
    constexpr int FOUND_CHANCE_CHAPEL = 1;  ///< in a house with a chapel, where she raises no suspicion either
    constexpr int HIDING_DISPOSITION = 2;   ///< hiding her; sending her back costs as much
    constexpr int REWARD_PERCENT = 10;      ///< of her price, what her owner pays for her
    constexpr int REWARD_MIN = 100;
    constexpr int REWARD_MAX = 500;
    constexpr int RUNAWAY_GUARD = 2;        ///< handing her to the guard

    // --- a lord's commission ---
    constexpr int COMMISSION_WEEKS = 8;
    /// What the lord pays for the maid's manners (the average of her refinement and her charisma) at the end.
    struct sPay {
        int Manners;                        ///< from this value on
        int Gold;
        int Nobility;
    };
    /// Eight weeks of the service course bring her to about 50 with a hired tutor or a good teacher, and to about 35 with
    /// a poor one; other work teaches her next to nothing.
    constexpr sPay PAY[] = {{0, 0, -3}, {35, 800, 3}, {45, 1400, 5}, {55, 2000, 8}};
    constexpr int COMMISSION_LOST = -10;    ///< she is not with the player any more
    int manners(const sGirl& girl);
    const sPay& pay_for(int manners);

    // --- the envoy of a rival ---
    constexpr int MORE_CHANCE = 45;         ///< percent that he gives more
    constexpr int MORE_LOSING = 20;         ///< his master is losing the war
    constexpr int MORE_CAUTIOUS = 15;
    constexpr int MORE_VENGEFUL = -15;
    constexpr int MORE_REFUSED = -2;        ///< the rival's attitude, when he does not
    constexpr int THROWN_OUT = -5;
    constexpr int TRUCE_THANKS = 3;
    constexpr int LOAN_MIN = 500;
    constexpr int LOAN_MAX = 3000;
    constexpr int LOAN_WEEKS = 10;
    constexpr int LOAN_PERCENT = 20;
    constexpr int LOAN_PERCENT_MORE = 50;
    constexpr int LOAN_THANKS = 8;
    constexpr int LOAN_THANKS_MORE = 3;

    // --- a letter from the study ---
    constexpr int LETTER_PAUSE = 4;         ///< weeks between two letters
    /// Whom the player can write to.
    constexpr EGuest LETTERS[] = {EGuest::SHELTER, EGuest::COMMISSION, EGuest::ENVOY};
    /// "the temple, for a woman who seeks protection", ...
    const char* addressee(EGuest kind);

    // --- a gift of the nobility ---
    constexpr int GIFT_GRADE = 5;           ///< a feast of grade A or better
    constexpr int GIFT_CHANCE = 25;         ///< percent

    /// Somebody who waits to talk to the player.
    struct sGuest {
        EGuest Kind = EGuest::TOWN;
        int Id = 0;                         ///< a number of its own, for the screens
        std::shared_ptr<sGirl> Girl;        ///< she waits in the house: nobody else has her
        std::uint64_t RivalGirl = 0;        ///< a free girl of a rival who ran away; until the answer she is still the rival's
        std::string Name;                   ///< the owner of the slave, the lord, or the rival
        int Gold = 0;                       ///< her debt, the reward, the loan, or what the envoy might add
        bool Truce = false;                 ///< the envoy asks for a truce, not for a loan
        districts::EDistrict Home = districts::EDistrict::ROSE_STREET;
    };

    /// What the player can answer to one of the new guests.
    enum class EAnswer { PAY, TEMPLE, HIDE, SEND_BACK, GUARD, TAKE, TRUCE, LEND, MORE, REFUSE, WAIT };
    struct sOption {
        EAnswer Answer;
        std::string Label;
    };

    /// The maid of a lord, who learns manners in the player's school.
    struct sWard {
        std::uint64_t Girl = 0;             ///< 0 without a commission
        std::string Lord;
        int WeeksLeft = 0;
    };

    struct sLoan {
        std::string Rival;
        int Due = 0;                        ///< what it still owes
        int WeeksLeft = 0;                  ///< from 0 on it pays what it can each week
    };

    class cAudiences {
    public:
        void reset();
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        // --- the guests ---
        /// Somebody comes and waits.
        sGuest& comes(EGuest kind, std::shared_ptr<sGirl> girl = nullptr);
        /// Who waits now. One whose matter has settled itself leaves (the slave the priest asks for was sold, ...).
        const std::vector<sGuest>& waiting();
        /// For the office: "Ivy asks for your protection", "A creditor wants 200 gold from her".
        static std::string title(const sGuest& guest);
        static std::string matter(const sGuest& guest);
        /// The girl it is about, for her picture; nullptr if there is none.
        static const sGirl* girl_of(const sGuest& guest);

        /// The player receives the guest: his script runs. False if there is no such guest, or another one is here.
        bool receive(int id);
        /// Without a window, the player receives everyone who waits.
        void receive_all();
        /// The guest who is with the player now, or nullptr.
        const sGuest* present() const { return m_Present ? &*m_Present : nullptr; }
        /// The player wants to think about it: the guest goes on waiting.
        void think_about_it() { m_Thinks = true; }
        /// The guest has left the room (his script is over).
        void over();

        // --- the companion and the scribe, while a guest is present ---
        int word(bool nobility = false) const;
        int favour(factions::EFaction faction, int points) const;
        int cheaper(int gold) const;
        int dearer(int gold) const;
        bool scribe_knows() const;
        /// " (+5 with the church)", if the scribe has found out; otherwise empty.
        std::string effect(factions::EFaction faction, int points) const;
        /// What the scribe has found out about the guest, as a paragraph of its own; empty without her.
        std::string note() const;

        // --- the new guests (Audience.lua) ---
        std::string text() const;
        std::vector<sOption> options() const;
        /// The player's answer. Returns what happens.
        std::string answer(EAnswer answer);

        /// Whether a guest of this kind could come now.
        bool fits(EGuest kind);
        /// One of this kind comes now (the end of the week, or the tests). False if he does not fit.
        bool invite(EGuest kind);
        /// The nobility was at a feast of this grade: it may send a gift, and after a grand one it is twice as likely to.
        void after_feast(int grade, bool grand = false);

        // --- the letters from the study (Residence.h) ---
        /// Why the player cannot write to somebody of this kind now, in a few words; empty if he can.
        std::string why_no_letter(EGuest kind);
        /// He writes, and the guest comes at the end of the week. False if he cannot.
        bool write_letter(EGuest kind);
        /// Whom he wrote to this week.
        std::optional<EGuest> letter() const { return m_Letter; }
        /// The chance that a woman who seeks protection takes the player's offer.
        prison::sChance shelter_chance(const sGuest& guest) const;
        /// The chance that the envoy gives more.
        int more_chance(const sGuest& guest) const;

        // --- the week ---
        /// The player ends the week: who still waits leaves.
        void close();
        /// The player lost the building at this index in his list: a guest who came because of it leaves.
        void building_sold(int index);
        /// The end of the week, after everyone else had his chance to come: the lord's maid, the hidden slaves, the
        /// loans, a new guest, and the news of who waits.
        void week_end();

        // --- what they leave behind ---
        const sWard& ward() const { return m_Ward; }
        const std::vector<sLoan>& loans() const { return m_Loans; }
        int girl_week() const { return m_GirlWeek; }

    private:
        bool ask();
        bool still_here(const sGuest& guest) const;
        void leaves(sGuest& guest, std::vector<std::string>& told);
        void girl_came();
        std::string shelter(bool temple);
        std::string runaway(EAnswer answer);
        std::string envoy(EAnswer answer);
        void letter_week();
        void ward_week();
        void hiding_week();
        void loans_week();

        std::vector<sGuest> m_Waiting;
        std::optional<sGuest> m_Present;
        bool m_Thinks = false;
        int m_NextId = 1;
        int m_LastWeek[GUESTS] = {-1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000};
        int m_GirlWeek = -1000;             ///< the last week a girl came to the player through his house
        sWard m_Ward;
        std::vector<sLoan> m_Loans;
        std::optional<EGuest> m_Letter;     ///< the answer comes at the end of the week
        int m_LetterWeek = -1000;           ///< when the player last wrote one
    };

    /// Whether she is the maid of a lord, who only learns here.
    bool is_ward(const sGirl& girl);
    /// Why the maid of a lord does not do this work; empty for anybody else.
    std::string why_not(const sGirl& girl, JOBS job, EActivity activity);
}

#endif //WM_AUDIENCE_H
