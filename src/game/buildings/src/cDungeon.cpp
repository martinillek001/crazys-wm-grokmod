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
#include <sstream>
#include "FreedomFight.h"
#include "Law.h"
#include "character/sGirl.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitSpec.h"
#include "cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "interface/constants.h"

#include "cDungeon.h"
#include "cGangs.h"
#include "cGirlTorture.h"
#include "cObjectiveManager.hpp"
#include "IGame.h"
#include "CLog.h"
#include "xml/util.h"
#include "character/obedience.h"

namespace settings {
    extern const char* DUNGEON_TORTURER_DISCIPLINE;
}
#include "cGirlGangFight.h"
#include "character/pregnancy.h"
#include "character/cPlayer.h"

extern cRng                g_Dice;


// strut sDungeonCust
sDungeonCust::sDungeonCust()        // constructor
{
    m_Prev = m_Next = nullptr;
    m_Weeks = 0;
    m_Tort = false;
    m_Feeding = true;
    m_Health = 100;
}

sDungeonCust::~sDungeonCust()        // destructor
{
    if (m_Next) delete m_Next;
    m_Next = nullptr;
}

// strut sDungeonGirl
sDungeonGirl::sDungeonGirl(std::shared_ptr<sGirl> girl) :
    m_Girl(std::move(girl))
{
}

sDungeonGirl::~sDungeonGirl() = default;

// class cDungeon
cDungeon::cDungeon()        // constructor
{
    m_LastDCusts = m_Custs = nullptr;
    m_NumberDied = 0;
    m_NumCusts = 0;
}

cDungeon::~cDungeon()        // destructor
{
    m_Girls.clear();
    delete m_Custs;
    m_LastDCusts = m_Custs = nullptr;
    m_NumberDied = 0;
    m_NumCusts = 0;
}

tinyxml2::XMLElement& cDungeon::SaveDungeonDataXML(tinyxml2::XMLElement * pRoot)// saves all the people (they are stored with the dungeon)
{
    auto& elDungeon = PushNewElement(*pRoot, "Dungeon");

    // save number died
    elDungeon.SetAttribute("NumberDied", m_NumberDied);
    m_AntiPreg.save_xml(elDungeon);

    // save girls
    auto& elDungeonGirls = PushNewElement(elDungeon, "Dungeon_Girls");
    for(sDungeonGirl& girl : m_Girls)
    {
        g_LogFile.log(ELogLevel::DEBUG, "Saving Dungeon Girl: ", girl.m_Girl->FullName());

        girl.m_Girl->m_DayJob = girl.m_Girl->m_NightJob = JOB_INDUNGEON;
        auto& elGirl = girl.m_Girl->SaveGirlXML(elDungeonGirls);

        auto& elDungeonData = PushNewElement(elGirl, "Dungeon_Data");
        elDungeonData.SetAttribute("Feeding", girl.m_Feeding);
        elDungeonData.SetAttribute("Reason", girl.m_Reason);
        elDungeonData.SetAttribute("Weeks", girl.m_Weeks);
        elDungeonData.SetAttribute("Regime", girl.m_Regime == EDungeonRegime::ISOLATION ? "Isolation" : "Order");
        elDungeonData.SetAttribute("EverTortured", girl.m_EverTortured);
    }

    g_LogFile.log(ELogLevel::DEBUG, "Saving Customers");
    // save customers
    auto& elDungeonCustomers = PushNewElement(elDungeon, "Dungeon_Customers");
    sDungeonCust* cust = m_Custs;
    while (cust)
    {
        auto& elCustomer = PushNewElement(elDungeonCustomers, "Customer");
        elCustomer.SetAttribute("Feeding", cust->m_Feeding);
        elCustomer.SetAttribute("Tort", cust->m_Tort);
        elCustomer.SetAttribute("EverTortured", cust->m_EverTortured);
        elCustomer.SetAttribute("HasWife", cust->m_HasWife);
        elCustomer.SetAttribute("NumDaughters", cust->m_NumDaughters);
        elCustomer.SetAttribute("Reason", cust->m_Reason);
        elCustomer.SetAttribute("Weeks", cust->m_Weeks);
        elCustomer.SetAttribute("Health", cust->m_Health);

        cust = cust->m_Next;
    }
    return elDungeon;
}


