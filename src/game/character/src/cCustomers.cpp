/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
 * who meet on http://pinkpetal.org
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
#include "WinnersEvening.h"
#include "Admirers.h"
#include "Parade.h"
#include "Fear.h"
#include "character/cCustomers.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "IGame.h"
#include "Factions.h"
#include "TownEvents.h"
#include "Districts.h"
#include "cRival.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include <algorithm>
#include <sstream>
#include <tuple>
#include "traits/ITraitsCollection.h"
extern cRng g_Dice;

// constructors + destructors
cCustomers::cCustomers()
{
    ChangeCustomerBase();
    //    m_Last=0;
}
cCustomers::~cCustomers() = default;
sCustomer::sCustomer() : ICharacter( g_Game->create_traits_collection() )
{
    m_IsWoman = false;
    m_Amount = 1;
    m_Class = 1;
    m_Official = false;
    m_Money = 100;
    for (auto& m_Stat : m_Stats)        m_Stat.m_Value = 50;
    for (auto& m_Skill : m_Skills)        m_Skill.m_Value = 50;
    m_GoalA = m_GoalB = m_GoalC = 0;
    m_Fetish = 0;
    m_SexPref = m_SexPrefB = (SKILLS)0;
    m_ParticularGirl = 0;
}

void sCustomer::SetGoals()
{
    int a = g_Dice % NUM_GOALS, b = g_Dice % NUM_GOALS, c = g_Dice % NUM_GOALS;

    if ((g_Dice.percent(50) && a == GOAL_FIGHT) || (g_Dice.percent(80) && a == GOAL_RAPE))
    {
        m_GoalA  = GOAL_SEX;
        m_GoalB  = GOAL_FIGHT;
        m_GoalC  = GOAL_RAPE;
        return;
    }


    // GOAL_UNDECIDED
    // GOAL_FIGHT
    // GOAL_RAPE
    // GOAL_SEX
    // GOAL_GETDRUNK
    // GOAL_GAMBLE
    // GOAL_ENTERTAINMENT
    // GOAL_XXXENTERTAINMENT
    // GOAL_MASSAGE
    // GOAL_STRIPSHOW
    // GOAL_FREAKSHOW
    // GOAL_CULTURALEXPLORER
    // GOAL_OTHER

    m_GoalA = a;
    m_GoalB = b;
    m_GoalC = c;
}


void sCustomer::Setup(int social_class, cBuilding& brothel)
{
// It may be a group of people looking for group sex (5% chance)
    if (g_Dice.percent(5)) // changed to bring to documented 5%, consider rasing to 10 or 15, was 4. -PP
    {
        m_IsWoman = false;
        m_Amount = (g_Dice % 3) + 2; // was +1 this allowed groups of 1 -PP
    }
    else    // Then it is just one customer
    {
        m_Amount = 1;
        // 15% chance they are a woman since women don't come often
        m_IsWoman = g_Dice.percent(15);
    }

    // get their stats generated
    for (auto& m_Stat : m_Stats)    m_Stat.m_Value = g_Dice.in_range(10, 100);
    for (auto& m_Skill : m_Skills)    m_Skill.m_Value = g_Dice.in_range(10, 100);

    SetGoals();

    // generate their fetish
    m_Fetish = g_Dice%NUM_FETISH;
    if (m_Fetish == FETISH_SPECIFICGIRL)
        m_ParticularGirl = g_Dice%brothel.num_girls();

    // generate their sex preference
    std::tie(m_SexPref, m_SexPrefB) = wishes(m_IsWoman, m_Amount > 1);

    m_Official = g_Dice.percent(2);    // are they an official
    m_Class = social_class;
    // stage R2: the customers' money is the ceiling of a girl's price (they ask the price first), so it follows the
    // prices of the job analysis: a poor customer has 30 to 179 gold, a middle class one 90 to 389 (half as much
    // before, when the money did not matter: the game gave a customer what he was missing)
    if (m_Class == 1)    { m_Money = (g_Dice % 2000) + 600; }
    else if (m_Class == 2)    { m_Money = (g_Dice % 300) + 90; }
    else     { m_Money = (g_Dice % 150) + 30; }

    if (g_Dice.percent(4 + m_Amount))
    {
        gain_trait(traits::AIDS, 10);
        gain_trait(traits::CHLAMYDIA, 25);
        gain_trait(traits::SYPHILIS, 40);
        gain_trait(traits::HERPES, 60);
    }
    m_Money *= m_Amount;
}

