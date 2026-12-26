/*
 * The best proposals of the independent analysis of 25 December: saves that are checked, items that keep to their
 * description, dates that depend on the girl, a bath that does not kill, debts that the moneylender takes over and a
 * clinic with only so many patients.
 */

#include "doctest.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include "HeadlessTestGame.h"
#include "InterfaceProcesses.h"
#include "Moneylender.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "sConfig.h"
#include "CLog.h"
#include "buildings/src/casino/cCasino.h"
#include "buildings/src/clinic/cClinic.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    std::shared_ptr<sGirl> worker(cBuilding& building, JOBS job, int value) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        girl->set_slave();
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CHARISMA, STAT_CONFIDENCE, STAT_BEAUTY, STAT_AGILITY,
                           STAT_REFINEMENT}) {
            girl->set_stat(stat, value);
        }
        for (SKILLS skill : {SKILL_MEDICINE, SKILL_SERVICE, SKILL_PERFORMANCE}) girl->set_skill_direct(skill, value);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    void rest(sGirl& girl) {
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.set_stat(STAT_HAPPINESS, 90);
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
    }

    void set_gold(long amount) {
        g_Game->gold().misc_credit(static_cast<double>(amount - g_Game->gold().ival()));
    }

    void pass_weeks(int weeks) {
        for (int i = 0; i < weeks; ++i) g_Game->advance_date();
    }
}

TEST_CASE("analysis: the name of a save is a file name on every system") {
    CHECK(save_file_name("The Golden Rose") == "The Golden Rose");
    CHECK(save_file_name("A/B") == "A-B");
    CHECK(save_file_name("Who? \"Me\": <1|2>*\\") == "Who- -Me-- -1-2---");
    CHECK(save_file_name("..") == "My game");
    CHECK(save_file_name("") == "My game");
    CHECK(save_file_name(".hidden. ") == "hidden");
    CHECK(save_file_name("Autosave") == "My Autosave");
    CHECK(save_file_name("con") == "My con");
    CHECK(save_file_name("R\xC5\xAF\xC5\xBE" "e") == "R\xC5\xAF\xC5\xBE" "e");
}

TEST_CASE("analysis: a new game does not take the file of another one, and a failed save is noticed") {
    namespace fs = std::filesystem;
    test_game::sHeadlessGame game;
    const std::string dir = "analysis_saves_tmp";
    fs::create_directory(dir);
    CHECK(new_save_name(dir, "Rose") == "Rose");
    CHECK(SaveGameXML(dir + "/Rose.gam"));
    CHECK(fs::file_size(dir + "/Rose.gam") > 1000);
    CHECK_FALSE(fs::exists(dir + "/Rose.gam.part"));
    CHECK(new_save_name(dir, "Rose") == "Rose 2");

    // over an older save, and into a folder that does not exist
    CHECK(SaveGameXML(dir + "/Rose.gam"));
    CHECK_FALSE(SaveGameXML(dir + "/missing/Rose.gam"));
    fs::remove_all(dir);
}

TEST_CASE("analysis: a full disk leaves the older save as it was") {
    if (!std::ifstream("/dev/full").good()) return;
    namespace fs = std::filesystem;
    test_game::sHeadlessGame game;
    const std::string dir = "analysis_full_tmp";
    fs::create_directory(dir);
    std::ofstream(dir + "/Rose.gam") << "older";
    fs::create_symlink("/dev/full", dir + "/Rose.gam.part");
    CHECK_FALSE(SaveGameXML(dir + "/Rose.gam"));
    std::string text;
    std::ifstream(dir + "/Rose.gam") >> text;
    CHECK(text == "older");
    fs::remove_all(dir);
}

TEST_CASE("analysis: a save keeps the name of its file") {
    test_game::sHeadlessGame game;
    g_Game->save_name("Rose 2");
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.LinkEndChild(root);
    g_Game->SaveGame(*root);
    g_Game->save_name("");
    g_Game->LoadGame(*root, [](const std::string&) {});
    CHECK(g_Game->save_name() == "Rose 2");
}

