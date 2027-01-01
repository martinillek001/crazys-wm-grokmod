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

#ifndef WM_STABLE_H
#define WM_STABLE_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "ArenaKit.h"
#include "Constants.h"

class cBuilding;
struct sGirl;
namespace tinyxml2 { class XMLElement; }

/**
 * The horses, the chariots and the harness of the player's racers (Races.h). Who has none drives rented horses.
 *
 *  - A horse has a name, a quality and one part of the race that it is good at. Two drive together: what counts is the mean
 *    of the two, less a quarter of the difference. A third one can learn with them and stand in for one that is hurt.
 *  - Harmony: after twelve races together they are worth 6 points more. With a new horse a third of it is left. While one is
 *    hurt the harmony waits; with the spare horse it is half, and with a rented one nothing.
 *  - A horse races for about three years and then grows weaker. None dies.
 *  - The chariot has four steps of two points each. The harness prevents a quarter of the accidents.
 *
 * All of it belongs to the stables and not to the girl: when she goes, it stays. Horses come from the town, chariots and
 * harness from the workshop or the town. Nothing is bought until the player asks for it, once for a racer or for good for
 * all of them.
 */
namespace stable {
    constexpr int RENTED_QUALITY = 45;
    constexpr int RENT = 60, RENT_ONE = 30;     ///< gold for a race: two rented horses with their fodder, or one
    constexpr int FODDER = 25;                  ///< gold a week for a horse of the player
    constexpr int REPAIRS = 5;                  ///< gold for a race, and one more for each point of the chariot
    constexpr double HARMONY = 6;
    constexpr int TOGETHER = 12;                ///< races until the harmony is complete
    constexpr double UNEVEN = 0.25;
    constexpr double TALENT = 3;                ///< points in the part of the race a horse is good at, less 1 in each other
    constexpr int WEEKS_HURT = 4;
    constexpr int SERVICE = 156;                ///< weeks; then it loses a point of its quality every FADES weeks
    constexpr int FADES = 4;
    constexpr int WARNING = 8;                  ///< weeks before that
    constexpr int SELL_PERCENT = 80;
    constexpr int STEPS = 4, STEP_POINTS = 2;   ///< of the chariot
    constexpr double HARNESS = 0.75;            ///< of the accidents that are left
    constexpr int RESERVE = 1000;               ///< gold that the purchases without asking leave

    enum EBreed { NO_BREED, SOUND, FINE, NUM_BREEDS };
    struct sBreed {
        const char* Name;
        int Price;
        int Least, Most;                        ///< the quality
    };
    const sBreed& breed(int breed);

    struct sHorse {
        int Id = 0;
        std::string Name;
        double Quality = 0;
        int Talent = 0;                         ///< the part of the race
        int Weeks = 0;                          ///< in the stables of the player
        int HealedWeek = 0;
        std::uint64_t Girl = 0;                 ///< who drives it, 0 for nobody
        bool Spare = false;

        bool hurt() const;
        bool old() const { return Weeks >= SERVICE; }
        int worth() const;                      ///< what the town pays
        std::string text() const;               ///< "Storm 64"
    };

    /// What a racer has besides the horses.
    struct sTeam {
        std::uint64_t Girl = 0;
        double Together = 0;                    ///< races of her two horses, up to TOGETHER
        int Chariot = 1;                        ///< 1..STEPS
        bool Harness = false;
        int ChariotWork = -1, HarnessWork = -1; ///< what the workshop has done of an order, below 0 without one
    };

    enum EGear { CHARIOT, HARNESS_GEAR, NUM_GEAR };
    struct sGear { const char* Name; JOBS Craft; int Price, Materials, Work; };
    const sGear& gear(int what);

    /// What she drives this week.
    struct sDrive {
        std::vector<const sHorse*> Horses;      ///< of the player, two at the most
        double Quality = RENTED_QUALITY;        ///< of the two together
        double Harmony = 0;
        int Chariot = STEP_POINTS;
        bool Harness = false;
        bool Substitute = false;                ///< one of her two horses is hurt
        int cost() const;                       ///< of a race
    };
    double pair_quality(double first, double second);

    class cStable {
    public:
        /// What the player wants for all of his racers without asking him.
        struct sWishes {
            int Breed = NO_BREED;
            bool Spare = false;
            bool Gear = false;                  ///< better chariots and a harness
            bool Buys = false;                  ///< the town sells the gear that nobody of his makes
        };
        sWishes Wishes;

        void reset();
        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

        // ----- to look at
        const std::vector<sHorse>& horses() const { return m_Horses; }
        const sHorse* find(int id) const;
        std::vector<const sHorse*> horses(const sGirl& girl) const;     ///< her two and then her spare one
        sTeam team(const sGirl& girl) const;
        sDrive drive(const sGirl& girl) const;
        bool has_anything(const sGirl& girl) const;
        std::string horses_text(const sGirl& girl) const;               ///< "Storm 64 and Ash 58"

        // ----- what the player does. The reason why it can not be done, or empty.
        std::string why_no_horse(const sGirl& girl) const;
        std::string why_no_gear(const sGirl& girl, int what) const;
        bool buy_horse(sGirl& girl, int breed, bool spare);
        /// A horse from the stables. In the pair it takes a free place or that of the worse one, which becomes free.
        bool give(const sGirl& girl, int horse, bool spare);
        bool sell(int horse);                   ///< one that nobody drives
        bool buy_gear(sGirl& girl, int what);
        void order(const sGirl& girl, int what);
        void cancel(const sGirl& girl, int what);
        void release(const sGirl& girl);        ///< all of hers goes back to the stables

        // ----- the races
        void raced(const sGirl& girl);
        /// One of the horses she drives has had an accident: its name, or nothing if it was a rented one.
        std::string hurt(const sGirl& girl);

        // ----- the week
        void begin_week();                      ///< the free horses, and the orders for all
        void week_end();                        ///< the fodder, the age of the horses and what is bought for all
        /// A craftswoman works on the orders and takes what she needs of her `points`.
        kit::sWorked work(cBuilding& workshop, JOBS craft, int& points);
        int orders(JOBS craft) const;

    private:
        sHorse* get(int id);
        sTeam* get_team(std::uint64_t girl);
        sTeam& make_team(const sGirl& girl);
        sHorse& new_horse(int breed);
        void put(const sGirl& girl, sHorse& horse, bool spare);
        void finish(sTeam& team, int what);
        void release(std::uint64_t girl);
        void drop_gone();

        std::vector<sHorse> m_Horses;
        std::vector<sTeam> m_Teams;
        int m_NextId = 1;
        int m_Chariots[STEPS + 1] = {};         ///< that nobody uses, by their step
        int m_Harness = 0;
    };
}

#endif // WM_STABLE_H
