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

// Stage 5c of the rebuild: girls change hands between the player and the rivals (Poaching.h). The player buys a
// rival's slave, lures a free girl away with an offer, or sends a gang for her; a rival lures away an unhappy free girl
// of the player (with a week's warning), takes a slave of his in revenge, or a cautious one buys back a girl it lost.

#include <algorithm>
#include <cstdlib>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Establishment.h"
#include "Poaching.h"
#include "Bodyguard.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "RivalGirls.h"
#include "gang_missions.h"
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "scripting.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"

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

    void rivals_week() { rivals().Update(gangs().businesses()); }

    /// The next week: the date moves on, and the rival still wants revenge for the player's blow.
    void next_revenge_week(cRival& rival) {
        g_Game->advance_date();
        rival.m_LastHitWeek = static_cast<int>(g_Game->get_weeks_played());
        rivals_week();
    }

    int week() { return static_cast<int>(g_Game->get_weeks_played()); }

    int messages_with(const std::string& text) {
        int count = 0;
        const auto& events = rivals().GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) ++count;
        }
        return count;
    }

    std::shared_ptr<sGirl> new_girl(bool slave) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        REQUIRE(girl);
        if (slave) girl->set_slave();
        else girl->remove_status(STATUS_SLAVE);
        girl->set_stat(STAT_HEALTH, 100);
        // these two move her happiness by a point now and then, whatever changes it
        girl->lose_trait(traits::PESSIMIST, false);
        girl->lose_trait(traits::OPTIMIST, false);
        return girl;
    }

    /// Better at the work of a whore until she earns her room in a house of this class.
    void make_earner(sGirl& girl, EClass c, bool may_lose_traits = true) {
        for (int i = 0; i < 20 && rival_girls::net_income(girl, c) <= 0; ++i) {
            for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX}) {
                girl.set_skill(skill, std::min(100, girl.get_skill(skill) + 5));
            }
            for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) {
                girl.set_stat(stat, std::min(100, girl.get_stat(stat) + 5));
            }
        }
        if (rival_girls::net_income(girl, c) <= 0 && may_lose_traits) {
            // a trait like Dependent keeps her from it for good: then she earns it without her traits
            std::vector<std::string> names;
            for (const auto* trait : girl.raw_traits().get_active_traits()) names.push_back(trait->name());
            for (const auto& name : names) girl.lose_trait(name.c_str(), false);
            make_earner(girl, c, false);
        }
        REQUIRE(rival_girls::net_income(girl, c) > 0);
    }

    /// A girl of the player in his brothel, with this happiness.
    sGirl& player_girl(test_game::sHeadlessGame& game, bool slave, int happiness) {
        auto girl = new_girl(slave);
        girl->set_default_house_percent();
        girl->set_stat(STAT_HAPPINESS, happiness);
        sGirl& ref = *girl;
        game.brothel->add_girl(std::move(girl));
        return ref;
    }

    /// A girl of the rival, as she would come to it.
    sGirl& rival_girl(cRival& rival, bool slave) {
        auto girl = new_girl(slave);
        poaching::welcome(*girl, rival.m_Class);
        sGirl& ref = *girl;
        rivals().give_girl(rival, std::move(girl));
        return ref;
    }

    /// A rival with no girls and no gangs, so that only what a test does happens.
    cRival& quiet_rival(EClass c, ECharacter character, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, 50000, 0, 0, 0);
        rival.m_Character = character;
        return rival;
    }

    bool with_rival(const cRival& rival, std::uint64_t id) { return rival.m_Girls.find_by_id(id) != nullptr; }

    bool in_brothel(test_game::sHeadlessGame& game, std::uint64_t id) {
        for (int i = 0; i < (int)game.brothel->girls().num(); ++i) {
            if (game.brothel->girls().get_girl(i)->GetID() == id) return true;
        }
        return false;
    }

    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.give_potions(10);
        return gang;
    }

    /// A player's gang on guard, as strong as `strong`.
    sGang& guard(bool strong) {
        auto gang = std::make_unique<sGang>(strong ? strong_gang() : sGang("Weak Guard"));
        if (!strong) {
            gang->m_Num = 1;
            for (int& skill : gang->m_Skills) skill = 1;
            for (int& stat : gang->m_Stats) stat = 1;
        }
        gang->m_MissionID = MISS_GUARDING;
        sGang& ref = *gang;
        gangs().AddGang(std::move(gang));
        return ref;
    }
}

