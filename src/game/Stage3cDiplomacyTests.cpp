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

// Stage 3c of the rebuild: diplomacy with the rivals. Each rival has a character (predatory, vengeful, cautious) and an
// attitude to the player that only the player's deeds move, more so in the rival's home district; the attitude sets
// how often its gangs come for the player, and they come only where both hold businesses. A war ends only with a
// truce, and a rival in trouble may become the player's tributary.

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Districts.h"
#include "RivalDiplomacy.h"
#include "SaveFormat.h"
#include "Takeover.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "gang_missions.h"
#include "scripting.h"

extern cRng g_Dice;

using districts::Counts;
using districts::EDistrict;
using diplomacy::ECharacter;
using factions::ETier;

namespace {
    cGangManager& gangs() { return g_Game->gang_manager(); }
    cRivalManager& rivals() { return g_Game->rivals(); }

    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.give_potions(10);
        return gang;
    }

    /// The town without rivals and without businesses of the player.
    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(Counts{});
    }

    /// A rival of this character on brothel_2 (at home in Rose Street).
    cRival& rival_of(ECharacter character, int gangs_count = 4, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(establishment::EClass::DIVE, lot, 20000, gangs_count, 10, 0);
        rival.m_Character = character;
        return rival;
    }

    /// One week of the rivals alone (missions, money and diplomacy), without the rest of the game.
    void rivals_week() {
        rivals().Update(gangs().businesses());
    }
}

TEST_CASE("diplomacy: the attitude moves with the player's deeds and drifts back only while he leaves the rival alone") {
    diplomacy::cAttitude attitude;
    CHECK(attitude.points() == 0);
    CHECK(attitude.text() == "Neutral 0");
    CHECK(attitude.offend(diplomacy::TAKEN_AT_HOME, "your extortion in its home", false) == -4);
    CHECK(attitude.offended());
    // a week in which the player hit it: no drift
    attitude.week_end(false);
    CHECK(attitude.points() == -4);
    // a quiet week: 5% back toward 0, at least a tenth
    attitude.change(-36, "war");
    attitude.week_end(false);
    CHECK(attitude.tenths() == -380);
    CHECK(attitude.tier() == ETier::HOSTILE);
    // never at war
    attitude.week_end(true);
    CHECK(attitude.tenths() == -380);
    // the reasons fade with it and still explain it, the biggest first
    CHECK(attitude.reasons_text(2) == "war -34, your extortion in its home -4");

    // a vengeful rival takes it twice as hard and holds a grudge for 8 weeks
    diplomacy::cAttitude vengeful;
    CHECK(vengeful.offend(diplomacy::SABOTAGE, "your sabotage", true) == -6);
    CHECK(vengeful.grudge() == diplomacy::GRUDGE_WEEKS);
    for (int week = 0; week <= diplomacy::GRUDGE_WEEKS; ++week) vengeful.week_end(false);
    CHECK(vengeful.points() == -6);
    vengeful.week_end(false);
    CHECK(vengeful.tenths() == -57);

    // it stays within -100 and 100 and is saved with its reasons
    attitude.change(-200, "war");
    CHECK(attitude.points() == -100);
    CHECK(attitude.tier() == ETier::ENEMY);
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Rival");
    doc.InsertEndChild(el);
    vengeful.save(*el);
    diplomacy::cAttitude loaded;
    loaded.load(*el);
    CHECK(loaded.tenths() == vengeful.tenths());
    CHECK(loaded.reasons_text(2) == vengeful.reasons_text(2));
}

