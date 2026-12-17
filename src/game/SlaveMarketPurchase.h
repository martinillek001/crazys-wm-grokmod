/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
 *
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

#ifndef WM_SLAVEMARKETPURCHASE_H
#define WM_SLAVEMARKETPURCHASE_H

#include <memory>
#include <string>
#include <vector>

class sGirl;
class cBuilding;
class ITextRepository;

/// Game logic of the slave market: buying girls and sending them to a building or the dungeon.
/// This used to live in cScreenSlaveMarket; it does not depend on the user interface, so it can be unit tested.
namespace slave_market {
    /// The seven disposition levels of the player, as used for the texts and effects of the slave market.
    enum class eDisposition {
        BENEVOLENT,     ///< >= 80
        NICE,           ///< >= 50
        PLEASANT,       ///< >= 10
        NEUTRAL,        ///< >= -10
        NOT_NICE,       ///< >= -50
        MEAN,           ///< >= -80
        EVIL            ///< below -80
    };
    eDisposition disposition_level(int disposition);

    /// What went wrong when buying girls.
    enum class ePurchaseError {
        NONE,
        NO_GIRLS,           ///< nothing selected
        NO_ROOM,            ///< the target building has no free room at all
        NOT_ENOUGH_ROOM,    ///< the target building has room, but not for all selected girls
        NOT_ENOUGH_GOLD
    };

    struct sPurchaseResult {
        ePurchaseError Error = ePurchaseError::NONE;
        /// The message for the player: the flavor text if the girls were bought, otherwise why not.
        std::string Message;
        /// The girls that were bought, in the order in which they were selected.
        std::vector<std::shared_ptr<sGirl>> Girls;
        int TotalCost = 0;

        bool success() const { return Error == ePurchaseError::NONE; }
    };

    /// The total price of all `girls`.
    int total_price(const std::vector<sGirl*>& girls);

    /// Where the girls end up, as used in the purchase text, e.g. "the Clinic" or "the Dungeon" if `target` is null.
    std::string destination_text(const cBuilding* target);

    /// The stat changes a girl that is sent to a building gets from the player's disposition.
    void affect_girl_by_disposition(sGirl& girl, int disposition);
    /// The stat changes a girl that is sent to the dungeon gets from the player's disposition.
    void affect_dungeon_girl_by_disposition(sGirl& girl, int disposition);

    /// Runs the `girl:bought` event for each girl, one after the other: the script of the next girl only starts once
    /// the previous one has finished, so that scripts that show dialogs do not run at the same time.
    void run_bought_events(std::vector<std::shared_ptr<sGirl>> girls);

    class cPurchase {
    public:
        /// Loads the texts from Resources/Data/SlaveMarket.xml.
        cPurchase();
        explicit cPurchase(std::unique_ptr<ITextRepository> texts);
        ~cPurchase();

        /*!
         * Buys `girls` (which have to be on the slave market) and sends them to `target`, or to the dungeon if
         * `target` is null. Checks the free rooms of the target and the player's gold first; if either is not
         * enough, nothing happens and the result says why. Otherwise, the girls are paid for, get the flavor text
         * and the stat changes of their destination and of the player's disposition, are moved from the market to
         * the target and the `girl:bought` event is run for them.
         * In both cases, the message is also shown to the player (`g_Game->push_message`), before the scripts run.
         */
        sPurchaseResult buy(const std::vector<sGirl*>& girls, cBuilding* target);

    private:
        std::unique_ptr<ITextRepository> m_Texts;
    };
}

#endif //WM_SLAVEMARKETPURCHASE_H