bool cDungeon::LoadDungeonDataXML(const tinyxml2::XMLElement* pDungeon)    // loads all the people (they are stored with the dungeon)
{
    if (pDungeon == nullptr) { return false; }

    // load number died
    pDungeon->QueryAttribute("NumberDied", &m_NumberDied);
    // an older save has no potions here
    m_AntiPreg.load_xml(*pDungeon);

    // load girls
    auto* pDungeonGirls = pDungeon->FirstChildElement("Dungeon_Girls");
    if (pDungeonGirls)
    {
        // load each girl and add her
        for (auto& xml_girl : IterateChildElements(*pDungeonGirls, "Girl"))
        {
            sDungeonGirl girl{std::make_shared<sGirl>(false)};
            bool success = girl.m_Girl->LoadGirlXML(&xml_girl);
            if (success)
            {
                g_LogFile.log(ELogLevel::DEBUG, "Loading Dungeon Girl: ", girl.m_Girl->FullName());
            //    girl->m_Girl->m_DayJob = girl->m_Girl->m_NightJob = JOB_INDUNGEON;

                auto* pDungeonData = xml_girl.FirstChildElement("Dungeon_Data");
                if (pDungeonData)
                {
                    pDungeonData->QueryAttribute("Feeding", &girl.m_Feeding);
                    pDungeonData->QueryIntAttribute("Reason", &girl.m_Reason);
                    pDungeonData->QueryIntAttribute("Weeks", &girl.m_Weeks);
                    girl.m_Regime = pDungeonData->Attribute("Regime", "Isolation") ?
                                    EDungeonRegime::ISOLATION : EDungeonRegime::ORDER;
                    pDungeonData->QueryBoolAttribute("EverTortured", &girl.m_EverTortured);
                }

                PlaceDungeonGirl(std::move(girl));
            }
        }
    }

    // load customers
    m_NumCusts = 0;
    g_LogFile.log(ELogLevel::DEBUG, "Loading Customers");
    auto* pDungeonCustomers = pDungeon->FirstChildElement("Dungeon_Customers");
    if (pDungeonCustomers)
    {
        for (auto* pCustomer = pDungeonCustomers->FirstChildElement("Customer"); pCustomer != nullptr; pCustomer = pCustomer->NextSiblingElement("Customer"))
        {
            sDungeonCust* customer = new sDungeonCust();

            pCustomer->QueryAttribute("Feeding", &customer->m_Feeding);
            pCustomer->QueryAttribute("Tort", &customer->m_Tort);
            // an older save only knows about this week
            customer->m_EverTortured = pCustomer->BoolAttribute("EverTortured", customer->m_Tort);
            pCustomer->QueryAttribute("HasWife", &customer->m_HasWife);
            pCustomer->QueryIntAttribute("Reason", &customer->m_Reason);
            pCustomer->QueryIntAttribute("NumDaughters", &customer->m_NumDaughters);
            pCustomer->QueryIntAttribute("Weeks", &customer->m_Weeks);
            pCustomer->QueryIntAttribute("Health", &customer->m_Health);

            PlaceDungeonCustomer(customer);
        }
    }
    return true;
}

