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

// The study of 25 December, the rules of a kidnapping (Poaching.h): a gang that goes for a rival's girl must beat her
// guards, two or three for the pride of the house; a break-in puts the house on its guard for eight weeks; taking her
// costs more of the rival's attitude than it did, and keeping a girl his men took when the rival asks for her makes
// the player an enemy.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGirlGangFight.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Establishment.h"
#include "Factions.h"
#include "Poaching.h"
#include "RivalDiplomacy.h"
#include "RivalGirls.h"
#include "gang_missions.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "scripting.h"

extern cRng g_Dice;

using establishment::EClass;
using diplomacy::ECharacter;
using diplomacy::EStance;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }
    cGangManager& gangs() { return g_Game->gang_manager(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(districts::Counts{});
    }

    int week() { return static_cast<int>(g_Game->get_weeks_played()); }

    void pass_weeks(int weeks) {
        for (int i = 0; i < weeks; ++i) g_Game->advance_date();
    }

    void rivals_week() { rivals().Update(gangs().businesses()); }

    /// A rival with no girls and no gangs, so that only what a test does happens. Its guards are as weak as guards get.
    cRival& quiet_rival(EClass c, ECharacter character = ECharacter::CAUTIOUS, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, 50000, 0, 0, 0);
        rival.m_Character = character;
        rival.m_Power = 1;
        return rival;
    }

    /// As good at the work of a whore as this grade asks for at the least (2 = D, 3 = C, 4 = B, 5 = A).
    /// Returns whether she can be: one trait in her way is enough that she never gets there.
    bool set_grade(sGirl& girl, int grade) {
        girl.set_stat(STAT_LEVEL, 0);
        for (int value = 0; value <= 100; ++value) {
            for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX}) {
                girl.set_skill_direct(skill, value);
            }
            for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) girl.set_stat(stat, value);
            if (rival_girls::grade(girl) >= grade) break;
        }
        return rival_girls::grade(girl) == grade;
    }

    sGirl& rival_girl(cRival& rival, bool slave, int grade) {
        std::shared_ptr<sGirl> girl;
        for (int tries = 0; tries < 50; ++tries) {
            girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            REQUIRE(girl);
            if (slave) girl->set_slave();
            else girl->remove_status(STATUS_SLAVE);
            girl->set_stat(STAT_HEALTH, 100);
            if (set_grade(*girl, grade)) break;
        }
        REQUIRE(rival_girls::grade(*girl) == grade);
        poaching::welcome(*girl, rival.m_Class);
        sGirl& ref = *girl;
        rivals().give_girl(rival, std::move(girl));
        return ref;
    }

    /// A house with one girl of grade A, its pride, and five plain girls of grade D. Returns the pride and a plain one.
    struct sRivalHouse { sGirl* Pride; sGirl* Plain; };
    sRivalHouse fill(cRival& rival) {
        sRivalHouse house{};
        house.Pride = &rival_girl(rival, true, 5);
        for (int i = 0; i < 5; ++i) house.Plain = &rival_girl(rival, true, 2);
        REQUIRE(poaching::is_pride(rival, *house.Pride));
        REQUIRE_FALSE(poaching::is_pride(rival, *house.Plain));
        return house;
    }

    sGang gang_of(int men, int skill) {
        sGang gang("Test Gang");
        gang.m_Num = men;
        for (int& s : gang.m_Skills) s = skill;
        for (int& s : gang.m_Stats) s = skill;
        gang.give_potions(10);
        return gang;
    }

    /// With swords and staffs: without them even the best men lose to the armed guards now and then.
    sGang strong_gang() {
        sGang gang = gang_of(15, 100);
        gang.set_weapon_level(sGang::MAX_WEAPON_LEVEL);
        return gang;
    }

    std::string last_message(sGang& gang) {
        const int count = gang.GetEvents().GetNumEvents();
        return count > 0 ? gang.GetEvents().GetMessage(count - 1).GetMessage() : std::string();
    }
}

TEST_CASE("rival kidnapping: the numbers of the rules") {
    CHECK(poaching::GUARDS == 2);
    CHECK(poaching::GUARDS_PRIDE == 3);
    CHECK(poaching::ALARM_WEEKS == 8);
    CHECK(poaching::ALARM_MAX == 2);
    CHECK(poaching::CAPTURED == -10);
    CHECK(poaching::CAPTURED_PRIDE == -25);
    CHECK(poaching::KEPT_CAPTIVE == -30);
    CHECK(poaching::BUYBACK_REFUSED == -5);
}