TEST_CASE("poaching: how happy a girl is with a rival") {
    g_Dice.seed(71u);
    test_game::sHeadlessGame game;
    auto girl = new_girl(false);
    girl->house(poaching::RIVAL_HOUSE_PERCENT);
    // the better the house, the happier its girls
    CHECK(poaching::content_target(*girl, EClass::DIVE) == 40);
    CHECK(poaching::content_target(*girl, EClass::TOWNHOUSE) == 55);
    CHECK(poaching::content_target(*girl, EClass::SALON) == 70);
    // a smaller share of her earnings makes her happier, a slave is less happy
    girl->house(40);
    CHECK(poaching::content_target(*girl, EClass::DIVE) == 50);
    girl->set_slave();
    CHECK(poaching::content_target(*girl, EClass::SALON) == 60);

    // her happiness moves toward it, a few points a week
    girl->set_stat(STAT_HAPPINESS, 100);
    poaching::content_week(*girl, EClass::SALON);
    CHECK(girl->happiness() == 100 - poaching::CONTENT_STEP);
    girl->set_stat(STAT_HAPPINESS, 58);
    poaching::content_week(*girl, EClass::SALON);
    CHECK(girl->happiness() == 60);
    poaching::content_week(*girl, EClass::SALON);
    CHECK(girl->happiness() == 60);

    // a new girl of a rival starts content, with its share of her earnings
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::CAUTIOUS);
    sGirl& free_girl = rival_girl(rival, false);
    CHECK(free_girl.house() == poaching::RIVAL_HOUSE_PERCENT);
    CHECK(free_girl.happiness() == 55);
    auto made = rival_girls::new_girl(EClass::DIVE, false);
    REQUIRE(made);
    CHECK(made->happiness() == 40);
}

TEST_CASE("poaching: the player buys a rival's slave") {
    g_Dice.seed(72u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::CAUTIOUS);
    // a house sells a girl only if half of its rooms stay taken (the rules of a purchase: RivalPurchaseTests.cpp)
    rival.m_Rooms = 4;
    sGirl& slave = rival_girl(rival, true);
    sGirl& free_girl = rival_girl(rival, false);
    rival_girl(rival, true);
    const int worth = std::max(1, g_Game->tariff().slave_buy_price(slave));
    const int price = poaching::sale_price(rival, slave);
    CHECK(price >= worth * poaching::PRICE_NEUTRAL / 100);

    // a hostile rival sells nothing, and says so
    rival.m_Attitude.change(-80, "test");
    REQUIRE(rival.m_Attitude.tier() <= factions::ETier::HOSTILE);
    CHECK(poaching::sale_price(rival, slave) == -1);
    CHECK(rivals().why_not_buy_girl(rival, slave, game.brothel).find("hostile") != std::string::npos);
    rival.m_Attitude.change(80, "test");
    REQUIRE(rival.m_Attitude.tier() == factions::ETier::NEUTRAL);

    // a free girl is not for sale, and the player needs gold and a room
    CHECK(poaching::sale_price(rival, free_girl) == -1);
    CHECK(rivals().why_not_buy_girl(rival, free_girl, game.brothel) == "She is free: make her an offer.");
    CHECK_FALSE(rivals().why_not_buy_girl(rival, slave, nullptr).empty());
    g_Game->gold().misc_debit((double)g_Game->gold().ival());
    CHECK(rivals().why_not_buy_girl(rival, slave, game.brothel).find("more gold") != std::string::npos);
    g_Game->gold().misc_credit((double)price + 100);
    REQUIRE(rivals().why_not_buy_girl(rival, slave, game.brothel).empty());

    // she is his: the rival has the gold and thinks less of him; it does not want her back
    const std::uint64_t id = slave.GetID();
    const long gold = g_Game->gold().ival();
    const int rival_gold = rival.m_Gold;
    const int attitude = rival.m_Attitude.tenths();
    const int costs = poaching::sale_attitude(rival, slave);
    CHECK(costs <= poaching::BOUGHT);
    const std::string text = rivals().buy_girl(rival, slave, *game.brothel);
    CHECK(text.find("You bought") != std::string::npos);
    CHECK(in_brothel(game, id));
    CHECK_FALSE(with_rival(rival, id));
    CHECK(g_Game->gold().ival() == gold - price);
    CHECK(rival.m_Gold == rival_gold + price);
    CHECK(rival.m_Attitude.tenths() == attitude + 10 * costs);
    CHECK(rival.m_LostGirls.empty());
}