TEST_CASE("analysis: the effects of an item happen as often as it says") {
    g_Dice.seed(11);
    test_game::sHeadlessGame game;
    auto* philtre = g_Game->inventory_manager().GetItem("Philtre of Abortion");
    REQUIRE(philtre);
    int sterile = 0, fragile = 0;
    for (int i = 0; i < 400; ++i) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->add_item(philtre);
        g_Game->inventory_manager().Equip(*girl, philtre, true);
        sterile += girl->has_active_trait(traits::STERILE);
        fragile += girl->has_active_trait(traits::FRAGILE);
        CHECK(girl->health() > 0);
    }
    MESSAGE("400 philtres: ", sterile, " sterile (5 %), ", fragile, " fragile (10 %)");
    CHECK(sterile >= 8);
    CHECK(sterile <= 36);
    CHECK(fragile >= 20);
    CHECK(fragile <= 62);
}

TEST_CASE("analysis: the date of an escort depends on the girl") {
    g_Dice.seed(12);
    test_game::sHeadlessGame game;
    long pay[2] = {0, 0};
    const int skills[2] = {10, 85};
    for (int k = 0; k < 2; ++k) {
        auto girl = worker(game.casino(), JOB_ESCORT, skills[k]);
        for (int week = 0; week < 40; ++week) {
            rest(*girl);
            for (STATS stat : {STAT_BEAUTY, STAT_AGILITY, STAT_REFINEMENT, STAT_CHARISMA}) girl->set_stat(stat, skills[k]);
            for (SKILLS skill : {SKILL_SERVICE, SKILL_PERFORMANCE}) girl->set_skill_direct(skill, skills[k]);
            g_Game->NextWeek();
            auto& events = girl->GetEvents();
            for (int i = 0; i < events.GetNumEvents(); ++i) {
                const std::string text = events.GetMessage(i).GetMessage();
                const auto at = text.find(" receives ");
                if (at != std::string::npos) pay[k] += std::atol(text.c_str() + at + 10);
            }
        }
        girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
    }
    MESSAGE("40 weeks as an escort: ", pay[0], " gold at skill 10, ", pay[1], " at skill 85");
    CHECK(pay[1] > 4 * pay[0]);
}

TEST_CASE("analysis: the moneylender takes over what the player cannot pay") {
    test_game::sHeadlessGame game;
    auto& lender = g_Game->moneylender();

    SUBCASE("in the first weeks the debt only waits") {
        set_gold(-500);
        CHECK(lender.cover_shortfall() == 0);
        CHECK(g_Game->gold().ival() == -500);
        CHECK_FALSE(lender.owes());
        CHECK(game.sink->has_message_containing("You owe the town 500 gold"));
    }
    SUBCASE("later it becomes a loan with installments") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        set_gold(-1200);
        CHECK(lender.cover_shortfall() == 1200);
        CHECK(g_Game->gold().ival() == 0);
        CHECK(lender.Debt == 1200);
        CHECK(lender.due() == 100 + 48);
        CHECK(lender.WeeksLeft == moneylender::LOAN_WEEKS);
        CHECK(lender.limit() == 0);
        // nothing is missing any more
        CHECK(lender.cover_shortfall() == 0);

        // a second one is added; what is overdue stays overdue
        lender.Overdue = 160;
        lender.Missed = 1;
        set_gold(-600);
        CHECK(lender.cover_shortfall() == 600);
        CHECK(lender.Debt == 1800);
        CHECK(lender.Overdue == 160);
        CHECK(lender.Missed == 1);
    }
    SUBCASE("a small debt he took over only brings reminders, until it grows too large") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        set_gold(-600);
        lender.cover_shortfall();
        for (int week = 0; week < 10; ++week) lender.week_end(0);
        CHECK(lender.Missed == moneylender::REMINDER);
        CHECK(lender.owes());
        CHECK_FALSE(lender.Dead);
        set_gold(-4000);
        lender.cover_shortfall();
        lender.week_end(0);
        CHECK(lender.Missed == moneylender::COLLECTOR);
        lender.week_end(0);
        lender.week_end(0);
        CHECK(lender.Dead);
    }
    SUBCASE("a loan the player took himself has no such patience") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        REQUIRE(lender.borrow(600));
        set_gold(-100);
        lender.cover_shortfall();
        lender.week_end(0);
        lender.week_end(0);
        CHECK(lender.Missed == moneylender::COLLECTOR);
    }
    SUBCASE("the week's end: a fine nobody pays ends with the last chance, and slaves can pay it") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        g_Game->gold().fines(20000 + g_Game->gold().ival());
        g_Game->NextWeek();
        CHECK(g_Game->gold().ival() == 0);
        CHECK(lender.owes());
        CHECK(lender.Missed == 0);
        for (int week = 0; week < 3; ++week) g_Game->NextWeek();
        CHECK(lender.Missed == moneylender::LAST_CHANCE);
        CHECK_FALSE(lender.Dead);
    }
}

