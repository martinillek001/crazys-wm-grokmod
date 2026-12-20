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

#include "SlaveMarketPurchase.h"
#include <sstream>
#include <stdexcept>
#include "CLog.h"
#include "IGame.h"
#include "cGold.h"
#include "cTariff.h"
#include "events.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"
#include "scripting/IScriptManager.h"
#include "text/repo.h"
#include "utils/DirPath.h"
#include "xml/util.h"

using namespace slave_market;

namespace {
    /// Gives the texts of SlaveMarket.xml access to the player's disposition.
    class cSlaveMarketIF : public IInteractionInterface {
    public:
        bool LookupBoolean(const std::string&) const final {
            throw std::logic_error("N/A");
        }

        int LookupNumber(const std::string& name) const final {
            if(name == "Disposition") {
                return g_Game->player().disposition();
            } else {
                throw std::logic_error("N/A");
            }
        }

        void TriggerEvent(const std::string&) const final {
            throw std::logic_error("N/A");
        }
        void SetVariable(const std::string&, int) const final {
            throw std::logic_error("N/A");
        }
        void SetVariable(const std::string&, std::string) const final {
            throw std::logic_error("N/A");
        }
    };

    using girl_list_t = std::shared_ptr<std::vector<std::shared_ptr<sGirl>>>;

    /// Runs the `girl:bought` event for the girl at `index`. Once that script has finished, this continues with
    /// the next girl.
    void run_bought_events_from(girl_list_t girls, std::size_t index) {
        for(; index < girls->size(); ++index) {
            try {
                auto handle = (*girls)[index]->TriggerEvent(events::GIRL_BOUGHT);
                if(!handle || handle->is_finished())
                    continue;
                handle->SetDoneCallback([girls, index](const scripting::sScriptValue&) {
                    run_bought_events_from(girls, index + 1);
                });
                return;
            } catch (const std::exception& error) {
                g_LogFile.error("scripting", "Could not run '", events::GIRL_BOUGHT, "' for ",
                                (*girls)[index]->FullName(), ": ", error.what());
            }
        }
    }

    std::string not_enough_gold_text(const std::vector<sGirl*>& girls, int total_cost) {
        std::size_t numgirls = girls.size();
        std::stringstream text;
        if (numgirls > 4 && g_Game->gold().ival() < total_cost / 2) text << "Calm down!  ";
        text << "You don't have enough money to purchase ";
        switch (numgirls)
        {
        case 1: text << girls.front()->FullName(); break;
        case 2: text << "these two"; break;
        case 3: text << "these three"; break;
        default: text << numgirls; break;
        }
        text << (numgirls <= 1 ? "" : " girls") << ".";
        return text.str();
    }

    void dungeon_text(std::stringstream& ss, std::size_t numgirls) {
        bool one = numgirls == 1;
        switch(disposition_level(g_Game->player().disposition())) {
        case eDisposition::BENEVOLENT:
            ss << "\"Don't worry " << (one ? "my dear" : "ladies")
               << ", I'm only sending you there until I find room for you somewhere better.\"\n";
            break;
        case eDisposition::NICE:
            ss << "\"Don't worry " << (one ? "my dear" : "ladies") << ", you will not be in there long, I promise.\"\n";
            break;
        case eDisposition::PLEASANT:
            ss << "\"Try to make " << (one ? "yourself" : "yourselves")
               << " comfortable, you should not be in there too long.\"\n";
            break;
        case eDisposition::NEUTRAL:
            ss << "\"To the Dungeon with " << (one ? "you" : "them") << ", I'll see you there shortly.\"\n";
            break;
        case eDisposition::NOT_NICE:
            ss << "\"To the Dungeon with " << (one ? "you" : "them") << ". I'll enjoy this, but you may not.\"\n";
            break;
        case eDisposition::MEAN:
            ss << "\"To the Dungeon with " << (one ? "you" : "them") << ". Put " << (one ? "her" : "them")
               << " in chains and I'll get to them when I am done here.\"\n";
            break;
        case eDisposition::EVIL:
            ss << "\"You are off to your new home, the Dungeon, where my dreams happen and your dreams become nightmares.\"\n";
            break;
        }
    }