void cDungeon::AddGirl(std::shared_ptr<sGirl> girl, int reason)
{
    freedom::break_word(*girl);
    if (reason == DUNGEON_GIRLKIDNAPPED)
    {
        if (g_Game->get_objective() && g_Game->get_objective()->m_Objective == OBJECTIVE_KIDNAPXGIRLS)
        {
            g_Game->get_objective()->m_SoFar++;
        }
    }

    // stage 3b: nobody in town misses a girl from the catacombs; for the law, she counts as a lawful slave for good
    if (reason == DUNGEON_GIRLCAPTURED) girl->m_Victim.Catacombs = true;

    girl->m_Building = nullptr;
    girl->m_DayJob = girl->m_NightJob = JOB_INDUNGEON;

    // by this stage they should no longer be a part of any other lists of girls
    sDungeonGirl newPerson{std::move(girl)};
    newPerson.m_Reason = reason;
    PlaceDungeonGirl(std::move(newPerson));
}

void cDungeon::PlaceDungeonGirl(sDungeonGirl newGirl)
{
    m_Girls.emplace_back(std::move(newGirl));
}

void cDungeon::AddCust(int reason, int numDaughters, bool hasWife)
{
    sDungeonCust* newPerson = new sDungeonCust();
    newPerson->m_NumDaughters = numDaughters;
    newPerson->m_HasWife = hasWife;
    newPerson->m_Reason = reason;

    PlaceDungeonCustomer(newPerson);
}

void cDungeon::PlaceDungeonCustomer(sDungeonCust *newCust)
{
    if (m_Custs)
    {
        newCust->m_Prev = m_LastDCusts;
        m_LastDCusts->m_Next = newCust;
        m_LastDCusts = newCust;
    }
    else
    {
        m_LastDCusts = m_Custs = newCust;
    }

    m_NumCusts++;
}

int cDungeon::GetGirlPos(const sGirl* girl) const
{
    if (girl == nullptr || m_Girls.empty()) return -1;

    int count = 0;
    for(auto& current : m_Girls)
    {
        if (current.m_Girl.get() == girl) return count;
        count++;
    }
    return -1;
}

std::shared_ptr<sGirl> cDungeon::RemoveGirl(sGirl* girl)    // this returns the girl, it must be placed somewhere or deleted
{
    for(auto& current : m_Girls)
    {
        if (current.m_Girl.get() == girl) {
            return RemoveGirl(&current);
        }
    }
    return nullptr;
}

std::shared_ptr<sGirl> cDungeon::RemoveGirl(sDungeonGirl* girl)    // this returns the girl, it must be placed somewhere or deleted
{
    girl->m_Girl->m_DayJob = girl->m_Girl->m_NightJob = JOB_RESTING;

    std::shared_ptr<sGirl> girlData = std::move(girl->m_Girl);
    girl->m_Girl = nullptr;

    // remove from girls list
    m_Girls.erase(std::remove_if(begin(m_Girls), end(m_Girls), [girl](sDungeonGirl& g){ return &g == girl; }),
            end(m_Girls));

    return std::move(girlData);
}

void cDungeon::RemoveCust(sDungeonCust* cust)
{
    if (cust == nullptr) return;
    if (cust->m_Prev)            cust->m_Prev->m_Next = cust->m_Next;
    if (cust->m_Next)            cust->m_Next->m_Prev = cust->m_Prev;
    if (cust == m_LastDCusts)    m_LastDCusts = cust->m_Prev;
    if (cust == m_Custs)        m_Custs = cust->m_Next;
    cust->m_Next = cust->m_Prev = nullptr;
    delete cust;
    cust = nullptr;
    m_NumCusts--;
}

