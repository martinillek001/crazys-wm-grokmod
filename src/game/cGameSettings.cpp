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

#include "cGameSettings.h"
#include "tinyxml2.h"
#include "xml/util.h"
#include "xml/getattr.h"
#include <utility>
#include "CLog.h"
#include "utils/lookup.h"

// pre-defined setting constants
/*!
 * These are defined here, as constants in the settings namespace.
 * This allows them to be forward-declared in the files in which they
 * are needed, and the linker makes sure there are not typos. Compared
 * to defining all these constants in a header, this has the advantage
 * that adding or changing a constant does not trigger a recompilation
 * of the entire project.
 */
namespace settings {
    const char* INITIAL_GOLD          = "initial.gold";
    const char* INITIAL_BOOSTED_GANGS = "initial.gang_boosted";
    const char* INITIAL_RANDOM_GANGS  = "initial.gang_random";

    const char* WORLD_ENCOUNTER_CHANCE   = "world.encounter_chance";
    const char* WORLD_CATACOMB_UNIQUE    = "world.catacombs.unique_chance";
    const char* WORLD_ENCOUNTER_UNIQUE   = "world.encounter.unique_chance";
    const char* WORLD_ENCOUNTER_UNIQUE_ARENA  = "world.encounter.arena.unique_chance";
    const char* WORLD_ENCOUNTER_UNIQUE_CLINIC = "world.encounter.clinic.unique_chance";
    const char* WORLD_ENCOUNTER_UNIQUE_STUDIO = "world.encounter.studio.unique_chance";
    const char* WORLD_RAPE_STREETS       = "world.rape-chance.streets";
    const char* WORLD_RAPE_BROTHEL       = "world.rape-chance.brothel";
    const char* WORLD_SHOP_UPDATE        = "world.shop.update";

    const char* GANG_MAX_RECRUIT_LIST    = "gang.max_recruit_list";
    const char* GANG_MIN_START_MEMBERS   = "gang.min_start_members";
    const char* GANG_MAX_START_MEMBERS   = "gang.max_start_members";
    const char* GANG_MAX_MEMBERS         = "gang.max_members";
    const char* GANG_REMOVE_CHANCE       = "gang.chance_remove";
    const char* GANG_MIN_WEEKLY_NEW      = "gang.min_weekly_new";
    const char* GANG_MAX_WEEKLY_NEW      = "gang.max_weekly_new";
    const char* GANG_WEAPON_UPGRADE_COST = "gang.weapon_upgrade_cost";
    const char* GANG_WAGES_FACTOR        = "gang.wages_factor";
    const char* GANG_MIN_RIVAL_MEMBERS   = "gang.min_rival_members";
    const char* GANG_MAX_RIVAL_MEMBERS   = "gang.max_rival_members";
    const char* GANG_MIN_RIVAL_SKILL     = "gang.min_rival_skill";
    const char* GANG_MAX_RIVAL_SKILL     = "gang.max_rival_skill";

    const char* USER_HOUSE_PERCENT_FREE  = "user.house_percent.free";
    const char* USER_HOUSE_PERCENT_SLAVE = "user.house_percent.slave";
    const char* USER_ACCOMODATION_FREE   = "user.accommodation.free";
    const char* USER_ACCOMODATION_SLAVE  = "user.accommodation.slave";
    const char* USER_KEEP_TIPS_FREE      = "user.keep_tips.free";
    const char* USER_KEEP_TIPS_SLAVE     = "user.keep_tips.slave";
    const char* USER_PAY_SLAVE           = "user.pay.slave";
    const char* USER_ITEMS_AUTO_USE      = "user.items.auto_use";
    const char* USER_ITEMS_AUTO_EQUIP_COMBAT = "user.items.auto_equip_combat";
    const char* USER_HOROSCOPE           = "user.horoscopetype";
    const char* USER_COMBAT_POPUP        = "user.combat-popup";
    const char* USER_SHOW_NUMBERS        = "user.show-numbers";
    const char* USER_ANTIPREG            = "user.antipreg";

    const char* SLAVE_MARKET_MIN = "slave_market.min_weekly_new";
    const char* SLAVE_MARKET_MAX = "slave_market.max_weekly_new";
    const char* SLAVE_MARKET_UNIQUE_CHANCE  = "slave_market.unique_chance";
    const char* SLAVE_MARKET_TURNOVER_RATE  = "slave_market.turnover";

    const char* TAXES_RATE    = "tax.rate";
    const char* TAXES_MINIMUM = "tax.minimum";
    const char* TAXES_LAUNDRY = "tax.laundry";

    const char* PLAYER_TALK_DEFAULT = "player.talk_count";