    void clinic_text(std::stringstream& ss, const std::vector<sGirl*>& girls) {
        ss << (girls.size() == 1 ? "She is" : "They are") << " brought to the Clinic where they are given a full checkup.\n";
        for (auto& girl : girls)
        {
            girl->health(100);
            girl->happiness(100);
            girl->tiredness(-100);
            girl->service(std::max(0, g_Dice.bell(-1, 3)));
            girl->medicine(std::max(0, g_Dice.bell(-2, 3)));
            girl->morality(std::max(0, g_Dice.bell(-2, 2)));
            if (has_disease(*girl))
            {
                std::vector<std::string> diseases;
                if (girl->has_active_trait(traits::AIDS))       diseases.emplace_back(traits::AIDS);
                if (girl->has_active_trait(traits::CHLAMYDIA))  diseases.emplace_back(traits::CHLAMYDIA);
                if (girl->has_active_trait(traits::HERPES))     diseases.emplace_back(traits::HERPES);
                if (girl->has_active_trait(traits::SYPHILIS))   diseases.emplace_back(traits::SYPHILIS);
                ss << girl->FullName() << " has been diagnosed with ";
                if (diseases.empty()) {
                    ss << "an unknown disease";
                } else {
                    for(std::size_t i = 0; i < diseases.size(); ++i) {
                        if(i > 0) ss << " and ";
                        ss << diseases[i];
                    }
                }
                ss << ".\n";
            }
        }
    }

    void studio_text(std::stringstream& ss, const std::vector<sGirl*>& girls) {
        int numgirls = static_cast<int>(girls.size());
        ss << "\"Ok " << (numgirls == 1 ? "my dear" : "ladies") << ", here are a couple of scripts to practice with on your way to the Studio.\"\n";
        if (numgirls == 1)        // single girl flavor texts
        {
            auto& girl = girls.front();
            if (girl->has_active_trait(traits::PORN_STAR))
            {
                ss << girl->FullName() << ": \"Script? I don't need a script, just tell me who to fuck and where the camera is and I'll get it done.\"\n";
            }
            else if (girl->has_active_trait(traits::ACTRESS))
            {
                ss << girl->FullName() << ": \"This is a rather short script, I'm used to long dialogues. I don't seem to get a lot of lines here, how much camera time do I get?\"\nGuard: \"Don't worry sweetheart, your mouth will get a lot to do.\"\n";
            }
            else if (girl->has_active_trait(traits::SHY))
            {
                ss << girl->FullName() << ": \"I can't act, I can barely talk to other people. I get tongue tied whenever I'm around people.\"\nGuard: \"Tongued? Tied? That shouldn't be a problem sweetheart, they can work with anything where you are going.\"\n";
                girl->happiness(-10);
            }
            else
            {
                ss << girl->FullName() << " spends her time going over the scripts, disgusted at times, turned on at others.";
                girl->performance(g_Dice % 4);
                girl->libido(g_Dice % 10);
            }
        }
        else                    // multiple girl flavor texts
        {
            std::string pornstarname;    int pornstarnum = 0;
            std::string actressname;    int actressnum = 0;

            for (auto& girl : girls)
            {
                if (girl->has_active_trait(traits::PORN_STAR))      { pornstarnum++; pornstarname = girl->FullName(); }
                else if (girl->has_active_trait(traits::ACTRESS))   { actressnum++; actressname = girl->FullName(); }
                girl->lesbian(g_Dice % numgirls);
                girl->performance(g_Dice % numgirls);
            }
            if (actressnum > 0 && pornstarnum > 0)
            {
                ss << actressname << ": \"I've been in a few films already, this will be fun.\"\n" << pornstarname << ": \"Its not that kind of film honey.\"\n";
            }
            ss << "The girls practice their scripts, playing different roles and with eachother.\n";
        }
    }

