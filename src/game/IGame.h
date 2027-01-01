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

#ifndef CRAZYS_WM_MOD_GAME_HPP
#define CRAZYS_WM_MOD_GAME_HPP

#include <cstdint>
#include <memory>
#include <list>
#include <string>
#include <functional>
#include <unordered_set>
#include "Constants.h"
#include <vector>
#include "scripting.h"
#include "interface/constants.h"
#include "IKeyValueStore.h"

#include "traits/fwd.h"

class sGirl;
class cGirls;
class cBuildingManager;
class cGangManager;
class DirPath;

class sStorage;
class cRival;
class cRivalManager;
class cObjectiveManager;
class sObjective;
class cPlayer;
class cDungeon;
class cGold;
class cJobManager;
class cCustomers;
class sCustomer;
class cInventory;
class cBuilding;
class cTariff;
class cShop;
class cGirlPool;
class ICharacter;
class cSkillCapManager;
class cImageLookup;
struct sMoneylender;
struct sDebtBook;
namespace factions { class cFactions; class cTownEvents; }
namespace applicants { class cApplicants; }
namespace league { class cLeague; }
namespace races { class cRaces; }
namespace stable { class cStable; }
namespace kit { class cArmory; }
namespace family { class cFamily; }
namespace household { class cHousehold; }
namespace audience { class cAudiences; }
namespace fear { class cFear; }
namespace town_demand { class cTownDemand; }
namespace prison { class cPrison; }
namespace patrons { class cPatrons; }

namespace tinyxml2
{
    class XMLElement;
}

/*!
 * \brief Receiver for the messages and errors that the game wants to show to the player.
 * \details The default behaviour of `IGame` is to forward everything to the `window_manager()` (if there is one),
 *          but a different sink can be installed via `IGame::set_message_sink`, e.g. in headless unit tests.
 */
class IMessageSink {
public:
    virtual ~IMessageSink() = default;
    virtual void message(const std::string& text, int color) = 0;
    virtual void error(const std::string& text) = 0;
};

class IGame;
class cErrorContext {
public:
    ~cErrorContext();
    cErrorContext(const cErrorContext&) = delete;
    cErrorContext(cErrorContext&& o)  noexcept : m_Game(o.m_Game), m_Unstack(std::move(o.m_Unstack)) {
        o.m_Unstack = {};
    };

    friend class cGame;
private:
    cErrorContext(IGame* g, std::function<void()> unstack) :
            m_Game(g), m_Unstack(std::move(unstack)) {
    }

    IGame* m_Game;
    std::function<void()> m_Unstack;
};

struct Date {
    /// An in-game date
    int year;
    int month;
    int day;
};

/*!
 * \brief Collects all information about a single game.
 * \details This class manages all global objects of a single game. This includes the girls,
 *          buildings, gangs, player, rivals etc.
 */
class IGame {
public:
    IGame();
    // virtual: g_Game is a std::unique_ptr<IGame> that owns a cGame. Without this, deleting it (new game, load,
    // return to main menu) skipped ~cGame and leaked the whole game state (undefined behaviour).
    virtual ~IGame();

    static std::unique_ptr<IGame> CreateGame();

    virtual void NewGame(const std::function<void(std::string)>& callback) = 0 ;
    virtual void LoadGame(const tinyxml2::XMLElement& source, const std::function<void(std::string)>& callback) = 0;
    virtual void SaveGame(tinyxml2::XMLElement& root) = 0;

    virtual void NextWeek() = 0;

    // rivals
    cRivalManager& rivals();
    cRival* random_rival();

    // objectives
    cObjectiveManager& objective_manager();
    sObjective* get_objective();

    // player
    cPlayer& player();

    // dungeon
    cDungeon& dungeon();

    // gangs
    cGangManager& gang_manager();

    // storage
    sStorage& storage();

    // gold
    cGold& gold();

    // image mgr
    cImageLookup& image_lookup() {
        return *m_ImageLookup;
    }

    // traits
    ITraitsManager& traits();
    std::unique_ptr<ITraitsCollection> create_traits_collection();

    // skills
    int get_skill_cap(SKILLS target, const ICharacter& character) const;

    // tariffs
    cTariff& tariff();
    /// Stage 2c: the player's loan from the moneylender. The savings he keeps are the bank money below.
    sMoneylender& moneylender();
    /// Stage R2: the customers who owe the player.
    sDebtBook& debt_book();
    /// Stage 3b: the guard, the city hall, the nobility and the church, and how they stand to the player.
    factions::cFactions& factions();
    /// Stage 5d: the fear of the player in each district.
    fear::cFear& fear();

