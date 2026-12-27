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

#include "Fear.h"
#include "BrothelJobs.h"
#include "Establishment.h"
#include "CustomerDebts.h"

#include "buildings/cBuildingManager.h"
#include "character/cCustomers.h"
#include "character/cPlayer.h"
#include "cRival.h"
#include "cInventory.h"
#include <sstream>
#include "cGangs.h"
#include "cGangManager.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include "IGame.h"
#include "events.h"
#include "jobs/cJobManager.h"
#include "cGirls.h"
#include "jobs/JobData.h"
#include "character/predicates.h"

namespace {
    // Match image type to the deed done
    // TODO this is duplicated elsewhere!
    sImagePreset skill_to_image(SKILLS type) {
        switch(type) {
            case SKILL_ANAL: return EImageBaseType::ANAL;
            case SKILL_BDSM: return EImageBaseType::BDSM;
            case SKILL_NORMALSEX: return EImageBaseType::VAGINAL;
            case SKILL_BEASTIALITY: return EImageBaseType::BEAST;
            case SKILL_GROUP: return EImagePresets::GANGBANG;
            case SKILL_LESBIAN: return EImagePresets::LESBIAN;
            case SKILL_ORALSEX: return EImagePresets::BLOWJOB;
            case SKILL_TITTYSEX: return EImageBaseType::TITTY;
            case SKILL_HANDJOB: return EImageBaseType::HAND;
            case SKILL_FOOTJOB: return EImageBaseType::FOOT;
            case SKILL_STRIP: return EImageBaseType::STRIP;
            default: return EImageBaseType::VAGINAL;
        }
    }
}

cWhoreJob::cWhoreJob(JOBS job, const char* short_name, const char* description) :
        cSimpleJob(job, "Whore.xml") {
    m_CacheDescription = description;
    m_CacheShortName = short_name;
}

