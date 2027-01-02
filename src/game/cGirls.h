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
#pragma once

#ifndef __CGIRL_H
#define __CGIRL_H

#include <map>
#include <list>
#include <set>
#include <iostream>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include <functional>
#include <utils/DirPath.h>
#include "character/ICharacter.h"

#include "Constants.h"
#include "cEvents.h"
#include "cRandomGirl.h"
#include "cRng.h"
class cGirlPool;

extern cRng g_Dice;

// Prototypes
class   cBuilding;
struct  sInventoryItem;
struct  sBrothel;
class   cPlayer;
struct  sCustomer;
struct  sGang;
class   sChild;
class   sGirl;
class   TraitSpec;
class   CGraphics;

// Keeps track of all the available (not used by player) girls in the game.
class cGirls
{
public:
    cGirls();
    ~cGirls();

    /// How many girls of a file came into the game, and how many were left out as they have the name of a famous fighter or racer.
    struct sRead { int added = 0, left_out = 0; };
    /// The error handler gets "ERROR: ..." for a girl who can not be read and "NOTICE: ..." for one who is left out.
    sRead LoadGirlsXML(const std::string& file_path, const std::string& base_path,
                      const std::function<void(const std::string&)>& error_handler);
    /*
    *    SaveGirls doesn't seem to be the inverse of LoadGirls
    *    but rather writes girl data to the save file
    */
    tinyxml2::XMLElement& SaveGirlsXML(tinyxml2::XMLElement& elRoot);    // Saves the girls to a file
    bool LoadGirlsXML(const tinyxml2::XMLElement* pGirls);

    void AddGirl(std::shared_ptr<sGirl> girl);               // adds a girl to the list
    std::shared_ptr<sGirl> TakeGirl(const sGirl* girl);      // Removes a girl from the global pool, returns the shared ptr to be put somewhere else
    /// releases a girl back to the rooster: if the girl is unique, it will become available again, if it was procedual it will be
    /// deleted
    void GiveGirl(std::shared_ptr<sGirl> girl);

    sGirl* GetGirl(int girl);    // gets the girl by count

    // If first == true, then this is the first for the night and we get full XP, otherwise XP is reduced.
    static void GirlFucks(sGirl* girl, bool Day0Night1, sCustomer* customer, bool group, std::string& message, SKILLS &SexType, bool first);    // does the logic for fucking
    /// What her skill in the act, her fame, her service and her charm add to the happiness of a customer (a part
    /// of GirlFucks; the rivals' girls please their customers by it too, see rival_girls::work_week).
    static int service_happiness(const sGirl& girl, SKILLS act);
    /// The fame a customer who leaves this happy brings her (0 to 3).
    static int fame_from_customer(int happiness);
    /// What a customer teaches her (the end of GirlFucks): the skill of the act, or many skills a little with a
    /// group, some service, and experience. The first customer of a shift teaches her more. Points above the cap of a
    /// skill turn into experience (ICharacter::upd_skill).
    static void customer_teaches(sGirl& girl, SKILLS act, bool first);

    // MYR: More functions for attack/defense/agility-style combat.
    static bool GirlInjured(sGirl& girl, unsigned int unModifier, std::function<void(std::string)> handler = {});

    static void LevelUp(sGirl& girl);    // advances a girls level
    static void LevelUpStats(sGirl& girl); // Functionalized stat increase for LevelUp
    static void LevelUpTraits(sGirl& girl);
    static int GetRequiredXP(const sGirl& girl);

    /// Changes to the girl's stats when you enslave her
    static void SetSlaveStats(sGirl& girl);

    static void EndDayGirls(cBuilding& brothel, sGirl& girl);
    /// The end of her week wherever she lives (the building of the older call was never used): the customers she
    /// has served so far make her known, her mana and milk come back, and a skill near its cap may slip.
    static void EndDayGirls(sGirl& girl);

    // updates what she enjoys
    static void UpdateEnjoymentMod(sGirl& girl, int whatSheEnjoys, int amount);                            // `J` added for traits
    // `J` added for traits


    static double GetAverageOfAllSkills(const sGirl& girl);    // `J` added
    static double GetAverageOfSexSkills(const sGirl& girl);    // `J` added
    /// How much her looks count, with a bit of charm: for jobs where she is mainly looked at (stripping). 0-200.
    static int VisualAppeal(const sGirl& girl);
    /// How much her charm counts, with a bit of looks: for jobs where she talks to people (bar, hall). 0-200.
    static int SocialAppeal(const sGirl& girl);
    /// Job performance from her level: 3 a level up to level 10 (at most 30).
    static constexpr int MAX_LEVEL_PERFORMANCE_LEVEL = 10;
    static int level_performance_bonus(int level);
    /// Whore customers in one shift: the smaller of how many want her (looks, charm, fame) and how many her body can take
    /// (constitution).
    static int customers_per_shift(int beauty, int charisma, int fame, int constitution);
    /// Customer happiness from her refinement: rich clients value manners, poor ones dislike a girl who is too refined.
    /// `customer_class` is 1 rich, 2 middle, 3 poor.
    static int refinement_happiness_mod(int refinement, int customer_class);
    /// Extra pay a rich client adds for a refined girl.
    static int refinement_price_bonus(int price, int refinement, int customer_class, double max_share = 0.25);
    static double GetAverageOfNSxSkills(const sGirl& girl);    // `J` added

    static bool PossiblyGainNewTrait(sGirl& girl, const std::string& Trait, int Amount, const std::string& Message, sImagePreset image = EImageBaseType::PROFILE, EEventType eventtype = EVENT_GAIN_TRAIT);
    static bool PossiblyLoseExistingTrait(sGirl& girl, const std::string& Trait, int Amount, const std::string& Message, sImagePreset image = EImageBaseType::PROFILE, EEventType eventtype = EVENT_LOSE_TRAIT);

