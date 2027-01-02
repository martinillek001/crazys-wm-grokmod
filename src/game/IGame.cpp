#include "IGame.h"
#include "cRival.h"
#include <algorithm>
#include "character/cPlayer.h"
#include "buildings/cDungeon.h"
#include "cGold.h"
#include "cGangManager.hpp"
#include "jobs/cJobManager.h"
#include "cObjectiveManager.hpp"
#include "buildings/cBuilding.h"
#include "sStorage.h"
#include "character/cCustomers.h"
#include "buildings/cBuildingManager.h"
#include "cInventory.h"
#include "traits/ITraitsManager.h"
#include "traits/ITraitsCollection.h"
#include "utils/FileList.h"
#include "cTariff.h"
#include "cShop.h"
#include "cGameSettings.h"
#include "scripting/IScriptManager.h"
#include "events.h"
#include "xml/util.h"
#include "character/cGirlPool.h"
#include <sstream>
#include "character/cSkillCap.h"
#include "images/cImageLookup.h"
#include "sConfig.h"
#include "Moneylender.h"
#include "CustomerDebts.h"
#include "Factions.h"
#include "Fear.h"
#include "TownDemand.h"
#include "Patrons.h"
#include "Prison.h"
#include "TownEvents.h"
#include "Applicants.h"
#include "League.h"
#include "Races.h"
#include "Stable.h"
#include "ArenaKit.h"
#include "Audience.h"
#include "Family.h"
#include "Household.h"

extern cConfig cfg;

cRivalManager& IGame::rivals()
{
    return *m_Rivals;
}

cRival* IGame::random_rival()
{
    return m_Rivals->GetRandomRival();
}

IGame::IGame() :
    m_Rivals(new cRivalManager()),
    m_ObjectiveManager(new cObjectiveManager()),
    m_Player(nullptr ),
    m_Dungeon(new cDungeon()),
    m_Gold(new cGold()),
    m_Gangs(new cGangManager()),
    m_JobManager(new cJobManager()),
    m_Storage(new sStorage),
    m_Buildings(new cBuildingManager()),
    m_Customers(new cCustomers()),
    m_InvManager(new cInventory()),
    m_Girls(new cGirls()),
    m_Traits( ITraitsManager::createTraitsManager() ),
    m_Tariff( new cTariff() ),      // was never created: every tariff() call dereferenced a null pointer
    m_Shop( new cShop(NUM_SHOPITEMS) ),
    m_GameSettings(new cGameSettings()),
    m_ScriptManager( scripting::IScriptManager::createScriptManager() ),
    m_ImageLookup( std::make_unique<cImageLookup>(cfg.defaultimageloc(), DirPath() << "Resources" << "Data" << "ImageTypes.xml") ),
    m_MarketGirls( new cGirlPool() ),
    m_Prison( new cGirlPool() ),
    m_SkillCaps( std::make_unique<cSkillCapManager>() ),
    m_Moneylender( std::make_unique<sMoneylender>() ),
    m_DebtBook( std::make_unique<sDebtBook>() ),
    m_Factions( std::make_unique<factions::cFactions>() ),
    m_Fear( std::make_unique<fear::cFear>() ),
    m_TownDemand( std::make_unique<town_demand::cTownDemand>() ),
    m_PrisonState( std::make_unique<prison::cPrison>() ),
    m_Patrons( std::make_unique<patrons::cPatrons>() ),
    m_TownEvents( std::make_unique<factions::cTownEvents>() ),
    m_Applicants( std::make_unique<applicants::cApplicants>() ),
    m_League( std::make_unique<league::cLeague>() ),
    m_Races( std::make_unique<races::cRaces>() ),
    m_Stable( std::make_unique<stable::cStable>() ),
    m_Armory( std::make_unique<kit::cArmory>() ),
    m_Household( std::make_unique<household::cHousehold>() ),
    m_Family( std::make_unique<family::cFamily>() ),
    m_Audiences( std::make_unique<audience::cAudiences>() )
{
    m_Player = std::make_unique<cPlayer>( create_traits_collection() );
    m_ImageLookup->load_file_name_matchers(DirPath() << "Resources" << "Data" << "ImageFiles.xml");
    m_ImageLookup->load_transition_costs(DirPath() << "Resources" << "Data" << "ImageTransitions.xml");
}

ITraitsManager& IGame::traits()
{
    return *m_Traits;
}

cObjectiveManager& IGame::objective_manager()
{
    return *m_ObjectiveManager;
}

sObjective * IGame::get_objective()
{
    return objective_manager().GetObjective();
}

cPlayer& IGame::player()
{
    return *m_Player;
}

cDungeon& IGame::dungeon()
{
    return *m_Dungeon;
}

// ----- Bank & money
void IGame::WithdrawFromBank(long amount)
{
    if (m_Bank - amount >= 0)
        m_Bank -= amount;
}