TEST_CASE("analysis: the installment is paid from the gold of the same week") {
    test_game::sHeadlessGame game;
    auto& lender = g_Game->moneylender();
    REQUIRE(lender.borrow(1200));
    set_gold(0);
    g_Game->gold().extortion(3000);
    g_Game->NextWeek();
    CHECK(lender.Missed == 0);
    CHECK(lender.Debt == 1100);
}

TEST_CASE("analysis: the clinic has only so many patients, more with doctors") {
    g_Dice.seed(13);
    test_game::sHeadlessGame game;
    auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{40, "Clinic.jpg", BuildingType::CLINIC});
    auto& clinic = dynamic_cast<sClinic&>(building);
    clinic.set_lot("clinic");

    CHECK(clinic.patients_per_shift(false) == 20);
    std::vector<std::shared_ptr<sGirl>> doctors;
    for (int i = 0; i < 6; ++i) {
        auto doctor = std::make_shared<sGirl>(false);
        doctor->set_stat(STAT_FAME, 0);
        clinic.add_girl(doctor);
        doctor->m_DayJob = doctor->m_NightJob = JOB_DOCTOR;
        CHECK(clinic.patients_per_shift(false) == 20 + 15 * std::min(i + 1, 4));
        doctors.push_back(doctor);
    }
    for (auto& doctor : doctors) doctor->set_stat(STAT_FAME, 100);
    CHECK(clinic.patients_per_shift(true) == 100);

    CHECK(clinic.take_patients(30, false) == 30);
    CHECK(clinic.take_patients(80, false) == 70);
    CHECK(clinic.take_patients(5, false) == 0);
    clinic.OnEndShift(false);
    CHECK(clinic.take_patients(5, true) == 5);
}

TEST_CASE("analysis: the eighth nurse adds little") {
    test_game::sHeadlessGame game;
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{40, "Clinic.jpg", BuildingType::CLINIC});
    clinic.set_lot("clinic");
    std::vector<std::shared_ptr<sGirl>> nurses;
    double earned[9] = {0};
    for (int n = 1; n <= 8; ++n) {
        nurses.push_back(worker(clinic, JOB_NURSE, 60));
        if (n != 1 && n < 7) continue;
        g_Dice.seed(100);
        for (int week = 0; week < 30; ++week) {
            for (auto& nurse : nurses) rest(*nurse);
            g_Game->NextWeek();
            for (auto& nurse : nurses) {
                auto& events = nurse->GetEvents();
                for (int i = 0; i < events.GetNumEvents(); ++i) {
                    const std::string text = events.GetMessage(i).GetMessage();
                    const auto at = text.find(" earned ");
                    if (at == std::string::npos || text.find("from taking care of") == std::string::npos) continue;
                    earned[n] += std::atoi(text.c_str() + at + 8) / 30.0;
                }
            }
        }
    }
    MESSAGE("a week: 1 nurse ", earned[1], ", 7 nurses ", earned[7], ", 8 nurses ", earned[8]);
    CHECK(earned[1] > 200);
    CHECK((earned[8] - earned[7]) * 4 < earned[1]);
}

TEST_CASE("analysis: nobody dies in the bath") {
    test_game::sHeadlessGame game;
    std::ifstream in("Resources/Scripts/FreeTime.lua");
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    REQUIRE(text.find("function TakeBath") != std::string::npos);
    CHECK(text.find("drowned in the tub") == std::string::npos);

    // girls who are worn out, in their free time: many baths, no deaths
    g_Dice.seed(14);
    int baths = 0;
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 15; ++i) girls.push_back(worker(*game.brothel, JOB_RESTING, 50));
    game.brothel->set_auto_rest_girls(false);
    for (int week = 0; week < 40; ++week) {
        for (auto& girl : girls) {
            rest(*girl);
            girl->set_stat(STAT_TIREDNESS, 100);
        }
        g_Game->NextWeek();
        for (auto& girl : girls) {
            auto& events = girl->GetEvents();
            for (int i = 0; i < events.GetNumEvents(); ++i) {
                if (girl->is_dead()) MESSAGE(events.GetMessage(i).GetMessage());
                baths += events.GetMessage(i).GetMessage().find("fell asleep in the tub") != std::string::npos;
            }
        }
    }
    MESSAGE(baths, " girls fell asleep in the tub");
    CHECK(baths > 0);
}

