/*
 * Tests for stage 2a of the rebuild (see CHANGES.md and the study of the jobs and buildings): free time, the
 * customers a brothel attracts, the casino, the merged jobs, the clinic, the school and the workshop.
 */

#include <cctype>
#include <sstream>
#include <memory>
#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "jobs/FreeTime.h"
#include "character/cPlayer.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/cCustomers.h"
#include "cGold.h"
#include "buildings/house/Onboarding.h"
#include "buildings/src/school/cSchool.h"
#include "buildings/src/workshop/cWorkshop.h"
#include "Inventory.h"
#include <vector>
#include <utility>

namespace {
    /// Not a random girl: random traits could make her refuse work or run away.
    std::shared_ptr<sGirl> plain_girl(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 50);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }
}

TEST_CASE("free time no longer trains a girl faster than work") {
    test_game::sHeadlessGame game;
    auto* house = g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    REQUIRE(house);
    auto girl = plain_girl(*house, JOB_RESTING);
    REQUIRE(girl->level() == 0);
    for (int week = 0; week < 10; ++week) g_Game->NextWeek();
    // 20 shifts of 5 experience reach level 1 at most. It used to be 101 a shift: level 5 after ten weeks.
    CHECK(FREE_TIME_EXPERIENCE == 5);
    CHECK(girl->level() <= 1);
}

namespace {
    /// The customers a brothel attracts for one night shift with these girls, without fame, advertising or dirt.
    int night_customers(const std::vector<std::pair<JOBS, int>>& staff) {
        test_game::sHeadlessGame game;
        auto& brothel = *game.brothel;
        brothel.m_NumRooms = 50;
        for (auto [job, count] : staff) {
            for (int i = 0; i < count; ++i) plain_girl(brothel, job);
        }
        brothel.m_Fame = 0;
        brothel.m_AdvertisingBudget = 0;
        brothel.m_Filthiness = 0;
        g_Game->customers().GenerateCustomers(brothel, true);
        return g_Game->GetNumCustomers();
    }
}

TEST_CASE("the services bring the customers, not the girls who live in the brothel (the study's example)") {
    // a whore brings the customers she can take: a plain girl (no looks, charm or fame) takes 2, as in the study
    // 8 whores: 1 + 8 x 2
    CHECK(night_customers({{JOB_WHOREBROTHEL, 8}}) == 17);
    // 5 whores, a masseuse, a stripper and a barmaid: 1 + 6 x 2 + 2 + 2 = 17, and four kinds of service add 30 %
    CHECK(night_customers({{JOB_WHOREBROTHEL, 5}, {JOB_MASSEUSE, 1}, {JOB_BROTHELSTRIPPER, 1},
                           {JOB_BROTHELBARMAID, 1}}) == 22);
    // 2 whores and 6 barmaids: the barmaids bring 2, 1, 0.5 and then nobody; two kinds add 10 %
    CHECK(night_customers({{JOB_WHOREBROTHEL, 2}, {JOB_BROTHELBARMAID, 6}}) == 9);
    // girls on free time, the cleaners and the street whores bring nobody into the brothel
    CHECK(night_customers({{JOB_RESTING, 6}, {JOB_CLEANING, 2}, {JOB_WHORESTREETS, 2}}) == 1);
}

TEST_CASE("a whore brings as many customers as she can take, by day as at night") {
    for (bool night : {false, true}) {
        test_game::sHeadlessGame game;
        auto& brothel = *game.brothel;
        auto girl = plain_girl(brothel, JOB_WHOREBROTHEL);
        girl->set_stat(STAT_BEAUTY, 100);
        girl->set_stat(STAT_CHARISMA, 100);
        girl->set_stat(STAT_CONSTITUTION, 100);
        const int takes = cGirls::customers_per_shift(girl->beauty(), girl->charisma(), girl->fame(),
                                                      girl->constitution());
        REQUIRE(takes == 6);
        brothel.m_Fame = 0;
        brothel.m_AdvertisingBudget = 0;
        brothel.m_Filthiness = 0;
        g_Game->customers().GenerateCustomers(brothel, night);
        CHECK(g_Game->GetNumCustomers() == 1 + takes);
    }
}

