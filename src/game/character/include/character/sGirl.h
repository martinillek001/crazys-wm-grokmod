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

#ifndef CRAZYS_WM_MOD_SGIRL_HPP
#define CRAZYS_WM_MOD_SGIRL_HPP

#include <string>
#include <vector>
#include <set>
#include <tinyxml2.h>

#include "cEvents.h"
#include "Constants.h"
#include "ICharacter.h"
#include "scripting.h"
#include "scripting/sLuaParameter.h"
#include "pregnancy.h"
#include "obedience.h"
#include "gladiator.h"
#include "racing.h"
#include "utils/DirPath.h"
#include "utils/lookup.h"

#include "interface/TableCells.h"


class TraitSpec;
class sInventoryItem;
class sChild;
class cBuilding;
class cPlayer;
class sCustomer;
class sGirl;

struct sChild
{
    int m_MultiBirth;
    std::string multibirth_str()
    {
        if (m_MultiBirth == 2) return "Twins";
        if (m_MultiBirth == 3) return "Triplets";
        if (m_MultiBirth == 4) return "Quads";
        if (m_MultiBirth == 5) return "Quints";
        // `J` anything else is single
        m_MultiBirth = 1;
        return "Single";
    };
    enum Gender {
        None = -1,
        Girl = 0,
        Boy = 1
    };
    Gender m_Sex;
    int m_GirlsBorn;            // if multiple births, how many are girls
    std::string boy_girl_str() const
    {
        if (m_MultiBirth == 2)    return "twins";
        if (m_MultiBirth == 3)    return "triplets";
        if (m_MultiBirth > 3)    return "a litter";
        if (m_Sex == Boy)        return "a baby boy";
        if (m_Sex == Girl)        return "a baby girl";
        return "a baby";
    }
    bool is_boy() const    { return m_Sex == Boy; }
    bool is_girl() const    { return m_Sex == Girl; }

    static Gender RandomGender();

    int m_Age;    // grows up at 60 weeks
    bool m_IsPlayers;    // 1 when players
    unsigned char m_Unborn;    // 1 when child is unborn (for when stats are inherited from customers)

    // skills and stats from the father
    int m_Stats[NUM_STATS];
    int m_Skills[NUM_SKILLS];

    explicit sChild(bool is_players = false, Gender gender = None, int MultiBirth = 1);

    tinyxml2::XMLElement& SaveChildXML(tinyxml2::XMLElement& elRoot);
    bool LoadChildXML(const tinyxml2::XMLElement* pChild);
};

// Represents a single girl
struct sGirl : public ICharacter, public std::enable_shared_from_this<sGirl>
{
    explicit sGirl(bool unique);
    ~sGirl() override;

    const DirPath& GetImageFolder() const;
    void SetImageFolder(DirPath p);

    std::string m_FileName;                                 // The girls name
    std::string m_Desc;                                 // Short story about the girl

    int house() const                               { return m_HousePercent; }                /* It's NOT lupus! */
    /// The share of her earnings the house takes, in %. A girl the player courted away from a rival holds him to the
    /// share he promised her (promise_house): while the promise holds he cannot take more.
    void house(int n);
    int m_HousePercent = 0;
    /// The share the player promised a girl he courted, and the week in which the promise ends (-1: no promise).
    int m_HousePromise = -1;
    int m_HousePromiseEnd = 0;
    /// She comes to the player on his promise to take no more than `percent` of her earnings before `end_week`.
    void promise_house(int percent, int end_week);
    void end_house_promise()                         { m_HousePromise = -1; m_HousePromiseEnd = 0; }
    /// Whether the promise still holds (a slave has none).
    bool house_promised() const;

    /// gets the girls job for the day or night shift
    JOBS get_job(bool night_shift) const;
    void set_job(JOBS job, bool night_shift);
    void FullJobReset(JOBS job);
    JOBS m_DayJob;                            // id for what job the girl is currently doing
    JOBS m_NightJob;                          // id for what job the girl is currently doing
    JOBS m_PrevDayJob     = JOB_UNSET;        // id for what job the girl was doing
    JOBS m_PrevNightJob   = JOB_UNSET;        // id for what job the girl was doing
    JOBS m_YesterDayJob   = JOB_UNSET;        // id for what job the girl did yesterday
    JOBS m_YesterNightJob = JOB_UNSET;        // id for what job the girl did yesternight
    JOBS m_AutoRestDayJob   = JOB_UNSET;      // day job to give back after "Auto Rest Girls" (JOB_UNSET if not auto resting)
    JOBS m_AutoRestNightJob = JOB_UNSET;      // night job to give back after "Auto Rest Girls" (JOB_UNSET if not auto resting)