    /// What the town has bought of each kind of goods this week, and what it still pays.
    town_demand::cTownDemand& town_demand();
    /// What the town prison knows about its prisoners (the girls themselves: GetPrison).
    prison::cPrison& prison();
    /// Stage 3b: the noble patrons of the player's girls.
    patrons::cPatrons& patrons();
    /// Stage 3b: the events of the factions at the end of a week.
    factions::cTownEvents& town_events();
    /// The women who ask for work at a house with a good name.
    applicants::cApplicants& applicants();
    /// The league of the arena: its women, their fights and the big tournament.
    league::cLeague& league();
    /// The chariot races of the arena, by day what the league is at night (Races.h).
    races::cRaces& races();
    /// The horses and the chariots of the player's racers (Stable.h).
    stable::cStable& stable();
    /// The store of the arena: the kit of its fighters and what the player wants for all of them.
    kit::cArmory& armory();
    /// The player's household: the onboarding, the positions of the house and his own lessons.
    household::cHousehold& household();
    /// The player's evenings, his favourite and his wife.
    family::cFamily& family();
    /// The guests who wait in the player's house to talk to him.
    audience::cAudiences& audiences();

    // settings
    IKeyValueStore& settings();

    // messages
    /// A message for the player. While a week is processed, it goes to the news of the week in the week summary instead
    /// of a window of its own, so that only the messages with something to decide open one.
    virtual void push_message(std::string text, int color) = 0;
    struct sNews {
        std::string text;
        int color = 0;
    };
    /// The messages of the last week, in the order they came.
    const std::vector<sNews>& week_news() const { return m_WeekNews; }
    /// Short feedback that needs no answer, such as "not enough gold". The interface shows it as a toast that goes
    /// away by itself instead of a message box that has to be closed. The first line is the title.
    virtual void notify(std::string text, int color) = 0;
    virtual void error(std::string message) = 0;
    virtual cErrorContext push_error_context(std::string text) = 0;

    /// Replaces the receiver of `push_message` and `error`. Passing `nullptr` restores the default behaviour:
    /// forward to the window manager if the interface is initialized, otherwise write to the log file.
    virtual void set_message_sink(std::shared_ptr<IMessageSink> sink) = 0;


    // customers
    cCustomers& customers();
    int GetNumCustomers() const;
    sCustomer GetCustomer(cBuilding& brothel); // Creates a new customer.

    // girls
    cGirls& girl_pool();
    std::shared_ptr<sGirl> FindGirlByID(std::uint64_t id);
    std::shared_ptr<sGirl> GetRandomUniqueGirl(bool slave = false, bool catacomb = false, bool arena = false,
                                         bool daughter = false, bool isdaughter = false);
    std::shared_ptr<sGirl> CreateRandomGirl(SpawnReason reason, int age=-1);

    // inventory
    cInventory& inventory_manager();

    // shop
    cShop& shop();

    // building management and shortcuts
    cBuildingManager& buildings();
    /// returns true if the player owns a building of the given type.
    bool has_building(BuildingType type) const;

    cJobManager& job_manager();

    scripting::IScriptManager& script_manager();
    virtual void PushEvent(const scripting::sEventID& event) = 0;

    // time keeping
    const Date& date() const;
    unsigned int get_weeks_played() const;
    /// The date moves on by a week (the end of `NextWeek`; tests use it to let weeks pass without the rest of it).
    void advance_date();

    // prison
    cGirlPool& GetPrison()                { return *m_Prison; }

    // runaways
    const std::list<std::shared_ptr<sGirl>>& GetRunaways() const { return m_Runaways; }
    void AddGirlToRunaways(std::shared_ptr<sGirl> girl);
    void RemoveGirlFromRunaways(sGirl* girl);
    int  GetNumRunaways()                        { return m_Runaways.size(); }

    void check_druggy_girl(std::stringstream& ss);
    sGirl* GetDrugPossessor();

    /// The name of the file this game is saved to, without ".gam"; empty for a game of an older version, which is
    /// saved under the name of its first building.
    const std::string& save_name() const { return m_SaveName; }
    void save_name(std::string name)   { m_SaveName = std::move(name); }

    // global stuff
    int GetBribeRate() const           { return m_BribeRate; }
    void SetBribeRate(int rate)        { m_BribeRate = rate; }
    int  GetInfluence()    const           { return m_Influence; }

    void WithdrawFromBank(long amount);
    void DepositInBank(long amount);
    long GetBankMoney() const           { return m_Bank; }

    void UpgradeSupplySheds()            { m_SupplyShedLevel++; }
    int  GetSupplyShedLevel()            { return m_SupplyShedLevel; }
    int MaxSupplies()                   { return m_SupplyShedLevel * 700; }