    // `J` adding these to allow single step adjustment of linked traits
    static std::string AdjustTraitGroupGagReflex(sGirl& girl, int steps, bool showmessage = false);
    static std::string AdjustTraitGroupBreastSize(sGirl& girl, int adjustment, bool showmessage = false);
    static std::string AdjustTraitGroupFertility(sGirl& girl, int steps, bool showmessage = false);

    int GetNumYourDaughterGirls();

    static int GetRebelValue(const sGirl& girl, JOBS job=NUM_JOBS);
    static void EquipCombat(sGirl& girl);        // girl makes sure best armor and weapons are equipped, ready for combat
    static void UnequipCombat(sGirl& girl);    // girl unequips armor and weapons, ready for brothel work or other non-aggressive jobs

    void LoadRandomGirl(const std::string& filename, const std::string& base_path,
                        const std::function<void(const std::string&)>& error_handler);

    std::shared_ptr<sGirl> CreateRandomGirl(SpawnReason reason, int age=-1);
    std::shared_ptr<sGirl> GetUniqueGirl(bool slave = false, bool catacomb = false, bool arena = false, bool daughter = false, bool isdaughter = false);
    std::shared_ptr<sGirl> GetUniqueYourDaughterGirl(int Human0Monster1 = -1);    // -1 either, 0 human, 1 monster
    std::shared_ptr<sGirl> GetDaughterByName(const std::string& name, bool player_dad);

    static std::string GetHoroscopeName(int month, int day);

    static const sInventoryItem* GetWorseItem(const sGirl& girl, int type, int cost);
    static int GetNumItemType(const sGirl& girl, int Type, bool splitsubtype = false);
    static void SellInvItem(sGirl& girl, const sInventoryItem* item);
    static void UseItems(sGirl& girl);

    static int GetSkillWorth(const sGirl& girl);
    static std::string GetDetailsString(sGirl& girl, bool purchase = false);
    static std::string GetMoreDetailsString(const sGirl& girl, bool purchase = false);
    static std::string GetThirdDetailsString(const sGirl& girl);

    /// A job and how well she would do it, as rated in the job ratings.
    struct sJobRating {
        JOBS job;
        char mark;          ///< '?' an estimate, '!' how much she needs the service, else a rating
        double value;       ///< her performance; see JobRatingGrade
    };
    /// The job ratings of a kind of building, in groups of related jobs.
    struct sJobRatings {
        BuildingType building;
        std::string title;                              ///< e.g. "Brothel"
        std::vector<std::vector<sJobRating>> groups;
    };
    /// The job ratings of the buildings the player has (brothel and house always), her own building first.
    static std::vector<sJobRatings> GetJobRatings(const sGirl& girl);
    /// The letter of a job rating: "I", "S", "A" to "E", "X" (can not do it), "0" (bad input).
    static const char* JobRatingGrade(double value);
    /// The fetish categories she belongs to, e.g. "Cute Girl".
    static std::vector<std::string> GetFetishLabels(const sGirl& girl);
    /// How she feels about an activity, e.g. "really enjoys"; nullptr if she is indifferent.
    static const char* EnjoymentWords(int enjoyment);
    /// How far she is in a training, e.g. "knows the basics of"; nullptr if it is not worth mentioning.
    static const char* TrainingWords(int training);
    static std::string GetGirlMood(const sGirl& girl);
    static std::string GetSimpleDetails(const sGirl& girl);

    static void UpdateAskPrice(sGirl& girl, bool vari);

    static void CalculateGirlType(sGirl& girl);    // updates a girls fetish type based on her traits and stats
    static bool CheckGirlType(const sGirl& girl, Fetishs type);    // Checks if a girl has this fetish type

    /// Ages children and handles pregnancy for all girls in the general girl pool, i.e. girls that are not controlled
    /// by the player. Girls that died (e.g. in childbirth) are discarded.
    void UncontrolledPregnancies();
    /// Ages children and handles pregnancy for a single girl who is not controlled by the player and
    /// does not live in a player building (runaways, prisoners, girls in the pool). Does not need girl.m_Building.
    static void HandleUncontrolledPregnancy(sGirl& girl);

    // end mod

    // WD:    Consolidate common code in BrothelUpdate and DungeonUpdate to fn's
    static void updateGirlAge(sGirl& girl, bool inc_inService = false);
    static void updateTempEnjoyment(sGirl& girl);
    static void updateSTD(sGirl& girl);
    static void updateHappyTraits(sGirl& girl);
    static void updateGirlTurnStats(sGirl& girl);

    static bool girl_has_matron(const sGirl& girl, int shift = 0);
    static bool detect_disease_in_customer(cBuilding * brothel, sGirl& girl, sCustomer * Cust, double mod = 0.0);

    static std::string Accommodation(int acc);
    /// The weekly cost of her accommodation: what `cBuilding::handle_accommodation` pays.
    static int AccommodationCost(const sGirl& girl);
    static int PreferredAccom(const sGirl& girl);
    static std::string catacombs_look_for(int girls, int items, int beast);


    static void TakeGold(sGirl& girl);

    static void FireGirls(const std::vector<sGirl*>& target);
    /// She has fought for her freedom, as a slave or as a captive, and the player keeps his word (FreedomFight.h).
    static void KeepPromise(sGirl& girl);
    static void FreeGirls(const std::vector<sGirl*>& target, bool party);
    static void SellSlaves(const std::vector<sGirl*>& target);
private:
    std::unique_ptr<cGirlPool> m_Girls;    // list of girls who are dead, gone or in use

    sGirl* find_girl_by_name(const std::string& name);

    cRandomGirls m_RandomGirls;
};

#endif  /* __CGIRL_H */
