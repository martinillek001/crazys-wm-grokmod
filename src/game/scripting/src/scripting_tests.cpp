/*
 * Copyright 2019-2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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

#include <deque>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include "doctest.h"
#include "IGame.h"
#include "cInventory.h"
#include "Inventory.h"
#include "events.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "scripting/IScriptManager.h"
#include "scripting/sLuaParameter.h"
#include "traits/ids.h"
#include "cLuaScript.h"
#include "interface/fwd.hpp"

using namespace scripting;

namespace {
    void ensure_game() {
        if(!g_Game) {
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
    }

    /// Writes the given lua source to a temporary file, loads it into a fresh script and removes the file again.
    struct sTestScript {
        explicit sTestScript(const std::string& source) {
            auto path = std::filesystem::temp_directory_path() / "wm_scripting_test.lua";
            {
                std::ofstream out(path);
                out << source;
            }
            try {
                script.LoadSource(path.string());
            } catch (...) {
                std::filesystem::remove(path);
                throw;
            }
            std::filesystem::remove(path);
        }

        cLuaScript script;
    };

    const char* ITEM = "AIDS Cure";

    std::string run_string(cLuaScript& script, const char* function) {
        auto result = script.RunSynchronous(function, {});
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::get<std::string>(result);
    }
}

TEST_CASE("lua player inventory") {
    ensure_game();
    REQUIRE(g_Game->inventory_manager().GetItem(ITEM) != nullptr);
    auto& inventory = g_Game->player().inventory();
    // start with a clean slate
    g_Game->player().remove_item(g_Game->inventory_manager().GetItem(ITEM), 1000);
    REQUIRE(inventory.get_num_items(std::string(ITEM)) == 0);

    sTestScript test(R"LUA(
        function Sequence()
            local out = {}
            table.insert(out, tostring(wm.PlayerHasItem("AIDS Cure")))
            table.insert(out, tostring(wm.GetPlayerItemCount("AIDS Cure")))
            table.insert(out, tostring(wm.GivePlayerItem("AIDS Cure", 3)))
            table.insert(out, tostring(wm.PlayerHasItem("AIDS Cure")))
            table.insert(out, tostring(wm.PlayerHasItem("AIDS Cure", 3)))
            table.insert(out, tostring(wm.PlayerHasItem("AIDS Cure", 4)))
            table.insert(out, tostring(wm.GivePlayerItem("AIDS Cure")))
            table.insert(out, tostring(wm.GetPlayerItemCount("AIDS Cure")))
            table.insert(out, tostring(wm.TakePlayerItem("AIDS Cure", 2)))
            table.insert(out, tostring(wm.GetPlayerItemCount("AIDS Cure")))
            -- taking more than available only removes what is there
            table.insert(out, tostring(wm.TakePlayerItem("AIDS Cure", 10)))
            table.insert(out, tostring(wm.PlayerHasItem("AIDS Cure")))
            table.insert(out, tostring(wm.TakePlayerItem("AIDS Cure")))
            return table.concat(out, " ")
        end

        function UnknownItems()
            local out = {}
            -- queries are lenient, like girl:has_item
            table.insert(out, tostring(wm.PlayerHasItem("No Such Item")))
            table.insert(out, tostring(wm.GetPlayerItemCount("No Such Item")))
            -- modifications of non-existent items are an error
            table.insert(out, tostring((pcall(wm.GivePlayerItem, "No Such Item"))))
            table.insert(out, tostring((pcall(wm.TakePlayerItem, "No Such Item"))))
            -- invalid amounts
            table.insert(out, tostring((pcall(wm.GivePlayerItem, "AIDS Cure", 0))))
            table.insert(out, tostring((pcall(wm.TakePlayerItem, "AIDS Cure", -1))))
            table.insert(out, tostring((pcall(wm.PlayerHasItem, "AIDS Cure", 0))))
            -- missing argument
            table.insert(out, tostring((pcall(wm.GivePlayerItem))))
            return table.concat(out, " ")
        end

        function InventoryFull()
            -- the inventory holds at most 999 items per type
            local first = wm.GivePlayerItem("AIDS Cure", 999)
            local second = wm.GivePlayerItem("AIDS Cure", 1)
            return tostring(first) .. " " .. tostring(second) .. " " .. tostring(wm.GetPlayerItemCount("AIDS Cure"))
        end
    )LUA");

    SUBCASE("give, check and take") {
        CHECK(run_string(test.script, "Sequence") ==
              "false 0 true true true false true 4 2 2 2 false 0");
        CHECK(inventory.get_num_items(std::string(ITEM)) == 0);
    }

    SUBCASE("changes show up in the C++ inventory") {
        test.script.RunSynchronous("Sequence", {});
        // Sequence leaves nothing behind, so add something from lua again and look at it from the C++ side.
        sTestScript give(R"LUA(function Give() wm.GivePlayerItem("AIDS Cure", 5) return "ok" end)LUA");
        CHECK(run_string(give.script, "Give") == "ok");
        CHECK(g_Game->player().has_item(ITEM, 5) != nullptr);
        CHECK(inventory.get_num_items(std::string(ITEM)) == 5);
        g_Game->player().remove_item(g_Game->inventory_manager().GetItem(ITEM), 5);
    }

    SUBCASE("unknown items and invalid arguments") {
        CHECK(run_string(test.script, "UnknownItems") == "false 0 false false false false false false");
        CHECK(inventory.get_num_items(std::string(ITEM)) == 0);
    }

    SUBCASE("full inventory") {
        CHECK(run_string(test.script, "InventoryFull") == "true false 999");
        g_Game->player().remove_item(g_Game->inventory_manager().GetItem(ITEM), 999);
    }
}

TEST_CASE("lua async scripts that never yield") {
    ensure_game();
    sTestScript test(R"LUA(
        function Quick() return 42 end
        function Nothing() end
        function Broken() error("this script is supposed to fail") end
    )LUA");

    SUBCASE("done handler is called when the script finishes without yielding") {
        bool called = false;
        sScriptValue value;
        test.script.RunAsync("Quick", {}, [&](sScriptValue v) { called = true; value = std::move(v); });
        CHECK(called);
        REQUIRE(std::holds_alternative<float>(value));
        CHECK(std::get<float>(value) == 42.f);
    }

    SUBCASE("done handler is called for scripts without return value") {
        bool called = false;
        test.script.RunAsync("Nothing", {}, [&](sScriptValue v) { called = std::holds_alternative<std::monostate>(v); });
        CHECK(called);
    }

    SUBCASE("done handler is called for scripts that fail") {
        bool called = false;
        test.script.RunAsync("Broken", {}, [&](sScriptValue) { called = true; });
        CHECK(called);
    }

    SUBCASE("running without a done handler is fine") {
        test.script.RunAsync("Quick", {});
        test.script.RunAsync("Nothing", {});
    }
}

TEST_CASE("default event handlers") {
    ensure_game();

    SUBCASE("next-week") {
        auto& global = g_Game->script_manager().GetGlobalEventMapping();
        REQUIRE(global->HasEvent(events::NEXT_WEEK));
        CHECK(std::string(events::NEXT_WEEK) == "next-week");

        // the default handler does nothing, so it finishes immediately.
        auto handle = global->RunAsync(events::NEXT_WEEK, {});
        REQUIRE(handle != nullptr);
        CHECK(handle->is_finished());

        // ... and even if the handler is set later, the callback still gets called.
        bool called = false;
        handle->SetDoneCallback([&](const sScriptValue&) { called = true; });
        CHECK(called);
    }

    SUBCASE("girl:bought") {
        CHECK(std::string(events::GIRL_BOUGHT) == "girl:bought");
        // lua girl parameters need the girl to be owned by a shared_ptr
        auto girl = std::make_shared<sGirl>(true);
        // girls get the handler from the default girl mapping
        CHECK(girl->m_EventMapping->GetEvent(events::GIRL_BOUGHT).script == "OnBought.lua");
        CHECK(girl->m_EventMapping->GetEvent(events::GIRL_BOUGHT).function == "OnBought");
        auto handle = girl->TriggerEvent(events::GIRL_BOUGHT);
        REQUIRE(handle != nullptr);
        CHECK(handle->is_finished());
    }

    SUBCASE("girls can override girl:bought") {
        sGirl girl(true);
        // use the other default girl handlers as stand-in, we just want to see the mapping change
        girl.m_EventMapping->SetEventHandler(events::GIRL_BOUGHT, "NextWeek.lua", "NextWeek");
        CHECK(girl.m_EventMapping->GetEvent(events::GIRL_BOUGHT).script == "NextWeek.lua");
        // other girls are not affected
        sGirl other(true);
        CHECK(other.m_EventMapping->GetEvent(events::GIRL_BOUGHT).script == "OnBought.lua");
    }
}


// ---------------------------------------------------------------------------------------------------------------------
// Async scripts that talk to the player
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    /// Stand-in for the player and the modal window: All messages and choices end up in one first-in-first-out
    /// queue, and the front element is what the player currently sees.
    class cFakeScriptUI : public IScriptUI {
    public:
        void ShowMessage(std::string text, std::function<void()> on_closed) override {
            m_Pending.push_back({std::move(text), std::move(on_closed), nullptr});
        }

        void ShowChoice(std::string question, std::vector<std::string> options, std::function<void(int)> on_choice) override {
            m_Pending.push_back({"?" + question, nullptr, std::move(on_choice)});
        }

        /// The player dismisses the message in front (or picks the given option, if it is a question).
        void answer(int choice = 0) {
            REQUIRE(!m_Pending.empty());
            auto front = std::move(m_Pending.front());
            m_Pending.pop_front();
            m_Seen.push_back(front.Text);
            if(front.OnChoice) front.OnChoice(choice);
            else front.OnClosed();
        }

        /// The player works through everything that is shown, including what is shown as a result of that.
        void answer_all() {
            int guard = 0;
            while(!m_Pending.empty()) {
                REQUIRE(++guard < 1000);
                answer();
            }
        }

        std::size_t num_pending() const { return m_Pending.size(); }
        const std::string& front() const { return m_Pending.front().Text; }
        /// everything the player has seen, in order.
        const std::vector<std::string>& seen() const { return m_Seen; }

    private:
        struct sPending {
            std::string Text;
            std::function<void()> OnClosed;
            std::function<void(int)> OnChoice;
        };
        std::deque<sPending> m_Pending;
        std::vector<std::string> m_Seen;
    };

    /// Replaces the UI of the scripts for the lifetime of the object
    struct sScopedScriptUI {
        explicit sScopedScriptUI(IScriptUI& ui) : m_Previous(set_script_ui(&ui)) {}
        ~sScopedScriptUI() { set_script_ui(m_Previous); }
        IScriptUI* m_Previous;
    };

    const char* QUEUE_TEST_SCRIPT = R"LUA(
        function Greet(girl)
            Dialog("Hello ${name}")
            Dialog("Bye ${name}")
            return girl:name()
        end

        function Talk(girl)
            Dialog(girl:name() .. " says 1")
            Dialog(girl:name() .. " says 2")
        end

        function Global()
            Dialog("global 1")
            Dialog("global 2")
        end

        function Chain(girl)
            Dialog("chain 1")
            girl:trigger("test:nested")
            Dialog("chain 2")
        end

        function Nested(girl)
            Dialog("nested 1")
            Dialog("nested 2")
        end

        function Empty()
            Dialog("")
            Dialog("after empty")
            return 7
        end

        function TriggerAll(girl)
            girl:trigger("test:multi.*")
            Dialog("after all")
        end

        function Ask(girl)
            local choice = ChoiceBox("Pick one", "a", "b")
            Dialog("picked " .. choice)
        end

        function Broken(girl)
            Dialog("before error")
            error("this script is supposed to fail")
        end
    )LUA";

    /// A script manager with the test script above, and a mapping with some events for girls.
    struct sQueueTest {
        sQueueTest() {
            ensure_game();
            auto path = std::filesystem::temp_directory_path() / "wm_scripting_queue_test.lua";
            {
                std::ofstream out(path);
                out << QUEUE_TEST_SCRIPT;
            }
            manager = IScriptManager::createScriptManager();
            try {
                // scripts are loaded relative to the script directory
                auto relative = std::filesystem::relative(path, std::filesystem::current_path() / "Resources" / "Scripts");
                manager->LoadScript("test", relative.string());
            } catch (...) {
                std::filesystem::remove(path);
                throw;
            }
            std::filesystem::remove(path);

            girl_events = manager->CreateEventMapping("girl-test", "");
            girl_events->SetEventHandler("test:greet", "test", "Greet");
            girl_events->SetEventHandler("test:talk", "test", "Talk");
            girl_events->SetEventHandler("test:chain", "test", "Chain");
            girl_events->SetEventHandler("test:nested", "test", "Nested");
            girl_events->SetEventHandler("test:ask", "test", "Ask");
            girl_events->SetEventHandler("test:broken", "test", "Broken");
            girl_events->SetEventHandler("test:multi.a", "test", "Talk");
            girl_events->SetEventHandler("test:multi.b", "test", "Greet");
            girl_events->SetEventHandler("test:trigger-all", "test", "TriggerAll");

            auto& global = manager->GetGlobalEventMapping();
            global->SetEventHandler("test:global", "test", "Global");
            global->SetEventHandler("test:empty", "test", "Empty");
        }

        std::shared_ptr<sGirl> make_girl(const char* name) {
            auto girl = std::make_shared<sGirl>(true);
            girl->SetName(name, "", "Test");
            girl->m_EventMapping = girl_events;
            return girl;
        }

        std::unique_ptr<IScriptManager> manager;
        pEventMapping girl_events;
        cFakeScriptUI ui;
    };
}

TEST_CASE("lua girl context belongs to the running script") {
    ensure_game();
    sTestScript test(R"LUA(
        function Greet()
            local first = wm.InterpolateString("${name}")
            coroutine.yield()
            local second = wm.InterpolateString("${name}")
            return first .. "/" .. second
        end

        function NoGirl()
            return wm.InterpolateString("${name}")
        end
    )LUA");

    auto alice = std::make_shared<sGirl>(true);
    alice->SetName("Alice", "", "Test");
    auto bella = std::make_shared<sGirl>(true);
    bella->SetName("Bella", "", "Test");
    std::string alice_name = alice->Interpolate("${name}");
    std::string bella_name = bella->Interpolate("${name}");
    REQUIRE(alice_name != bella_name);

    SUBCASE("scripts that wait do not see the girl of scripts that started in the meantime") {
        std::string alice_result, bella_result;
        auto* alice_thread = test.script.RunAsync("Greet", {sLuaParameter(*alice)}, [&](sScriptValue v) {
            alice_result = std::get<std::string>(v);
        });
        auto* bella_thread = test.script.RunAsync("Greet", {sLuaParameter(*bella)}, [&](sScriptValue v) {
            bella_result = std::get<std::string>(v);
        });
        // both are waiting now
        CHECK(alice_result.empty());
        CHECK(bella_result.empty());
        alice_thread->resume(0);
        bella_thread->resume(0);
        CHECK(alice_result == alice_name + "/" + alice_name);
        CHECK(bella_result == bella_name + "/" + bella_name);
    }

    SUBCASE("scripts without a girl do not get the girl of a previous script") {
        test.script.RunAsync("Greet", {sLuaParameter(*alice)})->resume(0);
        CHECK(run_string(test.script, "NoGirl") == "${name}");
        std::string result;
        test.script.RunAsync("NoGirl", {}, [&](sScriptValue v) { result = std::get<std::string>(v); });
        CHECK(result == "${name}");
    }

    SUBCASE("synchronous scripts") {
        auto with_girl = [&](sGirl& girl) {
            auto result = test.script.RunSynchronous("NoGirl", {sLuaParameter(girl)});
            REQUIRE(std::holds_alternative<std::string>(result));
            return std::get<std::string>(result);
        };
        CHECK(with_girl(*alice) == alice_name);
        CHECK(with_girl(*bella) == bella_name);
        // the context does not stay around
        CHECK(run_string(test.script, "NoGirl") == "${name}");
    }
}

TEST_CASE("lua scripts show their messages one after the other") {
    sQueueTest test;
    sScopedScriptUI scoped_ui(test.ui);
    auto& ui = test.ui;
    auto alice = test.make_girl("Alice");
    auto bella = test.make_girl("Bella");
    std::string alice_name = alice->Interpolate("${name}");
    std::string bella_name = bella->Interpolate("${name}");

    SUBCASE("scripts of several girls") {
        auto first = alice->TriggerEvent("test:greet");
        auto second = bella->TriggerEvent("test:greet");
        auto third = alice->TriggerEvent("test:talk");

        // The player sees the first message of the first script, and nothing from the others yet.
        REQUIRE(ui.num_pending() == 1);
        CHECK(ui.front() == "Hello " + alice_name);
        CHECK(!first->is_finished());
        CHECK(!second->is_finished());
        CHECK(!third->is_finished());

        ui.answer();
        CHECK(ui.front() == "Bye " + alice_name);
        CHECK(!second->is_finished());
        ui.answer();
        // now the first script is done, and the second one begins
        CHECK(first->is_finished());
        CHECK(!second->is_finished());
        REQUIRE(ui.num_pending() == 1);
        CHECK(ui.front() == "Hello " + bella_name);

        ui.answer_all();
        CHECK(second->is_finished());
        CHECK(third->is_finished());
        CHECK(ui.seen() == std::vector<std::string>{
            "Hello " + alice_name, "Bye " + alice_name,
            "Hello " + bella_name, "Bye " + bella_name,
            alice_name + " says 1", alice_name + " says 2"});
    }

    SUBCASE("a global event and a girl event") {
        auto& global = test.manager->GetGlobalEventMapping();
        auto girl_event = alice->TriggerEvent("test:talk");
        auto global_event = global->RunAsync("test:global", {});
        auto another_girl_event = bella->TriggerEvent("test:talk");
        REQUIRE(ui.num_pending() == 1);

        ui.answer_all();
        CHECK(girl_event->is_finished());
        CHECK(global_event->is_finished());
        CHECK(another_girl_event->is_finished());
        CHECK(ui.seen() == std::vector<std::string>{
            alice_name + " says 1", alice_name + " says 2", "global 1", "global 2",
            bella_name + " says 1", bella_name + " says 2"});
    }

    SUBCASE("scripts that are started by a script run as part of it") {
        auto chain = alice->TriggerEvent("test:chain");
        auto other = bella->TriggerEvent("test:talk");
        REQUIRE(ui.num_pending() == 1);

        ui.answer_all();
        CHECK(chain->is_finished());
        CHECK(other->is_finished());
        CHECK(ui.seen() == std::vector<std::string>{
            "chain 1", "nested 1", "nested 2", "chain 2", bella_name + " says 1", bella_name + " says 2"});
    }

    SUBCASE("choices are part of the order too") {
        auto ask = alice->TriggerEvent("test:ask");
        auto talk = bella->TriggerEvent("test:talk");
        REQUIRE(ui.num_pending() == 1);
        CHECK(ui.front() == "?Pick one");
        ui.answer(1);
        CHECK(!ask->is_finished());
        CHECK(ui.front() == "picked 1");
        ui.answer_all();
        CHECK(ask->is_finished());
        CHECK(talk->is_finished());
        CHECK(ui.seen() == std::vector<std::string>{
            "?Pick one", "picked 1", bella_name + " says 1", bella_name + " says 2"});
    }

    SUBCASE("scripts that finish right away do not hold up others") {
        auto& global = test.manager->GetGlobalEventMapping();
        // The first one is waiting for the player, so the following two are queued.
        auto talk = alice->TriggerEvent("test:talk");
        auto empty = global->RunAsync("test:empty", {});
        auto after = bella->TriggerEvent("test:talk");
        ui.answer_all();
        CHECK(talk->is_finished());
        CHECK(empty->is_finished());
        CHECK(after->is_finished());
        REQUIRE(std::holds_alternative<float>(empty->result()));
        CHECK(std::get<float>(empty->result()) == 7.f);
    }
}

TEST_CASE("lua scripts without anything to show do not wait") {
    sQueueTest test;
    sScopedScriptUI scoped_ui(test.ui);
    auto& global = test.manager->GetGlobalEventMapping();

    // An empty message is not shown, so nobody could close it. The script must not wait for that.
    auto empty = global->RunAsync("test:empty", {});
    REQUIRE(test.ui.num_pending() == 1);
    CHECK(test.ui.front() == "after empty");
    CHECK(!empty->is_finished());

    // ... and it must not block the scripts that come after it
    auto talk = test.make_girl("Alice")->TriggerEvent("test:talk");
    CHECK(test.ui.num_pending() == 1);

    test.ui.answer_all();
    CHECK(empty->is_finished());
    CHECK(talk->is_finished());
}

TEST_CASE("lua scripts that fail do not block other scripts") {
    sQueueTest test;
    sScopedScriptUI scoped_ui(test.ui);
    auto broken = test.make_girl("Alice")->TriggerEvent("test:broken");
    auto talk = test.make_girl("Bella")->TriggerEvent("test:talk");
    REQUIRE(test.ui.num_pending() == 1);
    CHECK(test.ui.front() == "before error");

    // the script fails after the message has been closed
    test.ui.answer();
    CHECK(broken->is_finished());
    REQUIRE(test.ui.num_pending() == 1);
    CHECK(test.ui.front().find("says 1") != std::string::npos);

    test.ui.answer_all();
    CHECK(talk->is_finished());
}

TEST_CASE("lua scripts use Dialog and ChoiceBox of the API") {
    // The low level wm.Dialog and wm.ChoiceBox do not wait for the player. Scripts that use them directly run ahead
    // of their own messages, so only the functions from API.lua may be used in scripts.
    for(const auto& entry : std::filesystem::directory_iterator("Resources/Scripts")) {
        auto name = entry.path().filename().string();
        if(entry.path().extension() != ".lua" || name == "API.lua" || name == "_api.lua")
            continue;
        std::ifstream in(entry.path());
        std::string line;
        int line_number = 0;
        while(std::getline(in, line)) {
            ++line_number;
            INFO(name << ":" << line_number << ": " << line);
            CHECK(line.find("wm.Dialog(") == std::string::npos);
            CHECK(line.find("wm.ChoiceBox(") == std::string::npos);
        }
    }
}

TEST_CASE("lua scripts only name constants that exist") {
    // wm.TRAITS.MIND_BROKEN was none, and the script stopped with an error in the middle of the punishment
    ensure_game();
    const std::regex constant(R"(\bwm\.([A-Z_]+)\.([A-Za-z_0-9]+))");
    std::set<std::string> used;
    std::string source = "function Missing()\n  local missing = ''\n";
    for(const auto& entry : std::filesystem::directory_iterator("Resources/Scripts")) {
        if(entry.path().extension() != ".lua") continue;
        std::ifstream in(entry.path());
        std::string line;
        while(std::getline(in, line)) {
            line = line.substr(0, line.find("--"));
            for(std::sregex_iterator it(line.begin(), line.end(), constant), end; it != end; ++it) {
                if(!used.insert(it->str()).second) continue;
                const std::string table = (*it)[1], name = (*it)[2];
                source += "  if wm." + table + " == nil or wm." + table + "['" + name + "'] == nil then missing = missing .. ' " +
                          it->str() + "' end\n";
            }
        }
    }
    REQUIRE(used.size() > 50);
    source += "  return missing\nend\n";
    sTestScript test(source);
    CHECK(run_string(test.script, "Missing") == "");
}

TEST_CASE("lua trait progress counts once") {
    ensure_game();
    sTestScript test("function Drink(girl) return girl:progress_trait(wm.TRAITS.SOCIAL_DRINKER, 10) and 'yes' or 'no' end\n"
                     "function Forget(girl) return girl:progress_trait(wm.TRAITS.SOCIAL_DRINKER, -10) and 'yes' or 'no' end\n");
    auto girl = std::make_shared<sGirl>(false);
    girl->lose_trait(traits::SOCIAL_DRINKER);
    auto run = [&](const char* function) { return std::get<std::string>(test.script.RunSynchronous(function, {sLuaParameter(*girl)})); };
    CHECK(run("Forget") == "no");       // nothing to forget yet
    CHECK(girl->get_trait_progress().count(traits::SOCIAL_DRINKER) == 0);
    CHECK(run("Drink") == "no");
    CHECK(girl->get_trait_progress().at(traits::SOCIAL_DRINKER) == 10);
    for(int i = 2; i < 100; ++i) REQUIRE(run("Drink") == "no");
    CHECK(run("Drink") == "yes");
    CHECK(girl->has_active_trait(traits::SOCIAL_DRINKER));
    CHECK(run("Drink") == "no");
    CHECK(girl->get_trait_progress().count(traits::SOCIAL_DRINKER) == 0);
}

TEST_CASE("generic triggers run all handlers and can be waited for") {
    sQueueTest test;
    sScopedScriptUI scoped_ui(test.ui);
    auto alice = test.make_girl("Alice");

    SUBCASE("from C++") {
        // this returned nullptr
        auto handle = alice->TriggerEvent("test:multi.*");
        REQUIRE(handle != nullptr);
        CHECK(!handle->is_finished());
        bool called = false;
        handle->SetDoneCallback([&](const sScriptValue&) { called = true; });
        test.ui.answer();
        test.ui.answer();
        // the first handler is done, the second one still waits
        CHECK(!handle->is_finished());
        CHECK(!called);
        test.ui.answer_all();
        CHECK(handle->is_finished());
        CHECK(called);
        CHECK(test.ui.seen().size() == 4);
    }

    SUBCASE("from lua: girl:trigger waits for all handlers") {
        // this dereferenced the nullptr
        auto handle = alice->TriggerEvent("test:trigger-all");
        REQUIRE(handle != nullptr);
        test.ui.answer_all();
        CHECK(handle->is_finished());
        REQUIRE(test.ui.seen().size() == 5);
        CHECK(test.ui.seen().back() == "after all");
    }
}

TEST_CASE("abandoned scripts do not block the queue") {
    sQueueTest test;
    sScopedScriptUI scoped_ui(test.ui);
    cFakeScriptUI other_ui;
    auto alice = test.make_girl("Alice");
    auto bella = test.make_girl("Bella");

    auto talk = alice->TriggerEvent("test:talk");
    auto queued = bella->TriggerEvent("test:talk");
    REQUIRE(test.ui.num_pending() == 1);
    CHECK(!talk->is_finished());
    CHECK(!queued->is_finished());

    // The window with the message is gone (e.g. PopAll), so nobody will ever answer it.
    // Without this, every later script would be queued forever.
    test.manager->AbandonActiveScripts();
    CHECK(talk->is_finished());
    CHECK(queued->is_finished());

    sScopedScriptUI scoped_other(other_ui);
    auto later = alice->TriggerEvent("test:talk");
    CHECK(other_ui.num_pending() == 1);
    other_ui.answer_all();
    CHECK(later->is_finished());

    // if the abandoned script is resumed after all, it does not mess up the bookkeeping
    test.ui.answer_all();
    // (its remaining message goes to the current UI)
    other_ui.answer_all();
    auto again = bella->TriggerEvent("test:talk");
    CHECK(other_ui.num_pending() == 1);
    other_ui.answer_all();
    CHECK(again->is_finished());
}

namespace settings {
    extern const char* PREG_CHANCE_PLAYER;
    extern const char* PREG_CHANCE_GIRL;
}

TEST_CASE("lua player pregnancy") {
    ensure_game();
    auto old_girl = g_Game->settings().get_percent(settings::PREG_CHANCE_GIRL);
    auto old_player = g_Game->settings().get_percent(settings::PREG_CHANCE_PLAYER);
    // 50% fertility and 20% player chance: 10% per try
    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, sPercent(0.5f));
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, sPercent(0.2f));

    // scripts call 'girl:calc_player_pregnancy(good, factor)'. The function returns true if she got pregnant.
    sTestScript test(R"LUA(
        local TRIES = 4000

        local function count(girl, call)
            local n = 0
            for i = 1, TRIES do
                girl:clear_pregnancy()
                if call(girl) then n = n + 1 end
            end
            return "count:" .. tostring(n)
        end

        function Default(girl) return count(girl, function(g) return g:calc_player_pregnancy(false, 1.0) end) end
        function NoArguments(girl) return count(girl, function(g) return g:calc_player_pregnancy() end) end
        function FactorZero(girl) return count(girl, function(g) return g:calc_player_pregnancy(false, 0) end) end
        function FactorDouble(girl) return count(girl, function(g) return g:calc_player_pregnancy(false, 2.0) end) end
        function FactorOnly(girl) return count(girl, function(g) return g:calc_player_pregnancy(2.0) end) end
        function Group(girl) return count(girl, function(g) return g:calc_group_pregnancy(false, 0) end) end
    )LUA");

    auto girl = std::make_shared<sGirl>(true);
    auto rate = [&](const char* function) {
        auto result = test.script.RunSynchronous(function, {sLuaParameter(*girl)});
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::stod(std::get<std::string>(result).substr(6)) / 4000.0;
    };

    // (the tolerances are far outside of what randomness gives with 4000 tries)
    SUBCASE("the settings are used") {
        CHECK(rate("Default") == doctest::Approx(0.10).epsilon(0.25).scale(0.0));
        CHECK(rate("NoArguments") == doctest::Approx(0.10).epsilon(0.25).scale(0.0));
    }
    SUBCASE("the factor is used") {
        CHECK(rate("FactorZero") == 0.0);
        CHECK(rate("FactorDouble") == doctest::Approx(0.20).epsilon(0.25).scale(0.0));
        CHECK(rate("FactorOnly") == doctest::Approx(0.20).epsilon(0.25).scale(0.0));
        CHECK(rate("Group") == 0.0);
    }

    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, old_girl);
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, old_player);
}


namespace {
    /// Replaces the game's functions by stand-ins that only record what the script does.
    const char* MEET_TOWN_PREFIX = R"LUA(
        local events = {}
        local function ev(e) events[#events + 1] = e end
        local names = setmetatable({}, {__index = function(_, k) return k end})
        local girl_methods = {__index = function(_, k)
            if k == "has_trait" or k == "obey_check" or k == "skill_check" or k == "check_virginity" then
                return function() return math.random(100) <= 30 end
            end
            return function() return 0 end
        end}
        local function new_girl() return setmetatable({}, girl_methods) end
        local girl = new_girl()
        wm = setmetatable({
            TRAITS = names, IMG = names, ACTIVITIES = names, STATUS = names, STATS = names, SKILLS = names,
            Percent = function(p) return math.random(100) <= p end,
            Range = function(a, b) return math.random(a, b) end,
            UpdateImage = function() ev("image") end,
            AcquireGirl = function() ev("girl") end,
            CreateRandomGirl = new_girl,
        }, {__index = function(_, k)
            -- constants (wm.SPAWN, ...) are in capitals, everything else is a function
            if k:upper() == k then return names end
            return function() return 0 end
        end})
        function Dialog(text) ev("dialog:" .. tostring(text)) end
        function ChoiceBox(text, ...) ev("choice") return math.random(0, select('#', ...) - 1) end
        function RandomChoice(...) local n = select('#', ...) return (select(math.random(1, n), ...)) end
    )LUA";

    /// Runs the entry points of the script over and over with random decisions, and checks that the picture of
    /// the girl is shown before she is presented.
    const char* MEET_TOWN_SUFFIX = R"LUA(
        local function check(name, first_required)
            local seen_image, seen_choice = false, false
            for _, e in ipairs(events) do
                if e == "image" then
                    if name == "MeetTown" and not seen_choice then return "image before the guard is done" end
                    seen_image = true
                elseif e == "choice" then
                    seen_choice = true
                elseif e == "girl" or e:sub(1, 12) == "dialog:Girl:" then
                    if not seen_image then return "girl presented without an image: " .. e:sub(1, 60) end
                elseif e:sub(1, 7) == "dialog:" and first_required and not seen_image then
                    return "text before the image: " .. e:sub(1, 60)
                end
            end
            return nil
        end

        local entries = {
            {"MeetTown", function() MeetTown(girl) end},
            {"DecentCitizen", function() DecentCitizen(girl) end, true},
            {"LadyOfNegotiableAffection", function() LadyOfNegotiableAffection(girl) end, true},
            {"ShakeDown", function() ShakeDown(girl) end, true},
            {"SoloEncounter", function() SoloEncounter(girl) end, true},
            {"StripperOrWaitress", function() StripperOrWaitress(girl, 1) end},
            {"DefendBrothel", function() DefendBrothel(girl) end},
        }
        for danger = 1, 3 do
            for _, name in ipairs({"SoloStreets", "SoloShopping", "SoloChurch", "GroupStreets", "GroupStripClub",
                                   "GroupShopping", "GroupChurch"}) do
                table.insert(entries, {name .. danger, function() _G[name](girl, danger) end})
            end
        end

        -- a girl that is a cum addict (and nothing else), and a scripted answer to the questions
        local addict = setmetatable({}, {__index = function(_, k)
            if k == "has_trait" then
                return function(_, ...)
                    for _, t in ipairs({...}) do if t == "CUM_ADDICT" then return true end end
                    return false
                end
            end
            return function() return 0 end
        end})

        -- Runs LadyOfNegotiableAffection for the cum addict with the given answer ("I don't pay": 0, "party": 1) to the
        -- first question (all other questions are answered with 1), and tells what happened.
        local function cum_addict(answer)
            events = {}
            local asked, auditions, party_questions = 0, 0, 0
            local real_choice, real_audition = ChoiceBox, GirlAudition
            ChoiceBox = function(text, ...)
                asked = asked + 1
                if text:find("party", 1, true) then party_questions = party_questions + 1 end
                ev("choice")
                if asked == 1 then return answer end
                return 1
            end
            GirlAudition = function(g) auditions = auditions + 1 end
            local ok, err = pcall(LadyOfNegotiableAffection, addict)
            ChoiceBox, GirlAudition = real_choice, real_audition
            if not ok then return "error:" .. tostring(err) end
            local acquired = 0
            for _, e in ipairs(events) do if e == "girl" then acquired = acquired + 1 end end
            return string.format("asked=%d auditions=%d party_questions=%d acquired=%d", asked, auditions, party_questions, acquired)
        end

        function CumAddictFree() return cum_addict(0) end
        function CumAddictParty() return cum_addict(1) end

        function Run()
            local problems = {}
            local images = 0
            for _, entry in ipairs(entries) do
                for run = 1, 300 do
                    math.randomseed(run)
                    events = {}
                    local ok, err = pcall(entry[2])
                    if not ok then
                        problems[#problems + 1] = entry[1] .. ": error " .. tostring(err)
                    else
                        local problem = check(entry[1], entry[3])
                        if problem then problems[#problems + 1] = entry[1] .. ": " .. problem end
                        for _, e in ipairs(events) do if e == "image" then images = images + 1 break end end
                    end
                end
            end
            if #problems > 0 then return "problems:" .. #problems .. " first: " .. problems[1] end
            return "ok:" .. images
        end
    )LUA";
}

TEST_CASE("meeting a girl in town shows her picture when she is presented") {
    ensure_game();
    std::ifstream file("Resources/Scripts/MeetTownDefault.lua");
    REQUIRE(file.good());
    std::stringstream buffer;
    buffer << file.rdbuf();

    sTestScript test(std::string(MEET_TOWN_PREFIX) + buffer.str() + MEET_TOWN_SUFFIX);
    auto result = test.script.RunSynchronous("Run", {});
    REQUIRE(std::holds_alternative<std::string>(result));
    auto text = std::get<std::string>(result);
    INFO(text);
    CHECK(text.substr(0, 3) == "ok:");
    // the scenarios do get to the point where she is shown (a good part of all runs)
    if (text.substr(0, 3) == "ok:") {
        CHECK(std::stoi(text.substr(3)) > 1000);
    }
}

namespace settings {
    extern const char* PREG_GOOD_FACTOR;
    extern const char* PREG_MISS_HUMAN;
}

namespace {
    struct sPregnancySink : public IMessageSink {
        std::vector<std::string> messages;
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string& text) override { messages.push_back(text); }
    };
}

TEST_CASE("lua pregnancy: good sex factor") {
    ensure_game();
    auto old_girl = g_Game->settings().get_percent(settings::PREG_CHANCE_GIRL);
    auto old_player = g_Game->settings().get_percent(settings::PREG_CHANCE_PLAYER);
    float old_good = g_Game->settings().get_float(settings::PREG_GOOD_FACTOR);
    // 50% fertility and 10% player chance: 5% per try
    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, sPercent(0.5f));
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, sPercent(0.1f));

    sTestScript test(R"LUA(
        local TRIES = 6000
        local function count(girl, call)
            local n = 0
            for i = 1, TRIES do
                girl:clear_pregnancy()
                if call(girl) then n = n + 1 end
            end
            return "count:" .. tostring(n)
        end
        function Bad(girl) return count(girl, function(g) return g:calc_player_pregnancy(false, 1.0) end) end
        function Good(girl) return count(girl, function(g) return g:calc_player_pregnancy(true, 1.0) end) end
        function GoodNoFactor(girl) return count(girl, function(g) return g:calc_player_pregnancy(true) end) end
        function GoodAndFactor(girl) return count(girl, function(g) return g:calc_player_pregnancy(true, 0.5) end) end
        function GoodGroup(girl) return count(girl, function(g) return g:calc_group_pregnancy(true, 0) end) end
    )LUA");

    auto girl = std::make_shared<sGirl>(true);
    auto rate = [&](const char* function) {
        auto result = test.script.RunSynchronous(function, {sLuaParameter(*girl)});
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::stod(std::get<std::string>(result).substr(6)) / 6000.0;
    };

    SUBCASE("default factor of two") {
        CHECK(g_Game->settings().get_float(settings::PREG_GOOD_FACTOR) == doctest::Approx(2.0));
        CHECK(rate("Bad") == doctest::Approx(0.05).epsilon(0.3).scale(0.0));
        CHECK(rate("Good") == doctest::Approx(0.10).epsilon(0.25).scale(0.0));
        CHECK(rate("GoodNoFactor") == doctest::Approx(0.10).epsilon(0.25).scale(0.0));
        // the factors are multiplied
        CHECK(rate("GoodAndFactor") == doctest::Approx(0.05).epsilon(0.3).scale(0.0));
        // a factor of zero still prevents everything
        CHECK(rate("GoodGroup") == 0.0);
    }
    SUBCASE("the setting is used") {
        g_Game->settings().set_value(settings::PREG_GOOD_FACTOR, 3.f);
        CHECK(rate("Good") == doctest::Approx(0.15).epsilon(0.25).scale(0.0));
        CHECK(rate("Bad") == doctest::Approx(0.05).epsilon(0.3).scale(0.0));
        g_Game->settings().set_value(settings::PREG_GOOD_FACTOR, 1.f);
        CHECK(rate("Good") == doctest::Approx(0.05).epsilon(0.3).scale(0.0));
    }

    g_Game->settings().set_value(settings::PREG_GOOD_FACTOR, old_good);
    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, old_girl);
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, old_player);
}

TEST_CASE("lua pregnancy: only the script announces it") {
    ensure_game();
    auto old_girl = g_Game->settings().get_percent(settings::PREG_CHANCE_GIRL);
    auto old_player = g_Game->settings().get_percent(settings::PREG_CHANCE_PLAYER);
    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, sPercent(1.f));
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, sPercent(1.f));
    auto sink = std::make_shared<sPregnancySink>();
    g_Game->set_message_sink(sink);

    sTestScript test(R"LUA(
        function Once(girl)
            girl:clear_pregnancy()
            return "result:" .. tostring(girl:calc_player_pregnancy(false, 1.0))
        end
    )LUA");
    auto girl = std::make_shared<sGirl>(true);
    girl->SetName("Preg", "", "Nant");

    // from a script: the result is returned, there is no message from the game, as the script shows its own dialog
    auto result = test.script.RunSynchronous("Once", {sLuaParameter(*girl)});
    REQUIRE(std::holds_alternative<std::string>(result));
    CHECK(std::get<std::string>(result) == "result:true");
    CHECK(girl->is_pregnant());
    CHECK(sink->messages.empty());

    // from C++ (e.g. the bed warmer job) there is still the message
    girl->clear_pregnancy();
    CHECK(!girl->calc_pregnancy(&g_Game->player(), 1.0));
    REQUIRE(sink->messages.size() == 1);
    CHECK(sink->messages[0].find("Preg Nant has gotten pregnant") != std::string::npos);

    g_Game->set_message_sink(nullptr);
    g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, old_girl);
    g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, old_player);
}

TEST_CASE("pregnancy settings are described correctly") {
    ensure_game();
    auto contains = [](const std::string& text, const char* what) { return text.find(what) != std::string::npos; };
    auto human = g_Game->settings().get_description(settings::PREG_MISS_HUMAN);
    CHECK(contains(human, "human"));
    CHECK(!contains(human, "monster"));
    CHECK(!contains(g_Game->settings().get_description(settings::PREG_GOOD_FACTOR), "?"));
}

TEST_CASE("the cum addict in town is only asked once") {
    ensure_game();
    std::ifstream file("Resources/Scripts/MeetTownDefault.lua");
    REQUIRE(file.good());
    std::stringstream buffer;
    buffer << file.rdbuf();
    sTestScript test(std::string(MEET_TOWN_PREFIX) + buffer.str() + MEET_TOWN_SUFFIX);

    auto run = [&](const char* function) {
        auto result = test.script.RunSynchronous(function, {});
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::get<std::string>(result);
    };
    // "I don't pay for sex, girl": she does it for free and joins you
    CHECK(run("CumAddictFree") == "asked=1 auditions=0 party_questions=0 acquired=1");
    // "I like parties": the audition follows, and that is the end of it. (It used to go on with a description of the
    // girl, the normal "party" question and then another audition.)
    CHECK(run("CumAddictParty") == "asked=1 auditions=1 party_questions=0 acquired=0");
}

TEST_CASE("without a window manager, script dialogs wait until they are answered") {
    // This is what a headless game (and the tests that run whole weeks) uses: no fake UI is installed here.
    sQueueTest test;
    REQUIRE(!has_window_manager());
    auto alice = test.make_girl("Alice");

    auto greet = alice->TriggerEvent("test:greet");
    auto ask = alice->TriggerEvent("test:ask");
    // nothing crashes, and the scripts wait as they would for the player
    CHECK(!greet->is_finished());
    CHECK(!ask->is_finished());

    // two messages of Greet, then the choice and the message of Ask
    CHECK(scripting::answer_headless_dialogs() == 4);
    CHECK(greet->is_finished());
    CHECK(ask->is_finished());
    CHECK(scripting::answer_headless_dialogs() == 0);
}

TEST_CASE("without a window manager, a choice is answered with the first option, or as the chooser says") {
    // Bug 6 of the study of 25 December: a headless game took the first option of every choice, whatever it did, so a
    // test or a measurement could not answer otherwise without a UI of its own.
    sQueueTest test;
    REQUIRE(!has_window_manager());
    auto sink = std::make_shared<sPregnancySink>();
    g_Game->set_message_sink(sink);
    auto alice = test.make_girl("Alice");
    auto ask = [&]() {
        sink->messages.clear();
        auto run = alice->TriggerEvent("test:ask");
        CHECK(scripting::answer_headless_dialogs() == 2);
        CHECK(run->is_finished());
        REQUIRE(sink->messages.size() == 1);
        return sink->messages.front();
    };

    // the default: the first option
    CHECK(ask() == "picked 0");
    {
        // an option by its label
        scripting::cHeadlessPick pick("b");
        CHECK(ask() == "picked 1");
    }
    // the pick is over with its scope
    CHECK(ask() == "picked 0");
    {
        // a label that the choice does not offer: the first option
        scripting::cHeadlessPick pick("c");
        CHECK(ask() == "picked 0");
    }
    // a chooser of one's own sees the question and the options; an answer out of range is the first option
    std::string seen;
    auto previous = scripting::set_headless_chooser([&seen](const std::string& question,
                                                            const std::vector<std::string>& options) {
        seen = question + ":" + std::to_string(options.size());
        return 1;
    });
    CHECK_FALSE(previous);
    CHECK(ask() == "picked 1");
    CHECK(seen == "Pick one:2");
    scripting::set_headless_chooser([](const std::string&, const std::vector<std::string>&) { return 7; });
    CHECK(ask() == "picked 0");
    scripting::set_headless_chooser(nullptr);
    CHECK(ask() == "picked 0");
    g_Game->set_message_sink(nullptr);
}

TEST_CASE("the try-outs of the arena never break off, and train combat and magic") {
    ensure_game();
    std::ifstream file("Resources/Scripts/MeetArenaTry.lua");
    REQUIRE(file.good());
    std::stringstream buffer;
    buffer << file.rdbuf();
    // every value of the girl is remembered, so that one can see what the potion and her hidden talent do
    const char* suffix = R"LUA(
        function Run()
            local hired, talented, dungeon = 0, 0, 0
            for run = 1, 5000 do
                math.randomseed(run)
                local values, changed, taken, locked = {}, {}, nil, nil
                local girl = setmetatable({}, {__index = function(_, k)
                    if k == "has_trait" then return function() return false end end
                    return function(_, by)
                        values[k] = values[k] or 40
                        if by then
                            values[k] = math.max(0, math.min(100, values[k] + by))
                            changed[k] = true
                        end
                        return values[k]
                    end
                end})
                values.agility = 80
                wm.AcquireGirl = function(g) taken = g end
                wm.ToDungeon = function(g) locked = g end
                local ok, err = pcall(MeetArena, girl)
                if not ok then return "error: " .. tostring(err) end
                if changed.bdsm or changed.refinement then return "bdsm or refinement" end
                if (taken and taken ~= girl) or (locked and locked ~= girl) then return "somebody else" end
                if taken and values.agility < 80 then return "the potion took more than it gave" end
                if taken then hired = hired + 1 end
                if locked then dungeon = dungeon + 1 end
                if taken and (values.combat > 40 or values.magic > 40) then talented = talented + 1 end
            end
            return string.format("ok: %s", hired > 500 and talented > 100 and dungeon > 0)
        end
    )LUA";
    sTestScript test(std::string(MEET_TOWN_PREFIX) + buffer.str() + suffix);
    auto result = test.script.RunSynchronous("Run", {});
    REQUIRE(std::holds_alternative<std::string>(result));
    CHECK(std::get<std::string>(result) == "ok: true");
}