// The player's offer to a free girl is a courtship of three weeks now: see RivalCourtTests.cpp.

TEST_CASE("poaching: the player's gang takes a girl from a rival's house") {
    g_Dice.seed(74u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS);
    rival.m_Power = 1;
    sGirl& girl = rival_girl(rival, false);
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    cMissionCaptureRivalGirl mission;

    SUBCASE("it fights the guard of the house and brings her to the dungeon") {
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, name);
        CHECK(gang.m_MissionID == MISS_CAPTURE_RIVAL_GIRL);
        const int dungeon = g_Game->dungeon().GetNumGirls();
        const int attitude = rival.m_Attitude.tenths();
        const int cost = poaching::capture_attitude(rival, girl);
        CHECK(cost <= poaching::CAPTURED);
        CHECK(mission.run(gang));
        CHECK_FALSE(with_rival(rival, id));
        CHECK(g_Game->dungeon().GetNumGirls() == dungeon + 1);
        sDungeonGirl* prisoner = g_Game->dungeon().GetGirlByID(id);
        REQUIRE(prisoner);
        CHECK(prisoner->m_Girl->has_active_trait(traits::KIDNAPPED));
        // a blow to the rival (a vengeful one twice as much; the rules of a kidnapping: RivalKidnapTests.cpp)
        CHECK(rival.m_Attitude.tenths() == attitude + 10 * cost);
        CHECK(rival.m_LastHitWeek == week());
        CHECK(rival.m_HitGirls);
        CHECK(rival.m_LostGirls == std::vector<std::uint64_t>{id});
        // the gang is back on guard, with no target
        CHECK(gang.m_MissionID == MISS_GUARDING);
        CHECK(gang.m_TargetGirl == 0);
    }
    SUBCASE("she is gone: the gang goes back to guarding") {
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, name);
        rivals().lose_girls(rival, rival.num_girls());
        CHECK_FALSE(mission.run(gang));
        CHECK(gang.m_MissionID == MISS_GUARDING);
    }
    SUBCASE("the player gave the rival his word") {
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, name);
        rival.m_Relation = ERivalRelation::TRUCE;
        REQUIRE(cRivalManager::spared(rival));
        CHECK_FALSE(mission.run(gang));
        CHECK(with_rival(rival, id));
        CHECK(gang.m_MissionID == MISS_GUARDING);
    }
    SUBCASE("another mission forgets her") {
        sGang gang = strong_gang();
        gangs().SendForGirl(gang, "brothel_2", id, name);
        gangs().SetMission(gang, MISS_TRAINING);
        CHECK(gang.m_TargetGirl == 0);
        CHECK(gang.m_TargetName.empty());
    }
}

TEST_CASE("poaching: a rival lures away an unhappy free girl of the player, with a week's warning") {
    g_Dice.seed(75u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::PREDATORY);
    // past the first weeks, in which the rivals leave the player alone: it takes revenge for a blow
    rivals().player_took(rival, districts::EDistrict::ROSE_STREET);
    rival.m_NumGangs = 0;
    sGirl& unhappy = player_girl(game, false, 20);
    make_earner(unhappy, rival.m_Class);
    sGirl& happy = player_girl(game, false, 60);
    sGirl& slave = player_girl(game, true, 10);
    const std::uint64_t id = unhappy.GetID();

    rivals_week();
    REQUIRE(rival.m_Stance == EStance::REVENGE);
    // it chose the unhappy free girl, not the happy one nor the slave, and warned the player
    CHECK(rival.m_PoachGirl == id);
    CHECK(messages_with(rival.m_Name + " has made " + unhappy.FullName() + " an offer") == 1);

    SUBCASE("she leaves at the end of the next week") {
        const int share_then = rival.m_PoachHouse;
        next_revenge_week(rival);
        CHECK_FALSE(in_brothel(game, id));
        REQUIRE(with_rival(rival, id));
        // the rival takes 10 points less of her earnings than the player did
        CHECK(rival.m_Girls.find_by_id(id)->house() ==
              std::max(poaching::MIN_RIVAL_HOUSE_PERCENT, share_then - poaching::LOWER_SHARE));
        CHECK(messages_with("left Test Brothel for " + rival.m_Name) == 1);
        CHECK(in_brothel(game, happy.GetID()));
        CHECK(in_brothel(game, slave.GetID()));
    }
    SUBCASE("a smaller share of her earnings keeps her") {
        unhappy.house(unhappy.house() - poaching::LOWER_SHARE);
        next_revenge_week(rival);
        CHECK(in_brothel(game, id));
        CHECK(messages_with("turned down the offer of " + rival.m_Name) == 1);
    }
    SUBCASE("so does making her happier") {
        unhappy.set_stat(STAT_HAPPINESS, poaching::UNHAPPY_BELOW);
        next_revenge_week(rival);
        CHECK(in_brothel(game, id));
    }
    SUBCASE("it makes no other offer for four weeks") {
        next_revenge_week(rival);
        REQUIRE_FALSE(in_brothel(game, id));
        sGirl& next = player_girl(game, false, 10);
        make_earner(next, rival.m_Class);
        next_revenge_week(rival);
        next_revenge_week(rival);
        CHECK(rival.m_PoachGirl == 0);
        next_revenge_week(rival);
        CHECK(rival.m_PoachGirl == next.GetID());
    }
}

