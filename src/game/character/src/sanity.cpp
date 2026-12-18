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

#include "sanity.h"
#include "ICharacter.h"
#include "sGirl.h"
#include "cRng.h"
#include "traits/ids.h"

extern cRng g_Dice;

int sanity::performance_penalty(const ICharacter& character) {
    int below = UNSTABLE - character.sanity();
    return below > 0 ? below / 2 : 0;
}

int sanity::breakdown_chance(const ICharacter& character) {
    int s = character.sanity();
    if(s > BREAKDOWN) return 0;
    return 5 + (BREAKDOWN - s) / 2;
}

void sanity::handle_weekly(sGirl& girl) {
    if(girl.is_dead()) return;

    // slow drift: happiness heals, misery wears her down
    if(girl.happiness() >= 70 && girl.health() >= 50 && girl.sanity() < 50) {
        girl.sanity(1);
    } else if(girl.happiness() < 20) {
        girl.sanity(-1);
    }

    int chance = breakdown_chance(girl);
    if(chance <= 0 || !g_Dice.percent(chance)) return;

    // a cruel mind lashes out, a gentle one breaks down
    const char* trait = girl.morality() < 0 ? traits::AGGRESSIVE : traits::NERVOUS;
    if(girl.has_active_trait(trait)) {
        girl.happiness(-5);
        return;
    }
    girl.add_temporary_trait(trait, 3 + g_Dice % 4);
    girl.happiness(-10);
    if(girl.morality() < 0) {
        girl.AddMessage("${name} had a breakdown. Something in her snapped, and she is lashing out at everyone around "
                        "her. (She is Aggressive for a few weeks. Therapy at the centre or a happier life would help her "
                        "Sanity.)", EImageBaseType::PROFILE, EEventType::EVENT_WARNING);
    } else {
        girl.AddMessage("${name} had a breakdown. She cries for hours and jumps at every sound. (She is Nervous for a "
                        "few weeks. Therapy at the centre or a happier life would help her Sanity.)",
                        EImageBaseType::PROFILE, EEventType::EVENT_WARNING);
    }
}