TEST_CASE("rival kidnapping: two guards stand before a girl, three before the pride of the house") {
    g_Dice.seed(401u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    CHECK(poaching::alarm(rival) == 0);
    CHECK(poaching::alarm_weeks(rival) == 0);
    CHECK(poaching::guards(rival, *house.Plain) == 2);
    CHECK(poaching::guards(rival, *house.Pride) == 3);
    CHECK(poaching::capture_attitude(rival, *house.Plain) == -10);
    CHECK(poaching::capture_attitude(rival, *house.Pride) == -25);
    CHECK(poaching::guards_text(rival, *house.Plain) ==
          "2 guards stand before her: 2 for any girl. Taking her costs you 10 of its attitude.");
    CHECK(poaching::guards_text(rival, *house.Pride) ==
          "3 guards stand before her: 2 for any girl, 1 more for the pride of its house. Taking her costs you 25 of "
          "its attitude.");
    // a free girl is guarded like a slave
    sGirl& free_girl = rival_girl(rival, false, 2);
    CHECK(poaching::guards(rival, free_girl) == 2);

    // a vengeful rival takes it twice as hard, and the screen says so
    rival.m_Character = ECharacter::VENGEFUL;
    CHECK(poaching::capture_attitude(rival, *house.Plain) == -20);
    CHECK(poaching::capture_attitude(rival, *house.Pride) == -50);
    CHECK(poaching::guards_text(rival, *house.Pride).find("Taking her costs you 50 of its attitude.") !=
          std::string::npos);
}

TEST_CASE("rival kidnapping: a break-in puts the house on its guard for eight weeks") {
    g_Dice.seed(402u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    cRival& other = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS, "brothel_3");
    const sRivalHouse house = fill(rival);
    const sRivalHouse others = fill(other);

    // one more guard after a break-in
    rivals().break_in(rival);
    CHECK(rival.m_RaidWeeks == std::vector<int>{week()});
    CHECK(poaching::alarm(rival) == 1);
    CHECK(poaching::alarm_weeks(rival) == 8);
    CHECK(poaching::guards(rival, *house.Plain) == 3);
    CHECK(poaching::guards(rival, *house.Pride) == 4);
    CHECK(poaching::guards_text(rival, *house.Pride) ==
          "4 guards stand before her: 2 for any girl, 1 more for the pride of its house, 1 more for 8 weeks, for the "
          "house is on its guard. Taking her costs you 25 of its attitude.");
    // only this house
    CHECK(poaching::alarm(other) == 0);
    CHECK(poaching::guards(other, *others.Pride) == 3);

    // two more after the second, and no more than two
    pass_weeks(3);
    CHECK(poaching::alarm_weeks(rival) == 5);
    rivals().break_in(rival);
    CHECK(poaching::alarm(rival) == 2);
    // it has two more until the first break-in is forgotten
    CHECK(poaching::alarm_weeks(rival) == 5);
    CHECK(poaching::guards(rival, *house.Plain) == 4);
    CHECK(poaching::guards(rival, *house.Pride) == 5);
    CHECK(poaching::guards_text(rival, *house.Pride) ==
          "5 guards stand before her: 2 for any girl, 1 more for the pride of its house, 2 more for 5 weeks, for the "
          "house is on its guard. Taking her costs you 25 of its attitude.");
    pass_weeks(1);
    rivals().break_in(rival);
    CHECK(rival.m_RaidWeeks.size() == 3);
    CHECK(poaching::alarm(rival) == 2);
    // of three break-ins the two newest count
    CHECK(poaching::alarm_weeks(rival) == 7);
    CHECK(poaching::guards(rival, *house.Pride) == 5);

    // the weeks pass: the first break-in is forgotten after eight weeks, then the others
    pass_weeks(3);                                      // the first is 7 weeks old
    CHECK(poaching::alarm(rival) == 2);
    pass_weeks(1);                                      // 8 weeks: two are left
    CHECK(poaching::alarm(rival) == 2);
    CHECK(poaching::alarm_weeks(rival) == 3);
    pass_weeks(3);                                      // the second is 8 weeks old
    CHECK(poaching::alarm(rival) == 1);
    CHECK(poaching::alarm_weeks(rival) == 1);
    CHECK(poaching::guards_text(rival, *house.Plain).find("1 more for 1 week, for the house is on its guard") !=
          std::string::npos);
    pass_weeks(1);
    CHECK(poaching::alarm(rival) == 0);
    CHECK(poaching::alarm_weeks(rival) == 0);
    CHECK(poaching::guards(rival, *house.Plain) == 2);
    // the next break-in forgets the old ones
    rivals().break_in(rival);
    CHECK(rival.m_RaidWeeks == std::vector<int>{week()});
}

TEST_CASE("rival kidnapping: a gang that beats her guards takes her, and the rival takes it hard") {
    g_Dice.seed(403u);
    test_game::sHeadlessGame game;
    empty_town();
    cMissionCaptureRivalGirl mission;

    SUBCASE("a plain girl: 10 of its attitude") {
        cRival& rival = quiet_rival(EClass::TOWNHOUSE);
        const sRivalHouse house = fill(rival);
        const std::uint64_t id = house.Plain->GetID();
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, house.Plain->FullName());
        const int attitude = rival.m_Attitude.tenths();
        REQUIRE(mission.run(gang));
        CHECK(rival.m_Girls.find_by_id(id) == nullptr);
        CHECK(g_Game->dungeon().GetGirlByID(id) != nullptr);
        CHECK(rival.m_Attitude.tenths() == attitude - 100);
        CHECK(rival.m_LostGirls == std::vector<std::uint64_t>{id});
        CHECK(rival.m_TakenGirls == std::vector<std::uint64_t>{id});
        // the house is on its guard after a break-in that took a girl too
        CHECK(rival.m_RaidWeeks == std::vector<int>{week()});
        CHECK(poaching::alarm(rival) == 1);
        CHECK(gang.m_MissionID == MISS_GUARDING);
        CHECK(gang.m_TargetGirl == 0);
        CHECK(last_message(gang).find("2 guards stand before her.") != std::string::npos);
        CHECK(last_message(gang).find("They beat her guards and take ") != std::string::npos);
    }
    SUBCASE("the pride of the house: 25") {
        cRival& rival = quiet_rival(EClass::TOWNHOUSE);
        const sRivalHouse house = fill(rival);
        const std::uint64_t id = house.Pride->GetID();
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, house.Pride->FullName());
        const int attitude = rival.m_Attitude.tenths();
        REQUIRE(mission.run(gang));
        CHECK(g_Game->dungeon().GetGirlByID(id) != nullptr);
        CHECK(rival.m_Attitude.tenths() == attitude - 250);
        CHECK(rival.m_Attitude.tier() <= factions::ETier::HOSTILE);
        CHECK(last_message(gang).find("3 guards stand before her.") != std::string::npos);
    }
    SUBCASE("a vengeful rival: twice as much") {
        cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::VENGEFUL);
        const sRivalHouse house = fill(rival);
        const std::uint64_t id = house.Plain->GetID();
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, house.Plain->FullName());
        const int attitude = rival.m_Attitude.tenths();
        REQUIRE(mission.run(gang));
        CHECK(rival.m_Attitude.tenths() == attitude - 200);
    }
    SUBCASE("a house on its guard: the report says so") {
        cRival& rival = quiet_rival(EClass::TOWNHOUSE);
        const sRivalHouse house = fill(rival);
        rivals().break_in(rival);
        rivals().break_in(rival);
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", house.Pride->GetID(), house.Pride->FullName());
        REQUIRE(mission.run(gang));
        CHECK(last_message(gang).find("5 guards stand before her, for the house is on its guard.") !=
              std::string::npos);
        CHECK(rival.m_RaidWeeks.size() == 3);
    }
}

