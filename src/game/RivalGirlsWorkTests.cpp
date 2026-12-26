/*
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

// The study of 25 December (Martin's decision): the girls of a rival have a job, the whore of its brothel, and the
// work makes them better by the rules that make the girls of the player better, with fewer customers (so more
// slowly: rival_girls::CUSTOMERS_PERCENT); and a new rival starts with half the girls it had, for it fills its rooms
// as the player does.

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGirls.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Establishment.h"
#include "RivalGirls.h"
#include "cGangManager.hpp"
#include "character/cCustomers.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"

extern cRng g_Dice;

using establishment::EClass;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        g_Game->gang_manager().set_businesses(districts::Counts{});
    }

    constexpr std::array<SKILLS, 10> SEX_SKILLS = {SKILL_ANAL, SKILL_BDSM, SKILL_NORMALSEX, SKILL_BEASTIALITY,
                                                   SKILL_GROUP, SKILL_LESBIAN, SKILL_ORALSEX, SKILL_TITTYSEX,
                                                   SKILL_HANDJOB, SKILL_FOOTJOB};

    int sex_skills(const sGirl& girl) {
        int total = 0;
        for (SKILLS skill : SEX_SKILLS) total += girl.get_base_skill(skill);
        return total;
    }
    void rivals_week() {
        rivals().Update(g_Game->gang_manager().businesses());
    }

    /// The skills and the experience a customer can give her: the points a skill cannot hold turn into experience.
    int learned(const sGirl& girl) {
        int total = girl.exp();
        for (SKILLS skill : SkillsRange) total += girl.get_base_skill(skill);
        return total;
    }

    int price_of(sGirl& girl) { return g_Game->tariff().slave_buy_price(girl); }
}

TEST_CASE("rival girls' work: a new rival starts with half the girls it had, and each has the job of a whore") {
    g_Dice.seed(101u);
    test_game::sHeadlessGame game;
    CHECK(rival_girls::start_girls(EClass::DIVE) == 6);
    CHECK(rival_girls::start_girls(EClass::TOWNHOUSE) == 9);
    CHECK(rival_girls::start_girls(EClass::SALON) == 12);
    rivals().CreateStartingRivals();
    REQUIRE(rivals().GetNumRivals() == 4);
    for (auto& rival : rivals().GetRivals()) {
        CHECK(rival->num_girls() == rival_girls::start_girls(rival->m_Class));
        // it has the rooms to grow into
        CHECK(rival->max_girls() >= 2 * rival->num_girls());
        rival->m_Girls.visit([&](const sGirl& girl) {
            CHECK(girl.m_DayJob == JOB_WHOREBROTHEL);
            CHECK(girl.m_NightJob == JOB_WHOREBROTHEL);
        });
    }
}

TEST_CASE("rival girls' work: the customers ask a rival's girl for what they ask a girl of the player") {
    g_Dice.seed(102u);
    for (int i = 0; i < 500; ++i) {
        const auto woman = sCustomer::wishes(true, false);
        CHECK((woman.first == SKILL_LESBIAN || woman.first == SKILL_BDSM || woman.first == SKILL_BEASTIALITY));
        CHECK(woman.first != woman.second);
        const auto group = sCustomer::wishes(false, true);
        CHECK((group.first == SKILL_GROUP || group.first == SKILL_STRIP));
        CHECK((group.second == SKILL_GROUP || group.second == SKILL_STRIP));
        CHECK(group.first != group.second);
        const auto man = sCustomer::wishes(false, false);
        CHECK(man.first != SKILL_LESBIAN);
        CHECK(man.first != SKILL_GROUP);
        CHECK(man.first != man.second);
    }
}

TEST_CASE("rival girls' work: what a customer teaches a girl, and the fame he brings her") {
    g_Dice.seed(103u);
    test_game::sHeadlessGame game;
    // the fame by how happy he leaves: 0 to 3
    CHECK(cGirls::fame_from_customer(0) == 0);
    CHECK(cGirls::fame_from_customer(33) == 0);
    CHECK(cGirls::fame_from_customer(34) == 1);
    CHECK(cGirls::fame_from_customer(67) == 2);
    CHECK(cGirls::fame_from_customer(100) == 3);

    auto girl = rival_girls::new_girl(EClass::DIVE, true);
    REQUIRE(girl);
    // her skill in the act, her fame, her service and her charm make him happy
    CHECK(cGirls::service_happiness(*girl, SKILL_ORALSEX) ==
          (girl->get_skill(SKILL_ORALSEX) - 50) / 5 + girl->fame() / 10 + girl->service() / 10 +
          (girl->charisma() - 50) / 10);
    const int before_fame = cGirls::service_happiness(*girl, SKILL_ORALSEX);
    girl->set_stat(STAT_FAME, girl->get_base_stat(STAT_FAME) + 40);
    CHECK(cGirls::service_happiness(*girl, SKILL_ORALSEX) == before_fame + 4);

    // one man: the skill of the act (1 to 5 points, 1 to 6 from the first of the shift) and experience
    for (int i = 0; i < 20; ++i) {
        const int before = learned(*girl);
        cGirls::customer_teaches(*girl, SKILL_HANDJOB, i == 0);
        CHECK(learned(*girl) >= before + 2);
        CHECK(learned(*girl) <= before + 6 + 3 + 15);
    }
    // a group teaches her many things a little, and group sex the most
    const int before = learned(*girl);
    cGirls::customer_teaches(*girl, SKILL_GROUP, false);
    CHECK(learned(*girl) >= before + 2 + 2 + 1);
}

TEST_CASE("rival girls' work: a week of work makes a rival's girl better") {
    g_Dice.seed(104u);
    test_game::sHeadlessGame game;
    auto girl = rival_girls::new_girl(EClass::DIVE, true);
    REQUIRE(girl);
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;       // as a girl of an older save
    const int skills = sex_skills(*girl), fame = girl->fame(), known = girl->m_NumCusts, level = girl->level();
    const double performance = rival_girls::performance(*girl);
    int served = 0, levels = 0;
    for (int week = 0; week < 10; ++week) {
        const auto result = rival_girls::work_week(*girl);
        CHECK(result.Customers >= 0);
        CHECK(result.Customers <= rival_girls::SHIFTS * 8);     // the most a girl takes in a shift
        CHECK(result.Levels >= 0);
        served += result.Customers;
        levels += result.Levels;
        // the rules write for the player about his own girls: nothing of it stays with her
        CHECK(girl->GetEvents().GetNumEvents() == 0);
    }
    // the job
    CHECK(girl->m_DayJob == rival_girls::JOB);
    CHECK(girl->m_NightJob == rival_girls::JOB);
    // about two customers a week, and each man of a group counts among the customers she has had
    CHECK(served >= 10);
    CHECK(served <= 40);
    CHECK(girl->m_NumCusts >= known + served);
    CHECK(girl->m_NumCusts_old == girl->m_NumCusts);
    // what they taught her
    CHECK(sex_skills(*girl) >= skills + 12);
    CHECK(girl->fame() > fame);
    CHECK(girl->level() == level + levels);
    CHECK(rival_girls::performance(*girl) > performance);
}

TEST_CASE("rival girls' work: two of ten customers she can take come to her") {
    CHECK(rival_girls::CUSTOMERS_PERCENT == 20);
    g_Dice.seed(105u);
    test_game::sHeadlessGame game;
    auto girl = rival_girls::new_girl(EClass::SALON, true);
    REQUIRE(girl);
    // as many as a girl can take, so that the week changes nothing about it
    for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_FAME, STAT_CONSTITUTION}) girl->set_stat(stat, 100);
    double expected = 0;
    int served = 0;
    for (int week = 0; week < 100; ++week) {
        const int can_take = cGirls::customers_per_shift(girl->beauty(), girl->charisma(), girl->fame(),
                                                         girl->constitution());
        expected += rival_girls::SHIFTS * can_take * rival_girls::CUSTOMERS_PERCENT / 100.0;
        const auto result = rival_girls::work_week(*girl);
        CHECK(result.Customers <= rival_girls::SHIFTS * can_take);
        served += result.Customers;
    }
    CHECK(served >= expected * 0.9);
    CHECK(served <= expected * 1.1);
}

TEST_CASE("rival girls' work: a virgin does not stay one, the work becomes a habit and experience brings levels") {
    g_Dice.seed(106u);
    test_game::sHeadlessGame game;
    SUBCASE("a virgin") {
        auto girl = rival_girls::new_girl(EClass::DIVE, true);
        REQUIRE(girl);
        girl->gain_trait(traits::VIRGIN);
        REQUIRE(is_virgin(*girl));
        for (int week = 0; week < 8; ++week) rival_girls::work_week(*girl);
        CHECK_FALSE(is_virgin(*girl));
    }
    SUBCASE("the habit of work, as in the player's houses: 2 a week below 25, nothing from 90") {
        auto girl = rival_girls::new_girl(EClass::DIVE, true);
        REQUIRE(girl);
        girl->set_stat(STAT_OBEDIENCE, 10);
        rival_girls::work_week(*girl);
        CHECK(girl->get_base_stat(STAT_OBEDIENCE) == 12);
        girl->set_stat(STAT_OBEDIENCE, 95);
        rival_girls::work_week(*girl);
        CHECK(girl->get_base_stat(STAT_OBEDIENCE) == 95);
    }
    SUBCASE("levels") {
        auto girl = rival_girls::new_girl(EClass::DIVE, true);
        REQUIRE(girl);
        const int level = girl->level();
        girl->set_stat(STAT_EXP, 600);
        const auto result = rival_girls::work_week(*girl);
        CHECK(result.Levels >= 2);
        CHECK(girl->level() == level + result.Levels);
        CHECK(girl->GetEvents().GetNumEvents() == 0);
    }
}

TEST_CASE("rival girls' work: the girls of a rival work in its week, and the ones who join it get the job") {
    g_Dice.seed(107u);
    test_game::sHeadlessGame game;
    empty_town();
    // a quiet rival: no gangs and no businesses, so that nothing but its house happens
    cRival& rival = rivals().CreateRival(EClass::TOWNHOUSE, "brothel_2", 20000, 0, 9, 0);
    REQUIRE(rival.num_girls() == 9);
    // a girl who joins it later
    rivals().give_girl(rival, rival_girls::new_girl(EClass::TOWNHOUSE, true));
    // and a girl of a save from before the study, who has no job yet
    auto old_girl = rival_girls::new_girl(EClass::TOWNHOUSE, true);
    REQUIRE(old_girl);
    old_girl->m_DayJob = old_girl->m_NightJob = JOB_RESTING;
    sGirl* old_one = old_girl.get();
    rival.m_Girls.AddGirl(std::move(old_girl));
    REQUIRE(rival.num_girls() == 11);
    for (int i = 0; i < rival.num_girls(); ++i) {
        if (rival.m_Girls.get_girl(i) != old_one) CHECK(rival.m_Girls.get_girl(i)->m_DayJob == rival_girls::JOB);
    }

    // what each of them is at the start
    struct sBefore { double Performance; int Earns; };
    std::map<const sGirl*, sBefore> before;
    rival.m_Girls.visit([&](const sGirl& girl) {
        before[&girl] = {rival_girls::performance(girl), rival_girls::weekly_income(girl, rival.m_Class)};
    });
    for (int week = 0; week < 12; ++week) rivals_week();

    // the girls of the start who are still there (its gangs bring new ones, and it may sell one)
    int stayed = 0, earned = 0, earns = 0;
    double performance = 0, now = 0;
    rival.m_Girls.visit([&](const sGirl& girl) {
        // every girl of the house has the job, the new ones too
        CHECK(girl.m_DayJob == rival_girls::JOB);
        CHECK(girl.m_NightJob == rival_girls::JOB);
        CHECK(girl.GetEvents().GetNumEvents() == 0);
        const auto found = before.find(&girl);
        if (found == before.end()) return;
        ++stayed;
        CHECK(girl.m_NumCusts > 0);
        performance += found->second.Performance;
        earned += found->second.Earns;
        now += rival_girls::performance(girl);
        earns += rival_girls::weekly_income(girl, rival.m_Class);
    });
    REQUIRE(stayed >= 8);
    // better girls, who earn the rival more
    CHECK(now / stayed >= performance / stayed + 5);
    CHECK(earns > earned);
}

TEST_CASE("rival girls' work: a year of work raises her grade and what the market pays for her") {
    g_Dice.seed(108u);
    test_game::sHeadlessGame game;
    std::vector<std::shared_ptr<sGirl>> girls;
    int price = 0, grades = 0;
    for (int i = 0; i < 12; ++i) {
        girls.push_back(rival_girls::new_girl(EClass::DIVE, true));
        REQUIRE(girls.back());
        price += price_of(*girls.back());
        grades += rival_girls::grade(*girls.back());
    }
    for (int week = 0; week < 52; ++week) {
        for (auto& girl : girls) rival_girls::work_week(*girl);
    }
    int price_now = 0, grades_now = 0;
    for (auto& girl : girls) {
        price_now += price_of(*girl);
        grades_now += rival_girls::grade(*girl);
    }
    // measured: about three times the price after a year, and most of a grade better (the girls of the player in
    // the games of the study: three and a half times the price, and a grade and a half)
    CHECK(price_now >= 5 * price / 2);
    CHECK(grades_now >= grades + 6);
}

TEST_CASE("rival girls' work measurement: two years in a rival's house" * doctest::skip()) {
    // The girls of the player in the games of the study (a cohort of whores bought at grade C and kept at work),
    // at weeks 10 / 26 / 52 / 104: performance 117 / 139 / 175 / 203, the mean of the ten sex skills 25 / 37 / 61 /
    // 86, level 0.6 / 2.7 / 5.4 / 8.6, fame 20 / 89 / 100 / 100, market price 1 370 / 2 780 / 4 770 / 6 650; they
    // served 5 customers a week at first and 7 later.
    // A rival's girl of a dive with CUSTOMERS_PERCENT 20, the mean of 60: performance 101 / 114 / 132 / 160, the
    // sex skills 22 / 31 / 42 / 60, level 0.7 / 1.8 / 3.2 / 5.2, fame 16 / 49 / 95 / 100, market price 1 181 /
    // 1 762 / 2 741 / 4 137; about two customers a week. (With 60: performance 113 / 138 / 169 / 199.)
    const char* girls_env = std::getenv("GIRLS");
    const int GIRLS = girls_env ? std::atoi(girls_env) : 60;
    g_Dice.seed(20261225u);
    test_game::sHeadlessGame game;
    for (EClass c : {EClass::DIVE, EClass::TOWNHOUSE, EClass::SALON}) {
        std::vector<std::shared_ptr<sGirl>> girls;
        for (int i = 0; i < GIRLS; ++i) girls.push_back(rival_girls::new_girl(c, i % 2 == 0));
        std::printf("\n%s: %d girls\n", establishment::class_data(c).Name, GIRLS);
        std::printf("week  perf  sex  level  fame  obed  price  custs/w  virgins   E   D   C   B   A   S\n");
        int customers = 0, last_week = 0;
        for (int week = 0; week <= 104; ++week) {
            if (week > 0) {
                for (auto& girl : girls) customers += rival_girls::work_week(*girl).Customers;
            }
            if (week != 0 && week != 10 && week != 26 && week != 52 && week != 78 && week != 104) continue;
            double perf = 0, sex = 0, level = 0, fame = 0, obed = 0, price = 0, virgins = 0;
            std::array<int, 8> grades{};
            for (auto& girl : girls) {
                perf += rival_girls::performance(*girl);
                sex += sex_skills(*girl) / 10.0;
                level += girl->level();
                fame += girl->fame();
                obed += girl->obedience();
                price += g_Game->tariff().slave_buy_price(*girl);
                virgins += is_virgin(*girl) ? 1 : 0;
                ++grades[std::max(0, std::min(7, rival_girls::grade(*girl)))];
            }
            const double n = GIRLS;
            std::printf("%4d  %4.0f  %3.0f  %5.1f  %4.0f  %4.0f  %5.0f  %7.1f  %7.0f", week, perf / n, sex / n,
                        level / n, fame / n, obed / n, price / n,
                        week > last_week ? customers / n / (week - last_week) : 0.0, virgins);
            for (int g = 1; g <= 6; ++g) std::printf(" %3d", grades[g]);
            std::printf("\n");
            customers = 0;
            last_week = week;
        }
    }
}