TEST_CASE("a barmaid serves at most ten customers a shift: without customers she has her regulars") {
    // what she made over eight weeks (two left too much to the dice), from the pay summaries of her shifts
    // ("... made 35 ...")
    auto barmaid_earnings = [](int fame, bool& told) {
        test_game::sHeadlessGame game;
        auto& casino = game.casino();
        auto girl = plain_girl(casino, JOB_BARMAID);
        int total = 0;
        for (int week = 0; week < 8; ++week) {
            casino.m_Fame = fame;
            girl->set_skill_direct(SKILL_SERVICE, 60);
            girl->set_stat(STAT_CHARISMA, 60);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_HAPPINESS, 100);
            g_Game->NextWeek();
            auto& events = girl->GetEvents();
            for (int i = 0; i < events.GetNumEvents(); ++i) {
                const auto& text = events.GetMessage(i).GetMessage();
                if (text.find("Only ") != std::string::npos && text.find("customers came this shift") != std::string::npos)
                    told = true;
                auto at = text.find(" made ");
                if (at == std::string::npos || at + 6 >= text.size() || !std::isdigit((unsigned char)text[at + 6]))
                    continue;
                total += std::stoi(text.substr(at + 6));
            }
        }
        return total;
    };
    // alone in the casino she draws 2 customers at night and 1.5 by day: she earns what her regulars bring, three
    // quarters of what she can, and the summary of her shift says so
    bool told_empty = false, told_full = false;
    int empty = barmaid_earnings(0, told_empty);
    // a famous casino brings 25 customers a shift more: she serves her full ten
    int full = barmaid_earnings(100, told_full);
    CHECK(empty > 0);
    CHECK(full > empty);
    CHECK(full < 2 * empty);
    CHECK(told_empty);
    CHECK_FALSE(told_full);
}

TEST_CASE("the street has customers of its own, poorer ones, and does not need the brothel's") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    auto girl = plain_girl(brothel, JOB_WHORESTREETS);
    girl->set_status(STATUS_SLAVE);
    for (auto skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX, SKILL_FOOTJOB,
                       SKILL_GROUP, SKILL_LESBIAN, SKILL_BDSM, SKILL_STRIP}) {
        girl->set_skill_direct(skill, 50);
    }
    girl->set_stat(STAT_BEAUTY, 60);
    girl->set_stat(STAT_CHARISMA, 60);
    girl->set_stat(STAT_CONSTITUTION, 60);
    girl->set_stat(STAT_DIGNITY, -50);
    girl->set_stat(STAT_LIBIDO, 80);
    int seen = 0;
    for (int week = 0; week < 2; ++week) {
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        brothel.m_Fame = 0;
        g_Game->NextWeek();
        auto& events = girl->GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            const auto& text = events.GetMessage(i).GetMessage();
            auto at = text.find(" saw ");
            if (at == std::string::npos || !std::isdigit((unsigned char)text[at + 5])) continue;
            seen += std::stoi(text.substr(at + 5));
        }
    }
    // the brothel draws a single customer a shift (she brings none into it), but the street gives her 2 to 5
    CHECK(seen >= 6);
    // her fame does not count for the brothel
    girl->set_stat(STAT_FAME, 90);
    g_Game->NextWeek();
    CHECK(brothel.m_Fame < 50);
}

TEST_CASE("the clinic: a therapy is paid when it starts, and an idle doctor treats the townsfolk") {
    test_game::sHeadlessGame game;
    auto& clinic = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
    clinic.m_NumRooms = 20;
    auto doctor = plain_girl(clinic, JOB_DOCTOR);
    doctor->set_stat(STAT_INTELLIGENCE, 80);
    doctor->set_skill_direct(SKILL_MEDICINE, 80);

    SUBCASE("without patients the doctor earns 20 to 40 gold a patient from the town") {
        g_Game->NextWeek();
        auto& events = doctor->GetEvents();
        bool treated = false;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find("of the townsfolk and earned the clinic") != std::string::npos) treated = true;
        }
        CHECK(treated);
    }
    SUBCASE("therapy costs 150 gold, paid once") {
        auto counselor = plain_girl(clinic, JOB_COUNSELOR);
        auto patient = plain_girl(clinic, JOB_THERAPY);
        patient->gain_trait("Nervous");
        g_Game->gold().cheat();
        bool paid = false;
        for (int week = 0; week < 2; ++week) {
            g_Game->NextWeek();
            auto& events = patient->GetEvents();
            for (int i = 0; i < events.GetNumEvents(); ++i) {
                const auto& text = events.GetMessage(i).GetMessage();
                if (text.find("You paid 150 gold for the therapy") != std::string::npos) {
                    CHECK_FALSE(paid);    // once, not every week
                    paid = true;
                }
            }
        }
        CHECK(paid);
    }
}