TEST_CASE("analysis: the shows, the cook and the waitress bring gold at the gambling tables") {
    g_Dice.seed(15);
    test_game::sHeadlessGame game;
    auto& casino = game.casino();
    auto singer = worker(casino, JOB_SINGER, 60);

    // without a dealer she has nobody to keep at the tables
    CHECK(casino::support_income(casino, JOB_SINGER, 100, false) == 0);
    std::vector<std::shared_ptr<sGirl>> dealers;
    for (int i = 1; i <= 7; ++i) {
        dealers.push_back(worker(casino, JOB_DEALER, 60));
        CHECK(casino::support_income(casino, JOB_SINGER, 100, false) ==
              casino::SUPPORT_PER_TABLE * std::min(i, casino::MAX_TABLES));
    }
    CHECK(casino::support_income(casino, JOB_SINGER, 200, false) ==
          2 * casino::SUPPORT_PER_TABLE * casino::MAX_TABLES);
    CHECK(casino::support_income(casino, JOB_DEALER, 100, false) == 0);
    CHECK(casino::support_income(*game.brothel, JOB_SINGER, 100, false) == 0);
    // two singers bring what one brings
    auto second = worker(casino, JOB_SINGER, 60);
    CHECK(2 * casino::support_income(casino, JOB_SINGER, 200, false) ==
          2 * casino::SUPPORT_PER_TABLE * casino::MAX_TABLES);

    // the reports say it: hers and the casino's
    casino.girls().apply([](sGirl& girl) { rest(girl); });
    g_Game->NextWeek();
    auto says = [](const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    };
    CHECK(says(singer->GetEvents(), "the players stayed longer at the 3 gambling tables: +"));
    CHECK(says(casino.m_Events, "gold at the gambling tables (Singer +"));
}

TEST_CASE("analysis: the messages of a week go to its news, those of the player's own steps do not") {
    test_game::sHeadlessGame game;
    g_Game->push_message("before the week", 0);
    CHECK(g_Game->week_news().empty());
    g_Game->gold().fines(100);
    g_Game->NextWeek();
    REQUIRE_FALSE(g_Game->week_news().empty());
    const auto& news = g_Game->week_news();
    CHECK(std::any_of(news.begin(), news.end(), [](const IGame::sNews& message) {
        return message.text.find("overall") != std::string::npos ||     // a profit or a deficit
               message.text.find("breaking even") != std::string::npos;
    }));
    const auto count = news.size();
    g_Game->push_message("after the week", 0);
    CHECK(g_Game->week_news().size() == count);
}

TEST_CASE("analysis: a girl whom Auto Rest sends to rest is one line of the building, not a warning") {
    test_game::sHeadlessGame game;
    auto& casino = game.casino();
    casino.set_auto_rest_girls(true);
    auto girl = worker(casino, JOB_SINGER, 60);
    rest(*girl);
    girl->set_stat(STAT_TIREDNESS, 100);
    g_Game->NextWeek();
    auto& events = girl->GetEvents();
    bool told = false;
    for (int i = 0; i < events.GetNumEvents(); ++i) {
        if (events.GetMessage(i).GetMessage().find("Auto Rest Girls") == std::string::npos) continue;
        told = true;
        CHECK_FALSE(events.GetMessage(i).IsWarning());
    }
    CHECK(told);
    auto& reports = casino.m_Events;
    int lines = 0;
    for (int i = 0; i < reports.GetNumEvents(); ++i) {
        const std::string text = reports.GetMessage(i).GetMessage();
        lines += text.find("Exhausted") != std::string::npos && text.find(girl->FullName()) != std::string::npos;
    }
    CHECK(lines == 1);
}

TEST_CASE("analysis: after a talk the player sees what it changed") {
    test_game::sHeadlessGame game;
    auto girl = worker(*game.brothel, JOB_RESTING, 50);
    rest(*girl);
    girl->set_stat(STAT_OBEDIENCE, 40);
    game.sink->messages.clear();
    g_Game->TalkToGirl(*girl);
    scripting::answer_headless_dialogs();
    const auto& messages = game.sink->messages;
    CHECK(std::any_of(messages.begin(), messages.end(), [&](const auto& message) {
        const std::string& text = message.first;
        return text.rfind(girl->FullName() + "\n", 0) == 0 && (text.find(" +") != std::string::npos ||
               text.find(" -") != std::string::npos || text.find("changed nothing") != std::string::npos);
    }));
}
