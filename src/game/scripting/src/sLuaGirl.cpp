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

extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}

#include <algorithm>
#include <type_traits>
#include "character/pregnancy.h"
#include "character/cCustomers.h"
#include "character/cPlayer.h"

#include "character/sGirl.h"
#include "Family.h"
#include "Household.h"
#include "IGame.h"
#include "Prison.h"
#include "buildings/cDungeon.h"
#include "buildings/cBuilding.h"
#include "sLuaGirl.h"
#include "cLuaState.h"
#include "utils/string.hpp"
#include "cGirlTorture.h"
#include "Law.h"
#include "cGirls.h"
#include "cInventory.h"
#include "character/predicates.h"
#include "buildings/cBuildingManager.h"
#include "traits/ITraitsCollection.h"

// to get the currently active building
#include "interface/cWindowManager.h"
#include "character/lust.h"

namespace {
    template<class T>
    constexpr bool is_bool_type(T&& v) {
        return std::is_same<std::decay_t<T>, bool>::value;
    }
}

#define MAKE_LUA_PREDICATE(NAME)                \
int NAME(lua_State *L) {                        \
    auto& girl = sLuaGirl::check_type(L, 1);    \
    auto value = ::NAME(girl);                  \
    static_assert(is_bool_type(value),          \
        "Predicate must return bool");          \
    lua_pushboolean(L, value);                  \
    return 1;                                   \
}

namespace {
    namespace lp {
        MAKE_LUA_PREDICATE(is_addict);
        MAKE_LUA_PREDICATE(has_disease);
        MAKE_LUA_PREDICATE(is_futa);
        MAKE_LUA_PREDICATE(is_virgin);
        MAKE_LUA_PREDICATE(is_nonhuman);
        MAKE_LUA_PREDICATE(is_your_daughter);
        MAKE_LUA_PREDICATE(likes_women);
        MAKE_LUA_PREDICATE(likes_men);
        MAKE_LUA_PREDICATE(dislikes_men);
        MAKE_LUA_PREDICATE(dislikes_women);
    }
}

using namespace scripting;