/// Given a name of a detail (stat, skill, trait, etc.), returns its
/// value as itself (`.val_`) and as a formatted string (`.fmt_`).
FormattedCellData sDungeonGirl::GetDetail(const std::string& detailName) const
{
    if (detailName == "Rebelliousness")
    {
        // `J` Dungeon "Matron" can be a Torturer from any brothel
        bool has_torturer = (random_girl_on_job(g_Game->buildings(), JOB_TORTURER, false) != nullptr);
        return mk_num(cGirls::GetRebelValue(*m_Girl));
    }
    else if (detailName == "Reason")
    {
        switch (m_Reason)
        {
           case DUNGEON_GIRLCAPTURED:     return mk_text("Newly captured.");
           case DUNGEON_GIRLKIDNAPPED:    return mk_text("Taken from her family.");
           case DUNGEON_GIRLWHIM:         return mk_text("Your whim.");
           case DUNGEON_GIRLSTEAL:        return mk_text("Not reporting true earnings.");
           case DUNGEON_GIRLRUNAWAY:      return mk_text("Ran away and re-captured.");
           case DUNGEON_NEWSLAVE:         return mk_text("New slave.");
           case DUNGEON_NEWGIRL:          return mk_text("New girl.");
           case DUNGEON_KID:              return mk_text("Child of one of your girls.");
           case DUNGEON_NEWARENA:         return mk_text("Won in the arena.");
           case DUNGEON_RECRUITED:        return mk_text("Recruited for you.");
           case DUNGEON_CUSTNOPAY:        return mk_text("Not paying.");
           case DUNGEON_DEAD:             return mk_text("DEAD");
           default:                       return mk_error("(error)");
        }
    }
    else if (detailName == "Duration")    return mk_num(m_Weeks);
    else if (detailName == "Feeding")     return mk_yesno(m_Feeding);
    else if (detailName == "LegalStatus")
    {
        // stage 3b: what she is for the law
        if (m_Girl->is_illegal_slave())       return mk_text("No papers");
        if (m_Girl->is_slave())               return mk_text("Slave");
        if (m_Girl->m_Victim.Catacombs)       return mk_text("Catacombs");
        return mk_text("Free");
    }
    else if (detailName == "Regime")
    {
        if (!m_Feeding)                               return mk_text("Starved");
        if (m_Regime == EDungeonRegime::ISOLATION)    return mk_text("Isolation");
        return mk_text("Order");
    }
    else if (detailName == "Tortured")    return mk_yesno(m_Girl->m_Tort);
    else if (detailName == "Kidnapped")
    {
        // the weeks until she gets over it
        for (const auto& info : m_Girl->get_trait_info()) {
            if (info.active && info.type == traits::sTraitInfo::DYNAMIC && info.remaining_time > 0 &&
                info.trait->name() == traits::KIDNAPPED) {
                return {info.remaining_time, std::to_string(info.remaining_time)};
            }
        }
        return mk_text("-");
    }
    else
    {
        return m_Girl->GetDetail(detailName);
    }
}

/// Given a name of a detail (stat, skill, trait, etc.), returns its
/// value as itself (`.val_`) and as a formatted string (`.fmt_`).
FormattedCellData sDungeonCust::GetDetail(const std::string& detailName) const
{
    if (detailName == "Name")           return mk_text("Customer");
    else if (detailName == "Health")    return mk_health(m_Health);
    else if (detailName == "Reason")
    {
        switch (m_Reason)
        {
        case DUNGEON_CUSTNOPAY:         return mk_text("Not paying.");
        case DUNGEON_CUSTBEATGIRL:      return mk_text("Beating your girls.");
        case DUNGEON_CUSTSPY:           return mk_text("Being a rival's spy.");
        case DUNGEON_RIVAL:             return mk_text("Is a rival.");
        case DUNGEON_DEAD:             return mk_text("DEAD");
        default:                        return mk_error("(error)");
        }
    }
    else if (detailName == "Duration")  return mk_num((int)m_Weeks);
    else if (detailName == "Feeding")   return mk_yesno(m_Feeding);
    else if (detailName == "Tortured")  return mk_yesno(m_Tort);
    else if (detailName == "LegalStatus") return mk_text("Free man");
    else                                return mk_error("---");
}

sDungeonGirl* cDungeon::GetGirl(int i)
{
    if (i < 0)                    { i = i + m_Girls.size(); }
    if (i >= m_Girls.size())    { i = i - m_Girls.size(); }

    int tmp = 0;
    for(auto& current : m_Girls)
    {
        if (tmp == i) { return &current; };
        tmp++;
    }
    return nullptr;
}