void cWhoreJob::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    /*
    *    WD:    Modified to fix customer service problems.. I hope :)
    *
    *    Change logic as original code is based on linked list of customers
    *    not random generation for each call to GetCustomer()
    *
    *    Pricing issues seem to be resolved with getting lots of money
    *    from customer that cant pay
    *
    *    The numbers I have added need to be tested
    *
    *    Limit number customers a girl can fuck to 10 max
    *
    *    Limit the number of customers a girl can see if they will
    *    fuck her from 5 to Max Customers * 2
    *
    *    Redid the code for deadbeat customers
    *
    *    % shift.chance of customers without any money getting service is
    *  percent(50 - INTELLIGENCE) / 5) where  20 < INTELLIGENCE < 100
    *    If caught will set deadbeat flag
    *
    *    GetCustomer() is generating a lot of poor customers changed
    *    code to add pay to customers funds instead of generating
    *    New customer.
    *
    *    % shift.chance of customer refusing to pay despite having funds is
    *    percent((40 - HAPPINESS) / 2) && percent(CONFIDENCE - 25)
    *    If caught by guards they will pay
    *
    *    Only decrement filthiness when service is performed in brothel
    *
    *    Street Work will not decrement number customers
    *  Street work will only service 66% number of customers
    *    Street Work will only generate 66% of brothel income
    *    Street Work Really needs its own NumCustomers() counter
    *
    *    Rival gangs can damage girls doing Street Work
    *  % shift.chance of destroying rival gang is depended on best of
    *    SKILL_COMBAT & SKILL_MAGIC / 5
    *
    *    Changed message for rival gangs attacking street girls to give
    *    EVENT_WARNING
    *
    *    GROUP sex code caculations now consolidated to one place
    *
    *  Fixed end of shift messages
    *
    *    Fame only to be done in GirlFucks()
    *
    *    Now Base Customer HAPPINESS = 60, code conslidated from 2 places in file
    *
    */

    // how much oral she gave for use with AdjustTraitGroupGagReflex
    const bool bStreetWork = (shift.data().Job == JOB_WHORESTREETS);

    // work out how many customers the girl can service

    // Changed the number of custmers stats add.. reasone was that old value,
    // it was only adding 1 customer per stat, unless stat was 100 for beauty and Charisma. Fame would add a max of 3. and only if was = 10
    // there would be NO point in doing this, if it defaults to NumCusts++ since it is basically the same effect.    -PP

    // Max number on customers the girl can fuck
    int NumCusts = cGirls::customers_per_shift(girl.beauty(), girl.charisma(), girl.fame(), girl.constitution());
    int num_slept_with = 0;

    // Earnings (the job analysis): the shift earns half the weekly base times M, like every job. The customers who
    // want her share it, so more customers do not multiply what her looks already give through her performance; each
    // pays M of his own act, and every customer she does not get costs her his share.
    const double price = m_IncomeBase / 2.0 / (std::max(1, NumCusts) * SHARE_SERVED)
                         * (1.0 + std::max(0, girl.fame()) / FAME_PRICE_DIVISOR);
    int oral_score = 0;
    
    if (bStreetWork)
    {
        // stage 2a: the street has customers of its own, not the brothel's: 2 to 5 a shift by her looks and charm
        NumCusts = std::min(NumCusts, 2 + int((girl.beauty() + girl.charisma()) * 3 / 200.0 + 0.5));
        NumCusts = std::max(2, NumCusts);
        // another girl of the street chases her from her corner
        if (shift.chance(5)) {
            NumCusts = std::max(1, NumCusts - 2);
            shift.data().EventMessage << "Another streetwalker claimed ${name}'s corner and chased her off it; she found "
                                         "fewer customers in the side streets.\n";
        }
        // the girls of the player on these streets share the customers there
        const int wanted = NumCusts;
        NumCusts = g_Game->customers().take_street_customers(districts::home_of(shift.building().lot()),
                                                             shift.is_night_shift(), wanted);
        if (NumCusts < wanted) {
            shift.data().EventMessage << "Too many of your girls walk these streets: there were not enough customers "
                                         "left for ${name}.\n";
        }
    } else {
        // the brothel's girls share the guests who came this shift
        NumCusts = std::min(NumCusts, g_Game->GetNumCustomers());
    }

    /*
    *    WD:    Rival Gang is incompleate
    *
    *    shift.chance of defeating gang is based on  combat / magic skill
    *    Added Damage and Tiredness
    *    ToDo Girl fightrivalgang() if its implemented
    *
    */
    std::string summary = "";
    auto& ss = shift.data().EventMessage;
    // a gang guarding your businesses keeps the rivals' goons off the streets: half the risk
    const bool guarded = g_Game->gang_manager().GetGangOnMission(MISS_GUARDING) != nullptr;
    if (bStreetWork && shift.chance(guarded ? 2.5f : 5.f))
    {
        cRival* rival = g_Game->random_rival();
        if (rival && rival->m_NumGangs > 0)
        {
            ss.str("");
            summary += "${name} was attacked by enemy goons. \n";
            ss << "${name} ran into some enemy goons and was attacked.\n";

            // WD: Health loss, Damage 0-15, 25% shift.chance of 0 damage
            int iNum = std::max(shift.uniform(0, 20) - 5, 0);
            int iOriginal = girl.health();
            girl.health(-iNum);
            iNum = iOriginal - girl.health();

            ss << "She fought back ";
            if (iNum <= 0) ss << "taking no";
            else ss << "and was hurt taking " << iNum << " points of";
            ss << " damage.\n";

            // WD:    Tiredness (5 + 2 * damage) points avg is (6 + Health Damage) is bell curve
            iNum = shift.uniform(0, iNum-1) + shift.uniform(0, iNum - 1) + 5;
            girl.tiredness(iNum);

            // WD:    If girl used magic to defend herself she will use mana
            if (girl.mana() > 20 && girl.magic() > girl.combat())
            {
                girl.mana(-20);
                iNum = girl.magic() / 5;        // WD: shift.chance to destroy rival gang
            }
            else iNum = girl.combat() / 5;    // WD: shift.chance to destroy rival gang

            if (shift.chance(iNum)) rival->m_NumGangs--;            // WD:    Destroy rival gang

            girl.AddMessage(ss.str(), EImageBaseType::PROFILE, EVENT_WARNING);
        }
    }

    // WD: Set the limits on the Number of customers a girl can try and fuck
    // (none if no customer is left for her)
    int LoopCount = NumCusts > 0 ? std::max(NumCusts * 2, 5) : 0;

    std::array<int, NUM_SKILLS> acts{};     // how often she did each act this shift, for the practice
    sTally tally;
    for (int i = 0; i < LoopCount; i++)    // Go through all customers
    {
        // WD:    Move exit test to top of loop
        // if she has already slept with the max she can attact then stop processing her fucking routine
        if (num_slept_with >= NumCusts) break;
        // she ran away with the last customer
        if (!girl.m_Building) break;
        // Stop if she has worked the bare minimum and tiredness is high enough to get a warning, pushing too hard is bad for the business too
        if ((girl.tiredness() > 80 || girl.health() < 20) && num_slept_with >= 2) break;

        HandleCustomer(shift, girl, shift.building(), num_slept_with, oral_score, acts, price, tally);
    }

    // WD:    Reduce number of availabe customers for next whore
    // (the street's customers are not the brothel's)
    if (!bStreetWork) g_Game->customers().AdjustNumCustomers(-num_slept_with);

    // the street: a guard wants his "fee", and a satisfied customer tells others about her
    if (bStreetWork && num_slept_with > 0) {
        if (shift.chance(10)) {
            int fee = std::min(shift.data().Earnings, shift.uniform(5, 15));
            shift.data().Earnings -= fee;
            summary += "A city guard caught ${name} on her corner and let her go for a \"fee\" of " +
                       std::to_string(fee) + " gold.\n";
        } else if (shift.chance(5)) {
            girl.fame(1);
            summary += "One of her customers from the street was so pleased that he told his friends about ${name}.\n";
        }
    }

    // End of shift messages
    ss.str("");
    ss << "${name} saw " << num_slept_with << " customers this shift.";
    if (!bStreetWork && g_Game->GetNumCustomers() == 0)    { ss << "\n \nThere were no more customers left."; }
    else if (tally.TooPoor > 0 && num_slept_with < NumCusts) {
        // stage R2: the customers ask the price first
        ss << "\n \n" << tally.TooPoor << (tally.TooPoor == 1 ? " customer" : " customers")
           << " could not afford her and left.";
    }
    else if (num_slept_with < NumCusts)        { ss << "\n \nShe ran out of customers who like her."; }
    if (tally.Debtors > 0) {
        ss << "\n" << tally.Debtors << (tally.Debtors == 1 ? " customer" : " customers")
           << " took her without the money to pay and signed a note: " << tally.Debt << " gold, due in "
           << customer_debts::DUE_WEEKS << " weeks.";
    }
    if (tally.Discount < 1.0) {
        const auto& data = establishment::class_data(shift.building().brothel_class());
        ss << "\nThe guests of a " << data.Name << " would not pay her full price: she is below grade "
           << establishment::grade_letter(data.MinGrade) << " (-" << int((1.0 - tally.Discount) * 100 + 0.5)
           << "%).";
    }
    summary += ss.str();

    girl.AddMessage(summary, EImageBaseType::PROFILE, shift.is_night_shift() ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);

    //gain
    // practice: she gets better at the act she did most this shift; the level cap of the skill does not hold it back
    // (the constitution and confidence of <Gains> in Whore.xml grow slowly)
    auto most = std::max_element(acts.begin(), acts.end());
    if (*most > 0) {
        auto act = static_cast<SKILLS>(most - acts.begin());
        int gained = practice::apply(girl, act, true, shift.rng());
        shift.data().DebugMessage << "Practice " << get_skill_name(act) << ": +" << gained << "\n";
    }

    // working the streets wears off her manners
    if (bStreetWork && num_slept_with > 0 && shift.chance(20))
        girl.refinement(-1);

    //SIN: use a few of the new traits
    if (girl.has_active_trait(traits::NYMPHOMANIAC))
        cGirls::PossiblyGainNewTrait(girl, traits::CUM_ADDICT, girl.oralsex() / 10, "${name} has tasted so much cum she now craves it at all times.");

    if (girl.oralsex() > 30 && shift.chance(oral_score))
        cGirls::AdjustTraitGroupGagReflex(girl, +1, true);
}

