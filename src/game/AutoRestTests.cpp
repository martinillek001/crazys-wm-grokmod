/*
 * Tests for "Auto Rest Girls": the per-building switch that gives tired girls free time
 * (at 75% tiredness) and gives them their old day and night jobs back (at 50% tiredness).
 */

#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "cEvents.h"
#include "cLuaScript.h"
#include <deque>

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// A fresh headless game with one brothel; restores the previous global game afterwards.
    struct AutoRestGame {
        AutoRestGame() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->m_MaxNumRooms = 250;
        }
        ~AutoRestGame() {
            g_Game = std::move(previous);
        }

        std::unique_ptr<IGame> previous;
        cBuilding* brothel = nullptr;
    };

    /// Stands in for the player while whole weeks are run: there is no window manager in the tests, but the jobs can
    /// start Lua events that show dialogs (e.g. a customer who does not pay). Everything that is shown is queued and
    /// clicked away after the week, the way a player would.
    class cClickThroughScriptUI : public scripting::IScriptUI {
    public:
        cClickThroughScriptUI() : m_Previous(scripting::set_script_ui(this)) {}
        ~cClickThroughScriptUI() override { scripting::set_script_ui(m_Previous); }

        void ShowMessage(std::string, std::function<void()> on_closed) override {
            m_Pending.push_back([cb = std::move(on_closed)]() { cb(); });
        }
        void ShowChoice(std::string, std::vector<std::string>, std::function<void(int)> on_choice) override {
            m_Pending.push_back([cb = std::move(on_choice)]() { cb(0); });
        }

        void answer_all() {
            int guard = 0;
            while (!m_Pending.empty()) {
                REQUIRE(++guard < 10000);
                auto next = std::move(m_Pending.front());
                m_Pending.pop_front();
                next();
            }
        }

    private:
        scripting::IScriptUI* m_Previous;
        std::deque<std::function<void()>> m_Pending;
    };

    std::shared_ptr<sGirl> make_girl(JOBS day, JOBS night, int tiredness) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        girl->set_stat(STAT_TIREDNESS, tiredness);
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
}

TEST_CASE("auto rest sends a tired girl to rest and gives her jobs back once she has rested") {
    AutoRestGame game;
    auto girl = make_girl(JOB_CLEANING, JOB_SECURITY, 74);

    SUBCASE("below 75% nothing happens") {
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::NONE);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
        CHECK_FALSE(auto_rest::is_resting(*girl));
    }

    SUBCASE("switched off, nothing happens even when exhausted") {
        girl->set_stat(STAT_TIREDNESS, 100);
        CHECK(auto_rest::update_girl(*girl, false) == auto_rest::EResult::NONE);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("full cycle: 75% -> free time, stays resting above 50%, back to work at 50%") {
        girl->set_stat(STAT_TIREDNESS, 75);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);
        CHECK(girl->m_DayJob == JOB_RESTING);
        CHECK(girl->m_NightJob == JOB_RESTING);
        CHECK(auto_rest::is_resting(*girl));
        CHECK(auto_rest::original_job(*girl, false) == JOB_CLEANING);
        CHECK(auto_rest::original_job(*girl, true) == JOB_SECURITY);

        // still too tired: keeps resting, even when she drops below 75%
        for (int t : {90, 75, 60, 51}) {
            girl->set_stat(STAT_TIREDNESS, t);
            CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::NONE);
            CHECK(girl->m_DayJob == JOB_RESTING);
            CHECK(girl->m_NightJob == JOB_RESTING);
        }

        girl->set_stat(STAT_TIREDNESS, 50);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
        CHECK_FALSE(auto_rest::is_resting(*girl));

        // and it can happen again
        girl->set_stat(STAT_TIREDNESS, 80);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);
    }

    SUBCASE("a girl who is much less tired goes straight back") {
        girl->set_stat(STAT_TIREDNESS, 100);
        auto_rest::update_girl(*girl, true);
        girl->set_stat(STAT_TIREDNESS, 0);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("turning the switch off gives the jobs back at once") {
        girl->set_stat(STAT_TIREDNESS, 90);
        auto_rest::update_girl(*girl, true);
        CHECK(auto_rest::update_girl(*girl, false) == auto_rest::EResult::BACK_TO_WORK);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
        CHECK_FALSE(auto_rest::is_resting(*girl));
    }
}

