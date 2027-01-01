/*
 * Copyright 2009-2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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

#include <algorithm>
#include "cGirlGangFight.h"
#include "FarmJobs.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/cCustomers.h"
#include "Household.h"
#include "IGame.h"
#include "cGirls.h"
#include "sStorage.h"
#include "Kitchen.h"
#include "cFarm.h"
#include "Stable.h"
#include "TownDemand.h"
#include "cInventory.h"
#include "cGold.h"
#include "buildings/cDungeon.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/lust.h"
#include "jobs/cJobManager.h"

namespace settings {
    extern const char* SLAVE_MARKET_UNIQUE_CHANCE;
}

extern const char* const HerdCareInteractionId;

namespace {
    /// the part of her performance that goes into the kitchen after the fields, and after the herd
    constexpr double BAKING_SHARE = 0.5;
    constexpr double BUTCHERING_SHARE = 0.5;
    constexpr int KICKED_HEALTH = 5;    ///< a kick of an animal leaves her at least so much
    constexpr int KICKED_WARNING = 20;  ///< and below this the player hears of it
    constexpr int HORSES_PAY = 5;       ///< for a shift with the horses
}

cFarmJobFarmer::cFarmJobFarmer() : GenericCraftingJob(JOB_FARMER, "Farmer.xml") {
}

void cFarmJobFarmer::DoWorkEvents(sGirl& girl, cGirlShift& shift) const {
    int roll_a = shift.d100(), roll_b = shift.d100(), roll_c = shift.d100();
    auto& ss = shift.data().EventMessage;

    //    Job Performance            //

    double foodproduced = shift.performance();
    int alchemyproduced = 0;
    int goodsproduced = 0;

    foodproduced *= performance_based_lookup(shift, 2.0, 2.5, 3.0, 3.5, 4.0, 5.0);
    roll_a += performance_based_lookup(shift, -10, -2, 0, 2, 5, 10);
    roll_b += performance_based_lookup(shift, -10, -5, 0, 10, 18, 25);

    //    Enjoyment and Tiredness        //

    int tired = (300 - shift.performance());    // this gets divided in roll_a by (8, 10 or 12) so it will end up around 0-40 tired
    if (roll_a <= 10)
    {
        tired /= 8;
        shift.data().Enjoyment -= shift.uniform(0, 2);
        if (roll_b < 20)    // injury
        {
            girl.health(-shift.uniform(1, 5));
            foodproduced *= 0.8;
            if (shift.chance(girl.magic() / 2))
            {
                girl.mana(-shift.uniform(10, 20));
                ss << "While trying to use magic to do her work for her, the magic rebounded on her";
            }
            else ss << "She cut herself while working";
            if (girl.is_dead())
            {
                ss << " killing her.";
                g_Game->push_message(girl.FullName() + " was killed in an accident at the Farm.", COLOR_WARNING);
                return;
            }
            else ss << ".";
        }
        else    // unhappy
        {
            foodproduced *= 0.9;
            ss << "She did not like working in the fields today.";
            girl.happiness(-shift.uniform(0, 10));
        }
    }
    else if (roll_a >= 90)
    {
        tired /= 12;
        foodproduced *= 1.1;
        shift.data().Enjoyment += shift.uniform(0, 2);
        /* */if (roll_b < 50)    ss << "She kept a steady pace by humming a pleasant tune.";
        else /*            */    ss << "She had a great time working today.";
    }
    else
    {
        tired /= 10;
        shift.data().Enjoyment += shift.uniform(0, 1);
        ss << "The shift passed uneventfully.";
    }
    ss << "\n \n";

    //    Create Items                //

    if (shift.chance((girl.farming() + girl.magic()) / 10) && shift.chance(shift.performance() / 10))
    {
        std::string itemname; int itemnumber = 1;
        /* */if (roll_c > 30)    { itemname = "Nut of Knowledge";        itemnumber = (roll_c > 90 ? shift.uniform(2, 4) : 1); }
        else if (roll_c > 10)    { itemname = "Mango of Knowledge";        itemnumber = (roll_c > 28 ? 2 : 1); }
        else/*            */    { itemname = "Watermelon of Knowledge"; itemnumber = (roll_c == 9 ? 2 : 1); }

        auto* item = g_Game->inventory_manager().GetItem(itemname);
        if (item)
        {
            g_Game->player().add_item(item, itemnumber);
            ss << "While picking crops, ${name} sensed a magical aura and found ";
            if (itemnumber == 1) ss << "a"; else ss << itemnumber;
            ss << " " << itemname << ".\n";
            foodproduced -= itemnumber;
        }
    }
    if (shift.chance(girl.herbalism() / 2) && shift.chance(shift.performance() / 10))
    {
        alchemyproduced = shift.uniform(1, girl.herbalism() / 10);
        ss << "While sorting the day's haul, ${name} came across ";
        if (alchemyproduced == 1) ss << "a specimen";
        else ss << alchemyproduced << " specimens";
        ss << " that would work well in potions.\n";
        foodproduced -= alchemyproduced;
    }
    if (shift.chance(girl.crafting() / 2) && shift.chance(shift.performance() / 10))
    {
        goodsproduced = shift.uniform(1, girl.crafting() / 10);
        ss << "${name} created ";
        if (goodsproduced == 1) ss << "a little toy";
        else ss << goodsproduced << " little toys";
        ss << " from the unusable parts of her crops.\n";
    }
    if (foodproduced <= 0) foodproduced = 0;

    //    Money                    //

    // slave girls not being paid for a job that normally you would pay directly for do less work
    if (girl.is_unpaid())
    {
        foodproduced *= 0.9;
    }
    shift.data().Wages += (int)foodproduced / 100; // `J` Pay her based on how much she brought in

    //    Finish the shift            //

    if (foodproduced > 0)
    {
        produce::store(shift.building(), produce::FOOD, (int)foodproduced);
        ss << "\n${name} brought in " << (int)foodproduced << " units of food.";
    }
    produce::store(shift.building(), produce::ALCHEMY, (int)alchemyproduced);
    produce::store(shift.building(), produce::TOYS, (int)goodsproduced);

    // Update Enjoyment
    if (shift.performance() < 50) shift.data().Enjoyment -= 1;
    if (shift.performance() < 0) shift.data().Enjoyment -= 1;    // if she doesn't do well at the job, she enjoys it less
    if (shift.performance() > 200) shift.data().Enjoyment *= 2;        // if she is really good at the job, her enjoyment (positive or negative) is doubled
    if (tired > 0) girl.tiredness(tired);

    // what is left of her shift she bakes
    craft_points(shift) *= BAKING_SHARE;
}

