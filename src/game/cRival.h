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
#ifndef __CRIVAL_H
#define __CRIVAL_H

#include <string>
#include "Constants.h"
#include "cNameList.h"
#include "cEvents.h"
#include "Establishment.h"
#include "Districts.h"
#include <vector>
#include <memory>
#include <functional>

namespace tinyxml2 {
    class XMLElement;
}

/// Stage 3a: what the player is to a rival. Diplomacy (cooperation and more) comes after the factions; until then a
/// rival is neutral, or at war with the player.
enum class ERivalRelation {
    NEUTRAL,
    WAR
};

/*!
 * \brief A rival: a brothel on the map and what its owner has to defend it.
 * \details Stage 3a: a rival has exactly one brothel, on a lot of the brothel street, and whoever takes the brothel
 * beats the rival: by force once the rival has no gangs left, or by buying it while the rival is in trouble (see
 * Takeover.h). The rest (gangs, gold, girls, businesses) is the rival's strength. The girls are only a number.
 */
class cRival
{
public:
    bool is_defeated() const;
    bool at_war() const { return m_Relation == ERivalRelation::WAR; }
    /// How many girls the rival's brothel holds: one a room.
    int max_girls() const { return m_Rooms; }
    /// The rival's weekly costs: gangs (more at war), girls and bribes (without the tax).
    int weekly_upkeep() const;
    /// Stage 3a: a rival with less gold than this many weeks of upkeep is in trouble, and sells its brothel.
    static constexpr int TROUBLE_WEEKS = 4;
    /// Stage 3a: below this gold the rival is in trouble: TROUBLE_WEEKS weeks of its upkeep in peace. The war wages
    /// do not count, so that a war bleeds the rival week by week rather than putting it in trouble at once.
    int trouble_line() const;
    /// What a gang of the rival costs a week, and at war (the war wage).
    static constexpr int GANG_WAGE = 90;
    static constexpr int WAR_WAGE = 135;

    // variables
    std::string m_Name;
    std::string m_BrothelName;          ///< stage 3a: the name of the brothel, shown on the map
    std::string m_Lot;                  ///< stage 3a: the lot of the brothel on the map, e.g. "brothel_3"
    establishment::EClass m_Class = establishment::EClass::DIVE;
    int m_Rooms = 25;
    int m_Power = 0;                    ///< how strong the rival's fighters are (`J` added); see cRivalManager::Update
    int m_NumGangs = 3;
    int m_NumGirls = 8;
    int m_Gold = 5000;
    districts::Counts m_Businesses{};   ///< stage 3c: the businesses the rival extorts, by district
    /// All the businesses the rival extorts.
    int businesses() const { return districts::total(m_Businesses); }
    int m_BribeRate = 0;
    int m_Influence = 0;    // based on the bribe rate this is the percentage of influence you have
    ERivalRelation m_Relation = ERivalRelation::NEUTRAL;
    /// stage 3a: the rival has less gold than trouble_line() (and stays so until it has twice that); it hires and buys
    /// nothing and sells its brothel
    bool m_InTrouble = false;
};

class cRivalManager
{
public:
    cRivalManager();
    ~cRivalManager()
    {
    }

    /// The rivals' week. Stage 3c: what they take from the player comes out of `player`, the player's businesses by
    /// district.
    void Update(districts::Counts& player);
    cRival* GetRandomRival(std::function<bool(const cRival&)> predicate={});
    cRival* GetRandomRivalWithGangs();
    cRival* GetRandomRivalWithBusinesses();
    /// The rival the player's sabotage goes after: the one at war with the player, otherwise the one with the most girls.
    cRival* GetRandomRivalToSabotage();
    auto&   GetRivals() { return m_Rivals; }
    cRival* GetRival(int number);
    tinyxml2::XMLElement& SaveRivalsXML(tinyxml2::XMLElement& elRoot);
    bool LoadRivalsXML(const tinyxml2::XMLElement* pRivalManager);
    /// Stage 3a: a rival with a brothel of this class on this lot. The businesses are taken from the free ones.
    cRival& CreateRival(establishment::EClass c, const std::string& lot, int gold, int gangs, int girls, int businesses);
    /// Stage 3a: the rivals of a new game, one on each free lot of the brothel street: two harbour dives, a townhouse
    /// and a noble salon.
    void CreateStartingRivals();
    void RemoveRival(cRival* rival);
    /// A new rival on a free lot of the brothel street; false if there is none.
    bool CreateRandomRival();
    void check_rivals();        // `J` moved from cBrothel
    std::string new_rival_text();    // `J` moved from cBrothel
    void peace_breaks_out();    // `J` moved from cBrothel

    /// Stage 3a: the lots of the brothel street that neither the player nor a rival takes.
    std::vector<std::string> free_lots() const;
    /// Stage 3a: the rival whose brothel stands on this lot.
    cRival* rival_on(const std::string& lot) const;
    /// Stage 3a: the rival at war with the player, if any.
    cRival* enemy() const;
    /// Stage 3a: war with this rival (and peace with the one before): the player's gangs go after it, and its gangs
    /// after the player.
    void declare_war(cRival& rival);
    void make_peace();
    /// Stage 3a: after loading a converted save, the new rivals move into the free lots.
    void after_load();

    int GetNumBusinesses();
    int GetNumRivals()                { return m_Rivals.size(); }
    int GetNumRivalGangs();
    bool NameExists(const std::string& name);
    /// Whether the rivals leave the player alone: the first weeks (stage 2c), unless the player is at war.
    bool player_safe() const          { return m_PlayerSafe && enemy() == nullptr; }
    cRival* get_influential_rival();
    std::string rivals_plunder_pc_gold(cRival* rival);

    const cEvents& GetEvents() const { return m_Events; }
    void AddMessage(std::string message, EEventType event_type = EEventType::EVENT_RIVAL);
private:
    std::vector<std::unique_ptr<cRival>> m_Rivals;
    bool m_PlayerSafe;
    int m_FirstGangWeek = -1;   ///< stage 2c: the week of the player's first gang, for the rivals' protection
    bool m_NewRivals = false;   ///< stage 3a: a converted save wants new rivals (see after_load)
    cDoubleNameList names;

    cEvents m_Events;

    std::string new_brothel_name() const;
};

#endif
