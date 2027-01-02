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

#include "ArenaWatch.h"
#include "cGame.h"
#include "cTaxes.h"
#include "HouseSize.h"
#include "CLog.h"
#include "Prison.h"
#include "Law.h"
#include "Moneylender.h"
#include "CustomerDebts.h"
#include "Factions.h"
#include "Fear.h"
#include "TownDemand.h"
#include "Kitchen.h"
#include "Outfits.h"
#include "Rule.h"
#include "Districts.h"
#include "Establishment.h"
#include "cTariff.h"
#include "jobs/IGenericJob.h"
#include "Patrons.h"
#include "Treatments.h"
#include "TownEvents.h"
#include "Transfers.h"
#include "Applicants.h"
#include "ArenaBets.h"
#include "WinnersEvening.h"
#include "Admirers.h"
#include "FreedomFight.h"
#include "ArenaKit.h"
#include "League.h"
#include "Races.h"
#include "Stable.h"
#include "Audience.h"
#include "Family.h"
#include "Household.h"
#include "HouseBets.h"
#include "Parade.h"
#include "TournamentWeek.h"
#include "Feasts.h"
#include "Residence.h"
#include "sConfig.h"
#include "jobs/cJobManager.h"
#include "cGold.h"
#include "cShop.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cInventory.h"
#include "events.h"
#include "cObjectiveManager.hpp"
#include "sStorage.h"
#include "buildings/cDungeon.h"
#include "buildings/cBuildingManager.h"
#include "character/cPlayer.h"
#include "character/cCustomers.h"
#include "traits/ITraitsManager.h"
#include "scripting/IScriptManager.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include "xml/util.h"

#include "interface/fwd.hpp"
#include "interface/cWindowManager.h"

#include <chrono>
#include "character/cSkillCap.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "cGirls.h"
#include <unordered_set>

extern cConfig cfg;

namespace settings {
    extern const char* MONEY_SELL_ITEM;
    extern const char* TAXES_RATE;
    extern const char* TAXES_MINIMUM;
    extern const char* TAXES_LAUNDRY;
    extern const char* SLAVE_MARKET_MIN;
    extern const char* SLAVE_MARKET_MAX;
    extern const char* SLAVE_MARKET_UNIQUE_CHANCE;
    extern const char* SLAVE_MARKET_TURNOVER_RATE;
    extern const char* PLAYER_TALK_DEFAULT;
}

struct cGame::sScriptEventStack {
    scripting::sAsyncScriptHandle ActiveScript;
    std::deque<scripting::sEventID> EventStack;
};

cGame::cGame() :
        m_EventStack( std::make_unique<sScriptEventStack>() ) {
}

std::unique_ptr<IGame> IGame::CreateGame() {
    return std::make_unique<cGame>();
}

// ---------------------------------------------------------------------------------------------------------------------
//                                              Saving and Loading
// ---------------------------------------------------------------------------------------------------------------------
void cGame::LoadCommon(const std::function<void(std::string)>& callback) {
    // traits
    callback("Loading Traits");
    g_LogFile.info("prepare", "Loading Traits");
    LoadTraitFiles(DirPath() << "Resources" << "Data" << "Traits");

    // jobs
    g_LogFile.info("prepare", "Setup Jobs");
    job_manager().setup(callback);

    // load skills
    callback("Loading Skills");
    g_LogFile.info("prepare", "Loading Skills");
    DirPath caps;
    caps << "Resources" << "Data" << "Skills.xml";
    m_SkillCaps->load_from_xml(*LoadXMLDocument(caps.c_str())->RootElement());

    callback("Loading Items");
    auto start_time_items = std::chrono::steady_clock::now();
    g_LogFile.info("prepare", "Loading Items");
    for(const auto& path : DirPath::split_search_path(cfg.items()))
        LoadItemFiles(DirPath::expand_path(path).c_str());
    inventory_manager().LoadOldItemsXML((DirPath() << "Resources" << "Data" << "OldItems.xml").c_str());
    long duration = std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now() - start_time_items ).count();
    g_LogFile.info("prepare", "Loaded items in ", duration, "ms");
    callback("Loaded items in " + std::to_string(duration) + "ms");

    // load the default event mapping
    auto path = DirPath() << "Resources" << "Scripts" << "DefaultEvents.xml";
    script_manager().LoadEventMapping(*script_manager().GetGlobalEventMapping(), path.str());

    // and default girl events
    path = DirPath() << "Resources" << "Scripts" << "DefaultGirl.xml";
    auto ge = script_manager().CreateEventMapping("DefaultGirl", "");
    script_manager().LoadEventMapping(*ge, path.str());
    script_manager().RegisterEventMapping(std::move(ge));
}


void cGame::NewGame(const std::function<void(std::string)>& callback) {
    g_LogFile.info("prepare", "Loading Game Data");
    // setup gold
    gold().reset();

    g_LogFile.info("prepare", "Resetting Player");
    for(auto stat: StatsRange) player().set_stat(stat, 60);
    for(auto skill : SkillsRange) player().set_skill_direct(skill, 10);
    player().SetToZero();
    // stage 3b: everyone neutral, the church at half the player's disposition
    factions().reset(player().disposition());
    // stage 5d: nobody fears the player yet
    fear().reset();
    town_demand().reset();
    prison().reset();
    patrons().reset();
    town_events().reset();
    applicants().reset();
    league().reset();
    races().reset();
    stable().reset();
    armory().reset();
    household().reset();
    family().reset();
    audiences().reset();

    LoadCommon(callback);

    callback("Loading Girls");
    g_LogFile.info("prepare", "Loading Girl Files");
    for(const auto& path : DirPath::split_search_path(cfg.characters()))
        LoadGirlFiles(DirPath::expand_path(path).c_str(), callback);
    for(const auto& file : transfers::ignored_star_files()) callback("NOTICE: " + file);

    g_LogFile.info("prepare", "Update Shop");
    shop().RestockShop();

    callback("Update Slave Market");
    g_LogFile.info("prepare", "Update Slave Market");
    UpdateMarketSlaves();

    m_TalkCount = settings().get_integer(settings::PLAYER_TALK_DEFAULT);
    m_WalkAround = false;
    m_TempleDonated = false;
}

