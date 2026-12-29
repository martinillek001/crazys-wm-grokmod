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

#pragma once

#ifndef CRAZYS_WM_MOD_CBUILDING_H
#define CRAZYS_WM_MOD_CBUILDING_H

#include <string>
#include <vector>
#include <list>
#include <algorithm>
#include <unordered_set>
#include "utils/lookup.h"
#include "utils/streaming_random_selection.hpp"

#include "cEvents.h"
#include "Constants.h"
#include "cGold.h"
#include "Produce.h"
#include "Outfits.h"

#include "tinyxml2.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/IGenericJob.h"
#include "IBuilding.h"
#include "Establishment.h"
#include "AntiPregStock.h"

struct sWorkJobResult;
class IBuildingShift;

class cBuilding : public IBuilding
{
public:
    explicit cBuilding(BuildingType type, std::string name);
    virtual ~cBuilding();

    cBuilding(const cBuilding&) = delete;

    virtual void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) = 0;

    // info functions
    BuildingType type() const { return m_Type; };
    const char* type_str() const;
    const std::string& name() const { return m_Name; }
    void set_name(std::string new_name) { m_Name = std::move(new_name); }

    // display data
    const std::string& background_image() const { return m_BackgroundImage; }
    void set_background_image(std::string img);

    int num_girls() const;

    int num_rooms() const;
    /// The rooms that no girl lives in. A girl who works the street on both shifts needs no room (stage 2b).
    int free_rooms() const;
    /// The girls who live in a room here: all but those on the street on both shifts.
    int girls_in_rooms() const;

    int filthiness() const;
    int security() const;

    bool matron_on_shift(int shift) const; // `J` added building checks
    int matron_count() const;
    /// The job of the one who runs the building.
    JOBS matron_job() const { return m_MatronJob; }

    void update_all_girls_stat(STATS stat, int amount);

    // xml helpers
    void save_girls_xml(tinyxml2::XMLElement& target) const;
    void save_settings_xml(tinyxml2::XMLElement& root) const;
    void load_girls_xml(const tinyxml2::XMLElement& root);
    void load_settings_xml(const tinyxml2::XMLElement& root);

    virtual void load_xml(const tinyxml2::XMLElement& root);
    virtual void save_xml(tinyxml2::XMLElement& root) const;

    // girl management
    const cGirlPool& girls() const { return *m_Girls; }
    cGirlPool& girls() { return *m_Girls; }

    sGirl* get_girl(int index);
    int get_girl_index(const sGirl& girl) const;
    void add_girl(std::shared_ptr<sGirl> girl, bool keep_job = false);
    std::shared_ptr<sGirl> remove_girl(sGirl* girl);

    // utilities: common uses of the functions above
    int    num_girls_on_job(JOBS jobID, int is_night = 0) const;
    std::vector<sGirl*> girls_on_job(JOBS jobID, int is_night = 0) const;


    int total_fame() const;

    // private:

    // potions
    sAntiPregStock m_AntiPreg;          // `J` all buildings have their own potions

    /// "Auto Rest Girls": if on, girls whose tiredness reaches `auto_rest_start()` (default 75%) get free time
    /// until it drops to `auto_rest_end()` (default 50%), then they go back to their old day and night jobs.
    /// See AutoRest.h.
    bool auto_rest_girls() const { return m_AutoRestGirls; }
    void set_auto_rest_girls(bool enabled) { m_AutoRestGirls = enabled; }

    /// Stage 2c, casinos only: the guests may play on credit. More players come and they stake more, but more of
    /// them end up in debt (women who offer themselves as debt slaves), and the guard notices (+1 suspicion a week).
    bool play_on_credit() const { return m_PlayOnCredit; }
    void set_play_on_credit(bool enabled) { m_PlayOnCredit = enabled; }

    /// The workshop and the farm only: what they make is sold at once for the usual price, without a seller or a
    /// marketer; see Produce.h.
    bool can_auto_sell() const { return m_Type == BuildingType::WORKSHOP || m_Type == BuildingType::FARM; }
    bool auto_sell() const { return m_AutoSell && can_auto_sell(); }
    void set_auto_sell(bool enabled) { m_AutoSell = enabled; }

    /// The clinic only: a doctor of the town comes for sClinic::TOWN_DOCTOR_FEE a week, as long as no girl works there
    /// as a doctor.
    bool can_hire_doctor() const { return m_Type == BuildingType::CLINIC; }
    bool town_doctor() const { return m_TownDoctor && can_hire_doctor(); }
    void set_town_doctor(bool hired) { m_TownDoctor = hired; }
    /// Whether anybody can treat the patients here: a girl on the job or the doctor of the town.
    bool has_doctor(bool is_night) const { return num_girls_on_job(JOB_DOCTOR, is_night) > 0 || town_doctor(); }

    /// The arena only: when it runs out of beasts for the fights, it buys some in the shop (cShop::BEAST_PRICE).
    bool can_buy_beasts() const { return m_Type == BuildingType::ARENA; }
    bool buy_beasts() const { return m_BuyBeasts && can_buy_beasts(); }
    void set_buy_beasts(bool enabled) { m_BuyBeasts = enabled; }

    /// The farm only: hearty food for the fighters of the arena (Kitchen.h).
    bool feeds_fighters() const { return m_FeedsFighters && m_Type == BuildingType::FARM; }
    void set_feeds_fighters(bool enabled) { m_FeedsFighters = enabled; }

    /// The outfits the workshop does not make (costumes, gowns, armor) are bought in the town; see Outfits.h.
    bool buy_outfits() const { return m_BuyOutfits; }
    void set_buy_outfits(bool enabled) { m_BuyOutfits = enabled; }
    /// The gowns or the armor of this building: how much of them is not worn out yet.
    double m_Outfits = 0;
    /// The workshop: the craft points spent on an outfit that is not finished, of the seamstresses and of the smiths.
    int m_OrderWork[2] = {0, 0};

    /// Stage 2c: the court may close a brothel. While it is closed, no customers come (the street whores still work).
    int closed_weeks() const { return m_ClosedWeeks; }
    void close_for(int weeks) { m_ClosedWeeks = std::max(m_ClosedWeeks, weeks); }

    /// Stage R2: the class of a brothel (the other buildings stay dives, which changes nothing for them) and
    /// its equipment, both bought once; see Establishment.h.
    establishment::EClass brothel_class() const { return m_Class; }
    void set_brothel_class(establishment::EClass c) { m_Class = c; }
    bool has_equipment(unsigned e) const { return (m_Equipment & e) != 0; }
    unsigned equipment() const { return m_Equipment; }
    void add_equipment(unsigned e) { m_Equipment |= e; }
    /// Whether the girls who live here can use baths: those of a brothel, or the garden of your residence.
    virtual bool has_baths() const { return has_equipment(establishment::BATHS); }
    /// Stage R2: the standard of the rooms, which sets the best accommodation of the girls who live here.
    establishment::ERooms rooms_standard() const { return m_RoomsStandard; }
    void set_rooms_standard(establishment::ERooms r) { m_RoomsStandard = r; }
    int max_accommodation() const;

    /// Stage 3a: the lot of the town map on which the building stands, e.g. "golden_rose" or "brothel_4" (see
    /// TownLots.h); "" if it has none. A brothel taken over from a rival keeps the rival's lot.
    const std::string& lot() const { return m_Lot; }
    void set_lot(std::string lot) { m_Lot = std::move(lot); }

    /// Stage R2, for the weekly report of a brothel: the customers a whore took, by class (rich, middle, poor),
    /// those who left because they could not afford the girl they wanted, and those who stayed in debt.
    int m_ServedByClass[3] = {0, 0, 0};
    /// The guests of the week whom the advertising brought: in a brothel the rich ones a girl took, in the casino all.
    int m_AdvertisingGuests = 0;
    /// What the advertising guests of a brothel paid the girls, and what all the others did.
    long m_PaidForAdvertising = 0;
    long m_PaidByOthers = 0;
    /// About how much gold the advertising brought last week (establishment::advertising_gold), without its cost.
    long m_AdvertisingGold = 0;
    /// The guests of a brothel who found no girl free this week.
    int m_GuestsLeft = 0;
    int m_PriceTooHigh = 0;
    int m_NewDebtors = 0;
    int m_NewDebt = 0;
    int auto_rest_start() const { return m_AutoRestStart; }
    int auto_rest_end() const { return m_AutoRestEnd; }
    /// Sets both thresholds; they are brought into their valid ranges (see auto_rest::normalize_thresholds).
    /// If they collide, the one that was not changed by the player gives way (`end_changed`).
    void set_auto_rest_thresholds(int start, int end, bool end_changed = false);

    /// Applies the auto rest rules to all girls of the building. Called at the start and the end of every
    /// shift, at the end of the week, and when the player turns the switch on or off.
    void apply_auto_rest();

    // rules
    void set_sex_type_allowed(SKILLS sex_type, bool is_allowed=true);
    bool is_sex_type_allowed(SKILLS sex_type) const;
    bool nothing_banned() const;

    JOBS m_FirstJob;
    JOBS m_LastJob;
    JOBS m_MatronJob;

    int             m_id   = 0;
    int    m_Filthiness       = 0;
    int    m_SecurityLevel    = 0;

    cEvents m_Events;

    unsigned short    m_AdvertisingBudget = 0;        // Budget player has set for weekly advertising
    double            m_AdvertisingLevel  = 0;        // multiplier for how far budget goes, based on girls working in advertising

    int                m_CraftCost = 0;             // what the materials cost this week, paid from the player's purse
    int                m_CraftWorth = 0;            // what the shop would pay for the things made here for your store
    int                m_CraftKept = 0;             // and how many they are
    int                m_Produce[produce::NUM_PRODUCE] = {};    // what the girls here put in your storage this week
    int                m_FoodEaten = 0;             // the food of these that your girls ate, see Kitchen.h
    int                m_FoodCost = 0;              // what the food bought for the girls here cost
    int                m_OutfitsMade[outfits::NUM_OUTFITS] = {};    // for your other buildings, see Outfits.h
    int                m_KitMade = 0;               // for the fighters of the arena, see ArenaKit.h
    int                m_KitWorth = 0;              // and what that is worth in the accounts
    /// What the building gave the others this week, for its card (BuildingLinks.h).
    struct sGiven {
        int Guests = 0;         ///< the casino: rich guests who went on to your brothels; a brothel: those it got
        int Girls = 0;          ///< the clinic: girls it cared for on its rounds, the tiredness it took from them,
        int Tiredness = 0;
        int Cured = 0;          ///< and the diseases it cured
        int Admirers = 0;       ///< a brothel: rich guests who came to see the winner of the big tournament (WinnersEvening.h),
        std::string Winner;     ///< and her name
        int Fans = 0;           ///< a brothel or a casino: the admirers of your fighters who came (Admirers.h); the arena: who come next week,
        int Men = 0;            ///< and the men who joined your gangs
        int Parade = 0;         ///< a brothel: guests who came after the parade of the winner of the big tournament (Parade.h)
        int Bettors = 0;        ///< the arena: the gold of those who had a bet in your casino (ArenaBets.h)
        int Fighters = 0;       ///< the farm: who had its hearty food, and how much of it (Kitchen.h)
        int Hearty = 0;
    } m_Given;
    int                m_GuestsMissing[2] = {0, 0};    // the guests the district did not have, by day and at night (this week)
    int                m_TotalCustomers = 0;            // the total number of customers for the last week
    int                m_RejectCustomersRestrict = 0;    // How many customers were turned away by your sex restrictions.
    int                m_RejectCustomersDisease  = 0;    // How many customers were turned away because of disease.
    int                m_MiscCustomers = 0;            // customers used for temp purposes but must still be taken into account

    unsigned char    m_Fame = 0;                        // How famous this brothel is
    /// The casino: rich guests who went home winners last shift. One in two of them goes on to one of your brothels
    /// (stage 2b, a link of the study). Not saved: it only carries over to the next shift.
    int              m_RichWinners = 0;
    /// Changes its fame, which stays between 0 and 255 (it used to wrap around: 0 - 2 made a brothel famous).
    void change_fame(int amount) { m_Fame = (unsigned char)std::max(0, std::min(255, int(m_Fame) + amount)); }
    unsigned short   m_Happiness   = 0;                // av. % happy customers last week
    int              m_NumRooms    = 0;                // How many rooms it has
    /// The goods made this week for your store, at what they sell for, and for your own buildings.
    long goods_worth() const { return store_worth() + own_use_worth(); }
    long store_worth() const;
    /// Of it the food your girls ate and the outfits made for your buildings.
    long own_use_worth() const;
    /// The gold of the week: the accounts, less the materials paid from your purse.
    long cash_profit() const;
    /// What the week was worth: the gold and the goods.
    long week_profit() const { return cash_profit() + goods_worth(); }
    cGold            m_Finance;                      // for keeping track of how well the place is doing (for the last week)

    // helper functions
    void BeginWeek() override;
    void EndWeek() override;
    void RunShift(bool is_night) override;

    void BeginShift(bool is_night);
    void EndShift(bool is_night);

    /// Looks for a matron and decides whether she works.
    /// Returns true if the matron for this shift does work.
    sGirl* SetupMatron(bool is_night);

    virtual void OnBeginWeek() {}
    virtual void OnEndWeek() {}
    virtual void OnShiftPrepared(bool is_night) {};
    virtual void OnEndShift(bool is_night) {}

    /// This function is called for every resting girl that is not on maternity leave. If it returns
    /// true, processing for this girl is assuemd to be finished.
    virtual bool handle_resting_girl(sGirl& girl, bool is_night, bool has_matron, std::stringstream& ss)
    { return false; };

    /// This function is called when the matron wants to send a girl back to work. If this returns
    /// false, then the standard back to work code (reset job to old job + default message) is used.
    /// Override this function if you need special behaviour.
    virtual bool handle_back_to_work(sGirl& girl, std::stringstream& ss, bool is_night)
    { return false; }

    /// Whether a girl in this building can work this job: by default the jobs from m_FirstJob to m_LastJob. The recruiter
    /// at the city gate can live in any building.
    virtual bool offers_job(JOBS job) const { return (job >= m_FirstJob && job <= m_LastJob) || job == JOB_RECRUITER; }

    /// How the girls on a job bring customers to the building (stage 2a of the rebuild): each girl brings PerGirl
    /// customers a night shift and three quarters of that by day. On a Diminishing job the second girl brings half
    /// of it, the third a quarter and any further girl none, so that ten barmaids without whores bring nobody.
    /// On an OwnCustomers job (the whore) each girl brings as many customers as she can take in a shift
    /// (cGirls::customers_per_shift: her looks, charm, fame and stamina), by day as at night.
    struct sCustomerDraw {
        double PerGirl = 0;
        bool Diminishing = false;
        bool OwnCustomers = false;
    };
    virtual sCustomerDraw customer_draw(JOBS job) const { return {}; }

    /// The customers that came this shift, which the jobs with a capacity share; -1 where the building has no
    /// customers of its own.
    virtual int shift_customers() const { return -1; }

    /// The highest intensity level of the events in this building (`Level` of the job texts, see willingness.h):
    /// the brothel, the house and the studio 4 (sex), the casino 2 (teasing, a lap dance), the others 1 (flirt).
    int event_level_cap() const;

    // this is called for when the player tries to meet a new girl at this location
    bool CanEncounter() const;
    std::shared_ptr<sGirl> TryEncounter();

    void AddMessage(std::string message, EEventType event = EEventType::EVENT_BUILDING);

