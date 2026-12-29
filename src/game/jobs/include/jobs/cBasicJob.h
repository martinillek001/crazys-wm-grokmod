/*
 * Copyright 2019-2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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


#ifndef WM_CBASICJOB_H
#define WM_CBASICJOB_H

#include <unordered_map>
#include <functional>

#include "cGenericJob.h"
#include "JobData.h"
#include "character/willingness.h"

class sImagePreset;

class cBasicJob : public cGenericJob {
public:
    explicit cBasicJob(JOBS job, std::string xml_file = {});
    ~cBasicJob() override;
    double GetPerformance(const sGirl& girl, bool estimate) const override;
    /// Her willingness for this job (see willingness.h). Uses no random numbers.
    willingness::sResult evaluate_willingness(const sGirl& girl) const;
    /// What the job asks of her: intensity level, extra threshold, danger.
    const willingness::sDemand& demand() const { return m_Demand; }
    /// What the job asks of this girl; a job whose demand depends on what she does there (the actress of the theatre
    /// plays the genre of her play) overrides it. `evaluate_willingness` and the consent of the events use it.
    virtual willingness::sDemand demand_for(const sGirl& girl) const { return m_Demand; }
    int EstimateRefuseChance(const sGirl& girl) const override;
    sRefusalEstimate EstimateRefusal(const sGirl& girl) const override;
    /// Chance (0..1) that she masturbates instead of working because she is very horny.
    float horny_refuse_chance(const sGirl& girl) const;
    /// She does not refuse this fight: the player has promised her freedom for it, or he has kept that word (FreedomFight.h).
    bool never_refuses(const sGirl& girl) const;
    /// What the job gives her: its practice and the traits it may bring (the `<Gains>` of its file).
    const cJobGains& gains() const { return m_Gains; }

    /// Returns a number between 0 and 5 (inclusive) that classifies the given performance, from worst (0) to perfect (5)
    static int get_performance_class(int performance);

protected:
    void apply_gains(cGirlShift& shift) const;
    /// What she practises in this shift besides the practice of the job's `<Gains>`; the actress practises the
    /// genre of the play she works on.
    virtual std::vector<sPractice> shift_practice(cGirlShift& shift) const { return {}; }

    void add_performance_text(cGirlShift& shift, cGirlShift::LocalSubstitutions subs={}) const;

    void InitWork(cGirlShift& shift) const override;
    // void RegisterVariable(std::string name, sImagePreset& preset);

    bool check_refuse_action(cGirlShift& shift, EActivity action) const;

    void disobey_check(cGirlShift& shift) const;

    bool CheckCanWork(cGirlShift& shift) const override {
        return true;
    }

    bool CheckRefuseWork(cGirlShift& shift) const override;

    template<class T>
    T performance_based_lookup(const cGirlShift& shift, T worst, T bad, T ok, T good, T great, T perfect) const {
        switch(get_performance_class(shift.performance())) {
            case 0: return worst;
            case 1: return bad;
            case 2: return ok;
            case 3: return good;
            case 4: return great;
            case 5: return perfect;
            default: __builtin_unreachable();
        }
    }

    void shift_enjoyment(cGirlShift& shift, bool security = false) const;
    //void customer_attempts_violence() const;

    void on_post_shift(cGirlShift& shift) const override;
    virtual void make_summary_message(cGirlShift& shift) const;

    void update_enjoyment_of(cGirlShift& shift, EActivity action, int change_chance) const;

protected:
    cJobPerformance m_PerformanceData;
    cJobGains       m_Gains;
    sJobPleasureData m_Pleasure;
    willingness::sDemand m_Demand;

protected:
    // protected, so derived classes can call the base-class version
    void load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) override;
    virtual void load_from_xml_callback(const tinyxml2::XMLElement& job_element) {};
};

#endif //WM_CBASICJOB_H