TEST_CASE("poaching: a rival hurt by the player's raids on its girls takes one of his slaves") {
    g_Dice.seed(78u);     // she has to win the first of the meetings below, which is about an even chance
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::DIVE, ECharacter::VENGEFUL);
    sGirl& girl = rival_girl(rival, false);
    // the player's gang took one of its girls
    auto taken = rivals().girl_captured(rival, girl);
    REQUIRE(taken);
    sGirl& slave = player_girl(game, true, 50);
    make_earner(slave, rival.m_Class);      // it would sell a girl who earns it nothing in the same week
    const std::uint64_t id = slave.GetID();

    SUBCASE("no guard: they take her") {
        rival.m_NumGangs = 1;
        rivals_week();
        REQUIRE(rival.m_Stance == EStance::REVENGE);
        CHECK_FALSE(in_brothel(game, id));
        CHECK(with_rival(rival, id));
        CHECK(messages_with("came for your slaves, and you had no guard") == 1);
    }
    SUBCASE("a strong guard drives them off") {
        guard(true);
        rival.m_NumGangs = 1;
        rival.m_Power = 1;
        rivals_week();
        CHECK(in_brothel(game, id));
        CHECK(messages_with("They drive them off.") == 1);
    }
    SUBCASE("a bodyguard stands in their way, and nobody takes her") {
        slave.m_DayJob = slave.m_NightJob = JOB_RESTING;
        auto guarding = new_girl(true);
        for (SKILLS skill : {SKILL_COMBAT, SKILL_MAGIC}) guarding->set_skill_direct(skill, 60);
        for (STATS stat : {STAT_CONSTITUTION, STAT_AGILITY, STAT_STRENGTH, STAT_CONFIDENCE, STAT_SPIRIT, STAT_OBEDIENCE}) guarding->set_stat(stat, 80);
        cBuilding& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
        const std::uint64_t guard_id = guarding->GetID();
        house.add_girl(guarding);
        guarding->m_DayJob = guarding->m_NightJob = JOB_BODYGUARD;
        int stopped = 0, beaten = 0;
        for (int i = 0; i < 40 && in_brothel(game, id); ++i) {
            guarding->set_stat(STAT_HEALTH, 100);
            rival.m_NumGangs = 1;
            next_revenge_week(rival);
            const bool ran = messages_with("was there before them, and they ran.") == 1;
            stopped += ran;
            beaten += messages_with("fought them, but there were too many. She is hurt. They took ");
            CHECK(in_brothel(game, id) == ran);
            CHECK((guarding->health() == 100) == ran);
        }
        CHECK(beaten == 1);
        CHECK(stopped >= 1);
        CHECK(house.girls().find_by_id(guard_id) != nullptr);
        // without another slave they do not come for her
        rival.m_NumGangs = 1;
        next_revenge_week(rival);
        CHECK(messages_with("came for your slaves") == 0);
        CHECK(house.girls().find_by_id(guard_id) != nullptr);
    }
    SUBCASE("after another blow it goes for his business again") {
        rivals().player_took(rival, districts::EDistrict::ROSE_STREET);
        CHECK_FALSE(rival.m_HitGirls);
    }
}