TEST_CASE("diplomacy: how much a rival's gangs want the player, by its attitude and character") {
    g_Dice.seed(41u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::VENGEFUL, 4);
    auto weight = [&](int player_gangs) { return cRivalManager::player_weight(rival, player_gangs); };
    // against 2 for another rival: as before stage 3c while neutral
    CHECK(weight(4) == 2);
    rival.m_Attitude.change(-25, "test");
    CHECK(weight(4) == 4);
    rival.m_Attitude.change(-40, "test");
    CHECK(weight(4) == 6);
    rival.m_Attitude.change(90, "test");
    CHECK(rival.m_Attitude.tier() == ETier::FAVOURABLE);
    CHECK(weight(4) == 1);
    rival.m_Attitude.change(40, "test");
    CHECK(weight(4) == 0);
    // under a truce or a tributary: never; at war: as before stage 3c (the war's own focus comes on top)
    rival.m_Attitude.change(-200, "test");
    rival.m_Relation = ERivalRelation::TRUCE;
    CHECK(weight(0) == 0);
    rival.m_Relation = ERivalRelation::TRIBUTARY;
    CHECK(weight(0) == 0);
    rival.m_Relation = ERivalRelation::WAR;
    CHECK(weight(0) == 2);
    rival.m_Relation = ERivalRelation::NEUTRAL;
    rival.m_Attitude = diplomacy::cAttitude{};

    // predatory: twice as often for a player with fewer gangs
    rival.m_Character = ECharacter::PREDATORY;
    CHECK(weight(3) == 4);
    CHECK(weight(4) == 2);
    // cautious: only for a player with at most half its gangs, and then half as often
    rival.m_Character = ECharacter::CAUTIOUS;
    CHECK(weight(3) == 0);
    CHECK(weight(2) == 1);
    rival.m_Attitude.change(-60, "test");
    CHECK(weight(2) == 3);
    rival.m_Attitude = diplomacy::cAttitude{};
    rival.m_Relation = ERivalRelation::WAR;
    CHECK(weight(4) == 2);
}

TEST_CASE("diplomacy: the rivals reach the player only in the districts where both hold businesses") {
    g_Dice.seed(42u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::PREDATORY);
    rival.m_Businesses = Counts{10, 5, 0, 0};
    const Counts player{6, 7, 8, 9};
    CHECK(rivals().reachable(rival, player) == Counts{6, 7, 0, 0});
    // a vengeful rival from hostile on, and any rival at war, anywhere
    rival.m_Character = ECharacter::VENGEFUL;
    CHECK(rivals().reachable(rival, player) == Counts{6, 7, 0, 0});
    rival.m_Attitude.change(-20, "test");
    CHECK(rivals().reachable(rival, player) == player);
    rival.m_Character = ECharacter::CAUTIOUS;
    CHECK(rivals().reachable(rival, player) == Counts{6, 7, 0, 0});
    rivals().declare_war(rival);
    CHECK(rivals().reachable(rival, player) == player);
}

TEST_CASE("diplomacy: the player's extortion and sabotage cost him the rival's goodwill, twice in its home district") {
    g_Dice.seed(43u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::PREDATORY, 0);
    REQUIRE(rival.home() == EDistrict::LOWER_TOWN);
    // no free business is left in the Market and in Lower Town, so the gangs take the rival's
    rival.m_Businesses = Counts{0, 10, 0, 10, 0};
    gangs().set_businesses(Counts{0, 60, 0, 40, 0});
    cMissionExtortion extortion;
    auto extort_in = [&](EDistrict district) {
        gangs().extortion_target(district);
        const int before = districts::at(rival.m_Businesses, district);
        for (int i = 0; i < 10 && districts::at(rival.m_Businesses, district) == before; ++i) {
            sGang gang = strong_gang();
            extortion.run(gang);
        }
        REQUIRE(districts::at(rival.m_Businesses, district) < before);
    };
    extort_in(EDistrict::MARKET);
    CHECK(rival.m_Attitude.points() == diplomacy::TAKEN);
    extort_in(EDistrict::LOWER_TOWN);
    CHECK(rival.m_Attitude.points() == diplomacy::TAKEN + diplomacy::TAKEN_AT_HOME);
    CHECK(rival.m_Attitude.reasons_text(2) == "your extortion in its home -4, your extortion -2");

    // the sabotage: -3, or -6 when it burns businesses in the rival's home
    rival.m_Attitude = diplomacy::cAttitude{};
    rival.m_Businesses = Counts{0, 0, 0, 20, 0};
    rival.m_NumGangs = 8;
    cMissionSabotage sabotage;
    for (int i = 0; i < 20 && rival.m_Attitude.points() == 0; ++i) {
        sGang gang = strong_gang();
        sabotage.run(gang);
    }
    const int points = rival.m_Attitude.points();
    if (rival.m_Businesses[3] < 20) CHECK(points == diplomacy::SABOTAGE_AT_HOME);
    else CHECK(points == diplomacy::SABOTAGE);

    // a rival under a truce is spared by both missions
    rival.m_Attitude = diplomacy::cAttitude{};
    rival.m_Relation = ERivalRelation::TRUCE;
    rival.m_TruceWeeks = diplomacy::TRUCE_WEEKS;
    CHECK(rivals().GetRandomRivalToSabotage() == nullptr);
    rival.m_Businesses = Counts{0, 10, 0, 0};
    gangs().set_businesses(Counts{0, 60, 0, 0});
    gangs().extortion_target(EDistrict::MARKET);
    sGang gang = strong_gang();
    extortion.run(gang);
    CHECK(rival.m_Businesses[1] == 10);
    CHECK(rival.m_Attitude.points() == 0);
}

