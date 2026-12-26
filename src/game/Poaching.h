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

#ifndef WM_POACHING_H
#define WM_POACHING_H

#include <string>
#include "Establishment.h"

class sGirl;
class cRival;

/*!
 * \brief Stage 5c: girls change hands between the player and the rivals, both ways.
 * \details Three ways lead to a rival's girl, and each fits another girl:
 *  - a slave is bought: the rival sells her for a multiple of her market price, the more the better she is and the
 *    less it likes the player; the pride of its house costs twice as much, and it sells one girl in half a year (the
 *    study of 25 December);
 *  - a free girl decides herself: the player courts her for three weeks with gifts of gold, and she comes if he
 *    gives enough: the more, the more content she is with the rival and the more of her earnings the player takes;
 *  - any girl can be taken by a gang (the mission Capture girl), against her guards, two or three and more after a
 *    break-in: a blow that the rival avenges.
 *
 * The rivals do the same to the player: a rival makes an offer to his best unhappy free girl (with a week's warning,
 * in which the player can make her happier or take less of her earnings), a rival out for revenge for its girls sends
 * a gang for one of his slaves, and a cautious rival offers to buy back a girl it lost to him.
 */
namespace poaching {
    // --- how content a rival's girls are ---
    /// What a rival takes of the earnings of a free girl at first: what the player takes by default.
    constexpr int RIVAL_HOUSE_PERCENT = 60;
    /// It takes no less, whatever it does to keep her.
    constexpr int MIN_RIVAL_HOUSE_PERCENT = 30;
    /// A free girl whom the player tried to lure away gets this much more of her earnings from the rival.
    constexpr int KEEP_SHARE = 10;
    /// Each week the happiness of a rival's girl moves this much toward what her house gives her (content_target).
    constexpr int CONTENT_STEP = 5;
    /// How content a girl is in a rival's house of this class: a dive 40, a townhouse 55, a salon 70 (the rooms and
    /// the guests); a free girl 1 more for each 2 points of her earnings that the house leaves her below 60, a slave 10
    /// less.
    int content_target(const sGirl& girl, establishment::EClass c);
    /// The same if the house took `house` % of her earnings.
    int content_target_at(const sGirl& girl, establishment::EClass c, int house);
    /// The week of a rival's girl: her happiness moves CONTENT_STEP toward content_target.
    void content_week(sGirl& girl, establishment::EClass c);
    /// Her happiness a week later, from `now` toward `target`.
    int content_after(int now, int target);
    /// A girl new to a rival (made, bought, kidnapped): it takes RIVAL_HOUSE_PERCENT of a free girl's earnings, and
    /// she is as content as its house makes her.
    void welcome(sGirl& girl, establishment::EClass c);