TEST_CASE("the temple takes a donation once a week: 25 gold a point up to 200, then 50") {
    CHECK(IGame::temple_disposition(50) == 2);
    CHECK(IGame::temple_disposition(200) == 8);
    CHECK(IGame::temple_disposition(500) == 14);

    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    g_Game->player().disposition(-g_Game->player().disposition());
    g_Game->player().suspicion(50 - g_Game->player().suspicion());
    const long gold = g_Game->gold().ival();
    const int suspicion = g_Game->player().suspicion();
    REQUIRE(g_Game->CanDonateToTemple());
    CHECK(g_Game->DonateToTemple(500) == 14);
    CHECK(g_Game->gold().ival() == gold - 500);
    // the game damps every change of disposition and suspicion towards the ends of the scale (half of it at 0)
    CHECK(g_Game->player().disposition() == 7);
    CHECK(g_Game->player().suspicion() < suspicion);
    // once a week
    CHECK_FALSE(g_Game->CanDonateToTemple());
    CHECK(g_Game->DonateToTemple(200) == 0);
    CHECK(g_Game->gold().ival() == gold - 500);
    g_Game->NextWeek();
    CHECK(g_Game->CanDonateToTemple());
}

TEST_CASE("the house: a mistress teaches four girls the basics of the sex skills, up to 30") {
    test_game::sHeadlessGame game;
    auto& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
    const SKILLS sex_skills[] = {SKILL_NORMALSEX, SKILL_ANAL, SKILL_BDSM, SKILL_BEASTIALITY, SKILL_FOOTJOB,
                                 SKILL_HANDJOB, SKILL_LESBIAN, SKILL_TITTYSEX, SKILL_ORALSEX, SKILL_GROUP,
                                 SKILL_PERFORMANCE, SKILL_STRIP};
    auto mistress = plain_girl(house, JOB_MISTRESS);
    for (auto stat : {STAT_SPIRIT, STAT_CHARISMA, STAT_CONSTITUTION, STAT_CONFIDENCE}) mistress->set_stat(stat, 100);
    for (auto skill : sex_skills) mistress->set_skill_direct(skill, 80);
    REQUIRE(mistress->job_performance(JOB_MISTRESS, false) > 100);

    auto count = [](const sGirl& girl, const std::string& part) {
        int found = 0;
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(part) != std::string::npos) ++found;
        }
        return found;
    };
    auto sex_skill_sum = [&](const sGirl& girl) {
        int sum = 0;
        for (auto skill : sex_skills) sum += girl.get_skill(skill);
        return sum;
    };

    SUBCASE("four students a shift; the fifth practises alone") {
        std::vector<std::shared_ptr<sGirl>> students;
        for (int i = 0; i < 5; ++i) {
            auto student = plain_girl(house, JOB_TRAINING);
            // below 10 the weekly decay of skills does not touch them
            for (auto skill : sex_skills) student->set_skill_direct(skill, 5);
            student->enjoyment(EActivity::FUCKING, -student->enjoyment(EActivity::FUCKING));
            student->enjoyment(EActivity::TEASING, -student->enjoyment(EActivity::TEASING));
            students.push_back(student);
        }
        g_Game->NextWeek();
        int alone = 0, gained = 0, used_to_it = 0;
        for (auto& student : students) {
            alone += count(*student, "no Mistress available");
            gained += sex_skill_sum(*student) - 12 * 5;
            used_to_it += student->enjoyment(EActivity::FUCKING) + student->enjoyment(EActivity::TEASING);
        }
        CHECK(alone == 2);      // one in each shift
        // with her: 1-2 points, +1 for a mistress above 100, so 2-3 a shift; alone 1 a shift
        CHECK(gained >= 8 * 2 + 2);
        CHECK(gained <= 8 * 3 + 2);
        CHECK(used_to_it == 8);  // +1 a shift with the mistress
    }
    SUBCASE("nothing above 30: then she learns by working") {
        auto student = plain_girl(house, JOB_TRAINING);
        // experienced enough that all her skill caps are above 30
        student->set_stat(STAT_LEVEL, 5);
        for (auto stat : {STAT_STRENGTH, STAT_CONSTITUTION, STAT_AGILITY, STAT_CONFIDENCE}) student->set_stat(stat, 50);
        for (auto skill : sex_skills) student->set_skill_direct(skill, onboarding::SKILL_CAP);
        for (auto skill : sex_skills) {
            INFO(std::string(get_skill_name(skill)));
            REQUIRE(g_Game->get_skill_cap(skill, *student) >= onboarding::SKILL_CAP);
        }
        g_Game->NextWeek();
        CHECK(count(*student, "nothing more to teach") == 2);
        CHECK(sex_skill_sum(*student) <= 12 * onboarding::SKILL_CAP);
        // one point below: she gets it back, never more
        for (auto skill : sex_skills) student->set_skill_direct(skill, onboarding::SKILL_CAP - 1);
        g_Game->NextWeek();
        for (auto skill : sex_skills) CHECK(student->get_skill(skill) <= onboarding::SKILL_CAP);
    }
    SUBCASE("a girl without experience learns only up to her skill caps, 20 to 25 at level 0") {
        auto student = plain_girl(house, JOB_TRAINING);
        REQUIRE(student->level() == 0);
        // some caps depend on other skills, so fill them up twice
        for (int pass = 0; pass < 2; ++pass) {
            for (auto skill : sex_skills) {
                student->set_skill_direct(skill, std::min(onboarding::SKILL_CAP, g_Game->get_skill_cap(skill, *student)));
            }
        }
        const int before = sex_skill_sum(*student);
        g_Game->NextWeek();
        CHECK(count(*student, "needs more experience") == 2);
        CHECK(sex_skill_sum(*student) <= before);
    }
}

