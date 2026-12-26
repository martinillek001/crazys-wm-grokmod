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
#ifndef __CCUSTOMERS_H
#define __CCUSTOMERS_H

#include <map>
#include <memory>
#include <utility>
#include <vector>
#include "Constants.h"
#include "Districts.h"
#include "ICharacter.h"

class cBuilding;
struct sBrothel;

// Individual customers are randomly generated
struct sCustomer : public ICharacter
{
    // Regular Stats
    bool m_IsWoman;        // 0 means a man, 1 means a woman
    int m_Amount;          // how many customers this represents
    int m_Class;           // is the person rich, poor or middle class
    bool m_Official;       // is the person an official of the town

    int m_Money;
    bool m_FromAdvertising = false;     // a rich guest who came because the brothel advertises

    // `J` What the customers want to do in the building
    unsigned char m_GoalA;            // Primary goal
    unsigned char m_GoalB;            // Secondary goal
    unsigned char m_GoalC;            // Backup goal

    unsigned char m_Fetish;           // the customers fetish
    SKILLS m_SexPref;                 // their sex preference
    SKILLS m_SexPrefB;                // their secondary sex preference

    unsigned char m_ParticularGirl;   // the id of the girl he wants

    sCustomer();
    sCustomer(sCustomer&&) = default;

    void Setup(int social_class, cBuilding& brothel);
    /// The acts a customer asks for, the first choice and the second: a woman, a group or a single man (the odds
    /// of Setup, which draws them here). The customers of the rivals' girls ask by them too (rival_girls::work_week).
    static std::pair<SKILLS, SKILLS> wishes(bool woman, bool group);
    void SetGoals();
};

// Customer base
class cCustomers
{
public:
    cCustomers();
    ~cCustomers();

    void GenerateCustomers(cBuilding& brothel, bool Day0Night1 = SHIFT_DAY);    // generates a random amount of possible customers based on the number of poor, rich, and middle class
    std::unique_ptr<sCustomer> CreateCustomer(cBuilding& brothel);

    sCustomer GetCustomer(cBuilding& brothel); // Creates a new customer.
    void ChangeCustomerBase();    // Changes customer base, it is based on how much money the player is bring into the town
    /// The customers of this shift who are still waiting for a girl.
    int GetNumCustomers();
    /// A girl took some of them (a negative amount).
    void AdjustNumCustomers(int amount);
    /// How many of `wanted` customers a girl on the streets of the district finds this shift: the player's girls there
    /// share what the street has (districts::street_guests_limit).
    int take_street_customers(districts::EDistrict district, bool is_night, int wanted);
    void Add(std::unique_ptr<sCustomer> cust);
    //    int GetHappiness();    //mod

private:
    int m_Poor;        // percentage of poor people in the town
    int m_Middle;    // percentage of middle class people in the town
    int m_Rich;        // percentage of rich people in the town

    std::vector<std::unique_ptr<sCustomer>> m_Customers;
    int m_Waiting = 0;    // how many of them no girl has taken yet

    /// What the player's brothels and his girls on the streets took of each district's guests, by day and at night.
    struct sTaken {
        std::map<const cBuilding*, int> Guests[2];    // by brothel, so that a new draw for it replaces the old one
        districts::Counts Street[2]{};
    };
    int m_TakenWeek = -1;
    sTaken m_Taken;
    sTaken& taken();
};

/// Stage 2b: the casino sends some of its winners on to the brothels.
namespace casino_link {
    /// The share of the rich guests at the tables who go home winners in a shift.
    constexpr double WINNER_SHARE = 0.3;
    /// Rich winners for one more customer in a brothel.
    constexpr int WINNERS_PER_CUSTOMER = 2;
}

#endif