void cGame::LoadGame(const tinyxml2::XMLElement& source, const std::function<void(std::string)>& callback) {
    g_LogFile.info("prepare", "Loading Game Data");

    // load common
    LoadCommon(callback);

    ReadGameAttributesXML(source);

    // girl file list
    auto start_time_girls = std::chrono::steady_clock::now();
    g_LogFile.info("prepare", "Loading Girl List");
    auto gf = source.FirstChildElement("GirlFiles");
    if(gf) {
        for(auto& file : IterateChildElements(*gf, "File")) {
            m_GirlFiles.insert(file.GetText());
        }
    }

    callback("Loading Girl Files");
    g_LogFile.info("prepare", "Loading Girl Files");
    for(const auto& path : DirPath::split_search_path(cfg.characters()))
        LoadGirlFiles(DirPath::expand_path(path).c_str(), callback);
    for(const auto& file : transfers::ignored_star_files()) callback("NOTICE: " + file);

    long duration = std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now() - start_time_girls ).count();
    g_LogFile.info("prepare", "Loaded girls in ", duration, "ms");
    callback("Loaded girls in " + std::to_string(duration) + "ms");

    g_LogFile.log(ELogLevel::NOTIFY, "Loading Rivals");
    callback("Loading Rivals");
    /// TODO fix error handling;
    rivals().LoadRivalsXML(source.FirstChildElement("Rival_Manager"));

    gold().loadGoldXML(source.FirstChildElement("Gold"));            // load player gold

    source.QueryAttribute("Year", &m_Date.year);
    source.QueryAttribute("Month", &m_Date.month);
    source.QueryAttribute("Day", &m_Date.day);

    auto storage_el = source.FirstChildElement("Storage");
    if(storage_el) {
        storage().load_from_xml(*storage_el);
    }

    callback("Loading Player");
    g_LogFile.log(ELogLevel::NOTIFY, "Loading Player");
    player().LoadPlayerXML(source.FirstChildElement("Player"));
    // stage 3b: the factions (an old save gets them from the converter)
    factions().load(source.FirstChildElement("Factions"), player().disposition());
    // stage 5d: the fear in the districts (none in an older save: its customer fear was never read)
    fear().load(source.FirstChildElement("Fear"));
    town_demand().load(source.FirstChildElement("TownDemand"));
    prison().load(source.FirstChildElement("Prison"));
    // stage 3b: the noble patrons (none in an older save)
    patrons().load(source.FirstChildElement("Patrons"));
    // stage 3b: the events of the factions (none yet in an older save)
    town_events().load(source.FirstChildElement("TownEvents"));
    applicants().load(source.FirstChildElement("Applicant"));
    // the league of the arena (an older save starts with a new one)
    league().load(source.FirstChildElement("League"));
    races().load(source.FirstChildElement("Races"));
    stable().load(source.FirstChildElement("Stable"));
    armory().load(source.FirstChildElement("Armory"));
    household().load(source.FirstChildElement("Household"));
    family().load(source.FirstChildElement("Family"));
    audiences().load(source.FirstChildElement("Audiences"));

    g_LogFile.log(ELogLevel::NOTIFY, "Loading Dungeon");
    dungeon().LoadDungeonDataXML(source.FirstChildElement("Dungeon"));

    // initialize new market
    auto* slave_market = source.FirstChildElement("SlaveMarket");
    if(slave_market) {
        GetSlaveMarket().LoadXML(*slave_market);
    }

    // load the buildings!
    g_LogFile.log(ELogLevel::NOTIFY, "Loading Buildings");
    callback("Loading Buildings");
    buildings().LoadXML(source);

    // load the settings
    auto setting_el = source.FirstChildElement("Settings");
    if(setting_el)
        settings().load_xml(*setting_el);

    callback("Loading Girls.");
    g_LogFile.log(ELogLevel::NOTIFY, "Loading Girls");
    girl_pool().LoadGirlsXML(source.FirstChildElement("Girls"));

    callback("Loading Gangs.");
    g_LogFile.log(ELogLevel::NOTIFY, "Loading Gangs");
    gang_manager().LoadGangsXML(source.FirstChildElement("Gang_Manager"));

    // the shop keeps its shelves, so loading a game again does not bring other items; older saves have none
    if (const auto* shop_el = source.FirstChildElement("Shop")) shop().load(*shop_el);
    else shop().RestockShop();

    m_WeekNews.clear();
    if (const auto* news = source.FirstChildElement("WeekNews")) {
        for (const auto& entry : IterateChildElements(*news, "News")) {
            if (const char* text = entry.Attribute("Text")) m_WeekNews.push_back({text, entry.IntAttribute("Color", 0)});
        }
    }

    if (const auto& gone = player().gone_items(); gone.items > 0) {
        const int paid = int(gone.price * settings().get_percent(settings::MONEY_SELL_ITEM).as_ratio());
        gold().item_sales(paid);
        const std::string text = "The shop took back " + std::to_string(gone.items) + (gone.items == 1 ? " thing" : " things") +
                                 " of yours that nobody makes any more, for " + std::to_string(paid) + " gold.";
        m_WeekNews.push_back({text, COLOR_NEUTRAL});
        push_message(text, COLOR_NEUTRAL);
    }

    // stage 3a: a converted save gets its new rivals now that the buildings and the businesses are known
    rivals().after_load();

    EnsureUniqueGirlIDs();
}

void cGame::EnsureUniqueGirlIDs() {
    // The girls of the player keep their IDs (movie scenes refer to their actresses by ID). Girls that were created
    // while loading (e.g. from new girl files), and girls from older saves that got an ID twice, get a new one.
    // Shift processing finds the data of a girl by her ID, so two working girls with the same ID made one of them
    // work for the other one, and she did not earn anything.
    std::unordered_set<std::uint64_t> used;
    int reassigned = 0;
    auto check = [&](sGirl& girl) {
        if (!used.insert(girl.GetID()).second) {
            girl.AssignNewID();
            used.insert(girl.GetID());
            ++reassigned;
        }
    };

    for (auto& building : buildings().buildings()) {
        building->girls().apply(check);
    }
    for (auto& girl : dungeon().girls()) {
        check(*girl.m_Girl);
    }
    for (auto& girl : GetRunaways()) {
        check(*girl);
    }
    GetPrison().apply(check);
    GetSlaveMarket().apply(check);
    // stage 5b: the rivals' girls
    for (auto& rival : rivals().GetRivals()) {
        rival->m_Girls.apply(check);
    }
    for (int i = 0; auto* girl = girl_pool().GetGirl(i); ++i) {
        check(*girl);
    }

    if (reassigned > 0) {
        g_LogFile.info("prepare", "Gave ", reassigned, " girls a new ID because their ID was already in use");
    }
}