void cWhoreJob::HandleCustomer(cGirlShift& shift, sGirl& girl, cBuilding& brothel, int& num_slept_with, int& oral_score,
                               std::array<int, NUM_SKILLS>& acts, double price, sTally& tally) const {
    std::stringstream m_FuckMessage;

    // her price at grade C (see JobProcessing); the act he asks for sets M below
    int pay = std::max(1, (int)std::lround(price));
    int tip = 0;
    bool group = false;                // Group sex flag
    bool knowwife = false;            // if the girl is your daughter and the customer knows this
    bool knowdaughter = false;        // if the girl is your wife and the customer knows this
    bool bCustCanPay = true;        // Customer has enough money to pay
    bool custout = false;    // if a male customer tries running and gets caught
    bool femalecustcaught = false;    // if a female customer tries running and gets caught
    bool acceptsGirl = false;        // Customer will sleep girl
    const bool bStreetWork = (shift.data().Job == JOB_WHORESTREETS);

    // WD:    Create Customer; the street's customers are almost all poor (stage 2a)
    sCustomer Cust = bStreetWork ? sCustomer() : g_Game->GetCustomer(brothel);
    if (bStreetWork) {
        Cust.Setup(shift.chance(90) ? 3 : 2, brothel);
        // a cheaper price than in the brothel (STREET_PRICE), without the bonus for class
        pay = std::max(1, (int)std::lround(pay * STREET_PRICE));
    }

    // `J` check for disease
    if (cGirls::detect_disease_in_customer(&brothel, girl, &Cust)) return;

    // filter out unwanted sex types (unless it is street work)
    if (!bStreetWork && !girl.is_sex_type_allowed(Cust.m_SexPref) && !girl.is_sex_type_allowed(Cust.m_SexPrefB))
    {
        brothel.m_RejectCustomersRestrict++;
        return;    // `J` if both their sexprefs are banned then they leave
    }

    SKILLS SexType{};
    if (!bStreetWork && !girl.is_sex_type_allowed(Cust.m_SexPref)) // it their first sexpref is banned then switch to the second
    {
        Cust.m_SexPref = Cust.m_SexPrefB;
        SexType = (SKILLS)Cust.m_SexPref;
        Cust.set_stat(STAT_HAPPINESS, 32 + shift.uniform(0, 8) + shift.uniform(0, 8));  // `J` and they are less happy
    }
    else    // `J` otherwise they are happy with their first choice.
    {
        // WD:    Set the customers begining happiness/satisfaction
        Cust.set_stat(STAT_HAPPINESS, 42 + shift.uniform(0, 9) + shift.uniform(0, 9)); // WD: average 51 range 42 to 60
        SexType = (SKILLS)Cust.m_SexPref;
    }


    // the price times M of her performance in the act he asks for: the skill of the act counts the most
    const double act_perf = act_performance(girl, girl.get_skill(SexType), false);
    pay = std::max(1, (int)std::lround(pay * income::multiplier(act_perf)));

    // WD:    Consolidate GROUP Sex Calcs here
    //        adjust price by number of parcitipants
    if (Cust.m_Amount > 1)
    {
        group = true;
        if (Cust.m_SexPref == SKILL_GROUP)    pay = (Cust.m_Amount * pay);                    // full price for all of them
        if (Cust.m_SexPref == SKILL_STRIP)    pay += (int)((Cust.m_Amount - 1) * pay / 2);    // full price for the first then half price for the rest
        // WD: this is complicated total for 1.7 * pay * num of customers
        // pay += (int)((float)(pay*(Cust.m_Amount))*0.7f);
    }

    // rich clients pay extra for a girl with class (more with private parlours, stage R2)
    if (!bStreetWork)
        pay += cGirls::refinement_price_bonus(pay, girl.refinement(), Cust.m_Class,
                                              establishment::refinement_share(brothel));

    // stage R2: a better room and a better house are worth more to him; a house of class pays less for a girl below
    // its grade
    if (!bStreetWork) {
        pay = std::max(1, (int)std::lround(pay * establishment::room_price_factor(girl.m_AccLevel) *
                                           establishment::price_factor(brothel.brothel_class(), act_perf) *
                                           outfits::factor(brothel)));
        const double grade = establishment::grade_factor(brothel.brothel_class(), act_perf);
        if (grade < 1.0) tally.Discount = std::min(tally.Discount, grade);
    }

    // WD: Has the customer have enough money
    bCustCanPay = Cust.m_Money >= pay;

    // Stage R2: the customer asks the price first. One who cannot pay for her leaves, and she tries the next one;
    // only a stupid (or drunk) one takes her anyway (and then owes the house the rest). This used to give him the
    // missing gold ("hack to avoid many newcustomer() calls"), so that the customers' money never mattered.
    if (!bCustCanPay && !shift.chance((50 - Cust.intelligence()) / 5))
    {
        if (!bStreetWork) ++brothel.m_PriceTooHigh;
        ++tally.TooPoor;
        return;
    }

    // test for specific girls
    if (girl.has_active_trait(traits::SKELETON))
    {
        m_FuckMessage << "The customer sees that you are offering up a Skeleton for sex and is scared, if you allow that kind of thing in your brothels, what else do you allow? They left in a hurry, afraid of what might happen if they stay.\n \n";
        brothel.change_fame(-5);
        fear::at_building(brothel, 2);
        return;
    }
    if (Cust.m_Fetish == FETISH_SPECIFICGIRL)
    {
        if (Cust.m_ParticularGirl == brothel.get_girl_index(girl))
        {
            m_FuckMessage << "This is the customer's favorite girl.\n \n";
            acceptsGirl = true;
        }
    }
    else if (girl.has_active_trait(traits::ZOMBIE) && Cust.m_Fetish == FETISH_FREAKYGIRLS && shift.chance(10))
    {
        m_FuckMessage << "This customer is intrigued to fuck a Zombie girl.\n \n";
        acceptsGirl = true;
    }
    else
    {
        // 50% shift.chance of getting something a little weirder during the night
        if (shift.is_night_shift() && Cust.m_Fetish < NUM_FETISH - 2 && shift.chance(50)) Cust.m_Fetish += 2;

        // Check for fetish match
        if (cGirls::CheckGirlType(girl, (Fetishs)Cust.m_Fetish))
        {
            m_FuckMessage << "The customer loves this type of girl.\n \n";
            acceptsGirl = true;
        }
    }

    // Other ways the customer will accept the girl
    if (!acceptsGirl)
    {
        if (girl.has_active_trait(traits::ZOMBIE))
        {
            m_FuckMessage << "The customer sees that you are offering up a Zombie girl and is scared, if you allow that kind of thing in your brothels, what else do you allow? They left in a hurry, afraid of what might happen if they stay.\n \n";
            brothel.change_fame(-10);
            fear::at_building(brothel, 5);
            acceptsGirl = false;
        }
        else if (girl.has_active_trait(traits::LESBIAN) && Cust.m_IsWoman && shift.chance(50))
        {
            m_FuckMessage << "The female customer chooses her because she is a Lesbian.\n \n";
            acceptsGirl = true;
        }
        else if (!likes_women(girl) && Cust.m_IsWoman && shift.chance(10))
        {
            m_FuckMessage << "${name} refuses to accept a female customer because she is Straight.\n \n";
            brothel.change_fame(-2);
            acceptsGirl = false;
        }
        else if (!likes_men(girl) && !Cust.m_IsWoman && shift.chance(10))
        {
            m_FuckMessage << "${name} refuses to accept a male customer because she is a Lesbian.\n \n";
            brothel.change_fame(-5);
            acceptsGirl = false;
        }
        else if (girl.dignity() >= 70 && Cust.m_SexPref == SKILL_BEASTIALITY && shift.chance(20))    //
        {
            m_FuckMessage << "${name} refuses to sleep with a beast because she has too much dignity for that.\n \n";
            brothel.change_fame(-5);
            acceptsGirl = false;
        }
        else if ((girl.any_active_trait({traits::QUEEN, traits::PRINCESS})) && Cust.m_SexPref == SKILL_BEASTIALITY && shift.chance(20))
        {
            m_FuckMessage << "${name} refuses to sleep with a beast because one of Royal blood is above that.\n \n";
            brothel.change_fame(-5);
            acceptsGirl = false;
        }
        else if (girl.is_pregnant() && Cust.m_SexPref == SKILL_BEASTIALITY && shift.chance(35))
        {
            m_FuckMessage << "${name} refuses because she shouldn't fuck beasts in her condition.\n \n";
            brothel.change_fame(-5);
            acceptsGirl = false;
        }
        else if (girl.health() < 33 && shift.chance(50))
        {
            m_FuckMessage << "The customer refuses because ${name} looks sick and he doesn't want to catch anything.\n \n";
            brothel.change_fame(-10);
            acceptsGirl = false;
        }
        else if (girl.has_active_trait(traits::YOUR_DAUGHTER) && shift.chance(20))
        {
            m_FuckMessage << "The customer chooses her because " << (Cust.m_IsWoman ? "she" : "he") << " wants to fuck your daughter.\n \n";
            knowdaughter = true;
            acceptsGirl = true;
        }
        else if (girl.has_active_trait(traits::YOUR_WIFE) && shift.chance(20))
        {
            m_FuckMessage << "The customer chooses her because " << (Cust.m_IsWoman ? "she" : "he") << " wants to fuck your wife.\n \n";
            knowwife = true;
            acceptsGirl = true;
        }
        else if (girl.has_active_trait(traits::PORN_STAR) && shift.chance(15))
        {
            m_FuckMessage << "The customer chooses her because " << (Cust.m_IsWoman ? "she" : "he") << " has seen her in porn.\n \n";
            acceptsGirl = true;
        }
        else if ((girl.any_active_trait({traits::QUEEN, traits::PRINCESS})) && shift.chance(10))
        {
            m_FuckMessage << "The customer chooses her because she is former royalty.\n \n";
            acceptsGirl = true;
        }
        else if (girl.has_active_trait(traits::TEACHER) && shift.chance(10))
        {
            m_FuckMessage << "The customer chooses her because " << (Cust.m_IsWoman ? "she" : "he") << " used to daydream about this back when "
                        << (Cust.m_IsWoman ? "she" : "he") << " was in ${name}'s class.\n \n";
            acceptsGirl = true;
        }
        else if (girl.has_active_trait(traits::OLD) && shift.chance(20))
        {
            m_FuckMessage << "The customer chooses her because " << (Cust.m_IsWoman ? "she" : "he") << " likes mature women.\n \n";
            acceptsGirl = true;
        }
        else if (girl.has_active_trait(traits::NATURAL_PHEROMONES) && shift.chance(20))
        {
            m_FuckMessage << "The customer chooses her for reasons " << (Cust.m_IsWoman ? "she" : "he") << " can't explain. There's something about her.\n \n";
            acceptsGirl = true;
        }
        else if (shift.chance(20) && girl.has_active_trait(traits::SOCIAL_DRINKER))
        {
            m_FuckMessage << "The customer chooses her because she's fun, flirty and half-cut.\n \n";
            acceptsGirl = true;
        }
        else if (shift.chance(40) && girl.has_active_trait(traits::EXHIBITIONIST) && girl.beauty() >= 50)
        {
            m_FuckMessage << "The customer chooses her because she walks into the waiting room naked and the customer likes what "
                        << (Cust.m_IsWoman ? "she sees.\n" : "he sees.\n") << "\n";
            acceptsGirl = true;
        }
        else if (shift.chance(5) && (is_sex_crazy(girl) || girl.dignity() < 0))
        {
            m_FuckMessage << "${name} gets bored of waiting for someone to step up and starts " << (Cust.m_IsWoman ? "fingering this lady" : "giving this guy a handjob")
                        << " right there in the waiting room. The customer quickly chooses her.\n \n";
            acceptsGirl = true;
        }
        else if (Cust.lust() >= 80)
        {
            m_FuckMessage << "Customer chooses her because they are very horny.\n \n";
            acceptsGirl = true;
        }
        else if (girl.beauty() >= 90)    // if she is drop dead gorgeous
        {
            m_FuckMessage << "Customer chooses her because they are stunned by her beauty.\n \n";
            acceptsGirl = true;
        }
        else if (girl.fame() >= 80)    // if she is really famous
        {
            m_FuckMessage << "Customer chooses her because she is so famous.\n \n";
            acceptsGirl = true;
        }
            // WD:    Use Magic only as last resort
        else if (girl.magic() > 50 && girl.mana() >= 20)    // she can use magic to get him
        {
            m_FuckMessage << "${name} uses magic to get the customer to choose her.\n \n";
            girl.mana(-20);
            acceptsGirl = true;
        }
    }

    if (!acceptsGirl)    // if the customer will not sleep with her
    {
        if (m_FuckMessage.str().length() > 0)    // if there is a reason, include it in her messages.
        {
            girl.AddMessage(m_FuckMessage.str(), EImageBaseType::PROFILE, EVENT_WARNING);
        }
        return;    // otherwise just move on
    }

    // Horizontal boogy
    std::string fm;
    cGirls::GirlFucks(&girl, shift.is_night_shift(), &Cust, group, fm, SexType, num_slept_with == 0);
    m_FuckMessage << fm;
    // an addicted girl may run away with the customer: she is no longer in the building, so her shift ends here
    if (!girl.m_Building) return;
    if (SexType >= 0 && SexType < NUM_SKILLS) ++acts[SexType];

    /* */if (SexType == SKILL_ORALSEX)        oral_score += 5;
    else if (SexType == SKILL_GROUP)          oral_score += 5;
    else if (SexType == SKILL_BEASTIALITY)    oral_score += shift.uniform(0, 2);
    else if (SexType == SKILL_LESBIAN)        oral_score += shift.uniform(0, 1);
    else if (SexType == SKILL_TITTYSEX)       oral_score += shift.uniform(0, 1);
    else if (SexType == SKILL_HANDJOB)        oral_score += shift.uniform(0, 1);

    num_slept_with++;
    if (!bStreetWork) brothel.m_Filthiness++;
    if (!bStreetWork && Cust.m_Class >= 1 && Cust.m_Class <= 3) ++brothel.m_ServedByClass[Cust.m_Class - 1];

    // update how happy the customers are on average (the street's customers are not the brothel's)
    if (!bStreetWork) brothel.m_Happiness += Cust.happiness();

    // Time for the customer to fork over some cash

    // WD:    Customer can not pay
    sGang* guardgang = g_Game->gang_manager().GetRandomGangOnMission(MISS_GUARDING);
    if (!bCustCanPay)
    {
        if (shift.chance(Cust.confidence() - 25))    // Runner
        {
            m_FuckMessage << " The customer couldn't pay and ";
            if (guardgang)
            {
                if (shift.uniform(0, Cust.agility()) > guardgang->m_Num + shift.uniform(0, guardgang->agility()))
                {
                    m_FuckMessage << "managed to elude your guards.";
                    pay = 0;
                }
                else
                {
                    pay = (int)Cust.m_Money;    // WD: Take what customer has
                    Cust.m_Money = 0;
                    m_FuckMessage << "tried to run off.";
                    if (Cust.m_IsWoman)    femalecustcaught = true;
                    else
                    {
                        m_FuckMessage << " Your men caught him before he got out the door.";
                        custout = true;
                    }
                }
            }
            else
            {
                m_FuckMessage << "ran off. There were no guards!";
                pay = 0;
            }
        }
        else if (!bStreetWork && !Cust.m_IsWoman)
        {
            // stage R2: he pays what he has and signs a note for the rest and a penalty
            const int missing = pay - (int)Cust.m_Money;
            pay = (int)Cust.m_Money;
            Cust.m_Money = 0;
            const int note = g_Game->debt_book().add(Cust.m_Class, missing, brothel.name());
            ++brothel.m_NewDebtors;
            brothel.m_NewDebt += note;
            ++tally.Debtors;
            tally.Debt += note;
            m_FuckMessage << " The customer could not pay the full price: he paid " << pay
                          << " gold and signed a note for the other " << missing << " and a penalty, " << note
                          << " gold in all.";
        }
        else
        {
            // offers to pay the girl what he has
            m_FuckMessage << " The customer couldn't pay the full amount";
            if (shift.chance(girl.intelligence()))    // she turns him over to the goons
            {
                m_FuckMessage << " so your girl turned them over to your men";
                if (Cust.m_IsWoman)    femalecustcaught = true;
                else/*            */    custout = true;
            }
            m_FuckMessage << ".";
            pay = Cust.m_Money;
            Cust.m_Money = 0;
        }
    }
        // WD:    Unhappy Customer tries not to pay and does a runner
    else if (shift.chance((40 - Cust.happiness()) / 2) && shift.chance(Cust.confidence() - 25))
    {
        m_FuckMessage << " The customer refused to pay and ";
        if (guardgang)
        {
            if (shift.uniform(0, Cust.agility()) > guardgang->m_Num + shift.uniform(0, guardgang->agility()))
            {
                m_FuckMessage << "managed to elude your guards.";
                pay = 0;
            }
            else if (Cust.m_Money > pay + 10)
            {
                Cust.m_Money -= pay; // WD: ??? not needed Cust record is not saved when this fn ends!  Leave for now just in case ???
                int extra = 10 + shift.uniform(0, Cust.m_Money);
                m_FuckMessage << "tried to run off. Your men caught him before he got out the door and forced him to pay the full amount plus " << extra << " extra for not throwing them in the dungeon.";
                pay += extra;
            }
            else
            {
                pay = (int)Cust.m_Money;    // WD: Take what customer has
                Cust.m_Money = 0;
                m_FuckMessage << "tried to run off.";
                if (Cust.m_IsWoman)    femalecustcaught = true;
                else
                {
                    m_FuckMessage << " Your men caught him before he got out the door.";
                    custout = true;
                }
            }
        }
        else
        {
            m_FuckMessage << " ran off. There were no guards!";
            pay = 0;
        }
    }
    else if ((knowwife || knowdaughter) && shift.chance(Cust.confidence() / 5))
    {
        m_FuckMessage << " The customer wanted to screw you and your " << (knowwife ? "wife" : "daughter") << " so they made a break for it";
        if (guardgang)
        {
            if (shift.uniform(0, Cust.agility()) > guardgang->m_Num + shift.uniform(0, guardgang->agility()))
            {
                m_FuckMessage << " and managed to elude your guards.";
                pay = 0;
            }
            else if (Cust.m_Money > pay + 10)
            {
                Cust.m_Money -= pay; // WD: ??? not needed Cust record is not saved when this fn ends!  Leave for now just in case ???
                int extra = 10 + shift.uniform(0, Cust.m_Money);
                m_FuckMessage << " tried to run off. Your men caught him before he got out the door and forced him to pay the full amount plus " << extra << " extra for not throwing them in the dungeon.";
                pay += extra;
            }
            else
            {
                pay = (int)Cust.m_Money;    // WD: Take what customer has
                Cust.m_Money = 0;
                m_FuckMessage << " tried to run off.";
                if (Cust.m_IsWoman)    femalecustcaught = true;
                else
                {
                    m_FuckMessage << " Your men caught him before he got out the door.";
                    custout = true;
                }
            }
        }
        else
        {
            m_FuckMessage << ". They got away because there were no guards!";
            pay = 0;
        }
    }
    else  // Customer has enough money
    {
        Cust.m_Money -= (unsigned)pay; // WD: ??? not needed Cust record is not saved when this fn ends!  Leave for now just in case ??? // Yes this is necessary for TIP calculation.
        if (girl.has_active_trait(traits::YOUR_DAUGHTER) && knowdaughter && Cust.m_Money >= 20 && shift.chance(50))
        {
            m_FuckMessage << "The customer tosses your daughter a bag of gold";
            switch (shift.uniform(0, 2))
            {
                case 0:        m_FuckMessage << " saying no dad should do this to their daughter.";                    break;
                case 1:        m_FuckMessage << ". They seem to enjoy the thought of fucking the boss's daughter.";    break;
                default:    m_FuckMessage << " with a wink and a smile.";                                            break;
            }
            Cust.m_Money -= 20;
            tip += 20;
        }
        else if (girl.has_active_trait(traits::YOUR_WIFE) && knowwife && Cust.m_Money >= 20 && shift.chance(50))
        {
            m_FuckMessage << "The customer tosses your wife a bag of gold";
            switch (shift.uniform(0, 2))
            {
                case 0:        m_FuckMessage << " and tells her she can do better.";        break;
                case 1:        m_FuckMessage << " and asks who is better in the sack.";    break;
                default:    m_FuckMessage << " with a wink and a smile.";                break;
            }
            Cust.m_Money -= 20;
            tip += 20;
        }
        else if (girl.has_active_trait(traits::YOUR_DAUGHTER) && Cust.m_Money >= 20 && shift.chance(15))
        {
            if (shift.chance(50))
            {
                m_FuckMessage << "Learning that she was your daughter the customer tosses some extra gold down saying no dad should do this to their daughter.";
            }
            else
            {
                m_FuckMessage << "A smile crossed the customer's face upon learning that she is your daughter and they threw some extra gold down. They seem to enjoy the thought of fucking the boss's daughter.";
            }
            Cust.m_Money -= 20;
            tip += 20;
        }
        else if (girl.has_active_trait(traits::YOUR_WIFE) && Cust.m_Money >= 20 && shift.chance(15))
        {
            if (shift.chance(50))
            {
                m_FuckMessage << "Learning that she was your wife the customer tosses some extra gold down saying no husband should do this to their wife.";
            }
            else
            {
                m_FuckMessage << "A smile crossed the customer's face upon learning that she is your wife and they threw some extra gold down. They seem to enjoy the thought of fucking the boss's wife.";
            }

            Cust.m_Money -= 20;
            tip += 20;
        }
        // if he is happy and has some extra gold he will give a tip: a tenth of her price (the job analysis keeps the
        // tips in step with the price; this tip used to be counted twice)
        int happy_tip = std::max(1, pay / 10);
        if (Cust.m_Money >= happy_tip && Cust.happiness() > 90)
        {
            Cust.m_Money -= happy_tip;
            tip += happy_tip;

            m_FuckMessage << "\nShe received a tip of " << happy_tip << " gold.";

            // If the customer is a government official
            if (Cust.m_Official == 1)
            {
                g_Game->player().suspicion(-5);
                m_FuckMessage << " It turns out that the customer was a government official, which lowers your suspicion.";
            }
        }
    }
    m_FuckMessage << "\n";

    if (custout)
    {
        g_Game->PushEvent(events::CUSTOMER_NO_PAY);    // male customers use the old code
    }
    else if (femalecustcaught)
    {
        cJobManager::CatchGirl(girl, m_FuckMessage, guardgang);
    }
    else
    {
        // shift.chance of customer beating or attempting to beat girl
        if (cJobManager::work_related_violence(girl, shift.is_night_shift(), false)) {
            pay = 0;        // WD TRACE WorkRelatedViloence {girl.m_Name} earns nothing
            // if gravely injured, stop working
            if(girl.health() < 10) {
                return;
            }
        }
    }

    // Match image type to the deed done
    auto imageType = skill_to_image(SexType);

    // WD:    Save gold earned
    shift.data().Earnings += pay;
    if (!bStreetWork) {
        if (Cust.m_FromAdvertising) ++brothel.m_AdvertisingGuests;
        (Cust.m_FromAdvertising ? brothel.m_PaidForAdvertising : brothel.m_PaidByOthers) += pay + tip;
    }
    shift.data().Tips += tip;
    girl.AddMessage(m_FuckMessage.str(), imageType, shift.is_night_shift() ? EVENT_NIGHTSHIFT : EVENT_DAYSHIFT);
}

double cWhoreJob::act_performance(const sGirl& girl, int act_skill, bool estimate) const {
    return m_PerformanceData.eval(girl, estimate, static_cast<float>(act_skill), ACT_SKILL_WEIGHT);
}

double cWhoreJob::GetPerformance(const sGirl& girl, bool estimate) const {
    if(get_info().FreeOnly && girl.is_slave()) return -1000;
    // the acts most customers ask for stand in for the act of a single customer
    int common = 0;
    for (SKILLS act : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_TITTYSEX, SKILL_HANDJOB}) {
        common += girl.get_skill(act);
    }
    return act_performance(girl, common / 5, estimate);
}

void cWhoreJob::load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) {
    // TODO fix this ugly workaround. it is needed because all whore jobs share the same xml file, but should have
    // different job codes.
    // call the base class loader
    cSimpleJob::load_from_xml_internal(source, file_name);
    // and reset
    m_Info.ShortName = m_CacheShortName;
    m_Info.Description = m_CacheDescription;
    // the street is sex with strangers outside, with a higher threshold than the brothel (the study of stage 2)
    if(job() == JOB_WHORESTREETS) {
        m_Demand.Extra += 10;
    }
}
