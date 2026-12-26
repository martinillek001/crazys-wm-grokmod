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

#ifndef WM_PRISON_H
#define WM_PRISON_H

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "Districts.h"

class sGang;
class sGirl;
class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * The town prison. The guard locks people up every week, for a time; when it is over, everyone goes back to where they
 * belong. The player can
 *   - pay the fine of a free woman who agrees to work it off with him (`make_offer`),
 *   - buy a slave nobody owns, or one the court sentenced to slavery (`buy_slave`); she comes cheaper than at the
 *     market and sells for less, so that buying and selling again never earns anything,
 *   - pay the release of his own girls and of the men of his gangs, who otherwise sit out their time.
 * A slave who has an owner is not for sale. The guard's standing changes the fines, not the price of a slave.
 *
 * The girls themselves are in `g_Game->GetPrison()`; `cPrison` keeps what the town knows about each of them, by ID.
 * Nothing here depends on the user interface. Messages for the player are shown with `g_Game->push_message`.
 */
namespace prison {
    /// Nobody new comes from the town when so many girls sit here. The player's people always find room.
    constexpr int CELLS = 12;

    /// How busy the guard is. Each week, the mood is drawn anew with a chance of MOOD_CHANGE percent.
    enum class EMood : int { CALM = 0, NORMAL = 1, CRACKDOWN = 2 };
    constexpr int MOOD_CHANGE = 35;
    constexpr int MOOD_CALM = 35;
    constexpr int MOOD_NORMAL = 45;         // the rest is a crackdown

    enum class EOffence : int {
        DEBT, THEFT, PROSTITUTION, BRAWL,   // free women
        HELD_SLAVE, RUNAWAY, CONDEMNED,     // slaves
        DRUGS, COURT, NO_PAPERS             // the player's girls, and the slaves without papers the court took from him
    };
    constexpr int OFFENCES = 10;
    struct sOffence {
        const char* Key;        ///< in saves
        const char* Name;       ///< for the list
        int Share;              ///< percent of the town's new prisoners
        int Weeks;
        int Fine;               ///< 0 for the slaves
        int Agrees;             ///< what it adds to the chance that she takes the player's offer
    };
    const sOffence& data(EOffence offence);

    /// Who she was with before. (The rivals' people are for the next stage.)
    enum class EOrigin : int { TOWN, PLAYER };

    /// What the town knows about a girl in prison.
    struct sRecord {
        EOffence Offence = EOffence::THEFT;
        EOrigin Origin = EOrigin::TOWN;
        std::string Owner;                  ///< of a slave from the town, "a merchant"; empty if nobody owns her
        int WeeksLeft = 4;
        districts::EDistrict Home = districts::EDistrict::ROSE_STREET;
        std::string Lot;                    ///< the player's building she was taken from
        int Refusals = 0;
        int LastRefusal = -1;               ///< the week of the last one
        bool players() const { return Origin == EOrigin::PLAYER; }
    };

    /// Men of a gang of the player.
    struct sGangMen {
        std::string Gang;
        int Men = 0;
        int WeeksLeft = 0;
    };

    /// The player's own people.
    constexpr int PLAYER_WEEKS = 4;
    constexpr int COURT_WEEKS = 12;
    constexpr int RELEASE_PER_WEEK = 50;
    constexpr int COURT_RELEASE_PER_WEEK = 150;
    constexpr int GANG_WEEKS = 4;
    constexpr int BAIL_PER_MAN = 40;

    class cPrison {
    public:
        void reset();
        EMood mood() const { return m_Mood; }
        void mood(EMood mood) { m_Mood = mood; }

        /// The record of a girl in prison. One without a record (an older save) gets one: a slave belongs to the
        /// player, a free woman is a thief from the town.
        sRecord& record(const sGirl& girl);
        void forget(const sGirl& girl);
        std::size_t records() const { return m_Records.size(); }
        std::vector<sGangMen>& gang_men() { return m_GangMen; }

        /// The guard thanks the player for a customer he hands over: returns the points of standing for it, within
        /// THANKS_MAX a week.
        int thanks();

