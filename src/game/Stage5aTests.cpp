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

// Stage 5a of the rebuild: the rival's stance of the week. A rival reacts to what the player does to it: it grows
// while he leaves it alone, takes revenge when he hits it (a gang a week comes for him, two at war, where he hit it),
// and pulls back once his blows have cost it its gangs. The character sets the thresholds.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Districts.h"
#include "RivalDiplomacy.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "scripting.h"

extern cRng g_Dice;

using districts::Counts;
using districts::EDistrict;
using diplomacy::ECharacter;
using diplomacy::EStance;
using factions::ETier;

namespace {
    cGangManager& gangs() { return g_Game->gang_manager(); }
    cRivalManager& rivals() { return g_Game->rivals(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(Counts{});
    }

    cRival& rival_of(ECharacter character, int gangs_count = 4, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(establishment::EClass::DIVE, lot, 20000, gangs_count, 10, 0);
        rival.m_Character = character;
        return rival;
    }

    void rivals_week() {
        rivals().Update(gangs().businesses());
    }

    /// How many of this week's messages of the rivals contain the text.
    int messages_with(const std::string& text) {
        int count = 0;
        const auto& events = rivals().GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) ++count;
        }
        return count;
    }

    diplomacy::sStanceInput input(ECharacter character, ETier attitude, int since_hit) {
        diplomacy::sStanceInput in;
        in.Character = character;
        in.Attitude = attitude;
        in.WeeksSinceHit = since_hit;
        in.Gangs = 4;
        return in;
    }
}

TEST_CASE("rival stance: the player's blows, the rival's gangs and its character decide it") {
    using diplomacy::stance;
    // left alone, every rival grows
    for (ECharacter character : diplomacy::ALL_CHARACTERS) {
        CHECK(stance(input(character, ETier::ENEMY, -1)) == EStance::EXPANSION);
    }
    // a blow of the last weeks calls for revenge, unless the player's gifts made the rival favourable; a cautious one
    // fights back only at war
    CHECK(stance(input(ECharacter::PREDATORY, ETier::HOSTILE, 1)) == EStance::REVENGE);
    CHECK(stance(input(ECharacter::PREDATORY, ETier::NEUTRAL, 1)) == EStance::REVENGE);
    CHECK(stance(input(ECharacter::PREDATORY, ETier::FAVOURABLE, 1)) == EStance::EXPANSION);
    CHECK(stance(input(ECharacter::VENGEFUL, ETier::NEUTRAL, 1)) == EStance::REVENGE);
    CHECK(stance(input(ECharacter::VENGEFUL, ETier::FAVOURABLE, 1)) == EStance::EXPANSION);
    CHECK(stance(input(ECharacter::CAUTIOUS, ETier::ENEMY, 1)) == EStance::EXPANSION);
    // it remembers the blow 4 weeks, a vengeful rival 8
    CHECK(stance(input(ECharacter::PREDATORY, ETier::HOSTILE, 4)) == EStance::REVENGE);
    CHECK(stance(input(ECharacter::PREDATORY, ETier::HOSTILE, 5)) == EStance::EXPANSION);
    CHECK(stance(input(ECharacter::VENGEFUL, ETier::HOSTILE, 8)) == EStance::REVENGE);
    CHECK(stance(input(ECharacter::VENGEFUL, ETier::HOSTILE, 9)) == EStance::EXPANSION);
    // at war always revenge, under a deal never
    for (ECharacter character : diplomacy::ALL_CHARACTERS) {
        auto war = input(character, ETier::NEUTRAL, -1);
        war.AtWar = true;
        CHECK(stance(war) == EStance::REVENGE);
        auto peace = input(character, ETier::ENEMY, 0);
        peace.AtPeace = true;
        CHECK(stance(peace) == EStance::EXPANSION);
    }
    // once the blows have cost it its gangs, it pulls back: a cautious rival at two thirds, a vengeful one at half,
    // a predatory one at a third
    auto losing = [](ECharacter character, int gangs, int before) {
        auto in = input(character, ETier::ENEMY, 0);
        in.AtWar = true;
        in.Gangs = gangs;
        in.GangsBefore = before;
        return stance(in);
    };
    CHECK(losing(ECharacter::CAUTIOUS, 4, 6) == EStance::RETREAT);
    CHECK(losing(ECharacter::CAUTIOUS, 5, 6) == EStance::REVENGE);
    CHECK(losing(ECharacter::VENGEFUL, 3, 6) == EStance::RETREAT);
    CHECK(losing(ECharacter::VENGEFUL, 4, 6) == EStance::REVENGE);
    CHECK(losing(ECharacter::PREDATORY, 2, 6) == EStance::REVENGE);
    CHECK(losing(ECharacter::PREDATORY, 1, 6) == EStance::RETREAT);
    // and so does a rival in trouble
    auto trouble = input(ECharacter::PREDATORY, ETier::ENEMY, 0);
    trouble.InTrouble = true;
    CHECK(stance(trouble) == EStance::RETREAT);
}

