/*
 * The best proposals of the independent analysis of 25 December: saves that are checked, items that keep to their
 * description, dates that depend on the girl, a bath that does not kill, debts that the moneylender takes over and a
 * clinic that is there for your own girls.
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
extern cConfig cfg;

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

TEST_CASE("a save under a name of the player's own") {
    namespace fs = std::filesystem;
    test_game::sHeadlessGame game;
    const auto old_path = cfg.saves();
    const std::string dir = "save_as_tmp";
    fs::create_directory(dir);
    cfg.set_value("folders.saves", dir);
    g_Game->save_name("Rose");
    REQUIRE(SaveGame());
    CHECK(save_exists("Rose"));
    CHECK_FALSE(save_exists("Before the war?"));
    CHECK(SaveGameAs("Before the war?"));
    CHECK(save_exists("Before the war?"));
    CHECK(fs::exists(dir + "/Rose.gam"));
    CHECK(fs::exists(dir + "/Before the war-.gam"));
    CHECK(g_Game->save_name() == "Before the war-");
    // a save that fails leaves the name
    cfg.set_value("folders.saves", dir + "/missing");
    CHECK_FALSE(SaveGameAs("Other"));
    CHECK(g_Game->save_name() == "Before the war-");
    cfg.set_value("folders.saves", old_path);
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
    // four girls of each kind: a girl of the market has random traits, and some of them change what a date brings a lot
    for (int k = 0; k < 2; ++k) for (int g = 0; g < 4; ++g) {
        auto girl = worker(game.casino(), JOB_ESCORT, skills[k]);
        for (int week = 0; week < 10; ++week) {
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
    CHECK(pay[1] > 2 * pay[0]);     // about ten times, but at times only three, by the dice and the traits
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
    SUBCASE("later it becomes a debt with interest") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        set_gold(-1200);
        CHECK(lender.cover_shortfall() == 1200);
        CHECK(g_Game->gold().ival() == 0);
        CHECK(lender.Debt == 1200);
        CHECK(lender.interest() == 48);
        CHECK(lender.limit() == 0);
        // nothing is missing any more
        CHECK(lender.cover_shortfall() == 0);

        // a second one is added
        set_gold(-600);
        CHECK(lender.cover_shortfall() == 600);
        CHECK(lender.Debt == 1800);
        lender.check_limit();
        CHECK(lender.Step == moneylender::CONTENT);
    }
    SUBCASE("the week's end: a fine nobody pays ends with the last chance, and slaves can pay it") {
        pass_weeks(moneylender::SHORTFALL_GRACE_WEEKS);
        g_Game->gold().fines(20000 + g_Game->gold().ival());
        g_Game->NextWeek();
        CHECK(g_Game->gold().ival() == 0);
        CHECK(lender.owes());
        CHECK(lender.Step == moneylender::REMINDER);
        for (int week = 0; week < 3; ++week) g_Game->NextWeek();
        CHECK(lender.Step == moneylender::LAST_CHANCE);
        CHECK_FALSE(lender.Dead);
    }
}

TEST_CASE("analysis: the interest is paid from the gold of the same week") {
    test_game::sHeadlessGame game;
    auto& lender = g_Game->moneylender();
    REQUIRE(lender.borrow(1200));
    set_gold(0);
    g_Game->gold().extortion(3000);
    g_Game->NextWeek();
    CHECK(lender.Debt == 1200);
}

TEST_CASE("analysis: only a few townsfolk come to the clinic") {
    g_Dice.seed(13);
    test_game::sHeadlessGame game;
    auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{40, "Clinic.jpg", BuildingType::CLINIC});
    auto& clinic = dynamic_cast<sClinic&>(building);

    CHECK(clinic.patients_per_shift(false) == 5);
    std::vector<std::shared_ptr<sGirl>> doctors;
    for (int i = 0; i < 6; ++i) {
        auto doctor = std::make_shared<sGirl>(false);
        doctor->set_stat(STAT_FAME, 0);
        clinic.add_girl(doctor);
        doctor->m_DayJob = doctor->m_NightJob = JOB_DOCTOR;
        CHECK(clinic.patients_per_shift(false) == 5);
        doctors.push_back(doctor);
    }
    for (auto& doctor : doctors) doctor->set_stat(STAT_FAME, 100);
    CHECK(clinic.patients_per_shift(true) == 10);

    CHECK(clinic.take_patients(6, false) == 6);
    CHECK(clinic.take_patients(8, false) == 4);
    CHECK(clinic.take_patients(5, false) == 0);
    clinic.OnEndShift(false);
    CHECK(clinic.take_patients(5, true) == 5);
}

TEST_CASE("clinic: the nurses and doctors make their rounds in all buildings") {
    g_Dice.seed(14);
    test_game::sHeadlessGame game;
    CHECK(sClinic::cure_chance(0) == 20);
    CHECK(sClinic::cure_chance(150) == 50);
    CHECK(sClinic::cure_chance(900) == 90);

    // the same worn out girls with and without a clinic, three times each: a single week can go either way
    int health[2] = {0, 0}, tiredness[2] = {0, 0};
    for (int with : {0, 1, 0, 1, 0, 1}) {
        test_game::sHeadlessGame round;
        set_gold(5000);
        auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{40, "Clinic.jpg", BuildingType::CLINIC});
        std::vector<std::shared_ptr<sGirl>> staff, girls;
        if (with) {
            for (int i = 0; i < 2; ++i) staff.push_back(worker(clinic, JOB_NURSE, 70));
            staff.push_back(worker(clinic, JOB_DOCTOR, 100));
            staff.back()->remove_status(STATUS_SLAVE);
        }
        for (auto& girl : staff) rest(*girl);
        for (int i = 0; i < 6; ++i) {
            girls.push_back(worker(*round.brothel, JOB_RESTING, 50));
            rest(*girls.back());
            girls.back()->set_stat(STAT_HEALTH, 40);
            girls.back()->set_stat(STAT_TIREDNESS, 90);
        }
        girls[0]->gain_trait(traits::HERPES);
        girls[1]->gain_trait(traits::AIDS);
        for (int week = 0; week < (with ? 12 : 1); ++week) {
            for (auto& girl : staff) rest(*girl);
            g_Game->NextWeek();
            if (week > 0) continue;
            for (auto& girl : girls) {
                health[with] += girl->health();
                tiredness[with] += girl->tiredness();
            }
        }
        if (with) {
            CHECK_FALSE(girls[0]->has_active_trait(traits::HERPES));
            CHECK(girls[1]->has_active_trait(traits::AIDS));
            bool told = false;
            for (int i = 0; i < clinic.m_Events.GetNumEvents(); ++i) {
                told |= clinic.m_Events.GetMessage(i).GetMessage().find("The rounds of your clinic") != std::string::npos;
            }
            CHECK(told);
        }
    }
    MESSAGE("health ", health[0], " and ", health[1], ", tiredness ", tiredness[0], " and ", tiredness[1]);
    CHECK(health[1] > health[0] + 120);
    CHECK(tiredness[1] < tiredness[0]);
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