void cGame::LoadGirlFiles(const DirPath& location,
                          const std::function<void(const std::string&)>& error_handler) {
    g_LogFile.debug("girls", "Loading girl files from ", location.c_str());
    // first, load unique girls. Process only those that are not
    // already present in the current game.
    FileList girlfiles(location, "*.girlsx");
    for (int i = 0; i < girlfiles.size(); i++)
    {
        if (m_GirlFiles.count(girlfiles[i].leaf()) > 0)
        {
            continue;
        }
        m_GirlFiles.insert(girlfiles[i].leaf());
        try {
            const auto read = girl_pool().LoadGirlsXML(girlfiles[i].full(), location.str(), error_handler);
            // she comes into this game as soon as she has another name
            if (read.left_out && !read.added) m_GirlFiles.erase(girlfiles[i].leaf());
        } catch (const std::runtime_error& error) {
            error_handler(std::string("ERROR: Could not read girls in file '") + girlfiles[i].full() + "': " + error.what() );
        }
    }

    // load all random girls.
    FileList rgirlfiles(location, "*.rgirlsx");
    for (int i = 0; i < rgirlfiles.size(); i++)
    {
        try {
            girl_pool().LoadRandomGirl(rgirlfiles[i].full(), location.str(), error_handler);
        } catch (const std::runtime_error& error) {
            error_handler(std::string("ERROR: Could not read girls in file '") + rgirlfiles[i].full() + "': " + error.what() );
        }
    }

    // and recurse into subdirectories
    auto subdirs = FileList::ListSubdirs(location.str());
    for(auto& dir : subdirs) {
        const auto folder = DirPath(location) << dir.c_str();
        if (transfers::is_stars_folder(folder)) continue;   // they are in the leagues of the arena
        LoadGirlFiles(folder, error_handler);
    }
}

void cGame::LoadTraitFiles(DirPath location) {
    FileList fl_t(location, "*.xml");                // get a file list
    if (fl_t.size() > 0)
    {
        for (int i = 0; i < fl_t.size(); i++)                // loop over the list, loading the files
        {
            g_LogFile.info("traits", "Loading traits from file '", fl_t[i].full(), '\'');
            traits().load_xml(*LoadXMLDocument(fl_t[i].full())->RootElement());
        }
    } else {
        g_LogFile.error("traits", "Could not find any trait files in '", location.c_str(), '\'');
    }
}


void cGame::LoadItemFiles(DirPath location) {
    FileList fl(location, "*.itemsx");
    g_LogFile.log(ELogLevel::NOTIFY, "Found ", fl.size(), " itemsx files");
    fl.scan("*.itemsx");
    // Iterate over the map and print out all key/value pairs. kudos: wikipedia
    g_LogFile.debug("items", "walking map...");
    for (int i = 0; i < fl.size(); i++)
    {
        try {
            g_LogFile.debug("items", "\t\tLoading xml Item from", fl[i].full());
            inventory_manager().LoadItemsXML(fl[i].full());
        } catch (std::runtime_error& error) {
            g_LogFile.error("items", "Could not load items from '", fl[i].full(), "': ", error.what());
        }
    }
}

void cGame::ReadGameAttributesXML(const tinyxml2::XMLElement& el) {
    // load cheating
    m_IsCheating = el.BoolAttribute("Cheat", false);
    m_SaveName = el.Attribute("SaveName") ? el.Attribute("SaveName") : "";

    m_TalkCount = el.IntAttribute("TalkCount", 0);
    m_WalkAround = el.IntAttribute("WalkAround", false);
    m_TempleDonated = el.BoolAttribute("TempleDonated", false);

    // load supply shed level, other goodies
    el.QueryIntAttribute("SupplyShedLevel", &m_SupplyShedLevel);

    // load bribe rate and bank
    el.QueryAttribute("BribeRate", &m_BribeRate);
    el.QueryAttribute("Bank", &m_Bank);
    // stage 2c: the loan from the moneylender (the savings are the bank money)
    moneylender().load(el.FirstChildElement("Moneylender"));
    // stage R2: the customers who owe the player
    debt_book().load(el.FirstChildElement("DebtBook"));

    // load prison
    auto pPrisonGirls = el.FirstChildElement("PrisonGirls");
    if (pPrisonGirls)
    {
        GetPrison().LoadXML(*pPrisonGirls);
    }

    // load runaways
    auto pRunaways = el.FirstChildElement("Runaways");
    if (pRunaways)
    {
        for (auto pGirl = pRunaways->FirstChildElement("Girl"); pGirl != nullptr; pGirl = pGirl->NextSiblingElement("Girl"))
        {    // load each girl and add her
            auto rgirl = std::make_shared<sGirl>(false);
            bool success = rgirl->LoadGirlXML(pGirl);
            if (success) { AddGirlToRunaways(rgirl); }
        }
    }

    // load objective. This does not belong here, but is currently kept for backwards compatibility
    objective_manager().LoadFromXML(el);
}