sDungeonGirl* cDungeon::GetGirlByID(std::uint64_t id)
{
    auto result = std::find_if(begin(m_Girls), end(m_Girls),
                               [&](auto&& g){ return id == g.m_Girl->GetID(); });
    if(result != end(m_Girls)) {
        return &(*result);
    }
    return nullptr;
}

sDungeonCust* cDungeon::GetCust(int i)
{
    sDungeonCust* cust = m_Custs;
    int tmp = 0;
    while (cust)
    {
        if (tmp == i) break;
        tmp++;
        cust = cust->m_Next;
    }
    return cust;
}

void cDungeon::ClearDungeonGirlEvents()
{
    for(auto& current : m_Girls) {
        // Clear the girls' events from the last turn
        current.m_Girl->GetEvents().Clear();
    }
}


void cDungeon::Update()
{
    /*
    *    WD: GetNumGirlsOnJob() not testing if the girl worked
    *
    */
    sGirl* TorturerGirlref = nullptr;
    std::string girlName;
    std::stringstream msg;
    std::stringstream ss;

    // Reset counters
    m_NumGirlsTort = m_NumCustsTort = 0;
    m_AntiPreg.Used = 0;

    // WD:    Did we torture the girls
    // WD: If so, who is the Torturer
    if (m_TortureDone) {
        TorturerGirlref = random_girl_on_job(g_Game->buildings(), JOB_TORTURER, false);
        if(!TorturerGirlref) {
            g_Game->error("ERROR: Cannot find the torturer! How did this happen?");
            m_TortureDone = false;
        }
    }

    /*********************************
    *    DO ALL DUNGEON GIRLS
    *********************************/
    // the bodies of last week go first: taking one out inside the loop below made it skip the next prisoner
    std::vector<sGirl*> bodies;
    for (auto& current : m_Girls) {
        if (current.m_Girl && current.m_Girl->is_dead() && current.m_Reason == DUNGEON_DEAD)
            bodies.push_back(current.m_Girl.get());
    }
    for (sGirl* body : bodies) {
        g_Game->push_message(body->FullName() + "'s body has been removed from the dungeon since she was dead.",
                             COLOR_WARNING);
        RemoveGirl(body);
    }

    for(auto& current : m_Girls)
    {
        sGirl* girl = current.m_Girl.get();
        // TODO when can this happen???
        if(!girl) continue;
        girl->save_statistics();

        //            girl->m_Tort = false;// WD: Move till after Girls have been tortured so that we dont torture twice week
        girlName = girl->FullName();
        ss.str("");
        msg.str("");

        // Check for dead girls
        if (girl->is_dead())
        {
            m_NumberDied++;
            OnGirlDead(current);
            continue;
        }
        /*
        *            DAILY Processing
        */
        std::string summary;

        current.m_Weeks++;                        // the number of weeks they have been in the dungeon
        cGirls::CalculateGirlType(*girl);        // update the fetish traits
        cGirls::updateGirlAge(*girl, true);        // update birthday counter and age the girl
        girl->DecayTemp();
        cGirls::EndDayGirls(g_Game->buildings().get_building(0), *girl);
        handle_children(*girl, summary, true);            // handle pregnancy and children growing up
        cGirls::updateSTD(*girl);                // health loss to STD's - NOTE: Girl can die
        cGirls::updateHappyTraits(*girl);        // Update happiness due to Traits - NOTE: Girl can die
        updateGirlTurnDungeonStats(&current);    // Update stats
        cGirls::updateGirlTurnStats(*girl);        // Stat Code common to Dugeon and Brothel

        // Check again for dead girls
        if (girl->health() <= 0)
        {
            m_NumberDied++;
            OnGirlDead(current);

            msg.str(""); ss.str("");
            girl->AddMessage("${name} has died in the dungeon.", EImageBaseType::DEATH, EVENT_DANGER);
            girl->AddMessage("${name} has died.  Her body will be removed by the end of the week.\n", EImageBaseType::DEATH, EVENT_SUMMARY);

            // if there is a torturer send her a message
            if (m_TortureDone)
            {
                msg.str("");
                msg << girlName << " has died in the dungeon under her care!";
                TorturerGirlref->AddMessage(msg.str(), EImageBaseType::DOM, EVENT_DUNGEON);
            }

            continue;
        }

        // Have dungeon girls tortured by the Torturer, or kept under non-violent discipline
        if (m_TortureDone)
        {
            if (g_Game->settings().get_bool(settings::DUNGEON_TORTURER_DISCIPLINE))
            {
                // she enforces the routine without hurting anyone
                if (girl->get_base_stat(STAT_OBEDIENCE) < 75)
                    obedience::change(*girl, 2, "discipline");
                girl->happiness(-1);
            }
            else
            {
                cGirlTorture gt(&current, TorturerGirlref);
            }
        }

        // weekly obedience summary; the week also passes for her obedience bookkeeping
        {
            std::string obedience_text = obedience::summary(girl->m_ObedienceTracker);
            if (!obedience_text.empty())
                girl->AddMessage(obedience_text, EImageBaseType::JAIL, EVENT_DUNGEON);
            obedience::start_new_week(*girl);
        }

        /*        `J` merged WARNING MESSAGES and SUMMARY MESSAGES
        *            Allow girl sorting in turn summary
        */
        //    `J` set the basics
        msg.str(""); ss.str("");
        msg << girlName << " is languishing in the dungeon.\n \n";
        EEventType msgtype = EVENT_DUNGEON;
        EImageBaseType imgtype = EImageBaseType::JAIL;
        int    nHealth = girl->health();
        int    nTired = girl->tiredness();

        //    `J` check them for dangers or warnings
        if (nHealth < 20 || nTired > 80)
        {
            msg << "DANGER: " << girlName;
            msgtype = EVENT_DANGER;
        }
        else if (nHealth < 40 || nTired > 60)
        {
            msg << "WARNING: " << girlName;
            msgtype = EVENT_WARNING;
        }

        //    `J` did msgtype change?
        if (msgtype != EVENT_DUNGEON)
        {
            if (girl->m_Tort)
            {
                msg << " was tortured this week.";
                imgtype = EImageBaseType::TORTURE;
                if (nHealth < 40 || nTired > 60)    { msg << "\nShe"; }
            }
            if (nHealth < 20)                        { msg << " is severely injured"; }
            else if (nHealth < 40)                    { msg << " is injured"; }
            if (nHealth < 40 && nTired > 60)        { msg << " and"; }
            else if (nTired > 60)                    { msg << " is"; }
            else                                    { msg << "."; }
            if (nTired > 80)                        { msg << " exhausted, it may effect her health."; }
            else if (nTired > 60)                    { msg << " tired."; }
            msg << "\n \nHer health is " << nHealth << ".\nHer tiredness is " << nTired << ".";
        }
        girl->AddMessage(msg.str(), imgtype, msgtype);

        girl->m_Tort = false;
    }

    /*
    *            WD:  Torturer Girl summary
    *                Processed after all dGirls
    */
    if (m_TortureDone && !m_Girls.empty())
    {
        msg.str("");
        msg << TorturerGirlref->FullName() << " has tortured " << m_NumGirlsTort << " girls in the Dungeon.";
        TorturerGirlref->AddMessage(msg.str(), EImageBaseType::DOM, EVENT_DUNGEON);
    }



    /*********************************
    *    DO ALL CUSTOMERS
    *********************************/
    int starving = 0;
    if (m_Custs)
    {
        sDungeonCust* current = m_Custs;
        while (current)
        {
            current->m_Tort = false;
            // a customer tortured to death (a starved one is marked dead already, below)
            if (current->m_Health <= 0 && current->m_Reason != DUNGEON_DEAD)
            {
                OnCustomerDead(current);
            }
            if (current->m_Reason == DUNGEON_DEAD)
            {
                sDungeonCust* temp = current;
                current = current->m_Next;
                RemoveCust(temp);
                continue;
            }

            /*
            *            lose health if not feeding
            *
            *            Mod: removed "no-effect" branch to silence
            *            compiler
            */
            if (!current->m_Feeding) current->m_Health -= 5;

            current->m_Weeks++;
            if (current->m_Health <= 0)
            {
                OnCustomerDead(current);
            }
            else if (!current->m_Feeding && current->m_Health <= 5)
            {
                ++starving;
            }
            current = current->m_Next;
        }
    }
    // stage 3b: a dead customer is a dead free man, so warn before he starves
    if (starving > 0) {
        std::stringstream warning;
        warning << (starving == 1 ? "A customer" : std::to_string(starving) + " customers")
                << " in your dungeon will starve to death next week unless you feed "
                << (starving == 1 ? "him" : "them") << ". Each dead customer costs suspicion +"
                << law::CUSTOMER_DEATH_SUSPICION << ", guard " << law::CUSTOMER_DEATH_GUARD << " and city hall "
                << law::CUSTOMER_DEATH_CITY_HALL << ".";
        g_Game->push_message(warning.str(), COLOR_WARNING);
    }
}

