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

#ifndef CRAZYS_WM_MOD_SLUAGIRL_H
#define CRAZYS_WM_MOD_SLUAGIRL_H

class sGirl;
class sCustomer;
struct lua_State;

template<class T>
struct sCharacter {
    static int getset_stat(lua_State* L);
    static int getset_skill(lua_State* L);

    static int up_getset_stat(lua_State* L);
    static int up_getset_skill(lua_State* L);
};

struct sLuaGirl : public sCharacter<sLuaGirl>{
    static void init(lua_State* L);
    static void create(lua_State* state, sGirl* girl);
    static int finalize(lua_State* state);
    static sGirl& check_type(lua_State* L, int index);

    static int add_trait(lua_State* L);
    static int has_trait(lua_State* L);
    static int remove_trait(lua_State* L);
    static int progress_trait(lua_State* L);

    static int breast_size(lua_State* L);

    static int check_virginity(lua_State* L);
    static int lose_virginity(lua_State* L);

    static int obey_check(lua_State* L);
    static int trigger_event(lua_State* L);
    static int trigger_sync(lua_State* L);

    static int calc_player_pregnancy(lua_State* L);
    static int calc_group_pregnancy(lua_State* L);
    static int may_get_pregnant(lua_State* L);
    static int clear_pregnancy(lua_State* L);
    static int is_pregnant(lua_State* L);
    static int start_pregnancy(lua_State* L);
    static int weeks_pregnant(lua_State* L);
    static int pregnancy_term(lua_State* L);

    static int set_status(lua_State* L);
    static int has_status(lua_State* L);

    static int make_horny(lua_State* L);

    static int get_name(lua_State* L);
    static int get_first_name(lua_State* L);
    static int is_slave(lua_State* L);
    static int refused_shifts(lua_State* L);
    static int clear_refusals(lua_State* L);
    static int worked_all_shifts(lua_State* L);
    static int weekly_flag(lua_State* L);
    static int lesson_refusal(lua_State* L);
    static int lesson_skills(lua_State* L);
    static int give_lesson(lua_State* L);
    /// you and her, see Family.h
    static int evening_refusal(lua_State* L);
    static int begin_evening(lua_State* L);
    static int spoil_evening(lua_State* L);
    static int end_evening(lua_State* L);
    static int evenings(lua_State* L);
    static int weeks_with_you(lua_State* L);
    static int is_favourite(lua_State* L);
    static int favourite_refusal(lua_State* L);
    static int make_favourite(lua_State* L);
    static int end_favourite(lua_State* L);
    static int is_your_wife(lua_State* L);
    static int wedding_refusal(lua_State* L);
    static int yes_chance(lua_State* L);
    static int wedding_effect(lua_State* L);
    static int propose(lua_State* L);
    static int divorce(lua_State* L);
    static int release_refusal(lua_State* L);
    static int release(lua_State* L);
    static int change_obedience(lua_State* L);
    static int dungeon_regime(lua_State* L);
    static int is_sex_type_allowed(lua_State* L);

    static int has_item(lua_State* L);
    /// stage 3b: gives her an item by name (and puts it on, if she can wear it); an error for an unknown item
    static int give_item(lua_State* L);
    /// stage 3b: sets a slave free, as the player does in the girl list (the church is pleased)
    static int set_free(lua_State* L);
    /// TODO separate functions for Player gives money and Girl gets money
    static int money(lua_State* L);
    static int give_money(lua_State* L);
    static int take_money(lua_State* L);
    static int clean_building(lua_State* L);
    /// stage 3b: the player forced her into sex (`law::forced_sex`)
    static int forced_by_player(lua_State* L);

    static int add_message(lua_State* L);
    static int format(lua_State* L);

    static int skill_check(lua_State* L);

    static int getset_enjoyment(lua_State* L);

    // sex


    // global functions
    static int acquire_girl(lua_State* L);
    static int to_dungeon(lua_State* L);
    static int to_jail(lua_State* L);
    /// A girl of nobody dies or leaves the town (see meeting::run).
    static int leaves_for_good(lua_State* L);
    static int torture(lua_State* L);
    /// TODO memory management
    static int create_random_girl(lua_State* L);
};

struct sLuaCustomer : public sCharacter<sLuaCustomer>{
    static void init(lua_State* L);
    static void create(lua_State* L, sCustomer* girl);
    static sCustomer& check_type(lua_State* L, int index);
};

#endif //CRAZYS_WM_MOD_SLUAGIRL_H