namespace {
    /// what a marketer gets for a beast, by her skill
    constexpr int BEAST_PRICE_MIN = 60;
    constexpr int BEAST_PRICE_MAX = 100;
}

cFarmJobMarketer::cFarmJobMarketer() : cSimpleJob(JOB_MARKETER, "FarmMarketer.xml") {
}

double cFarmJobMarketer::GetPerformance(const sGirl& girl, bool estimate) const {
    double basic = cBasicJob::GetPerformance(girl, estimate);
    if (girl.morality() > 50)          basic -= 5;    // too honest to cheat the customer
    else if (girl.morality() < -50)    basic -= 5;    // too crooked to be trusted with an honest price
    return basic;
}

void cFarmJobMarketer::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    int roll_a = shift.d100();
    auto& ss = shift.data().EventMessage;

    //    Create Items                //
    int ForSale_HandmadeGoods = g_Game->storage().get_excess_goods();
    // what your girls eat this week stays, and a beast for each fight of the arena
    int ForSale_Beasts = std::max(0, g_Game->storage().get_excess_beasts() - arena::beasts_needed());
    int ForSale_Food = std::max(0, g_Game->storage().get_excess_food() - kitchen::need());
    int ForSale_Drinks = g_Game->storage().get_excess_drinks();
    int ForSale_Alchemy =g_Game->storage().get_excess_alchemy();

    double pricemultiplier = 1.0;

    // `J` Farm Bookmark - adding in items that can be created in the farm
    if (ForSale_Food >= 10000 && shift.chance(5))
    {
        std::shared_ptr<sGirl> ugirl = nullptr;
        int cost = 10000;
        if (ForSale_Food >= 15000 && shift.chance( g_Game->settings().get_percent( settings::SLAVE_MARKET_UNIQUE_CHANCE ).as_percentage() ))
        {
            cost = 15000;
            ugirl = g_Game->GetRandomUniqueGirl(true);                // Unique girl type
        }
        if (ugirl == nullptr)        // if not unique or a unique girl can not be found
        {
            cost = 10000;
            ugirl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);    // create a random girl
        }
        if (ugirl)
        {
            std::stringstream Umsg;
            // improve her a bit because she should be a good girl to be traded
            ugirl->tiredness(-100);                    ugirl->happiness(100);        ugirl->health(100);
            ugirl->charisma(shift.uniform(10, 40));            ugirl->beauty(shift.uniform(10, 20));
            ugirl->constitution(shift.uniform(-10, 30));        ugirl->intelligence(shift.uniform(-5, 10));
            ugirl->confidence(shift.uniform(-20, 10));        ugirl->agility(shift.uniform(-5, 20));
            ugirl->strength(shift.uniform(1, 20));            ugirl->obedience(shift.uniform(10, 50));
            ugirl->spirit(shift.uniform(-50, 50));            ugirl->morality(shift.uniform(10, 50));
            ugirl->refinement(shift.uniform(-10, 30));        ugirl->dignity(shift.uniform(-20, 20));
            ugirl->service(shift.uniform(10, 40));            ugirl->performance(shift.uniform(0, 5));
            ugirl->crafting(shift.uniform(0, 10));                ugirl->herbalism(shift.uniform(0, 5));
            ugirl->farming(shift.uniform(0, 10));                ugirl->brewing(shift.uniform(0, 5));
            ugirl->animalhandling(shift.uniform(0, 10));            ugirl->cooking(shift.uniform(0, 20));

            Umsg << "${name} was purchased by Farm Marketer " << girl.FullName() << " in exchange for " << cost << " units of food.\n";
            ugirl->AddMessage(Umsg.str(), EImageBaseType::PROFILE, EVENT_DUNGEON);
            ss << "\n \nA merchant from a far off village brought a girl from his village to trade for " << cost << " units of food.\n" << ugirl->FullName() << " is yours now. ";

            ss << g_Game->household().arrive(std::move(ugirl), DUNGEON_NEWGIRL) << "\n";
            g_Game->storage().add_to_food(-cost);
            produce::sold(shift.building(), produce::FOOD, cost);
        }
    }

    //    Job Performance            //

    add_performance_text(shift);
    pricemultiplier += performance_based_lookup(shift, -0.5, -0.2, 0.0, 0.2, 0.5, 1.0);

    //    Enjoyment and Tiredness        //

    if (roll_a <= 10)
    {
        shift.data().Enjoyment -= shift.uniform(0, 2);
        pricemultiplier -= 0.1;
        girl.happiness(-shift.uniform(0, 10));
        ss << "She did not like selling things today.";
    }
    else if (roll_a >= 90)
    {
        pricemultiplier += 0.1;
        shift.data().Enjoyment += shift.uniform(0, 2);
        girl.happiness(shift.uniform(0, 7));
        ss << "She had a great time selling today.";
    }
    else
    {
        shift.data().Enjoyment += shift.uniform(0, 1);
        ss << "The shift passed uneventfully.";
    }
    ss << "\n \n";

    //    Money                    //

    double gold = 0.0;
    // Start with how many of each she can sell: a performance of 200 sells all handmade goods, food and drinks in one
    // shift, beasts need 250 and potions 300. What is left waits for the next shift.
    int Sell_HandmadeGoods  = std::min(ForSale_HandmadeGoods,    (int)(shift.performance() / 200.0 * ForSale_HandmadeGoods));
    int Sell_Beasts         = std::min(ForSale_Beasts,           (int)(shift.performance() / 250.0 * ForSale_Beasts));
    int Sell_Food           = std::min(ForSale_Food,             (int)(shift.performance() / 200.0 * ForSale_Food));
    int Sell_Drinks         = std::min(ForSale_Drinks,           (int)(shift.performance() / 200.0 * ForSale_Drinks));
    int Sell_Alchemy        = std::min(ForSale_Alchemy,          (int)(shift.performance() / 300.0 * ForSale_Alchemy));

    // for how much
    // the town pays less for more of the same goods, whoever sells them; her skill counts on top of what it pays
    auto town_pays = [](produce::EProduce what, double worth) {
        return g_Game->town_demand().sell(town_demand::kind_of(what), worth);
    };
    gold += pricemultiplier * town_pays(produce::TOYS, produce::price(produce::TOYS) * Sell_HandmadeGoods);
    const double beast_price = produce::price(produce::BEASTS);
    gold += std::clamp(pricemultiplier * beast_price, double(BEAST_PRICE_MIN), double(BEAST_PRICE_MAX)) / beast_price *
            town_pays(produce::BEASTS, beast_price * Sell_Beasts);
    gold += pricemultiplier * town_pays(produce::FOOD, produce::price(produce::FOOD) * Sell_Food);
    gold += pricemultiplier * town_pays(produce::DRINKS, produce::price(produce::DRINKS) * Sell_Drinks);
    gold += pricemultiplier * town_pays(produce::ALCHEMY, shift.uniform(10, 150) * Sell_Alchemy);

    // remove them from the count
    g_Game->storage().add_to_goods(-Sell_HandmadeGoods);
    g_Game->storage().add_to_beasts(-Sell_Beasts);
    g_Game->storage().add_to_food(-Sell_Food);
    g_Game->storage().add_to_drinks(-Sell_Drinks);
    g_Game->storage().add_to_alchemy(-Sell_Alchemy);
    produce::sold(shift.building(), produce::TOYS, Sell_HandmadeGoods);
    produce::sold(shift.building(), produce::BEASTS, Sell_Beasts);
    produce::sold(shift.building(), produce::FOOD, Sell_Food);
    produce::sold(shift.building(), produce::DRINKS, Sell_Drinks);
    produce::sold(shift.building(), produce::ALCHEMY, Sell_Alchemy);
    // tell the player
    if (gold > 0)    // something was sold
    {
        ss << "${name} was able to sell:\n";

        if (Sell_HandmadeGoods > 0)
        {
            if (Sell_HandmadeGoods == ForSale_HandmadeGoods) ss << "All " << Sell_HandmadeGoods;
            else ss << Sell_HandmadeGoods << " of the " << ForSale_HandmadeGoods;
            ss << " Handmade Goods.\n";
        }
        if (Sell_Beasts > 0)
        {
            if (Sell_Beasts == ForSale_Beasts) ss << "All " << Sell_Beasts;
            else ss << Sell_Beasts << " of the " << ForSale_Beasts;
            ss << " Beasts.\n";

        }
        if (Sell_Food > 0)
        {
            if (Sell_Food == ForSale_Food) ss << "All " << Sell_Food;
            else ss << Sell_Food << " of the " << ForSale_Food;
            ss << " Food.\n";
        }
        if (Sell_Drinks > 0)
        {
            if (Sell_Drinks == ForSale_Drinks) ss << "All " << Sell_Drinks;
            else ss << Sell_Drinks << " of the " << ForSale_Drinks;
            ss << " Drinks.\n";
        }
        if (Sell_Alchemy > 0)
        {
            if (Sell_Alchemy == ForSale_Alchemy) ss << "All " << Sell_Alchemy;
            else ss << Sell_Alchemy << " of the " << ForSale_Alchemy;
            ss << " Alchemy Items.\n";
        }
        ss << "She made a total of " << (int)gold << " from it all.\nShe gets 1% of the sales: " << (int)(gold / 100)<<".\nThe rest goes directly into your coffers.\n \n";
        shift.data().Wages += (int)(gold / 100); // `J` Pay her based on how much she brought in
        gold -= (int)(gold / 100);
        shift.data().Enjoyment += (int)(shift.data().Wages / 100);        // the more she gets paid, the more she likes selling
    }

    //    Finish the shift            //

    // Money
    shift.building().m_Finance.farm_income(gold);
}