protected:
    std::string m_Name;
    std::unique_ptr<cGirlPool> m_Girls;

    virtual void GirlEndShift(sGirl& girl, bool is_night);

    struct sMeetGirlData {
        SpawnReason Spawn = SpawnReason::COUNT;
        std::string Event;
        /// Name of the setting that defines the chance for meeting a unique girl in this building.
        /// If this is nullptr, settings::WORLD_ENCOUNTER_UNIQUE is used.
        const char* UniqueChanceSetting = nullptr;
    } m_MeetGirlData;

    // resource management
    void declare_resource(const std::string& name);
    void declare_interaction(const std::string& name);

    // Calls `handler` for all girls that are not dead and are working in one of the given jobs during the shift.
    void IterateGirls(bool is_night, std::initializer_list<JOBS> jobs, const std::function<void(sGirl&)>& handler);

    /// regain of health and decrease of tiredness every week, and runs item updates.
    void end_of_week_update(sGirl& girl);

    const IBuildingShift& shift() { return *m_Shift; }
    /// for a building that uses what is left of its interactions at the end of a shift (the clinic's doctors)
    IBuildingShift& running_shift() { return *m_Shift; }
private:
    std::unordered_set<SKILLS> m_ForbiddenSexType;

    BuildingType m_Type;
    std::string m_BackgroundImage;

    // whether an encounter event has already happened this week
    bool m_HasDoneEncounter = false;

    bool m_AutoRestGirls = false;
    bool m_PlayOnCredit = false;
    bool m_AutoSell = false;
    bool m_TownDoctor = false;
    bool m_BuyBeasts = true;
    bool m_FeedsFighters = false;
    bool m_BuyOutfits = false;
    int m_ClosedWeeks = 0;
    establishment::EClass m_Class = establishment::EClass::DIVE;
    unsigned m_Equipment = 0;
    establishment::ERooms m_RoomsStandard = establishment::ERooms::PLAIN;
    std::string m_Lot;
    /// who was sent to rest this week (Auto Rest Girls, or the matron), for the report of the building
    std::vector<std::string> m_SentToRest;
    int  m_AutoRestStart = 75;
    int  m_AutoRestEnd   = 50;

    void do_daily_items(sGirl& girl);
    void handle_accommodation(sGirl& girl);

    // meeting new girls
    virtual std::shared_ptr<sGirl> meet_girl() const;
    virtual std::string meet_no_luck() const;

    std::unique_ptr<IBuildingShift> m_Shift;
};

// predicates
// ---------------------------------------------------------------------------------------------------------------------

struct HasName {
    explicit HasName(std::string name) : m_Name(std::move(name)) {
    }

    bool operator()(const sGirl& girl) const {
        return m_Name == girl.FullName();
    }

    std::string m_Name;
};

struct HasJob {
    HasJob(JOBS job, bool at_night) : m_Job(job), m_DayNight(at_night) {

    }

    bool operator()(const sGirl& girl) const {
        return girl.get_job(m_DayNight) == m_Job;
    }

    JOBS m_Job;
    bool m_DayNight;
};

const char* building_type_to_str(BuildingType type);

#endif //CRAZYS_WM_MOD_CBUILDING_H