void sLuaGirl::init(lua_State* L) {
    luaL_newmetatable(L, "wm.Girl");

    cLuaState state{L};
    // metatable.__index = metatable
    lua_pushstring(L, "__index");
    lua_pushvalue(L, -2);
    lua_settable(L, -3);

    // fill in the metatable
    luaL_Reg methods[] = {
            {"stat", sLuaGirl::getset_stat},
            {"skill", sLuaGirl::getset_skill},
            {"enjoyment", sLuaGirl::getset_enjoyment},
            {"add_trait", sLuaGirl::add_trait},
            {"has_trait", sLuaGirl::has_trait},
            {"remove_trait", sLuaGirl::remove_trait},
            {"progress_trait", sLuaGirl::progress_trait},
            {"breast_size", sLuaGirl::breast_size},
            {"has_item", sLuaGirl::has_item},
            {"give_item", sLuaGirl::give_item},
            {"set_free", sLuaGirl::set_free},
            {"check_virginity", sLuaGirl::check_virginity},
            {"lose_virginity", sLuaGirl::lose_virginity},
            {"name", sLuaGirl::get_name},
            {"firstname", sLuaGirl::get_first_name},
            {"is_slave", sLuaGirl::is_slave},
            {"refused_shifts", sLuaGirl::refused_shifts},
            {"clear_refusals", sLuaGirl::clear_refusals},
            {"worked_all_shifts", sLuaGirl::worked_all_shifts},
            {"weekly_flag", sLuaGirl::weekly_flag},
            {"lesson_refusal", sLuaGirl::lesson_refusal},
            {"lesson_skills", sLuaGirl::lesson_skills},
            {"give_lesson", sLuaGirl::give_lesson},
            {"evening_refusal", sLuaGirl::evening_refusal},
            {"begin_evening", sLuaGirl::begin_evening},
            {"spoil_evening", sLuaGirl::spoil_evening},
            {"end_evening", sLuaGirl::end_evening},
            {"evenings", sLuaGirl::evenings},
            {"weeks_with_you", sLuaGirl::weeks_with_you},
            {"is_favourite", sLuaGirl::is_favourite},
            {"favourite_refusal", sLuaGirl::favourite_refusal},
            {"make_favourite", sLuaGirl::make_favourite},
            {"end_favourite", sLuaGirl::end_favourite},
            {"is_your_wife", sLuaGirl::is_your_wife},
            {"wedding_refusal", sLuaGirl::wedding_refusal},
            {"yes_chance", sLuaGirl::yes_chance},
            {"wedding_effect", sLuaGirl::wedding_effect},
            {"propose", sLuaGirl::propose},
            {"divorce", sLuaGirl::divorce},
            {"release_refusal", sLuaGirl::release_refusal},
            {"release", sLuaGirl::release},
            {"change_obedience", sLuaGirl::change_obedience},
            {"dungeon_regime", sLuaGirl::dungeon_regime},
            {"is_sex_type_allowed", sLuaGirl::is_sex_type_allowed},

            {"make_horny", sLuaGirl::make_horny},

            {"is_addict", lp::is_addict},
            {"has_disease", lp::has_disease},
            {"is_futa", lp::is_futa},
            {"is_virgin", lp::is_virgin},
            {"is_nonhuman", lp::is_nonhuman},
            {"is_your_daughter", lp::is_your_daughter},
            {"likes_women", lp::likes_women},
            {"likes_men", lp::likes_men},
            {"dislikes_men", lp::dislikes_men},
            {"dislikes_women", lp::dislikes_women},

            {"calc_player_pregnancy", sLuaGirl::calc_player_pregnancy},
            {"calc_group_pregnancy", sLuaGirl::calc_group_pregnancy},
            {"may_get_pregnant", sLuaGirl::may_get_pregnant},
            {"clear_pregnancy", sLuaGirl::clear_pregnancy},
            {"is_pregnant", sLuaGirl::is_pregnant},
            {"start_pregnancy", sLuaGirl::start_pregnancy},
            {"weeks_pregnant", sLuaGirl::weeks_pregnant},
            {"pregnancy_term", sLuaGirl::pregnancy_term},
            {"set_status", sLuaGirl::set_status},
            {"has_status", sLuaGirl::has_status},
            {"obey_check", sLuaGirl::obey_check},
            {"skill_check", sLuaGirl::skill_check},
            {"add_message", sLuaGirl::add_message},
            {"format", sLuaGirl::format},
            {"money", sLuaGirl::money},
            {"give_money", sLuaGirl::give_money},
            {"take_money", sLuaGirl::take_money},
            {"torture", sLuaGirl::torture},
            {"forced_by_player", sLuaGirl::forced_by_player},
            {"trigger", sLuaGirl::trigger_event},
            {"run_event", sLuaGirl::trigger_sync},
            {"clean_building", sLuaGirl::clean_building},
            {"__gc", sLuaGirl::finalize},
            {nullptr, nullptr}
    };
    luaL_setfuncs(L, methods, 0);

    // register shorthands for skill functions
    for(auto stat: StatsRange) {
        lua_pushstring(L, tolower(get_stat_name(stat)).c_str());
        lua_pushinteger(L, stat);
        lua_pushcclosure(L, up_getset_stat, 1);
        lua_settable(L, -3);
    }

    for(auto skill: SkillsRange) {
        lua_pushstring(L, tolower(get_skill_name(skill)).c_str());
        lua_pushinteger(L, skill);
        lua_pushcclosure(L, up_getset_skill, 1);
        lua_settable(L, -3);
    }

    // clean up the stack -- remove the new meta-table
    lua_pop(L, 1);
}

using LuaGirlRecord = std::shared_ptr<sGirl>;

void sLuaGirl::create(lua_State* L, sGirl* girl) {
    size_t nbytes = sizeof(LuaGirlRecord);
    auto a = (LuaGirlRecord*)lua_newuserdata(L, nbytes);
    new(a) LuaGirlRecord;
    *a = girl->shared_from_this();

    luaL_getmetatable(L, "wm.Girl");
    lua_setmetatable(L, -2);
}

int sLuaGirl::finalize(lua_State* L) {
    void* ud = luaL_checkudata(L, -1, "wm.Girl");
    luaL_argcheck(L, ud != nullptr, -1, "`Girl' expected");
    auto gp = (LuaGirlRecord*)ud;
    gp->~shared_ptr();
    return 0;
}


sGirl& sLuaGirl::check_type(lua_State* L, int index) {
    void *ud = luaL_checkudata(L, index, "wm.Girl");
    luaL_argcheck(L, ud != nullptr, index, "`Girl' expected");
    auto& gp = *(LuaGirlRecord*)ud;
    luaL_argcheck(L, gp != nullptr, index, "girl pointer is null");
    return *gp;
}

template<class T>
int sCharacter<T>::getset_stat(lua_State* L) {
    ICharacter& girl = T::check_type(L, 1);
    long stat = luaL_checkinteger(L, 2);
    if(lua_gettop(L) >= 3) {
        long value = luaL_checkinteger(L, 3);
        bool temp = false;
        if(lua_gettop(L) == 4) {
            temp = lua_toboolean(L, 4);
        }
        if(temp) {
            girl.upd_temp_stat((STATS)stat, value);
        } else {
            girl.upd_base_stat((STATS) stat, value);
        }
        return 0;
    } else {
        int value = girl.get_stat((STATS)stat);
        lua_pushinteger(L, value);
        return 1;
    }
}