    /// What a shift of her job by day and at night costs her, in tiredness, as measured lately (Stamina.h).
    struct sTiring {
        JOBS Job = JOB_UNSET;
        float Change = 0;
    };
    sTiring m_Tiring[2];

    /// Where she belongs while the player has sent her to the clinic (treatments::send).
    struct sClinicStay {
        cBuilding* Home = nullptr;
        JOBS DayJob = JOB_UNSET;
        JOBS NightJob = JOB_UNSET;
        int LoadedHome = -1;            ///< the building's place in the list, until all buildings of a save are there
        bool active() const { return DayJob != JOB_UNSET; }
    };
    sClinicStay m_Stay;

    int m_OnboardingWeeks = 0;      ///< in the onboarding of the player's house, or below zero when it is over (Household.h)
    std::string m_HidesFrom;        ///< a runaway slave whom the player hides: her owner, "a merchant" (Audience.h)
    int m_LessonWeek = -1;          ///< the week in which the player gave her a lesson
    int m_Evenings = 0;             ///< spent together with the player (Family.h)
    int m_EveningWeek = -1;         ///< the week of the last one, also if it was spoiled
    int m_ProposalWeek = -1;        ///< the week in which the player asked her to marry him
    sRacing m_Racing;               ///< how she drives a chariot in the arena (Races.h)
    sGladiator m_Gladiator;         ///< her style, experience and next fight in the arena (Gladiators.h)

    bool m_UseAntiPreg;                            // if true she will use anit preg measures
    bool m_ForcedToWork = false;                   // a slave works even against her will, and loses happiness for it

    unsigned char m_Withdrawals;                // if she is addicted to something this counts how many weeks she has been off

    int m_Money;                                // amount of cash this chick has

    int m_AccLevel;                    // how good her Accommodation is, 0 is slave like and non-slaves will really hate it

    int m_Training[NUM_TRAININGTYPES];            // these values determine how far a girl is into her training CRAZY
    int m_TrainingMods[NUM_TRAININGTYPES];        // 
    int m_TrainingTemps[NUM_TRAININGTYPES];        // 
    // (starts at 0, 100 if fully trained)

    int m_RunAway;                    // if 0 then off, if 1 then girl is removed from list,
    // otherwise will count down each week
    unsigned char m_Spotted;                    // if 1 then she has been seen stealing but not punished yet

    int m_WeeksPast;                            // number of weeks in your service
    int m_BDay;                                    // number of weeks in your service since last aging

    int m_NumCusts;                                // number of customers this girl has slept with
    int m_NumCusts_old;                            // number of customers this girl has slept with before this week

    bool m_Tort;                                // if true then have already tortured today
    /// stage 2c: how many times she was tortured; from the third time on, torture leaves lasting harm
    int m_TimesTortured = 0;
    /// stage 2c: how she became a slave; only illegal slaves are a risk. Means nothing while she is free.
    ESlaveOrigin m_SlaveOrigin = ESlaveOrigin::MARKET;
    /// A slave bought in the town prison: she sells for less (prison::RESALE_PERCENT).
    bool m_FromPrison = false;
    /// What a free girl still has to work off of the fine the player paid for her (prison::work_off).
    int m_PrisonDebt = 0;
    /// Stage 3b: what the player did to her while the law protected her (free, or a slave without papers), for her
    /// testimony once she gets away. A girl from the catacombs counts as a lawful slave for good: nobody knows her.
    struct sVictimRecord {
        bool Kidnapped = false;
        int Tortures = 0;
        int ForcedSex = 0;
        bool Branded = false;
        bool Catacombs = false;     ///< for good: not cleared with the rest
        int ForcedWeek = -1;        ///< the week of the last forced sex: it counts once a week
        /// whether there is anything she could tell the guard
        bool any() const { return Kidnapped || Tortures > 0 || ForcedSex > 0 || Branded; }
        /// the acts she would tell of: each torture and forced sex, the kidnapping and the brand
        int acts() const { return Tortures + ForcedSex + (Kidnapped ? 1 : 0) + (Branded ? 1 : 0); }
        /// forgets what she could tell, but not where she came from nor the week of the last forced sex
        void clear() {
            const bool catacombs = Catacombs;
            const int forced_week = ForcedWeek;
            *this = sVictimRecord{};
            Catacombs = catacombs;
            ForcedWeek = forced_week;
        }
    };
    sVictimRecord m_Victim;
    bool m_JustGaveBirth;                        // did she give birth this current week?