    // --- the player buys a rival's slave (the study of 25 December, Martin's decisions) ---
    /// What a rival asks for a slave, in % of her market price: 200, a favourable or allied rival 150 (before the
    /// study: 150 and 120, and 100 from a rival in retreat). A retreat changes nothing about it now.
    constexpr int PRICE_NEUTRAL = 200;
    constexpr int PRICE_FAVOURABLE = 150;
    /// A better girl costs that much more again, by her grade as a whore: B 150 %, A 200 %, S and better 300 %.
    constexpr int PRICE_GRADE_B = 150;
    constexpr int PRICE_GRADE_A = 200;
    constexpr int PRICE_GRADE_S = 300;
    int grade_percent(int grade);
    /// The pride of a house: its PRIDE_GIRLS best girls (by their performance as whores) who are of grade C or
    /// better. A rival asks PRIDE_PERCENT of the price above for her; an ally and a rival in trouble ask no more.
    constexpr int PRIDE_GIRLS = 3;
    constexpr int PRIDE_MIN_GRADE = 3;
    constexpr int PRIDE_PERCENT = 200;
    bool is_pride(const cRival& rival, const sGirl& girl);
    /// A rival sells the player one girl in this many weeks.
    constexpr int SALE_PAUSE_WEEKS = 26;
    /// The weeks until it sells him the next one; 0 if it would now.
    int weeks_to_next_sale(const cRival& rival);
    /// It sells no girl if fewer than this many percent of its rooms would stay taken, unless it is in trouble.
    constexpr int KEEP_ROOMS_PERCENT = 50;
    /// The fewest girls a rival with this many rooms has when it sells one.
    int girls_to_sell(int rooms);
    /// The attitude after a purchase: it sold, but it does not like it (before the study: -2). The pride of the
    /// house costs more of it, and so does a girl a rival in trouble had to sell.
    constexpr int BOUGHT = -5;
    constexpr int BOUGHT_PRIDE = -10;
    constexpr int BOUGHT_PRESSED = -8;
    /// What the sale of her does to the rival's attitude.
    int sale_attitude(const cRival& rival, const sGirl& girl);
    // Gifts stay as they were (diplomacy::GIFT a gift, one a week). The study proposed that each gift of the last 13
    // weeks halves the next one, so that gifts do not pay for one purchase after another. With one sale in
    // SALE_PAUSE_WEEKS it hardly changed buying (measured: a careful buyer ends with 96 % instead of 100 % of the
    // gold of a player who does not buy), and against the weekly drift gifts alone would no longer raise an attitude
    // above 16: no rival would become favourable by them, which an alliance asks for.
    /// What the rival asks for her, also in the weeks in which it sells the player no girl yet (so he can plan);
    /// -1 for a girl it never sells as things are: a free girl, at war, when hostile, out of a house less than half
    /// full. (Her market price refreshes her ask price, so she is not const.)
    int asking_price(const cRival& rival, sGirl& girl);
    /// What the rival asks for her now; -1 if it does not sell her (see why_not_sell).
    int sale_price(const cRival& rival, sGirl& girl);
    /// How the asking price comes about and what the sale costs the player with the rival, for the screen: "the
    /// market price of 1150 x 2 x 1.5 (grade B) x 2 (pride of its house). Its attitude falls by 10."; empty if it has
    /// no asking price for her.
    std::string price_text(const cRival& rival, sGirl& girl);
    /// Why the rival does not sell her now, and what would change it; empty if it does. It sells no free girl,
    /// nothing at war or when hostile, no girl out of a house less than half full, and one girl in SALE_PAUSE_WEEKS.
    std::string why_not_sell(const cRival& rival, const sGirl& girl);

    // --- the player courts a rival's free girl (the study of 25 December; before it: one offer, and the dice) ---
    /// A free girl decides herself, and the player courts her for COURT_WEEKS weeks. She names her price before he
    /// begins: the gold for which she leans toward him by COURT_NEED at the end, with the share of her earnings that
    /// he promises her. He gives it to her in weekly gifts, and she comes if she has all of it at the end. No dice.
    constexpr int COURT_WEEKS = 3;
    constexpr int COURT_NEED = 50;
    /// How she leans: 60 less her happiness with the rival, plus what she would keep more of her earnings with the
    /// player (the rival's share less the share he promised), plus OFFER_GOLD_WEIGHT for gold as much as she is
    /// worth (her market price), less COURT_PRIDE if she is the pride of the house.
    constexpr int OFFER_GOLD_WEIGHT = 40;
    constexpr int COURT_PRIDE = 20;
    int leaning(int happiness, int rival_house, int player_house, int gold, int worth, bool pride);
    /// The least gold for which she comes, the rest being as given.
    int gold_for(int happiness, int rival_house, int player_house, int worth, bool pride);
    /// The rival fights for the pride of its house: after the first week of a courtship it leaves her COURT_ANSWER
    /// points more of her earnings (no less than MIN_RIVAL_HOUSE_PERCENT is left to it). A rival in trouble does not.
    constexpr int COURT_ANSWER = 15;
    bool answers(const cRival& rival, const sGirl& girl);
    int answered_house(int house);
    /// How she will stand at the end of a courtship that begins now: her happiness with the rival then (it moves
    /// toward what the house gives her, as each week), and what the rival takes of her earnings then (its answer
    /// comes at the end of the first week).
    struct sCourtEnd { int Happiness = 0; int House = 0; };
    sCourtEnd court_end(const cRival& rival, const sGirl& girl);
    /// The player's share of a free girl's earnings, in % (the setting). He promises it to a girl he courts, and
    /// keeps the promise for PROMISE_WEEKS after she came: he cannot take more of her earnings before.
    int player_house_percent();
    constexpr int PROMISE_WEEKS = 26;
    /// The attitude after she came, POACHED_PRIDE for the pride of the house (a vengeful rival twice as much), and
    /// after she stayed.
    constexpr int POACHED = -5;
    constexpr int POACHED_PRIDE = -15;
    constexpr int OFFER_REFUSED = -3;