template<class T>
int sCharacter<T>::getset_skill(lua_State* L) {
    auto& girl = T::check_type(L, 1);
    long stat = luaL_checkinteger(L, 2);
    if(lua_gettop(L) == 3) {
        long value = luaL_checkinteger(L, 3);
        girl.upd_skill(stat, value);
        return 0;
    } else {
        int value = girl.get_skill(stat);
        lua_pushinteger(L, value);
        return 1;
    }
}

template<class T>
int sCharacter<T>::up_getset_skill(lua_State *L) {
    auto& girl = T::check_type(L, 1);
    int stat = lua_tointeger(L, lua_upvalueindex(1));
    if(lua_gettop(L) == 2) {
        long value = luaL_checkinteger(L, 2);
        girl.upd_skill(stat, value);
        return 0;
    } else {
        int value = girl.get_skill(stat);
        lua_pushinteger(L, value);
        return 1;
    }
}

template<class T>
int sCharacter<T>::up_getset_stat(lua_State *L) {
    auto& girl = T::check_type(L, 1);
    int stat = lua_tointeger(L, lua_upvalueindex(1));
    if(lua_gettop(L) == 2) {
        long value = luaL_checkinteger(L, 2);
        girl.upd_base_stat((STATS)stat, value);
        return 0;
    } else {
        int value = girl.get_stat((STATS)stat);
        lua_pushinteger(L, value);
        return 1;
    }
}

int sLuaGirl::add_trait(lua_State *L) {
    auto& girl = check_type(L, 1);
    const char* trait = luaL_checkstring(L, 2);
    long temp_time = 0;
    if(lua_gettop(L) == 3) {
        temp_time = luaL_checkinteger(L, 3);
    }
    if(temp_time > 0) {
        girl.add_temporary_trait(trait, temp_time);
        lua_pushboolean(L, true);
    } else {
        bool added = girl.gain_trait(trait);
        lua_pushboolean(L, added);
    }
    return 1;
}

int sLuaGirl::has_trait(lua_State *L) {
    auto& girl = check_type(L, 1);
    bool has = false;
    // take an arbitrary number of trait names, return whether one of them is present
    for(int i = 2; i <= lua_gettop(L); ++i) {
        const char* trait = luaL_checkstring(L, i);
        has |= girl.has_active_trait(trait);
    }
    lua_pushboolean(L, has);
    return 1;
}

int sLuaGirl::remove_trait(lua_State *L) {
    auto& girl = check_type(L, 1);
    const char* trait = luaL_checkstring(L, 2);
    girl.lose_trait(trait);
    return 0;
}

int sLuaGirl::progress_trait(lua_State* L) {
    auto& girl = check_type(L, 1);
    const char* trait = luaL_checkstring(L, 2);
    int amount = luaL_checkinteger(L, 3);
    lua_pushboolean(L, girl.progress_trait(trait, amount));
    return 1;
}


int sLuaGirl::make_horny(lua_State *L) {
    auto& girl = check_type(L, 1);
    int amount = luaL_checkinteger(L, 2);
    ::make_horny(girl, amount);
    return 0;
}

int sLuaGirl::breast_size(lua_State* L) {
    auto& girl = check_type(L, 1);
    lua_pushinteger(L, girl.breast_size());
    return 1;
}

int sLuaGirl::get_name(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushstring(L, girl.FullName().c_str());
    return 1;
}

int sLuaGirl::get_first_name(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushstring(L, girl.FirstName().c_str());
    return 1;
}

namespace settings {
    extern const char* PREG_GOOD_FACTOR;
}

namespace {
    /// The scripts call 'girl:calc_player_pregnancy(good, factor)', i.e. the factor is the third argument on the
    /// stack (after the girl and 'good'). It used to be read as the second one, so all factors were ignored.
    /// Also still accept 'girl:calc_player_pregnancy(factor)'.
    /// If 'good' is true (both parties enjoyed it), the factor is multiplied by the setting 'pregnancy.good_sex_factor'.
    double get_pregnancy_factor(lua_State* L) {
        int factor_index = 3;
        if (lua_gettop(L) == 2 && lua_isnumber(L, 2)) {
            factor_index = 2;
        }
        double factor = 1.0;
        if (lua_gettop(L) >= factor_index && !lua_isnil(L, factor_index)) {
            factor = luaL_checknumber(L, factor_index);
        }
        if (factor_index == 3 && lua_isboolean(L, 2) && lua_toboolean(L, 2)) {
            factor *= g_Game->settings().get_float(settings::PREG_GOOD_FACTOR);
        }
        return factor;
    }
}