std::pair<SKILLS, SKILLS> sCustomer::wishes(bool woman, bool group)
{
    SKILLS first{}, second{};
    if (woman)
    {
        int b = g_Dice.d100();
        if (b < 20)
        {
            first = SKILL_BEASTIALITY;
            if (g_Dice.percent(80))    second = SKILL_LESBIAN;
            else                    second = SKILL_BDSM;
        }
        else if (b < 40)
        {
            first = SKILL_BDSM;
            if (g_Dice.percent(80))    second = SKILL_LESBIAN;
            else                    second = SKILL_BEASTIALITY;
        }
        else
        {
            first = SKILL_LESBIAN;
            if (g_Dice.percent(40))    second = SKILL_BEASTIALITY;
            else                    second = SKILL_BDSM;
        }
    }
    else if (group)
    {
        int b = g_Dice.d100();
        if (b < 10)    // bachelor party
        {
            first = SKILL_STRIP;
            second = SKILL_GROUP;
        }
        else
        {
            first = SKILL_GROUP;
            second = SKILL_STRIP;
        }
    }
    else
    {
        int b = g_Dice.d100();
        /* */if (b < 20)    first = SKILL_NORMALSEX;        // 20%
        else if (b < 38)    first = SKILL_ANAL;            // 18%
        else if (b < 52)    first = SKILL_BDSM;            // 14%
        else if (b < 65)    first = SKILL_BEASTIALITY;        // 13%
        else if (b < 77)    first = SKILL_ORALSEX;            // 12%
        else if (b < 87)    first = SKILL_TITTYSEX;        // 10%
        else if (b < 94)    first = SKILL_HANDJOB;            // 7%
        else if (b < 99)    first = SKILL_FOOTJOB;            // 5%
        else /*       */    first = SKILL_STRIP;            // 1%

        b = g_Dice.d100();
        /* */if (b < 20)    second = SKILL_NORMALSEX;        // 20%
        else if (b < 38)    second = SKILL_ANAL;            // 18%
        else if (b < 52)    second = SKILL_BDSM;            // 14%
        else if (b < 65)    second = SKILL_BEASTIALITY;    // 13%
        else if (b < 77)    second = SKILL_ORALSEX;        // 12%
        else if (b < 87)    second = SKILL_TITTYSEX;        // 10%
        else if (b < 94)    second = SKILL_HANDJOB;        // 7%
        else if (b < 99)    second = SKILL_FOOTJOB;        // 5%
        else /*       */    second = SKILL_STRIP;            // 1%

        if (first == second)
        {
            second = (first == SKILL_NORMALSEX ? SKILL_ANAL : SKILL_NORMALSEX);
        }
    }
    return {first, second};
}

std::unique_ptr<sCustomer> cCustomers::CreateCustomer(cBuilding& brothel)
{
    return std::make_unique<sCustomer>(GetCustomer(brothel));
}

// Create 1 customer
sCustomer cCustomers::GetCustomer(cBuilding& brothel)
{
    sCustomer customer;
    int class_ = 3;
    int level = g_Dice % 100;    // what working class are they (0 to 99: d100 gave the poor 1% too many)
    int rich = m_Rich, middle = m_Middle;
    if (brothel.type() == BuildingType::BROTHEL) {
        // stage R2: the class of the brothel decides who comes; the town's week moves it a little
        int poor_share = 0, middle_share = 0, rich_share = 0;
        // stage 6b: and the district it stands in
        establishment::clientele(brothel.brothel_class(), m_Rich, poor_share, middle_share, rich_share,
                                 g_Game->factions().standing(factions::EFaction::NOBILITY),
                                 districts::data(districts::home_of(brothel.lot())).GuestShift);
        const int rich_anyway = rich_share;
        establishment::more_rich(establishment::advertising_shift(brothel), poor_share, middle_share, rich_share);
        rich = rich_share;
        middle = rich_share + middle_share;
        customer.m_FromAdvertising = level >= rich_anyway && level < rich;
    }
    /* */if (level < rich)    { class_ = 1; }
    else if (level < middle)    { class_ = 2; }
    else /*                 */    { class_ = 3; }
    customer.Setup(class_, brothel);
    return std::move(customer);
}