TEST_CASE("rival stance: in revenge a gang a week comes for the player, where he hit it, even in his first weeks") {
    g_Dice.seed(51u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::VENGEFUL);
    // the player holds businesses in Rose Street and in the Market, and has no gang on guard
    Counts held{};
    districts::at(held, EDistrict::ROSE_STREET) = 10;
    districts::at(held, EDistrict::MARKET) = 10;
    gangs().set_businesses(held);
    // the first weeks protect the player from the rivals, but not from a rival he hits himself
    REQUIRE(rivals().player_safe());

    rivals_week();
    CHECK(rival.m_Stance == EStance::EXPANSION);
    CHECK(cRivalManager::revenge_gangs(rival) == 0);
    CHECK(messages_with("wants revenge") == 0);

    const int gangs_before = rival.m_NumGangs;
    REQUIRE(gangs_before > 0);
    rivals().player_took(rival, EDistrict::MARKET);
    CHECK(rival.m_HitReason == "your extortion in the Market");
    CHECK(rival.m_GangsBeforeHits == gangs_before);
    rivals_week();
    CHECK(rival.m_Stance == EStance::REVENGE);
    CHECK(cRivalManager::revenge_gangs(rival) == 1);
    CHECK(cRivalManager::revenge_reason(rival) == "your extortion in the Market");
    CHECK(messages_with("wants revenge for your extortion in the Market: a gang will come for you each week") == 1);

    // each week of the revenge exactly one gang comes; when it takes a business, it takes one in the Market
    int attacks = 0, in_market = 0, taken = 0;
    for (int week = 0; week < 6; ++week) {
        const Counts before = gangs().businesses();
        rival.m_NumGangs = std::max(rival.m_NumGangs, 4);     // a lost theft must not make it pull back here
        rivals_week();
        REQUIRE(rival.m_Stance == EStance::REVENGE);
        attacks += messages_with(rival.m_Name + " wants revenge for your extortion in the Market. ");
        const Counts after = gangs().businesses();
        if (districts::total(after) < districts::total(before)) ++taken;
        if (districts::at(after, EDistrict::MARKET) < districts::at(before, EDistrict::MARKET) &&
            districts::at(after, EDistrict::ROSE_STREET) == districts::at(before, EDistrict::ROSE_STREET)) ++in_market;
        CHECK(messages_with("territories you control in Rose Street") == 0);
    }
    CHECK(attacks == 6);
    CHECK(taken > 0);
    CHECK(in_market > 0);

    // at war two gangs come
    rivals().declare_war(rival);
    rivals_week();
    CHECK(rival.m_Stance == EStance::REVENGE);
    CHECK(cRivalManager::revenge_gangs(rival) == std::min(2, rival.m_NumGangs));
    CHECK(cRivalManager::revenge_reason(rival) == "the war");
}

TEST_CASE("rival stance: left alone, the rival lets the matter rest; a cautious one does not take revenge at all") {
    g_Dice.seed(52u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::VENGEFUL);
    cRival& careful = rival_of(ECharacter::CAUTIOUS, 4, "brothel_3");
    rivals().player_sabotaged(rival, true);
    for (int i = 0; i < 4; ++i) rivals().player_sabotaged(careful, true);
    REQUIRE(static_cast<int>(careful.m_Attitude.tier()) <= static_cast<int>(ETier::HOSTILE));
    rivals_week();
    CHECK(rival.m_Stance == EStance::REVENGE);
    CHECK(cRivalManager::revenge_reason(rival) == "your sabotage in Rose Street");
    CHECK(careful.m_Stance == EStance::EXPANSION);

    // nine weeks later the vengeful rival has forgotten (it remembers 8)
    rival.m_LastHitWeek -= diplomacy::GRUDGE_WEEKS + 1;
    rivals_week();
    CHECK(rival.m_Stance == EStance::EXPANSION);
    CHECK(messages_with(rival.m_Name + " lets the matter rest") == 1);
}