int sLuaGirl::calc_player_pregnancy(lua_State *L) {
    auto& girl = check_type(L, 1);

    double factor = get_pregnancy_factor(L);
    // The scripts announce the pregnancy themselves (they get the result), so don't show a second message here.
    bool preg = girl.calc_pregnancy(&g_Game->player(), factor, true);
    lua_pushboolean(L, !preg);
    return 1;
}

int sLuaGirl::calc_group_pregnancy(lua_State *L) {
    auto& girl = check_type(L, 1);

    double factor = get_pregnancy_factor(L);
    bool not_preg = girl.calc_group_pregnancy(&g_Game->player(), factor);
    lua_pushboolean(L, !not_preg);
    return 1;
}

int sLuaGirl::may_get_pregnant(lua_State *L) {
    lua_pushboolean(L, ::may_get_pregnant(check_type(L, 1)));
    return 1;
}

int sLuaGirl::getset_enjoyment(lua_State* L) {
    auto& girl = check_type(L, 1);
    auto cat = static_cast<EActivity>(luaL_checkinteger(L, 2));
    if(lua_gettop(L) == 3) {
        long value = luaL_checkinteger(L, 3);
        girl.enjoyment(cat, value);
        return 0;
    } else {
        int value = girl.enjoyment(cat);
        lua_pushinteger(L, value);
        return 1;
    }
}

int sLuaGirl::acquire_girl(lua_State* L) {
    auto& girl = check_type(L, 1);
    /* MYR: For some reason I can't figure out, a number of girl's house percentages
            are at zero or set to zero when they are sent to the brothel. I'm not sure
            how to fix it, so I'm explicitly setting the percentage to 60 here */
    girl.house(60);

    std::shared_ptr<sGirl> girl_owner = girl.shared_from_this();
    if(girl_owner == nullptr) {
        return luaL_error(L, "Girl %s does not have an associated shared_ptr. Aborting.", girl.FullName().c_str());
    }
    if(girl.m_Building != nullptr) {
        return luaL_error(L, "Girl %s already is associated with a building. Something went wrong.", girl.FullName().c_str());
    }
    // if she's in the global girl pool, we can now remove her.
    g_Game->girl_pool().TakeGirl(&girl);

    std::string text = girl.FullName();
/*
*    OK: how rebellious is this floozy?
*/
    // as rebellious as before the willingness rework: about obedience 25 or less
    if(girl.refuse_chance(EActivity::GENERIC, 30) >= 50) {
        text += " is rebellious and poorly trained. " + g_Game->household().arrive(std::move(girl_owner), DUNGEON_NEWGIRL);
        g_Game->push_message(text, 0);
        return 0;
    }
/*
*    She qualifies for brothel duty - is there room?
*    let's get some numbers
*/
    // the active building; without a window (headless game, tests) or an active building, the first brothel
    cBuilding* active = has_window_manager() ? window_manager().GetActiveBuilding() : nullptr;
    if(!active) active = g_Game->buildings().building_with_type(BuildingType::BROTHEL);
    if(!active) {
        text += " works for you now. " + g_Game->household().arrive(std::move(girl_owner), DUNGEON_NEWGIRL);
        g_Game->push_message(text, 0);
        return 0;
    }
    cBuilding& building = *active;
    int total_rooms = building.m_NumRooms;
    int rooms_used  = building.num_girls();
    int diff = total_rooms - rooms_used;
/*
*    now then...
*/
    if(diff <= 0) {
        text += " works for you now, but " + building.name() + " is full. " +
                g_Game->household().arrive(std::move(girl_owner), DUNGEON_NEWGIRL);
        g_Game->push_message(text, 0);
        return 0;
    }
/*
*    otherwise, it's very simple
*/
    text += " has been sent to your current brothel.";
    building.add_girl(std::move(girl_owner));
    g_Game->push_message(text, 0);
    return 0;
}

int sLuaGirl::create_random_girl(lua_State *L) {
    long reason = luaL_checkinteger(L, 1);
    long age = luaL_optinteger(L, 2, -1);
    auto newgirl = g_Game->CreateRandomGirl(static_cast<SpawnReason>(reason), age);
    sGirl* gptr = newgirl.get();
    g_Game->girl_pool().AddGirl(std::move(newgirl));
    create(L, gptr);
    return 1;
}

int sLuaGirl::to_dungeon(lua_State *L) {
    auto& girl = check_type(L, 1);
    long reason = luaL_checkinteger(L, 2);

    std::shared_ptr<sGirl> girl_owner = nullptr;
    if(girl.m_Building) {
        girl_owner = girl.m_Building->remove_girl(&girl);
    } else {
        girl_owner = g_Game->girl_pool().TakeGirl(&girl);
        // she may sit there already, for want of a free room
        if (!girl_owner) girl_owner = g_Game->dungeon().RemoveGirl(&girl);
        // a girl met at the try-outs belongs to nobody yet
        if (!girl_owner) girl_owner = girl.shared_from_this();
    }
    // TODO this fails if the girl is in prison/runaway

    g_Game->dungeon().AddGirl(std::move(girl_owner), reason);
    return 0;
}