    void arena_text(std::stringstream& ss, const std::vector<sGirl*>& girls) {
        ss << "Guard: \"Ok " << (girls.size() == 1 ? "sweetheart" : "ladies") << ", we are headed for the Arena where you will train and eventually fight for your new master, " << g_Game->player().FullName() << ". Your first lesson, to carry these heavy packages to the Arena. Load up and march.\"\n";
        for (auto& girl : girls)
        {
            girl->strength(g_Dice % 6);
            girl->constitution(g_Dice % 3);
            girl->tiredness(g_Dice % 30);
        }
    }

    void casino_text(std::stringstream& ss, const std::vector<sGirl*>& girls) {
        bool one = girls.size() == 1;
        ss << "When " << (one ? "she arrives" : "the girls arrive") << " at the Casino " << (one ? "she is" : "they are") << " shown the tables, the bar and the stage, and " << (one ? "she starts by polishing the glasses.\n" : "the manager finds them work.\n");
        for (auto& girl : girls)
        {
            girl->service(g_Dice % 5);
            girl->refinement(g_Dice % 3);
        }
    }

    void farm_text(std::stringstream& ss, const std::vector<sGirl*>& girls) {
        bool one = girls.size() == 1;
        ss << (one ? "She is" : "The girls are") << " brought to your stall at the town's farmers market until they are ready to go to the Farm. While there, " << (one ? "she is" : "they are") << " shown the various animals and goods that they will be producing on the farm.\n";
        for (auto& girl : girls)
        {
            girl->farming(g_Dice % 5 + 1);
            girl->animalhandling(g_Dice % 5 + 1);
            girl->herbalism(g_Dice % 3);
        }
    }
}

eDisposition slave_market::disposition_level(int disposition) {
    if(disposition >= 80)  return eDisposition::BENEVOLENT;
    if(disposition >= 50)  return eDisposition::NICE;
    if(disposition >= 10)  return eDisposition::PLEASANT;
    if(disposition >= -10) return eDisposition::NEUTRAL;
    if(disposition >= -50) return eDisposition::NOT_NICE;
    if(disposition >= -80) return eDisposition::MEAN;
    return eDisposition::EVIL;
}

int slave_market::total_price(const std::vector<sGirl*>& girls) {
    int total = 0;
    for(auto& girl : girls) {
        total += g_Game->tariff().slave_buy_price(*girl);
    }
    return total;
}

std::string slave_market::destination_text(const cBuilding* target) {
    if(!target) return "the Dungeon";
    switch(target->type()) {
    case BuildingType::BROTHEL: return "your brothel: " + target->name();
    case BuildingType::ARENA:   return "the Arena";
    case BuildingType::STUDIO:  return "the Studio";
    case BuildingType::CASINO:  return "the Casino";
    case BuildingType::FARM:    return "the Farm";
    case BuildingType::CLINIC:  return "the Clinic";
    case BuildingType::HOUSE:   return "your House";
    case BuildingType::SCHOOL:  return "the School";
    case BuildingType::WORKSHOP: return "the Workshop";
    }
    return target->name();
}

