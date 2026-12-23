#pragma once

#include "cGangs.h"
#include "Districts.h"
#include "Heist.h"

/*
 * manages all the player gangs
 */
class cGangManager {

    public:
        cGangManager();
        ~cGangManager();

        void AddNewGang(bool boosted = false);    // Adds a new randomly generated gang to the recruitable list
        void HireGang(int gangID);    // hired a recruitable gang, so add it to your gangs
        void FireGang(int gangID);    // fired a gang, so send it back to recruitables (or just delete if full up)
        void AddGang(std::unique_ptr<sGang> newGang);

        // removed a controlled gang completely from service
        void RemoveGang(sGang* gang);
        // sends a gang on a mission
        sGang* GetGang(int gangID);                                            // gets a gang
        // gets a recruitable gang
        sGang* GetGangOnMission(int missID);                                // gets a gang on the current mission
        sGang* GetRandomGangOnMission(int missID);                        // gets a random gang on the current mission
        sGang* GetGangNotFull(int roomfor = 0, bool recruiting = true);        // gets a gang with room to spare
        sGang* GetGangRecruitingNotFull(int roomfor = 0);                    // gets a gang recruiting with room to spare
        void UpdateGangs();

        int GetMaxNumGangs();
        int GetNumGangs();
        int GetNumHireableGangs();

        sGang GetTempGang(int mod);                                            // creates a new gang with stat/skill mod

        tinyxml2::XMLElement& SaveGangsXML(tinyxml2::XMLElement& pRoot);
        bool LoadGangsXML(const tinyxml2::XMLElement* pGangManager);

        /// All the businesses that the player's gangs hold.
        int GetNumBusinessExtorted() const    { return districts::total(m_Businesses); }
        /// Stage 3c: the businesses by district.
        const districts::Counts& businesses() const { return m_Businesses; }
        int businesses(districts::EDistrict district) const { return districts::at(m_Businesses, district); }
        districts::Counts& businesses() { return m_Businesses; }
        /// Adds (or with a negative `n` removes) businesses in the district; never below 0.
        void add_businesses(districts::EDistrict district, int n);
        /// Loses up to `n` businesses, each in a district picked by how many the player has there. Returns how many.
        int lose_businesses(int n);
        void set_businesses(const districts::Counts& counts) { m_Businesses = counts; }
        /// Stage 3c: the district that the gangs on Acquire territory extort in.
        districts::EDistrict extortion_target() const { return m_ExtortionTarget; }
        void extortion_target(districts::EDistrict district) { m_ExtortionTarget = district; }

        /// The heist that the gangs on MISS_HEIST plan together.
        heist::cPlan& heist()               { return m_Heist; }
        const heist::cPlan& heist() const   { return m_Heist; }

        int GetNets() const {return m_NumNets;}
        int GetNetRestock() const {return m_KeepNetsStocked;}
        void KeepNetStocked(int stocked){m_KeepNetsStocked = stocked;}
        int  BuyNets(int amount, bool autobuy);

        int GetHealingPotions() const {return m_NumHealingPotions;}
        void KeepHealStocked(int stocked){m_KeepHealStocked = stocked;}
        int  GetHealingRestock() const {return m_KeepHealStocked;}
        int  BuyHealingPotions(int amount, bool autobuy);

        // actions of the gang management screen
        /// The price of upgrading the weapons of `gang` by one level, or 0 if they are already at the maximum level.
        static int WeaponUpgradeCost(const sGang& gang);
        /// Upgrades the weapons of `gang` by one level if they are below the maximum level and the player can pay for
        /// it. Returns whether they were upgraded; the player is only charged if they were.
        bool UpgradeWeapons(sGang& gang);
        /// Sends `gang` on the mission `mission_id`. If the gang was recruiting automatically, that is turned off.
        void SetMission(sGang& gang, int mission_id);
        /// Stage 5c: sends the gang for a girl of the rival on the lot (MISS_CAPTURE_RIVAL_GIRL).
        void SendForGirl(sGang& gang, const std::string& lot, std::uint64_t girl_id, const std::string& name);
        /// The total weekly cost of the missions of all of the player's gangs.
        int WeeklyMissionCost();
        /// Sets how the loot of the gangs is shared: `girls` percent girls, `items` percent items and the rest beasts.
        /// Both values are clamped so that the shares are between 0 and 100 and add up to 100.
        void SetLootShares(int girls, int items);
        /// Hires the hireable gangs at `indices` (positions in the list of hireable gangs before any of them is hired).
        /// Stops once the player has the maximum number of gangs. Returns the number of hired gangs.
        int HireGangs(std::vector<int> indices);

        bool losegang(const sGang& gang);
        void check_gang_recruit(sGang& gang);
        void GangStartOfShift();
        void RestockNetsAndPots();

        int chance_to_catch(const sGirl& girl);

        std::vector<sGang*> gangs_on_mission(int mission_id);
        std::vector<sGang*> gangs_watching_girls();

        int Gang_Gets_Girls() const    { return m_Gang_Gets_Girls; }
        int Gang_Gets_Items() const    { return m_Gang_Gets_Items; }
        int Gang_Gets_Beast() const    { return m_Gang_Gets_Beast; }
        int Gang_Gets_Girls(int g)    { return m_Gang_Gets_Girls = g; }
        int Gang_Gets_Items(int g)    { return m_Gang_Gets_Items = g; }
        int Gang_Gets_Beast(int g)    { return m_Gang_Gets_Beast = g; }


        std::vector<std::unique_ptr<sGang>>& GetPlayerGangs() { return m_PlayersGangs; }
        std::vector<std::unique_ptr<sGang>>& GetHireableGangs() { return m_HireableGangs; }

    private:
        districts::Counts m_Businesses{};   ///< stage 3c: the businesses under your control, by district
        districts::EDistrict m_ExtortionTarget = districts::DEFAULT_TARGET;

        heist::cPlan m_Heist;

        int m_Gang_Gets_Girls;
        int m_Gang_Gets_Items;
        int m_Gang_Gets_Beast;

        int m_MaxNumGangs;
        std::vector<std::string> m_GangNames;
        std::vector<std::unique_ptr<sGang>> m_PlayersGangs;
        std::vector<std::unique_ptr<sGang>> m_HireableGangs;
        std::vector<std::unique_ptr<IGangMission>> m_Missions;

        // gang armory
        int m_KeepHealStocked = 0;
        int m_NumHealingPotions = 0;
        int m_KeepNetsStocked = 0;
        int m_NumNets = 0;

};
