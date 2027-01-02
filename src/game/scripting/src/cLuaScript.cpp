/*
 * Copyright 2019-2022, The Pink Petal Development Team.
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

#include <stdexcept>
#include <deque>
#include <algorithm>
#include <vector>

#include "interface/fwd.hpp"
#include "interface/cWindowManager.h"
#include "screens/cGameWindow.h"

#include "CLog.h"
#include "cNameList.h"
#include "IGame.h"
#include "scripting/IScriptManager.h"
#include "cGold.h"
#include "cTariff.h"
#include "Moneylender.h"
#include "Law.h"
#include "Patrons.h"
#include "cRival.h"
#include "Fear.h"
#include "TheatreIncidents.h"
#include "ArenaBets.h"
#include "WinnersEvening.h"
#include "Parade.h"
#include "ArenaEvents.h"
#include "FreedomFight.h"
#include "TheatrePatrons.h"
#include "Factions.h"
#include "TownEvents.h"
#include "Family.h"
#include "Residence.h"
#include "HouseSize.h"
#include "Applicants.h"
#include "Audience.h"
#include "cGangManager.hpp"
#include "CustomerDebts.h"
#include "cInventory.h"
#include "sStorage.h"
#include "Inventory.h"
#include "utils/string.hpp"

#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "traits/ITraitsManager.h"
#include "buildings/cDungeon.h"
#include "buildings/cBuilding.h"
#include "images/cImageLookup.h"

#include "cLuaScript.h"
#include "cLuaState.h"
#include "sLuaGirl.h"
#include "sLuaParameter.h"
#include "sLuaEventResult.h"


extern cRng g_Dice;
extern cNameList g_SurnameList;
extern cNameList g_GirlNameList;
extern cNameList g_BoysNameList;
extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}

using namespace scripting;

template <class F>
auto cify_int_arg(F&& f) {
    static F fn = std::forward<F>(f);
    return [] (lua_State* state) -> int {
        int arg = luaL_checkinteger(state, -1);
        fn(arg);
        return 0;
    };
}

template <class F>
auto cify_int_arg_ret(F&& f) {
    static F fn = std::forward<F>(f);
    return [] (lua_State* state) -> int {
        int arg = luaL_checkinteger(state, -1);
        lua_pushinteger(state, fn(arg));
        return 1;
    };
}

template <class F>
auto cify_no_arg(F&& f) {
    static F fn = std::forward<F>(f);
    return [] (lua_State* state) -> int {
        lua_pushinteger(state, fn());
        return 1;
    };
}

namespace {
    /// The faction named by the argument at `index` ("guard", "city hall", "nobility", "church"); an error if none.
    factions::EFaction check_faction(lua_State* L, int index) {
        const char* name = luaL_checkstring(L, index);
        factions::EFaction faction;
        if (!factions::faction_by_name(name, faction)) {
            luaL_error(L, "Unknown faction '%s'", name);
        }
        return faction;
    }
}

static const luaL_Reg funx [] = {
        { "ChoiceBox",                   cLuaScript::ChoiceBox },
        { "CancelInteraction",           cLuaScript::CancelInteraction },
        { "Dialog",                      cLuaScript::Dialog },
        { "InterpolateString",           cLuaScript::Interpolate },
        { "UpdateImage",                 cLuaScript::UpdateImage },
        { "SelectImage",                 cLuaScript::SelectImage },
        { "SetPlayerSuspicion",          cify_int_arg([](int amount) { g_Game->player().suspicion(amount); })},
        { "GetPlayerSuspicion",          cify_no_arg([](){ return g_Game->player().suspicion(); })},
        { "SetPlayerDisposition",        cify_int_arg([](int amount) { g_Game->player().disposition(amount); })},
        { "GetPlayerDisposition",        cify_no_arg([](){ return g_Game->player().disposition(); })},
        /// TODO make separate fns for adding and for requesting beasts
        { "AddBeasts",                   cify_int_arg([](int amount) { g_Game->storage().add_to_beasts(amount); })},
        { "GetBeasts",                   cify_no_arg([](){ return g_Game->storage().beasts(); })},
        { "AddPlayerGold",               cify_int_arg([](int amount) { g_Game->gold().misc_credit(amount); })},
        { "TakePlayerGold",              cify_int_arg_ret([](int amount) { return g_Game->gold().misc_debit(amount); })},
        { "GetPlayerGold",               cify_no_arg([](){ return g_Game->gold().ival(); })},
        // the player's favourite and wife, see Family.h
        { "FavouriteName",               [](lua_State* L) -> int {
            const sGirl* girl = g_Game->family().favourite();
            lua_pushstring(L, girl ? girl->FullName().c_str() : "");
            return 1;
        }},
        { "WeddingCost",                 cify_no_arg([](){ return family::WEDDING_COST; })},
        { "DivorceShare",                cify_no_arg([](){ return family::divorce_share(); })},
        { "FarewellGold",                cify_no_arg([](){ return family::FAREWELL_GOLD; })},
        { "HasGarden",                   [](lua_State* L) -> int {
            lua_pushboolean(L, residence::has(residence::GARDEN));
            return 1;
        }},
        // stage 2c: the moneylender
        { "DebtOwed",                    cify_no_arg([](){ auto& m = g_Game->moneylender(); return (int)m.Debt; })},
        { "DebtLimit",                   cify_no_arg([](){ return (int)moneylender::DEBT_LIMIT; })},
        { "RepayDebt",                   cify_int_arg_ret([](int amount) { return (int)g_Game->moneylender().repay(amount); })},
        // stage 2c: the court
        { "CourtFine",                   cify_no_arg([](){ return (int)law::court_fine(); })},
        { "JudgeBribeChance",            cify_no_arg([](){ return law::judge_bribe_chance(); })},
        { "CourtScapegoat",              [](lua_State* L) -> int {
            sGirl* girl = law::scapegoat();
            lua_pushstring(L, girl ? girl->FullName().c_str() : "");
            return 1;
        }},
        { "CourtSentence",               [](lua_State* L) -> int {
            int choice = luaL_checkinteger(L, 1);
            lua_pushstring(L, law::sentence(choice).c_str());
            return 1;
        }},
        // stage 3b: the noble patrons
        { "PatronText",                  [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->patrons().pending_text().c_str());
            return 1;
        }},
        { "PatronYes",                   [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->patrons().yes_text().c_str());
            return 1;
        }},
        { "PatronNo",                    [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->patrons().no_text().c_str());
            return 1;
        }},
        { "PatronAnswer",                [](lua_State* L) -> int {
            int yes = luaL_checkinteger(L, 1);
            lua_pushstring(L, g_Game->patrons().answer(yes != 0).c_str());
            return 1;
        }},
        // stage 5d: the player's deed makes the whole town fear him (a beaten rival executed)
        { "SpreadFear",                  [](lua_State* L) -> int {
            int points = luaL_checkinteger(L, 1);
            fear::everywhere(points);
            return 0;
        }},
        // stage 5c: a rival offers to buy back a girl it lost to the player
        { "RivalBuybackText",            [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->rivals().buyback_text().c_str());
            return 1;
        }},
        { "RivalBuybackAnswer",          [](lua_State* L) -> int {
            int sell = luaL_checkinteger(L, 1);
            lua_pushstring(L, g_Game->rivals().buyback_answer(sell != 0).c_str());
            return 1;
        }},
        // stage 4b: the patrons of the theatre
        { "TheatrePatronText",           [](lua_State* L) -> int {
            lua_pushstring(L, theatre::patrons::script_question_text().c_str());
            return 1;
        }},
        { "TheatrePatronYes",            [](lua_State* L) -> int {
            lua_pushstring(L, theatre::patrons::script_yes_text().c_str());
            return 1;
        }},
        { "TheatrePatronNo",             [](lua_State* L) -> int {
            lua_pushstring(L, theatre::patrons::script_no_text().c_str());
            return 1;
        }},
        { "TheatrePatronAnswer",         [](lua_State* L) -> int {
            int yes = luaL_checkinteger(L, 1);
            lua_pushstring(L, theatre::patrons::script_answer(yes != 0).c_str());
            return 1;
        }},
        // stage 7 of the arena: the noble's bet on the big tournament
        { "ArenaBetText",                [](lua_State* L) -> int {
            lua_pushstring(L, bets::noble_text().c_str());
            return 1;
        }},
        { "ArenaBetYes",                 [](lua_State* L) -> int {
            lua_pushstring(L, bets::noble_yes().c_str());
            return 1;
        }},
        { "ArenaBetNo",                  [](lua_State* L) -> int {
            lua_pushstring(L, bets::noble_no().c_str());
            return 1;
        }},
        { "ArenaBetAnswer",              [](lua_State* L) -> int {
            int yes = luaL_checkinteger(L, 1);
            lua_pushstring(L, bets::answer(yes != 0).c_str());
            return 1;
        }},
        // stage 7 of the arena: the evening of the winner of the big tournament
        { "WinnersEveningText",          [](lua_State* L) -> int {
            lua_pushstring(L, evening::text().c_str());
            return 1;
        }},
        { "WinnersEveningOptions",       cify_no_arg([](){ return static_cast<int>(evening::options().size()); })},
        { "WinnersEveningOption",        [](lua_State* L) -> int {
            const auto options = evening::options();
            const auto index = luaL_checkinteger(L, 1);
            lua_pushstring(L, index >= 0 && index < static_cast<lua_Integer>(options.size()) ? options[index].c_str() : "");
            return 1;
        }},
        { "WinnersEveningAnswer",        [](lua_State* L) -> int {
            lua_pushstring(L, evening::answer(static_cast<int>(luaL_checkinteger(L, 1))).c_str());
            return 1;
        }},
        // stage 8 of the arena: the winner of the big tournament goes through a district
        { "WinnersParadeText",           [](lua_State* L) -> int {
            lua_pushstring(L, parade::text().c_str());
            return 1;
        }},
        { "WinnersParadeOptions",        cify_no_arg([](){ return static_cast<int>(parade::options().size()); })},
        { "WinnersParadeOption",         [](lua_State* L) -> int {
            const auto options = parade::options();
            const auto index = luaL_checkinteger(L, 1);
            lua_pushstring(L, index >= 0 && index < static_cast<lua_Integer>(options.size()) ? options[index].c_str() : "");
            return 1;
        }},
        { "WinnersParadeAnswer",         [](lua_State* L) -> int {
            lua_pushstring(L, parade::answer(static_cast<int>(luaL_checkinteger(L, 1))).c_str());
            return 1;
        }},
        // stage 8 of the arena: the sermon in front of it and the duel at the ball
        { "ArenaEventText",              [](lua_State* L) -> int {
            lua_pushstring(L, arena_events::text().c_str());
            return 1;
        }},
        { "ArenaEventOptions",           cify_no_arg([](){ return static_cast<int>(arena_events::options().size()); })},
        { "ArenaEventOption",            [](lua_State* L) -> int {
            const auto options = arena_events::options();
            const auto index = luaL_checkinteger(L, 1);
            lua_pushstring(L, index >= 0 && index < static_cast<lua_Integer>(options.size()) ? options[index].c_str() : "");
            return 1;
        }},
        { "ArenaEventAnswer",            [](lua_State* L) -> int {
            lua_pushstring(L, arena_events::answer(static_cast<int>(luaL_checkinteger(L, 1))).c_str());
            return 1;
        }},
        // stage 7 of the arena: a prisoner has won her freedom
        { "FreedomFightText",            [](lua_State* L) -> int {
            lua_pushstring(L, freedom::text().c_str());
            return 1;
        }},
        { "FreedomFightOptions",         cify_no_arg([](){ return static_cast<int>(freedom::options().size()); })},
        { "FreedomFightOption",          [](lua_State* L) -> int {
            const auto options = freedom::options();
            const auto index = luaL_checkinteger(L, 1);
            lua_pushstring(L, index >= 0 && index < static_cast<lua_Integer>(options.size()) ? options[index].c_str() : "");
            return 1;
        }},
        { "FreedomFightAnswer",          [](lua_State* L) -> int {
            lua_pushstring(L, freedom::answer(static_cast<int>(luaL_checkinteger(L, 1))).c_str());
            return 1;
        }},
        // stage 4c: the incidents of the theatre
        { "TheatreIncidentText",         [](lua_State* L) -> int {
            lua_pushstring(L, theatre::incidents::script_text().c_str());
            return 1;
        }},
        { "TheatreIncidentOptions",      cify_no_arg([](){ return theatre::incidents::script_options(); })},
        { "TheatreIncidentOption",       [](lua_State* L) -> int {
            int index = luaL_checkinteger(L, 1);
            lua_pushstring(L, theatre::incidents::script_option(index).c_str());
            return 1;
        }},
        { "TheatreIncidentAnswer",       [](lua_State* L) -> int {
            int choice = luaL_checkinteger(L, 1);
            lua_pushstring(L, theatre::incidents::script_answer(choice).c_str());
            return 1;
        }},
        // stage 3b: the factions, for the events of the town (TownEvents.lua) and any other script
        { "FactionStanding",             [](lua_State* L) -> int {
            lua_pushinteger(L, g_Game->factions().standing(check_faction(L, 1)));
            return 1;
        }},
        { "ChangeFaction",               [](lua_State* L) -> int {
            auto faction = check_faction(L, 1);
            int amount = luaL_checkinteger(L, 2);
            const char* reason = luaL_checkstring(L, 3);
            lua_pushinteger(L, g_Game->factions().change(faction, amount, reason));
            return 1;
        }},
        { "GuardBribe",                  cify_no_arg([](){ return g_Game->factions().guard_bribe(); })},
        { "SetGuardBribe",               cify_int_arg([](int gold) { g_Game->factions().guard_bribe(gold); })},
        { "AddSuspicion",                [](lua_State* L) -> int {
            int amount = luaL_checkinteger(L, 1);
            const char* source = luaL_checkstring(L, 2);
            g_Game->player().suspicion(amount, source);
            return 0;
        }},
        { "PlayerGangs",                 cify_no_arg([](){ return (int)g_Game->gang_manager().GetPlayerGangs().size(); })},
        { "TownEventGold",               cify_no_arg([](){ return g_Game->town_events().gold(); })},
        { "PublicWorksPaid",             [](lua_State*) -> int {
            g_Game->town_events().free_of_profit_tax(house_size::WORKS_FREE_WEEKS);
            return 0;
        }},
        { "PublicWorksWeeks",            cify_no_arg([](){ return house_size::WORKS_FREE_WEEKS; })},
        { "TownEventChance",             cify_no_arg([](){ return g_Game->town_events().chance(); })},
        { "TownEventBrothel",            [](lua_State* L) -> int {
            cBuilding* brothel = g_Game->town_events().brothel();
            lua_pushstring(L, brothel ? brothel->name().c_str() : "");
            return 1;
        }},
        // the woman who asks for work (Applicant.lua)
        { "ApplicantText",               [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->applicants().text().c_str());
            return 1;
        }},
        { "ApplicantAnswer",             [](lua_State* L) -> int {
            int take = luaL_checkinteger(L, 1);
            lua_pushstring(L, g_Game->applicants().answer(take != 0).c_str());
            return 1;
        }},
        // the guests who talk to the player in his house (Audience.lua and the scripts of the other visitors)
        { "InAudience",                  cify_no_arg([](){ return g_Game->audiences().present() ? 1 : 0; })},
        { "ThinkAboutIt",                [](lua_State*) -> int {
            g_Game->audiences().think_about_it();
            return 0;
        }},
        { "ShowGuest",                   [](lua_State* L) -> int {
            // 1: the picture of the girl it is about, 0: no longer
            const bool show = luaL_checkinteger(L, 1) != 0;
            if (!has_window_manager()) return 0;
            if (auto* window = dynamic_cast<cGameWindow*>(window_manager().GetWindow(false))) {
                const auto* guest = g_Game->audiences().present();
                window->ShowVisitor(show && guest ? audience::cAudiences::girl_of(*guest) : nullptr);
            }
            return 0;
        }},
        { "AudienceText",                [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->audiences().text().c_str());
            return 1;
        }},
        { "AudienceOptions",             cify_no_arg([](){ return (int)g_Game->audiences().options().size(); })},
        { "AudienceOption",              [](lua_State* L) -> int {
            const int index = luaL_checkinteger(L, 1);
            const auto options = g_Game->audiences().options();
            lua_pushstring(L, index >= 0 && index < (int)options.size() ? options[index].Label.c_str() : "");
            return 1;
        }},
        { "AudienceAnswer",              [](lua_State* L) -> int {
            const int index = luaL_checkinteger(L, 1);
            const auto options = g_Game->audiences().options();
            const bool valid = index >= 0 && index < (int)options.size();
            lua_pushstring(L, valid ? g_Game->audiences().answer(options[index].Answer).c_str() : "");
            return 1;
        }},
        { "AudienceFavour",              [](lua_State* L) -> int {
            auto faction = check_faction(L, 1);
            lua_pushinteger(L, g_Game->audiences().favour(faction, luaL_checkinteger(L, 2)));
            return 1;
        }},
        { "AudienceEffect",              [](lua_State* L) -> int {
            auto faction = check_faction(L, 1);
            lua_pushstring(L, g_Game->audiences().effect(faction, luaL_checkinteger(L, 2)).c_str());
            return 1;
        }},
        { "AudiencePrice",               cify_int_arg_ret([](int gold) { return g_Game->audiences().cheaper(gold); })},
        { "AudienceSale",                cify_int_arg_ret([](int gold) { return g_Game->audiences().dearer(gold); })},
        { "AudienceNote",                [](lua_State* L) -> int {
            lua_pushstring(L, g_Game->audiences().note().c_str());
            return 1;
        }},
        { "TownEventRefused",            [](lua_State*) -> int {
            g_Game->town_events().refused();
            return 0;
        }},
        { "KeepCustomersAway",           [](lua_State* L) -> int {
            int percent = luaL_checkinteger(L, 1);
            const char* reason = luaL_checkstring(L, 2);
            g_Game->town_events().keep_away(percent, reason);
            return 0;
        }},
        { "BallOutcome",                 [](lua_State* L) -> int {
            lua_pushinteger(L, factions::ball_outcome(sLuaGirl::check_type(L, 1)));
            return 1;
        }},
        // stage R2: a customer who did not pay his note
        { "CustomerDebtWho",             [](lua_State* L) -> int {
            auto& book = g_Game->debt_book();
            lua_pushstring(L, book.HasPending ? book.Pending.Who.c_str() : "");
            return 1;
        }},
        { "CustomerDebtAmount",          cify_no_arg([](){ auto& b = g_Game->debt_book(); return b.HasPending ? b.Pending.Amount : 0; })},
        { "CustomerDebtCanCollect",      cify_no_arg([](){ return g_Game->debt_book().can_collect() ? 1 : 0; })},
        { "CustomerDebtCanTakeDaughter", cify_no_arg([](){ return g_Game->debt_book().can_take_daughter() ? 1 : 0; })},
        { "CustomerDebtResolve",         [](lua_State* L) -> int {
            int choice = luaL_checkinteger(L, 1);
            lua_pushstring(L, g_Game->debt_book().resolve(choice).c_str());
            return 1;
        }},
        { "GameOver",                    cLuaScript::GameOver},
        { "GivePlayerRandomSpecialItem", cLuaScript::GivePlayerRandomSpecialItem},
        // player inventory
        { "PlayerHasItem",               cLuaScript::PlayerHasItem},
        { "GetPlayerItemCount",          cLuaScript::GetPlayerItemCount},
        { "GivePlayerItem",              cLuaScript::GivePlayerItem},
        { "TakePlayerItem",              cLuaScript::TakePlayerItem},
        { "AddCustomerToDungeon",        cLuaScript::AddCustomerToDungeon},
        { "AddFamilyToDungeon",          cLuaScript::AddFamilyToDungeon},
        // rng
        { "Range",                       cLuaScript::Range},
        { "Percent",                     cLuaScript::Percent},
        { "RandName",                    cLuaScript::RandomName},
        // girl
        {"AcquireGirl",                  sLuaGirl::acquire_girl},
        {"SlavePrice",                   [](lua_State* L) -> int {
            lua_pushinteger(L, g_Game->tariff().slave_sell_price(sLuaGirl::check_type(L, 1)));
            return 1;
        }},
        {"CreateRandomGirl",             sLuaGirl::create_random_girl},
        {"ToDungeon",                    sLuaGirl::to_dungeon},
        {"ToJail",                       sLuaGirl::to_jail},
        {"LeavesForGood",                sLuaGirl::leaves_for_good},
        {"IsCheating",                   cLuaScript::IsCheating},
        { nullptr,                       nullptr }
};

namespace {
    inline std::string normalize_table_key(std::string str) {
        std::transform(begin(str), end(str), begin(str),
                       [](char c)-> char {
            if(c == ' ' || c == '-') return '_';
            return std::toupper(c);
        });
        return std::move(str);
    }
}

template<std::size_t N>
void register_int_table(const char* table, cLuaInterpreter& state, std::array<const char*, N> names) {
    lua_pushstring(state.get_state(), table);
    lua_newtable(state.get_state());
    for(int i = 0; i < N; ++i) {
        state.settable(-1, normalize_table_key(names[i]), i);
    }
    lua_settable(state.get_state(), -3);
}

cLuaScript::cLuaScript()
{
    auto L = m_State.get_state();
    luaL_newlib(L, funx);
    lua_pushstring(L, "STATS");
    lua_newtable(L);
    for(auto stat: StatsRange) {
        m_State.settable(-1, toupper(get_stat_name(stat)), stat);
    }
    lua_settable(L, -3);


    lua_pushstring(L, "SKILLS");
    lua_newtable(L);
    for(auto skill: SkillsRange) {
        m_State.settable(-1, toupper(get_skill_name(skill)), skill);
    }
    lua_settable(L, -3);

    lua_pushstring(L, "TRAITS");
    lua_newtable(L);
    auto all_traits = g_Game->traits().get_all_traits();
    for(auto& trait : all_traits) {
        m_State.settable(-1, normalize_table_key(trait), trait);
    }
    lua_settable(L, -3);

    register_int_table("FETISH", m_State, get_fetish_names());
    register_int_table("STATUS", m_State, get_status_names());
    register_int_table("ACTIVITIES", m_State, get_activity_names());
    register_int_table("IMG", m_State, get_imgtype_names());
    register_int_table("IMG_PART", m_State, get_participant_names());
    register_int_table("SPAWN", m_State, get_spawn_names());

    // for the image type, concatenate base images and presets
    lua_pushstring(m_State.get_state(), "IMG");
    lua_newtable(m_State.get_state());
    for(int i = 0; i < get_imgtype_names().size(); ++i) {
        m_State.settable(-1, toupper(get_imgtype_names()[i]), i);
    }
    for(int i = 0; i < get_image_preset_names().size(); ++i) {
        m_State.settable(-1, toupper(get_image_preset_names()[i]), i + (int)EImageBaseType::NUM_TYPES);
    }
    lua_settable(m_State.get_state(), -3);

    lua_setglobal(L, "wm");
    sLuaGirl::init(L);
    sLuaCustomer::init(L);
    init_event_result(L);
}

namespace {
    /// The default way for scripts to talk to the player.
    /// What scripts have asked the player while there was no window manager, oldest first.
    std::deque<std::function<void()>> g_HeadlessDialogs;
    /// How the choices among them are answered; empty: the first option.
    scripting::HeadlessChooser g_HeadlessChooser;

    class cWindowManagerScriptUI : public IScriptUI {
    public:
        void ShowMessage(std::string text, std::function<void()> on_closed) override {
            if(!has_window_manager()) {
                // The callback must not run right away: the script has not yielded yet.
                if(g_Game) g_Game->push_message(text, 0);
                g_HeadlessDialogs.push_back(std::move(on_closed));
                return;
            }
            window_manager().PushMessage(std::move(text), 0, std::move(on_closed), m_Picture);
        }

        void ShowChoice(std::string question, std::vector<std::string> options, std::function<void(int)> on_choice) override {
            if(!has_window_manager()) {
                // answered later (the script has not yielded yet), by the chooser set then
                g_HeadlessDialogs.push_back([cb = std::move(on_choice), question, options]() {
                    int pick = g_HeadlessChooser ? g_HeadlessChooser(question, options) : 0;
                    if(pick < 0 || pick >= (int)options.size()) pick = 0;
                    g_LogFile.info("scripting", "No window manager, picking option ", pick, " of: ", question);
                    cb(pick);
                });
                return;
            }
            // the way back is always the last option
            int way_back = -1;
            if(!options.empty() && (options.back() == "Cancel" || options.back() == "Go Back" || options.back() == "Not now"))
                way_back = int(options.size()) - 1;
            window_manager().InputChoice(std::move(question), std::move(options), std::move(on_choice), m_Picture, way_back);
        }

        /// Her portrait is in the dialog, unless the screen behind it shows her.
        void SetGirl(const sGirl* girl) override {
            m_Picture = {};
            if(!girl || !has_window_manager()) return;
            const auto screen = dynamic_cast<cGameWindow*>(window_manager().GetWindow(false));
            if(screen && screen->ShowsGirl(*girl)) {
                // her name is the title, but not before she has appeared
                if(screen->IsGirlVisible(*girl)) m_Picture.name = girl->FullName();
                return;
            }
            // the same one for the whole story
            const std::uint64_t seed = g_Game->get_weeks_played() + 1000 + girl->GetID();
            const auto file = g_Game->image_lookup().find_image(girl->GetImageFolder().str(),
                                                                girl->MakeImageSpec(EImageBaseType::PORTRAIT), seed);
            // videos and animations are not for so small a place
            const std::string type = tolower(file.substr(file.find_last_of('.') + 1));
            if(type != "jpg" && type != "jpeg" && type != "png" && type != "webp") return;
            m_Picture = {file, girl->FullName(), {}};
        }
    private:
        sDialogPicture m_Picture;
    };

    cWindowManagerScriptUI g_DefaultScriptUI;
    IScriptUI* g_ScriptUI = &g_DefaultScriptUI;

    /// Tells the UI which girl the script is about.
    void tell_girl(lua_State* state) {
        const sGirl* girl = nullptr;
        if(sLuaThread::push_girl_context(state)) {
            girl = &static_cast<const sGirl&>(sLuaGirl::check_type(state, -1));
            lua_pop(state, 1);
        }
        g_ScriptUI->SetGirl(girl);
    }
}

std::size_t scripting::answer_headless_dialogs() {
    // Answering resumes a script, which may show the next dialog or start the next script in the queue. A nested
    // call (e.g. from a script that runs a week) leaves the work to the outer loop.
    static bool running = false;
    if(running) return 0;
    running = true;
    std::size_t count = 0;
    try {
        while(!g_HeadlessDialogs.empty()) {
            if(++count > 100000) {
                g_LogFile.error("scripting", "Scripts keep showing dialogs without a window manager; giving up.");
                g_HeadlessDialogs.clear();
                break;
            }
            auto next = std::move(g_HeadlessDialogs.front());
            g_HeadlessDialogs.pop_front();
            next();
        }
    } catch (...) {
        running = false;
        throw;
    }
    running = false;
    return count;
}

scripting::HeadlessChooser scripting::set_headless_chooser(HeadlessChooser chooser) {
    std::swap(g_HeadlessChooser, chooser);
    return chooser;
}

scripting::cHeadlessPick::cHeadlessPick(std::string label) {
    m_Previous = set_headless_chooser([label = std::move(label)](const std::string&,
                                                               const std::vector<std::string>& options) {
        const auto found = std::find(options.begin(), options.end(), label);
        return found == options.end() ? 0 : static_cast<int>(found - options.begin());
    });
}

scripting::cHeadlessPick::~cHeadlessPick() {
    set_headless_chooser(std::move(m_Previous));
}

IScriptUI* scripting::set_script_ui(IScriptUI* ui) {
    auto previous = g_ScriptUI;
    g_ScriptUI = ui ? ui : &g_DefaultScriptUI;
    return previous == &g_DefaultScriptUI ? nullptr : previous;
}

sLuaThread* cLuaScript::RunAsync(const std::string& event_name, std::initializer_list<sLuaParameter> params,
                                 std::function<void(sScriptValue)> done_handler) {
    return RunAsyncParams(event_name, std::vector<sLuaParameter>(params), std::move(done_handler));
}

sLuaThread* cLuaScript::RunAsyncParams(const std::string& event_name, const std::vector<sLuaParameter>& params,
                                       std::function<void(sScriptValue)> done_handler) {
    g_LogFile.info("lua", "Running function '", event_name, "'");

    if(m_State.get_top() != 0) {
        g_LogFile.error("scripting", "Lua stack is not empty! Found ", m_State.get_top(), " entries.",
                        " Element at the top is of type ", lua_typename(m_State.get_state(), 0));
    }

    // create new thread
    auto thread = sLuaThread::create(m_State.get_state());
    auto ts = cLuaState(thread->InterpreterState);
    // find function
    if(!ts.get_function(event_name)) {
        g_LogFile.error("scripting", "Could not find lua function '", event_name, "'");
        throw std::runtime_error("Could not find lua function");
    }

    // If the first parameter is a girl, we generate a girl context. It belongs to this thread only, so that other
    // scripts that run while this one is waiting for the player cannot mess it up.
    if(!params.empty()) {
        if (params.begin()->get_type() == sLuaParameter::GIRL) {
            params.begin()->push(ts);
            sLuaThread::set_girl_context(ts.get_state(), -1);
            lua_pop(ts.get_state(), 1);
        }
    }

    for(auto& arg : params) {
        arg.push(ts);
    }

    // The done handler has to be in place before the first resume. If the script finishes without yielding,
    // the thread is destroyed inside `resume`, and it would be too late to set the handler afterwards.
    thread->DoneHandler = std::move(done_handler);

    // run thread
    thread->resume(params.size());
    return thread;
}

namespace {
    /// Sets the girl context of the main thread for the duration of a synchronous script call. The context that was
    /// there before is restored afterwards, in case the script has been called from another synchronous script.
    class sSyncGirlContext {
    public:
        explicit sSyncGirlContext(lua_State* L) : m_State(L) {
            if(sLuaThread::push_girl_context(L)) {
                m_Previous = luaL_ref(L, LUA_REGISTRYINDEX);
            }
            sLuaThread::clear_girl_context(L);
        }

        void set(int girl_index) {
            sLuaThread::set_girl_context(m_State, girl_index);
        }

        ~sSyncGirlContext() {
            if(m_Previous != LUA_NOREF) {
                lua_rawgeti(m_State, LUA_REGISTRYINDEX, m_Previous);
                sLuaThread::set_girl_context(m_State, -1);
                lua_pop(m_State, 1);
                luaL_unref(m_State, LUA_REGISTRYINDEX, m_Previous);
            } else {
                sLuaThread::clear_girl_context(m_State);
            }
        }
    private:
        lua_State* m_State;
        int m_Previous = LUA_NOREF;
    };
}

sScriptValue cLuaScript::RunSynchronous(const std::string& event_name, std::initializer_list<sLuaParameter> params) {
    g_LogFile.info("lua", "Running sync function '", event_name, "'");
    lua_State* s = m_State.get_state();

    if(lua_gettop(s) != 0) {
        g_LogFile.error("scripting", "Lua stack is not empty! Found ", lua_gettop(s), " entries.",
                        " Element at the top is of type ", lua_typename(s, 0));

    }

    // find function
    if(!m_State.get_function(event_name)) {
        g_LogFile.error("scripting", "Could not find lua function '", event_name, "'");
        throw std::runtime_error("Could not find lua function '" + event_name + "'");
    }

    for(auto& arg : params) {
        arg.push(m_State);
    }

    // As for async scripts, a girl as first parameter provides the context for text interpolation. Sync scripts
    // run on the main thread, so we need to restore the context of whoever called us.
    sSyncGirlContext girl_context(s);
    if(params.size() > 0 && params.begin()->get_type() == sLuaParameter::GIRL) {
        girl_context.set(lua_gettop(s) - static_cast<int>(params.size()) + 1);
    }

    // run thread

    if(lua_pcall(s, params.size(), 1, 0)) {
        std::string error = m_State.get_error();
        g_LogFile.error("scripting", error);
        throw std::runtime_error(error);
    } else {
        int top = lua_gettop(s);
        if(top == 1) {
            auto result = get_value(s, top);
            lua_pop(s, 1);
            return result;
        } else if (top == 0) {
            return std::monostate{};
        }
        g_LogFile.error("scripting", "Function '", event_name, "' did return ", top , " values. ");
        lua_settop(s, 0);   // so we don't interfere with the next function call.
        throw std::runtime_error("Function '" + event_name + "' returned multiple values");
    }
}


int cLuaScript::ChoiceBox(lua_State* state)
{
    int nargs = lua_gettop(state);
    std::string question;
    std::vector<std::string> options;
    for(int i = 1; i <= nargs; ++i) {
        const char* option = luaL_checkstring(state, i);

        if(i == 1) {
            question = option;
        } else {
            options.emplace_back(option);
        }
    }

    auto callback = [state](int choice) {
        sLuaThread* thread = sLuaThread::get_active_thread(state);
        lua_pushinteger(state, choice);
        thread->resume(1);
    };

    tell_girl(state);
    g_ScriptUI->ShowChoice(std::move(question), std::move(options), callback);
    return 0;
}

int cLuaScript::CancelInteraction(lua_State*)
{
    g_Game->CancelInteraction();
    return 0;
}

int cLuaScript::Dialog(lua_State* state)
{
    std::string text = luaL_checkstring(state, -1);

    // check if we have an active girl context. In that case, interpolate into the text.
    if(sLuaThread::push_girl_context(state)) {
        auto& girl = sLuaGirl::check_type(state, -1);
        text = girl.Interpolate(text);
        lua_pop(state, 1);
    }

    // Nothing to show, so there is nothing to wait for either. (An empty message would never be closed by the player,
    // so the script would be suspended forever.)
    if(text.empty()) {
        lua_pushboolean(state, false);
        return 1;
    }

    tell_girl(state);
    g_ScriptUI->ShowMessage(std::move(text), [state]() {
        sLuaThread* thread = sLuaThread::get_active_thread(state);
        thread->resume(0);
    });
    // tell the caller that it has to wait until the message has been closed
    lua_pushboolean(state, true);
    return 1;
}

int cLuaScript::GameOver(lua_State* state) {
    // TODO how do we handle this message?
    g_Game->push_message("GAME OVER", COLOR_WARNING);
    if(has_window_manager()) {
        window_manager().PopAll();
    } else {
        g_HeadlessDialogs.clear();
    }
    // the windows that the waiting scripts were waiting for are gone
    g_Game->script_manager().AbandonActiveScripts();
    return 0;
}

int cLuaScript::GivePlayerRandomSpecialItem(lua_State* state) {
    auto filter
       = [](sInventoryItem const& item) {
        return item.m_Rarity >= Item_Rarity::SHOP05;
         };

    const sInventoryItem* item = g_Game->inventory_manager().GetRandomItem(filter);
    if(!item)
    {
       g_Game->push_message(" There are no suitable items to be had\n", COLOR_WARNING);
       return 0;
    }

    if(!g_Game->player().inventory().add_item(item)) {
        /// TODO how to handle this message?
        g_Game->push_message(" Your inventory is full\n", COLOR_WARNING);
    }
    return 0;
}

namespace {
    /// Reads the optional item amount argument at `index`. Defaults to 1, and has to be a positive integer.
    int check_item_amount(lua_State* state, int index) {
        lua_Integer amount = luaL_optinteger(state, index, 1);
        if(amount < 1) {
            luaL_error(state, "Item amount has to be at least 1, got %d", (int)amount);
        }
        return (int)amount;
    }

    /// Looks up the item with the given name. Raises a lua error if no such item exists.
    const sInventoryItem* check_item(lua_State* state, int index) {
        const char* name = luaL_checkstring(state, index);
        const sInventoryItem* item = g_Game->inventory_manager().GetItem(name);
        if(!item) {
            luaL_error(state, "Unknown item '%s'", name);
        }
        return item;
    }
}

/// wm.PlayerHasItem(name [, amount = 1]) -> boolean
/// Like `girl:has_item`, this returns false (and does not raise an error) if the item does not exist.
int cLuaScript::PlayerHasItem(lua_State* state) {
    const char* name = luaL_checkstring(state, 1);
    int amount = check_item_amount(state, 2);
    lua_pushboolean(state, g_Game->player().has_item(name, amount) != nullptr);
    return 1;
}

/// wm.GetPlayerItemCount(name) -> integer
/// Number of items with the given name that the player owns; 0 if the item does not exist.
int cLuaScript::GetPlayerItemCount(lua_State* state) {
    const char* name = luaL_checkstring(state, 1);
    lua_pushinteger(state, g_Game->player().inventory().get_num_items(std::string(name)));
    return 1;
}

/// wm.GivePlayerItem(name [, amount = 1]) -> boolean
/// Adds the item to the player's inventory. Returns whether all items could be added (false if the inventory is full).
/// Raises a lua error if the item does not exist.
int cLuaScript::GivePlayerItem(lua_State* state) {
    const sInventoryItem* item = check_item(state, 1);
    int amount = check_item_amount(state, 2);
    lua_pushboolean(state, g_Game->player().add_item(item, amount));
    return 1;
}

/// wm.TakePlayerItem(name [, amount = 1]) -> integer
/// Removes up to `amount` items from the player's inventory, and returns how many were actually removed.
/// Raises a lua error if the item does not exist.
int cLuaScript::TakePlayerItem(lua_State* state) {
    const sInventoryItem* item = check_item(state, 1);
    int amount = check_item_amount(state, 2);
    lua_pushinteger(state, g_Game->player().remove_item(item, amount));
    return 1;
}

int cLuaScript::Percent(lua_State* state) {
    double prob = luaL_checknumber(state, 1);
    bool result = g_Dice.percent(prob);
    lua_pushboolean(state, result);
    return 1;
}

int cLuaScript::Range(lua_State *state) {
    long lower = luaL_checkinteger(state, 1);
    long upper = luaL_checkinteger(state, 2);
    int result = g_Dice.in_range(lower, upper);
    lua_pushinteger(state, result);
    return 1;
}

int cLuaScript::RandomName(lua_State* state) {
    long mode = luaL_checkinteger(state, 1);
    if(mode == 0) {
        lua_pushstring(state, g_GirlNameList.random().c_str());
    } else if (mode == 1) {
        lua_pushstring(state, g_BoysNameList.random().c_str());
    } else if (mode == 2) {
        lua_pushstring(state, g_SurnameList.random().c_str());
    }
    return 1;
}

namespace {
    sImageSpec make_spec(lua_State* state, sGirl& girl, sImagePreset preset, int offset) {
        auto spec = girl.MakeImageSpec(preset);

        lua_getfield(state, offset, "participants");
        if (!lua_isnil(state, offset+1)) {
            long participant_type = luaL_checkinteger(state, offset+1);
            spec.Participants = (ESexParticipants) participant_type;
        }
        lua_pop(state, 1);

        lua_pushstring(state, "tied");
        lua_gettable(state, offset);
        if (!lua_isnil(state, offset+1)) {
            long is_tied = lua_toboolean(state, offset+1);
            spec.IsTied = is_tied ? ETriValue::Yes : ETriValue::No;
        }
        lua_pop(state, 1);

        return spec;
    }
}


int cLuaScript::UpdateImage(lua_State* state) {
    // without a window manager (headless game, tests) there is no image to update
    if(!has_window_manager()) return 0;
    if(!lua_isinteger(state, 1)) {
        auto top_window = window_manager().GetWindow(false);
        if(auto gw = dynamic_cast<cGameWindow*>(top_window)) {
            gw->UpdateImage(luaL_checkstring(state, 1));
            return 0;
        }
    }
    long image_type = luaL_checkinteger(state, 1);
    auto top_window = window_manager().GetWindow(false);

    sImagePreset preset = [&]()-> sImagePreset {
        if(image_type >= (int)EImageBaseType::NUM_TYPES) {
            return (EImagePresets)(image_type  - (int)EImageBaseType::NUM_TYPES);
        } else {
            return (EImageBaseType)(image_type);
        }
    }();

    if(auto gw = dynamic_cast<cGameWindow*>(top_window)) {
        if(lua_gettop(state) == 2) {
            auto girl = gw->get_image_girl();
            if(girl) {
                auto spec = make_spec(state, *girl, preset, 2);
                gw->UpdateImage(spec, g_Dice % 8192);
            }
        } else {
            gw->UpdateImage(preset, g_Dice % 8192);
        }
    } else {
        g_LogFile.warning("scripting", "Script cannot set image on current screen");
    }
    return 0;
}

int cLuaScript::SelectImage(lua_State* state) {
    auto& girl = sLuaGirl::check_type(state, 1);
    long image_type = luaL_checkinteger(state, 2);

    sImagePreset preset = [&]()-> sImagePreset {
        if(image_type >= (int)EImageBaseType::NUM_TYPES) {
            return (EImagePresets)(image_type  - (int)EImageBaseType::NUM_TYPES);
        } else {
            return (EImageBaseType)(image_type);
        }
    }();

    auto spec = girl.MakeImageSpec(preset);

    if(lua_gettop(state) == 3) {
        spec = make_spec(state, girl, preset, 3);
    }

    // TODO I think this breaks when fallback images are involved
    const DirPath& folder = girl.GetImageFolder();
    std::string image = g_Game->image_lookup().find_image(folder.str(), spec, g_Dice % 8192);
    std::string basename = image;
    if(image.size() > folder.str().size() + 1) {
        basename = image.substr(folder.str().size() + 1);
    }
    auto info = g_Game->image_lookup().get_image_info(folder.str(), basename);

    // clear stack and start building the table
    lua_settop(state, 0);

    // create the table
    lua_createtable(state, 0, 3);
    lua_pushstring(state, image.c_str());
    lua_setfield(state, 1, "path");
    lua_pushboolean(state, info.Attributes.IsTied == ETriValue::Yes);
    lua_setfield(state, 1, "tied");
    lua_pushboolean(state, info.Attributes.IsPregnant == ETriValue::Yes);
    lua_setfield(state, 1, "pregnant");
    lua_pushboolean(state, info.Attributes.IsFuta == ETriValue::Yes);
    lua_setfield(state, 1, "futa");
    lua_pushstring(state, get_participant_name(info.Attributes.Participants));
    lua_setfield(state, 1, "participants");

    return 1;
}


int cLuaScript::AddCustomerToDungeon(lua_State* state) {
    int reason = luaL_checkinteger(state, 1);
    int daughters = luaL_checkinteger(state, 2);
    bool wife = lua_toboolean(state, 3);
    g_Game->dungeon().AddCust(reason, daughters, wife);
    return 0;
}

int cLuaScript::AddFamilyToDungeon(lua_State *L) {
    int num_daughters = luaL_checkinteger(L, 1);
    bool mother = lua_toboolean(L, 2);

    // Set the surname for the family
    std::string surname = g_SurnameList.random();
    // `J` zzzzzz - this can probably be done easier
    std::shared_ptr<sGirl> Daughter1 = nullptr;
    std::shared_ptr<sGirl> Daughter2 = nullptr;
    std::shared_ptr<sGirl> Daughter3 = nullptr;
    std::shared_ptr<sGirl> Mother = nullptr;
    std::stringstream NGmsg1;
    std::stringstream NGmsg2;
    std::stringstream NGmsg3;
    std::stringstream NGmsgM;

    int oldest = 18;    // `J` Legal Note: 18 is the Legal Age of Majority for the USA where I live
    if (num_daughters > 0)
    {
        Daughter1 = g_Game->CreateRandomGirl(SpawnReason::KIDNAPPED, (g_Dice % 8) + 18);
        if (Daughter1->age() > oldest) oldest = Daughter1->age();
        Daughter1->SetSurname(surname);
    }
    if (num_daughters > 1)
    {
        Daughter2 = g_Game->CreateRandomGirl(SpawnReason::KIDNAPPED, (g_Dice % 8) + 18);
        if (Daughter2->age() == Daughter1->age())    // if only 2 daughters and their ages are the same, change that
        {                                            // if there is a third daughter, her age can be anything (to allow twins)
            if (Daughter1->age() > 20) Daughter2->age(-(g_Dice % 3 + 1));
            else Daughter2->age((g_Dice % 3 + 1));
        }
        if (Daughter2->age() > oldest) oldest = Daughter2->age();
        Daughter2->SetSurname(surname);
    }
    if (num_daughters > 2)
    {
        Daughter3 = g_Game->CreateRandomGirl(SpawnReason::KIDNAPPED, (g_Dice % 8) + 18);
        if (Daughter3->age() > oldest) oldest = Daughter3->age();
        Daughter3->SetSurname(surname);
    }

    if (mother)    // there is a mother
    {
        Mother = g_Game->CreateRandomGirl(SpawnReason::KIDNAPPED, (g_Dice % (50 - (oldest + 18))) + oldest + 18);    // `J` Legal Note: 18 is the Legal Age of Majority for the USA where I live
        Mother->SetSurname(surname);
        if (!g_Dice.percent(Mother->age())) Mother->gain_trait(traits::MILF);    // the younger the mother the more likely she will be a MILF
        Mother->lose_trait(traits::VIRGIN);

        std::string biography = "Daughter of " + Mother->FullName() + " and a deadbeat brothel client.";

        if (Daughter1)    Daughter1->m_Desc = Daughter1->m_Desc + "\n \n" + biography;
        if (Daughter2)    Daughter2->m_Desc = Daughter2->m_Desc + "\n \n" + biography;
        if (Daughter3)    Daughter3->m_Desc = Daughter3->m_Desc + "\n \n" + biography;

        Mother->m_ChildrenCount[CHILD00_TOTAL_BIRTHS] += num_daughters;
        Mother->m_ChildrenCount[CHILD02_ALL_GIRLS] += num_daughters;
        Mother->m_ChildrenCount[CHILD04_CUSTOMER_GIRLS] += num_daughters;

    }
    std::string kstring = "kidnapped from her family";

    if (num_daughters > 0)
    {
        NGmsg1 << Daughter1->FullName() << " was " << kstring;
        if (num_daughters > 1 || mother)
        {
            NGmsg1 << " along with ";
            if (mother)                    NGmsg1 << "her mother " << Mother->FullName();
            if (num_daughters > 1 && mother)    NGmsg1 << " and ";
            if (num_daughters > 1)
            {
                NGmsg1 << "her sister" << (num_daughters > 2 ? "s " : "") << Daughter2->FullName();
                if (num_daughters > 2)            NGmsg1 << " and " << Daughter3->FullName();
            }
        }
        NGmsg1 << ".";
        Daughter1->AddMessage(NGmsg1.str(), EImageBaseType::PROFILE, EVENT_DUNGEON);
    }
    if (num_daughters > 1)
    {
        NGmsg2 << Daughter2->FullName() << " was " << kstring << " along with ";
        if (Mother) NGmsg2 << "her mother " << Mother->FullName() << " and ";
        NGmsg2 << "her sister" << (num_daughters > 2 ? "s " : " ") << Daughter1->FullName();
        if (num_daughters > 2) NGmsg2 << " and " << Daughter3->FullName();
        NGmsg2 << ".";
        Daughter2->AddMessage(NGmsg2.str(), EImageBaseType::PROFILE, EVENT_DUNGEON);
    }
    if (num_daughters > 2)
    {
        NGmsg3 << Daughter3->FullName() << " was " << kstring << " along with ";
        if (mother) NGmsg3 << "her mother " << Mother->FullName() << " and ";
        NGmsg3 << "her sisters " << Daughter1->FullName() << " and " << Daughter2->FullName() << ".";
        Daughter3->AddMessage(NGmsg3.str(), EImageBaseType::PROFILE, EVENT_DUNGEON);
    }
    if (mother)
    {
        NGmsgM << Mother->FullName() << " was " << kstring;
        if (num_daughters > 0)
        {
            NGmsgM << " along with her daughter" << (num_daughters > 2 ? "s " : " ") << Daughter1->FullName();
            if (num_daughters == 2)        NGmsgM << " and ";
            else if (num_daughters == 3) NGmsgM << ", ";
            if (num_daughters > 1)        NGmsgM << Daughter2->FullName();
            if (num_daughters > 2)        NGmsgM << " and " << Daughter3->FullName();
        }
        NGmsgM << ".";
        Mother->AddMessage(NGmsgM.str(), EImageBaseType::PROFILE, EVENT_DUNGEON);
    }

    if (Daughter1)    g_Game->dungeon().AddGirl(Daughter1, DUNGEON_GIRLKIDNAPPED);
    if (Daughter2)    g_Game->dungeon().AddGirl(Daughter2, DUNGEON_GIRLKIDNAPPED);
    if (Daughter3)    g_Game->dungeon().AddGirl(Daughter3, DUNGEON_GIRLKIDNAPPED);
    if (Mother)       g_Game->dungeon().AddGirl(Mother, DUNGEON_GIRLKIDNAPPED);

    return 0;
}

void cLuaScript::LoadSource(const std::string &file) {
    m_State.load(file);
}

void cLuaScript::PushParameter(sLuaParameter param)
{
    param.push(m_State);
}

bool cLuaScript::CheckFunction(const std::string& function) const {
    return m_State.has_function(function);
}

int cLuaScript::Interpolate(lua_State* state) {
    std::string text = luaL_checkstring(state, -1);

    // Interpolates a string
    // check if we have an active girl context. In that case, interpolate into the text.
    if(sLuaThread::push_girl_context(state)) {
        auto& girl = sLuaGirl::check_type(state, -1);
        text = girl.Interpolate(text);
        lua_pop(state, 1);
    }
    lua_pushstring(state, text.c_str());
    return 1;
}

int cLuaScript::IsCheating(lua_State* state) {
    lua_pushboolean(state, g_Game->allow_cheats());
    return 1;
}

