/*
 * Tests for stage 2a of the rebuild (see CHANGES.md and the study of the jobs and buildings): free time, the
 * customers a brothel attracts, the casino, the merged jobs, the clinic, the school and the workshop.
 */

#include <cctype>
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

TEST_CASE("a barmaid serves at most ten customers a shift: without customers she earns little") {
    // what she made over two weeks, from the pay summaries of her shifts ("... made 35 ...")
    auto barmaid_earnings = [](int fame, bool& told) {
        test_game::sHeadlessGame game;
        auto& casino = game.casino();
        auto girl = plain_girl(casino, JOB_BARMAID);
        int total = 0;
        for (int week = 0; week < 2; ++week) {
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
    // alone in the casino she draws 2 customers at night and 1.5 by day: a fifth of what she can serve, and the
    // summary of her shift says so
    bool told_empty = false, told_full = false;
    int empty = barmaid_earnings(0, told_empty);
    // a famous casino brings 25 customers a shift more: she serves her full ten
    int full = barmaid_earnings(100, told_full);
    CHECK(full > 2 * empty);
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

    SUBCASE("without patients the doctor earns 20 to 40 gold a shift from the town") {
        g_Game->NextWeek();
        auto& events = doctor->GetEvents();
        bool treated = false;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find("treated townsfolk") != std::string::npos) treated = true;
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