void cGame::SaveGame(tinyxml2::XMLElement& root) {
    auto& el = root;

    // safe cheat
    el.SetAttribute("Cheat", m_IsCheating);
    if (!m_SaveName.empty()) el.SetAttribute("SaveName", m_SaveName.c_str());

    el.SetAttribute("TalkCount", m_TalkCount);
    el.SetAttribute("WalkAround", m_WalkAround);
    el.SetAttribute("TempleDonated", m_TempleDonated);

    // save bribe rate and bank
    el.SetAttribute("BribeRate", m_BribeRate);
    el.SetAttribute("Bank", m_Bank);
    moneylender().save(PushNewElement(el, "Moneylender"));
    debt_book().save(PushNewElement(el, "DebtBook"));
    factions().save(PushNewElement(el, "Factions"));
    fear().save(PushNewElement(el, "Fear"));
    town_demand().save(PushNewElement(el, "TownDemand"));
    prison().save(PushNewElement(el, "Prison"));
    patrons().save(PushNewElement(el, "Patrons"));
    town_events().save(PushNewElement(el, "TownEvents"));
    applicants().save(PushNewElement(el, "Applicant"));
    league().save(PushNewElement(el, "League"));
    races().save(PushNewElement(el, "Races"));
    stable().save(PushNewElement(el, "Stable"));
    armory().save(PushNewElement(el, "Armory"));
    household().save(PushNewElement(el, "Household"));
    family().save(PushNewElement(el, "Family"));
    audiences().save(PushNewElement(el, "Audiences"));

    // girl file list
    auto& gf = PushNewElement(el, "GirlFiles");
    for(auto& file : m_GirlFiles) {
        PushNewElement(gf, "File").SetText(file.c_str());
    }

    // save prison
    auto& elPrison = PushNewElement(el, "PrisonGirls");
    GetPrison().SaveXML(elPrison);

    // save runaways
    auto& elRunaways = PushNewElement(el, "Runaways");
    for(auto&& rgirl : GetRunaways())
    {
        rgirl->m_DayJob = rgirl->m_NightJob = JOB_RUNAWAY;
        rgirl->SaveGirlXML(elRunaways);
    }

    g_LogFile.log(ELogLevel::NOTIFY, "Saving Rivals");
    rivals().SaveRivalsXML(el);


    g_LogFile.log(ELogLevel::NOTIFY, "Saving Player");
    player().SavePlayerXML(el);

    g_LogFile.log(ELogLevel::NOTIFY, "Saving Dungeon");
    dungeon().SaveDungeonDataXML(&el);

    // output player gold
    gold().saveGoldXML(el);

    // output girls
    girl_pool().SaveGirlsXML(el);    // this is all the girls that have not been acquired

    auto& market = PushNewElement(el, "SlaveMarket");
    GetSlaveMarket().SaveXML(market);

    storage().save_to_xml(PushNewElement(el, "Storage"));
    shop().save(PushNewElement(el, "Shop"));

    auto& news = PushNewElement(el, "WeekNews");
    for (const auto& entry : m_WeekNews) {
        auto& node = PushNewElement(news, "News");
        node.SetAttribute("Text", entry.text.c_str());
        node.SetAttribute("Color", entry.color);
    }

    // output gangs
    gang_manager().SaveGangsXML(el);

    // save objectives.
    objective_manager().SaveToXML(el);

    // output year, month and day
    el.SetAttribute("Year", date().year);
    el.SetAttribute("Month", date().month);
    el.SetAttribute("Day", date().day);

    buildings().SaveXML(el);

    settings().save_xml(el);
}


// ---------------------------------------------------------------------------------------------------------------------
//                                       Game Progression
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    template<class F, class... Args>
    void checked_call(cGame& game, cBuilding& building, F&& callable, Args&& ... args) {
        try {
            (building.*callable)(std::forward<Args>(args)...);
        } catch (std::exception& exception) {
            g_LogFile.error("girls", "Error when processing building ", building.name(), ": ", exception.what());
            game.error("Error when processing building " + building.name() + ": " + exception.what());
        }
    }
}