TEST_CASE("rivals: who beats the guards of the player does as much harm as who meets none, and a bodyguard saves the gold") {
    g_Dice.seed(78u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000);
    cRival& rival = quiet_rival(EClass::DIVE, ECharacter::VENGEFUL);
    rival.m_Power = 5;
    bool with_guard = false;
    SUBCASE("beaten guards") { with_guard = true; }
    SUBCASE("no guards") {}
    int raids = 0;
    for (int i = 0; i < 60 && raids < 5; ++i) {
        districts::Counts mine{};
        for (auto district : districts::ALL) districts::at(mine, district) = 10;
        gangs().set_businesses(mine);
        while (!gangs().GetPlayerGangs().empty()) gangs().RemoveGang(gangs().GetPlayerGangs().front().get());
        if (with_guard) guard(false);
        rival.m_NumGangs = 1;
        rivals().player_sabotaged(rival, false);
        const long gold = g_Game->gold().ival();
        next_revenge_week(rival);
        CHECK(messages_with("destroy 0") == 0);
        CHECK(messages_with("attacks..") == 0);
        if (messages_with(with_guard ? "Your men are defeated." : "You have no guards") == 0 || messages_with("They destroy ") == 0) continue;
        ++raids;
        const int lost = 10 * static_cast<int>(districts::COUNT) - districts::total(gangs().businesses());
        CHECK(lost >= 1);
        CHECK(lost <= 3);
        CHECK(messages_with("They get away with ") == 1);
        CHECK(g_Game->gold().ival() < gold);
    }
    CHECK(raids == 5);

    // the same with a bodyguard: they rob him only if they beat her
    auto guarding = new_girl(true);
    cBuilding& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
    house.add_girl(guarding);
    guarding->m_DayJob = guarding->m_NightJob = JOB_BODYGUARD;
    int saved = 0, robbed = 0;
    for (int i = 0; i < 200 && (saved == 0 || robbed == 0); ++i) {
        guarding->set_stat(STAT_HEALTH, 100);
        while (!gangs().GetPlayerGangs().empty()) gangs().RemoveGang(gangs().GetPlayerGangs().front().get());
        rival.m_NumGangs = 1;
        rivals().player_sabotaged(rival, false);
        const long gold = g_Game->gold().ival();
        next_revenge_week(rival);
        if (messages_with("they got none of your gold.") > 0) {
            ++saved;
            CHECK(messages_with("They get away with ") == 0);
            CHECK(g_Game->gold().ival() == gold);
        } else if (messages_with("She is hurt.") > 0) {
            ++robbed;
            CHECK(messages_with("They get away with ") == 1);
        }
    }
    CHECK(saved > 0);
    CHECK(robbed > 0);
}

TEST_CASE("poaching: a cautious rival buys back a girl it lost") {
    g_Dice.seed(77u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::CAUTIOUS);
    sGirl& girl = rival_girl(rival, false);
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    auto taken = rivals().girl_captured(rival, girl);
    REQUIRE(taken);
    // it calms down, it is not at war
    rival.m_LastHitWeek = -1;
    rival.m_Stance = EStance::EXPANSION;

    SUBCASE("she is in the dungeon; the player sells her back") {
        g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
        const int price = std::max(1, g_Game->tariff().slave_buy_price(*g_Game->dungeon().GetGirlByID(id)->m_Girl));
        const long gold = g_Game->gold().ival();
        const int attitude = rival.m_Attitude.tenths();
        rivals_week();
        // the headless game picks the first choice: "Sell her back"
        CHECK(scripting::answer_headless_dialogs() >= 1);
        CHECK_FALSE(rivals().buyback_pending());
        CHECK(with_rival(rival, id));
        CHECK(g_Game->dungeon().GetGirlByID(id) == nullptr);
        CHECK(g_Game->gold().ival() == gold + price);
        CHECK(rival.m_Attitude.tenths() >= attitude + 10 * poaching::BUYBACK_THANKS - 10);
        CHECK(rival.m_LostGirls.empty());
        CHECK(game.sink->has_message_containing("goes back to " + rival.m_Name));
    }
    SUBCASE("she works for the player; he keeps her") {
        taken->set_default_house_percent();
        game.brothel->add_girl(std::move(taken));
        rivals_week();
        REQUIRE(rivals().buyback_pending());
        CHECK(rivals().buyback_text().find("wants " + name + " back") != std::string::npos);
        // his men took her by force: keeping her is an insult
        CHECK(rivals().buyback_text().find("will take it as an insult") != std::string::npos);
        const int attitude = rival.m_Attitude.tenths();
        CHECK(rivals().buyback_answer(false) == rival.m_Name + " takes it as an insult. " + name +
                                                " is yours for good: it will not ask again.");
        CHECK(in_brothel(game, id));
        CHECK(rival.m_LostGirls.empty());
        // worse than before, and it does not ask again
        CHECK(rival.m_Attitude.tenths() <= attitude + 10 * poaching::KEPT_CAPTIVE + 10);
        for (int w = 0; w < 3 * poaching::BUYBACK_WEEKS; ++w) {
            g_Game->advance_date();
            rivals_week();
            CHECK_FALSE(rivals().buyback_pending());
        }
        scripting::answer_headless_dialogs();
    }
    SUBCASE("a vengeful rival does not ask") {
        rival.m_Character = ECharacter::VENGEFUL;
        g_Game->dungeon().AddGirl(std::move(taken), DUNGEON_GIRLKIDNAPPED);
        rivals_week();
        CHECK_FALSE(rivals().buyback_pending());
    }
}