namespace {
    /// The mood of the animals in this shift, which changes what she gets from them.
    void work_with_animals(sGirl& girl, cGirlShift& shift, int roll, double& yield)
    {
        auto& ss = shift.data().EventMessage;
        if (roll <= 10)
        {
            shift.data().Enjoyment -= shift.uniform(1, 3);
            ss << "The animals were uncooperative and some didn't even let her get near them.\n";
            if (shift.chance(20))
            {
                shift.data().Enjoyment--;
                ss << "Several animals got out and ${name} had to chase them down.\n";
                girl.happiness(-shift.uniform(1, 5));
                girl.tiredness(shift.uniform(1, 15));
                yield *= 0.8;
            }
            if (shift.chance(20))
            {
                shift.data().Enjoyment--;
                // it hurts, but nobody dies of it
                const int healthmod = std::min(shift.uniform(1, 10), std::max(0, girl.health() - KICKED_HEALTH));
                girl.health(-healthmod);
                girl.happiness(-shift.uniform(healthmod, 2 * healthmod));
                ss << "One of the animals kicked ${name} and ";
                ss << (healthmod > 5 ? "" : "nearly ") << "broke her arm.\n";
                if (girl.health() < KICKED_WARNING)
                {
                    g_Game->push_message("An animal on the farm has kicked " + girl.FullName() + ", and she is in a bad state. She needs rest.",
                                         COLOR_WARNING);
                }
                yield *= 0.9;
            }
        }
        else if (roll >= 90)
        {
            shift.data().Enjoyment += shift.uniform(1, 3);
            ss << "The animals were pleasant and cooperative today.\n";
            yield *= 1.1;
        }
        else
        {
            shift.data().Enjoyment += shift.uniform(0, 1);
            ss << "She had an uneventful day tending the animals.\n";
        }
        // slave girls not being paid for a job that normally you would pay directly for do less work
        if (girl.is_unpaid()) yield *= 0.9;
    }