void cCustomers::GenerateCustomers(cBuilding& brothel, bool Day0Night1)
{
    m_Customers.clear();
    m_Waiting = 0;

    // TODO Free any existing customers?
    if (brothel.num_girls() == 0) return;    // no girls, no customers
    if (brothel.closed_weeks() > 0) return;  // stage 2c: closed by the court

    std::stringstream ss;
    std::string daynighttime = (Day0Night1 ? "nighttime" : "daytime");
    /*
 *    Stage 2a of the rebuild: the services bring the customers, not the number of girls who live here. A whore brings
 *    as many customers as she can take in a shift (looks, charm, fame and stamina: 2 to 8); a masseuse or a dealer
 *    brings 2 or 3 at night and three quarters of that by day; on the jobs around them (the stripper, the barmaid, the
 *    shows) the second girl brings half of it, the third a quarter and further girls none. Resting girls and the
 *    support jobs bring nobody. Each further kind of service adds 10 %.
 */
    double base = 1;
    int kinds = 0;
    for (int job = 0; job < NUM_JOBS; ++job) {
        auto draw = brothel.customer_draw(static_cast<JOBS>(job));
        if (draw.PerGirl <= 0 && !draw.OwnCustomers) continue;
        int girls = brothel.num_girls_on_job(static_cast<JOBS>(job), Day0Night1);
        if (girls <= 0) continue;
        ++kinds;
        const double shift_factor = Day0Night1 ? 1.0 : 0.75;
        double per_girl = draw.PerGirl * shift_factor;
        if (draw.OwnCustomers) {
            // the whore brings as many customers as she can take, by day as at night
            brothel.girls().visit([&](const sGirl& girl) {
                if (girl.get_job(Day0Night1) != job) return;
                base += cGirls::customers_per_shift(girl.beauty(), girl.charisma(), girl.fame(), girl.constitution());
            });
        } else if (draw.Diminishing) {
            double share = 1.0;
            for (int i = 0; i < std::min(girls, 3); ++i, share /= 2) base += per_girl * share;
        } else {
            base += per_girl * girls;
        }
    }
    int num = int(base);
    ss << "The services of this building attracted " << num << " initial " << daynighttime << " customers.\n \n";
    if (kinds >= 2) {
        int percent = 10 * (kinds - 1);
        int variety = int(base * percent / 100.0 + 0.5);
        ss << "The variety of services (" << kinds << " kinds) attracted " << percent << "% more customers: "
           << variety << ".\n \n";
        num += variety;
    }
/*
 *    the customers attracted by the places fame (for this shift)
 *    is the fame divided by 4 (so a max of 25 people)
 *    they may be culled by randomizing this value
 *    (halved the number -- doc)
 */
    int fame_customers = brothel.m_Fame / 4;
    ss << "The fame of " << brothel.name() << " enticed " << fame_customers << " additional " << daynighttime << " customers to visit.\n \n";
    num += fame_customers;

    // In the casino each 100 gold of advertising adds 6 customers, which is then randomized a little (50% to 150%). A
    // brothel gets richer guests instead (GetCustomer).
    int custsFromAds = 0;
    if (brothel.type() != BuildingType::BROTHEL) {
        custsFromAds = int(establishment::advertising_reach(brothel) * 0.06);
        if (custsFromAds > 0) {
            custsFromAds = g_Dice%custsFromAds + (custsFromAds / 2);
            ss << "You brought in " << custsFromAds << " more " << daynighttime << " customers through advertising.\n \n";
            num += custsFromAds;
        }
    } else if (const int points = establishment::advertising_shift(brothel)) {
        ss << "Your advertising reached the better houses: of 100 " << daynighttime << " customers, " << points <<
              " more were rich.\n \n";
    }

    // filthiness will take away customers
    int LostCustomers = std::max(0, int(brothel.filthiness() / 10));        // was /3, but that was overly harsh; changed to /10
    // stage R2: the dockers do not mind the dirt, the nobility does
    if (brothel.type() == BuildingType::BROTHEL) {
        LostCustomers = std::max(0, (int)(brothel.filthiness() *
                                          establishment::class_data(brothel.brothel_class()).FilthFactor / 10));
    }
    num -= LostCustomers;
    brothel.m_AdvertisingGuests += std::max(0, std::min(custsFromAds, num));

    if (LostCustomers <= 0)    ss << brothel.name() << " was spotlessly clean, so you didn't lose any " << daynighttime << " customers due to filthiness.";
    else/*               */    ss << "You lost " << LostCustomers << " " << daynighttime << " customers due to the filthiness of " << brothel.name() << ".";

    // Security does not change the number of customers. It used to scare them away above 2000 (a level guards never
    // reach) and attract 0 to 2 below it; stage 1 of the rebuild removed that extra mechanic.
    brothel.AddMessage(ss.str());


    // a district has only so many guests for the player's brothels in it
    brothel.m_GuestsMissing[Day0Night1 ? 1 : 0] = 0;
    if (brothel.type() == BuildingType::BROTHEL && num > 0) {
        const auto district = districts::home_of(brothel.lot());
        auto& guests = taken().Guests[Day0Night1 ? 1 : 0];
        int left = districts::guests_limit(district);
        for (const auto& building : g_Game->buildings().buildings()) {
            auto theirs = guests.find(building.get());
            if (building.get() == &brothel || theirs == guests.end()) continue;
            if (districts::home_of(building->lot()) == district) left -= theirs->second;
        }
        left = std::max(0, left);
        if (num > left) {
            brothel.AddMessage("There are only " + std::to_string(districts::guests_limit(district)) + " guests " +
                               districts::in(district) + " for you this " + (Day0Night1 ? "night" : "day") + ": " +
                               std::to_string(num - left) + " fewer than your girls and your fame "
                               "could bring.");
            brothel.m_GuestsMissing[Day0Night1 ? 1 : 0] = num - left;
            num = left;
        }
        guests[&brothel] = num;
    }

    // stage 3c: whoever holds the district of the brothel gets its guests: the player's men send them in, a rival's
    // send them away
    if (brothel.type() == BuildingType::BROTHEL && num > 0) {
        const auto district = districts::home_of(brothel.lot());
        const int change = num * districts::guests_percent(district, nullptr) / 100;
        if (change > 0) {
            brothel.AddMessage("You hold most of the businesses " + std::string(districts::in(district)) +
                               ", and your men send " + std::to_string(change) + " more " + daynighttime +
                               " customers your way.");
        } else if (change < 0) {
            const cRival* rival = districts::rival_majority(district);
            brothel.AddMessage((rival ? rival->m_Name : std::string("A rival")) + " holds most of the businesses " +
                               districts::in(district) + ", and its men steer " + std::to_string(-change) + " " +
                               daynighttime + " customers away from you.", EVENT_WARNING);
        }
        num += change;
        // stage 8 of the arena: the winner of the big tournament went through this district
        num += parade::more_guests(brothel, num, Day0Night1);
    }

    if (num < 0)    num = 0;  // negative number of customers doesn't make sense

    for (int i = 0; i < num; i++)
    {
        Add(CreateCustomer(brothel));
    }

    // stage 3b: a church against you preaches against the brothels, and some of the middle class listen
    if (brothel.type() == BuildingType::BROTHEL) {
        const int sermon = factions::sermon_percent(g_Game->factions().standing(factions::EFaction::CHURCH));
        if (sermon > 0) {
            const auto before = m_Customers.size();
            m_Customers.erase(std::remove_if(m_Customers.begin(), m_Customers.end(), [&](const auto& customer) {
                return customer->m_Class == 2 && g_Dice.percent(sermon);
            }), m_Customers.end());
            const auto stayed = before - m_Customers.size();
            if (stayed > 0) {
                brothel.AddMessage("The priests preach against your brothels: " + std::to_string(stayed) +
                                   (stayed == 1 ? " middle-class customer stayed" : " middle-class customers stayed") +
                                   " away.", EVENT_WARNING);
            }
        }
    }

    // stage 5d: where the player is feared, some of the middle class keep away from his brothels
    if (brothel.type() == BuildingType::BROTHEL) {
        const int scared = fear::guests_percent(fear::of_building(brothel));
        if (scared > 0) {
            const auto before = m_Customers.size();
            m_Customers.erase(std::remove_if(m_Customers.begin(), m_Customers.end(), [&](const auto& customer) {
                return customer->m_Class == 2 && g_Dice.percent(scared);
            }), m_Customers.end());
            const auto stayed = before - m_Customers.size();
            if (stayed > 0) {
                brothel.AddMessage("The town fears you " + std::string(districts::in(fear::of_building(brothel))) +
                                   ": " + std::to_string(stayed) + (stayed == 1 ? " middle-class customer stayed"
                                                                                 : " middle-class customers stayed") +
                                   " away.", EVENT_WARNING);
            }
        }
    }

    // stage 3b: the guard closed the street to the brothel, or a preacher stands in front of it, for a week
    if (brothel.type() == BuildingType::BROTHEL) {
        const int away = g_Game->town_events().kept_away(brothel);
        if (away > 0) {
            const auto before = m_Customers.size();
            m_Customers.erase(std::remove_if(m_Customers.begin(), m_Customers.end(), [&](const auto&) {
                return g_Dice.percent(away);
            }), m_Customers.end());
            const auto stayed = before - m_Customers.size();
            if (stayed > 0) {
                const std::string& reason = g_Game->town_events().kept_away_reason();
                brothel.AddMessage((reason.empty() ? std::string("Trouble in the street") : reason) + ": " +
                                   std::to_string(stayed) + (stayed == 1 ? " customer stayed" : " customers stayed") +
                                   " away.", EVENT_WARNING);
            }
        }
    }

    // stage 2b, the casino and the brothels: of the rich guests who won at your tables, one in two comes on to a brothel
    if (brothel.type() == BuildingType::BROTHEL) {
        int winners = 0;
        for (int i = 0; i < g_Game->buildings().num_buildings(); ++i) {
            cBuilding& other = g_Game->buildings().get_building(i);
            if (other.type() != BuildingType::CASINO) continue;
            winners += other.m_RichWinners;
            other.m_Given.Guests += other.m_RichWinners / casino_link::WINNERS_PER_CUSTOMER;
            other.m_RichWinners = 0;
        }
        const int celebrating = winners / casino_link::WINNERS_PER_CUSTOMER;
        for (int i = 0; i < celebrating; ++i) {
            auto customer = std::make_unique<sCustomer>();
            customer->Setup(1, brothel);    // rich
            Add(std::move(customer));
        }
        brothel.m_Given.Guests += celebrating;
        if (celebrating > 0) {
            brothel.AddMessage(std::to_string(celebrating) + (celebrating == 1 ? " rich guest" : " rich guests") +
                               " came over from your casino to celebrate their winnings.");
        }
        // and those who want to see the winner of the big tournament or who have met a fighter they admire
        for (int i = evening::guests(brothel, Day0Night1) + admirers::guests(brothel, Day0Night1); i > 0; --i) {
            auto customer = std::make_unique<sCustomer>();
            customer->Setup(1, brothel);
            Add(std::move(customer));
        }
    } else if (brothel.type() == BuildingType::CASINO &&
               brothel.num_girls_on_job(JOB_DEALER, Day0Night1) > 0) {
        for (int i = admirers::guests(brothel, Day0Night1); i > 0; --i) {
            auto customer = std::make_unique<sCustomer>();
            customer->Setup(2, brothel);    // of the middle class
            Add(std::move(customer));
        }
        int rich = 0;
        for (const auto& customer : m_Customers) {
            if (customer->m_Class == 1) ++rich;
        }
        brothel.m_RichWinners = int(rich * casino_link::WINNER_SHARE);
    }

    m_Waiting = static_cast<int>(m_Customers.size());
}

cCustomers::sTaken& cCustomers::taken() {
    const int week = static_cast<int>(g_Game->get_weeks_played());
    if (week != m_TakenWeek) {
        m_TakenWeek = week;
        m_Taken = sTaken{};
    }
    return m_Taken;
}

int cCustomers::take_street_customers(districts::EDistrict district, bool is_night, int wanted) {
    int& gone = districts::at(taken().Street[is_night ? 1 : 0], district);
    const int found = std::max(0, std::min(wanted, districts::street_guests_limit(district) - gone));
    gone += found;
    return found;
}

void cCustomers::AdjustNumCustomers(int amount) {
    m_Waiting = std::max(0, m_Waiting + amount);
}

void cCustomers::ChangeCustomerBase()
{
    m_Rich = g_Dice % 31 + 10;                // 10-40% Rich
    m_Middle = g_Dice % 41 + 10 + m_Rich;    // 10-50% Middle
    // leaving 10-80% poor
}

void cCustomers::Add(std::unique_ptr<sCustomer> cust)
{
    m_Customers.push_back(std::move(cust));
}

int cCustomers::GetNumCustomers()
{
    return m_Waiting;
}