TEST_CASE("diplomacy: a war ends only with a truce, bought or offered by the losing rival") {
    g_Dice.seed(44u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000);
    cRival& rival = rival_of(ECharacter::VENGEFUL, 6);
    cRival& other = rival_of(ECharacter::CAUTIOUS, 4, "brothel_3");

    CHECK(rivals().why_not_war(rival).empty());
    rivals().declare_war(rival);
    CHECK(rival.at_war());
    // a vengeful rival takes the war twice as hard
    CHECK(rival.m_Attitude.points() == 2 * diplomacy::WAR);
    CHECK(rival.m_WarStartGangs == 6);
    // one war at a time: no free peace by a war on another rival
    CHECK(rivals().why_not_war(other).find("End that war with a truce first") != std::string::npos);
    CHECK(rivals().why_not_gift(rival).find("does not end a war") != std::string::npos);

    // the ransom: four weeks of war wages
    CHECK(rivals().ransom(rival) == 6 * cRival::WAR_WAGE * 4);
    CHECK(rivals().ransom(other) == std::max(diplomacy::MIN_RANSOM, 4 * cRival::WAR_WAGE * 4) / 2);
    const int gold = g_Game->gold().ival();
    const int ransom = rivals().ransom(rival);
    REQUIRE(rivals().why_not_ransom(rival).empty());
    rivals().pay_ransom(rival);
    CHECK(g_Game->gold().ival() == gold - ransom);
    CHECK(rival.m_Relation == ERivalRelation::TRUCE);
    CHECK(rivals().enemy() == nullptr);
    CHECK(cRivalManager::player_weight(rival, 0) == 0);

    // eight weeks of peace; a vengeful rival does not soften
    for (int week = 0; week < diplomacy::TRUCE_WEEKS; ++week) {
        CHECK(rival.m_Relation == ERivalRelation::TRUCE);
        rivals_week();
    }
    CHECK(rival.m_Relation == ERivalRelation::NEUTRAL);
    CHECK(rival.m_Attitude.points() <= 2 * diplomacy::WAR / 2);

    // the cautious rival offers a truce once it has two thirds of its gangs, with a third of its businesses
    other.m_Businesses = Counts{9, 6, 0, 0};
    other.m_Gold = 0;           // so that it hires no new gangs in the week
    rivals().declare_war(other);
    other.m_NumGangs = 2;
    rivals_week();
    REQUIRE(other.m_OffersTruce);
    bool told = false;
    for (int i = 0; i < rivals().GetEvents().GetNumEvents(); ++i) {
        if (rivals().GetEvents().GetMessage(i).GetMessage().find("is losing the war and offers a truce") !=
            std::string::npos) told = true;
    }
    CHECK(told);
    const int held = other.businesses();
    const Counts mine = gangs().businesses();
    REQUIRE(rivals().why_not_accept_truce(other).empty());
    const int ceded = rivals().accept_truce(other);
    CHECK(ceded == held / 3);
    CHECK(other.businesses() == held - ceded);
    CHECK(districts::total(gangs().businesses()) == districts::total(mine) + ceded);
    // from the district where it held the most
    CHECK(gangs().businesses(EDistrict::ROSE_STREET) > mine[0]);
    CHECK(other.m_Relation == ERivalRelation::TRUCE);
}