    /// Now and then a stray follows her home, or she finds something in the hills: "" or the name of the item.
    void find_stray(sGirl& girl, cGirlShift& shift)
    {
        struct sStray { const char* Item; const char* Text; int Weight; };
        static constexpr sStray STRAYS[] = {
                {"Cat", "A stray cat followed her home.", 18},
                {"Black Cat", "A stray black cat followed her home.", 17},
                {"Guard Dog", "A tough looking stray dog helped her with the herd and stayed.", 26},
                {"Death Bear", "A large bear that seems to have had some training came out of the woods and lay down at her feet.", 5},
                {"Pet Spider", "She found a strange looking spider and brought it back in a bottle.", 16},
                {"Fur Stole", "She found a dead animal that was not too badly damaged and made a stole of its fur.", 13},
                {"Fox Stole", "She found a dead fox that was not too badly damaged and made a stole of its fur.", 4},
                {"Echidna's Snake", "A rather obedient and psychic snake let her take it home.", 1},
        };
        int roll = shift.d100();
        for (const auto& stray : STRAYS)
        {
            roll -= stray.Weight;
            if (roll > 0) continue;
            if (const auto* item = g_Game->inventory_manager().GetItem(stray.Item))
            {
                shift.data().EventMessage << stray.Text << "\n";
                g_Game->player().add_item(item);
            }
            return;
        }
    }
}

