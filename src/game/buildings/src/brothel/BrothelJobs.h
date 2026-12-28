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

#ifndef WM_BROTHELJOBS_H
#define WM_BROTHELJOBS_H

#include <array>
#include "jobs/cSimpleJob.h"
#include "images/sImageSpec.h"
#include "Patrons.h"

class cEscortJob : public cSimpleJob {
public:
    cEscortJob();
    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
protected:
    bool CheckCanWork(cGirlShift& shift) const override;
private:
    int m_Escort_id;
    int m_Prepare_id;

    enum class SexType {
        NONE, ANY, SEX, ANAL, ORAL, HAND, TITTY
    };

    struct sClientData {
        bool TittyLover = false;
        bool AssLover = false;
        SexType SexOffer = SexType::NONE;
    };

    int get_escort(const cGirlShift& shift) const;
    void adjust_escort(cGirlShift& shift, int amount) const;

    SexType choose_sex(const std::string& prefix, cGirlShift& shift, const sClientData& client) const;
    /// The acts that her building allows her on a date; without sex if she offers less than `ANY`.
    static std::vector<SexType> allowed_types(const sGirl& girl, SexType offer);
    sImagePreset handle_sex(const std::string& prefix, int& fame, cGirlShift& shift, SexType type) const;
};

class cWhoreJob : public cSimpleJob {
public:
    cWhoreJob(JOBS job, const char* short_name, const char* description);

    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    double GetPerformance(const sGirl& girl, bool estimate) const override;
    /// Her performance for one act: the skill of the act (weight 3), beauty 2, charisma 1, constitution 1.
    double act_performance(const sGirl& girl, int act_skill, bool estimate) const;
    static constexpr float ACT_SKILL_WEIGHT = 3.f;
    /// Of the customers who want her, about this share pay in the end; the others she or the rules turn away
    /// (measured at grade C). It turns the weekly base of the job into the price of one customer.
    static constexpr double SHARE_SERVED = 0.6;
    /// The street's price per customer against the brothel's. She serves nearly all the customers she finds, while a
    /// brothel whore gets about SHARE_SERVED of what she could take, so 0.3 makes the street about half of the brothel.
    static constexpr double STREET_PRICE = 0.3;
    /// Fame makes her dearer: the price times 1 + fame/45 (x2.1 at fame 50, x3.2 at 100). The whore is the job that
    /// pays best, and a famous one most of all.
    static constexpr double FAME_PRICE_DIVISOR = 45.0;
private:
    void load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) override;
    /// Stage R2: what happened with the customers of a shift, for her message.
    struct sTally {
        int TooPoor = 0;        ///< customers who could not afford her and left
        int Debtors = 0;        ///< customers who took her without the money and signed a note
        int Debt = 0;           ///< ...for this much, the penalty included
        double Discount = 1.0;  ///< the lowest share of her price a house of class paid for her (grade_factor)
    };
    void HandleCustomer(cGirlShift& shift, sGirl& girl, cBuilding& brothel, int& num_slept_with, int& oral_score,
                        std::array<int, NUM_SKILLS>& acts, double price, sTally& tally) const;

    /// TODO get rid of this ugly workaround
    std::string m_CacheShortName;
    std::string m_CacheDescription;
};

/// Stage 3b: the girl of a noble patron. She spends the day getting ready and 2 to 3 evenings a week with him, each of
/// a kind his taste picks (company, art, a show at court, sport, a striptease, an evening in public, the bed). Each
/// kind of evening has its own performance (<Evenings> of PatronMistress.xml); its grade moves his satisfaction, and
/// he pays for the week by her grade and his satisfaction (patrons::weekly_pay).
class cPatronJob : public cSimpleJob, public patrons::IEvenings {
public:
    cPatronJob();
    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    double evening_performance(const sGirl& girl, patrons::EEvening evening, bool estimate,
                               int bed_skill) const override;
    /// The weight of the act he asks for in bed, against the factors of the bed's performance.
    static constexpr float BED_SKILL_WEIGHT = 3.f;
protected:
    bool CheckCanWork(cGirlShift& shift) const override;
    /// the day earns nothing, so it has no money summary
    void make_summary_message(cGirlShift& shift) const override;
private:
    void load_from_xml_internal(const tinyxml2::XMLElement& source, const std::string& file_name) override;
    std::array<cJobPerformance, patrons::NUM_EVENINGS> m_Evenings;
};

namespace bar_cook {
    /// The cook uses a portion of food for every this many gold she earns; from your stock it saves a gold a portion.
    constexpr int GOLD_PER_PORTION = 4;
}

#endif //WM_BROTHELJOBS_H