void cGame::NextWeek()
{
    auto start_time_turn = std::chrono::steady_clock::now();
    // the messages of the week go to the week summary, also if the week ends with an exception
    struct sProcessing {
        explicit sProcessing(bool& flag) : m_Flag(flag) { m_Flag = true; }
        ~sProcessing() { m_Flag = false; }
        bool& m_Flag;
    } processing(m_ProcessingWeek);
    m_WeekNews.clear();
    m_TalkCount = settings().get_integer(settings::PLAYER_TALK_DEFAULT);
    m_WalkAround = false;
    m_TempleDonated = false;
    // stage 3b: the town report of the last week goes; this week's comes at the end
    factions().clear_events();

    g_LogFile.info("turn", "Start processing next week");
    // stage 5d: the town as it stood, to tell the player at the end of the week what he won or lost
    const rule::sSnapshot rule_before = rule::snapshot();
    const long gold_before = gold().ival();
    // who still waits to talk to the player has waited long enough
    audiences().close();
    household().begin_week();
    family().begin_week();
    armory().begin_week();
    stable().begin_week();
    gang_manager().GangStartOfShift();

    auto parallel_buildings = [&](auto&& f){
        for(auto& building : buildings().buildings()) {
            f(*building);
        }
    };

    g_LogFile.info("turn", "Processing buildings: BeginWeek");
    parallel_buildings([&](auto& b){ checked_call(*this, b, &cBuilding::BeginWeek); });

    g_LogFile.info("turn", "Processing buildings: Day Shift");
    parallel_buildings([&](auto& b){ checked_call(*this, b, &cBuilding::RunShift, false); });

    g_LogFile.info("turn", "Processing buildings: Night Shift");
    parallel_buildings([&](auto& b){ checked_call(*this, b, &cBuilding::RunShift, true); });

    // the prisoners the player has hired, before the buildings close their accounts
    prison::hired_week();
    // the scribe has made room for more talks next week
    household().shifts_done();
    // the girls eat before the farm sells what is left, and the outfits the workshop did not make are bought
    kitchen::week();
    outfits::week();
    armory().week_end();
    stable().week_end();
    // the winner of the big tournament has been the guest of a brothel
    evening::week();
    // the hostesses of your house may have a feast ready for the nobility
    feasts::week();
    // what a residence costs, and the mass in its chapel
    residence::week();
    // all fights of the arena are over before the casino pays the bets and the clinic takes in the wounded
    league().play_out();
    races().play_out();
    g_LogFile.info("turn", "Processing buildings: EndWeek");
    for(auto& building : buildings().buildings()) {
        checked_call(*this, *building, &cBuilding::EndWeek);
    }
    // next week the town buys again
    town_demand().week_end();
    // the girls whose treatment is done go home from the clinic
    treatments::week_end();

    // clear the events of dungeon girls
    dungeon().ClearDungeonGirlEvents();

    g_LogFile.info("turn", "Money Processing");
    UpdateBribeInfluence();

    // Update the bribe rate
    gold().bribes(GetBribeRate());
    // stage 3b: the bribe to the captain of the guard is paid apart; both bribes and the girls in the city guard win
    // the factions over
    UpdateFactionsWeek();
    // stage 3b: the patrons move the nobility and the city hall, and may want something or come with an offer
    patrons().week_update();

    // stage 2c: the savings earn their interest from the moneylender at the end of the week, see below

    HandleTaxes();
    // a rich house pays for its size
    if (const long tax = house_size::tax_now(gold().total_profit())) {
        const long saved = household().save_on(tax);
        gold().tax(tax - saved);
        push_message("Your business is so profitable that the city taxes its profit too: " + std::to_string(tax - saved) +
                     " gold." + (saved > 0 ? " Your housekeeper saved you " + std::to_string(saved) + " gold of it."
                                           : std::string(" A friendlier city hall asks for less.")), COLOR_NEUTRAL);
    }
    household().week_end();
    family().week_end();

    g_LogFile.info("turn", "Rivals");
    // the houses that had a bet on a fight of the arena pay it
    houses::week();
    rivals().check_rivals();

    g_LogFile.info("turn", "Prison");
    prison::settle_debts();
    prison().week_end();

    // the other women of the arena fight, and the league is ready for the next week
    g_LogFile.info("turn", "League");
    races().week_end();         // it reads the round of the league
    league().week_end();
    bets::noble_comes();
    parade::ask();
    evening::ask();
    // the best fighters meet their admirers
    admirers::week();
    freedom::ask();

    g_LogFile.info("turn", "Runaways");
    UpdateRunaways();

    // Update the time
    advance_date();

    player().slaves_sold(-cTariff::SLAVE_DEMAND_WEEKLY);

    // stage 2c: the suspicion is the guard's short-term attention. It falls by a tenth each week, a big racket keeps
    // it up, and above law::RAID_THRESHOLD the guard may raid you. Stage 3b: a city hall on your side buries the
    // complaints, and it falls faster.
    player().suspicion(-law::weekly_decay(player().suspicion(), law::suspicion_fade_now()));
    // stage 3b: the guard takes the crimes in the streets of the week personally
    {
        int street = 0;
        for (const auto& entry : player().suspicion_this_week()) {
            if (factions::street_crime(entry.first)) street += entry.second;
        }
        factions().change_tenths(factions::EFaction::GUARD, factions::street_crime_tenths(street), "crimes in town");
    }
    player().new_suspicion_week();
    // stage 3c: the guard notices the rackets in Upper Town twice and those in Lower Town half, and the nobility minds
    // the rackets in Upper Town
    player().suspicion(law::racket_suspicion(districts::suspicion_weight(gang_manager().businesses())), "your rackets");
    factions().change_tenths(factions::EFaction::NOBILITY, districts::nobility_tenths(gang_manager().businesses()),
                             "your rackets in Upper Town");
    if (player().suspicion() > law::RAID_THRESHOLD) CheckRaid();
    else factions().raid_warned(false);
    {
        std::string warning = law::warning_now();
        if (!warning.empty()) push_message(warning, COLOR_WARNING);
    }

    // get money from currently extorted businesses
    std::stringstream ss;
    int num_businesses_extortet = gang_manager().GetNumBusinessExtorted();
    if (num_businesses_extortet > 0)
    {
        if (g_Dice.percent(6.7))
        {
            // stage 2c: by law, she is your debt slave for good, with papers
            auto girl = moneylender::debt_slave();
            ss << "A man cannot pay so he signs his daughter " << girl->FullName()
               << " over to you as a debt slave to clear his debt. ";
            girl->AddMessage("${name}'s father could not pay his debt to you so he gave her to you as a debt slave.", EImageBaseType::PROFILE, EVENT_DUNGEON);
            ss << household().arrive(std::move(girl), DUNGEON_NEWSLAVE) << "\n";
            gang_manager().lose_businesses(1);
            num_businesses_extortet = gang_manager().GetNumBusinessExtorted();
        }
        // stage 3c: a business pays by its district
        int gained_gold = districts::income(gang_manager().businesses());
        ss << "You gain " << gained_gold << " gold from the " << num_businesses_extortet << " businesses under your control.\n";
        gold().extortion(gained_gold);
        push_message(ss.str(), COLOR_POSITIVE);
    }

    // Stage 2a: a second brothel no longer loses security for too few extorted businesses; the town sells no more
    // brothels, and those you have do not depend on your gangs.

    g_LogFile.info("turn", "Update Slave Market");
    // update slave market
    UpdateMarketSlaves();

    // the guard of the town watched the big tournament, and thieves come to the player
    tournament::week();

    // go through and update all the gang-related data (send them on missions, etc.)
    g_LogFile.info("turn", "Update Gangs");
    gang_manager().UpdateGangs();

    g_LogFile.info("turn", "Update Dungeon");
    dungeon().Update();    // update the people in the dungeon
    // stage 3b: the temporary traits of the week have run their course: unregistered brands may be forgotten
    law::expire_brands();

    g_LogFile.info("turn", "Update Objectives");
    // update objectives or maybe create a new one
    if (get_objective()) objective_manager().UpdateObjective();
    else if (g_Dice.percent(45)) objective_manager().CreateNewObjective();

    g_LogFile.info("turn", "Update Customers");
    // go through and update the population base
    customers().ChangeCustomerBase();

    // TODO Free customers?

    moneylender::casino_week();
    // stage R2: the customers who owe the player pay, or one of them is for the player to deal with
    for (auto& line : debt_book().week_end()) push_message(line, COLOR_NEUTRAL);

    // update the players gold
    g_LogFile.info("turn", "Update Gold");
    const long earned = gold().total_earned();
    const long profit = gold().total_profit();
    gold().week_end();

    // stage 2c: the moneylender pays the savings their interest (or a debtor defaults) and takes the interest on
    // the debt. He comes after the gold of the week is in, so that a player
    // who starts the week with nothing can pay him from what he earned in it.
    g_LogFile.info("turn", "Moneylender");
    moneylender().week_end(earned, profit);
    // what the player could not pay this week becomes a debt to the moneylender
    const long lent = moneylender().cover_shortfall();
    // a debt above his limit makes him act
    moneylender().check_limit();

    // the change of the player's gold over the whole week: with the taxes, the fines and what the gangs brought
    const long totalProfit = gold().ival() - gold_before;
    moneylender().note_change(totalProfit - lent);
    if (totalProfit < 0) {
        push_message("You had an overall deficit of " + std::to_string(-totalProfit) + " gold." +
                     moneylender::runway_text(), COLOR_WARNING);
    } else if (totalProfit > 0) {
        push_message("You made an overall profit of " + std::to_string(totalProfit) + " gold.", COLOR_POSITIVE);
    } else {
        push_message("You are breaking even (made as much money as you spent)", COLOR_EMPHASIS);
    }

    // stage 5d: the districts he won or lost, the rivals he beat
    for (const auto& line : rule::news(rule_before, rule::snapshot())) push_message(line, COLOR_EMPHASIS);
    // stage 5d: the feared districts cost the player with the church and the nobility, and the fear fades a little
    if (const int feared = fear::faction_tenths()) {
        factions().change_tenths(factions::EFaction::CHURCH, feared, "the fear you spread");
        factions().change_tenths(factions::EFaction::NOBILITY, feared, "the fear you spread");
    }
    fear().week_end();
    // stage 3b: the standings fade a little, and the town report of the week
    factions().week_end();
    // stage 3b: the town may come to the player with an event of one of the factions
    town_events().week_end();
    // women may ask for work at a house where the girls are content and live well
    if (town_events().enabled()) applicants().week_end();
    // who wants to talk to the player waits in his house
    audiences().week_end();
    // who joined the player since the taxes
    household().move_in();

    // Process Triggers: this runs the global "next-week" event handler (if there is one).
    // All the weekly processing is done at this point, so scripts see the final state of the week.
    if(script_manager().GetGlobalEventMapping()->HasEvent(events::NEXT_WEEK)) {
        PushEvent(events::NEXT_WEEK);
    }

    // go ahead and handle pregnancies for girls not controlled by player
    UpdateUncontrolledPregnancies();

    // Update the shop. This happens very late in the week update, because then we can guarantee that the
    // player always sees a full shop.
    g_LogFile.info("turn", "Update Shop");
    shop().RestockShop();

    // Without a window manager (headless game, tests), nobody can answer the dialogs of the scripts that ran this
    // week, so they would wait forever. Answer them the way a player clicking through them would.
    // Nobody can go to the office either, so the guests who came are received at once.
    if(!has_window_manager()) {
        scripting::answer_headless_dialogs();
        audiences().receive_all();
        household().move_in();
    }

    // cheat gold
    if (m_IsCheating)    gold().cheat();
    long duration = std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now() - start_time_turn ).count();
    g_LogFile.info("turn", "End Turn. Processing took ", duration, "ms");
}