cFarmJobShepherd::cFarmJobShepherd() : GenericCraftingJob(JOB_SHEPHERD, "FarmShepherd.xml") {
    m_Info.Provides.emplace_back(HerdCareInteractionId);
}

void cFarmJobShepherd::DoWorkEvents(sGirl& girl, cGirlShift& shift) const {
    // the ranchers' herds, for the shift
    shift.provide_interaction(HerdCareInteractionId, farm::HERDS_PER_SHEPHERD);

    const int roll = shift.d100() + performance_based_lookup(shift, -10, -2, 0, 2, 5, 10);
    double food = shift.performance() * performance_based_lookup(shift, 0.5, 0.8, 1.0, 1.2, 1.6, 2.0) * farm::MILK_AND_MEAT;
    work_with_animals(girl, shift, roll, food);

    auto& ss = shift.data().EventMessage;
    shift.data().Wages += (int)food / 100;
    if ((int)food > 0)
    {
        produce::store(shift.building(), produce::FOOD, (int)food);
        ss << "\n${name} brought in milk and meat, " << (int)food << " units of food.\n";
    }
    if (shift.chance(5)) find_stray(girl, shift);

    // what is left of her shift she cuts and smokes the meat
    craft_points(shift) *= BUTCHERING_SHARE;
}