TEST_CASE("rival kidnapping: a beaten gang goes home, and the house is on its guard") {
    g_Dice.seed(404u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    rival.m_Power = 100;                                // guards as strong as guards get
    const sRivalHouse house = fill(rival);
    const std::uint64_t id = house.Plain->GetID();
    cMissionCaptureRivalGirl mission;
    const int attitude = rival.m_Attitude.tenths();

    // men who cannot fight
    int beaten = 0, reports = 0;
    for (int i = 0; i < 5; ++i) {
        sGang gang = gang_of(15, 1);
        gangs().SendForGirl(gang, "brothel_2", id, house.Plain->FullName());
        const bool won = mission.run(gang);
        if (won) break;
        ++beaten;
        // she stays, the rival holds nothing against the player, and the gang does not try again by itself
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(rival.m_Attitude.tenths() == attitude);
        CHECK(rival.m_TakenGirls.empty());
        CHECK(gang.m_MissionID == MISS_GUARDING);
        CHECK(gang.m_TargetGirl == 0);
        CHECK(gang.m_TargetLot.empty());
        // each break-in counts, up to two more guards
        CHECK(poaching::alarm(rival) == std::min(2, i + 1));
        CHECK(poaching::guards(rival, *house.Plain) == 2 + std::min(2, i + 1));
        if (gang.m_Num > 0) {
            ++reports;
            const std::string report = last_message(gang);
            CHECK(report.find("drives") != std::string::npos);
            CHECK(report.find(rival.m_BrothelName + " is on its guard for the next 8 weeks: " +
                              std::to_string(2 + std::min(2, i + 1)) + " guards stand before ") != std::string::npos);
            CHECK(report.find("Your men go back to guarding.") != std::string::npos);
        }
    }
    CHECK(beaten == 5);
    CHECK(reports >= 1);
}

TEST_CASE("rival kidnapping: keeping a girl his men took, when the rival asks for her, makes an enemy") {
    g_Dice.seed(405u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    const std::uint64_t id = house.Plain->GetID();
    const std::string name = house.Plain->FullName();
    auto taken = rivals().girl_captured(rival, *house.Plain);
    REQUIRE(taken);
    REQUIRE(rival.m_TakenGirls == std::vector<std::uint64_t>{id});
    // it calms down
    rival.m_LastHitWeek = -1;
    rival.m_Stance = EStance::EXPANSION;
    rival.m_Attitude.change(-rival.m_Attitude.points(), "test");
    REQUIRE(rival.m_Attitude.tenths() == 0);

    SUBCASE("he keeps her: 30 of its attitude") {
        taken->set_default_house_percent();
        game.brothel->add_girl(std::move(taken));
        rivals_week();
        REQUIRE(rivals().buyback_pending());
        const std::string offer = rivals().buyback_text();
        CHECK(offer.find("wants " + name + " back") != std::string::npos);
        CHECK(offer.find("will take it as an insult, for your men took her by force (its attitude falls by 30)") !=
              std::string::npos);
        const int attitude = rival.m_Attitude.tenths();
        CHECK(rivals().buyback_answer(false) == rival.m_Name + " takes it as an insult. " + name +
                                                " is yours for good: it will not ask again.");
        CHECK(rival.m_Attitude.tenths() == attitude - 300);
        CHECK(rival.m_Attitude.tier() <= factions::ETier::HOSTILE);
        CHECK(rival.m_Attitude.reasons_text(2).find("you kept the girl your men took") != std::string::npos);
        CHECK(game.brothel->girls().find_by_id(id) != nullptr);
        CHECK(rival.m_LostGirls.empty());
        CHECK(rival.m_TakenGirls.empty());
        scripting::answer_headless_dialogs();
    }
    SUBCASE("he sells her back: it thanks him, and remembers her no more") {
        g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
        const int attitude = rival.m_Attitude.tenths();
        rivals_week();
        // the headless game picks the first choice: "Sell her back"
        CHECK(scripting::answer_headless_dialogs() >= 1);
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(rival.m_Attitude.tenths() > attitude);
        CHECK(rival.m_LostGirls.empty());
        CHECK(rival.m_TakenGirls.empty());
    }
    SUBCASE("a game without a window keeps her if it is told to (bug 6 of the study)") {
        g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
        const int attitude = rival.m_Attitude.tenths();
        {
            scripting::cHeadlessPick keep("Keep her");
            rivals_week();
            REQUIRE(rivals().buyback_pending());
            CHECK(scripting::answer_headless_dialogs() >= 1);
        }
        CHECK_FALSE(rivals().buyback_pending());
        CHECK(rival.m_Girls.find_by_id(id) == nullptr);
        CHECK(g_Game->dungeon().GetGirlByID(id) != nullptr);
        // (the week's drift toward 0 came before the answer)
        CHECK(rival.m_Attitude.tenths() == attitude - 300);
        CHECK(rival.m_BoughtBack.empty());
    }
}

TEST_CASE("rival kidnapping: a rival buys the same girl back only once (bug 3 of the study)") {
    g_Dice.seed(408u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    const std::uint64_t id = house.Plain->GetID();
    const std::string name = house.Plain->FullName();
    auto calm = [&]() {
        rival.m_LastHitWeek = -1;
        rival.m_Stance = EStance::EXPANSION;
        rival.m_Attitude.change(-rival.m_Attitude.points(), "test");
    };

    // his men take her, the rival asks for her, and he sells her back
    CHECK_FALSE(rivals().bought_back(rival, *house.Plain));
    auto taken = rivals().girl_captured(rival, *house.Plain);
    REQUIRE(taken);
    g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
    calm();
    rivals_week();
    REQUIRE(rivals().buyback_pending());
    CHECK(rivals().buyback_text().find("it will not ask again. If you sell her, it will not buy her a second time.") !=
          std::string::npos);
    const long gold = g_Game->gold().ival();
    CHECK_FALSE(rivals().buyback_answer(true).empty());
    scripting::answer_headless_dialogs();
    sGirl* back = rival.m_Girls.find_by_id(id);
    REQUIRE(back);
    CHECK(g_Game->gold().ival() > gold);
    CHECK(rival.m_BoughtBack == std::vector<std::uint64_t>{id});
    CHECK(rivals().bought_back(rival, *back));

    // his men take her again: the rival takes it as hard as the first time, but it does not ask for her
    const int attitude = rival.m_Attitude.tenths();
    taken = rivals().girl_captured(rival, *back);
    REQUIRE(taken);
    CHECK(rival.m_Attitude.tenths() == attitude + 10 * poaching::CAPTURED);
    CHECK(rival.m_HitGirls);
    CHECK(rival.m_LostGirls.empty());
    CHECK(rival.m_TakenGirls.empty());
    g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
    calm();
    const long gold_after = g_Game->gold().ival();
    for (int i = 0; i < 2 * poaching::BUYBACK_WEEKS + 2; ++i) {
        pass_weeks(1);
        rivals_week();
        CHECK_FALSE(rivals().buyback_pending());
    }
    scripting::answer_headless_dialogs();
    CHECK(g_Game->dungeon().GetGirlByID(id) != nullptr);
    CHECK(g_Game->gold().ival() == gold_after);

    // another girl of the house it still asks for
    const std::uint64_t other = house.Pride->GetID();
    taken = rivals().girl_captured(rival, *house.Pride);
    REQUIRE(taken);
    CHECK(rival.m_LostGirls == std::vector<std::uint64_t>{other});
    CHECK(rival.m_TakenGirls == std::vector<std::uint64_t>{other});

    // and it remembers through a save whom it paid for
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    cRival* loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_BoughtBack == std::vector<std::uint64_t>{id});
    CHECK(loaded->m_LostGirls == std::vector<std::uint64_t>{other});
}

TEST_CASE("rival kidnapping: a girl who came for an offer is kept for 5 of its attitude, as before") {
    g_Dice.seed(406u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    fill(rival);
    // (of grade C: a rival sends away a free girl who does not earn her room)
    sGirl& girl = rival_girl(rival, false, 3);
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int worth = std::max(1, g_Game->tariff().slave_buy_price(girl));
    g_Game->gold().misc_credit(10.0 * worth);
    // he courts her for three weeks, and she comes
    REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
    for (int i = 0; i < poaching::COURT_WEEKS; ++i) rivals_week();
    REQUIRE(game.brothel->girls().find_by_id(id) != nullptr);
    CHECK(rival.m_LostGirls == std::vector<std::uint64_t>{id});
    CHECK(rival.m_TakenGirls.empty());
    rival.m_LastHitWeek = -1;
    rival.m_Stance = EStance::EXPANSION;
    rival.m_Attitude.change(-rival.m_Attitude.points(), "test");
    rivals_week();
    REQUIRE(rivals().buyback_pending());
    CHECK(rivals().buyback_text().find("will take it badly (its attitude falls by 5)") != std::string::npos);
    const int attitude = rival.m_Attitude.tenths();
    CHECK(rivals().buyback_answer(false) == rival.m_Name + " takes it badly. " + name +
                                            " is yours for good: it will not ask again.");
    CHECK(rival.m_Attitude.tenths() == attitude - 50);
    scripting::answer_headless_dialogs();
}

TEST_CASE("rival kidnapping: the break-ins and the girls taken are saved, and an older save loads") {
    g_Dice.seed(407u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::SALON);
    rival.m_LostGirls = {11, 22, 33};
    rival.m_TakenGirls = {22, 33};
    rival.m_RaidWeeks = {3, 5};
    cRival& fresh = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS, "brothel_3");
    fresh.m_LostGirls = {44};

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    cRival* loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_LostGirls == std::vector<std::uint64_t>{11, 22, 33});
    CHECK(loaded->m_TakenGirls == std::vector<std::uint64_t>{22, 33});
    CHECK(loaded->m_RaidWeeks == std::vector<int>{3, 5});
    cRival* loaded_fresh = rivals().rival_on("brothel_3");
    REQUIRE(loaded_fresh);
    CHECK(loaded_fresh->m_LostGirls == std::vector<std::uint64_t>{44});
    CHECK(loaded_fresh->m_TakenGirls.empty());
    CHECK(loaded_fresh->m_RaidWeeks.empty());

    // a save from before the study: the girls it lost are asked back as before, and no house is on its guard
    auto* saved = root->FirstChildElement("Rival_Manager")->FirstChildElement("Rivals");
    REQUIRE(saved);
    int stripped = 0;
    for (auto* el = saved->FirstChildElement("Rival"); el; el = el->NextSiblingElement("Rival")) {
        if (el->Attribute("TakenGirls")) ++stripped;
        el->DeleteAttribute("TakenGirls");
        el->DeleteAttribute("RaidWeeks");
    }
    CHECK(stripped == 1);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_LostGirls == std::vector<std::uint64_t>{11, 22, 33});
    CHECK(loaded->m_TakenGirls.empty());
    CHECK(loaded->m_RaidWeeks.empty());
    CHECK(poaching::alarm(*loaded) == 0);
}