    const char* PREG_CONTRA_FAIL   = "pregnancy.chance.contraception_fail";
    const char* PREG_MULTI_CHANCE  = "pregnancy.chance.multiplets";
    const char* PREG_MISS_HUMAN    = "pregnancy.chance.miscarriage.human";
    const char* PREG_CHANCE_PLAYER = "pregnancy.chance.player";
    const char* PREG_CHANCE_CUST   = "pregnancy.chance.customer";
    const char* PREG_CHANCE_GIRL  = "pregnancy.chance.girl";
    const char* PREG_GIRL_CHILD   = "pregnancy.child.girl-chance";
    const char* PREG_DURATION_HUMAN    = "pregnancy.duration.human";
    const char* PREG_WEEKS_GROW    = "pregnancy.duration.growth";
    const char* PREG_COOL_DOWN     = "pregnancy.duration.cooldown";
    const char* PREG_GOOD_FACTOR   = "pregnancy.good_sex_factor";

    const char* MONEY_SELL_ITEM    = "money.sell.item";
    const char* MONEY_SELL_SLAVE   = "money.sell.slave";
    const char* MONEY_BUY_SLAVE    = "money.buy.slave";
    const char* MONEY_COST_ROOM    = "money.cost.room";
    const char* MONEY_COST_CONTRA  = "money.cost.contraception";
    const char* MONEY_COST_HP      = "money.cost.healing_potion";
    const char* MONEY_COST_NET     = "money.cost.net";

    const char* TORTURE_INJURY_CHANCE   = "interact.torture_injury_chance";
    const char* DUNGEON_TORTURER_DISCIPLINE = "interact.torturer_discipline";

    const char* BALANCING_HEALTH_REGAIN = "balancing.health.regain";
    const char* BALANCING_FATIGUE_REGAIN = "balancing.fatigue.regain";

}