        /// The end of the week: the mood, those who have served their time, and the new prisoners.
        void week_end();

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

    private:
        void change_mood();
        void serve_time();
        void new_prisoners();

        EMood m_Mood = EMood::NORMAL;
        std::map<std::uint64_t, sRecord> m_Records;
        std::vector<sGangMen> m_GangMen;
        int m_Thanks = 0;                   ///< the points of standing for handed-over customers this week
    };

    // --- who comes in ---
    /// A new prisoner from the town, or nullptr if no girl could be made.
    sGirl* add_from_town(EOffence offence);
    /// A girl of the player goes to prison.
    void lock_up(std::shared_ptr<sGirl> girl, EOffence offence, const std::string& lot);
    /// The court takes a girl from the player. A slave without papers must have been set free before: she does not come
    /// back to him.
    void lock_up_by_court(std::shared_ptr<sGirl> girl, bool freed, const std::string& lot);
    /// A girl in the player's buildings with drugs on her, too dull to hide them; or nullptr.
    sGirl* drug_possessor();
    /// The guard takes the drugs away and locks her up.
    void arrest_for_drugs(sGirl& girl);
    /// So many men of the gang go to prison. The gang is gone if nobody is left.
    void arrest_men(sGang& gang, int men);

    // --- the fines ---
    /// What the guard makes of a fine or a release, by its standing to the player, in percent.
    int fine_percent();
    /// Why the guard does not let the player near the prisoners who are not his (empty if it does).
    std::string why_no_access();

    // --- a free woman ---
    /// Taking the offer: the chance is START plus the reasons, from MIN_CHANCE to MAX_CHANCE.
    constexpr int START = 35;
    constexpr int MIN_CHANCE = 5;
    constexpr int MAX_CHANCE = 90;
    constexpr int REFUSAL_WEEKS = 2;        ///< she wants to hear nothing for so long after a refusal
    constexpr int REFUSAL_PENALTY = 10;
    constexpr int WORK_OFF_PERCENT = 150;   ///< of the fine that he paid
    constexpr int STAYS_HAPPINESS = 60;     ///< she stays when her debt is paid, if she is at least so happy

    struct sChance {
        int Percent = 0;
        std::vector<std::pair<std::string, double>> Reasons;    ///< the biggest first, without START
        std::string text() const;                               ///< for the tooltip
    };
    sChance offer_chance(const sGirl& girl);
    int fine(const sGirl& girl);
    /// Whether she is a free woman from the town.
    bool can_be_offered(const sGirl& girl);
    std::string why_not_offer(const sGirl& girl, const cBuilding& destination);
    /// Makes the offer. If she agrees, the player pays her fine and she moves in. Returns whether she did.
    bool make_offer(sGirl& girl, cBuilding& destination);

    /// Whether she still works off her fine. She does not go to a rival before it is paid, but she may run away.
    bool in_debt(const sGirl& girl);
    /// Takes what she owes from her pay. Returns how much.
    int work_off(sGirl& girl, int pay);
    /// The end of the week: who has paid her debt stays or leaves.
    void settle_debts();

    // --- a slave ---
    constexpr int BUY_PERCENT = 80;         ///< of the price at the market
    constexpr int RESALE_PERCENT = 75;      ///< what a slave from the prison sells for (cTariff::slave_sell_price)
    bool for_sale(const sGirl& girl);
    int price(sGirl& girl);
    std::string why_not_buy(sGirl& girl);
    bool buy_slave(sGirl& girl, cBuilding& destination);

    // --- the player's own people ---
    int release_cost(const sGirl& girl);
    /// She goes to `destination`, or to the dungeon if it has no free room. Returns false, and changes nothing, if the
    /// player cannot pay.
    bool buy_release(sGirl& girl, cBuilding& destination);
    int bail(const sGangMen& men);
    std::string why_not_bail(const sGangMen& men);
    bool buy_bail(int index);

    // --- customers from the player's dungeon ---
    constexpr int THANKS = 2;
    constexpr int THANKS_MAX = 4;
    constexpr int REWARD = 50;
}

#endif //WM_PRISON_H
