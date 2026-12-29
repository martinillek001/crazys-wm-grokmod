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

#ifndef WM_MEETING_H
#define WM_MEETING_H

#include <memory>
#include <string>

struct sGirl;

namespace tinyxml2 { class XMLDocument; }

/// The meetings with girls who belong to nobody: a walk in town, the try-outs of the arena, the castings of the theatre,
/// the clinic, and the girls a gang runs into in the catacombs. There is only one of each unique girl, so she must not
/// get lost if she does not come to the player.
namespace meeting {
    /// A girl somebody meets, and what she was before.
    class cStranger {
    public:
        explicit cStranger(std::shared_ptr<sGirl> girl);

        sGirl& girl() const { return *m_Girl; }
        const std::shared_ptr<sGirl>& owner() const { return m_Girl; }

        /// She goes her own way: a unique girl is back among the girls one can meet. She is what she was before the
        /// meeting (a potion wears off, wounds heal), but she remembers what she thinks of the player.
        void goes_away() const;

    private:
        std::shared_ptr<sGirl> m_Girl;
        std::shared_ptr<tinyxml2::XMLDocument> m_Before;    ///< as in a saved game; only for a unique girl
    };

    /// Runs the script of a meeting with a girl who was taken out of the pool or made for it. If she has not come to
    /// the player (or into his dungeon, or into prison) when it is over, she goes away. From the try-outs of the arena she
    /// goes into the qualification of the league.
    void run(const std::shared_ptr<sGirl>& girl, const std::string& event);
}

#endif //WM_MEETING_H
