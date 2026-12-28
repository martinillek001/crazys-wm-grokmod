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

#include "gear_choice.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include "action.h"
#include "combat.h"
#include "combatant.h"
#include "cInventory.h"
#include "Inventory.h"
#include "character/ICharacter.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"

namespace {
    using gear_t = std::vector<const sInventoryItem*>;

    int with_effects(int value, const gear_t& gear, sEffect::What what, int id) {
        for (const auto* item : gear) {
            for (const auto& effect : item->m_Effects) {
                if (effect.m_Affects == what && effect.m_EffectID == id) value += effect.m_Amount;
            }
        }
        return std::clamp(value, 0, 100);
    }

    /// Her traits are those she has with this gear on, as in Inventory::add_to_equipment, until this goes away.
    class sTraitsOf {
    public:
        sTraitsOf(ICharacter& her, const gear_t& gear) : m_Her(her) {
            for (const auto* item : gear) {
                for (const auto& effect : item->m_Effects) {
                    if (effect.m_Affects != sEffect::Trait) continue;
                    m_Traits.push_back(her.raw_traits().add_dynamic_trait(effect.m_Trait.c_str(), effect.m_Amount == 0));
                }
            }
            if (!m_Traits.empty()) her.raw_traits().update();
        }

        ~sTraitsOf() {
            if (m_Traits.empty()) return;
            m_Traits.clear();
            m_Her.raw_traits().update();
        }

        sTraitsOf(const sTraitsOf&) = delete;
        sTraitsOf& operator=(const sTraitsOf&) = delete;

    private:
        ICharacter& m_Her;
        std::vector<traits::hDynamicTraitHandle> m_Traits;
    };

    /// What part of a blow and of a spell gets through to somebody with these traits, and how her own blows gain by hers.
    struct sTraitFactors {
        double ByBlow = 1, BySpell = 1, OwnBlows = 1;
    };

    /// What her blows and spells do to the other in one round on average, weighed as Combat::act picks between them.
    double average_turn(Combatant& one, const sTraitFactors& hers, Combatant& other, const sTraitFactors& others) {
        const PhysicalAttack blow(nullptr);
        const MagicalAttack spell(nullptr);
        const double casts = 1 / (1 + std::exp(blow.score(one, other) - spell.score(one, other)));
        const auto by_blow = blow.calc_score(one, other), by_spell = spell.calc_score(one, other);
        double harm = 0;
        if (one.get_mana() >= by_spell.mana_cost) {
            harm += casts * by_spell.opp_damage * by_spell.chance * others.BySpell;
            one.use_mana(static_cast<int>(casts * by_spell.mana_cost));
        }
        if (one.get_vitality() >= by_blow.vit_cost) {
            harm += (1 - casts) * by_blow.opp_damage * by_blow.chance * hers.OwnBlows * others.ByBlow;
        }
        one.use_vitality(static_cast<int>(casts * by_spell.vit_cost + (1 - casts) * by_blow.vit_cost));
        other.use_vitality(static_cast<int>(harm / 2));    // see Combatant::hurt
        return harm;
    }

    /// How an average fight of ten rounds goes: above 0 if she takes a greater part of the opponent's health than she loses.
    double average_fight(Combatant she, const sTraitFactors& her_traits, Combatant opponent) {
        constexpr int ROUNDS = 10;
        Party hers(ECombatSide::ATTACKER, ECombatObjective::KILL), theirs(ECombatSide::DEFENDER, ECombatObjective::KILL);
        she.setup_parties(&hers, &theirs);
        opponent.setup_parties(&theirs, &hers);
        double taken = 0, lost = 0;
        for (int round = 0; round < ROUNDS; ++round) {
            taken += average_turn(she, her_traits, opponent, {}) / opponent.get_max_hp();
            lost += average_turn(opponent, {}, she, her_traits) / she.get_max_hp();
            she.end_round();
            opponent.end_round();
        }
        return std::log((taken + 0.01) / (lost + 0.01));
    }