int sLuaGirl::to_jail(lua_State *L) {
    auto& girl = check_type(L, 1);

    if(girl.m_Building) {
        // a girl of the player comes back to him
        const std::string lot = girl.m_Building->lot();
        prison::lock_up(girl.m_Building->remove_girl(&girl), prison::EOffence::THEFT, lot);
    } else if(auto girl_owner = g_Game->girl_pool().TakeGirl(&girl)) {
        g_Game->GetPrison().AddGirl(std::move(girl_owner));
    }
    // a girl who is in prison already or has run away stays where she is
    return 0;
}

int sLuaGirl::leaves_for_good(lua_State *L) {
    g_Game->girl_pool().TakeGirl(&check_type(L, 1));
    return 0;
}

int sLuaGirl::is_slave(lua_State *L) {
    auto& girl = check_type(L, 1);
    bool slave = girl.is_slave();
    lua_pushboolean(L, slave);
    return 1;
}

int sLuaGirl::refused_shifts(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushinteger(L, girl.m_ObedienceTracker.recent_refusals());
    return 1;
}

int sLuaGirl::clear_refusals(lua_State *L) {
    auto& girl = check_type(L, 1);
    girl.m_ObedienceTracker.clear_refusals();
    return 0;
}

int sLuaGirl::worked_all_shifts(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushboolean(L, girl.m_ObedienceTracker.worked_all_shifts_last_week());
    return 1;
}

int sLuaGirl::weekly_flag(lua_State *L) {
    auto& girl = check_type(L, 1);
    std::string name = luaL_checkstring(L, 2);
    auto& t = girl.m_ObedienceTracker;
    bool* flag = nullptr;
    if(name == "praised") flag = &t.Praised;
    else if(name == "rewarded") flag = &t.Rewarded;
    else if(name == "talked") flag = &t.Talked;
    else return luaL_error(L, "Unknown weekly flag '%s'", name.c_str());
    if(lua_gettop(L) >= 3) {
        *flag = lua_toboolean(L, 3);
    }
    lua_pushboolean(L, *flag);
    return 1;
}

int sLuaGirl::lesson_refusal(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushstring(L, household::why_no_lesson(girl).c_str());
    return 1;
}

int sLuaGirl::lesson_skills(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_newtable(L);
    int index = 0;
    for (SKILLS skill : household::lesson_skills(girl)) {
        const std::string name = get_skill_name(skill);
        const auto gain = household::lesson_gain(girl, skill);
        std::string text = name + ": " + std::to_string(girl.get_skill(skill)) + ", +" + std::to_string(gain.first);
        if (gain.second > gain.first) text += " to +" + std::to_string(gain.second);
        lua_newtable(L);
        lua_pushinteger(L, skill);
        lua_setfield(L, -2, "skill");
        lua_pushstring(L, name.c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L, text.c_str());
        lua_setfield(L, -2, "text");
        lua_rawseti(L, -2, ++index);
    }
    return 1;
}

int sLuaGirl::give_lesson(lua_State *L) {
    auto& girl = check_type(L, 1);
    const long skill = luaL_checkinteger(L, 2);
    if (skill < 0 || skill >= NUM_SKILLS) return luaL_error(L, "Unknown skill %d", (int)skill);
    lua_pushinteger(L, g_Game->household().give_lesson(girl, static_cast<SKILLS>(skill)));
    return 1;
}

// ---- you and her, see Family.h ----

int sLuaGirl::evening_refusal(lua_State *L) {
    lua_pushstring(L, family::why_no_evening(check_type(L, 1)).c_str());
    return 1;
}

int sLuaGirl::begin_evening(lua_State *L) {
    lua_pushboolean(L, g_Game->family().begin_evening(check_type(L, 1)));
    return 1;
}

int sLuaGirl::spoil_evening(lua_State *L) {
    check_type(L, 1);
    g_Game->family().spoil_evening();
    return 0;
}

int sLuaGirl::end_evening(lua_State *L) {
    lua_pushboolean(L, g_Game->family().end_evening(check_type(L, 1)));
    return 1;
}

int sLuaGirl::evenings(lua_State *L) {
    lua_pushinteger(L, check_type(L, 1).m_Evenings);
    return 1;
}

int sLuaGirl::weeks_with_you(lua_State *L) {
    lua_pushinteger(L, check_type(L, 1).m_WeeksPast);
    return 1;
}