namespace {
    /// how many of the girl's events of last week contain this text
    int events_with(const sGirl& girl, const std::string& part) {
        int found = 0;
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(part) != std::string::npos) ++found;
        }
        return found;
    }

    template<class T>
    cBuilding& add_building(const char* name) {
        auto& building = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new T()));
        building.m_NumRooms = 20;
        building.set_name(name);
        return building;
    }
}

TEST_CASE("the school: a teacher teaches four students up to her own value; without one a tutor comes for 25 gold") {
    // its own dice: what five students learn in a week is a matter of chance (below 10 points in 7 of 300 weeks), so
    // the test must not depend on the tests that ran before it
    g_Dice.seed(21u);
    test_game::sHeadlessGame game;
    auto& school = add_building<sSchool>("Test School");
    g_Game->gold().misc_credit(10000);

    auto student = [&](int value) {
        auto girl = plain_girl(school, JOB_COURSE_STAGE);
        girl->set_stat(STAT_AGILITY, value);
        girl->set_stat(STAT_BEAUTY, value);
        girl->set_skill_direct(SKILL_PERFORMANCE, value);
        return girl;
    };
    // the stage course: agility and beauty do not drift during the week (refinement and confidence do, with your
    // disposition), so what she has is what she learned
    auto learned = [](const sGirl& girl, int before) {
        return girl.get_stat(STAT_AGILITY) + girl.get_stat(STAT_BEAUTY) - 2 * before;
    };
    // her trade
    auto trade = [](const sGirl& girl, int before) { return girl.get_skill(SKILL_PERFORMANCE) - before; };
    // she has learned nothing of it; a skill can fall by one in any week
    auto no_trade = [&](const sGirl& girl, int before) { return trade(girl, before) == 0 || trade(girl, before) == -1; };
    auto knows = [](sGirl& teacher, int value) {
        for (auto stat : {STAT_AGILITY, STAT_BEAUTY, STAT_INTELLIGENCE}) teacher.set_stat(stat, value);
        teacher.set_skill_direct(SKILL_PERFORMANCE, value);
    };

    SUBCASE("four students a shift with the teacher, the fifth with a tutor") {
        auto teacher = plain_girl(school, JOB_TEACHER);
        knows(*teacher, 90);
        std::vector<std::shared_ptr<sGirl>> students;
        for (int i = 0; i < 5; ++i) students.push_back(student(30));
        g_Game->NextWeek();
        int tutored = 0, total = 0, trades = 0;
        for (auto& girl : students) {
            tutored += events_with(*girl, "hired a tutor");
            const int gain = learned(*girl, 30);
            CHECK(gain >= 0);
            CHECK(gain <= 2 * 2 * 5);   // 2-3 of each a shift, +1 if she is quick, +1 if she excels
            total += gain;
            CHECK(trade(*girl, 30) >= 0);
            CHECK(trade(*girl, 30) <= 2 * 7);   // 4-5 a shift, with the same exceptions
            trades += trade(*girl, 30);
        }
        CHECK(tutored == 2);            // one a shift
        CHECK(total >= 28);             // 10 lessons, a tenth of them lost to daydreams
        CHECK(trades >= 28);
    }
    SUBCASE("the tutor teaches up to 60") {
        auto girl = student(60);
        g_Game->NextWeek();
        CHECK(events_with(*girl, "The tutor has nothing more to teach") == 2);
        CHECK(learned(*girl, 60) == 0);
        CHECK(no_trade(*girl, 60));
    }
    SUBCASE("a teacher teaches up to her own value") {
        auto teacher = plain_girl(school, JOB_TEACHER);
        knows(*teacher, 50);
        auto girl = student(50);
        g_Game->NextWeek();
        CHECK(events_with(*girl, "has nothing more to teach") == 2);
        CHECK(learned(*girl, 50) == 0);
        CHECK(no_trade(*girl, 50));
    }
    SUBCASE("without the gold for a tutor, no lesson") {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        auto girl = student(30);
        g_Game->NextWeek();
        CHECK(events_with(*girl, "could not pay a tutor") == 2);
        CHECK(learned(*girl, 30) == 0);
        CHECK(no_trade(*girl, 30));
    }
    SUBCASE("above 70 she learns half as fast") {
        auto teacher = plain_girl(school, JOB_TEACHER);
        knows(*teacher, 100);
        auto girl = student(80);
        g_Game->NextWeek();
        CHECK(events_with(*girl, "hired a tutor") == 0);
        CHECK(learned(*girl, 80) <= 2 * 2 * 3);     // 1-2 of each a shift, +1 if she excels
        CHECK(trade(*girl, 80) <= 2 * 4);
    }
}

