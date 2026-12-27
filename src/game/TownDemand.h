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

#ifndef WM_TOWNDEMAND_H
#define WM_TOWNDEMAND_H

#include <array>
#include <string>
#include "Produce.h"
#include "cInventory.h"

class cBuilding;
namespace tinyxml2 { class XMLElement; }

/*!
 * What the town still wants to buy (stage 2 of the changes to the buildings, December 2026). The first STEP gold a week
 * of one kind of goods sell in full, the next STEP for half and the rest for a quarter, so a workshop does better with
 * several crafts than with one. It does not matter who sells: a workshop, a farm or the player in the shop.
 *
 * Things made of bought materials (jewelry, clothes, shoes, arms, ...) count and fall only by the work in them. The town
 * always pays the materials, so nobody works at a loss.
 */
namespace town_demand {
    constexpr int STEP = 1500;

    enum EKind {
        // the produce, in the order of produce::EProduce
        FOOD, DRINKS, TOYS, ALCHEMY, BEASTS,
        // the items
        JEWELRY, CLOTHES, SHOES, ARMS, SUNDRIES,
        NUM_KINDS
    };

    EKind kind_of(produce::EProduce what);
    EKind kind_of(const sInventoryItem& item);
    /// "food", "jewelry", "weapons and armor"
    const char* name(EKind kind);

    /// What the town pays for goods of `worth` after it has bought `before` of them this week.
    double pays(double before, double worth);
    /// What the materials of a thing cost that sells for `worth` in full.
    int materials(int worth);

    class cTownDemand {
    public:
        /// What the town would pay now for goods without materials (food, drinks, beasts, ...).
        double offer(EKind kind, double worth) const;
        /// Sells them: returns what the town pays. The caller books it.
        double sell(EKind kind, double worth);
        /// The same for things, by the usual price for selling an item.
        double offer(const sInventoryItem& item, int amount = 1) const;
        double sell(const sInventoryItem& item, int amount = 1);

        /// What the town bought of a kind this week and last week, at the full price, without materials.
        double sold(EKind kind) const { return m_Sold[kind]; }
        double sold_last_week(EKind kind) const { return m_LastWeek[kind]; }
        /// Whether the next piece no longer sells in full.
        bool sated(EKind kind) const { return m_Sold[kind] >= STEP; }

        void week_end();
        void reset();
        void save(tinyxml2::XMLElement& el) const;
        /// Without an element (an older save) the town has bought nothing yet.
        void load(const tinyxml2::XMLElement* el);

    private:
        std::array<double, NUM_KINDS> m_Sold{};
        std::array<double, NUM_KINDS> m_LastWeek{};
    };

    /// Of the kinds this building makes (the workshop things, the farm produce and treats), those the town had enough of
    /// this week, in one sentence; empty if none.
    std::string enough_text(const cBuilding& building);
}

#endif //WM_TOWNDEMAND_H