TEST_CASE("auto rest respects free time and jobs that may not be interrupted") {
    AutoRestGame game;

    SUBCASE("a shift that already is free time is not remembered") {
        auto girl = make_girl(JOB_RESTING, JOB_SECURITY, 80);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);
        CHECK(auto_rest::original_job(*girl, false) == JOB_UNSET);
        CHECK(auto_rest::original_job(*girl, true) == JOB_SECURITY);
        girl->set_stat(STAT_TIREDNESS, 40);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
        CHECK(girl->m_DayJob == JOB_RESTING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("a girl with free time in both shifts is left alone") {
        auto girl = make_girl(JOB_RESTING, JOB_RESTING, 100);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::NONE);
        CHECK_FALSE(auto_rest::is_resting(*girl));
    }

    SUBCASE("jobs rejected by may_interrupt keep running") {
        auto girl = make_girl(JOB_CLEANING, JOB_SECURITY, 80);
        auto only_night = [](JOBS job) { return job != JOB_CLEANING; };
        CHECK(auto_rest::update_girl(*girl, true, only_night) == auto_rest::EResult::SENT_TO_REST);
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_RESTING);

        auto nothing = [](JOBS) { return false; };
        auto other = make_girl(JOB_CLEANING, JOB_SECURITY, 80);
        CHECK(auto_rest::update_girl(*other, true, nothing) == auto_rest::EResult::NONE);
        CHECK(other->m_DayJob == JOB_CLEANING);
        CHECK(other->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("treatments are not interrupted, regular jobs are") {
        CHECK(auto_rest::may_interrupt_job(JOB_CLEANING));
        CHECK(auto_rest::may_interrupt_job(JOB_SECURITY));
        CHECK(auto_rest::may_interrupt_job(JOB_MATRON));
        CHECK_FALSE(auto_rest::may_interrupt_job(JOB_GETHEALING));
        CHECK_FALSE(auto_rest::may_interrupt_job(JOB_CUREDISEASES));
        CHECK_FALSE(auto_rest::may_interrupt_job(JOB_BOOBJOB));
        CHECK_FALSE(auto_rest::may_interrupt_job(JOB_THERAPY));
    }
}

TEST_CASE("a job the player sets by hand during auto rest wins") {
    AutoRestGame game;
    auto girl = make_girl(JOB_CLEANING, JOB_SECURITY, 90);
    REQUIRE(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);

    SUBCASE("one shift changed: that shift is the player's, the other one still comes back") {
        girl->m_DayJob = JOB_ADVERTISING;
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::NONE);
        CHECK(auto_rest::original_job(*girl, false) == JOB_UNSET);
        CHECK(auto_rest::original_job(*girl, true) == JOB_SECURITY);
        CHECK(girl->m_DayJob == JOB_ADVERTISING);
        CHECK(girl->m_NightJob == JOB_RESTING);

        girl->set_stat(STAT_TIREDNESS, 30);
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
        CHECK(girl->m_DayJob == JOB_ADVERTISING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("both shifts changed: auto rest ends and changes nothing") {
        girl->m_DayJob = JOB_ADVERTISING;
        girl->m_NightJob = JOB_CUSTOMERSERVICE;
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::CANCELLED);
        CHECK_FALSE(auto_rest::is_resting(*girl));
        CHECK(girl->m_DayJob == JOB_ADVERTISING);
        CHECK(girl->m_NightJob == JOB_CUSTOMERSERVICE);

        // she is still tired, so the next check sends her to rest from her new jobs
        CHECK(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);
        CHECK(auto_rest::original_job(*girl, false) == JOB_ADVERTISING);
        CHECK(auto_rest::original_job(*girl, true) == JOB_CUSTOMERSERVICE);
    }

    SUBCASE("a full job reset forgets the remembered jobs") {
        girl->FullJobReset(JOB_RESTING);
        CHECK_FALSE(auto_rest::is_resting(*girl));
    }
}

TEST_CASE("the building applies auto rest to its girls and tells the player") {
    AutoRestGame game;
    auto& brothel = *game.brothel;
    CHECK_FALSE(brothel.auto_rest_girls());

    auto tired = make_girl(JOB_CLEANING, JOB_SECURITY, 80);
    auto fresh = make_girl(JOB_CLEANING, JOB_SECURITY, 10);
    brothel.add_girl(tired, true);
    brothel.add_girl(fresh, true);

    // switched off: nothing happens
    brothel.apply_auto_rest();
    CHECK(tired->m_DayJob == JOB_CLEANING);

    brothel.set_auto_rest_girls(true);
    brothel.apply_auto_rest();
    CHECK(tired->m_DayJob == JOB_RESTING);
    CHECK(tired->m_NightJob == JOB_RESTING);
    CHECK(fresh->m_DayJob == JOB_CLEANING);
    CHECK(has_event_containing(*tired, "Auto Rest Girls"));
    CHECK_FALSE(has_event_containing(*fresh, "Auto Rest Girls"));

    tired->set_stat(STAT_TIREDNESS, 45);
    brothel.apply_auto_rest();
    CHECK(tired->m_DayJob == JOB_CLEANING);
    CHECK(tired->m_NightJob == JOB_SECURITY);
    CHECK(has_event_containing(*tired, "rested enough"));

    SUBCASE("a girl that leaves the building forgets her remembered jobs") {
        tired->set_stat(STAT_TIREDNESS, 90);
        brothel.apply_auto_rest();
        REQUIRE(auto_rest::is_resting(*tired));
        auto removed = brothel.remove_girl(tired.get());
        CHECK_FALSE(auto_rest::is_resting(*removed));
    }
}

TEST_CASE("the auto rest switch and the remembered jobs survive save and load") {
    AutoRestGame game;

    SUBCASE("building switch") {
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Building");
        doc.InsertFirstChild(root);

        game.brothel->set_auto_rest_girls(true);
        game.brothel->save_settings_xml(*root);
        CHECK(root->BoolAttribute("AutoRestGirls", false));

        sBrothel loaded;
        loaded.load_settings_xml(*root);
        CHECK(loaded.auto_rest_girls());

        // old saves don't have the attribute: switched off
        root->DeleteAttribute("AutoRestGirls");
        sBrothel old;
        old.set_auto_rest_girls(true);
        old.load_settings_xml(*root);
        CHECK_FALSE(old.auto_rest_girls());
    }

    SUBCASE("remembered jobs of a girl") {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->m_DayJob = JOB_CLEANING;
        girl->m_NightJob = JOB_SECURITY;
        girl->set_stat(STAT_TIREDNESS, 90);
        REQUIRE(auto_rest::update_girl(*girl, true) == auto_rest::EResult::SENT_TO_REST);

        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Girls");
        doc.InsertFirstChild(root);
        auto& el = girl->SaveGirlXML(*root);
        CHECK(el.Attribute("AutoRestDayJob") != nullptr);
        CHECK(el.Attribute("AutoRestNightJob") != nullptr);

        sGirl loaded(false);
        REQUIRE(loaded.LoadGirlXML(&el));
        CHECK(loaded.m_DayJob == JOB_RESTING);
        CHECK(loaded.m_NightJob == JOB_RESTING);
        CHECK(auto_rest::original_job(loaded, false) == JOB_CLEANING);
        CHECK(auto_rest::original_job(loaded, true) == JOB_SECURITY);

        // a girl that is not auto resting writes no attributes, and old saves load as "not resting"
        girl->set_stat(STAT_TIREDNESS, 0);
        REQUIRE(auto_rest::update_girl(*girl, true) == auto_rest::EResult::BACK_TO_WORK);
        auto& el2 = girl->SaveGirlXML(*root);
        CHECK(el2.Attribute("AutoRestDayJob") == nullptr);
        CHECK(el2.Attribute("AutoRestNightJob") == nullptr);
        sGirl old(false);
        old.m_AutoRestDayJob = JOB_CLEANING;
        REQUIRE(old.LoadGirlXML(&el2));
        CHECK_FALSE(auto_rest::is_resting(old));
    }
}

TEST_CASE("weeks run with auto rest switched on") {
    AutoRestGame game;
    cClickThroughScriptUI ui;
    game.brothel->set_auto_rest_girls(true);
    for (int i = 0; i < 4; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->set_stat(STAT_TIREDNESS, 60 + 10 * i);
        game.brothel->add_girl(girl);
        girl->m_DayJob = JOB_CLEANING;
        girl->m_NightJob = JOB_CLEANING;
    }

    bool saw_auto_rest = false;
    for (int week = 0; week < 8; ++week) {
        CHECK_NOTHROW(g_Game->NextWeek());
        ui.answer_all();
        game.brothel->girls().apply([&](sGirl& girl) {
            if (girl.is_dead()) return;
            saw_auto_rest = saw_auto_rest || has_event_containing(girl, "Auto Rest Girls");
            // invariant: a remembered job always belongs to a shift that is on free time
            if (auto_rest::original_job(girl, false) != JOB_UNSET) CHECK(girl.m_DayJob == JOB_RESTING);
            if (auto_rest::original_job(girl, true) != JOB_UNSET) CHECK(girl.m_NightJob == JOB_RESTING);
        });
    }
    // the girls started at 60-90% tiredness, so auto rest must have kicked in at some point
    CHECK(saw_auto_rest);
}

TEST_CASE("the auto rest thresholds can be set per building") {
    AutoRestGame game;
    auto& brothel = *game.brothel;
    CHECK(brothel.auto_rest_start() == 75);
    CHECK(brothel.auto_rest_end() == 50);

    SUBCASE("thresholds are kept in range and apart") {
        int start = 150, end = -10;
        auto_rest::normalize_thresholds(start, end);
        CHECK(start == 100);
        CHECK(end == 0);

        start = 0; end = 0;
        auto_rest::normalize_thresholds(start, end);
        CHECK(start == auto_rest::MIN_START_TIREDNESS);
        CHECK(end == 0);

        // lowering "rest at" below "back at" pushes "back at" down ...
        brothel.set_auto_rest_thresholds(40, 50, false);
        CHECK(brothel.auto_rest_start() == 40);
        CHECK(brothel.auto_rest_end() == 35);
        // ... and raising "back at" above "rest at" pushes "rest at" up
        brothel.set_auto_rest_thresholds(40, 60, true);
        CHECK(brothel.auto_rest_start() == 65);
        CHECK(brothel.auto_rest_end() == 60);
        brothel.set_auto_rest_thresholds(100, 100, true);
        CHECK(brothel.auto_rest_start() == 100);
        CHECK(brothel.auto_rest_end() == 95);
    }

    SUBCASE("the building uses its own thresholds") {
        brothel.set_auto_rest_girls(true);
        brothel.set_auto_rest_thresholds(60, 20);
        auto girl = make_girl(JOB_CLEANING, JOB_SECURITY, 60);
        brothel.add_girl(girl, true);
        brothel.apply_auto_rest();
        CHECK(girl->m_DayJob == JOB_RESTING);
        girl->set_stat(STAT_TIREDNESS, 25);
        brothel.apply_auto_rest();
        CHECK(girl->m_DayJob == JOB_RESTING);
        girl->set_stat(STAT_TIREDNESS, 20);
        brothel.apply_auto_rest();
        CHECK(girl->m_DayJob == JOB_CLEANING);
        CHECK(girl->m_NightJob == JOB_SECURITY);
    }

    SUBCASE("thresholds survive save and load, old saves get the defaults") {
        brothel.set_auto_rest_thresholds(90, 30);
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Building");
        doc.InsertFirstChild(root);
        brothel.save_settings_xml(*root);
        sBrothel loaded;
        loaded.load_settings_xml(*root);
        CHECK(loaded.auto_rest_start() == 90);
        CHECK(loaded.auto_rest_end() == 30);

        root->DeleteAttribute("AutoRestStart");
        root->DeleteAttribute("AutoRestEnd");
        sBrothel old;
        old.set_auto_rest_thresholds(90, 30);
        old.load_settings_xml(*root);
        CHECK(old.auto_rest_start() == 75);
        CHECK(old.auto_rest_end() == 50);

        // broken values are repaired
        root->SetAttribute("AutoRestStart", 30);
        root->SetAttribute("AutoRestEnd", 80);
        sBrothel broken;
        broken.load_settings_xml(*root);
        CHECK(broken.auto_rest_start() == 30);
        CHECK(broken.auto_rest_end() == 25);
    }
}

TEST_CASE("between turns the auto rest jobs match the tiredness shown") {
    // Regression: the check only ran at the start of a shift. A girl who got tired during the night shift was shown
    // working at 98% tiredness until the next turn, while a girl who had already rested down to 44% was still shown
    // on free time, so it looked as if auto rest had picked the wrong girl.
    AutoRestGame game;
    cClickThroughScriptUI ui;
    game.brothel->set_auto_rest_girls(true);
    for (int i = 0; i < 6; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        girl->set_stat(STAT_TIREDNESS, 40 + 10 * i);
        game.brothel->add_girl(girl);
        girl->m_DayJob = JOB_WHOREBROTHEL;
        girl->m_NightJob = JOB_WHOREBROTHEL;
    }
    for (int week = 0; week < 6; ++week) {
        g_Game->NextWeek();
        ui.answer_all();
        game.brothel->girls().apply([&](sGirl& girl) {
            if (girl.is_dead()) return;
            INFO("week ", week, ", tiredness ", girl.tiredness());
            if (girl.tiredness() >= auto_rest::START_TIREDNESS) {
                CHECK(girl.m_DayJob == JOB_RESTING);
                CHECK(girl.m_NightJob == JOB_RESTING);
            }
            if (girl.tiredness() <= auto_rest::END_TIREDNESS) {
                CHECK_FALSE(auto_rest::is_resting(girl));
            }
        });
    }
}

TEST_CASE("turning auto rest on applies it at once") {
    AutoRestGame game;
    auto girl = make_girl(JOB_CLEANING, JOB_SECURITY, 98);
    game.brothel->add_girl(girl, true);
    game.brothel->set_auto_rest_girls(true);
    game.brothel->apply_auto_rest();    // what the checkbox does
    CHECK(girl->m_DayJob == JOB_RESTING);
    game.brothel->set_auto_rest_girls(false);
    game.brothel->apply_auto_rest();
    CHECK(girl->m_DayJob == JOB_CLEANING);
    CHECK(girl->m_NightJob == JOB_SECURITY);
}