void cGame::CheckRaid()
{
    cRivalManager& rival_mgr = rivals();
    /*
    *    If the player's bribes can shield him, it only follows that the influence of his rivals can act to stitch
    *    him up: see if there exists a rival with influence. Stage 3b: not when the city hall is the player's ally.
    */
    cRival* rival = law::rival_influence_now() > 0 ? rival_mgr.get_influential_rival() : nullptr;
    /*
    *    stage 2c: the chance is (suspicion - 20) %, scaled down by the bribes (100 gold a week halve it), plus a
    *    quarter of the influence of a rival. The bribes no longer need a share of all bribes in town to work.
    *    stage 3b: the bribe is the captain's, and the guard's standing scales the chance too. A guard that is the
    *    player's ally warns him a week before: the raid comes next week, for sure.
    */
    auto& guard = factions();
    if (guard.raid_warned()) {
        guard.raid_warned(false);
    } else {
        if (!g_Dice.percent(law::raid_chance_now())) return;
        if (guard.tier(factions::EFaction::GUARD) == factions::ETier::ALLY) {
            guard.raid_warned(true);
            push_message("The captain of the guard sends word: his men will raid you next week. You have a week to "
                         "put your house in order: papers for your slaves, nothing in the dungeon that should not be "
                         "there.", COLOR_WARNING);
            return;
        }
    }

    // OK, the raid is on. A raid also calms the guard down, so that they do not come every week.
    std::stringstream ss;
    ss << "The local authorities perform a bust on your operations: ";
    const int suspicion = player().suspicion();
    player().suspicion(-law::RAID_RELIEF);
    // stage 2c: the guard looks for slaves without papers, whatever else they find
    std::stringstream searched;
    const int confiscated = law::search(searched);
    if (const int found = gang_manager().heist().raided()) {
        searched << "\nThey find stolen goods worth " << found << " gold in your cellar, take them away and fine you as much again.";
    }
    // stage 2c: when the guard is really after you and finds slaves without papers or signs of torture, you go to court
    // stage 3b: the evidence is also a testimony of the last weeks, or a free girl's death of the last two months
    const bool court = suspicion > law::COURT_LEVEL && (confiscated > 0 || law::court_evidence());
    if (court) {
        searched << "\nThe captain takes the case to court.";
        PushEvent(events::LAW_COURT);
    }
    /*
    *    if we have a rival influencing things, it might not matter
    *    if the player is squeaky clean
    */
    if (rival && player().disposition() > 0 && g_Dice.percent(rival->m_Influence / 2))
    {
        int fine = (g_Dice % 1000) + 150;
        gold().fines(fine);
        ss << "the guard captain condemns your operation as a hotbed of criminal activity and fines you " << fine << " gold for 'living without due care and attention'.";
        check_druggy_girl(ss);
        // make sure the player knows why the captain is being so blatantly unfair
        ss << "On his way out the captain smiles and says that the " << rival->m_Name << " send their regards.";
        ss << searched.str();
        push_message(ss.str(), COLOR_WARNING);
        return;
    }
    /*
    *    if the player is basically a goody-goody type
    *    he's unlikely to have anything incriminating on
    *    the premises. 20 disposition should see him
    */
    if (!court && confiscated == 0 && g_Dice.percent(player().disposition() * 5))
    {
        ss << "they pronounce your operation to be entirely in accordance with the law.";
        push_message(ss.str(), COLOR_POSITIVE);
        return;
    }
    int nPlayer_Disposition = player().disposition();
    if (nPlayer_Disposition > -10)
    {
        int fine = (g_Dice % 100) + 20;
        gold().fines(fine);
        ss << "they find you in technical violation of some health and safety ordinances, and they fine you " << fine << " gold.";
    }
    else if (nPlayer_Disposition > -30)
    {
        int fine = (g_Dice % 300) + 40;
        gold().fines(fine);
        ss << "they find some minor criminalities and fine you " << fine << " gold.";
    }
    else if (nPlayer_Disposition > -50)
    {
        int fine = (g_Dice % 600) + 100;
        gold().fines(fine);
        ss << "they find evidence of dodgy dealings and fine you " << fine << " gold.";
    }
    else if (nPlayer_Disposition > -70)
    {
        int fine = (g_Dice % 1000) + 150;
        int bribe = (g_Dice % 300) + 100;
        gold().fines(fine + bribe);
        ss << "they find a lot of illegal activities and fine you " << fine << " gold, it also costs you an extra " << bribe << " to pay them off from arresting you.";
    }
    else if (nPlayer_Disposition > -90)
    {
        int fine = (g_Dice % 1500) + 200;
        int bribe = (g_Dice % 600) + 100;
        gold().fines(fine + bribe);
        ss << "they find enough dirt to put you behind bars for life. " << "It costs you " << bribe << " to stay out of prison, plus another " << fine << " in fines on top of that";
    }
    else
    {
        int fine = (g_Dice % 2000) + 400;
        int bribe = (g_Dice % 800) + 150;
        gold().fines(fine + bribe);
        ss << "the captain declares your premises to be a sinkhole of the utmost vice and depravity, and it is only with difficulty that you dissuade him from seizing all your property on the spot. You pay " << fine << " gold in fines, but only after slipping the captain " << bribe << " not to drag you off to prison.";
    }
    /*
    *    check for a drug-using girl they can arrest
    */
    check_druggy_girl(ss);
    // stage 2c: when the guard is really after you, they also arrest a gang on a criminal mission; stage 3b: a guard
    // that is your enemy does it from a lower suspicion on
    const int arrest_level = factions().tier(factions::EFaction::GUARD) == factions::ETier::ENEMY
                             ? factions::ENEMY_GANG_ARREST_LEVEL : law::GANG_ARREST_LEVEL;
    if (suspicion > arrest_level) arrest_gang(ss);
    ss << searched.str();
    push_message(ss.str(), COLOR_WARNING);
}

