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

// Stage 6c: the length of a war. At war a rival keeps its last gangs at home (the garrison), which defend the house
// together with its guard, and it hires only the gangs it can pay for a while.

#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cRival.h"
#include "cRng.h"
#include "cGangs.h"
#include "gang_missions.h"
#include "Takeover.h"
#include "Establishment.h"
#include "Districts.h"

extern cRng g_Dice;

using establishment::EClass;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    /// A gang that wins nearly every fight against one gang.
    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.m_Stats[STAT_HEALTH] = 100;
        gang.give_potions(10);
        return gang;
    }

    /// How often one storm of a strong gang takes the house of a dive with this many gangs, at war or not.
    int storms_won(int gangs, bool war, int tries) {
        int won = 0;
        for (int i = 0; i < tries; ++i) {
            test_game::sHeadlessGame game;
            cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, gangs, 0, 10);
            if (war) rivals().declare_war(rival);
            cMissionSabotage sabotage;
            sGang gang = strong_gang();
            // a sabotage can miss the rival; once the gang has fought, the storm is decided
            for (int attempt = 0; attempt < 10 && !gang.m_Combat; ++attempt) sabotage.run(gang);
            if (!rivals().rival_on("brothel_2")) ++won;
        }
        return won;
    }
}

TEST_CASE("stage 6c: at war a rival keeps its last gangs at home") {
    g_Dice.seed(601u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 5, 5, 10);
    // in peace all its gangs go out
    CHECK(takeover::garrison(rival) == 0);
    CHECK(takeover::field_gangs(rival) == 5);

    rivals().declare_war(rival);
    CHECK(takeover::garrison(rival) == takeover::GARRISON);
    CHECK(takeover::field_gangs(rival) == 5 - takeover::GARRISON);
    // the last gangs all stay
    rival.m_NumGangs = 2;
    CHECK(takeover::garrison(rival) == 2);
    CHECK(takeover::field_gangs(rival) == 0);
    rival.m_NumGangs = 0;
    CHECK(takeover::garrison(rival) == 0);

    rivals().make_peace();
    rival.m_NumGangs = 2;
    CHECK(takeover::garrison(rival) == 0);
    CHECK(takeover::field_gangs(rival) == 2);
}

TEST_CASE("stage 6c: the garrison goes on no mission, not even for revenge") {
    g_Dice.seed(602u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 3, 5, 10);
    rivals().declare_war(rival);
    rival.m_Stance = diplomacy::EStance::REVENGE;
    CHECK(cRivalManager::revenge_gangs(rival) == 0);
    rival.m_NumGangs = 5;
    CHECK(cRivalManager::revenge_gangs(rival) == std::min(diplomacy::WAR_REVENGE_GANGS, 2));

    // a week of the rival with only its garrison: nothing of the player's is taken, nobody attacks
    rival.m_NumGangs = 3;
    rival.m_Gold = 6000;    // too little for a fourth gang at war (see the budget below)
    districts::Counts player{5, 5, 5, 5, 5};
    for (int week = 0; week < 4; ++week) {
        rivals().Update(player);
        CHECK(districts::total(player) == 25);
        CHECK(rival.m_NumGangs == 3);
    }
}

TEST_CASE("stage 6c: a storm must beat the garrison and the guard together") {
    g_Dice.seed(603u);
    // against the guard alone a strong gang nearly always wins; against three gangs and the guard rarely
    const int guard_only = storms_won(0, false, 40);
    const int garrison = storms_won(3, true, 40);
    CHECK(guard_only >= 30);
    CHECK(garrison < guard_only / 2);

    SUBCASE("a failed storm costs the garrison only the gangs that died, and the house stays the rival's") {
        bool failed = false;
        // a storm may win at once: each try is on a new house
        for (int i = 0; i < 20 && !failed; ++i) {
            test_game::sHeadlessGame game;
            cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 3, 0, 10);
            rivals().declare_war(rival);
            cMissionSabotage sabotage;
            sGang gang = strong_gang();
            const int before = rival.m_NumGangs;
            if (!sabotage.run(gang) && gang.m_Combat) {
                failed = true;
                CHECK(rivals().rival_on("brothel_2") == &rival);
                CHECK(rival.m_NumGangs <= before);
                CHECK(rival.m_NumGangs >= 0);
                CHECK(rival.businesses() == 10);     // a storm takes no businesses
            }
        }
        CHECK(failed);
    }
    SUBCASE("while it has gangs in the streets, the sabotage fights there and does not storm") {
        test_game::sHeadlessGame game;
        cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 8, 0, 10);
        rivals().declare_war(rival);
        cMissionSabotage sabotage;
        sGang gang = strong_gang();
        sabotage.run(gang);
        CHECK(rivals().rival_on("brothel_2") == &rival);
        CHECK(rival.m_NumGangs >= 7);
    }
}

