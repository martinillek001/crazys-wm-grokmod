/*
 * Tests for the fixes of stage 1 of the rebuild (see CHANGES.md): money that was charged twice or never, the town
 * prison, the time bonus of objectives.
 */

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "xml/util.h"
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "PrisonActions.h"
#include "cGold.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "buildings/cDungeon.h"
#include "buildings/src/clinic/cClinic.h"
#include "buildings/src/clinic/ClinicJobs.h"
#include "jobs/cJobManager.h"
#include "cEvents.h"

namespace {
    /// Not a random girl: random traits could make her refuse work or block a treatment.
    std::shared_ptr<sGirl> obedient_girl(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 100);
        girl->set_stat(STAT_INTELLIGENCE, 80);
        girl->set_skill_direct(SKILL_MEDICINE, 80);
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }

    bool has_event_containing(sGirl& girl, const std::string& text) {
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos)
                return true;
        }
        return false;
    }

    void set_gold(int amount) {
        g_Game->gold().misc_credit(amount - g_Game->gold().ival());
        REQUIRE(g_Game->gold().ival() == amount);
    }

    std::shared_ptr<sGirl> prisoner() {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        g_Game->girl_pool().TakeGirl(girl.get());
        return girl;
    }
}

TEST_CASE("buying a girl out of the town prison is paid once") {
    test_game::sHeadlessGame game;
    auto girl = prisoner();
    sGirl* inmate = girl.get();
    g_Game->GetPrison().AddGirl(girl);

    const int cost = prison::release_cost(*inmate);
    REQUIRE(cost > 0);
    g_Game->gold().misc_credit(cost + 1000 - g_Game->gold().ival());
    REQUIRE(g_Game->gold().ival() == cost + 1000);

    REQUIRE(prison::buy_release(*inmate, *game.brothel));
    CHECK(g_Game->GetPrison().num() == 0);
    CHECK(game.brothel->num_girls() == 1);
    CHECK(g_Game->gold().ival() == 1000);
    // the end of the week must not charge her release a second time
    g_Game->gold().week_end();
    CHECK(g_Game->gold().ival() == 1000);
}

TEST_CASE("a prisoner the player cannot afford stays in prison") {
    test_game::sHeadlessGame game;
    auto girl = prisoner();
    sGirl* inmate = girl.get();
    g_Game->GetPrison().AddGirl(girl);
    g_Game->gold().misc_credit(-g_Game->gold().ival());

    CHECK_FALSE(prison::buy_release(*inmate, *game.brothel));
    CHECK(g_Game->GetPrison().num() == 1);
    CHECK(g_Game->gold().ival() == 0);
}

TEST_CASE("the player is told when the town lets a prisoner go") {
    test_game::sHeadlessGame game;
    g_Game->GetPrison().AddGirl(prisoner());
    // 10% a week; after 300 weeks the chance that she is still there is below 1e-13
    for (int week = 0; week < 300 && g_Game->GetPrison().num() > 0; ++week) {
        prison::weekly_release();
    }
    REQUIRE(g_Game->GetPrison().num() == 0);
    CHECK(game.sink->has_message_containing("was let go from the town prison"));
}

TEST_CASE("a forced consumable cost is paid at the end of the week") {
    // the matron's potions and the drinks a barmaid has to buy are forced costs; they were never paid
    test_game::sHeadlessGame game;
    set_gold(100);
    REQUIRE(g_Game->gold().consumable_cost(30, true));
    CHECK(g_Game->gold().ival() == 100);
    g_Game->gold().week_end();
    CHECK(g_Game->gold().ival() == 70);
}

TEST_CASE("an operation in the clinic is paid once, when it starts") {
    test_game::sHeadlessGame game;
    auto& clinic = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
    clinic.m_NumRooms = 20;
    obedient_girl(clinic, JOB_DOCTOR);
    obedient_girl(clinic, JOB_NURSE);
    auto patient = obedient_girl(clinic, JOB_BOOBJOB);
    const auto* surgery = dynamic_cast<const SurgeryJob*>(g_Game->job_manager().get_job(JOB_BOOBJOB));
    REQUIRE(surgery);
    const int price = surgery->price();
    REQUIRE(price > 0);
    const std::string paid = "You paid " + std::to_string(price) + " gold for the operation";

    set_gold(10000);
    g_Game->NextWeek();
    CHECK(patient->get_active_treatment() == JOB_BOOBJOB);
    CHECK(patient->get_treatment_progress() > 0);
    CHECK(has_event_containing(*patient, paid));

    // the operation takes more than a week; the second week is not charged again
    if (patient->get_active_treatment() == JOB_BOOBJOB) {
        g_Game->NextWeek();
        CHECK_FALSE(has_event_containing(*patient, paid));
    }
}

TEST_CASE("a patient the player cannot afford goes back to the waiting room") {
    test_game::sHeadlessGame game;
    auto& clinic = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
    clinic.m_NumRooms = 20;
    obedient_girl(clinic, JOB_DOCTOR);
    auto patient = obedient_girl(clinic, JOB_BOOBJOB);

    set_gold(0);
    g_Game->NextWeek();
    CHECK(patient->m_DayJob == JOB_RESTING);
    CHECK(patient->get_active_treatment() != JOB_BOOBJOB);
    CHECK(has_event_containing(*patient, "cannot afford the operation"));
}

TEST_CASE("no item is defined twice with the same data") {
    // Items with the same name and different data are variants on purpose (the outcomes of Underground Plastic
    // Surgery, a shop and a catacomb version); identical variants among them weigh the outcomes. An item whose every
    // definition is the same was copied by mistake, and the copies only made it more common in the shop.
    std::map<std::string, std::vector<std::string>> definitions;
    for (const auto& entry : std::filesystem::directory_iterator("Resources/Items")) {
        if (entry.path().extension() != ".itemsx") continue;
        auto doc = LoadXMLDocument(entry.path().string());
        for (auto* el = doc->RootElement()->FirstChildElement("Item"); el; el = el->NextSiblingElement("Item")) {
            tinyxml2::XMLPrinter printer(nullptr, true);
            el->Accept(&printer);
            definitions[el->Attribute("Name") ? el->Attribute("Name") : ""].emplace_back(printer.CStr());
        }
    }
    CHECK(definitions.size() > 800);
    for (const auto& [name, texts] : definitions) {
        if (texts.size() < 2) continue;
        const bool all_same = std::all_of(texts.begin(), texts.end(), [&](const std::string& t) { return t == texts.front(); });
        if (all_same) {
            FAIL_CHECK("item '" << name << "' is defined " << texts.size() << " times with the same data");
        }
    }
}
