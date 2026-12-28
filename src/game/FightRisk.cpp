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

#include "FightRisk.h"
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "cGirlGangFight.h"
#include "cInventory.h"
#include "Inventory.h"
#include "cRng.h"
#include "IGame.h"
#include "character/sGirl.h"
#include "combat/combat.h"
#include "combat/combatant.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    constexpr int OPPONENTS = 40;

    /// The skills that decide a fight.
    struct sFighter {
        int Health, Mana, Tiredness, Constitution, Combat, Magic, Agility, Strength;

        std::unique_ptr<Combatant> enter() const {
            return std::make_unique<Combatant>("Opponent", Health, Mana, Tiredness, Constitution, Combat, Magic, Agility,
                                               Strength);
        }
    };

    /// The estimates of this game, and the girls whom its arena sends against yours.
    struct sMemory {
        const IGame* Game = nullptr;
        std::vector<sFighter> Opponents;
        std::map<std::vector<long long>, fight_risk::sRisk> Known;
    };

    sMemory& memory() {
        static sMemory known;
        if (known.Game != g_Game.get() || known.Known.size() > 500) {
            known = sMemory{};
            known.Game = g_Game.get();
        }
        return known;
    }

    const std::vector<sFighter>& arena_girls() {
        auto& opponents = memory().Opponents;
        while (opponents.size() < OPPONENTS) {
            const auto girl = g_Game->CreateRandomGirl(SpawnReason::ARENA);
            opponents.push_back({girl->health(), girl->mana(), girl->tiredness(), girl->constitution(), girl->combat(),
                                 girl->magic(), girl->agility(), girl->strength()});
        }
        return opponents;
    }

    /// Everything about her that changes the outcome.
    std::vector<long long> state_of(const sGirl& girl, JOBS job) {
        std::vector<long long> state = {static_cast<long long>(girl.GetID()), job, girl.health(), girl.mana(),
                                        girl.tiredness(), girl.constitution(), girl.combat(), girl.magic(),
                                        girl.agility(), girl.strength(),
                                        girl.get_trait_modifier(traits::modifiers::COMBAT_HURT_PHYSICAL),
                                        girl.get_trait_modifier(traits::modifiers::COMBAT_HURT_MAGICAL)};
        for (const auto& [item, entry] : girl.inventory().all_items()) {
            state.push_back(static_cast<long long>(std::hash<std::string>{}(item->m_Name)));    // weapons, staffs and
            state.push_back(entry.count);                                                       // salves
        }
        return state;
    }
}

namespace fight_risk {
    std::unique_ptr<Combatant> random_beast() {
        return std::make_unique<Combatant>("Beast", 100, 0, 0, g_Dice.in_range(40, 80), g_Dice.in_range(40, 80), 0,
                                           g_Dice.in_range(40, 80), g_Dice.in_range(40, 80));
    }

    bool deadly(JOBS job) {
        return job == JOB_FIGHTARENAGIRLS || job == JOB_FIGHTBEASTS;
    }

    sRisk estimate(sGirl& girl, JOBS job) {
        const auto state = state_of(girl, job);
        const auto known = memory().Known.find(state);
        if (known != memory().Known.end()) return known->second;

        const cRng dice = g_Dice;    // the game goes on with the dice it had
        g_Dice.seed(1);
        const bool beasts = job == JOB_FIGHTBEASTS;
        int won = 0, beaten = 0;
        for (int i = 0; i < FIGHTS; ++i) {
            Combat combat(beasts ? ECombatObjective::KILL : ECombatObjective::CAPTURE, ECombatObjective::KILL);
            combat.add_combatant(ECombatSide::ATTACKER, girl);
            combat.add_combatant(ECombatSide::DEFENDER, beasts ? random_beast() : arena_girls()[i % OPPONENTS].enter());
            if (combat.rehearse(beasts ? BEAST_FIGHT_ROUNDS : GIRL_FIGHT_ROUNDS) == ECombatResult::VICTORY) ++won;
            if (combat.get_attackers().members.front()->is_dead()) ++beaten;
        }
        g_Dice = dice;

        const sRisk risk{100.0 * won / FIGHTS, double(beaten) * (100 - Combatant::SURVIVAL_CHANCE) / FIGHTS};
        memory().Known.emplace(state, risk);
        return risk;
    }

    std::string percent_text(double percent) {
        if (percent < 1) return "under 1 %";
        return "about " + std::to_string(std::lround(percent)) + " %";
    }
}