void cDungeon::OnGirlDead(sDungeonGirl& current) const {
    current.m_Reason = DUNGEON_DEAD;
    // stage 2c: a death in the dungeon is talked about; stage 3b: a free girl's cannot be hidden, a lawful slave's
    // costs little. The suspicion, the factions and the player's evil.
    if (current.m_Girl) {
        g_Game->push_message(law::girl_died(*current.m_Girl), COLOR_WARNING);
    } else {
        g_Game->push_message("A girl has died in the dungeon.\nHer body will be removed by the end of the week.", COLOR_WARNING);
    }
    for(auto& bld : g_Game->buildings().buildings()) {
        bld->girls().apply([](sGirl& g){
            g.pcfear(2);
        });
    };
}

void cDungeon::OnCustomerDead(sDungeonCust* current) {
    m_NumberDied++;
    current->m_Reason = DUNGEON_DEAD;
    // stage 3b: a free man died: always found out, and it costs with the guard, the city hall and the church
    std::stringstream ss;
    ss << "A customer has died in the dungeon: suspicion +" << law::CUSTOMER_DEATH_SUSPICION << ", guard "
       << law::CUSTOMER_DEATH_GUARD << ", city hall " << law::CUSTOMER_DEATH_CITY_HALL
       << ".\nTheir body will be removed by the end of the week.";
    g_Game->push_message(ss.str(), COLOR_WARNING);
    law::customer_died();
    // stage 5d: word gets around where the player holds the most businesses
    fear::in_seat(1);
}

