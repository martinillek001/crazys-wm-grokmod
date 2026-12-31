#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <memory>
#include <set>
#include <tinyxml2.h>
#include "BuildingLinks.h"
#include "Factions.h"
#include "Feasts.h"
#include "IGame.h"
#include "Patrons.h"
#include "Produce.h"
#include "Recruiting.h"
#include "SaveFormat.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "sStorage.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/src/farm/cFarm.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"

// Stage 4 of the changes to the buildings (December 2026): no girl is pregnant by a beast, the farm with seven jobs, the
// school that teaches trades, the recruiter at the city gate and the feasts for the nobility.

extern cRng g_Dice;

namespace {
    cBuilding& add_building(BuildingType type) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", type});
    }

    cBuilding& house() {
        for (auto& building : g_Game->buildings().buildings()) {
            if (building->type() == BuildingType::HOUSE) return *building;
        }
        FAIL("no house");
        return *g_Game->buildings().buildings().front();
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job, int level = 80) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_PCLOVE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    void rested_week() {
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([](sGirl& girl) {
                girl.set_stat(STAT_TIREDNESS, 0);
                girl.set_stat(STAT_HEALTH, 100);
                girl.set_stat(STAT_HAPPINESS, 90);
                girl.set_stat(STAT_OBEDIENCE, 100);
            });
        }
        g_Game->NextWeek();
    }

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    int nobility() { return g_Game->factions().standing(factions::EFaction::NOBILITY); }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       no girl is pregnant by a beast
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("beasts: a girl of an older save who carried a beast's young is not pregnant any more") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_RESTING);
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    auto& el = girl->SaveGirlXML(*root);
    el.SetAttribute("States", el.UnsignedAttribute("States", 0) | (1u << STATUS_INSEMINATED));
    el.SetAttribute("WeeksPreg", 7);
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(&el));
    CHECK_FALSE(loaded.is_pregnant());
    CHECK(loaded.m_WeeksPreg == 0);
    CHECK_FALSE(loaded.has_status(STATUS_INSEMINATED));
}

TEST_CASE("beasts: a rancher works with them for half a year and is never pregnant") {
    g_Dice.seed(401u);
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    auto rancher = add_worker(farm, JOB_RANCHER);
    for (int week = 0; week < 26; ++week) {
        rested_week();
        CHECK_FALSE(rancher->is_pregnant());
    }
    CHECK(g_Game->storage().beasts() > 0);
}

