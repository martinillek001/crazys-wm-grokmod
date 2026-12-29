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

#include <sstream>
#include "cCasino.h"
#include "character/sGirl.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "jobs/cGirlShift.h"
#include <algorithm>
#include <memory>
#include <string>
#include "IGame.h"

sCasino::sCasino() : sBrothel(BuildingType::CASINO, "Casino")
{
    m_FirstJob = JOB_CASINOMANAGER;
    m_LastJob = JOB_CASINOSTRIPPER;
    m_MatronJob = JOB_CASINOMANAGER;
}

bool sCasino::offers_job(JOBS job) const {
    // the casino has its own staff, and shares the cleaners, guards, advertisers and hosts with the brothel
    switch (job) {
        case JOB_RECRUITER:
        case JOB_RESTING:
        case JOB_CLEANING:
        case JOB_SECURITY:
        case JOB_ADVERTISING:
        case JOB_CUSTOMERSERVICE:
            return true;
        default:
            return job >= m_FirstJob && job <= m_LastJob;
    }
}

void sCasino::auto_assign_job(sGirl& target, std::stringstream& message, bool is_night)
{
    // the manager first fills the tables, then the bar, then the stage
    message << "The Casino Manager assigns " << target.FullName() << " to ";
    struct sStep { JOBS Job; int PerGirls; const char* Text; };
    static const sStep steps[] = {
            {JOB_CLEANING, 20, "clean the casino."},
            {JOB_DEALER, 4, "deal at the tables."},
            {JOB_BARMAID, 8, "work at the bar."},
            {JOB_BOOKMAKER, 8, "take the bets on the arena."},
            {JOB_WAITRESS, 8, "wait on the tables."},
            {JOB_ENTERTAINMENT, 10, "entertain the guests."},
    };
    for (const auto& step : steps) {
        if (num_girls_on_job(step.Job, is_night) < std::max(1, num_girls() / step.PerGirls)) {
            target.m_DayJob = target.m_NightJob = step.Job;
            message << step.Text;
            return;
        }
    }
    target.m_DayJob = target.m_NightJob = JOB_DEALER;
    message << "deal at the tables.";
}

cBuilding::sCustomerDraw sCasino::customer_draw(JOBS job) const {
    switch (job) {
        case JOB_DEALER:
            // stage 2c: playing on credit brings a fifth more players
            return {play_on_credit() ? 3.6 : 3.0, false};
        case JOB_BOOKMAKER:
            // who has put gold on a fight stays for a game
            return {m_Book.High ? bets::HIGH_GUESTS : bets::LOW_GUESTS, true};
        case JOB_BARMAID:
        case JOB_WAITRESS:
        case JOB_SINGER:
        case JOB_PIANO:
        case JOB_BARCOOK:
        case JOB_ENTERTAINMENT:
        case JOB_XXXENTERTAINMENT:
        case JOB_CASINOSTRIPPER:
            return {2.0, true};
        default:
            // the escort keeps one guest company, the manager and the support jobs bring none
            return {};
    }
}

void sCasino::OnEndShift(bool is_night) {
    sBrothel::OnEndShift(is_night);
    if (m_Support.empty()) return;
    int total = 0;
    std::string parts;
    for (const auto& entry : m_Support) {
        total += entry.second;
        parts += (parts.empty() ? "" : ", ") + std::string(get_job_name(entry.first)) + " +" + std::to_string(entry.second);
    }
    AddMessage(std::string(is_night ? "Night" : "Day") + " shift: the shows and the service brought " +
               std::to_string(total) + " gold at the gambling tables (" + parts + ").", EEventType::EVENT_BUILDING);
    m_Support.clear();
}

void sCasino::OnEndWeek() {
    sBrothel::OnEndWeek();
    bets::settle(*this);
}

void sCasino::save_xml(tinyxml2::XMLElement& root) const {
    sBrothel::save_xml(root);
    m_Book.save(root);
}

void sCasino::load_xml(const tinyxml2::XMLElement& root) {
    sBrothel::load_xml(root);
    m_Book.load(root);
}

namespace {
    /// She writes down the bets of the town on the fights of the arena.
    class BookmakerJob : public cBasicJob {
    public:
        BookmakerJob() : cBasicJob(JOB_BOOKMAKER, "Bookmaker.xml") {}

        void DoWork(cGirlShift& shift) const override {
            auto* casino = dynamic_cast<sCasino*>(&shift.building());
            const double writes = bets::writes(shift.performance());
            if (casino) casino->book().Room += writes;
            shift.add_text("work");
            shift.add_literal(" ");
            add_performance_text(shift);
            shift.add_literal(" She could write down bets of " + std::to_string(int(writes)) + " gold.");
            shift.data().EventImage = EImageBaseType::CARD;
        }
    };
}

void RegisterCasinoJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<BookmakerJob>());
}

namespace casino {
    double mood(const cBuilding& building, bool is_night) {
        if (building.type() != BuildingType::CASINO) return 1.0;
        int kinds = 0;
        for (JOBS job : {JOB_SINGER, JOB_PIANO, JOB_ENTERTAINMENT, JOB_XXXENTERTAINMENT}) {
            if (building.num_girls_on_job(job, is_night) > 0) ++kinds;
        }
        return 1.0 + 0.1 * std::min(3, kinds);
    }

    bool is_support(JOBS job) {
        switch (job) {
            case JOB_SINGER:
            case JOB_PIANO:
            case JOB_ENTERTAINMENT:
            case JOB_XXXENTERTAINMENT:
            case JOB_CASINOSTRIPPER:
            case JOB_BARCOOK:
            case JOB_WAITRESS:
                return true;
            default:
                return false;
        }
    }

    int tables(const cBuilding& building, bool is_night) {
        return std::min(MAX_TABLES, building.num_girls_on_job(JOB_DEALER, is_night));
    }

    int support_income(const cBuilding& building, JOBS job, double performance, bool is_night) {
        if (building.type() != BuildingType::CASINO || !is_support(job)) return 0;
        const int girls = std::max(1, building.num_girls_on_job(job, is_night));
        return int(SUPPORT_PER_TABLE * tables(building, is_night) * std::max(0.0, std::min(2.0, performance / 100)) /
                   girls);
    }

    void support(cGirlShift& shift, JOBS job) {
        auto* casino = dynamic_cast<sCasino*>(&shift.building());
        if (!casino) return;
        const int num_tables = tables(*casino, shift.is_night_shift());
        if (num_tables == 0) {
            shift.data().EventMessage << "\nThere was no dealer on duty, so no players stayed at the tables because of "
                                      << "her. With a dealer, ${name} would bring gold there too.\n";
            return;
        }
        const int gold = support_income(*casino, job, shift.performance(), shift.is_night_shift());
        if (gold <= 0) return;
        shift.data().Earnings += gold;
        casino->note_support(job, gold);
        shift.data().EventMessage << "\nBecause of ${name}, the players stayed longer at "
                                  << (num_tables == 1 ? std::string("the gambling table")
                                                      : "the " + std::to_string(num_tables) + " gambling tables")
                                  << ": +" << gold << " gold.\n";
    }

    double bar_spending(const cBuilding& building, bool is_night) {
        if (building.type() != BuildingType::CASINO) return 1.0;
        int kinds = 0;
        for (JOBS job : {JOB_WAITRESS, JOB_BARCOOK}) {
            if (building.num_girls_on_job(job, is_night) > 0) ++kinds;
        }
        return mood(building, is_night) + 0.1 * kinds;
    }
}