void slave_market::affect_girl_by_disposition(sGirl& girl, int disposition)
{
    switch(disposition_level(disposition)) {
    case eDisposition::BENEVOLENT:
        girl.health(g_Dice % 10);
        girl.happiness(g_Dice % 20);
        girl.tiredness(-(g_Dice % 10));
        girl.pclove(g_Dice.bell(-2, 10));
        girl.pcfear(g_Dice.bell(-5, 1));
        girl.obedience(g_Dice.bell(-1, 5));
        girl.confidence(g_Dice.bell(-1, 5));
        girl.spirit(g_Dice.bell(-2, 10));
        girl.dignity(g_Dice.bell(-2, 5));
        girl.morality(g_Dice.bell(-2, 5));
        girl.refinement(g_Dice.bell(-2, 5));
        girl.sanity(g_Dice.bell(-1, 5));
        girl.fame(std::max(0, g_Dice.bell(-1, 1)));
        break;
    case eDisposition::NICE:
        girl.health(g_Dice % 5);
        girl.happiness(g_Dice % 10);
        girl.tiredness(-(g_Dice % 5));
        girl.pclove(g_Dice.bell(-2, 6));
        girl.pcfear(g_Dice.bell(-3, 1));
        girl.obedience(g_Dice.bell(-1, 3));
        girl.confidence(g_Dice.bell(-1, 3));
        girl.spirit(g_Dice.bell(-1, 5));
        girl.dignity(g_Dice.bell(-1, 3));
        girl.morality(g_Dice.bell(-1, 3));
        girl.refinement(g_Dice.bell(-1, 3));
        girl.sanity(g_Dice.bell(-1, 3));
        break;
    case eDisposition::PLEASANT:
        girl.happiness(g_Dice % 5);
        girl.pclove(g_Dice.bell(-2, 2));
        girl.pcfear(g_Dice.bell(-1, 1));
        girl.obedience(g_Dice.bell(-1, 1));
        girl.confidence(g_Dice.bell(-1, 1));
        girl.spirit(g_Dice.bell(-1, 1));
        girl.dignity(g_Dice.bell(-1, 1));
        girl.morality(g_Dice.bell(-1, 1));
        girl.refinement(g_Dice.bell(-1, 1));
        girl.sanity(g_Dice.bell(-1, 1));
        break;
    case eDisposition::NEUTRAL:
        break;
    case eDisposition::NOT_NICE:
        girl.health(-(g_Dice % 2));
        girl.happiness(-(g_Dice % 10));
        girl.tiredness(-(g_Dice % 3));
        girl.pclove(-(g_Dice % 10));
        girl.pcfear(g_Dice % 5);
        girl.obedience(g_Dice.bell(-1, 2));
        girl.confidence(-(g_Dice % 3));
        girl.spirit(-(g_Dice % 5));
        girl.dignity(-(g_Dice % 3));
        girl.morality(-(g_Dice % 2));
        girl.refinement(-(g_Dice % 2));
        girl.sanity(g_Dice.bell(-2, 2));
        girl.bdsm(std::max(0, g_Dice.bell(-2, 5)));
        break;
    case eDisposition::MEAN:
        girl.health(-(g_Dice % 3));
        girl.happiness(-(g_Dice % 20));
        girl.tiredness(-(g_Dice % 5));
        girl.pclove(-(g_Dice % 20));
        girl.pcfear(g_Dice % 10);
        girl.obedience(g_Dice.bell(-1, 4));
        girl.confidence(-(g_Dice % 5));
        girl.spirit(-(g_Dice % 10));
        girl.dignity(-(g_Dice % 10));
        girl.morality(-(g_Dice % 2));
        girl.refinement(-(g_Dice % 3));
        girl.sanity(g_Dice.bell(-3, 1));
        girl.bdsm(3 + g_Dice % 10);
        break;
    case eDisposition::EVIL:
        girl.health(-(g_Dice % 5));
        girl.happiness(-(g_Dice % 40));
        girl.tiredness(-(g_Dice % 10));
        girl.pclove(-(g_Dice % 40));
        girl.pcfear(g_Dice % 20);
        girl.obedience(g_Dice.bell(-2, 5));
        girl.confidence(-(g_Dice % 10));
        girl.spirit(-(g_Dice % 20));
        girl.dignity(-(g_Dice % 20));
        girl.morality(-(g_Dice % 3));
        girl.refinement(-(g_Dice % 5));
        girl.sanity(g_Dice.bell(-5, 1));
        girl.bdsm(5 + g_Dice % 12);
        break;
    }
}