    /// How well she fights with this gear, against a warrior and a mage of middling skill.
    double strength_with(ICharacter& her, const gear_t& gear) {
        const sTraitsOf traits(her, gear);
        auto stat = [&](STATS id) { return with_effects(her.get_stat(id), gear, sEffect::Stat, id); };
        auto skill = [&](SKILLS id) { return with_effects(her.get_skill(id), gear, sEffect::Skill, id); };
        const int health = stat(STAT_HEALTH);
        if (health <= 0) return -std::numeric_limits<double>::infinity();

        Combatant she("", health, stat(STAT_MANA), stat(STAT_TIREDNESS), stat(STAT_CONSTITUTION), skill(SKILL_COMBAT),
                      skill(SKILL_MAGIC), stat(STAT_AGILITY), stat(STAT_STRENGTH));
        for (const auto* item : gear) {
            if (item->m_Type == sInventoryItem::Weapon) she.wield(*item);
        }
        sTraitFactors factors;
        factors.ByBlow = std::pow(0.95, her.get_trait_modifier(traits::modifiers::COMBAT_HURT_PHYSICAL));
        factors.BySpell = std::pow(0.95, her.get_trait_modifier(traits::modifiers::COMBAT_HURT_MAGICAL));
        factors.OwnBlows = 1 + (5 + her.get_trait_modifier(traits::modifiers::COMBAT_MELEE_CRIT)) / 100.0;
        return 2 * average_fight(she, factors, Combatant("", 100, 40, 0, 60, 70, 10, 60, 60)) +
               average_fight(she, factors, Combatant("", 100, 70, 0, 50, 20, 70, 60, 40));
    }

    /// Everything of this type she could put on: one item, or two of her weapons. She does not go without if she has some,
    /// for the crowd of the arena pays for armor and measured fights are no better without. But nothing may kill her.
    std::vector<gear_t> choices(const ICharacter& her, sInventoryItem::Type type) {
        gear_t all;
        const bool weapons = type == sInventoryItem::Weapon;
        for (const auto& [item, entry] : her.inventory().all_items()) {
            if (item->m_Type != type) continue;
            if (her.health() > 0 && with_effects(her.health(), {item}, sEffect::Stat, STAT_HEALTH) == 0) continue;
            all.insert(all.end(), weapons ? std::min(entry.count, 2) : 1, item);    // she can hold two of the same
        }
        // the order of the inventory is by chance
        std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->m_Name < b->m_Name; });
        std::vector<gear_t> found;
        for (std::size_t i = 0; i < all.size(); ++i) {
            found.push_back({all[i]});
            for (std::size_t k = i + 1; weapons && k < all.size(); ++k) found.push_back({all[i], all[k]});
        }
        if (found.empty()) found.emplace_back();
        return found;
    }
}

std::vector<const sInventoryItem*> best_gear(ICharacter& her) {
    // the armor comes first: whether she fights as a warrior or as a mage hangs on it
    const auto armors = choices(her, sInventoryItem::Armor);
    std::vector<std::vector<gear_t>> others;
    for (auto type : {sInventoryItem::Weapon, sInventoryItem::Helmet, sInventoryItem::Combatshoes, sInventoryItem::Shield}) {
        others.push_back(choices(her, type));
    }

    gear_t best;
    double best_strength = -std::numeric_limits<double>::infinity();
    for (const auto& armor : armors) {
        std::vector<gear_t> worn;    // of each of the others
        for (const auto& options : others) worn.push_back(options.front());
        auto all_of_it = [&] {
            gear_t gear = armor;
            for (const auto& part : worn) gear.insert(gear.end(), part.begin(), part.end());
            return gear;
        };
        double strength = strength_with(her, all_of_it());
        for (bool better = true; better;) {    // until no single change makes her stronger
            better = false;
            for (std::size_t i = 0; i < others.size(); ++i) {
                for (const auto& option : others[i]) {
                    const auto before = worn[i];
                    if (option == before) continue;
                    worn[i] = option;
                    const double now = strength_with(her, all_of_it());
                    if (now > strength + 1e-9) {
                        strength = now;
                        better = true;
                    } else {
                        worn[i] = before;
                    }
                }
            }
        }
        if (strength > best_strength || best.empty()) {
            best_strength = strength;
            best = all_of_it();
        }
    }
    return best;
}