TEST_CASE("beasts: no item makes a girl pregnant by one") {
    test_game::sHeadlessGame game;
    CHECK(g_Game->inventory_manager().GetItem("Chalice of Bestial Purge") == nullptr);
    const auto* kit = g_Game->inventory_manager().GetItem("Artificial Insemination Kit");
    REQUIRE(kit);
    REQUIRE(kit->m_Effects.size() == 1);
    CHECK(kit->m_Effects[0].m_EffectID == STATUS_PREGNANT);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the farm
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("farm: seven jobs, and every job of before has one that took over its work") {
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    std::set<std::string> names;
    for (int job = farm.m_FirstJob; job <= farm.m_LastJob; ++job) names.insert(get_job_name(static_cast<JOBS>(job)));
    CHECK(names == std::set<std::string>{"Farm Manager", "Marketer", "Farm Hand", "Farmer", "Gardener", "Shepherd",
                                         "Rancher", "Brewer"});     // the farm hand cleans
    for (const char* old_name : {"Veterinarian", "Researcher", "Catacombs Rancher", "Beast Capture", "Milker",
                                 "Get Milked", "Butcher", "Baker", "Make Potions"}) {
        INFO(std::string(old_name));
        CHECK(names.count(farm_job_successor(old_name)) == 1);
    }
    CHECK(farm_job_successor("Farmer") == "Farmer");
    CHECK(farm_job_successor("Blacksmith") == "Blacksmith");
}

TEST_CASE("farm: the farmer bakes, the shepherd butchers and the brewer makes potions") {
    test_game::sHeadlessGame game;
    for (JOBS job : {JOB_FARMER, JOB_SHEPHERD, JOB_BREWER}) {
        INFO(std::string(get_job_name(job)));
        CHECK(g_Game->inventory_manager().GetCraftableItems(job).size() >= 4);
    }
}

TEST_CASE("farm: with a shepherd to look after them, the herds of two ranchers grow faster") {
    auto beasts = [](int ranchers, bool shepherd) {
        g_Dice.seed(402u);
        test_game::sHeadlessGame game;
        g_Game->storage().add_to_beasts(-g_Game->storage().beasts());
        auto& farm = add_building(BuildingType::FARM);
        for (int i = 0; i < ranchers; ++i) add_worker(farm, JOB_RANCHER);
        if (shepherd) add_worker(farm, JOB_SHEPHERD);
        for (int week = 0; week < 10; ++week) rested_week();
        return g_Game->storage().beasts();
    };
    const int alone = beasts(2, false), cared = beasts(2, true);
    CHECK(cared >= alone + 20);     // two beasts a shift more, twenty shifts, some of them lost to a mood
    CHECK(cared <= alone + 60);
}

TEST_CASE("farm: the shepherd brings milk and meat for the kitchen") {
    g_Dice.seed(403u);
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    farm.set_auto_sell(false);
    auto shepherd = add_worker(farm, JOB_SHEPHERD);
    rested_week();
    CHECK(farm.m_Produce[produce::FOOD] + farm.m_FoodEaten > 200);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the school
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("school: each course teaches its trade and two attributes") {
    const struct { JOBS Job; SKILLS Trade; STATS First, Second; } COURSES[] = {
            {JOB_COURSE_SERVICE, SKILL_SERVICE, STAT_REFINEMENT, STAT_CHARISMA},
            {JOB_COURSE_MEDICINE, SKILL_MEDICINE, STAT_INTELLIGENCE, STAT_CONFIDENCE},
            {JOB_COURSE_STAGE, SKILL_PERFORMANCE, STAT_AGILITY, STAT_BEAUTY},
            {JOB_COURSE_CRAFTS, SKILL_CRAFTING, STAT_CONSTITUTION, STAT_STRENGTH},
    };
    for (const auto& course : COURSES) {
        INFO(std::string(get_job_name(course.Job)));
        g_Dice.seed(404u);
        test_game::sHeadlessGame game;
        auto& school = add_building(BuildingType::SCHOOL);
        auto girl = add_worker(school, course.Job, 10);
        // nine weeks with a tutor for 25 gold a lesson: from the bottom to all the tutor knows, or close to it
        bool told = false;
        for (int week = 0; week < 9; ++week) {
            rested_week();
            told |= says(girl->GetEvents(), std::string(get_skill_name(course.Trade)) + " +");
        }
        CHECK(told);
        CHECK(girl->get_skill(course.Trade) >= 55);
        CHECK(girl->get_skill(course.Trade) <= 60);
        CHECK(girl->get_stat(course.First) + girl->get_stat(course.Second) >= 2 * 10 + 50);
        CHECK(school.m_Finance.total_profit() < 0);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the recruiter at the city gate
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("recruiter: a free girl of any building stands at the gate, one at a time") {
    test_game::sHeadlessGame game;
    auto& clinic = add_building(BuildingType::CLINIC);
    CHECK_FALSE(recruiting::recruiter());
    auto good = add_worker(*game.brothel, JOB_RESTING, 90);
    auto poor = add_worker(clinic, JOB_NURSE, 20);
    auto slave = add_worker(*game.brothel, JOB_RESTING, 100);
    slave->set_slave();
    auto patient = add_worker(clinic, JOB_GETHEALING, 100);
    auto mistress = add_worker(*game.brothel, JOB_PATRONMISTRESS, 100);

    auto list = recruiting::candidates();
    REQUIRE(list.size() == 2);
    CHECK(list[0] == good);         // the best first
    CHECK(list[1] == poor);
    CHECK(recruiting::week_chance(*good) > recruiting::week_chance(*poor));
    CHECK_FALSE(recruiting::send(*slave).empty());
    CHECK_FALSE(recruiting::recruiter());

    CHECK(recruiting::send(*poor).empty());
    CHECK(recruiting::recruiter() == poor);
    CHECK(poor->m_DayJob == JOB_RECRUITER);
    CHECK(poor->m_NightJob == JOB_RECRUITER);
    CHECK(poor->m_Building == &clinic);
    CHECK(clinic.offers_job(JOB_RECRUITER));

    // another one takes her place
    CHECK(recruiting::send(*good).empty());
    CHECK(recruiting::recruiter() == good);
    CHECK(poor->m_DayJob == JOB_RESTING);
    CHECK(poor->m_NightJob == JOB_RESTING);
    recruiting::call_back();
    CHECK_FALSE(recruiting::recruiter());
    CHECK(good->m_DayJob == JOB_RESTING);
}

TEST_CASE("recruiter: she keeps her post while auto rest gives her a week off, and in a save") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_RESTING);
    REQUIRE(recruiting::send(*girl).empty());
    girl->set_stat(STAT_TIREDNESS, 90);
    CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);
    CHECK(girl->m_DayJob == JOB_RESTING);
    CHECK(recruiting::recruiter() == girl);
    girl->set_stat(STAT_TIREDNESS, 10);
    CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
    CHECK(girl->m_NightJob == JOB_RECRUITER);

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Brothel");
    doc.InsertFirstChild(el);
    game.brothel->save_xml(*el);
    sBrothel loaded;
    loaded.load_xml(*el);
    REQUIRE(loaded.num_girls() == 1);
    CHECK(loaded.girls().get_girl(0)->m_DayJob == JOB_RECRUITER);
}

TEST_CASE("recruiter: she brings girls, more of them the better she is and the better your name") {
    test_game::sHeadlessGame game;
    // the disposition moves by less the further it is from 0
    auto name = [](int wanted) {
        auto& player = g_Game->player();
        for (int i = 0; i < 1000 && player.disposition() != wanted; ++i) player.disposition(player.disposition() < wanted ? 1 : -1);
        REQUIRE(player.disposition() == wanted);
    };
    name(0);
    const int poor = recruiting::chance(50), good = recruiting::chance(200);
    CHECK(poor < good);
    name(100);
    CHECK(recruiting::chance(200) == good + 3);
    name(-100);
    CHECK(recruiting::chance(200) == good - 3);
    CHECK(recruiting::chance(0) >= 0);

    name(0);
    g_Dice.seed(405u);
    auto girl = add_worker(*game.brothel, JOB_RESTING, 100);
    REQUIRE(recruiting::send(*girl).empty());
    int brought = 0;
    for (int week = 0; week < 26; ++week) {
        rested_week();
        if (says(girl->GetEvents(), "convinced her to work for you")) ++brought;
    }
    CHECK(brought >= 2);        // about one in four weeks
    CHECK(brought <= 16);
    // they come of their own will, so they move into the house instead of the dungeon
    CHECK(house().num_girls() + game.brothel->num_girls() - 1 >= brought);
    CHECK(g_Game->dungeon().GetNumGirls() == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the feasts in the player's house
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("feasts: four weeks of hostesses make one feast for 500 gold, and the nobility likes a good one") {
    g_Dice.seed(406u);
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(20000);
    auto* feasts = feasts::of(house());
    REQUIRE(feasts);
    CHECK(feasts::of(*game.brothel) == nullptr);
    CHECK(feasts::text(house()).empty());
    for (int i = 0; i < 3; ++i) add_worker(house(), JOB_HOSTESS, 95);
    CHECK(links::last_week(house()).find("The next feast, for the nobility, is in 4 weeks.") != std::string::npos);

    for (int week = 1; week < feasts::WEEKS; ++week) {
        rested_week();
        CHECK(feasts->weeks() == week);
        CHECK(feasts->last_grade() == -1);
    }
    CHECK(feasts::text(house()).find("in 1 week and promises to be of grade ") != std::string::npos);
    const int quality = feasts->quality();
    CHECK(quality >= 145);
    const int before = nobility();
    rested_week();
    CHECK(feasts->weeks() == 0);
    CHECK(feasts->last_grade() >= feasts::GOOD_GRADE);
    CHECK(feasts->last_favour() == feasts::favour(feasts::EGuests::NOBILITY, feasts->last_grade()));
    CHECK(nobility() > before);
    CHECK(says(house().m_Events, "You gave a feast for the nobility in your house (grade "));
    CHECK(feasts::text(house()).find("won you ") != std::string::npos);
    // and the next one is four weeks away
    rested_week();
    CHECK(feasts->last_grade() == -1);
    CHECK(feasts->weeks() == 1);
}

TEST_CASE("feasts: the three best hostesses of a shift count, the best of three twice, and the cook") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(20000);
    feasts::cFeasts feasts;
    auto quality = [&](std::vector<double> hostesses, double cook) {
        feasts = {};
        for (bool night : {false, true}) {
            for (double performance : hostesses) feasts.hostess(performance, night);
            if (cook > 0) feasts.cook(cook, night);
        }
        feasts.week(house());
        return feasts.quality();
    };
    CHECK(quality({200, 200, 200}, 200) == 200);
    CHECK(quality({200, 200, 200, 50}, 200) == 200);
    CHECK(quality({200, 200, 200}, 0) == 165);          // the food comes from an inn
    CHECK(quality({200, 200, 200}, 20) == 165);         // which is better than a bad cook
    CHECK(quality({200}, 200) == 100);
    CHECK(quality({200, 100, 100}, 200) == 163);
    CHECK(quality({}, 200) == 0);                       // the cook alone gives no feast
    CHECK(feasts.weeks() == 0);
}

TEST_CASE("feasts: a bad one costs favour, and without the gold it waits") {
    test_game::sHeadlessGame game;
    auto feast = [&](double performance) {
        feasts::cFeasts feasts;
        for (int week = 0; week < feasts::WEEKS; ++week) {
            for (int i = 0; i < 3; ++i) for (bool night : {false, true}) feasts.hostess(performance, night);
            feasts.week(house());
        }
        return feasts;
    };
    g_Game->gold().misc_debit(g_Game->gold().ival());
    auto waiting = feast(100);
    CHECK(waiting.unpaid());
    CHECK(waiting.weeks() == feasts::WEEKS);
    CHECK(waiting.last_grade() == -1);
    CHECK(says(house().m_Events, "you do not have the 500 gold"));

    // paid for in the week the gold is there; nobody works on it any more, but the hostesses are on duty
    g_Game->gold().misc_credit(600);
    waiting.hostess(100, false);
    waiting.week(house());
    CHECK_FALSE(waiting.unpaid());
    CHECK(waiting.last_grade() >= 0);
    CHECK(g_Game->gold().ival() == 100);

    g_Game->gold().misc_credit(10000);
    const int before = nobility();
    CHECK(feast(20).last_favour() < 0);
    CHECK(nobility() < before);
    int last = -100;
    for (int grade = 0; grade <= 7; ++grade) {
        CHECK(feasts::favour(feasts::EGuests::NOBILITY, grade) > last);
        last = feasts::favour(feasts::EGuests::NOBILITY, grade);
    }
}

TEST_CASE("feasts: after a good one a new patron may come at once, and your patrons are pleased") {
    test_game::sHeadlessGame game;
    auto& book = g_Game->patrons();
    const int week = static_cast<int>(g_Game->get_weeks_played());
    book.last_offer(week);
    book.feast(feasts::GOOD_GRADE - 1);
    CHECK(book.last_offer() == week);
    book.feast(feasts::GOOD_GRADE);
    CHECK(book.last_offer() == week - patrons::OFFER_EVERY_WEEKS);
}

TEST_CASE("feasts: what the hostesses prepared is in the save") {
    test_game::sHeadlessGame game;
    auto* feasts = feasts::of(house());
    for (bool night : {false, true}) for (int i = 0; i < 3; ++i) feasts->hostess(150, night);
    feasts->week(house());
    REQUIRE(feasts->weeks() == 1);
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("House");
    doc.InsertFirstChild(el);
    house().save_xml(*el);
    sHouse loaded;
    loaded.load_xml(*el);
    CHECK(loaded.feasts().weeks() == 1);
    CHECK(loaded.feasts().quality() == feasts->quality());
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       older saves
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("rebuild: the converter gives the girls of the farm, the school and the house their new jobs") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="13"><Buildings>
        <Brothel Name="B"><Girls>
            <Girl Name="Ivy" DayJob="Free Time" NightJob="Free Time" AutoRestDayJob="Recruiter" AutoRestNightJob="Recruiter"><Name Full="Ivy Oak"/></Girl>
        </Girls></Brothel>
        <House Name="H"><Girls>
            <Girl Name="Ann" DayJob="Recruiter" NightJob="Recruiter"><Name Full="Ann Lee"/></Girl>
            <Girl Name="Bea" DayJob="Head Girl" NightJob="Head Girl" PrevDayJob="Recruiter"><Name Full="Bea Moss"/></Girl>
        </Girls></House>
        <Farm Name="F"><Girls>
            <Girl Name="Cyd" DayJob="Baker" NightJob="Make Potions" TiringDayJob="Baker" StayNightJob="Butcher"><Name Full="Cyd Fox"/></Girl>
            <Girl Name="Dot" DayJob="Farmer" NightJob="Farmer" YesterDayJob="Get Milked"><Name Full="Dot Ray"/></Girl>
        </Girls></Farm>
        <School Name="S"><Girls>
            <Girl Name="Eve" DayJob="Etiquette" NightJob="Dance" PrevDayJob="Rhetoric" PrevNightJob="Fitness"><Name Full="Eve Ash"/></Girl>
        </Girls></School>
    </Buildings><PrisonGirls><Girl Name="Flo" DayJob="Veterinarian" NightJob="Beast Capture"/></PrisonGirls></Root>)")
            == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    const auto report = save_format::upgrade(root);
    CHECK(save_format::format_of(root) == save_format::CURRENT);

    auto* buildings = root.FirstChildElement("Buildings");
    auto girl = [&](const char* building, const char* name) {
        auto* el = buildings->FirstChildElement(building)->FirstChildElement("Girls")->FirstChildElement("Girl");
        while (el && std::string(el->Attribute("Name")) != name) el = el->NextSiblingElement("Girl");
        REQUIRE(el);
        return el;
    };
    auto job = [](const tinyxml2::XMLElement* el, const char* attribute) { return std::string(el->Attribute(attribute)); };
    // the first recruiter stands at the gate, also after her rest; the other one gets free time
    CHECK(job(girl("Brothel", "Ivy"), "AutoRestDayJob") == "Recruiter");
    CHECK(job(girl("House", "Ann"), "DayJob") == "Free Time");
    CHECK(job(girl("House", "Ann"), "NightJob") == "Free Time");
    CHECK(job(girl("House", "Bea"), "DayJob") == "Head Girl");
    CHECK(job(girl("Farm", "Cyd"), "DayJob") == "Farmer");
    CHECK(job(girl("Farm", "Cyd"), "NightJob") == "Brewer");
    CHECK(job(girl("Farm", "Cyd"), "TiringDayJob") == "Farmer");
    CHECK(job(girl("Farm", "Cyd"), "StayNightJob") == "Shepherd");
    CHECK(job(girl("Farm", "Dot"), "YesterDayJob") == "Shepherd");
    CHECK(job(girl("School", "Eve"), "DayJob") == "Service Course");
    CHECK(job(girl("School", "Eve"), "NightJob") == "Stage Course");
    CHECK(job(girl("School", "Eve"), "PrevDayJob") == "Medicine Course");
    CHECK(job(girl("School", "Eve"), "PrevNightJob") == "Crafts Course");
    auto* prisoner = root.FirstChildElement("PrisonGirls")->FirstChildElement("Girl");
    CHECK(job(prisoner, "DayJob") == "Shepherd");
    CHECK(job(prisoner, "NightJob") == "Rancher");

    // every name in it is a job of the game; the last note is about the household
    REQUIRE(report.Notes.size() == 4);
    CHECK(report.Notes[0].find("Cyd Fox has a new job there.") != std::string::npos);
    CHECK(report.Notes[1].find("the courses of Eve Ash") != std::string::npos);
    CHECK(report.Notes[2].find("Ivy Oak goes there.") != std::string::npos);
    CHECK(report.Notes[2].find("Ann Lee has free time now.") != std::string::npos);
}