void IGame::DepositInBank(long amount)
{
    if (amount > 0)
        m_Bank += amount;
}

// ----- Runaways
void IGame::RemoveGirlFromRunaways(sGirl* girl)
{
    m_Runaways.remove_if([&](auto& ptr){ return ptr.get() == girl; });
}

void IGame::AddGirlToRunaways(std::shared_ptr<sGirl> girl)
{
    girl->m_DayJob = girl->m_NightJob = JOB_RUNAWAY;
    m_Runaways.push_back(std::move(girl));
}

cGold& IGame::gold()
{
    return *m_Gold;
}

const Date& IGame::date() const
{
    return m_Date;
}

void IGame::advance_date() {
    m_Date.day += 7;
    if (m_Date.day > 30)
    {
        m_Date.day -= 30;
        m_Date.month++;
        if (m_Date.month > 12)
        {
            m_Date.month = 1;
            m_Date.year++;
        }
    }
}

unsigned IGame::get_weeks_played() const {
    const auto date = this->date();
    const unsigned months = (date.year - 1209) * 12 + (date.month - 1);
    const unsigned week = (months * 30 + (date.day - 1)) / 7;
    return week;
}

cGangManager& IGame::gang_manager()
{
    return *m_Gangs;
}

cJobManager& IGame::job_manager()
{
    return *m_JobManager;
}

sStorage& IGame::storage()
{
    return *m_Storage;
}

IGame::~IGame() = default;


// ----- Drugs & addiction
void IGame::check_druggy_girl(std::stringstream& ss)
{
    if (!g_Dice.percent(prison::DRUG_SEARCH)) return;
    sGirl* girl = GetDrugPossessor();
    if (girl == nullptr) return;
    ss << " They also bust a girl named " << girl->FullName() << " for possession of drugs, take the drugs away and "
          "send her to prison for " << prison::PLAYER_WEEKS << " weeks.";
    prison::arrest_for_drugs(*girl);
}

sGirl* IGame::GetDrugPossessor()
{
    return prison::drug_possessor();
}

cBuildingManager& IGame::buildings()
{
    return *m_Buildings;
}

bool IGame::has_building(BuildingType type) const
{
    return m_Buildings->has_building(type);
}

cCustomers& IGame::customers()
{
    return *m_Customers;
}

int IGame::GetNumCustomers() const
{
    return m_Customers->GetNumCustomers();
}

sCustomer IGame::GetCustomer(cBuilding& brothel)
{
    return m_Customers->GetCustomer(brothel);
}

cInventory& IGame::inventory_manager()
{
    return *m_InvManager;
}

cGirls& IGame::girl_pool()
{
    return *m_Girls;
}

cTariff& IGame::tariff()
{
    return *m_Tariff;
}

sMoneylender& IGame::moneylender()
{
    return *m_Moneylender;
}

sDebtBook& IGame::debt_book()
{
    return *m_DebtBook;
}

patrons::cPatrons& IGame::patrons()
{
    return *m_Patrons;
}

factions::cFactions& IGame::factions()
{
    return *m_Factions;
}

town_demand::cTownDemand& IGame::town_demand()
{
    return *m_TownDemand;
}

fear::cFear& IGame::fear()
{
    return *m_Fear;
}

prison::cPrison& IGame::prison()
{
    return *m_PrisonState;
}

factions::cTownEvents& IGame::town_events()
{
    return *m_TownEvents;
}

league::cLeague& IGame::league()
{
    return *m_League;
}

stable::cStable& IGame::stable()
{
    return *m_Stable;
}

races::cRaces& IGame::races()
{
    return *m_Races;
}

kit::cArmory& IGame::armory()
{
    return *m_Armory;
}

applicants::cApplicants& IGame::applicants()
{
    return *m_Applicants;
}

family::cFamily& IGame::family()
{
    return *m_Family;
}

household::cHousehold& IGame::household()
{
    return *m_Household;
}

audience::cAudiences& IGame::audiences()
{
    return *m_Audiences;
}

int IGame::get_skill_cap(SKILLS target, const ICharacter& character) const {
    return m_SkillCaps->get_cap(target, character);
}

bool IGame::allow_cheats() const
{
    return m_IsCheating;
}

void IGame::enable_cheating()
{
    gold().cheat();
    inventory_manager().GivePlayerAllItems();
    // stage 3c: every free business of every district
    for (auto district : districts::ALL) gang_manager().add_businesses(district, districts::free_businesses(district));
    m_IsCheating = true;
}

cShop &IGame::shop() {
    return *m_Shop;
}

scripting::IScriptManager &IGame::script_manager() {
    return *m_ScriptManager;
}

namespace {
    constexpr STATS TALK_STATS[] = {STAT_OBEDIENCE, STAT_HAPPINESS, STAT_PCLOVE, STAT_PCFEAR, STAT_LUST, STAT_HEALTH,
                                    STAT_TIREDNESS};