TEST_CASE("rival stance: once the player's blows have cost it its gangs, the rival pulls back and attacks nobody") {
    g_Dice.seed(53u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::VENGEFUL, 6);
    cRival& other = rival_of(ECharacter::PREDATORY, 4, "brothel_3");
    Counts held{};
    districts::at(held, EDistrict::ROSE_STREET) = 10;
    gangs().set_businesses(held);
    districts::at(other.m_Businesses, EDistrict::MARKET) = 10;
    rivals().player_sabotaged(rival, true);
    rival.m_NumGangs = 3;           // the player's gangs beat half of them
    rivals_week();
    CHECK(rival.m_Stance == EStance::RETREAT);
    CHECK(messages_with(rival.m_Name + " has lost too many men and pulls the rest back") == 1);
    // in retreat its gangs guard and steal a little: nobody is attacked
    for (int week = 0; week < 8; ++week) {
        const int other_businesses = other.businesses();
        rival.m_Gold = 20000;
        rival.m_NumGangs = 3;
        rivals_week();
        REQUIRE(rival.m_Stance == EStance::RETREAT);
        CHECK(messages_with(rival.m_Name + " attacked") == 0);
        CHECK(messages_with("The " + rival.m_Name + " launched") == 0);
        CHECK(other.businesses() >= other_businesses);
    }
    CHECK(districts::total(gangs().businesses()) == 10);
    // with its men back (more than half of the six) it goes after business again
    rival.m_NumGangs = 4;
    rivals_week();
    CHECK(rival.m_Stance != EStance::RETREAT);
}

