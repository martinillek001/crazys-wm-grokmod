/*
 * The bugs found by the review of 22 December: money that was counted twice or not shown, supplies of the gangs, the
 * guards of a grand theft, and no reference to minors in the data.
 */

#include "doctest.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <vector>
#include "HeadlessTestGame.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Constants.h"
#include "gang_missions.h"
#include "Household.h"
#include "sStorage.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IBuildingShift.h"
#include "jobs/IGenericJob.h"

extern cRng g_Dice;

namespace settings {
    extern const char* USER_PAY_SLAVE;
}

namespace {
    sGang& hire(int mission) {
        auto& gangs = g_Game->gang_manager();
        gangs.AddNewGang(false);
        gangs.HireGang(0);
        sGang& gang = *gangs.GetPlayerGangs().back();
        gang.m_Num = 10;
        gangs.SetMission(gang, mission);
        return gang;
    }

    std::string last_message(sGang& gang) {
        auto& events = gang.GetEvents();
        return events.GetNumEvents() ? events.GetMessage(events.GetNumEvents() - 1).GetMessage() : std::string();
    }

    struct sShiftGold {
        int Girl = 0;           ///< what she got
        int Building = 0;       ///< what the building paid
        std::string Report;     ///< the last message of her shift
        std::string Texts;      ///< all of them
    };

    /// One shift of the building, without the rest of the week, in which she would go shopping.
    sShiftGold work_shift(sGirl& girl, bool night) {
        cBuilding& building = *girl.m_Building;
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.GetEvents().Clear();
        const int money = girl.m_Money;
        const int paid = building.m_Finance.total_upkeep();
        auto shift = IBuildingShift::create(&building);
        shift->begin_shift(night);
        for (EJobPhase phase : {EJobPhase::PREPARE, EJobPhase::PRODUCE, EJobPhase::MAIN}) shift->update_girls(phase);
        shift->end_shift();
        sShiftGold result{girl.m_Money - money, building.m_Finance.total_upkeep() - paid};
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            result.Report = events.GetMessage(i).GetMessage();
            result.Texts += result.Report + "\n";
        }
        return result;
    }

    std::shared_ptr<sGirl> worker(cBuilding& building, JOBS job, bool slave) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(slave ? SpawnReason::SLAVE_MARKET : SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        if (slave) girl->set_slave();
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }
}

TEST_CASE("review: a grand theft meets the guards of the place, more of them at a bank") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    int guarded = 0, unguarded = 0;
    int banks = 0, guarded_banks = 0;
    for (int i = 0; i < 1000; ++i) {
        sGang gang = g_Game->gang_manager().GetTempGang(0);
        gang.m_Num = 10;
        cMissionGrandTheft mission;
        mission.run(gang);
        const std::string text = last_message(gang);
        const bool guards = text.find("has its own guards") != std::string::npos;
        guarded += guards;
        unguarded += text.find("is unguarded") != std::string::npos;
        if (text.find("rob a bank") != std::string::npos) {
            ++banks;
            guarded_banks += guards;
        }
    }
    CHECK(guarded > 100);
    CHECK(unguarded > 100);
    REQUIRE(banks > 0);
    CHECK(guarded_banks * 10 >= banks * 6);    // 90%
}

TEST_CASE("review: the gangs get their potions without any nets in store") {
    test_game::sHeadlessGame game;
    auto& gangs = g_Game->gang_manager();
    sGang& gang = hire(MISS_GRANDTHEFT);
    const int before = gang.num_potions();
    gangs.BuyHealingPotions(30, false);
    REQUIRE(gangs.GetNets() == 0);
    gangs.GangStartOfShift();
    CHECK(gang.num_potions() > before);
    CHECK(gangs.GetHealingPotions() == 30 - (gang.num_potions() - before));
}