cGameSettings::cGameSettings() : cKeyValueBase("Setting", "Name", "Value")
{
    using namespace settings;
    using namespace IntWithBoundsFactoryFunctions;
    // game specific settings
    add_setting(INITIAL_GOLD, "Gold", "The gold you begin with.",
                positive(4000));
    add_setting(INITIAL_BOOSTED_GANGS, "Strong gangs for hire", "How many gangs with better skills you can hire at the start.",
                non_negative(2));
    add_setting(INITIAL_RANDOM_GANGS, "Ordinary gangs for hire", "How many other gangs you can hire at the start.",
                non_negative(2));

    add_setting(WORLD_ENCOUNTER_CHANCE, "Meeting a girl", "Chance to meet a girl on a walk around town or the ER of your clinic, at the arena tryouts or at a casting in your theatre",
                sPercent(30));
    add_setting(WORLD_CATACOMB_UNIQUE, "Unique girls in the catacombs", "How many of the girls found in the catacombs are unique ones.",
                sPercent(50));
    add_setting(WORLD_ENCOUNTER_UNIQUE, "Unique girls in town", "Chance that a girl you meet on a walk around town is a unique one",
                sPercent(50));
    add_setting(WORLD_ENCOUNTER_UNIQUE_ARENA, "Unique girls at the arena", "Chance that a girl you meet at the arena tryouts is a unique one",
                sPercent(50));
    add_setting(WORLD_ENCOUNTER_UNIQUE_CLINIC, "Unique girls at the clinic", "Chance that a girl you meet on a walk around the ER of your clinic is a unique one",
                sPercent(50));
    // (the key is from the film studio that the theatre replaced; old games have it)
    add_setting(WORLD_ENCOUNTER_UNIQUE_STUDIO, "Unique girls at the theatre", "Chance that a girl you meet at a casting in your theatre is a unique one",
                sPercent(50));
    add_setting(WORLD_RAPE_STREETS, "Violence on the streets", "Chance that a customer tries to rape a girl who works the streets.",
                sPercent(5));
    add_setting(WORLD_RAPE_BROTHEL, "Violence in the brothel", "Chance that a customer tries to rape a girl who works in the brothel.",
                sPercent(1));
    add_setting(WORLD_SHOP_UPDATE, "New goods in the shop", "How much of what the shop sells changes each week.",
                sPercent(50));

    add_setting(GANG_MAX_RECRUIT_LIST, "Gangs for hire, most", "The most gangs that wait to be hired.",
                positive(6));
    add_setting(GANG_MIN_START_MEMBERS, "New gang, fewest members", "The fewest members of a gang that can be hired.",
                positive(1));
    add_setting(GANG_MAX_START_MEMBERS, "New gang, most members", "The most members of a gang that can be hired.",
                positive(8));
    add_setting(GANG_MAX_MEMBERS, "Gang size", "The most members one of your gangs can have.",
                positive(10));
    add_setting(GANG_REMOVE_CHANCE, "Gangs that leave", "Chance each week that a gang nobody hired goes away.", sPercent(0.25f));
    add_setting(GANG_MIN_WEEKLY_NEW, "New gangs a week, fewest", "The fewest gangs that come each week to be hired.",
                non_negative(0));
    add_setting(GANG_MAX_WEEKLY_NEW, "New gangs a week, most", "The most gangs that come each week to be hired.",
                positive(2));
    add_setting(GANG_WEAPON_UPGRADE_COST, "Better weapons", "The price of the first weapon level. Each further level costs this much more.",
                positive(150));
    add_setting(GANG_WAGES_FACTOR, "Wages of the gangs", "The wages for every mission are multiplied by this.", 1.f);
    add_setting(GANG_MIN_RIVAL_MEMBERS, "Rival gang, fewest members", "The fewest members of a gang of your rivals.",
                positive(2));
    add_setting(GANG_MAX_RIVAL_MEMBERS, "Rival gang, most members", "The most members of a gang of your rivals.",
                positive(8));
    // This is the base skill. There might be modifiers that change the effective values of these.
    add_setting(GANG_MIN_RIVAL_SKILL, "Rival gang, lowest skill", "The lowest skill of a gang of your rivals.",
                bounded(20, 0, 100));
    add_setting(GANG_MAX_RIVAL_SKILL, "Rival gang, highest skill", "The highest skill of a gang of your rivals.",
                bounded(60, 0, 100));

    add_setting(PLAYER_TALK_DEFAULT, "Talks a week", "How often you can talk to girls each week.",
                positive(10));

    // user adjustable settings
    // TODO why aren't these real percentage values?
    add_setting(USER_HOUSE_PERCENT_FREE, "Your share, free girls", "How much of what a free girl earns is yours, unless you change it for her.",
                bounded(60, 0, 100));
    add_setting(USER_HOUSE_PERCENT_SLAVE, "Your share, slaves", "How much of what a slave earns is yours, unless you change it for her.",
                bounded(100, 0, 100));
    add_setting(USER_ACCOMODATION_FREE, "Rooms for free girls", "How good the room of a new free girl is, from 0 to 9.",
                bounded(5, 0, 9));
    add_setting(USER_ACCOMODATION_SLAVE, "Rooms for slaves", "How good the room of a new slave is, from 0 to 9.",
                bounded(1, 0, 9));
    add_setting(USER_KEEP_TIPS_FREE, "Free girls keep tips", "Whether free girls may keep their tips.", true);
    add_setting(USER_KEEP_TIPS_SLAVE, "Slaves keep tips", "Whether slaves may keep their tips.", false);
    add_setting(USER_PAY_SLAVE, "Pay slaves", "Whether you pay your slaves.", false);

    add_setting(USER_ITEMS_AUTO_USE, "Use items automatically", "Items of yours are given to girls who need them.", false);
    add_setting(USER_ITEMS_AUTO_EQUIP_COMBAT, "Put on combat gear", "Girls put on their combat gear before a job with fights.", true);
    add_setting(USER_HOROSCOPE, "Horoscope", "Which dates the signs of the zodiac have.", bounded(1, 0, 2));
    add_setting(USER_COMBAT_POPUP, "Show fights", "The details of a fight open in a window.", true);
    add_setting(USER_SHOW_NUMBERS, "Show more numbers", "Some texts of the game also give the numbers behind them.", false);
    add_setting(USER_ANTIPREG, "Anti-preg potions", "Who uses them: each girl by her own setting, every girl, or no girl.",
                std::string("Per girl"));

    add_setting(SLAVE_MARKET_MIN, "Girls for sale, fewest", "The fewest girls at the slave market.",
                positive(5));
    add_setting(SLAVE_MARKET_MAX, "Girls for sale, most", "The most girls at the slave market.",
                positive(12));
    add_setting(SLAVE_MARKET_UNIQUE_CHANCE, "Unique girls for sale", "Chance that a girl at the slave market is a unique one.", sPercent(0.35f));
    add_setting(SLAVE_MARKET_TURNOVER_RATE, "New girls each week", "How many of the girls at the slave market are replaced each week.", sPercent(0.5f));

    add_setting(TAXES_RATE, "Tax rate", "How much of your income the city takes. Influence at the city hall lowers it.", sPercent(0.06f));
    add_setting(TAXES_MINIMUM, "Lowest tax rate", "Influence cannot bring the tax rate below this.", sPercent(0.01f));
    add_setting(TAXES_LAUNDRY, "Money laundering", "The most of your income that you can hide from the city.", sPercent(0.25f));

    add_setting(PREG_CONTRA_FAIL, "Contraception fails", "Chance that a potion does not protect her.", sPercent(0.00f));
    add_setting(PREG_MULTI_CHANCE, "Twins and more", "Chance of more than one baby.", sPercent(0.01f));
    add_setting(PREG_MISS_HUMAN, "Miscarriage", "Chance to lose a human child.", sPercent(0.01f));

    add_setting(PREG_CHANCE_PLAYER, "Chance with you", "The chance that you make a girl pregnant, before her fertility.", sPercent(0.25f));
    add_setting(PREG_CHANCE_CUST, "Chance with a customer", "The chance that a customer makes a girl pregnant, before her fertility.", sPercent(0.25f));
    add_setting(PREG_CHANCE_GIRL, "Fertility of girls", "The chance that a girl is fertile, before her traits.", sPercent(0.25f));

    add_setting(PREG_GIRL_CHILD, "Daughters", "How many of the children are girls.", sPercent(0.5f));
    add_setting(PREG_DURATION_HUMAN, "Pregnancy", "How long she carries a human child.",
                positive(38));
    add_setting(PREG_WEEKS_GROW, "Growing up", "How long a child takes to grow up.",
                positive(60));
    add_setting(PREG_COOL_DOWN, "Rest after a birth", "How long it takes until she can be pregnant again.",
                positive(4));
    add_setting(PREG_GOOD_FACTOR, "Good sex", "The chance is multiplied by this if both enjoyed it. 1 changes nothing.", 2.f);

    add_setting(MONEY_SELL_ITEM, "Selling items", "How much of its price you get for an item.", sPercent(.5f));
    add_setting(MONEY_SELL_SLAVE, "Selling slaves", "How much of her worth you get for a slave.", sPercent(.9f));
    add_setting(MONEY_BUY_SLAVE, "Buying slaves", "How much of her worth you pay for a slave.", sPercent(.9f));
    add_setting(MONEY_COST_ROOM, "A new room", "The price of one more room in a building.",
                positive(1000));
    add_setting(MONEY_COST_CONTRA, "Anti-preg potion", "The price of one potion.",
                non_negative(2));
    add_setting(MONEY_COST_HP, "Healing potion", "The price of one potion for your gangs.",
                non_negative(10));
    add_setting(MONEY_COST_NET, "Net", "The price of one net for your gangs.",
                non_negative(5));

    add_setting(TORTURE_INJURY_CHANCE, "Injury by torture", "Chance that torture leaves a lasting injury.",
                sPercent(.03f));
    add_setting(DUNGEON_TORTURER_DISCIPLINE, "The torturer uses discipline",
                "If on, the girl on the Torturer job keeps the dungeon girls under a strict, non-violent routine "
                "(+2 obedience a week up to 75, a little unhappiness) instead of torturing them.", false);

    add_setting(BALANCING_HEALTH_REGAIN, "Health a week", "How much health a girl regains each week.",
                non_negative(2));
    add_setting(BALANCING_FATIGUE_REGAIN, "Tiredness a week", "How much less tired a girl is each week.",
                non_negative(2));
}

