/*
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


// Stage 1 of the arena (Martin, 28 December): magic and weapons are worth the same in every fight.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <memory>
#include "cGangs.h"
#include "cGirlGangFight.h"
#include "cGirls.h"
#include "cInventory.h"
#include "cRng.h"
#include "IGame.h"
#include "Inventory.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "combat/action.h"
#include "combat/combat.h"
#include "combat/combatant.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"

extern cRng g_Dice;

namespace {
    /// Both have their main skill at `level`; the warrior is stronger and tougher, the mage more agile.
    std::unique_ptr<Combatant> warrior(int level, double weapon) {
        auto her = std::make_unique<Combatant>("Warrior", 100, 60, 0, 40 + level * 35 / 100, level, 10,
                                               35 + level * 35 / 100, 35 + level * 45 / 100);
        her->set_weapon("a sword", weapon);
        return her;
    }

    std::unique_ptr<Combatant> mage(int level, double staff, int mana) {
        auto her = std::make_unique<Combatant>("Mage", 100, mana, 0, 35 + level * 30 / 100, 20, level,
                                               40 + level * 35 / 100, 30 + level * 20 / 100);
        her->set_weapon("a staff", staff);
        her->set_focus(staff);
        return her;
    }

    double health_left(Combatant& fighter) {
        return double(fighter.get_hitpoints()) / fighter.get_max_hp();
    }

    /// How many of 100 duels the warrior wins. If both still stand, the one who is hurt less has won.
    double warrior_wins(int level, double weapons) {
        constexpr int DUELS = 2000;
        double won = 0;
        for (int i = 0; i < DUELS; ++i) {
            Combat combat(ECombatObjective::KILL, ECombatObjective::KILL);
            const bool attacks = i % 2;
            combat.add_combatant(attacks ? ECombatSide::ATTACKER : ECombatSide::DEFENDER, warrior(level, weapons));
            combat.add_combatant(attacks ? ECombatSide::DEFENDER : ECombatSide::ATTACKER, mage(level, weapons, level));
            combat.rehearse(10);
            auto& attacker = *combat.get_attackers().members.front();
            auto& defender = *combat.get_defenders().members.front();
            const double left = health_left(attacks ? attacker : defender) - health_left(attacks ? defender : attacker);
            won += left > 0 ? 1 : left == 0 ? 0.5 : 0;
        }
        return 100 * won / DUELS;
    }

    double spell_damage(Combatant& her) {
        auto target = warrior(50, 1);
        return MagicalAttack(nullptr).expected_damage(her, *target);
    }
}

TEST_CASE("Combat: the better the mage, the more often her spell succeeds") {
    const MagicalAttack spell(nullptr);
    double before = 0;
    for (int level : {0, 25, 50, 75, 100}) {
        const double chance = spell.spell_chance(*mage(level, 1, 100));
        CHECK(chance > before);
        CHECK(chance >= 0.5);
        CHECK(chance <= 0.8);
        before = chance;
    }
}

TEST_CASE("Combat: a warrior and a mage who are equally good win about as often against each other") {
    g_Dice.seed(5);
    for (int level : {50, 65, 80, 95}) {
        for (double weapons : {1.45, 2.0}) {
            CAPTURE(level);
            CAPTURE(weapons);
            const double won = warrior_wins(level, weapons);
            CHECK(won > 42);
            CHECK(won < 58);
        }
    }
}

TEST_CASE("Combat: a staff strengthens her spells, a sword does not") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    const auto* staff = items.GetItem("Rune Staff");
    const auto* small_staff = items.GetItem("Crystal Staff");
    const auto* sword = items.GetItem("Sword of Air");
    REQUIRE(staff);
    REQUIRE(small_staff);
    REQUIRE(sword);

    auto her = mage(60, 1, 100);
    const double bare = spell_damage(*her);
    her->wield(*sword);
    CHECK(spell_damage(*her) == doctest::Approx(bare));
    CHECK(her->get_weapon_multiplier() == doctest::Approx(2));
    her->wield(*staff);
    CHECK(spell_damage(*her) == doctest::Approx(2 * bare));
    her->wield(*small_staff);    // the strongest counts, whatever comes last
    CHECK(spell_damage(*her) == doctest::Approx(2 * bare));
    CHECK(her->get_weapon_multiplier() == doctest::Approx(2));

    // the same for a girl who wears it
    sGirl girl(false);
    girl.set_skill_direct(SKILL_MAGIC, 60);
    for (STATS stat : {STAT_HEALTH, STAT_MANA}) girl.set_stat(stat, 100);
    girl.add_item(staff, 1);
    girl.equip(staff, true);
    CHECK(Combatant(girl).get_focus_multiplier() == doctest::Approx(2));
}

TEST_CASE("Combat: the better weapons of a gang are staffs for its mages") {
    g_Dice.seed(3);
    sGang gang("Test");
    for (int& skill : gang.m_Skills) skill = 60;
    for (int& stat : gang.m_Stats) stat = 60;
    gang.m_Num = 15;
    gang.set_weapon_level(3);
    Combat combat(ECombatObjective::KILL, ECombatObjective::KILL);
    combat.add_combatants(ECombatSide::ATTACKER, gang);
    int mages = 0, warriors = 0;
    for (auto& member : combat.get_attackers().members) {
        CHECK(member->get_weapon_multiplier() == doctest::Approx(2));
        if (member->get_focus_multiplier() > 1) ++mages;
        else ++warriors;
    }
    CHECK(mages > 0);
    CHECK(warriors > 0);
}

TEST_CASE("Combat: a gang good at magic and a gang good with weapons are worth the same in a brawl") {
    test_game::sHeadlessGame game;
    g_Dice.seed(7);
    constexpr int BRAWLS = 2500;
    double lost[2] = {};
    for (int i = 0; i < BRAWLS; ++i) {
        sGang fighters("Fighters"), mages("Mages");
        for (sGang* gang : {&fighters, &mages}) {
            for (int& skill : gang->m_Skills) skill = 60;
            for (int& stat : gang->m_Stats) stat = 60;
            gang->m_Skills[SKILL_COMBAT] = gang == &fighters ? 70 : 40;
            gang->m_Skills[SKILL_MAGIC] = gang == &fighters ? 40 : 70;
            gang->m_Num = 10;
            gang->set_weapon_level(2);
        }
        GangBrawl(i % 2 ? fighters : mages, i % 2 ? mages : fighters);
        lost[0] += 10 - fighters.m_Num;
        lost[1] += 10 - mages.m_Num;
    }
    CAPTURE(lost[0] / BRAWLS);
    CAPTURE(lost[1] / BRAWLS);
    CHECK(lost[0] < 1.25 * lost[1]);
    CHECK(lost[1] < 1.25 * lost[0]);
}

TEST_CASE("Combat: the toughness of a gang counts for all its members") {
    sGang gang("Test");
    for (int& skill : gang.m_Skills) skill = 40;
    for (int& stat : gang.m_Stats) stat = 40;
    gang.m_Num = 15;
    auto health = [&](int constitution) {
        g_Dice.seed(3);
        gang.m_Stats[STAT_CONSTITUTION] = constitution;
        Combat combat(ECombatObjective::KILL, ECombatObjective::KILL);
        combat.add_combatants(ECombatSide::ATTACKER, gang);
        int weakest = 100000;
        for (auto& member : combat.get_attackers().members) weakest = std::min(weakest, member->get_max_hp());
        return weakest;
    };
    CHECK(health(100) > 1.2 * health(20));
}

TEST_CASE("Arena: a daughter never meets a beast in the ring") {
    test_game::sHeadlessGame game;
    g_Dice.seed(9);
    auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::ARENA});
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 6; ++i) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(i % 2 ? "Daughter" : "Fighter", "", std::to_string(i));
        for (STATS stat : {STAT_OBEDIENCE, STAT_SPIRIT, STAT_CONFIDENCE}) girl->set_stat(stat, 100);
        if (i % 2) girl->raw_traits().add_inherent_trait(traits::YOUR_DAUGHTER);
        girl->lose_trait(traits::VIRGIN);
        REQUIRE(is_your_daughter(*girl) == bool(i % 2));
        REQUIRE_FALSE(is_virgin(*girl));
        arena.add_girl(girl);
        girls.push_back(girl);
    }
    int punished[2] = {}, rescued[2] = {};
    for (int week = 0; week < 6; ++week) {
        g_Game->storage().add_to_beasts(50);
        for (auto& girl : girls) {
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS}) girl->set_stat(stat, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->m_DayJob = girl->m_NightJob = JOB_FIGHTBEASTS;
        }
        g_Game->NextWeek();
        for (std::size_t i = 0; i < girls.size(); ++i) {
            auto& events = girls[i]->GetEvents();
            for (int k = 0; k < events.GetNumEvents(); ++k) {
                const auto text = events.GetMessage(k).GetMessage();
                punished[i % 2] += text.find("have its way with her") != std::string::npos;
                rescued[i % 2] += text.find("cage the beast") != std::string::npos;
            }
        }
    }
    CHECK(punished[0] > 0);
    CHECK(punished[1] == 0);
    CHECK(rescued[1] == 0);
    for (int i = 1; i < 6; i += 2) CHECK(girls[i]->m_Gladiator.Wins + girls[i]->m_Gladiator.Losses == 0);
}

TEST_CASE("Catacombs: a daughter has no fun with what she caught") {
    test_game::sHeadlessGame game;
    g_Dice.seed(9);
    auto& brothel = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::BROTHEL});
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 6; ++i) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(i % 2 ? "Daughter" : "Explorer", "", std::to_string(i));
        if (i % 2) girl->raw_traits().add_inherent_trait(traits::YOUR_DAUGHTER);
        girl->lose_trait(traits::VIRGIN);
        brothel.add_girl(girl);
        girls.push_back(girl);
    }
    int fun[2] = {}, catches[2] = {};
    for (int week = 0; week < 8; ++week) {
        for (auto& girl : girls) {
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_MANA, STAT_CONSTITUTION, STAT_AGILITY, STAT_STRENGTH,
                               STAT_OBEDIENCE, STAT_SPIRIT, STAT_CONFIDENCE, STAT_LIBIDO, STAT_LUST}) {
                girl->set_stat(stat, 100);
            }
            for (SKILLS skill : {SKILL_COMBAT, SKILL_MAGIC}) girl->set_skill_direct(skill, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->m_DayJob = girl->m_NightJob = JOB_EXPLORECATACOMBS;
        }
        g_Game->NextWeek();
        for (std::size_t i = 0; i < girls.size(); ++i) {
            auto& events = girls[i]->GetEvents();
            for (int k = 0; k < events.GetNumEvents(); ++k) {
                const auto text = events.GetMessage(k).GetMessage();
                fun[i % 2] += text.find("had a little fun with the") != std::string::npos;
                catches[i % 2] += text.find("monster") != std::string::npos;
            }
        }
    }
    CAPTURE(catches[0]);
    CAPTURE(catches[1]);
    CHECK(fun[0] > 0);
    CHECK(fun[1] == 0);
    CHECK(catches[1] > 0);
}

namespace {
    sInventoryItem gear(sInventoryItem::Type type, const std::string& name, int cost, std::vector<sEffect> effects) {
        sInventoryItem item{};
        item.m_Name = name;
        item.m_Type = type;
        item.m_Cost = cost;
        item.m_Effects = std::move(effects);
        return item;
    }

    sEffect effect(sEffect::What what, int id, int amount, const std::string& trait = "") {
        sEffect made{};
        made.m_Affects = what;
        made.m_EffectID = id;
        made.m_Amount = amount;
        made.m_Trait = trait;
        return made;
    }

    sInventoryItem weapon(const std::string& name, int cost, SKILLS skill, int amount) {
        return gear(sInventoryItem::Weapon, name, cost, {effect(sEffect::Skill, skill, amount)});
    }

    std::unique_ptr<sGirl> fighter(int combat, int magic) {
        auto girl = std::make_unique<sGirl>(false);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS}) girl->set_stat(stat, 100);
        for (STATS stat : {STAT_MANA, STAT_CONSTITUTION, STAT_AGILITY, STAT_STRENGTH}) girl->set_stat(stat, 50);
        girl->set_skill_direct(SKILL_COMBAT, combat);
        girl->set_skill_direct(SKILL_MAGIC, magic);
        return girl;
    }

    /// The names of all she wears, in the order of the alphabet.
    std::vector<std::string> worn_gear(const sGirl& girl) {
        std::vector<std::string> names;
        for (const auto& [item, entry] : girl.inventory().all_items()) {
            names.insert(names.end(), entry.equipped, item->m_Name);
        }
        std::sort(names.begin(), names.end());
        return names;
    }
}

TEST_CASE("Weapons: a girl with three or more goes to a fight with the best two") {
    test_game::sHeadlessGame game;
    // the inventory is sorted by where the items lie in memory, so every order has to come out the same
    std::vector<sInventoryItem> swords = {
        weapon("A good sword", 1000, SKILL_COMBAT, 15), weapon("B sword", 500, SKILL_COMBAT, 10),
        weapon("C knife", 100, SKILL_COMBAT, 2), weapon("D club", 50, SKILL_COMBAT, 1)};
    do {
        auto girl = fighter(50, 10);
        for (const auto& sword : swords) girl->add_item(&sword, 1);
        cGirls::EquipCombat(*girl);
        CHECK(worn_gear(*girl) == std::vector<std::string>{"A good sword", "B sword"});
        cGirls::EquipCombat(*girl);    // what she wears already does not count twice
        CHECK(worn_gear(*girl) == std::vector<std::string>{"A good sword", "B sword"});
    } while (std::next_permutation(swords.begin(), swords.end(),
                                   [](const auto& a, const auto& b) { return a.m_Name < b.m_Name; }));
}

TEST_CASE("Weapons: a mage takes her staff along, though her swords are dearer") {
    test_game::sHeadlessGame game;
    const std::vector<sInventoryItem> weapons = {weapon("Sabre", 2000, SKILL_COMBAT, 15),
                                                 weapon("Staff", 800, SKILL_MAGIC, 15),
                                                 weapon("Gladius", 1500, SKILL_COMBAT, 15)};
    auto girl = fighter(20, 70);
    for (const auto& item : weapons) girl->add_item(&item, 1);
    cGirls::EquipCombat(*girl);
    const auto worn = worn_gear(*girl);
    CHECK(std::find(worn.begin(), worn.end(), "Staff") != worn.end());
    CHECK(Combatant(*girl).get_focus_multiplier() > 1.8);
}

TEST_CASE("Weapons: she can hold two of the same, and puts both away after the fight") {
    test_game::sHeadlessGame game;
    const std::vector<sInventoryItem> weapons = {weapon("Knife", 100, SKILL_COMBAT, 2),
                                                 weapon("Sword", 1000, SKILL_COMBAT, 15)};
    auto girl = fighter(50, 10);
    girl->add_item(&weapons[0], 3);
    girl->add_item(&weapons[1], 2);
    cGirls::EquipCombat(*girl);
    CHECK(worn_gear(*girl) == std::vector<std::string>{"Sword", "Sword"});
    CHECK(girl->combat() == 80);
    cGirls::EquipCombat(*girl);
    CHECK(girl->combat() == 80);
    cGirls::UnequipCombat(*girl);
    CHECK(worn_gear(*girl).empty());
    CHECK(girl->combat() == 50);
}

TEST_CASE("Armor: a mage takes the robe, a warrior the mail, whatever they cost") {
    test_game::sHeadlessGame game;
    for (int dearer : {0, 1}) {
        const std::vector<sInventoryItem> armors = {
            gear(sInventoryItem::Armor, "Mail", dearer == 0 ? 2000 : 500,
                 {effect(sEffect::Skill, SKILL_COMBAT, 15), effect(sEffect::Stat, STAT_CONSTITUTION, 10),
                  effect(sEffect::Skill, SKILL_MAGIC, -40)}),
            gear(sInventoryItem::Armor, "Robe", dearer == 1 ? 2000 : 500,
                 {effect(sEffect::Skill, SKILL_MAGIC, 20), effect(sEffect::Skill, SKILL_COMBAT, -20)})};
        auto warrior = fighter(70, 10), mage = fighter(20, 70);
        for (auto* girl : {warrior.get(), mage.get()}) {
            for (const auto& armor : armors) girl->add_item(&armor, 1);
            cGirls::EquipCombat(*girl);
        }
        CHECK(worn_gear(*warrior) == std::vector<std::string>{"Mail"});
        CHECK(worn_gear(*mage) == std::vector<std::string>{"Robe"});
    }
}

TEST_CASE("Armor: helmet, boots and shield are chosen for what they do too, the traits they give among it") {
    test_game::sHeadlessGame game;
    const std::vector<sInventoryItem> items = {
        gear(sInventoryItem::Helmet, "Gilded helmet", 5000, {effect(sEffect::Stat, STAT_CHARISMA, 20)}),
        gear(sInventoryItem::Helmet, "Iron helmet", 100, {effect(sEffect::Trait, 0, 1, traits::TOUGH)}),
        gear(sInventoryItem::Combatshoes, "Heavy boots", 5000, {effect(sEffect::Stat, STAT_AGILITY, -30)}),
        gear(sInventoryItem::Combatshoes, "Light boots", 100, {effect(sEffect::Stat, STAT_AGILITY, 10)}),
        gear(sInventoryItem::Shield, "Fine shield", 5000, {effect(sEffect::Stat, STAT_BEAUTY, 20)}),
        gear(sInventoryItem::Shield, "Good shield", 100, {effect(sEffect::Stat, STAT_CONSTITUTION, 20)}),
        gear(sInventoryItem::Hat, "Hat", 10, {}), gear(sInventoryItem::Shoes, "Shoes", 10, {})};
    auto girl = fighter(60, 10);
    for (const auto& item : items) girl->add_item(&item, 1);
    for (std::size_t i : {6, 7}) girl->equip(&items[i], false);
    REQUIRE(worn_gear(*girl) == std::vector<std::string>{"Hat", "Shoes"});

    const std::vector<std::string> best = {"Good shield", "Iron helmet", "Light boots"};
    for (int fight = 0; fight < 2; ++fight) {
        cGirls::EquipCombat(*girl);
        CHECK(worn_gear(*girl) == best);
        CHECK(girl->has_active_trait(traits::TOUGH));
        CHECK(girl->agility() == 60);
        CHECK(girl->constitution() == 70);
    }
    // weighing the helmet does not leave her with its trait
    cGirls::UnequipCombat(*girl);
    CHECK_FALSE(girl->has_active_trait(traits::TOUGH));
    CHECK(worn_gear(*girl) == std::vector<std::string>{"Hat", "Shoes"});
    CHECK(girl->agility() == 50);
}

TEST_CASE("Armor: she wears the only one she has, unless it would kill her") {
    test_game::sHeadlessGame game;
    const std::vector<sInventoryItem> items = {
        gear(sInventoryItem::Armor, "Clumsy armor", 100, {effect(sEffect::Stat, STAT_AGILITY, -30)}),
        gear(sInventoryItem::Armor, "Cursed armor", 3000,
             {effect(sEffect::Skill, SKILL_COMBAT, 100), effect(sEffect::Stat, STAT_HEALTH, -40)})};
    auto girl = fighter(50, 10);
    girl->add_item(&items[0], 1);
    cGirls::EquipCombat(*girl);
    CHECK(worn_gear(*girl) == std::vector<std::string>{"Clumsy armor"});
    girl->add_item(&items[1], 1);
    cGirls::EquipCombat(*girl);
    CHECK(worn_gear(*girl) == std::vector<std::string>{"Cursed armor"});
    cGirls::UnequipCombat(*girl);
    girl->set_stat(STAT_HEALTH, 35);
    cGirls::EquipCombat(*girl);
    CHECK(worn_gear(*girl) == std::vector<std::string>{"Clumsy armor"});
    CHECK_FALSE(girl->is_dead());
}