sDungeonWeek dungeon_week(const sDungeonGirl& prisoner)
{
    const sGirl& girl = *prisoner.m_Girl;
    const int obedience = girl.get_base_stat(STAT_OBEDIENCE);
    sDungeonWeek week;
    if (!prisoner.m_Feeding)
    {
        week.Health = -5;
        week.Happiness = girl.is_slave() ? -3 : -5;
        week.Tiredness = girl.is_slave() ? 1 : 2;
        week.Obedience = week.ObedienceMin = 2;
    }
    else if (prisoner.m_Regime == EDungeonRegime::ISOLATION)
    {
        // no contact, basic food: she learns quickly that resisting gets her nowhere, but it wears her down
        week.Health = -1;
        week.Happiness = -5;
        week.Tiredness = -10;
        week.Obedience = week.ObedienceMin = obedience < 50 ? 4 : obedience < 75 ? 2 : 0;
    }
    else
    {
        // order: regular food and a firm routine
        week.Health = 2;
        week.Happiness = -2;
        week.Tiredness = -10;
        week.Obedience = obedience < 50 ? 3 : obedience < 75 ? 1 : 0;
        week.ObedienceMin = obedience < 50 ? 3 : 0;
    }
    return week;
}

void cDungeon::updateGirlTurnDungeonStats(sDungeonGirl* d_girl)
{
    /*
    *    WD: Update each turn the stats for girls in dudgeon
    */
    sGirl* girl = d_girl->m_Girl.get();

    // Sanity check. Abort on dead girl
    if (girl->is_dead()) return;

    const sDungeonWeek week = dungeon_week(*d_girl);
    const char* reason = "dungeon routine";
    if (d_girl->m_Feeding && d_girl->m_Regime == EDungeonRegime::ISOLATION)
    {
        reason = "isolation";
        girl->pcfear(3);
        girl->mana(5);
        girl->spirit(-2);
        girl->pclove(-2);
    }
    else if (d_girl->m_Feeding)
    {
        girl->pcfear(2);
        girl->mana(5);
        girl->spirit(-1);
    }
    else    // feeding off
    {
        reason = "starved";
        girl->confidence(-2);
        girl->spirit(-2);
        girl->mana(1);
        girl->bdsm(2);
        girl->pclove(girl->is_slave() ? -1 : -4);
        girl->pclove(girl->is_slave() ? -2 : -5);
        girl->pcfear(girl->is_slave() ? 4 : 6);
    }
    girl->tiredness(week.Tiredness);
    girl->happiness(week.Happiness);
    girl->health(week.Health);
    if (week.Obedience > 0 && (week.ObedienceMin > 0 || g_Dice.percent(50)))
        obedience::change(*girl, week.Obedience, reason);
}