TEST_CASE("rival stance: saved and loaded; an older save starts in expansion") {
    g_Dice.seed(54u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::VENGEFUL);
    rivals().player_took(rival, EDistrict::MARKET);
    rivals_week();
    REQUIRE(rival.m_Stance == EStance::REVENGE);
    rival_of(ECharacter::CAUTIOUS, 4, "brothel_3");

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    cRivalManager loaded;
    REQUIRE(loaded.LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    REQUIRE(loaded.GetNumRivals() == 2);
    const cRival& a = *loaded.GetRival(0);
    CHECK(a.m_Stance == EStance::REVENGE);
    CHECK(a.m_LastHitWeek == rival.m_LastHitWeek);
    CHECK(a.m_HitDistrict == static_cast<int>(EDistrict::MARKET));
    CHECK(a.m_HitReason == "your extortion in the Market");
    CHECK(a.m_GangsBeforeHits == 4);
    const cRival& b = *loaded.GetRival(1);
    CHECK(b.m_Stance == EStance::EXPANSION);
    CHECK(b.m_LastHitWeek == -1);
    CHECK(b.m_HitDistrict == -1);
    CHECK(b.m_GangsBeforeHits == 0);
}

namespace {
    int env_int(const char* name, int fallback) {
        const char* value = std::getenv(name);
        return value ? std::atoi(value) : fallback;
    }
    /// The player's gangs on a mission: hires them until there are `count`, and sends the rest of that mission to
    /// train.
    void keep_gangs(int mission, int count) {
        auto& gm = gangs();
        int have = 0;
        for (auto& gang : gm.GetPlayerGangs()) {
            if (gang->m_MissionID != mission) continue;
            if (have < count) ++have;
            else gm.SetMission(*gang, MISS_TRAINING);
        }
        for (; have < count; ++have) {
            if (gm.GetHireableGangs().empty()) gm.AddNewGang(false);
            gm.HireGang(0);
            gm.SetMission(*gm.GetPlayerGangs().back(), mission);
        }
    }
}

// A measurement, not a test: one rival, a townhouse with 4 gangs at home in Rose Street, where the player holds 20
// businesses (and 10 in the Market). For 10 weeks the player's ATTACK gangs (2) sabotage it, then he leaves it alone
// for 10 weeks; GUARD gangs (0 and 2) guard him throughout. For each character: how often the rival came for him, how
// many businesses he lost to it and how much gold, and how many weeks it spent in revenge and in retreat, in each
// half. RUNS sets the runs (8).
TEST_CASE("stage 5a measurement: a rival that the player hits for 10 weeks, then leaves alone" * doctest::skip()) {
    const int RUNS = env_int("RUNS", 8), ATTACK = env_int("ATTACK", 2);
    for (int guard : {0, 2}) {
        for (ECharacter character : diplomacy::ALL_CHARACTERS) {
            double came[2] = {0, 0}, lost[2] = {0, 0}, stolen[2] = {0, 0}, revenge[2] = {0, 0}, retreat[2] = {0, 0};
            for (int run = 0; run < RUNS; ++run) {
                g_Dice.seed(5000u + 97u * run);
                test_game::sHeadlessGame game;
                g_Game->gold().misc_credit(50000);
                empty_town();
                cRival& rival = rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 15000, 4, 18, 15);
                rival.m_Character = character;
                Counts held{};
                districts::at(held, EDistrict::ROSE_STREET) = 20;
                districts::at(held, EDistrict::MARKET) = 10;
                gangs().set_businesses(held);
                for (int week = 1; week <= 20; ++week) {
                    const int half = week <= 10 ? 0 : 1;
                    keep_gangs(MISS_GUARDING, guard);
                    keep_gangs(MISS_SABOTAGE, half == 0 ? ATTACK : 0);
                    if (rivals().GetNumRivals() == 0) break;
                    const int before = districts::total(gangs().businesses());
                    g_Game->NextWeek();
                    scripting::answer_headless_dialogs();
                    if (g_Game->gold().ival() < 20000) g_Game->gold().misc_credit(50000);
                    if (rivals().GetNumRivals() == 0) break;
                    const cRival& r = *rivals().GetRival(0);
                    // TRACE=n prints the rival week by week in run n
                    if (env_int("TRACE", 0) == run + 1) {
                        std::printf("  w%2d %-9s %-9s attitude %4d gangs %d/%d hit w%d\n", week,
                                    diplomacy::name(character), diplomacy::stance_name(r.m_Stance),
                                    r.m_Attitude.points(), r.m_NumGangs, r.m_GangsBeforeHits, r.m_LastHitWeek);
                    }
                    if (r.m_Stance == EStance::REVENGE) revenge[half] += 1;
                    if (r.m_Stance == EStance::RETREAT) retreat[half] += 1;
                    for (int i = 0; i < rivals().GetEvents().GetNumEvents(); ++i) {
                        const std::string text = rivals().GetEvents().GetMessage(i).GetMessage();
                        if (text.find("attack your assets") != std::string::npos ||
                            text.find("You have no guards") != std::string::npos ||
                            text.find("going after some of your territory") != std::string::npos ||
                            text.find("territories you control") != std::string::npos) came[half] += 1;
                        const auto at = text.find("get away with ");
                        if (at != std::string::npos) stolen[half] += std::atoi(text.c_str() + at + 14);
                        // what the rival took or burnt
                        if (text.find("territories you control") != std::string::npos ||
                            text.find("You lose the territory") != std::string::npos) lost[half] += 1;
                        const auto destroy = text.find("They destroy ");
                        if (destroy != std::string::npos) {
                            const std::string what = text.substr(destroy + 13, 3);
                            lost[half] += what == "one" ? 1 : what == "two" ? 2 : what == "all" ? before
                                                                                : std::atoi(what.c_str());
                        }
                    }
                }
            }
            std::printf("%-9s guard %d | weeks 1-10: came %4.1f, lost %4.1f businesses, %5.0f gold, revenge %4.1f "
                        "weeks, retreat %4.1f | weeks 11-20: came %4.1f, lost %4.1f, %5.0f gold, revenge %4.1f, "
                        "retreat %4.1f\n", diplomacy::name(character), guard,
                        came[0] / RUNS, lost[0] / RUNS, stolen[0] / RUNS, revenge[0] / RUNS, retreat[0] / RUNS,
                        came[1] / RUNS, lost[1] / RUNS, stolen[1] / RUNS, revenge[1] / RUNS, retreat[1] / RUNS);
        }
    }
}