TEST_CASE("diplomacy: breaking a truce costs the rival and every rival's trust for half a year") {
    g_Dice.seed(45u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000);
    cRival& rival = rival_of(ECharacter::PREDATORY);
    cRival& other = rival_of(ECharacter::CAUTIOUS, 4, "brothel_3");
    rivals().declare_war(rival);
    rivals().pay_ransom(rival);
    REQUIRE(rival.m_Relation == ERivalRelation::TRUCE);
    CHECK(rivals().why_not_war(rival).empty());
    rivals().declare_war(rival);
    CHECK(rival.at_war());
    CHECK(rival.m_Attitude.points() == 2 * diplomacy::WAR + diplomacy::BREACH);
    CHECK(rival.m_Attitude.tier() == ETier::ENEMY);
    CHECK(rivals().no_deals_weeks() == diplomacy::BREACH_WEEKS);
    // no truce for the ransom, and no other rival takes a deal either
    CHECK(rivals().why_not_ransom(rival).find("you broke your word to " + rival.m_Name) != std::string::npos);
    other.m_InTrouble = true;
    CHECK(rivals().why_not_tributary(other).find("No rival deals with you") != std::string::npos);
    // a losing rival does not offer one
    rival.m_NumGangs = 0;
    rival.m_Gold = 0;
    rivals_week();
    CHECK_FALSE(rival.m_OffersTruce);
    // gifts still work
    rivals().make_peace();
    CHECK(rivals().why_not_gift(other).empty());
}