void slave_market::affect_dungeon_girl_by_disposition(sGirl& girl, int disposition)
{
    // all girls start in the dungeon without any accommodation
    girl.m_AccLevel = 0;
    bool mas = girl.has_active_trait(traits::MASOCHIST);
    switch(disposition_level(disposition)) {
    case eDisposition::BENEVOLENT:
        // you have a reputation for not torturing so they are not afraid (but you are sending them to a dungeon so...)
        girl.pcfear(g_Dice.bell(-3, 1));
        girl.pclove(g_Dice.bell(-2, 6));
        girl.happiness(g_Dice.bell(-5, 10));
        girl.spirit(g_Dice.bell(-2, 4));
        girl.obedience(g_Dice.bell(-2, 5));
        break;
    case eDisposition::NICE:
        // you have a reputation for not torturing much so they are less afraid (but you are sending them to a dungeon so...)
        girl.pcfear(g_Dice.bell(-2, 2));
        girl.pclove(g_Dice.bell(-4, 4));
        girl.happiness(g_Dice.bell(-10, 5));
        girl.spirit(g_Dice.bell(-2, 2));
        girl.obedience(g_Dice.bell(-2, 2));
        break;
    case eDisposition::PLEASANT:
    case eDisposition::NEUTRAL:
        girl.pcfear(g_Dice % 5 + (mas ? 0 : 3));
        girl.pclove(-(g_Dice % 9) + (mas ? 2 : -2));
        girl.happiness(-(g_Dice % 6 - (mas ? 2 : 0)));
        girl.spirit(-(g_Dice % 4 - (mas ? 2 : 0)));
        girl.obedience(g_Dice % 3 - 1);
        break;
    case eDisposition::NOT_NICE:
        girl.pcfear(g_Dice % 10 + (mas ? 0 : 5));
        girl.pclove(-(g_Dice % 17 - (mas ? 3 : -3)));
        girl.happiness(-(g_Dice % 12 - (mas ? 3 : 0)));
        girl.spirit(-(g_Dice % 7 - (mas ? 2 : 0)));
        girl.obedience(g_Dice % 5 - 2);
        break;
    case eDisposition::MEAN:
        girl.pcfear(g_Dice % 20 + (mas ? 0 : 10));
        girl.pclove(-(g_Dice % 35 - (mas ? 5 : -5)));
        girl.happiness(-(g_Dice % 25 - (mas ? 5 : 0)));
        girl.spirit(-(g_Dice % 15 - (mas ? 3 : 0)));
        girl.obedience(g_Dice % 10 - 3);
        break;
    case eDisposition::EVIL:
        girl.pcfear(g_Dice % 40 + (mas ? 0 : 20));
        // note: unlike the other levels, masochists are not treated differently here (kept as in the original code)
        girl.pclove(-(g_Dice % 70 - 10));
        girl.happiness(-(g_Dice % 50 - (mas ? 10 : 0)));
        girl.spirit(-(g_Dice % 30 - (mas ? 5 : 0)));
        girl.obedience(g_Dice % 20 - 5);
        break;
    }
}

void slave_market::run_bought_events(std::vector<std::shared_ptr<sGirl>> girls) {
    run_bought_events_from(std::make_shared<std::vector<std::shared_ptr<sGirl>>>(std::move(girls)), 0);
}

cPurchase::cPurchase() : m_Texts(ITextRepository::create()) {
    DirPath path = DirPath() << "Resources" << "Data" << "SlaveMarket.xml";
    auto doc = LoadXMLDocument(path.c_str());
    m_Texts->load(*doc->RootElement());
}

cPurchase::cPurchase(std::unique_ptr<ITextRepository> texts) : m_Texts(std::move(texts)) {
}

cPurchase::~cPurchase() = default;

