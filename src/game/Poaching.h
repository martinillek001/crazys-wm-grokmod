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
 *  - a slave is bought: the rival sells her for more than her market price, the more the less it likes the player;
 *  - a free girl decides herself: the player makes her an offer of gold, and she comes the more likely the less content
 *    she is with the rival and the less of her earnings the player takes;
 *  - any girl can be taken by a gang (the mission Capture girl), against the guard of the house: a blow that the rival
 *    avenges.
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
    /// The week of a rival's girl: her happiness moves CONTENT_STEP toward content_target.
    void content_week(sGirl& girl, establishment::EClass c);
    /// A girl new to a rival (made, bought, kidnapped): it takes RIVAL_HOUSE_PERCENT of a free girl's earnings, and
    /// she is as content as its house makes her.
    void welcome(sGirl& girl, establishment::EClass c);

    // --- the player buys a rival's slave ---
    /// What a rival asks for a slave, in % of her market price: a favourable or allied rival 120, any other 150, one
    /// in retreat (it needs the gold) 100. A hostile rival does not sell, nor one at war, unless it is in retreat.
    constexpr int PRICE_FAVOURABLE = 120;
    constexpr int PRICE_NEUTRAL = 150;
    constexpr int PRICE_RETREAT = 100;
    /// The attitude after a purchase: it sold, but it does not like it.
    constexpr int BOUGHT = -2;
    /// What the rival asks for her; -1 if it does not sell her (see why_not_sell). (Her market price refreshes her
    /// ask price, so she is not const.)
    int sale_price(const cRival& rival, sGirl& girl);
    /// Why the rival does not sell her; empty if it does.
    std::string why_not_sell(const cRival& rival, const sGirl& girl);

    // --- the player's offer to a rival's free girl ---
    /// The chance of an offer in %: 60 less her happiness with the rival, plus what she would keep more of her
    /// earnings with the player (the rival's share less the player's), plus OFFER_GOLD_WEIGHT for gold as much as she
    /// is worth (her market price); between 0 and MAX_OFFER_CHANCE.
    constexpr int OFFER_GOLD_WEIGHT = 40;
    constexpr int MAX_OFFER_CHANCE = 95;
    int offer_chance(int happiness, int rival_house, int player_house, int gold, int worth);
    /// The player's share of a free girl's earnings, in % (the setting; a girl starts with him with it).
    int player_house_percent();
    /// The attitude after she came (a vengeful rival twice as much), and after she said no.
    constexpr int POACHED = -5;
    constexpr int OFFER_REFUSED = -3;

    // --- the player's gang takes a rival's girl (MISS_CAPTURE_RIVAL_GIRL) ---
    /// The attitude: as the sabotage in its home district.
    constexpr int CAPTURED = -6;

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
}

#endif //WM_POACHING_H