int sLuaGirl::is_favourite(lua_State *L) {
    lua_pushboolean(L, family::is_favourite(check_type(L, 1)));
    return 1;
}

int sLuaGirl::favourite_refusal(lua_State *L) {
    lua_pushstring(L, family::why_not_favourite(check_type(L, 1)).c_str());
    return 1;
}

int sLuaGirl::make_favourite(lua_State *L) {
    auto& girl = check_type(L, 1);
    if (family::why_not_favourite(girl).empty()) g_Game->family().make_favourite(girl);
    return 0;
}

int sLuaGirl::end_favourite(lua_State *L) {
    if (family::is_favourite(check_type(L, 1))) g_Game->family().end_favourite();
    return 0;
}

int sLuaGirl::is_your_wife(lua_State *L) {
    lua_pushboolean(L, family::is_wife(check_type(L, 1)));
    return 1;
}

int sLuaGirl::wedding_refusal(lua_State *L) {
    lua_pushstring(L, family::why_no_wedding(check_type(L, 1)).c_str());
    return 1;
}

int sLuaGirl::yes_chance(lua_State *L) {
    lua_pushinteger(L, family::yes_chance(check_type(L, 1)));
    return 1;
}

int sLuaGirl::wedding_effect(lua_State *L) {
    const int nobility = family::wedding_nobility(check_type(L, 1));
    std::string text = "Your favour with the church: +" + std::to_string(family::WEDDING_CHURCH);
    if (nobility != 0) text += ", with the nobility: " + std::string(nobility > 0 ? "+" : "") + std::to_string(nobility);
    lua_pushstring(L, (text + ".").c_str());
    return 1;
}

int sLuaGirl::propose(lua_State *L) {
    lua_pushboolean(L, g_Game->family().propose(check_type(L, 1)));
    return 1;
}

int sLuaGirl::divorce(lua_State *L) {
    if (family::is_wife(check_type(L, 1))) g_Game->family().divorce();
    return 0;
}

int sLuaGirl::release_refusal(lua_State *L) {
    lua_pushstring(L, family::why_no_release(check_type(L, 1)).c_str());
    return 1;
}

int sLuaGirl::release(lua_State *L) {
    auto& girl = check_type(L, 1);
    luaL_checktype(L, 2, LUA_TBOOLEAN);
    lua_pushboolean(L, g_Game->family().release(girl, lua_toboolean(L, 2)));
    return 1;
}

int sLuaGirl::dungeon_regime(lua_State *L) {
    auto& girl = check_type(L, 1);
    auto& dungeon = g_Game->dungeon();
    int pos = dungeon.GetGirlPos(&girl);
    if(pos < 0) {
        lua_pushnil(L);     // she is not in the dungeon
        return 1;
    }
    auto* dgirl = dungeon.GetGirl(pos);
    if(lua_gettop(L) >= 2) {
        std::string regime = luaL_checkstring(L, 2);
        if(regime == "order") dgirl->m_Regime = EDungeonRegime::ORDER;
        else if(regime == "isolation") dgirl->m_Regime = EDungeonRegime::ISOLATION;
        else return luaL_error(L, "Unknown dungeon regime '%s'", regime.c_str());
    }
    lua_pushstring(L, dgirl->m_Regime == EDungeonRegime::ISOLATION ? "isolation" : "order");
    return 1;
}

int sLuaGirl::change_obedience(lua_State *L) {
    auto& girl = check_type(L, 1);
    int amount = (int)luaL_checkinteger(L, 2);
    const char* reason = luaL_optstring(L, 3, "interaction");
    obedience::change(girl, amount, reason);
    return 0;
}

int sLuaGirl::is_sex_type_allowed(lua_State *L) {
    auto& girl = check_type(L, 1);
    auto skill = (SKILLS)luaL_checkinteger(L, 2);
    bool allowed = girl.is_sex_type_allowed(skill);
    lua_pushboolean(L, allowed);
    return 1;
}

int sLuaGirl::has_item(lua_State *L) {
    auto& girl = check_type(L, 1);
    const char* item = luaL_checkstring(L, 2);
    bool has = girl.has_item(item);
    lua_pushboolean(L, has);
    return 1;
}

int sLuaGirl::give_item(lua_State *L) {
    auto& girl = check_type(L, 1);
    const char* name = luaL_checkstring(L, 2);
    const sInventoryItem* item = g_Game->inventory_manager().GetItem(name);
    if(!item) {
        return luaL_error(L, "Unknown item '%s'", name);
    }
    bool given = girl.add_item(item);
    if(given && girl.can_equip(item)) girl.equip(item, false);
    lua_pushboolean(L, given);
    return 1;
}