    std::vector<int> talk_stats(const sGirl& girl) {
        std::vector<int> values;
        for (STATS stat : TALK_STATS) values.push_back(girl.get_stat(stat));
        return values;
    }

    /// "Obedience +3, Happiness -2"; empty if nothing changed.
    std::string talk_changes(const std::vector<int>& before, const std::vector<int>& after) {
        static const char* const NAMES[] = {"Obedience", "Happiness", "Love", "Fear", "Lust", "Health", "Tiredness"};
        std::string text;
        for (std::size_t i = 0; i < before.size(); ++i) {
            const int change = after[i] - before[i];
            if (change == 0) continue;
            text += (text.empty() ? "" : ", ") + std::string(NAMES[i]) + (change > 0 ? " +" : " ") +
                    std::to_string(change);
        }
        return text;
    }
}

void IGame::TalkToGirl(sGirl &target) {
    if (m_TalkCount <= 0) return;    // if we have no talks left, we can go home

    /*
    *    is she dead? that would make life simpler.
    *
    *    (actually, I'd like to be able to view her stats in read-only mode
    *    after she dies, just so I can do a post-mortem. But for now...)
    */
    if (target.is_dead())
    {
        push_message("Though you have many skills, speaking to the dead is not one of them.", 1);
        return;
    }

    // paid before she speaks: a lesson she may get in this talk costs another one
    const bool paid = !allow_cheats();
    if (paid) m_TalkCount--;
    m_InteractionCancelled = false;

    // when the talk is over, the player sees what it changed
    std::weak_ptr<sGirl> talked_to = target.weak_from_this();
    const auto before = talk_stats(target);
    auto talk = target.TriggerEvent(target.m_Building != nullptr ? events::GIRL_INTERACT_BROTHEL
                                                                 : events::GIRL_INTERACT_DUNGEON);
    talk->SetDoneCallback([this, paid, talked_to, before](const scripting::sScriptValue&) {
        auto girl = talked_to.lock();
        if (!g_Game || !girl || girl->is_dead()) return;
        const std::string changes = talk_changes(before, talk_stats(*girl));
        if (m_InteractionCancelled && changes.empty()) {
            if (paid) m_TalkCount++;
            return;
        }
        g_Game->notify(girl->FullName() + "\n" + (changes.empty() ? "The talk changed nothing." : changes),
                       COLOR_NEUTRAL);
    });
}

IKeyValueStore& IGame::settings()
{
    return *m_GameSettings;
}

std::unique_ptr<ITraitsCollection> IGame::create_traits_collection() {
    return m_Traits->create_collection();
}

bool IGame::CanWalkAround() const {
    return !m_WalkAround || allow_cheats();
}

void IGame::DoWalkAround() {
    m_WalkAround = true;
}

int IGame::temple_disposition(int amount) {
    if (amount <= 0) return 0;
    int cheap = std::min(amount, 200);
    return cheap / 25 + (amount - cheap) / 50;
}

bool IGame::CanDonateToTemple() const {
    return !m_TempleDonated;
}

int IGame::DonateToTemple(int amount) {
    if (m_TempleDonated || amount <= 0) return 0;
    if (!gold().item_cost(amount)) return 0;
    m_TempleDonated = true;
    int gained = temple_disposition(amount);
    player().disposition(gained);
    if (amount >= 200) player().suspicion(-(amount / 200));
    // stage 3b: the church remembers who gives
    factions().change(factions::EFaction::CHURCH, factions::donation_points(amount), "donations to the temple");
    return gained;
}

std::shared_ptr<sGirl> IGame::CreateRandomGirl(SpawnReason reason, int age) {
    return girl_pool().CreateRandomGirl(reason, age);
}

std::shared_ptr<sGirl>
IGame::GetRandomUniqueGirl(bool slave, bool catacomb, bool arena, bool daughter, bool isdaughter) {
    return girl_pool().GetUniqueGirl(slave, catacomb, arena, daughter, isdaughter);
}

std::shared_ptr<sGirl> IGame::FindGirlByID(std::uint64_t id) {
    for(auto& bld : buildings().buildings()) {
        auto found = bld->girls().find_by_id(id);
        if(found)
            return found->shared_from_this();
    }

    for(auto& girl : dungeon().girls()) {
        if(girl.m_Girl->GetID() == id) {
            return girl.m_Girl;
        }
    }

    for(auto& girl : m_Runaways) {
        if(girl->GetID() == id) {
            return girl;
        }
    }

    auto found = m_Prison->find_by_id(id);
    if(found) return found->shared_from_this();

    return {};
}


cErrorContext::~cErrorContext() {
    if(m_Unstack) {
        if(std::uncaught_exceptions() > 0) {
            m_Game->error("");
        }
        m_Unstack();
    }
}