    // --- the player's gang takes a rival's girl (MISS_CAPTURE_RIVAL_GIRL; the study of 25 December) ---
    /// The guards a gang must beat to take a girl, one after another in the same week: GUARDS, and GUARDS_PRIDE for
    /// the pride of the house (before the study: one for any girl).
    constexpr int GUARDS = 2;
    constexpr int GUARDS_PRIDE = 3;
    /// A break-in puts the house on its guard: it has one more guard for each break-in of the last ALARM_WEEKS,
    /// at most ALARM_MAX more. A beaten gang goes home (before the study it tried again each week).
    constexpr int ALARM_WEEKS = 8;
    constexpr int ALARM_MAX = 2;
    /// How many more guards the house has now, and for how many more weeks it has that many (0: it is not on its
    /// guard).
    int alarm(const cRival& rival);
    int alarm_weeks(const cRival& rival);
    /// The guards between a gang and this girl now.
    int guards(const cRival& rival, const sGirl& girl);
    /// The attitude after a gang took her: CAPTURED, CAPTURED_PRIDE for the pride of the house (before the study: -6
    /// for any girl). A vengeful rival takes it twice as hard.
    constexpr int CAPTURED = -10;
    constexpr int CAPTURED_PRIDE = -25;
    /// What taking her does to the rival's attitude, the vengeful rival's double counted in.
    int capture_attitude(const cRival& rival, const sGirl& girl);
    /// For the screen: "3 guards stand before her: 2 for any girl, 1 more for the pride of its house. Taking her
    /// costs you 25 of its attitude."
    std::string guards_text(const cRival& rival, const sGirl& girl);

    // --- the rivals take girls from the player ---
    /// A free girl of the player less happy than this listens to a rival's offer (Martin, 22 December: 50, not the
    /// study's 40, under which his girls hardly ever fell).
    constexpr int UNHAPPY_BELOW = 50;
    /// A rival makes the player's girls at most one offer in this many weeks.
    constexpr int POACH_WEEKS = 4;
    /// The player keeps the girl a rival made an offer to if she is happy enough by the end of the next week, or if he
    /// takes this many points less of her earnings than when the offer came.
    constexpr int LOWER_SHARE = 10;
    /// A cautious rival offers to buy back a girl it lost to the player at her market price, at most once in this many
    /// weeks; if the player sells, its attitude rises by BUYBACK_THANKS. If he keeps her, it falls by BUYBACK_REFUSED,
    /// as much as for a girl he lured away, and the rival never asks for her again (Martin, 22 December).
    constexpr int BUYBACK_WEEKS = 4;
    constexpr int BUYBACK_THANKS = 3;
    constexpr int BUYBACK_REFUSED = -5;
    /// The same for a girl his men took by force: he keeps what he stole though the rival asked for her (Martin, 25
    /// December: a player may refuse to give her back, and makes an enemy by it).
    constexpr int KEPT_CAPTIVE = -30;
}

#endif //WM_POACHING_H