int sLuaGirl::set_free(lua_State *L) {
    auto& girl = check_type(L, 1);
    if(girl.is_slave() && girl.m_Building) {
        cGirls::FreeGirls({&girl}, false);
    }
    return 0;
}

int sLuaGirl::check_virginity(lua_State *L) {
    auto& girl = check_type(L, 1);
    lua_pushboolean(L, is_virgin(girl));
    return 1;
}

int sLuaGirl::lose_virginity(lua_State *L) {
    auto& girl = check_type(L, 1);
    bool result = girl.lose_trait(traits::VIRGIN);
    lua_pushboolean(L, result);
    return 1;
}

int sLuaGirl::add_message(lua_State *L) {
    auto& girl = check_type(L, 1);
    std::string message = luaL_checkstring(L, 2);
    int imgtype = luaL_checkinteger(L, 3);
    auto evtype = static_cast<EEventType>(luaL_checkinteger(L, 4));
    girl.AddMessage(message, (EImageBaseType)imgtype, evtype);
    return 0;
}

int sLuaGirl::format(lua_State* L) {
    auto& girl = check_type(L, 1);
    const char* pattern = luaL_checkstring(L, 2);
    std::string processed = girl.Interpolate(pattern);
    lua_pushstring(L, processed.c_str());
    return 1;
}


int sLuaGirl::clear_pregnancy(lua_State *L) {
    auto& girl = check_type(L, 1);
    girl.clear_pregnancy();
    return 0;
}

int sLuaGirl::is_pregnant(lua_State *L) {
    auto& girl = check_type(L, 1);
    bool result = girl.is_pregnant();
    lua_pushboolean(L, result);
    return 1;
}

int sLuaGirl::start_pregnancy(lua_State *L) {
    auto& girl = check_type(L, 1);
    long by_whom = luaL_checkinteger(L, 2);

    if (by_whom == 0)                    // STATUS_PREGNANT_BY_PLAYER
    {
        create_pregnancy(girl, 1, STATUS_PREGNANT_BY_PLAYER, g_Game->player());
    }
    else
    {
        sCustomer Cust;
        create_pregnancy(girl, 1, STATUS_PREGNANT, Cust);
    }
    return 0;
}

int sLuaGirl::set_status(lua_State *L) {
    auto& girl = check_type(L, 1);
    unsigned status = luaL_checkinteger(L, 2);
    long setto = luaL_checkinteger(L, 3);
    if (status == STATUS_PREGNANT || status == STATUS_PREGNANT_BY_PLAYER || status == STATUS_INSEMINATED)    // if creating pregnancy, remove old pregnancies
    {
        luaL_error(L, "use `start_pregnancy` and `clear_pregnancy` for pregnancy related status");
    }
    else
    {
        // Set value
        if (setto)    girl.set_status((STATUS)status);
        else         girl.remove_status((STATUS)status);
    }
    return 0;
}

int sLuaGirl::has_status(lua_State* L) {
    auto& girl = check_type(L, 1);
    unsigned status = luaL_checkinteger(L, 2);
    bool has = girl.has_status((STATUS)status);
    lua_pushboolean(L, has);
    return 1;
}

int sLuaGirl::obey_check(lua_State * L)
{
    auto& girl = check_type(L, 1);
    auto action = EActivity::GENERIC;
    if(lua_gettop(L) == 2) {
        action = (EActivity)luaL_checkinteger(L, 2);
    }

    bool disobey = girl.disobey_check(action);
    lua_pushboolean(L, !disobey);
    return 1;
}

int sLuaGirl::skill_check(lua_State* L) {
    // probability increases linearly until target is reached, where it becomes 100%
    // if less than target - 33, it is 0%
    auto& girl = check_type(L, 1);
    long skill = luaL_checkinteger(L, 2);
    long target = luaL_checkinteger(L, 3);

    int skill_val = girl.get_skill(skill);
    if(skill_val > target) {
        lua_pushboolean(L, true);
        return 1;
    }
    int deficiency = target - skill_val;
    if(deficiency > 33) {
        lua_pushboolean(L, false);
    } else {
        lua_pushboolean(L, g_Dice.percent(100 - 100 * deficiency / 33));
    }
    return 1;
}


int sLuaGirl::torture(lua_State* L) {
    auto& girl = check_type(L, 1);
    cGirlTorture gt(&girl);
    return 0;
}

// girl:forced_by_player()
//
/// Stage 3b: the player forced her into sex. It counts once a week for each girl, however often a script calls it:
/// the suspicion and her record if the law protects her, the church either way.
int sLuaGirl::forced_by_player(lua_State* L) {
    auto& girl = check_type(L, 1);
    law::forced_sex(girl);
    return 0;
}