sPurchaseResult cPurchase::buy(const std::vector<sGirl*>& girls, cBuilding* target) {
    sPurchaseResult result;
    const std::size_t numgirls = girls.size();
    if(numgirls == 0) {
        result.Error = ePurchaseError::NO_GIRLS;
        result.Message = "Error, no girls names in the list";
        g_Game->push_message(result.Message, 0);
        return result;
    }
    result.TotalCost = total_price(girls);

    // Check if there is enough room where we want to send them. The dungeon has no limit.
    if (target)
    {
        if (target->free_rooms() <= 0)
        {
            result.Error = ePurchaseError::NO_ROOM;
            result.Message = "The current building has no more room.\nChoose another building to send them to.";
            g_Game->push_message(result.Message, 0);
            return result;
        }
        if (target->free_rooms() < static_cast<int>(numgirls))
        {
            result.Error = ePurchaseError::NOT_ENOUGH_ROOM;
            result.Message = "The current building does not have enough room for all the girls you want to send there.\nChoose another building or select fewer girls at a time to buy.";
            g_Game->push_message(result.Message, 0);
            return result;
        }
    }

    // this pays for them if the player can afford them
    if (!g_Game->gold().slave_cost(result.TotalCost))
    {
        result.Error = ePurchaseError::NOT_ENOUGH_GOLD;
        result.Message = not_enough_gold_text(girls, result.TotalCost);
        g_Game->push_message(result.Message, 0);
        return result;
    }

    std::stringstream ss;
    std::string sendto = destination_text(target);
    ss << "You buy ";
    if (numgirls == 1)       ss << "a girl,   " << girls.front()->FullName() << "   and send her to " << sendto;
    else if (numgirls == 2)  ss << "two girls,   " << girls.front()->FullName() << "   and   " << girls[1]->FullName() << ". You send them to " << sendto;
    else                     ss << numgirls << " girls and send them to " << sendto;
    ss << ".\n\n";

    // flavor texts, some of which also change the girls' stats
    if (!target) {
        dungeon_text(ss, numgirls);
    } else {
        switch (target->type()) {
        case BuildingType::BROTHEL:
            ss << m_Texts->get_text(numgirls == 1 ? "brothel-one" : "brothel-many", cSlaveMarketIF{}) << "\n";
            break;
        case BuildingType::CLINIC: clinic_text(ss, girls); break;
        case BuildingType::STUDIO: studio_text(ss, girls); break;
        case BuildingType::ARENA:  arena_text(ss, girls);  break;
        case BuildingType::CASINO: casino_text(ss, girls); break;
        case BuildingType::FARM:   farm_text(ss, girls);   break;
        case BuildingType::HOUSE:  break;     // no texts yet
        case BuildingType::SCHOOL: break;
        case BuildingType::WORKSHOP: break;
        }
    }

    // send them where they need to go
    const int disposition = g_Game->player().disposition();
    for (auto& girl : girls)
    {
        result.Girls.push_back(girl->shared_from_this());
        std::stringstream sss;
        sss << "Purchased from the Slave Market for " << g_Game->tariff().slave_buy_price(*girl) << " gold.";
        girl->AddMessage(sss.str(), EImageBaseType::PROFILE, EVENT_GOODNEWS);
        girl->set_default_house_percent();
        girl->m_SlaveOrigin = ESlaveOrigin::MARKET;     // stage 2c: the market sells with papers

        if(target) {
            target->add_girl(g_Game->GetSlaveMarket().TakeGirl(girl));
            affect_girl_by_disposition(*girl, disposition);
        } else {
            g_Game->dungeon().AddGirl(g_Game->GetSlaveMarket().TakeGirl(girl), DUNGEON_NEWSLAVE);
            affect_dungeon_girl_by_disposition(*girl, disposition);
        }
    }

    // tell the player what happened, before any script of the girls shows its dialogs
    result.Message = ss.str();
    g_Game->push_message(result.Message, 0);

    // let the scripts know about the new girls (one after the other, as these may show dialogs)
    run_bought_events(result.Girls);
    return result;
}