TEST_CASE("review: the automatic restocking buys only what the player can pay for") {
    test_game::sHeadlessGame game;
    auto& gangs = g_Game->gang_manager();
    auto& gold = g_Game->gold();
    gangs.KeepHealStocked(100);
    gangs.KeepNetStocked(50);

    gold.misc_debit(gold.ival());
    gangs.RestockNetsAndPots();
    CHECK(gangs.GetHealingPotions() == 0);
    CHECK(gangs.GetNets() == 0);
    CHECK(gold.ival() == 0);

    gold.misc_credit(g_Game->tariff().healing_price(7));
    gangs.RestockNetsAndPots();
    CHECK(gangs.GetHealingPotions() == 7);
    CHECK(gold.ival() == 0);
}

TEST_CASE("review: a gang without runaways to catch says so and takes nobody") {
    test_game::sHeadlessGame game;
    sGang& gang = hire(MISS_CAPTUREGIRL);
    REQUIRE(g_Game->GetNumRunaways() == 0);
    g_Game->gang_manager().UpdateGangs();
    CHECK(last_message(gang).find("there are none") != std::string::npos);
    CHECK(last_message(gang).find("kidnap") == std::string::npos);
    CHECK(g_Game->dungeon().GetNumGirls() == 0);
}

TEST_CASE("review: the earnings of a nurse are counted once") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Clinic.jpg", BuildingType::CLINIC});
    auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
    REQUIRE(girl);
    g_Game->girl_pool().TakeGirl(girl.get());
    girl->set_slave();
    girl->set_stat(STAT_OBEDIENCE, 100);
    for (STATS stat : {STAT_INTELLIGENCE, STAT_CHARISMA, STAT_CONFIDENCE}) girl->set_stat(stat, 90);
    for (SKILLS skill : {SKILL_MEDICINE, SKILL_SERVICE}) girl->set_skill_direct(skill, 90);
    clinic.add_girl(girl);
    girl->m_DayJob = girl->m_NightJob = JOB_NURSE;
    g_Game->NextWeek();

    int earned = 0, reports = 0;
    auto& events = girl->GetEvents();
    for (int i = 0; i < events.GetNumEvents(); ++i) {
        const std::string text = events.GetMessage(i).GetMessage();
        const auto at = text.find(" earned ");
        if (at == std::string::npos || text.find("from taking care of") == std::string::npos) continue;
        earned += std::stoi(text.substr(at + 8));
        ++reports;
    }
    CHECK(reports == 2);    // the day and the night
    REQUIRE(earned > 0);
    CHECK(clinic.m_Finance.total_income() <= earned);
}

TEST_CASE("review: the torturer gets her wage once a week") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto girl = worker(*game.brothel, JOB_TORTURER, false);
    int paid = 0;
    for (int week = 0; week < 40; ++week) {
        girl->set_stat(STAT_OBEDIENCE, 100);
        const sShiftGold day = work_shift(*girl, false);
        CAPTURE(day.Texts);
        const bool for_nothing = day.Texts.find("refused to") != std::string::npos ||
                                 day.Texts.find("wouldn't accept any money") != std::string::npos;
        CHECK(day.Girl == (for_nothing ? 0 : 65));
        CHECK(day.Building == day.Girl);
        if (day.Girl > 0) {
            ++paid;
            CHECK(day.Report.find("You paid her a salary of 65.") != std::string::npos);
        }
        const sShiftGold night = work_shift(*girl, true);
        CHECK(night.Girl == 0);
        CHECK(night.Building == 0);
    }
    CHECK(paid > 0);
}