void cGameSettings::add_setting(const char* tag, const char* name, const char* desc, settings_value_t default_value)
{
    const int place = int(m_Settings.size());
    m_Settings[tag] = sKeyValueEntry{tag, name, desc, std::move(default_value), place};
}

const settings_value_t & cGameSettings::get_value(const char* name) const
{
    return get_entry(name).value;
}

std::string cGameSettings::get_display_name(const char* name) const {
    return get_entry(name).name;
}

std::string cGameSettings::get_description(const char* name) const {
    return get_entry(name).description;
}

void cGameSettings::save_xml(tinyxml2::XMLElement& target) const {
    auto& root = PushNewElement(target, "Settings");
    for(auto& s : m_Settings) {
       auto& el = PushNewElement(root, m_ElementName);
       el.SetAttribute(m_KeyName, s.first.c_str());
       save_value_xml(el, s.second.value);
    }
}

std::vector<const sKeyValueEntry*> cGameSettings::list_all_settings() const {
    std::vector<const sKeyValueEntry*> result;
    result.reserve(m_Settings.size());
    for(auto& setting : m_Settings)
        result.push_back(&setting.second);
    return std::move(result);
}

std::vector<std::string> cGameSettings::keys() const {
    std::vector<std::string> result;
    result.reserve(m_Settings.size());
    for(auto& setting : m_Settings)
        result.push_back(setting.first);
    return std::move(result);
}

settings_value_t& cGameSettings::get_value(const char* name) {
    return const_cast<settings_value_t&>(get_entry(name).value);
}

const sKeyValueEntry& cGameSettings::get_entry(const char* name) const {
    return m_Settings.at(name, "Could not find setting");
}