TEST_CASE("the workshop: a seller sells what the craftswomen make, without her it goes to your inventory") {
    test_game::sHeadlessGame game;
    auto& workshop = add_building<sWorkshop>("Test Workshop");
    g_Game->gold().misc_credit(100000);
    auto smith = plain_girl(workshop, JOB_BLACKSMITH);
    smith->set_skill_direct(SKILL_CRAFTING, 100);
    for (auto stat : {STAT_INTELLIGENCE, STAT_STRENGTH, STAT_CONSTITUTION, STAT_AGILITY}) smith->set_stat(stat, 100);
    smith->set_stat(STAT_MANA, 100);
    const int items_before = g_Game->player().inventory().get_num_items();

    SUBCASE("without a seller, the goods go to your inventory") {
        g_Game->NextWeek();
        CHECK(g_Game->player().inventory().get_num_items() > items_before);
        CHECK(events_with(*smith, " sold it") + events_with(*smith, " sold them") == 0);
    }
    SUBCASE("with a seller, they are sold and the workshop shows the money") {
        auto seller = plain_girl(workshop, JOB_SELLER);
        for (auto stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_CONFIDENCE}) seller->set_stat(stat, 100);
        seller->set_skill_direct(SKILL_SERVICE, 100);
        g_Game->NextWeek();
        CHECK(g_Game->player().inventory().get_num_items() == items_before);
        CHECK(events_with(*smith, seller->FullName() + " sold") >= 1);
        CHECK(workshop.m_Finance.total_earned() > 0);
    }
}

TEST_CASE("the school and the workshop give their jobs to new girls") {
    test_game::sHeadlessGame game;
    auto& school = add_building<sSchool>("Test School");
    auto& workshop = add_building<sWorkshop>("Test Workshop");
    std::stringstream message;
    auto girl = plain_girl(school, JOB_RESTING);
    school.auto_assign_job(*girl, message, false);
    CHECK(girl->m_DayJob >= JOB_TEACHER);
    CHECK(girl->m_DayJob <= JOB_COURSE_CRAFTS);
    auto crafter = plain_girl(workshop, JOB_RESTING);
    workshop.auto_assign_job(*crafter, message, false);
    CHECK(crafter->m_DayJob >= JOB_BLACKSMITH);
    CHECK(crafter->m_DayJob <= JOB_SELLER);
}