TEST_CASE("review: the bed warmer gets the gold the player pays for her") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(100000);
    cBuilding& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    bool slave = false, paid_slaves = false;
    SUBCASE("a free girl") {}
    SUBCASE("a slave, and the player does not pay his slaves") { slave = true; }
    SUBCASE("a slave, and the player pays his slaves") { slave = paid_slaves = true; }
    g_Game->settings().set_value(settings::USER_PAY_SLAVE, paid_slaves);

    int with_wage = 0, with_extra = 0, refused = 0;
    for (int number = 0; number < 8; ++number) {
        auto girl = worker(house, JOB_PERSONALBEDWARMER, slave);
        girl->gain_trait(traits::VIRAS_BLOOD_ADDICT);     // so that the player has to promise her more, or she steals
        for (int week = 0; week < 15; ++week) {
            girl->set_stat(STAT_OBEDIENCE, 20);
            girl->set_stat(STAT_PCLOVE, -10);
            const sShiftGold night = work_shift(*girl, true);
            CAPTURE(night.Texts);
            CHECK(night.Building == night.Girl);
            CHECK(night.Girl >= 0);
            if (night.Report.find("refused to work") != std::string::npos) {
                ++refused;
                CHECK(night.Girl == 0);
                continue;
            }
            const bool wage = night.Report.find("You paid her a salary of") != std::string::npos;
            const bool extra = night.Report.find("gold of yours went to her") != std::string::npos;
            CHECK(wage == (!slave || paid_slaves));
            CHECK((night.Girl > 0) == (wage || extra));
            CHECK(night.Report.find("she got " + std::to_string(night.Girl) + " gold and you spent " +
                                    std::to_string(night.Girl) + " gold.") != std::string::npos);
            if (wage) ++with_wage;
            if (extra) ++with_extra;
        }
        house.remove_girl(girl.get());
    }
    CHECK((with_wage > 0) == (!slave || paid_slaves));
    CHECK(with_extra > 0);
    CHECK((slave || refused > 0));
}

TEST_CASE("review: the head girl finds one bed warmer, for the night") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    cBuilding& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    worker(house, JOB_CLEANHOUSE, false);
    for (int i = 0; i < 3; ++i) {
        auto girl = worker(house, JOB_RESTING, false);
        girl->lose_trait(traits::VIRGIN);
        std::stringstream message;
        house.auto_assign_job(*girl, message, false);
        CAPTURE(message.str());
        CHECK((girl->m_NightJob == JOB_PERSONALBEDWARMER) == (i == 0));
        CHECK(girl->m_DayJob != JOB_PERSONALBEDWARMER);
        if (i == 0) CHECK(girl->m_DayJob == JOB_RESTING);
    }
    CHECK(house.num_girls_on_job(JOB_PERSONALBEDWARMER, SHIFT_NIGHT) == 1);
}

TEST_CASE("review: the matrons give no girl a job in a shift in which it does not exist") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    g_Game->storage().add_to_beasts(100);
    auto& buildings = g_Game->buildings();
    for (BuildingType type : {BuildingType::ARENA, BuildingType::CASINO, BuildingType::CLINIC, BuildingType::FARM,
                              BuildingType::SCHOOL, BuildingType::THEATRE, BuildingType::WORKSHOP}) {
        buildings.AddBuilding(BrothelCreationData{30, "Building.jpg", type});
    }
    std::vector<JOBS> given;
    for (auto& building : buildings.buildings()) {
        for (int number = 0; number < 24; ++number) {
            auto girl = worker(*building, JOB_RESTING, number % 3 == 0);
            girl->lose_trait(traits::VIRGIN);
            girl->set_skill_direct(SKILL_COMBAT, number % 2 ? 90 : 10);
            // in the house, a girl who has not finished her onboarding gets no other job
            if (number % 2) girl->m_OnboardingWeeks = household::ONBOARDED;
            std::stringstream message;
            building->auto_assign_job(*girl, message, number % 4 == 0);
            CAPTURE(message.str());
            for (bool night : {false, true}) {
                const JOBS job = girl->get_job(night);
                given.push_back(job);
                if (job == JOB_RESTING) continue;
                const auto valid = g_Game->job_manager().get_job(job)->IsJobValid(*girl, night);
                CHECK_MESSAGE(valid.IsValid, building->name(), ": ", valid.Reason);
            }
        }
    }
    for (JOBS job : {JOB_TRAINING, JOB_PERSONALBEDWARMER, JOB_FIGHTBEASTS, JOB_FIGHTARENAGIRLS}) {
        CAPTURE(g_Game->job_manager().get_job_name(job));
        CHECK(std::count(given.begin(), given.end(), job) > 0);
    }
}