cFarmJobRancher::cFarmJobRancher() : cSimpleJob(JOB_RANCHER, "FarmRancher.xml") {
    m_Info.Consumes.emplace_back(HerdCareInteractionId);
}

void cFarmJobRancher::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    add_performance_text(shift);
    auto& stable = g_Game->stable();
    if (stable.tend(girl, shift.performance())) {
        // the horses know her, and none of them kicks
        shift.data().Enjoyment += shift.uniform(0, 2);
        shift.data().Wages += HORSES_PAY;
        shift.data().EventMessage << "\n${name} looked after the horses of the farm. ";
        const int weeks = stable.weeks_to_young();
        if (weeks > 0) shift.data().EventMessage << "The next young horse needs " << weeks << (weeks == 1 ? " week" : " weeks") << " more.";
        else shift.data().EventMessage << "A young horse is ready for the races.";
        return;
    }
    const int roll = shift.d100() + performance_based_lookup(shift, -10, -2, 0, 2, 5, 10);
    double yield = performance_based_lookup(shift, 0.5, 0.8, 1.0, 1.2, 1.6, 2.0);
    work_with_animals(girl, shift, roll, yield);

    auto& ss = shift.data().EventMessage;
    int beasts = int(shift.performance() / 50.0 * yield);
    const int food = int(shift.performance() / 5.0 * yield);
    const sGirl* shepherd = shift.request_interaction(HerdCareInteractionId);
    if (shepherd)
    {
        beasts += farm::CARED_BEASTS;
        ss << shepherd->FullName() << " looked after the herd, so more of the young lived.\n";
    }
    shift.data().Wages += food / 100 + beasts;

    ss << "\n${name}";
    if (beasts > 0)
    {
        produce::store(shift.building(), produce::BEASTS, beasts);
        ss << " bred " << beasts << (beasts == 1 ? " beast" : " beasts");
    }
    if (food > 0)
    {
        produce::store(shift.building(), produce::FOOD, food);
        ss << (beasts > 0 ? " and" : "") << " sent " << food << " units of meat to the store";
    }
    if (beasts <= 0 && food <= 0) ss << " did not bring in any animals";
    ss << ".";
}

void RegisterFarmJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<cFarmJobFarmer>());
    mgr.register_job(std::make_unique<cFarmJobMarketer>());
    mgr.register_job(std::make_unique<cFarmJobShepherd>());
    mgr.register_job(std::make_unique<cFarmJobRancher>());
}
