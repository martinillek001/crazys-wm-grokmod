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

#ifndef WM_SAVEFORMAT_H
#define WM_SAVEFORMAT_H

#include <string>
#include <vector>

namespace tinyxml2 {
    class XMLElement;
}

/// The format of save games, and the converter that brings an older save up to the current format.
///
/// The format is a single number in the `SaveFormat` attribute of the save's root element. It is separate from the
/// version of the game: a release that does not change what is saved keeps the format. Whenever a change makes old
/// saves load wrong (a job or a building is renamed or removed, a value moves, ...), raise `CURRENT` and add one step
/// to the list in SaveFormat.cpp that turns a save of the previous format into the new one. A step changes the XML of
/// the save before the game reads it: it removes what no longer exists, fills in what is new and renames what was
/// renamed, and notes for the player what was lost.
namespace save_format {
    /// The format this version of the game writes.
    /// 0: WhoreMaster 7.2.2 and Velvet Crown before 1.0 (no `SaveFormat` attribute, `MajorVersion` 7)
    /// 1: Velvet Crown 1.0
    /// 2: stage 2a of the rebuild: the casino replaces the community centre and takes over the bar and the gambling
    ///    hall; the strip club and peep show jobs merge into the brothel's; the therapies move to the clinic
    /// 3: stage 2a, the workshop: the crafts of the arena and the farm move to a building of their own
    /// 4: stage 2c, the law, debts and slavery: the bank deposit becomes gold on hand (the moneylender's savings are
    ///    not safe), the suspicion is no longer negative
    /// 5: stage R2, the class of a brothel and the standard of the rooms: brothels start as harbour dives, the rooms
    ///    of each building are refitted to the accommodation its girls have
    /// 6: stage 3a, rivals with brothels on the map: every building remembers its lot; the old rivals are dropped
    ///    and new ones move into the free lots of the brothel street
    /// 7: stage 3b, the factions: the guard, the city hall, the nobility and the church stand to the player; the old
    ///    bribe goes to the city hall, and the guard gets a bribe of its own
    /// 8: stage 3c, the districts: the businesses of the player and of the rivals are split over four districts
    /// 9: stage 3c, diplomacy: every rival gets a character and an attitude to the player (-20 at war)
    /// 10: stage 4, the theatre: the film studio becomes a theatre; the films and their settings are gone, the crew
    ///     keeps its work under the new job names and the actresses of the films get free time
    /// 11: stage 5b, the rivals' girls are real girls: a rival keeps the number it had, and gets as many random girls
    ///     after loading
    /// 12: stage 6b, the town of five districts: the Harbour takes its share of the businesses of the Market and Lower
    ///     Town, every rival's brothel moves to the district of its class, the workshop and the school to lots of their
    ///     own
    /// 13: the living prison: the town knows of every prisoner what she sits for, whose she is and for how long; the
    ///     slaves in the prison of an older save are the player's, the free women are thieves from the town
    /// 14: the rebuild of the farm, the school and the player's house: the farm has seven jobs instead of seventeen, the
    ///     courses of the school teach trades, and the recruiter stands at the city gate, one for all buildings
    /// 15: the household: the personal training and the pet are gone, the house has one Mistress, and who was recruited
    ///     or born to a girl of the player's moves out of the dungeon
    /// 16: the family: the bed warmers are gone, the one who loves the player most is his favourite
    constexpr int CURRENT = 16;

    /// The format of the save with this root element, or -1 if it is not a save of this game.
    int format_of(const tinyxml2::XMLElement& root);

    /// What `upgrade` did to a save.
    struct sReport {
        int From = CURRENT;                 ///< the format the save had
        std::vector<std::string> Notes;     ///< what changed, for the player; empty if nothing they would notice
        bool converted() const { return From != CURRENT; }
    };

    /// Brings the save with this root element up to the current format, in place. A save in the current format is not
    /// changed. Throws std::runtime_error with a message for the player if the save cannot be loaded: it is not a save
    /// of this game, or it was written by a newer version.
    sReport upgrade(tinyxml2::XMLElement& root);

    /// Marks a root element as a save in the current format. Called when the game is saved.
    void stamp(tinyxml2::XMLElement& root);
}

#endif //WM_SAVEFORMAT_H