    std::set<Fetishs> m_FetishTypes;            // the types of fetishes this girl has

    void AddMessage(const std::string& message, const sImageSpec& spec, EEventType event);
    void AddMessage(const std::string& message, sImagePreset preset, EEventType event);
    std::string GetInterpolationFor(const std::string& pattern) const;
    std::string Interpolate(const std::string& pattern);
    sImageSpec MakeImageSpec(sImagePreset preset) const;
    cEvents& GetEvents() { return m_Events; }
    const cEvents& GetEvents() const { return m_Events; }

    // triggers
    scripting::sAsyncScriptHandle TriggerEvent(const scripting::sEventID& id);
    template<class ...T>
    scripting::sAsyncScriptHandle TriggerEvent(scripting::sEventID id, T&&... args) {
        return m_EventMapping->RunAsync(id, *this, std::forward<T>(args)...);
    }

    template<class ...T>
    scripting::sScriptValue CallScriptFunction(scripting::sEventID id, T&&... args) {
        return m_EventMapping->RunSynchronous(id, *this, std::forward<T>(args)...);
    }

    scripting::pEventMapping m_EventMapping;

    unsigned char m_DaysUnhappy;                    // used to track how many days they are really unhappy for

    int m_WeeksPreg;                                // number of weeks pregnant
    int m_PregCooldown;                             // number of weeks until can get pregnant again
    std::vector<std::unique_ptr<sChild>> m_Children;
    int m_ChildrenCount[CHILD_COUNT_TYPES];

    std::vector<std::string> m_Canonical_Daughters;

    cBuilding* m_Building = nullptr;

    bool m_Refused_To_Work_Day;                    // `J` to track better if she refused to work her assigned job
    bool m_Refused_To_Work_Night;                // `J` to track better if she refused to work her assigned job

    sObedienceTracker m_ObedienceTracker;           // week-to-week bookkeeping for the obedience system

    static const char    *training_jobs[];
    static const char    *children_type_names[];    // `J` added

    tinyxml2::XMLElement& SaveGirlXML(tinyxml2::XMLElement& elRoot);
    bool LoadGirlXML(const tinyxml2::XMLElement* pGirl);
    static std::shared_ptr<sGirl> LoadFromTemplate(const tinyxml2::XMLElement& root);

    /*
    *    stream operator - used for debug
    */
    friend std::ostream& operator<<(std::ostream& os, sGirl &g);

    int get_stat(STATS stat_id) const override;
    void set_stat(STATS stat, int amount) override;

    int upd_base_stat(STATS stat_id, int amount, bool usetraits = true) override;


    int upd_Training(int stat_id, int amount, bool usetraits = true);

    // enjoyment functions
    int enjoyment(EActivity activity) const;
    void enjoyment(EActivity activity, int delta);
    void temp_enjoyment(EActivity activity, int delta);

    int rebel() const;
    bool FixFreeTimeJobs();

    int get_training(int actiontype) const;

    /*
    *    convenience func. Also easier to read like this
    */
    bool carrying_human() const;
    bool carrying_players_child() const;
    bool carrying_customer_child() const;
    bool is_pregnant() const;
    int get_preg_duration() const;
    bool is_mother() const;
    bool is_poisoned() const;
    void clear_pregnancy();
    void clear_dating();

    bool calc_pregnancy(double chance, int type, const ICharacter& father);

    bool calc_pregnancy(cPlayer* player, double factor = 1.0, bool nomessage=false);
    bool calc_pregnancy(const sCustomer& cust, double factor = 1.0);
    bool calc_group_pregnancy(cPlayer* player, double factor = 1.0);
    bool calc_group_pregnancy(const sCustomer& cust, double factor = 1.0);
    /*
    *    let's overload that...
    *    should be able to do the same using sCustomer as well...
    */