TEST_CASE("stage 6c: at war a rival hires only the gangs it can pay for a while") {
    g_Dice.seed(604u);
    test_game::sHeadlessGame game;
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 3, 5, 10);
    // in peace, as before: one wage is enough
    rival.m_Gold = cRival::GANG_WAGE;
    CHECK(rival.can_hire_gang());
    rival.m_Gold = cRival::GANG_WAGE - 1;
    CHECK_FALSE(rival.can_hire_gang());

    rivals().declare_war(rival);
    // a fourth gang: four war wages for WAR_BUDGET_WEEKS
    const int fourth = 4 * cRival::WAR_WAGE * cRival::WAR_BUDGET_WEEKS;
    rival.m_Gold = fourth;
    CHECK(rival.can_hire_gang());
    rival.m_Gold = fourth - 1;
    CHECK_FALSE(rival.can_hire_gang());
    // a gang of the garrison: a month of the wages is enough
    rival.m_NumGangs = 1;
    const int second = 2 * cRival::WAR_WAGE * cRival::TROUBLE_WEEKS;
    rival.m_Gold = second;
    CHECK(rival.can_hire_gang());
    rival.m_Gold = second - 1;
    CHECK_FALSE(rival.can_hire_gang());
}

namespace {
    /// The districts marked in `counts`, by key: "rose upper".
    std::string marked(const districts::Counts& counts) {
        std::string text;
        for (districts::EDistrict d : districts::ALL) {
            if (districts::at(counts, d) == 0) continue;
            if (!text.empty()) text += " ";
            text += districts::key(d);
        }
        return text;
    }
}

TEST_CASE("stage 6c: where a rival's enemies live") {
    g_Dice.seed(603u);
    test_game::sHeadlessGame game;
    // the player's brothels: the test brothel, on no lot (Rose Street), and one taken over on a lot in Upper Town
    auto& taken = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    taken.set_lot("brothel_5");
    const std::string players = marked([] {
        districts::Counts counts{};
        districts::at(counts, districts::EDistrict::ROSE_STREET) = 1;
        districts::at(counts, districts::EDistrict::UPPER_TOWN) = 1;
        return counts;
    }());
    cRival& rival = rivals().CreateRival(EClass::DIVE, "brothel_2", 6000, 5, 5, 10);

    SUBCASE("a neutral rival has no enemies") {
        CHECK(marked(rivals().enemy_districts(rival)).empty());
        rival.m_Attitude.change(-19, "test");
        CHECK(marked(rivals().enemy_districts(rival)).empty());
    }
    SUBCASE("a hostile rival: the districts of the player's brothels") {
        rival.m_Attitude.change(-20, "test");
        REQUIRE(rival.m_Attitude.tier() == factions::ETier::HOSTILE);
        CHECK(marked(rivals().enemy_districts(rival)) == players);
    }
    SUBCASE("at war, or out for revenge, whatever its attitude") {
        rivals().declare_war(rival);
        rival.m_Attitude.change(-rival.m_Attitude.points(), "test");
        CHECK(marked(rivals().enemy_districts(rival)) == players);
        rival.m_Relation = ERivalRelation::NEUTRAL;
        rival.m_Stance = diplomacy::EStance::REVENGE;
        CHECK(marked(rivals().enemy_districts(rival)) == players);
    }
    SUBCASE("the player's ally and the rival it fights with him: each other's home") {
        cRival& ally = rivals().CreateRival(EClass::DIVE, "brothel_4", 6000, 5, 5, 10);
        cRival& other = rivals().CreateRival(EClass::DIVE, "brothel_3", 6000, 5, 5, 10);
        ally.m_Relation = ERivalRelation::ALLIED;
        ally.m_AllyAgainst = rival.m_Name;
        CHECK(marked(rivals().enemy_districts(ally)) == districts::key(rival.home()));
        CHECK(marked(rivals().enemy_districts(rival)) == districts::key(ally.home()));
        // a third rival is out of it
        CHECK(marked(rivals().enemy_districts(other)).empty());
    }
}

TEST_CASE("stage 6c: a rival goes for its home first, then for the districts of its enemies") {
    using districts::EDistrict;
    g_Dice.seed(604u);
    test_game::sHeadlessGame game;
    const EDistrict home = EDistrict::LOWER_TOWN, enemy = EDistrict::ROSE_STREET, other = EDistrict::MARKET;
    for (EDistrict d : {home, enemy, other}) REQUIRE(districts::free_businesses(d) > 0);
    districts::Counts enemies{};
    districts::at(enemies, enemy) = 1;
    districts::at(enemies, home) = 1;   // its home does not count twice
    // the same weight for a business in each of these districts, so that only home and enemies tell them apart
    REQUIRE(districts::data(home).RivalWeight == districts::data(enemy).RivalWeight);
    REQUIRE(districts::data(other).RivalWeight == districts::data(enemy).RivalWeight);

    const int PICKS = 6000;
    districts::Counts with{}, without{};
    for (int i = 0; i < PICKS; ++i) {
        EDistrict district;
        REQUIRE(districts::pick_for_rival(home, enemies, district));
        ++districts::at(with, district);
        REQUIRE(districts::pick_for_rival(home, district));
        ++districts::at(without, district);
    }
    // picks per free business: home 3, enemy 2, the rest 1
    auto per_business = [](const districts::Counts& picks, EDistrict d) {
        return (double)districts::at(picks, d) / districts::free_businesses(d);
    };
    const double unit = per_business(with, other);
    CHECK(per_business(with, home) / unit == doctest::Approx(districts::HOME_WEIGHT).epsilon(0.15));
    CHECK(per_business(with, enemy) / unit == doctest::Approx(districts::ENEMY_WEIGHT).epsilon(0.15));
    // without enemies Rose Street is a district like the rest
    CHECK(per_business(without, enemy) / per_business(without, other) == doctest::Approx(1.0).epsilon(0.15));
}