void cDungeon::SetTortureDone()
{
    m_TortureDone = true;
}

bool cDungeon::SendGirlToDungeon(std::shared_ptr<sGirl> girl)
{
    std::stringstream ss;
    bool success = true;
    int reason = girl->m_Spotted ? DUNGEON_GIRLSTEAL : DUNGEON_GIRLWHIM;

    auto result = AttemptEscape(*girl);
    switch(result) {
        case EGirlEscapeAttemptResult::SUBMITS:
            ss << "She goes quietly with a sullen look on her face.";
            break;
        case EGirlEscapeAttemptResult::STOPPED_BY_GOONS:
            ss << "She puts up a fight ";
            ss << "but your goons manage to drag her unconscious to the dungeon.";
            break;
        case EGirlEscapeAttemptResult::STOPPED_BY_PLAYER:
            ss << "She manages to defeat your goons, but your personal intervention prevented her from escaping! ";
            ss << "You place her unconscious body in the dungeon.";
            break;
        case EGirlEscapeAttemptResult::SUCCESS:
            ss << "After defeating you goons and you, she escapes to the outside.\n";
            ss << "She will escape for good in 6 weeks if you don't send someone after her.";
            girl->run_away();
            success = false;
            std::stringstream smess;
            smess << girl->FullName() << " has run away";
            g_Game->push_message(smess.str(), 1);
    }
    g_Game->push_message(ss.str(), 0);

    if (success)
        g_Game->dungeon().AddGirl(std::move(girl), reason);
    return success;
}

void cDungeon::SetFeeding(int num, bool allow) {
    if ((num - GetNumGirls()) >= 0)    // it is a customer
    {
        GetCust(num - GetNumGirls())->m_Feeding = allow;
    }
    else
    {
        GetGirl(num)->m_Feeding = allow;
    }
}

void cDungeon::ReleaseGirl(int index, cBuilding& target) {
    auto* dgirl = GetGirl(index);
    // a girl who does not hate you and was not tortured is grateful to be let out
    if (dgirl && !dgirl->m_EverTortured && dgirl->m_Girl->pclove() > 0 && !dgirl->m_Girl->is_dead()) {
        dgirl->m_Girl->upd_temp_stat(STAT_OBEDIENCE, 5);
    }
    auto girl = RemoveGirl(dgirl);
    target.add_girl(std::move(girl));
}