TEST_CASE("review: the profit of the week is the change of the player's gold") {
    g_Dice.seed(7);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(5000);
    hire(MISS_PETYTHEFT);
    hire(MISS_GUARDING);
    for (int week = 0; week < 10; ++week) {
        game.sink->messages.clear();
        const long before = g_Game->gold().ival();
        g_Game->NextWeek();
        const long change = g_Game->gold().ival() - before;
        const std::string expected = change > 0 ? "overall profit of " + std::to_string(change) + " gold"
                                   : change < 0 ? "overall deficit of " + std::to_string(-change) + " gold"
                                                : "You are breaking even";
        CHECK_MESSAGE(game.sink->has_message_containing(expected), expected);
    }
}

TEST_CASE("review: the castings of the theatre bring free girls, one casting a week") {
    g_Dice.seed(11);
    test_game::sHeadlessGame game;
    auto& theatre = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Theatre.jpg", BuildingType::THEATRE});
    int found = 0, hired = 0;
    for (int week = 0; week < 40; ++week) {
        REQUIRE(theatre.CanEncounter());
        auto girl = theatre.TryEncounter();
        scripting::answer_headless_dialogs();
        CHECK_FALSE(theatre.CanEncounter());
        if (girl) {
            ++found;
            CHECK_FALSE(girl->is_slave());
            hired += girl->m_Building != nullptr;
        }
        g_Game->NextWeek();
    }
    MESSAGE("40 castings: ", found, " girls came, ", hired, " joined");
    CHECK(found > 4);
    CHECK(hired > 0);
    CHECK(game.sink->errors.empty());
}

TEST_CASE("review: nothing in the data refers to minors") {
    namespace fs = std::filesystem;
    const char* const FORBIDDEN[] = {"lolita", "oppai", "underage", "jailbait", "teenage", "school girl", "schoolgirl",
                                     "the teen"};
    int files = 0;
    for (auto& entry : fs::recursive_directory_iterator("Resources")) {
        const std::string ext = entry.path().extension().string();
        if (ext != ".xml" && ext != ".lua" && ext != ".itemsx" && ext != ".girlsx" && ext != ".rgirlsx") continue;
        ++files;
        std::ifstream in(entry.path(), std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(c < 128 ? std::tolower(c) : c); });
        for (const char* word : FORBIDDEN) {
            CHECK_MESSAGE(text.find(word) == std::string::npos, entry.path().string(), ": ", word);
        }
    }
    CHECK(files > 100);
}

TEST_CASE("review: no girl of a template is younger than 18") {
    namespace fs = std::filesystem;
    const std::regex random_age("Name\\s*=\\s*\"Age\"\\s*Min\\s*=\\s*\"(\\d+)\"");
    const std::regex fixed_age("\\bAge\\s*=\\s*\"(\\d+)\"");
    int ages = 0;
    for (auto& entry : fs::recursive_directory_iterator("Resources")) {
        const std::string ext = entry.path().extension().string();
        if (ext != ".girlsx" && ext != ".rgirlsx") continue;
        std::ifstream in(entry.path(), std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        for (const auto& pattern : {random_age, fixed_age}) {
            for (std::sregex_iterator match(text.begin(), text.end(), pattern), end; match != end; ++match) {
                ++ages;
                CHECK_MESSAGE(std::stoi((*match)[1]) >= 18, entry.path().string(), ": ", match->str());
            }
        }
    }
    CHECK(ages > 50);
}

TEST_CASE("review: the texts in the code do not bring children into sex scenes") {
    namespace fs = std::filesystem;
    const char* const FORBIDDEN[] = {"street kids", "delivery-boy", "delivery boy", "a boy and a girl", "\"kids\""};
    int files = 0;
    for (const char* folder : {"src/game", "Resources/Data", "Resources/Scripts"}) {
        if (!fs::exists(folder)) continue;      // the tests may run without the source
        for (auto& entry : fs::recursive_directory_iterator(folder)) {
            const std::string ext = entry.path().extension().string();
            if (ext != ".cpp" && ext != ".xml" && ext != ".lua") continue;
            if (entry.path().stem().string().find("Tests") != std::string::npos) continue;
            ++files;
            std::ifstream in(entry.path(), std::ios::binary);
            const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            for (const char* word : FORBIDDEN) {
                CHECK_MESSAGE(text.find(word) == std::string::npos, entry.path().string(), ": ", word);
            }
        }
    }
    CHECK(files > 50);
}