TEST_CASE("diplomacy: a gift a week raises the attitude and the rival's purse") {
    g_Dice.seed(46u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(1000);
    cRival& rival = rival_of(ECharacter::CAUTIOUS);
    const int purse = rival.m_Gold;
    const int gold = g_Game->gold().ival();
    REQUIRE(rivals().why_not_gift(rival).empty());
    rivals().send_gift(rival);
    CHECK(rival.m_Attitude.points() == diplomacy::GIFT);
    CHECK(rival.m_Gold == purse + diplomacy::GIFT_GOLD);
    CHECK(g_Game->gold().ival() == gold - diplomacy::GIFT_GOLD);
    CHECK(rivals().why_not_gift(rival).find("already sent") != std::string::npos);
    g_Game->NextWeek();
    scripting::answer_headless_dialogs();
    g_Game->gold().misc_debit(g_Game->gold().ival());
    CHECK(rivals().why_not_gift(rival).find("more gold") != std::string::npos);
}

TEST_CASE("diplomacy: a rival in trouble becomes a tributary: it pays, leaves the player alone and stays for sale") {
    g_Dice.seed(47u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::PREDATORY);
    CHECK(rivals().why_not_tributary(rival).find("only when in trouble") != std::string::npos);
    rival.m_InTrouble = true;
    REQUIRE(rivals().why_not_tributary(rival).empty());
    rivals().take_as_tributary(rival);
    CHECK(rival.m_Relation == ERivalRelation::TRIBUTARY);
    CHECK(cRivalManager::player_weight(rival, 0) == 0);
    CHECK(rivals().GetRandomRivalToSabotage() == nullptr);

    // the tribute: a tenth of its income, from 100 to 300
    CHECK(diplomacy::tribute(500) == 100);
    CHECK(diplomacy::tribute(2000) == 200);
    CHECK(diplomacy::tribute(9000) == 300);
    rival.m_Gold = 20000;
    const double income = g_Game->gold().total_income();
    const int purse = rival.m_Gold;
    rivals_week();
    const int paid = (int)(g_Game->gold().total_income() - income);
    CHECK(paid >= diplomacy::MIN_TRIBUTE);
    CHECK(paid <= diplomacy::MAX_TRIBUTE);
    CHECK(rival.m_Gold < purse + rival.m_LastIncome);

    // out of trouble, it still sells at the price of trouble
    rival.m_InTrouble = false;
    g_Game->gold().misc_credit((double)takeover::buyout_price(rival));
    CHECK(takeover::why_not_buy(rival).empty());
    // and a war breaks the player's word
    rivals().declare_war(rival);
    CHECK(rivals().no_deals_weeks() == diplomacy::BREACH_WEEKS);
}

TEST_CASE("diplomacy: a favourable rival joins the player against his enemy for a war chest") {
    g_Dice.seed(52u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000);
    cRival& foe = rival_of(ECharacter::PREDATORY, 6);
    cRival& ally = rival_of(ECharacter::CAUTIOUS, 6, "brothel_3");

    CHECK(rivals().why_not_alliance(ally).find("at war with nobody") != std::string::npos);
    rivals().declare_war(foe);
    // only a favourable rival
    CHECK(rivals().why_not_alliance(ally).find("only when Favourable") != std::string::npos);
    CHECK(rivals().why_not_alliance(foe).find("You are at war with") != std::string::npos);
    ally.m_Attitude.change(diplomacy::ALLIANCE_FROM, "test");
    REQUIRE(rivals().why_not_alliance(ally).empty());

    // the war chest: two weeks of its war wages
    const int chest = rivals().war_chest(ally);
    CHECK(chest == 6 * cRival::WAR_WAGE * diplomacy::WAR_CHEST_WEEKS);
    const int gold = g_Game->gold().ival();
    const int purse = ally.m_Gold;
    rivals().make_alliance(ally);
    CHECK(g_Game->gold().ival() == gold - chest);
    CHECK(ally.m_Gold == purse + chest);
    CHECK(ally.m_Relation == ERivalRelation::ALLIED);
    CHECK(ally.m_AllyAgainst == foe.m_Name);
    CHECK(rivals().why_not_alliance(ally).find("already fights") != std::string::npos);
    // an ally leaves the player alone, and the player's gangs leave it alone
    CHECK(cRivalManager::player_weight(ally, 0) == 0);
    CHECK(cRivalManager::spared(ally));

    // each week it sends half its gangs (at least one) against the enemy, besides its own fights
    rivals_week();
    bool sent = false;
    for (int i = 0; i < rivals().GetEvents().GetNumEvents(); ++i) {
        const std::string text = rivals().GetEvents().GetMessage(i).GetMessage();
        if (text.rfind(ally.m_Name + " sent ", 0) == 0 && text.find(" against " + foe.m_Name + ": won ") !=
            std::string::npos) sent = true;
    }
    CHECK(sent);
    // against an enemy without gangs it takes the businesses (stage 5b: and without girls, or it would sell a slave
    // to hire new men)
    foe.m_NumGangs = 0;
    foe.m_Gold = 0;
    rivals().lose_girls(foe, foe.num_girls());
    foe.m_Businesses = Counts{6, 0, 0, 0};
    const int held = districts::total(ally.m_Businesses);
    rivals_week();
    CHECK(foe.businesses() < 6);
    CHECK(districts::total(ally.m_Businesses) > held);

    // a truce with the enemy ends the alliance
    REQUIRE(rivals().why_not_ransom(foe).empty());
    rivals().pay_ransom(foe);
    CHECK(ally.m_Relation == ERivalRelation::NEUTRAL);
    CHECK(ally.m_AllyAgainst.empty());
}

TEST_CASE("diplomacy: the alliance ends with the fall of the enemy, and the ally thinks better of the player") {
    g_Dice.seed(53u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000);
    cRival& foe = rival_of(ECharacter::VENGEFUL, 3);
    cRival& ally = rival_of(ECharacter::PREDATORY, 2, "brothel_3");
    rivals().declare_war(foe);
    ally.m_Attitude.change(diplomacy::ALLIANCE_FROM, "test");
    // at least MIN_RANSOM
    CHECK(rivals().war_chest(ally) == std::max(diplomacy::MIN_RANSOM, 2 * cRival::WAR_WAGE * 2));
    REQUIRE(rivals().why_not_alliance(ally).empty());
    rivals().make_alliance(ally);

    // the player takes the enemy's brothel
    rivals().RemoveRival(&foe);
    const int before = ally.m_Attitude.points();
    rivals_week();
    CHECK(ally.m_Relation == ERivalRelation::NEUTRAL);
    CHECK(ally.m_AllyAgainst.empty());
    // (less the drift of the week)
    CHECK(ally.m_Attitude.points() >= before + diplomacy::ALLIANCE_WON - (before + diplomacy::ALLIANCE_WON) / 20 - 1);
    CHECK(ally.m_Attitude.reasons_text(3).find("the war you won together") != std::string::npos);

    // a breach of the word bars the alliance too
    cRival& third = rival_of(ECharacter::CAUTIOUS, 4, "brothel_4");
    third.m_Relation = ERivalRelation::TRUCE;
    third.m_TruceWeeks = 5;
    rivals().declare_war(third);
    ally.m_Attitude.change(diplomacy::ALLIANCE_FROM, "test");
    CHECK(rivals().why_not_alliance(ally).find("you broke your word") != std::string::npos);
}

TEST_CASE("new game: the player picks the characters of the four rivals, and they set the difficulty") {
    g_Dice.seed(54u);
    test_game::sHeadlessGame game;
    using diplomacy::EDifficulty;
    const ECharacter predatory = ECharacter::PREDATORY, vengeful = ECharacter::VENGEFUL,
                     cautious = ECharacter::CAUTIOUS;
    auto pick = [](const ECharacter* a, const ECharacter* b, const ECharacter* c, const ECharacter* d) {
        const ECharacter* picks[] = {a, b, c, d};
        for (int i = 0; i < diplomacy::STARTING_RIVALS; ++i) rivals().starting_character(i, picks[i]);
        return rivals().starting_difficulty();
    };
    // chance counts as vengeful: four of them are normal
    CHECK(pick(nullptr, nullptr, nullptr, nullptr) == EDifficulty::NORMAL);
    CHECK(pick(&cautious, &cautious, &cautious, &cautious) == EDifficulty::EASY);
    CHECK(pick(&cautious, &cautious, &vengeful, &vengeful) == EDifficulty::EASY);
    CHECK(pick(&cautious, &vengeful, &vengeful, &vengeful) == EDifficulty::NORMAL);
    CHECK(pick(&predatory, &vengeful, &vengeful, &vengeful) == EDifficulty::NORMAL);
    CHECK(pick(&predatory, &predatory, &vengeful, &vengeful) == EDifficulty::HARD);
    CHECK(pick(&predatory, &predatory, &predatory, &predatory) == EDifficulty::HARD);

    // the rivals of the new game get them: a dive, a townhouse, a salon and a dive
    empty_town();
    pick(&predatory, &cautious, nullptr, &vengeful);
    rivals().CreateStartingRivals();
    REQUIRE(rivals().GetNumRivals() == 4);
    CHECK(rivals().GetRival(0)->m_Class == establishment::EClass::DIVE);
    CHECK(rivals().GetRival(0)->m_Character == predatory);
    CHECK(rivals().GetRival(1)->m_Class == establishment::EClass::TOWNHOUSE);
    CHECK(rivals().GetRival(1)->m_Character == cautious);
    CHECK(rivals().GetRival(2)->m_Class == establishment::EClass::SALON);
    CHECK(rivals().GetRival(3)->m_Character == vengeful);
}

TEST_CASE("diplomacy: saved and loaded, and an older save gives the rivals characters") {
    g_Dice.seed(48u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = rival_of(ECharacter::CAUTIOUS);
    rivals().declare_war(rival);
    rival.m_OffersTruce = true;
    rival.m_LastIncome = 1234;
    cRival& other = rival_of(ECharacter::VENGEFUL, 4, "brothel_3");
    other.m_Relation = ERivalRelation::TRUCE;
    other.m_TruceWeeks = 5;
    other.m_GiftWeek = 3;
    cRival& friendly = rival_of(ECharacter::PREDATORY, 4, "brothel_4");
    friendly.m_Relation = ERivalRelation::ALLIED;
    friendly.m_AllyAgainst = rival.m_Name;

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    cRivalManager loaded;
    REQUIRE(loaded.LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    REQUIRE(loaded.GetNumRivals() == 3);
    const cRival& a = *loaded.GetRival(0);
    const cRival& b = *loaded.GetRival(1);
    CHECK(a.m_Character == ECharacter::CAUTIOUS);
    CHECK(a.at_war());
    CHECK(a.m_OffersTruce);
    CHECK(a.m_WarStartGangs == 4);
    CHECK(a.m_LastIncome == 1234);
    CHECK(a.m_Attitude.points() == diplomacy::WAR);
    CHECK(a.m_Attitude.reasons_text(1) == "war -20");
    CHECK(b.m_Character == ECharacter::VENGEFUL);
    CHECK(b.m_Relation == ERivalRelation::TRUCE);
    CHECK(b.m_TruceWeeks == 5);
    CHECK(b.m_GiftWeek == 3);
    CHECK(loaded.GetRival(2)->m_Relation == ERivalRelation::ALLIED);
    CHECK(loaded.GetRival(2)->m_AllyAgainst == a.m_Name);

    // format 8 -> 9: a character for each rival, and the rival at war starts hostile
    tinyxml2::XMLDocument old;
    REQUIRE(old.Parse(R"(<Root SaveFormat="8"><Rival_Manager><Rivals>
        <Rival Name="One" Lot="brothel_2" NumGangs="5" Relation="war"/>
        <Rival Name="Two" Lot="brothel_3"/>
    </Rivals></Rival_Manager></Root>)") == tinyxml2::XML_SUCCESS);
    auto& old_root = *old.FirstChildElement("Root");
    auto report = save_format::upgrade(old_root);
    CHECK(report.From == 8);
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes[0].find("Your rivals now have characters") != std::string::npos);
    auto* one = old_root.FirstChildElement("Rival_Manager")->FirstChildElement("Rivals")->FirstChildElement("Rival");
    ECharacter character;
    CHECK(diplomacy::by_key(one->Attribute("Character"), character));
    CHECK(one->IntAttribute("Attitude") == 10 * diplomacy::WAR);
    CHECK(one->IntAttribute("WarStartGangs") == 5);
    CHECK(one->NextSiblingElement("Rival")->IntAttribute("Attitude", -1) == 0);
}

// A measurement, not a test: a player with 2 gangs on guard and 30 businesses in the Market, against the four rivals of
// a new game, all of one character, for a year. How many businesses he loses to them and how the rivals end up thinking
// of him. The study's target: with predatory rivals at least twice the losses as with cautious ones. WM_RUNS sets the
// number of runs for each character (8).
TEST_CASE("diplomacy measurement: what each character costs a guarded player" * doctest::skip()) {
    int runs = 8;
    if (const char* env = std::getenv("WM_RUNS")) runs = std::atoi(env);
    for (ECharacter character : diplomacy::ALL_CHARACTERS) {
        int lost = 0;
        int attitude = 0;
        int raids = 0;
        int attempts = 0;
        int taken = 0;      // what the rivals took or burnt (the rest went as debt slaves)
        for (int run = 0; run < runs; ++run) {
            g_Dice.seed(2000u + run);
            test_game::sHeadlessGame game;
            rivals().CreateStartingRivals();
            for (const auto& rival : rivals().GetRivals()) rival->m_Character = character;
            for (int i = 0; i < 2; ++i) {
                auto gang = std::make_unique<sGang>(gangs().GetTempGang(0));
                gang->m_MissionID = MISS_GUARDING;
                gangs().AddGang(std::move(gang));
            }
            Counts start = gangs().businesses();
            districts::at(start, EDistrict::MARKET) =
                    std::min(30, districts::at(start, EDistrict::MARKET) + districts::free_businesses(EDistrict::MARKET));
            gangs().set_businesses(start);
            const int before = districts::total(gangs().businesses());
            for (int week = 1; week <= 52; ++week) {
                g_Game->NextWeek();
                scripting::answer_headless_dialogs();
                for (int i = 0; i < rivals().GetEvents().GetNumEvents(); ++i) {
                    const std::string text = rivals().GetEvents().GetMessage(i).GetMessage();
                    if (text.find("your territories") != std::string::npos ||
                        text.find("territories you control") != std::string::npos ||
                        text.find("You lose the territory") != std::string::npos) ++raids;
                    if (text.find("territories you control") != std::string::npos ||
                        text.find("You lose the territory") != std::string::npos) ++taken;
                    const auto destroy = text.find("They destroy ");
                    if (destroy != std::string::npos) {
                        const std::string what = text.substr(destroy + 13, 3);
                        taken += what == "one" ? 1 : what == "two" ? 2 : std::atoi(what.c_str());
                    }
                    if (text.find("attack your assets") != std::string::npos ||
                        text.find("You have no guards") != std::string::npos ||
                        text.find("going after some of your territory") != std::string::npos ||
                        text.find("territories you control") != std::string::npos) ++attempts;
                }
            }
            lost += before - districts::total(gangs().businesses());
            for (const auto& rival : rivals().GetRivals()) attitude += rival->m_Attitude.points();
        }
        std::printf("%-9s rivals: the player lost %.1f businesses a year on average, %.1f of them to the rivals; the "
                    "rivals came %.1f times and %.1f raids hit; the rivals' attitude %.1f\n",
                    diplomacy::name(character), lost / double(runs), taken / double(runs), attempts / double(runs),
                    raids / double(runs), attitude / double(runs * 4));
    }
}

// A measurement, not a test: the player at war with the dive of a new game, with 3 gangs as strong as its own on
// sabotage, for half a year; the same runs with the townhouse as his ally and without. How soon the enemy loses its
// gangs, offers a truce or falls. The study's target: the ally shortens the war by about a third. WM_RUNS sets the
// number of runs (8).
TEST_CASE("diplomacy measurement: what an ally does in a war" * doctest::skip()) {
    int runs = 8;
    if (const char* env = std::getenv("WM_RUNS")) runs = std::atoi(env);
    constexpr int WEEKS = 26;
    for (bool with_ally : {false, true}) {
        int offered = 0, offer_weeks = 0, broken = 0, broken_weeks = 0, fell = 0, fell_weeks = 0;
        int gangs_left = 0, lost = 0, ally_gangs = 0, ally_took = 0, chests = 0;
        for (int run = 0; run < runs; ++run) {
            g_Dice.seed(3000u + run);
            test_game::sHeadlessGame game;
            rivals().CreateStartingRivals();
            g_Game->gold().misc_credit(20000);
            cRival* foe = rivals().GetRival(0);
            cRival* ally = rivals().GetRival(1);
            const std::string foe_name = foe->m_Name;
            for (int i = 0; i < 3; ++i) {
                auto gang = std::make_unique<sGang>(gangs().GetTempGang(foe->m_Power));
                gang->m_MissionID = MISS_SABOTAGE;
                gangs().AddGang(std::move(gang));
            }
            rivals().declare_war(*foe);
            const int ally_start = districts::total(ally->m_Businesses);
            if (with_ally) {
                ally->m_Attitude.change(diplomacy::ALLIANCE_FROM, "measurement");
                REQUIRE(rivals().why_not_alliance(*ally).empty());
                chests += rivals().war_chest(*ally);
                rivals().make_alliance(*ally);
            }
            int offer = 0, broke = 0, gone = 0;
            for (int week = 1; week <= WEEKS && !gone; ++week) {
                g_Game->NextWeek();
                scripting::answer_headless_dialogs();
                cRival* now = nullptr;
                for (const auto& rival : rivals().GetRivals()) if (rival->m_Name == foe_name) now = rival.get();
                if (!now) { gone = week; break; }
                if (!offer && now->m_OffersTruce) offer = week;
                if (!broke && now->m_NumGangs <= 0) broke = week;
            }
            // a run where it did not happen counts as week 27
            offered += offer ? 1 : 0;
            offer_weeks += offer ? offer : WEEKS + 1;
            broken += broke ? 1 : 0;
            broken_weeks += broke ? broke : WEEKS + 1;
            fell += gone ? 1 : 0;
            fell_weeks += gone ? gone : WEEKS + 1;
            for (const auto& rival : rivals().GetRivals()) {
                if (rival->m_Name == foe_name) gangs_left += rival->m_NumGangs;
                if (rival.get() == ally || rival->m_Name == ally->m_Name) {
                    ally_gangs += rival->m_NumGangs;
                    ally_took += districts::total(rival->m_Businesses) - ally_start;
                }
            }
            lost += 3 - gangs().GetNumGangs();
        }
        auto avg = [](int sum, int count) { return count ? sum / double(count) : 0.0; };
        std::printf("%s: the enemy offered a truce in %d of %d runs, lost all its gangs in %d, fell in %d (on average "
                    "in week %.1f, %.1f and %.1f, 27 for never); its gangs left %.1f; the player lost %.1f gangs; the "
                    "townhouse has %.1f gangs and took %.1f businesses, for a war chest of %.0f\n",
                    with_ally ? "with an ally" : "alone       ", offered, runs, broken, fell, avg(offer_weeks, runs),
                    avg(broken_weeks, runs), avg(fell_weeks, runs), avg(gangs_left, runs), avg(lost, runs),
                    avg(ally_gangs, runs), avg(ally_took, runs), avg(chests, runs));
    }
}