    int breast_size() const;
    bool is_dead() const;        // `J` replaces a few DeadGirl checks
    bool is_fighter(bool canbehelped = false) const;

    void run_away();

    bool keep_tips() const;
    /// returns whether the girl receives payment. This is not the case if she is a slave and you don't pay your slaves
    bool is_unpaid() const;
    bool is_slave()    const;
    /// stage 2c: a slave without papers, branded by the player: the guard may take her away in a raid
    bool is_illegal_slave() const { return is_slave() && m_SlaveOrigin == ESlaveOrigin::ILLEGAL; }
    bool is_free() const;
    void set_slave();
    bool is_monster() const;
    bool is_human() const;
    bool is_arena() const;
    bool is_isdaughter() const;
    bool is_resting() const;
    bool is_havingsex() const;
    bool was_resting() const;

    bool is_sex_type_allowed(SKILLS sex_type) const;

    FormattedCellData GetDetail(const std::string& detailName) const;
    FormattedCellData GetJobRating(JOBS job) const;

private:
    FormattedCellData GetDetail_Job(const std::string& detailName) const;

    cEvents m_Events;                            // Each girl keeps track of all her events that happened to her in the last turn

    int m_Enjoyment[NUM_ACTIVITIES];            // these values determine how much a girl likes an action
    int m_EnjoymentMods[NUM_ACTIVITIES];        // `J` added perminant modifiers to stats
    int m_EnjoymentTemps[NUM_ACTIVITIES];       // temporary enjoyment modifiers
    // (-100 is hate, +100 is loves)

public:
    // END MOD

    [[deprecated]] double job_performance(JOBS job, bool estimate=true) const;

    // more useful functions
    int get_num_item_equiped(int Type) const;
    void set_default_house_percent();

    bool equip(const sInventoryItem* item, bool force) override;
    bool unequip(const sInventoryItem* item) override;
    bool can_equip(const sInventoryItem* item) const override;

    /// Chance in percent that she refuses an order of this kind (see willingness.h). `offset` is added to the
    /// threshold of the activity's intensity level.
    int refuse_chance(EActivity action, int offset = 0) const;
    /// Average refuse chance of her current day and night jobs, as shown in the girl lists.
    int job_refuse_chance() const;
    /// Rolls whether she refuses an order of this kind. For a job (`job` set), a slave the player forces to work
    /// does not refuse but pays for it with happiness.
    bool disobey_check(EActivity action, JOBS job=NUM_JOBS, int offset = 0);

    void add_tiredness();

    bool fights_back();

    void set_status(STATUS stat);
    bool has_status(STATUS stat) const;
    void remove_status(STATUS stat);

    int get_treatment_progress() const { return m_TreatmentProgress.Progress; }
    void make_treatment_progress(int amount) { m_TreatmentProgress.Progress = std::max(0, m_TreatmentProgress.Progress + amount); }
    JOBS get_active_treatment() const { return m_TreatmentProgress.Treatment; }
    void start_treatment(JOBS job) { m_TreatmentProgress.Treatment = job; m_TreatmentProgress.Progress = 0; }
    void finish_treatment() { m_TreatmentProgress.Treatment = JOBS::JOB_UNSET; m_TreatmentProgress.Progress = 0; }

    /// A step towards a trait (amount above 0) or away from one she has (below 0). Every step counts in full; at 1 000 she
    /// gains or loses it. Returns whether she did.
    bool progress_trait(const std::string& trait_name, int amount);
    /// The steps so far, for the screens.
    id_lookup_t<int> get_trait_progress() const;

    void DecayTemp() override;
private:
    int m_States = 0;                                // Holds the states the girl has

    DirPath m_ImageFolder;

    struct sTreatmentProgress {
        JOBS Treatment = JOBS::JOB_UNSET;
        int Progress = 0;
    };
    sTreatmentProgress m_TreatmentProgress;

    // gaining new traits
    struct sTraitProgress {
        int Progress = 0;
        int Timer = 0;
    };
    id_lookup_t<sTraitProgress> m_PartialTraits;
};

#endif //CRAZYS_WM_MOD_SGIRL_HPP
