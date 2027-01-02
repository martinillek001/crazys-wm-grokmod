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
class cRival;
namespace tinyxml2 { class XMLElement; }

/*!
 * The town prison. The guard locks people up every week, for a time; when it is over, everyone goes back to where they
 * belong. The player can
 *   - pay the fine of a free woman who agrees to work it off with him (`make_offer`),
 *   - buy a slave nobody owns, or one the court sentenced to slavery (`buy_slave`); she comes cheaper than at the
 *     market and sells for less, so that buying and selling again never earns anything,
 *   - pay the release of his own girls and of the men of his gangs, who otherwise sit out their time,
 *   - have a free woman sentenced to slavery by a bribed judge and buy her (`rig_trial`),
 *   - pay for a rival's girl and send her back (`send_back`): the rival thinks better of him,
 *   - pay a prisoner for what she knows of a heist or of her rival (`ask`), hire one for his farm or workshop (`hire`),
 *     pay for a place with the church (`send_to_church`), or take on brawlers of the town for his gangs (`recruit`),
 *   - bid against the rivals for the best of the condemned, every eight weeks (`bid`),
 *   - send a gang to break his own people out (`break_out`).
 * The guard also locks up the rivals' girls and gangs, the more often the more they fight. The player cannot bring that
 * about by informing on them, nor keep their people there longer.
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

    /// Who she was with before.
    enum class EOrigin : int { TOWN, PLAYER, RIVAL };

    /// What the town knows about a girl in prison.
    struct sRecord {
        EOffence Offence = EOffence::THEFT;
        EOrigin Origin = EOrigin::TOWN;
        std::string Owner;                  ///< of a slave from the town, "a merchant"; empty if nobody owns her. The
                                            ///< name of the rival for any girl of a rival, slave or free
        int WeeksLeft = 4;
        districts::EDistrict Home = districts::EDistrict::ROSE_STREET;
        std::string Lot;                    ///< the player's building she was taken from
        std::string WorksAt;                ///< the lot of the player's building she is hired out to; empty for none
        bool Told = false;                  ///< she has told the player what she knows
        int Refusals = 0;
        int LastRefusal = -1;               ///< the week of the last one
        bool players() const { return Origin == EOrigin::PLAYER; }
        bool rivals() const { return Origin == EOrigin::RIVAL; }
    };

    /// Men of a gang of the player, a whole gang of a rival, or brawlers of the town, whom nobody waits for.
    struct sGangMen {
        std::string Gang;
        int Men = 0;
        int WeeksLeft = 0;
        std::string Rival;                  ///< whose gang it is
        bool Town = false;
        bool players() const { return Rival.empty() && !Town; }
    };

    /// The rivals' people. Each week the guard takes a girl of a rival with a chance of RIVAL_ARREST percent,
    /// RIVAL_ARREST_FIGHTING if it is at war or out for revenge, and with the same chance one of its gangs.
    constexpr int RIVAL_ARREST = 2;
    constexpr int RIVAL_ARREST_FIGHTING = 10;
    constexpr int RIVAL_MIN_WEEKS = 3;
    constexpr int RIVAL_MAX_WEEKS = 6;
    constexpr int RIVAL_KEEPS_GIRLS = 3;    ///< a house with so few girls or less loses none
    constexpr int CAUTIOUS_PAYS = 50;       ///< the weekly chance that a cautious rival pays for its girl itself, percent
    int arrest_chance(const cRival& rival);
    /// The rivals look at a slave nobody owns once she has sat here so many weeks. An allied guard tells the player of
    /// her first: they come a week later.
    constexpr int RIVALS_BUY_AFTER = 1;
    constexpr int RIVALS_BUY_AFTER_ALLY = 2;

    /// The player's own people.
    constexpr int PLAYER_WEEKS = 4;
    constexpr int COURT_WEEKS = 12;
    constexpr int RELEASE_PER_WEEK = 50;
    constexpr int COURT_RELEASE_PER_WEEK = 150;
    constexpr int GANG_WEEKS = 4;
    constexpr int BAIL_PER_MAN = 40;

    /// The auction: every AUCTION_EVERY weeks the town sells the best of AUCTION_POOL condemned women. The bids begin at
    /// BUY_PERCENT of her price at the market and rise by AUCTION_STEP percent of it, at least AUCTION_MIN_STEP. A rival
    /// goes up to 70 to 130 percent of her price, a predatory one 20 more and a cautious one 20 less, within what it can
    /// spend. The hammer falls when no rival answers the player's bid, or at the end of the week without him.
    constexpr int AUCTION_EVERY = 8;
    constexpr int AUCTION_POOL = 6;
    constexpr int AUCTION_STEP = 10;
    constexpr int AUCTION_MIN_STEP = 50;
    constexpr int BIDDER_MIN = 70;
    constexpr int BIDDER_MAX = 130;
    constexpr int BIDDER_CHARACTER = 20;
    struct sBidder {
        std::string Rival;
        int Limit = 0;                      ///< the highest bid it makes; the player is not told
    };
    struct sAuction {
        std::uint64_t Girl = 0;             ///< 0 without an auction
        int Start = 0;
        int Step = 0;
        int Bid = 0;                        ///< the highest so far, always a rival's; 0 if nobody has bid
        std::string Leader;                 ///< whose bid it is
        std::vector<sBidder> Bidders;
        int next() const { return Bid > 0 ? Bid + Step : Start; }
    };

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
        sAuction& auction() { return m_Auction; }
        /// The weeks until the next auction.
        int auction_in() const { return m_AuctionIn; }
        void auction_in(int weeks) { m_AuctionIn = weeks; }
        /// The weeks the guard still keeps a double watch after somebody tried to break in.
        int alert() const { return m_Alert; }
        void alert(int weeks) { m_Alert = weeks; }

        /// The guard thanks the player for a customer he hands over: returns the points of standing for it, within
        /// THANKS_MAX a week.
        int thanks();

        /// The end of the week: the mood, those who have served their time, what the rivals do and the new prisoners.
        void week_end();
        /// The rival is gone: its free girls belong to nobody but themselves, its slaves are for sale and its men go.
        void rival_gone(const std::string& name);

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

    private:
        void change_mood();
        void serve_time();
        void rivals_pay();
        void rivals_buy();
        void rival_arrests();
        void new_prisoners();
        void new_brawlers();
        void close_auction();
        void next_auction();

        EMood m_Mood = EMood::NORMAL;
        std::map<std::uint64_t, sRecord> m_Records;
        std::vector<sGangMen> m_GangMen;
        sAuction m_Auction;
        int m_AuctionIn = AUCTION_EVERY;
        int m_Alert = 0;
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
    /// So many raids in a hundred look for drugs.
    constexpr int DRUG_SEARCH = 25;
    /// An addict, or a girl with drugs on her, in the player's buildings and too dull to hide it; or nullptr.
    sGirl* drug_possessor();
    /// The guard takes the drugs away and locks her up.
    void arrest_for_drugs(sGirl& girl);
    /// The guard takes a girl out of a rival's house.
    void arrest_rival_girl(cRival& rival, sGirl& girl);
    /// The guard takes one of the rival's gangs.
    void arrest_rival_gang(cRival& rival);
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
    /// The chance that a free woman from this district goes to work for the player: START and what every woman in town
    /// goes by (the fear, the church, his disposition and houses, her own mind), with more reasons of her own.
    sChance willing(const sGirl& girl, districts::EDistrict home,
                    const std::vector<std::pair<std::string, double>>& more = {});
    int fine(const sGirl& girl);
    /// Whether she is a free woman from the town.
    bool can_be_offered(const sGirl& girl);
    std::string why_not_offer(const sGirl& girl, const cBuilding* destination);
    /// Wherever a `destination` is asked for, it is the building she goes to; if it is full, she gets a room elsewhere or
    /// waits in the dungeon. nullptr is the dungeon, which a free woman does not agree to.
    /// Makes the offer. If she agrees, the player pays her fine and she moves in. Returns whether she did.
    bool make_offer(sGirl& girl, cBuilding* destination);

    /// Somebody who owns a slave and lost her: "a merchant", "a noble house", ...
    std::string random_owner();

    /// Whether she still works off her fine. She does not go to a rival before it is paid, but she may run away.
    bool in_debt(const sGirl& girl);
    /// Takes what she owes from her pay. Returns how much.
    int work_off(sGirl& girl, int pay);
    /// The end of the week: who has paid her debt stays or leaves.
    void settle_debts();

    // --- a rival's girl ---
    /// The rival she belongs to, or nullptr.
    cRival* rival_of(const sGirl& girl);
    /// A free one can be offered the same as a woman from the town. Her chance also counts how content she is with the
    /// rival (a point for each RIVAL_CONTENT below 50) and whether she is the pride of its house. The rival resents it
    /// as if he had courted her away (poaching::POACHED, poaching::POACHED_PRIDE).
    constexpr int RIVAL_CONTENT = 2;
    constexpr int RIVAL_PRIDE = 20;
    /// Paying the guard for her and sending her back, slave or free, raises the rival's attitude.
    constexpr int SEND_BACK_COST = 400;
    constexpr int SEND_BACK_THANKS = 5;
    int send_back_cost();
    std::string why_not_send_back(const sGirl& girl);
    bool send_back(sGirl& girl);

    // --- what she knows ---
    /// A thief or a brawler knows the target of the heist the player plans: a week less of scouting, once for each
    /// heist. A rival's girl tells how her house stands. Each tells once, for ASK_COST.
    constexpr int ASK_COST = 100;
    /// Whether she could tell anything at all.
    bool knows_something(const sGirl& girl);
    std::string why_not_ask(const sGirl& girl);
    /// Returns what she told, which the player also gets as a message; empty if he could not ask.
    std::string ask(sGirl& girl);

    // --- hired out ---
    /// The guard hires out a prisoner whom nobody owns or waits for: HIRE_COST a week for the work of the week on the
    /// farm (food) or in the workshop (handmade goods). She takes a room, at most HIRED_MAX in a building, and stays a
    /// prisoner: her time goes on. She may get away, the more likely the higher her spirit; then the player pays
    /// ESCAPE_FINE and the guard's standing falls.
    constexpr int HIRE_COST = 30;
    constexpr int HIRED_MAX = 4;
    constexpr int ESCAPE_CHANCE = 5;
    constexpr int ESCAPE_CHANCE_SPIRITED = 10;
    constexpr int SPIRITED_FROM = 60;
    constexpr int ESCAPE_FINE = 100;
    constexpr int ESCAPE_GUARD = -3;
    /// The building she would work in: `wanted` if it is a farm or a workshop with room, else another; or nullptr.
    cBuilding* workplace(const cBuilding* wanted = nullptr);
    int hired_at(const cBuilding& building);
    /// What her week there is worth in gold.
    int work_worth(const sGirl& girl, const cBuilding& building);
    int escape_chance(const sGirl& girl);
    bool is_hired(const sGirl& girl);
    std::string why_not_hire(const sGirl& girl);
    bool hire(sGirl& girl, const cBuilding* wanted = nullptr);
    /// Back to her cell.
    void end_hire(sGirl& girl);
    /// Their week, before the accounts of the buildings are closed.
    void hired_week();

    // --- the church's shelter ---
    /// The player pays the fine of a free woman from the town and the church takes her in. He does not get her.
    constexpr int SHELTER_CHURCH = 3;
    constexpr int SHELTER_DISPOSITION = 2;
    std::string why_not_church(const sGirl& girl);
    bool send_to_church(sGirl& girl);

    // --- a rigged trial ---
    /// A bribed judge sentences a free woman to slavery, and the player buys her with papers. The guard must be at
    /// least favourable. The city hall decides how likely it is (law::judge_bribe_chance) and how much the church hears
    /// of it. The bribe is RIG_BRIBE_PERCENT of what she is worth at the slave market, at least RIG_MIN_BRIBE; if it
    /// works, he also pays what she is worth, and she sells for as little as any slave from the prison.
    constexpr int RIG_BRIBE_PERCENT = 50;
    constexpr int RIG_MIN_BRIBE = 300;
    constexpr int RIG_EVIL = 6;
    /// if it fails, the bribe is lost, she goes free at once, and
    constexpr int RIG_SUSPICION = 10;
    constexpr int RIG_CITY_HALL = -5;
    /// a rival whose girl it is takes it as an attack, whether it works or not
    constexpr int RIG_RIVAL = -15;
    int rig_chance();
    /// The church's points for it (negative): 13 less a tenth of the chance, so 8 with a neutral city hall.
    int rig_church();
    int rig_bribe(sGirl& girl);
    /// What she costs if it works, without the bribe.
    int rig_price(sGirl& girl);
    std::string why_not_rig(sGirl& girl);
    /// Returns whether she is the player's slave now.
    bool rig_trial(sGirl& girl, cBuilding* destination);

    // --- a slave ---
    constexpr int BUY_PERCENT = 80;         ///< of the price at the market
    constexpr int RESALE_PERCENT = 75;      ///< what a slave from the prison sells for (cTariff::slave_sell_price)
    bool for_sale(const sGirl& girl);
    int price(sGirl& girl);
    std::string why_not_buy(sGirl& girl);
    bool buy_slave(sGirl& girl, cBuilding* destination);

    // --- the auction ---
    /// A new lot for the auction, with the rivals who bid. Returns nullptr if no girl could be made.
    sGirl* open_auction();
    bool on_auction(const sGirl& girl);
    std::string why_not_bid(const sGirl& girl);
    /// The player makes the next bid. A rival answers at once, or she is his. Returns whether she is.
    bool bid(sGirl& girl, cBuilding* destination);

    // --- the player's own people ---
    int release_cost(const sGirl& girl);
    /// She goes to `destination`, or to the dungeon if it has no free room. Returns false, and changes nothing, if the
    /// player cannot pay.
    bool buy_release(sGirl& girl, cBuilding* destination);
    /// The brawlers of the town cost RECRUIT_PER_MAN and join the player's gang with the fewest men, as many as it has room
    /// for. A week brings some with a chance of BRAWLERS_CALM, BRAWLERS_NORMAL or BRAWLERS_CRACKDOWN percent.
    constexpr int BRAWLERS_CALM = 10;
    constexpr int BRAWLERS_NORMAL = 25;
    constexpr int BRAWLERS_CRACKDOWN = 50;
    constexpr int BRAWLERS_MAX = 4;
    constexpr int BRAWLERS_WEEKS = 4;
    constexpr int RECRUIT_PER_MAN = 40;
    /// How many of them would join, and what they cost.
    int recruits(const sGangMen& men);
    int recruit_cost(const sGangMen& men);
    std::string why_not_recruit(const sGangMen& men);
    bool recruit(int index);

    int bail(const sGangMen& men);
    std::string why_not_bail(const sGangMen& men);
    bool buy_bail(int index);

    // --- breaking out ---
    /// The player's best gang tries to get one of his girls, or the men of a gang, out of the prison. The chance is
    /// BREAK_START, half the average of the gang's combat, agility and intelligence and BREAK_PER_MAN for each man, more
    /// in a calm week and less in a crackdown. If it works, she is back at once. If it fails, half the gang is locked
    /// up, the guard's standing falls and she sits BREAK_WEEKS longer. Either way people suspect the player, and the
    /// guard keeps a double watch for ALERT_WEEKS: nobody gets in.
    constexpr int BREAK_START = 10;
    constexpr int BREAK_PER_MAN = 2;
    constexpr int BREAK_CALM = 10;
    constexpr int BREAK_CRACKDOWN = -15;
    constexpr int BREAK_MIN = 10;
    constexpr int BREAK_MAX = 85;
    constexpr int BREAK_MIN_MEN = 4;        ///< a smaller gang does not dare
    constexpr int BREAK_WEEKS = 2;
    constexpr int BREAK_GUARD = -10;
    constexpr int BREAK_SUSPICION = 5;
    constexpr int BREAK_SUSPICION_FAILED = 10;
    constexpr int ALERT_WEEKS = 4;
    /// The gang that would go, the one with the best chance; or nullptr.
    sGang* break_out_gang();
    /// 0 without a gang.
    int break_out_chance();
    std::string why_not_break_out(const sGirl& girl);
    std::string why_not_break_out(const sGangMen& men);
    /// Return whether it worked.
    bool break_out(sGirl& girl);
    bool break_out_men(int index);

    // --- customers from the player's dungeon ---
    constexpr int THANKS = 2;
    constexpr int THANKS_MAX = 4;
    constexpr int REWARD = 50;
}

#endif //WM_PRISON_H
