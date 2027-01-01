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

#include "HeroPlay.h"
#include <algorithm>
#include "cRng.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Theatre.h"
#include "buildings/cBuildingManager.h"
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"

namespace heroplay {
namespace {
    bool fought_enough(const sGirl& girl) { return gladiators::experience(girl) >= STAGE_FROM; }
}

std::optional<sHero> hero() {
    const auto& league = g_Game->league();
    const auto& legends = league.hall_of_fame();
    // they are in the order in which they won
    const auto last = std::find_if(legends.rbegin(), legends.rend(), [](const auto& entry) { return entry.Kind == league::sLegend::CHAMPION || entry.Kind == league::sLegend::RACE_CHAMPION; });
    if (last == legends.rend()) return {};
    sHero result;
    if (const auto* fighter = league.transfers().find(last->Id)) {
        result.Name = fighter->Name;
        if (league.owner(*fighter) == league::EOwner::PLAYER) {
            if (const auto* girl = league.girl(*fighter)) result.Girl = girl->GetID();
        }
    } else {
        result.Name = last->Name.substr(0, last->Name.find(','));      // she has left the arena
    }
    return result;
}

theatre::sPlay play(const sHero& hero, cRng& rng) {
    auto result = theatre::generate_play(theatre::EGenre::FARCE, rng);
    static const char* const before[] = {"The Triumph of ", "The Ballad of ", "The Crown of "};
    static const char* const after[] = {", Queen of the Arena", " Against All", " Never Falls"};
    const int title = rng.random(6);
    result.Title = title < 3 ? before[title] + hero.Name : hero.Name + after[title - 3];
    result.About = hero.Name;
    result.AboutGirl = hero.Girl;
    return result;
}

sGirl* girl_of(const theatre::sPlay& play) {
    if (play.AboutGirl == 0) return nullptr;
    for (const auto& building : g_Game->buildings().buildings()) {
        auto* girl = building->girls().get_first_girl([&](const sGirl& one) { return one.GetID() == play.AboutGirl; });
        if (girl && !girl->is_dead()) return girl;
    }
    return nullptr;
}

bool played(const sGirl& girl) {
    const auto& all = g_Game->buildings().buildings();
    return std::any_of(all.begin(), all.end(), [&](const auto& building) {
        const auto* theatre = dynamic_cast<const sTheatre*>(building.get());
        const auto* play = theatre ? theatre->playing() : nullptr;
        return play && play->heroic() && play->AboutGirl == girl.GetID();
    });
}

double lights(const sGirl& girl) {
    const auto style = gladiators::style(girl);
    return (style == gladiators::ILLUSION || style == gladiators::ICE) && fought_enough(girl) ? 1 + LIGHTS : 1.0;
}

bool conjures(const sGirl& girl) { return gladiators::style(girl) == gladiators::ILLUSION && fought_enough(girl); }
}