// girl:clean_building()
//
/// The girl cleans the building and gains some experience.
int sLuaGirl::clean_building(lua_State* L) {
    auto& girl = check_type(L, 1);

    if(auto building = girl.m_Building)
    {
       auto improvement = std::max(((girl.service() / 10 + 5) * 10), 50);
       building->m_Filthiness -= improvement;
       girl.service(+1);
    }

    return 0;
}

int sLuaGirl::trigger_event(lua_State* L) {
    auto& girl = check_type(L, 1);
    const char* event = luaL_checkstring(L, 2);
    {
        // The handle has to be released before lua_yield: lua is compiled as C, so lua_yield leaves this function with
        // longjmp, which skips the destructors of local objects. A handle that is still alive at that point is leaked.
        auto async_script_handle = girl.TriggerEvent(event);
        // if the event handler already ran to completion, there is nothing to wait for
        if(async_script_handle->is_finished()) {
            return 0;
        }
        async_script_handle->SetDoneCallback([L](const sScriptValue& val) {
            sLuaThread* thread = sLuaThread::get_active_thread(L);
            thread->resume(0);
        });
    }
    return lua_yield(L, 0);
}


int sLuaGirl::trigger_sync(lua_State* L) {
    auto& girl = check_type(L, 1);
    const char* event = luaL_checkstring(L, 2);
    sImageSpec spec;
    spec.BasicImage = EImageBaseType::PROFILE;
    scripting::sLuaEventResult er{&spec};
    girl.CallScriptFunction(event, er);
    lua_pushstring(L, er.Text.c_str());
    // TODO use the actual image spec!
    lua_pushinteger(L, (int)er.Image->BasicImage);
    return 2;
}

int sLuaGirl::money(lua_State * L)
{
    auto& girl = check_type(L, 1);
    lua_pushinteger(L, girl.m_Money);
    return 1;
}

int sLuaGirl::give_money(lua_State * L)
{
    auto& girl = check_type(L, 1);
    long gold = luaL_checkinteger(L, 2);
    if(gold < 0)
        luaL_error(L, "Use `take_money` function if you want to take money from a girl.");

    girl.m_Money += gold;
    g_Game->gold().misc_credit(-gold);
    return 0;
}

int sLuaGirl::take_money(lua_State * L)
{
    auto& girl = check_type(L, 1);
    int gold = luaL_checkinteger(L, 2);
    if(gold < 0)
        luaL_error(L, "Use `give_money` function if you want to give money to a girl.");

    girl.m_Money = std::max(0, girl.m_Money - gold);
    return 0;
}

int sLuaGirl::weeks_pregnant(lua_State* L)
{
    auto& girl = check_type(L, 1);
    lua_pushinteger(L, girl.m_WeeksPreg);
    return 1;
}

int sLuaGirl::pregnancy_term(lua_State* L)
{
    auto& girl = check_type(L, 1);
    lua_pushinteger(L, girl.get_preg_duration());
    return 1;
}

void sLuaCustomer::init(lua_State* L) {
    luaL_newmetatable(L, "wm.Customer");

    cLuaState state{L};
    // metatable.__index = metatable
    lua_pushstring(L, "__index");
    lua_pushvalue(L, -2);
    lua_settable(L, -3);

    // fill in the metatable
    luaL_Reg methods[] = {
            {"stat", getset_stat},
            {"skill", getset_skill},
            {nullptr, nullptr}
    };
    luaL_setfuncs(L, methods, 0);

    // register shorthands for skill functions
    for(auto stat: StatsRange) {
        lua_pushstring(L, tolower(get_stat_name(stat)).c_str());
        lua_pushinteger(L, stat);
        lua_pushcclosure(L, up_getset_stat, 1);
        lua_settable(L, -3);
    }

    for(auto skill: SkillsRange) {
        lua_pushstring(L, tolower(get_skill_name(skill)).c_str());
        lua_pushinteger(L, skill);
        lua_pushcclosure(L, up_getset_skill, 1);
        lua_settable(L, -3);
    }

    // clean up the stack -- remove the new meta-table
    lua_pop(L, 1);
}

void sLuaCustomer::create(lua_State* L, sCustomer* cust) {
    size_t nbytes = sizeof(sCustomer**);
    auto a = (sCustomer**)lua_newuserdata(L, nbytes);
    *a = cust;

    luaL_getmetatable(L, "wm.Customer");
    lua_setmetatable(L, -2);
}

sCustomer& sLuaCustomer::check_type(lua_State* L, int index) {
    void *ud = luaL_checkudata(L, index, "wm.Customer");
    luaL_argcheck(L, ud != nullptr, index, "`wmCustomer' expected");
    sCustomer* gp = *(sCustomer**)ud;
    luaL_argcheck(L, gp != nullptr, index, "girl pointer is null");
    return *gp;
}
