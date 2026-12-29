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

#ifndef WM_HEROPLAY_H
#define WM_HEROPLAY_H

#include <cstdint>
#include <optional>
#include <string>

class cRng;
struct sGirl;
namespace theatre {
    struct sPlay;
}

/*!
 * \brief Stage 7 of the arena: the theatre plays the story of a champion, and the mages of the arena light its stage.
 * \details After a big tournament the theatres are offered a heroic play about the winner, once a year. It is as clean as a
 * farce and played like one, but the whole town wants to see it.
 *  - A champion of somebody else asks for gold for her story.
 *  - A champion of the player becomes more famous each week it is played, and more people come to her fights. In the week
 *    of the premiere she may play herself: the house is full, but she does not fight that week.
 *
 * An illusionist or an ice mage who has fought in the arena lights the stage better than others, and an illusionist who
 * plays a role lights the stage, too.
 */
namespace heroplay {
    constexpr int EVERY = 52;                   ///< weeks between two heroic plays of a theatre
    constexpr int STORY_PRICE = 500;            ///< for a champion who is not the player's
    constexpr double INTEREST = 0.25;           ///< more of the town is interested
    constexpr double GUEST = 0.50;              ///< and still more in the week in which she plays herself
    constexpr int GUEST_FAME = 5;               ///< hers, for it
    constexpr int THEATRE_FAME = 2;             ///< of the theatre, for the premiere
    constexpr double CROWD = 0.10;              ///< more at the fights of the champion while the play about her runs
    constexpr double LIGHTS = 0.25;             ///< more light from an illusionist or an ice mage
    constexpr double CONJURED = 0.50;           ///< the light of an illusionist who plays a role; a good lighting girl has 1
    constexpr int STAGE_FROM = 20;              ///< the experience of the ring that it takes

    struct sHero {
        std::string Name;
        std::uint64_t Girl = 0;                 ///< the player's girl; 0 if she is somebody else's
    };
    /// The winner of the last big tournament; nothing before the first one.
    std::optional<sHero> hero();
    theatre::sPlay play(const sHero& hero, cRng& rng);
    /// The player's girl of whom the play tells; nullptr if she is not his any more.
    sGirl* girl_of(const theatre::sPlay& play);
    /// Whether a theatre of the player plays a play about her now.
    bool played(const sGirl& girl);
    /// The part that she adds as a lighting girl.
    double lights(const sGirl& girl);
    bool conjures(const sGirl& girl);
}

#endif // WM_HEROPLAY_H