TEST_CASE("poaching: what changes hands is saved") {
    g_Dice.seed(78u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::SALON, ECharacter::CAUTIOUS);
    rival.m_HitGirls = true;
    rival.m_CourtGirl = 98765432109876ull;
    rival.m_CourtWeeks = 2;
    rival.m_CourtAsks = 900;
    rival.m_CourtPaid = 600;
    rival.m_CourtShare = 45;
    rival.m_CourtAnswered = true;
    rival.m_CourtTarget = "The Golden Rose";
    rival.m_PoachGirl = 12345678901234ull;
    rival.m_PoachWeek = 4;
    rival.m_PoachHouse = 70;
    rival.m_LostGirls = {11, 22, 33};
    rival.m_BuybackWeek = 5;

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    cRival* loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_HitGirls);
    CHECK(loaded->m_CourtGirl == 98765432109876ull);
    CHECK(loaded->m_CourtWeeks == 2);
    CHECK(loaded->m_CourtAsks == 900);
    CHECK(loaded->m_CourtPaid == 600);
    CHECK(loaded->m_CourtShare == 45);
    CHECK(loaded->m_CourtAnswered);
    CHECK(loaded->m_CourtTarget == "The Golden Rose");
    CHECK(loaded->m_PoachGirl == 12345678901234ull);
    CHECK(loaded->m_PoachWeek == 4);
    CHECK(loaded->m_PoachHouse == 70);
    CHECK(loaded->m_LostGirls == std::vector<std::uint64_t>{11, 22, 33});
    CHECK(loaded->m_BuybackWeek == 5);

    // the girl a gang goes for
    sGang gang("Raiders");
    gangs().SendForGirl(gang, "brothel_2", 987654321ull, "Ada Vane");
    tinyxml2::XMLDocument gang_doc;
    auto* gang_root = gang_doc.NewElement("Root");
    gang_doc.InsertEndChild(gang_root);
    gang.SaveGangXML(*gang_root);
    sGang back;
    REQUIRE(back.LoadGangXML(*gang_root->FirstChildElement()));
    CHECK(back.m_MissionID == MISS_CAPTURE_RIVAL_GIRL);
    CHECK(back.m_TargetLot == "brothel_2");
    CHECK(back.m_TargetGirl == 987654321ull);
    CHECK(back.m_TargetName == "Ada Vane");
}