void cGame::UpdateFactionsWeek()
{
    auto& f = factions();
    const int guard_bribe = f.guard_bribe();
    if (guard_bribe > 0) gold().bribes(guard_bribe);
    f.change(factions::EFaction::GUARD, factions::bribe_points(guard_bribe), "bribes to the captain");
    f.change(factions::EFaction::CITY_HALL, factions::bribe_points(GetBribeRate()), "bribes to the officials");
    f.change(factions::EFaction::GUARD, std::min(factions::CITY_GUARD_MAX_POINTS, arena_watch::guards() * factions::CITY_GUARD_POINTS),
             "girls in the city guard");
    f.change(factions::EFaction::CHURCH, f.church_visit_points(), "your girls at church");
}

void cGame::arrest_gang(std::stringstream& ss)
{
    sGang* caught = nullptr;
    for (auto& gang : gang_manager().GetPlayerGangs()) {
        int mission = gang->m_MissionID;
        if (mission == MISS_EXTORTION || mission == MISS_PETYTHEFT || mission == MISS_GRANDTHEFT ||
            mission == MISS_KIDNAPP || (mission == MISS_HEIST && gang_manager().heist().resting() > 0)) {
            if (!caught || gang->m_Num > caught->m_Num) caught = gang.get();
        }
    }
    if (!caught) return;
    int lost = std::max(1, caught->m_Num / 2);
    ss << "\nThe guard also catches your gang " << caught->name() << " in the act: " << lost
       << (lost == 1 ? " man goes" : " men go") << " to prison for " << prison::GANG_WEEKS << " weeks.";
    prison::arrest_men(*caught, lost);
}

void cGame::HandleTaxes() {
    double taxRate      = settings().get_float(settings::TAXES_RATE);
    double min_tax_rate = settings().get_float(settings::TAXES_MINIMUM);
    double laundry_rate = settings().get_float(settings::TAXES_LAUNDRY);
    taxRate = effective_tax_rate(taxRate, min_tax_rate, m_Influence);
    // check for money laundering and apply tax
    int earnings = gold().total_earned();

    if (earnings <= 0)
    {
        push_message("You didn't earn any money so didn't get taxed.", COLOR_NEUTRAL);
        return;
    }
    /*
    *    money laundering: nice idea - I had no idea it was
    *    in the game.
    *
    *    Probably we should make the player work for this.
    *    invest a little in businesses to launder through.
    */
    int laundry = g_Dice.random(int(earnings * laundry_rate));
    long tax = long((earnings - laundry) * taxRate);
    /*
    *    this should not logically happen unless we
    *    do something very clever with the money laundering
    */
    if (tax <= 0)
    {
        push_message("Thanks to a clever accountant, none of your income turns out to be taxable", COLOR_NEUTRAL);
        return;
    }
    gold().tax(tax);
    std::stringstream ss;
    /*
    *    Let's report the laundering, at least.
    *    Otherwise, it just makes the tax rate wobble a bit
    */
    ss << "You were taxed " << tax << " gold. You managed to launder " << laundry << " through various local businesses.";
    if (should_suggest_bribing_officials(m_Influence))    // no influence yet: hint at bribing
    {
        ss << "\nConsider bribing city officials to get a lower tax rate.";
    }
    push_message(ss.str(), COLOR_NEUTRAL);
}

void cGame::UpdateBribeInfluence()
{
    m_Influence = GetBribeRate();
    auto& rival_list = rivals().GetRivals();
    if (!rival_list.empty())
    {
        long total = m_BribeRate;
        total += TOWN_OFFICIALSWAGES;    // this is the amount the government controls

        for(auto& rival : rival_list)  // get the total for all bribes
        {
            total += rival->m_BribeRate;
        }

        for(auto& rival : rival_list)    // get the total for all bribes
        {
            if (rival->m_BribeRate > 0 && total != 0)
                rival->m_Influence = (int)(((float)rival->m_BribeRate / (float)total)*100.0f);
            else
                rival->m_Influence = 0;
        }

        if (m_BribeRate != 0 && total != 0)
            m_Influence = (int)(((float)m_BribeRate / (float)total)*100.0f);
        else
            m_Influence = 0;
    }
    else
    {
        if (m_BribeRate <= 0)
            m_Influence = 0;
        else
            m_Influence = (int)(((float)m_BribeRate / (float)((float)TOWN_OFFICIALSWAGES + (float)m_BribeRate))*100.0f);
    }
}


void cGame::UpdateRunaways() {
    for(auto it = m_Runaways.begin(); it != m_Runaways.end(); )
    {
        auto rgirl = *it;
        if (rgirl->m_RunAway > 0)
        {
            // stage 3b: a church on your side talks her into coming back
            if (factions::church_returns_runaways(factions().standing(factions::EFaction::CHURCH)) &&
                g_Dice.percent(factions::CHURCH_RETURN_CHANCE))
            {
                it = m_Runaways.erase(it);
                rgirl->m_RunAway = 0;
                dungeon().AddGirl(rgirl, DUNGEON_GIRLRUNAWAY);
                push_message("The priests talked " + rgirl->FullName() + " into coming back to you. She waits in your "
                             "dungeon.", COLOR_POSITIVE);
                continue;
            }
            // there is a chance the authorities will catch her if she is branded a slave
            if (rgirl->is_slave() && g_Dice.percent(5))
            {
                // girl is recaptured and returned to you
                it = m_Runaways.erase(it);
                dungeon().AddGirl(rgirl, DUNGEON_GIRLRUNAWAY);
                push_message("A runnaway slave has been recaptured by the authorities and returned to you.", COLOR_POSITIVE);
                continue;
            }
            rgirl->m_RunAway--;
        }
        else    // add her back to girls available to reacquire
        {
            rgirl->m_NightJob = rgirl->m_DayJob = JOB_RESTING;
            it = m_Runaways.erase(it);
            girl_pool().AddGirl(rgirl);
            continue;
        }

        // regular loop update
        ++it;
    }
}


