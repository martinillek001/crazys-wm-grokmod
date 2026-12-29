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

#ifndef WM_SCHOLARSHIP_H
#define WM_SCHOLARSHIP_H

#include <string>
#include <vector>

class cBuilding;
struct sSchool;
namespace tinyxml2 {
    class XMLElement;
}

/*!
 * \brief Stage 7 of the arena: the school pays for a gifted girl, and she fights for the player when she has learned.
 * \details Four times a year the school hears of three gifted women who can not pay for lessons. The player may pay for
 * one of them for a quarter. The school teaches her what her style needs, two thirds faster with a teacher who has a free
 * place, and she trains for the ring. Then she moves into the arena, a free fighter with a contract for a year.
 *
 * A finished fighter of the bronze league costs 3 500 gold and fights at once. The scholar costs 2 600, needs a quarter,
 * and becomes better than she is.
 */
namespace scholarship {
    constexpr int FEE = 200;                        ///< gold a week
    constexpr int WEEKS = 13;                       ///< how long it lasts, and how often the school hears of others
    constexpr int CANDIDATES = 3;
    constexpr int CONTRACT_WEEKS = 52;
    constexpr int YOUNGEST = 19, OLDEST = 24;
    constexpr double LEAST_SKILLS = 46, MOST_SKILLS = 54;
    constexpr double ALONE = 0.9, TAUGHT = 1.5;     ///< what she learns in a week, of 100
    constexpr double SLOW_ABOVE = 70;               ///< half of it above this

    struct sWoman {
        std::string Name;
        int Style = 0;                              ///< gladiators::EStyle
        int Age = YOUNGEST;
        double Skills = 0;
    };

    /// A part of sSchool.
    struct sGrant {
        std::vector<sWoman> Candidates;
        int SeenWeek = -1;                          ///< when the player saw these candidates first
        sWoman Pupil;                               ///< without a name if there is none
        int WeeksLeft = 0;
        double LastGain = 0;                        ///< 0 in a week without gold
        int Paid = 0;
        int Fighters = 0;                           ///< how many the school has given to the arena

        bool active() const { return !Pupil.Name.empty(); }
        void save(tinyxml2::XMLElement& school) const;
        void load(const tinyxml2::XMLElement& school);
    };
    /// Of this building; nullptr if it is no school.
    sGrant* of(cBuilding& building);
    const sGrant* of(const cBuilding& building);

    /// Whether a teacher of the school has a free place for her.
    bool taught(const cBuilding& school);
    /// The women whom the school knows now; empty if it knows of nobody. Rolls new ones when it is time.
    const std::vector<sWoman>& candidates(cBuilding& school);
    /// Why the player can not give a scholarship now; empty if he can.
    std::string why_not(const cBuilding& school);
    bool give(cBuilding& school, int index);
    void end(cBuilding& school);
    /// The end of the week: he pays, she learns, and at the end she moves into the arena.
    void week(sSchool& school);

    // ----- the texts of the setup of the building
    std::string woman_text(const sWoman& woman);    ///< "Astrid Holt, 21, ice mage, skills 52"
    /// "wants a school: you have it"; without it she leaves when her contract ends (Transfers.h).
    std::string wish_text(const sWoman& woman);
    std::string status(const cBuilding& school);
    /// What the school does for the mages of the arena.
    std::string magic_text(const cBuilding& school);
}

#endif // WM_SCHOLARSHIP_H