    cGirlPool& GetSlaveMarket() { return *m_MarketGirls; }

    // other data
    int GetTalkCount() const { return m_TalkCount; }
    void AddTalkCount(int value) { m_TalkCount += value; }
    /// While NextWeek runs.
    bool processing_week() const { return m_ProcessingWeek; }

    bool CanWalkAround() const;
    void DoWalkAround();

    /// The donation to the temple (stage 2a), which replaces the charity of the community centre: once a week, 50, 200
    /// or 500 gold. The first 200 gold buy a point of disposition for 25 gold each, the rest for 50; each full 200 gold
    /// lowers the suspicion by 1. The player's disposition damps these like every change (half of it at 0).
    bool CanDonateToTemple() const;
    /// Pays and returns the disposition gained; 0 and nothing paid if she already gave this week or lacks the gold.
    int DonateToTemple(int amount);
    static int temple_disposition(int amount);

    bool allow_cheats() const;
    void enable_cheating();

    // Global actions
    void TalkToGirl(sGirl& target);
    /// For the scripts: the player changed their mind before anything happened, so the talk costs nothing.
    void CancelInteraction() { m_InteractionCancelled = true; }
private:
    // managers
    std::unique_ptr<cRivalManager> m_Rivals;
    std::unique_ptr<cObjectiveManager> m_ObjectiveManager;
    std::unique_ptr<cPlayer> m_Player;
    // TODO can we treat the dungeon as a normal building?
    std::unique_ptr<cDungeon> m_Dungeon;
    std::unique_ptr<cGold> m_Gold;
    std::unique_ptr<cGangManager> m_Gangs;
    std::unique_ptr<cJobManager> m_JobManager;
    std::unique_ptr<sStorage> m_Storage;
    std::unique_ptr<cBuildingManager> m_Buildings;
    std::unique_ptr<cCustomers> m_Customers;
    std::unique_ptr<cInventory> m_InvManager;
    std::unique_ptr<cGirls> m_Girls;
    std::unique_ptr<ITraitsManager> m_Traits;
    std::unique_ptr<cTariff> m_Tariff;
    std::unique_ptr<cShop> m_Shop;
    std::unique_ptr<IKeyValueStore> m_GameSettings;
    std::unique_ptr<scripting::IScriptManager> m_ScriptManager;
    // TODO should this be here or in the interface code?
    std::unique_ptr<cImageLookup> m_ImageLookup;

    // slave market stuff
    std::unique_ptr<cGirlPool> m_MarketGirls;

    std::unique_ptr<cGirlPool> m_Prison;

protected:
    std::unique_ptr<cSkillCapManager> m_SkillCaps;
    std::unique_ptr<sMoneylender> m_Moneylender;
    std::unique_ptr<sDebtBook> m_DebtBook;
    std::unique_ptr<factions::cFactions> m_Factions;
    std::unique_ptr<fear::cFear> m_Fear;
    std::unique_ptr<town_demand::cTownDemand> m_TownDemand;
    std::unique_ptr<prison::cPrison> m_PrisonState;
    std::unique_ptr<patrons::cPatrons> m_Patrons;
    std::unique_ptr<factions::cTownEvents> m_TownEvents;
    std::unique_ptr<applicants::cApplicants> m_Applicants;
    std::unique_ptr<league::cLeague> m_League;
    std::unique_ptr<races::cRaces> m_Races;
    std::unique_ptr<stable::cStable> m_Stable;
    std::unique_ptr<kit::cArmory> m_Armory;
    std::unique_ptr<household::cHousehold> m_Household;
    std::unique_ptr<family::cFamily> m_Family;
    std::unique_ptr<audience::cAudiences> m_Audiences;

    Date m_Date = {1209, 1, 1};

    bool m_IsCheating = false;
    bool m_ProcessingWeek = false;
    std::vector<sNews> m_WeekNews;
    std::string m_SaveName;

    int m_BribeRate       = 0;            // the amount of money spent bribing officials per week
    int m_Influence       = 0;            // based on the bribe rate this is the percentage of influence you have
    int m_Bank            = 0;            // how much is stored in the bank

    int m_SupplyShedLevel = 1;            // the level of the supply sheds. the higher the level, the more alcohol and antipreg potions can hold

    std::list<std::shared_ptr<sGirl>> m_Runaways;

    int m_TalkCount = 0;
    bool m_InteractionCancelled = false;
    bool m_WalkAround = false;
    bool m_TempleDonated = false;
};

// the global game instance.
extern std::unique_ptr<IGame> g_Game;

#endif //CRAZYS_WM_MOD_GAME_HPP
