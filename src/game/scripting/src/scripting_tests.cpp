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

#include <filesystem>
#include <fstream>
#include "doctest.h"
#include "IGame.h"
#include "cInventory.h"
#include "Inventory.h"
#include "events.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "scripting/IScriptManager.h"
#include "cLuaScript.h"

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