TEST_CASE("poaching: in whole weeks, an unhappy free girl leaves within four weeks and a happy one stays") {
    g_Dice.seed(79u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::PREDATORY);
    rivals().player_took(rival, districts::EDistrict::ROSE_STREET);
    // the player takes all she earns and she cleans: she stays unhappy; she would earn her room with the rival
    sGirl& unhappy = player_girl(game, false, 25);
    unhappy.house(100);
    unhappy.m_DayJob = unhappy.m_NightJob = JOB_CLEANING;
    make_earner(unhappy, rival.m_Class);
    // she keeps all she earns: she stays happy
    sGirl& happy = player_girl(game, false, 100);
    happy.house(0);
    const std::uint64_t unhappy_id = unhappy.GetID(), happy_id = happy.GetID();
    int left_in = -1;
    for (int w = 1; w <= 8; ++w) {
        // it still wants revenge, and has no gangs to send
        rival.m_LastHitWeek = week();
        rival.m_NumGangs = 0;
        g_Game->NextWeek();
        scripting::answer_headless_dialogs();
        if (left_in < 0 && with_rival(rival, unhappy_id)) left_in = w;
        // she stays as unhappy as she was (some girls cheer up even at this work, by their traits)
        if (sGirl* still_unhappy = game.brothel->girls().find_by_id(unhappy_id)) still_unhappy->set_stat(STAT_HAPPINESS, 25);
        sGirl* still = game.brothel->girls().find_by_id(happy_id);
        REQUIRE(still);
        INFO("week " << w);
        CHECK(still->happiness() >= 60);
    }
    CHECK(left_in > 0);
    CHECK(left_in <= 4);
    CHECK(in_brothel(game, happy_id));
}

TEST_CASE("stage 5c measurement: girls changing hands in a year" * doctest::skip()) {
    const char* runs_env = std::getenv("RUNS");
    const char* weeks_env = std::getenv("WEEKS");
    const char* raid_env = std::getenv("RAID");     // the player's gang takes a girl of the weakest rival every RAID weeks
    const int RUNS = runs_env ? std::atoi(runs_env) : 8, WEEKS = weeks_env ? std::atoi(weeks_env) : 52;
    const int RAID = raid_env ? std::atoi(raid_env) : 0;
    const char* house_env = std::getenv("HOUSE");   // the player's share of his free girls' earnings
    const int HOUSE = house_env ? std::atoi(house_env) : -1;
    double offers = 0, lured = 0, kept = 0, slaves_taken = 0, buybacks = 0, raids = 0, unhappy_weeks = 0, gold = 0;
    for (int run = 0; run < RUNS; ++run) {
        g_Dice.seed(7919u * (run + 1));
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(200000);
        rivals().CreateStartingRivals();
        // ten free girls and five slaves, whores at night
        for (int i = 0; i < 15; ++i) {
            sGirl& girl = player_girl(game, i >= 10, 60);
            girl.m_DayJob = JOB_RESTING;
            girl.m_NightJob = JOB_WHOREBROTHEL;
            if (HOUSE >= 0 && !girl.is_slave()) girl.house(HOUSE);
        }
        guard(false);
        cMissionCaptureRivalGirl mission;
        for (int w = 1; w <= WEEKS; ++w) {
            if (RAID > 0 && w % RAID == 0) {
                cRival* weakest = nullptr;
                for (auto& r : rivals().GetRivals()) {
                    if (!r->is_defeated() && r->num_girls() > 0 && (!weakest || r->m_Power < weakest->m_Power))
                        weakest = r.get();
                }
                if (weakest) {
                    sGang gang = strong_gang();
                    sGirl* target = weakest->m_Girls.get_girl(0);
                    gangs().SendForGirl(gang, weakest->m_Lot, target->GetID(), target->FullName());
                    if (mission.run(gang)) raids += 1;
                }
            }
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
            offers += messages_with("an offer to work for it");
            lured += messages_with(", who offered her a bigger share");
            kept += messages_with("and stays with you");
            slaves_taken += messages_with("They took ");
            buybacks += messages_with("goes back to");
            int unhappy = 0;
            for (int i = 0; i < (int)game.brothel->girls().num(); ++i) {
                const sGirl* girl = game.brothel->girls().get_girl(i);
                if (!girl->is_slave() && girl->happiness() < poaching::UNHAPPY_BELOW) ++unhappy;
            }
            unhappy_weeks += unhappy;
        }
        gold += g_Game->gold().ival();
    }
    MESSAGE("a year (", WEEKS, " weeks, raid every ", RAID, ", house ", HOUSE, "): offers ", offers / RUNS, ", girls lured away ",
            lured / RUNS, ", girls who stayed ", kept / RUNS, ", slaves taken ", slaves_taken / RUNS, ", girls sold back ",
            buybacks / RUNS, ", raids ", raids / RUNS, ", unhappy free girls on average ", unhappy_weeks / RUNS / WEEKS,
            ", gold ", static_cast<long>(gold / RUNS));
}