TEST_CASE("rival kidnapping: the rival forgets the oldest girl it lost, also among those taken by force") {
    g_Dice.seed(408u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    std::vector<std::uint64_t> ids;
    for (int i = 0; i < 12; ++i) {
        sGirl& girl = rival_girl(rival, true, 2);
        ids.push_back(girl.GetID());
        auto taken = rivals().girl_captured(rival, girl);
        REQUIRE(taken);
        g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
    }
    // it remembers ten
    CHECK(rival.m_LostGirls.size() == 10);
    CHECK(rival.m_TakenGirls == rival.m_LostGirls);
    CHECK(rival.m_LostGirls.front() == ids[2]);
}

TEST_CASE("rival kidnapping measurement: how often a gang gets through her guards" * doctest::skip()) {
    // A gang of 15 men with ten potions against the guards of a rival of power 30 (a rival of the first year) and 60,
    // 1000 break-ins each. One guard is the game before the study.
    const char* runs_env = std::getenv("RUNS");
    const int RUNS = runs_env ? std::atoi(runs_env) : 1000;
    g_Dice.seed(20261225u);
    test_game::sHeadlessGame game;
    for (int power : {30, 60}) {
        std::printf("\nguards of a rival of power %d: break-ins won in %%, and men left of 15 after a win\n", power);
        std::printf("skill of the gang   1 guard     2 guards    3 guards    4 guards    5 guards\n");
        for (int skill : {40, 55, 70, 85, 100}) {
            std::printf("%17d", skill);
            for (int guards = 1; guards <= 5; ++guards) {
                int won = 0, men = 0;
                for (int run = 0; run < RUNS; ++run) {
                    sGang gang = gang_of(15, skill);
                    bool through = true;
                    for (int i = 0; i < guards && through; ++i) {
                        sGang guard = gangs().GetTempGang(power);
                        guard.give_potions(10);
                        through = GangBrawl(gang, guard) == EFightResult::VICTORY;
                    }
                    if (through) {
                        ++won;
                        men += gang.m_Num;
                    }
                }
                std::printf("  %3d%% %4.1f ", 100 * won / RUNS, won ? (double)men / won : 0.0);
            }
            std::printf("\n");
        }
    }
}
