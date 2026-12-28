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

#include "weapon_choice.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include "action.h"
#include "combat.h"
#include "combatant.h"
#include "cInventory.h"
#include "Inventory.h"
#include "character/ICharacter.h"

namespace {
    using weapons_t = std::vector<const sInventoryItem*>;

    int with_effects(int value, const weapons_t& weapons, sEffect::What what, int id) {
        for (const auto* weapon : weapons) {
            for (const auto& effect : weapon->m_Effects) {
                if (effect.m_Affects == what && effect.m_EffectID == id) value += effect.m_Amount;
            }
        }
        return std::clamp(value, 0, 100);
    }

    /// What her blows and spells do to the other in one round on average, weighed as Combat::act picks between them.
    double average_turn(Combatant& one, Combatant& other) {
        const PhysicalAttack blow(nullptr);
        const MagicalAttack spell(nullptr);
        const double casts = 1 / (1 + std::exp(blow.score(one, other) - spell.score(one, other)));
        const auto by_blow = blow.calc_score(one, other), by_spell = spell.calc_score(one, other);
        double harm = 0;
        if (one.get_mana() >= by_spell.mana_cost) {
            harm += casts * by_spell.opp_damage * by_spell.chance;
            one.use_mana(static_cast<int>(casts * by_spell.mana_cost));
        }
        if (one.get_vitality() >= by_blow.vit_cost) harm += (1 - casts) * by_blow.opp_damage * by_blow.chance;
        one.use_vitality(static_cast<int>(casts * by_spell.vit_cost + (1 - casts) * by_blow.vit_cost));
        other.use_vitality(static_cast<int>(harm / 2));    // see Combatant::hurt
        return harm;
    }

    /// How an average fight of ten rounds goes: the part of the opponent's health that she takes, less what she loses.
    double average_fight(Combatant she, Combatant opponent) {
        constexpr int ROUNDS = 10;
        Party hers(ECombatSide::ATTACKER, ECombatObjective::KILL), theirs(ECombatSide::DEFENDER, ECombatObjective::KILL);
        she.setup_parties(&hers, &theirs);
        opponent.setup_parties(&theirs, &hers);
        double taken = 0, lost = 0;
        for (int round = 0; round < ROUNDS; ++round) {
            taken += average_turn(she, opponent) / opponent.get_max_hp();
            lost += average_turn(opponent, she) / she.get_max_hp();
            she.end_round();
            opponent.end_round();
        }
        return taken - lost;
    }

    /// How well she fights with these weapons, against a warrior and a mage of middling skill.
    double strength_with(const ICharacter& her, const weapons_t& weapons) {
        auto stat = [&](STATS id) { return with_effects(her.get_stat(id), weapons, sEffect::Stat, id); };
        auto skill = [&](SKILLS id) { return with_effects(her.get_skill(id), weapons, sEffect::Skill, id); };
        Combatant she("", 100, stat(STAT_MANA), 0, stat(STAT_CONSTITUTION), skill(SKILL_COMBAT), skill(SKILL_MAGIC),
                      stat(STAT_AGILITY), stat(STAT_STRENGTH));
        for (const auto* weapon : weapons) she.wield(*weapon);
        return 2 * average_fight(she, Combatant("", 100, 40, 0, 60, 70, 10, 60, 60)) +
               average_fight(she, Combatant("", 100, 70, 0, 50, 20, 70, 60, 40));
    }
}

std::vector<const sInventoryItem*> best_weapons(const ICharacter& her) {
    weapons_t all;
    for (const auto& [item, entry] : her.inventory().all_items()) {
        if (item->m_Type != sInventoryItem::Weapon) continue;
        all.insert(all.end(), std::min(entry.count, 2), item);    // she can hold two of the same
    }
    // the order of the inventory is by chance
    std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->m_Name < b->m_Name; });

    weapons_t best;
    double best_strength = -std::numeric_limits<double>::infinity();
    auto consider = [&](const weapons_t& weapons) {
        const double strength = strength_with(her, weapons);
        if (strength > best_strength) {
            best_strength = strength;
            best = weapons;
        }
    };
    for (std::size_t i = 0; i < all.size(); ++i) {
        consider({all[i]});
        for (std::size_t k = i + 1; k < all.size(); ++k) consider({all[i], all[k]});
    }
    return best;
}