void cGame::UpdateUncontrolledPregnancies() {
    // girls in the general pool
    girl_pool().UncontrolledPregnancies();

    // girls in prison. They are not part of any building, so nobody else advances their pregnancies.
    std::vector<const sGirl*> dead;
    GetPrison().apply([&](sGirl& girl) {
        cGirls::HandleUncontrolledPregnancy(girl);
        if (girl.is_dead()) dead.push_back(&girl);
    });
    for (auto* girl : dead) {
        GetPrison().TakeGirl(girl);
    }

    // runaways. Same as for prisoners, they are not part of any building.
    std::vector<sGirl*> dead_runaways;
    for (auto& girl : m_Runaways) {
        cGirls::HandleUncontrolledPregnancy(*girl);
        if (girl->is_dead()) dead_runaways.push_back(girl.get());
    }
    for (auto* girl : dead_runaways) {
        RemoveGirlFromRunaways(girl);
    }
}

void cGame::UpdateMarketSlaves()
{
    g_LogFile.debug("game", "Updating slave market");
    int numgirls = g_Dice.bell(settings().get_integer(settings::SLAVE_MARKET_MIN),
                               settings().get_integer(settings::SLAVE_MARKET_MAX));

    // first, we may copy some girls over
    g_LogFile.debug("game", "Removing slaves from market");
    sPercent turnover = settings().get_percent(settings::SLAVE_MARKET_TURNOVER_RATE);
    // stage 5b: a rival may buy a girl who leaves unsold, and sell its weakest slave for her
    std::vector<std::shared_ptr<sGirl>> sold;
    for(int i = 0; i < GetSlaveMarket().num(); ++i) {
        if(g_Dice.percent(turnover)) {
            auto taken = GetSlaveMarket().TakeGirl(i);
            if (!rivals().buy_from_market(taken, sold)) girl_pool().GiveGirl(std::move(taken));
            --i;  // need to decrement the iterator because the market has just lost a girl
        }
    }
    for (auto& girl : sold) GetSlaveMarket().AddGirl(std::move(girl));

    if (numgirls > 20)    numgirls = 20;
    if (numgirls < 1)    numgirls = 1;

    g_LogFile.debug("game", "Filling up slave market again");
    // next, fill up
    for(unsigned i = GetSlaveMarket().num(); i < numgirls; ++i) {

        if (g_Dice.percent(settings().get_percent(settings::SLAVE_MARKET_UNIQUE_CHANCE)))
        {
            auto girl = GetRandomUniqueGirl(true, false, false, false, false);
            if(girl) {
                GetSlaveMarket().AddGirl(girl);
                continue;
            }
            g_LogFile.warning("girl", "Tried to create a unique girl for the market, but could not find one.");
        }

        // we didn't make a unique girl so we need a random one
        // try to generate a new random girl. Don't allow name duplicates
        for(int n = 0; n < 20; ++n) {
            auto girl = CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            // still valid?
            if(girl) {
                GetSlaveMarket().AddGirl(girl);
                break;
            }
        }
    }

    EnsureStarterSlave();
}

void cGame::EnsureStarterSlave() {
    // Martin, 22 December: a game no longer depends on the luck of the first markets
    if (get_weeks_played() >= starter_market::WEEKS) return;
    for (int i = 0; i < GetSlaveMarket().num(); ++i) {
        if (starter_market::suits(*GetSlaveMarket().get_girl(i))) return;
    }
    // about one new slave in 25 suits
    for (int n = 0; n < starter_market::TRIES; ++n) {
        auto girl = CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        if (girl && starter_market::suits(*girl)) {
            GetSlaveMarket().AddGirl(girl);
            return;
        }
    }
    g_LogFile.warning("game", "Found no girl for the slave market that suits a beginner.");
}

namespace starter_market {
    bool suits(sGirl& girl) {
        return g_Game->tariff().slave_buy_price(girl) <= MAX_PRICE && girl.obedience() >= MIN_OBEDIENCE &&
               establishment::grade_of(g_Game->job_manager().get_job(JOB_WHOREBROTHEL)->GetPerformance(girl, true)) >=
               MIN_GRADE;
    }
}

// ---------------------------------------------------------------------------------------------------------------------


void cGame::PushEvent(const scripting::sEventID& event) {
    if(m_EventStack->ActiveScript) {
        m_EventStack->EventStack.push_back(event);
    } else {
        RunNextEvent(event);
    }
}

void cGame::RunNextEvent(const scripting::sEventID& event) {
    m_EventStack->ActiveScript = script_manager().GetGlobalEventMapping()->RunAsync(event, {});
    if(!m_EventStack->ActiveScript)
        return;
    m_EventStack->ActiveScript->SetDoneCallback([this](const scripting::sScriptValue& v){
        // if done, start next script if one is available
        if(!m_EventStack->EventStack.empty()) {
            // handle the next event. It needs to be removed from the queue *before* it is run, because the
            // script might finish right away and immediately continue with the following event.
            auto next = std::move(m_EventStack->EventStack.front());
            m_EventStack->EventStack.pop_front();
            RunNextEvent(next);
        } else {
            // otherwise, we no longer have an active script
            m_EventStack->ActiveScript = nullptr;
        }
    });
}

void cGame::error(std::string message) {
    for(auto& ctx : m_ErrorContextStack) {
        message = ctx + " >> " + message;
    }
    if(m_MessageSink) {
        m_MessageSink->error(message);
    } else if(has_window_manager()) {
        window_manager().PushError(std::move(message));
    } else {
        g_LogFile.error("game", message);
    }
}


void cGame::push_message(std::string text, int color)
{
    if (m_ProcessingWeek && !text.empty()) m_WeekNews.push_back(sNews{text, color});
    if(m_MessageSink) {
        m_MessageSink->message(text, color);
    } else if(m_ProcessingWeek) {
        g_LogFile.info("game", text);
    } else if(has_window_manager()) {
        window_manager().PushMessage(std::move(text), color);
    } else {
        g_LogFile.info("game", text);
    }
}

void cGame::notify(std::string text, int color)
{
    if(m_MessageSink) {
        m_MessageSink->message(text, color);
    } else if(has_window_manager()) {
        window_manager().PushNotice(text, color);
    } else {
        g_LogFile.info("game", text);
    }
}

void cGame::set_message_sink(std::shared_ptr<IMessageSink> sink) {
    m_MessageSink = std::move(sink);
}


cErrorContext cGame::push_error_context(std::string message) {
    m_ErrorContextStack.push_back(std::move(message));
    return cErrorContext(this, [this]() {
        m_ErrorContextStack.pop_back();
    });
}
