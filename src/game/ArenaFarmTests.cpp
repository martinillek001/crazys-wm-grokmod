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

// Stage 7 of the arena: the hearty food of the farm (Kitchen.h) and the fight of a prisoner for her freedom
// (FreedomFight.h). If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.

#include "doctest.h"
#include <deque>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include "ScriptedUI.h"
#include "ArenaKit.h"
#include "BuildingLinks.h"
#include "Factions.h"
#include "FreedomFight.h"
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "Kitchen.h"
#include "League.h"
#include "Transfers.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRng.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "screens/cGirlSheet.h"
#include "screens/cScreenBuildingSetup.h"
#include "screens/cScreenDungeon.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    using factions::EFaction;

    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }
    int church() { return g_Game->factions().standing(EFaction::CHURCH); }

    std::shared_ptr<sGirl> woman(int level, const std::string& name) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_Gladiator.Experience = 60;
        girl->m_Gladiator.Style = gladiators::SWORD;
        return girl;
    }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS job, int level = 60) {
        auto girl = woman(level, name);
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    void rested(sGirl& girl) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.m_Gladiator.HealedWeek = 0;
    }

    /// A game with a house, a brothel, an arena, a farm and a lot of gold.
    struct sFarmGame {
        sFarmGame() {
            g_Dice.seed(23);
            the_league().seed(23);
            g_Game->gold().misc_credit(500000);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{10, "The Pit", BuildingType::ARENA});
            farm = &g_Game->buildings().AddBuilding(BrothelCreationData{10, "Green Hill", BuildingType::FARM});
            arena->set_name("The Pit");
            store(0);
        }
        void store(int food) { g_Game->storage().add_to_food(food - g_Game->storage().food()); }

        std::shared_ptr<sGirl> prisoner(const std::string& name, int level = 60, int reason = DUNGEON_GIRLCAPTURED) {
            auto girl = woman(level, name);
            girl->set_stat(STAT_OBEDIENCE, 0);
            girl->set_stat(STAT_HAPPINESS, 30);
            g_Game->dungeon().AddGirl(girl, reason);
            return girl;
        }
        std::shared_ptr<sGirl> with_promise(const std::string& name, int level = 60) {
            auto girl = prisoner(name, level);
            freedom::promise(g_Game->dungeon(), *girl);
            REQUIRE(freedom::promised(*girl));
            return girl;
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cBuilding* arena = nullptr;
        cBuilding* farm = nullptr;
    };

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The hearty food
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena farm: the fighters eat after all the others, the strongest first") {
    sFarmGame game;
    auto best = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 90);
    auto good = hire(*game.arena, "Sela", JOB_FIGHTBEASTS, 60);
    auto weak = hire(*game.arena, "Ivy", JOB_FIGHTARENAGIRLS, 30);
    auto guard = hire(*game.arena, "Cleo", JOB_CITYGUARD, 95);
    auto farmer = hire(*game.farm, "Ada", JOB_FARMER, 50);
    const int common = kitchen::eaters() * kitchen::RATION;
    REQUIRE(kitchen::eaters() == 5);
    CHECK(kitchen::fighters() == 3);
    CHECK(kitchen::need() == common);

    // nobody has ordered it
    game.store(10000);
    kitchen::week();
    CHECK(g_Game->storage().food() == 10000 - common);
    CHECK_FALSE(kitchen::hearty(*best));

    game.farm->set_feeds_fighters(true);
    CHECK(kitchen::feeds_fighters());
    CHECK(kitchen::need() == common + 3 * kitchen::HEARTY);
    SUBCASE("enough for all") {
        game.farm->m_Produce[produce::FOOD] = 700;
        kitchen::week();
        CHECK(g_Game->storage().food() == 10000 - 2 * common - 3 * kitchen::HEARTY);
        for (const auto& girl : {best, good, weak}) CHECK(kitchen::hearty(*girl));
        CHECK_FALSE(kitchen::hearty(*guard));
        CHECK_FALSE(kitchen::hearty(*farmer));
        CHECK(game.farm->m_Given.Fighters == 3);
        // 700 were fresh, and the girls had eaten 400 of them before
        CHECK(game.farm->m_FoodEaten == common);
        CHECK(game.farm->m_Given.Hearty == 700 - common);
        CHECK(game.farm->own_use_worth() == kitchen::saves(common) + kitchen::worth(700 - common));
        CHECK(says(game.farm->m_Events, "3 fighters of your arena had hearty food, 720 units of it."));
        CHECK(links::last_week(*game.farm) == "It fed 5 girls last week and saved you 50 gold. 3 fighters had hearty food.");
        // it lasts for the next week
        g_Game->advance_date();
        CHECK(kitchen::hearty(*best));
        g_Game->advance_date();
        CHECK_FALSE(kitchen::hearty(*best));
    }
    SUBCASE("only enough for one") {
        game.store(common + 2 * kitchen::HEARTY - 1);
        kitchen::week();
        CHECK(kitchen::hearty(*best));
        CHECK_FALSE(kitchen::hearty(*good));
        CHECK_FALSE(kitchen::hearty(*weak));
        CHECK(g_Game->storage().food() == kitchen::HEARTY - 1);
        CHECK(says(game.farm->m_Events, "1 fighter of your arena had hearty food, 240 units of it, but your store did not have enough for 2 more."));
    }
    SUBCASE("nothing is bought for them") {
        game.store(common / 2);
        const auto gold = g_Game->gold().ival();
        kitchen::week();
        CHECK(g_Game->storage().food() == 0);
        CHECK_FALSE(kitchen::hearty(*best));
        CHECK(game.arena->m_FoodCost > 0);
        CHECK(g_Game->gold().ival() == gold);          // the buildings pay for the common food
        CHECK(game.farm->m_Given.Fighters == 0);
        CHECK(says(game.farm->m_Events, "There was no hearty food for the fighters of your arena: your store did not have enough for 3."));
    }
    SUBCASE("the undead and those who have ended their career do without") {
        best->gain_trait(traits::ZOMBIE);
        good->m_Gladiator.Retired = true;
        kitchen::week();
        CHECK(game.farm->m_Given.Fighters == 1);
        CHECK(kitchen::hearty(*weak));
    }
}

TEST_CASE("Arena farm: hearty food protects a fighter") {
    sFarmGame game;
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 60);
    const double won = gladiators::wound_chance(*girl, true), lost = gladiators::wound_chance(*girl, false);
    const auto bruises = [&] {
        int health = 0;
        for (int i = 0; i < 4000; ++i) {
            rested(*girl);
            gladiators::sResult result;
            result.Won = i % 2;
            result.Style = gladiators::SWORD;
            gladiators::suffer(*girl, result);
            if (!result.Wounded) health += 100 - girl->health();
        }
        return health / 4000.0;
    };
    const double before = bruises();
    girl->m_Gladiator.FedWeek = week_now();
    CHECK(gladiators::wound_chance(*girl, true) == doctest::Approx(won * kitchen::LESS_HURT));
    CHECK(gladiators::wound_chance(*girl, false) == doctest::Approx(lost * kitchen::LESS_HURT));
    CHECK(bruises() == doctest::Approx(before * kitchen::LESS_HURT).epsilon(0.05));

    // and makes her a little stronger, with weapons and with magic
    for (const auto style : {gladiators::SWORD, gladiators::ICE}) {
        girl->m_Gladiator.Style = style;
        rested(*girl);
        girl->m_Gladiator.FedWeek = -1;
        const double hungry = gladiators::strength(*girl).total();
        CHECK(gladiators::strength(*girl).text().find("food") == std::string::npos);
        girl->m_Gladiator.FedWeek = week_now();
        CHECK(gladiators::strength(*girl).total() == doctest::Approx(hungry + kitchen::STRENGTH));
        CHECK(gladiators::strength(*girl).text().find(" + 2 food") != std::string::npos);
    }
}

TEST_CASE("Arena farm: the order of the hearty food and what is left of it are saved") {
    sFarmGame game;
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 60);
    game.farm->set_feeds_fighters(true);
    game.farm->m_Given.Fighters = 1;
    game.farm->m_Given.Hearty = 240;
    girl->m_Gladiator.FedWeek = 7;
    girl->m_Gladiator.FreedomFrom = 0;
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertEndChild(el);
    game.farm->save_xml(*el);
    cBuilding& other = g_Game->buildings().AddBuilding(BrothelCreationData{10, "Red Hill", BuildingType::FARM});
    CHECK_FALSE(other.feeds_fighters());
    other.load_xml(*el);
    CHECK(other.feeds_fighters());
    CHECK(other.m_Given.Fighters == 1);
    CHECK(other.m_Given.Hearty == 240);
    // no other building feeds anybody
    game.arena->set_feeds_fighters(true);
    CHECK_FALSE(game.arena->feeds_fighters());

    auto* her = doc.NewElement("Girl");
    doc.InsertEndChild(her);
    girl->m_Gladiator.save(*her);
    sGladiator loaded;
    loaded.load(*her);
    CHECK(loaded.FedWeek == 7);
    CHECK(loaded.FreedomFrom == 0);
    auto* nobody = doc.NewElement("Girl");
    doc.InsertEndChild(nobody);
    sGladiator{}.save(*nobody);
    loaded.load(*nobody);
    CHECK(loaded.FedWeek == -1);
    CHECK(loaded.FreedomFrom == -1);
}

TEST_CASE("Arena farm: a week of the game with hearty food") {
    sFarmGame game;
    auto girl = hire(*game.arena, "Mira", JOB_FIGHTARENAGIRLS, 80);
    game.farm->set_feeds_fighters(true);
    game.store(5000);
    g_Game->NextWeek();
    CHECK(kitchen::hearty(*girl));
    CHECK(g_Game->storage().food() <= 5000 - kitchen::RATION - kitchen::HEARTY);
    game.farm->set_feeds_fighters(false);
    g_Game->NextWeek();
    CHECK_FALSE(kitchen::hearty(*girl));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The fight for her freedom
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena dungeon: to whom the player can promise her freedom") {
    sFarmGame game;
    auto girl = game.prisoner("Mira");
    CHECK(freedom::why_not(*girl).empty());
    SUBCASE("a slave, too") {
        girl->set_slave();
        CHECK(freedom::why_not(*girl).empty());
    }
    SUBCASE("no room") {
        while (game.arena->free_rooms() > 0) hire(*game.arena, "Ada", JOB_RESTING);
        CHECK(freedom::why_not(*girl) == "Your arena has no free room.");
        CHECK(freedom::promise(g_Game->dungeon(), *girl) == "Your arena has no free room.");
        CHECK(g_Game->dungeon().GetNumGirls() == 1);
        CHECK_FALSE(freedom::promised(*girl));
    }
    SUBCASE("a daughter") {
        girl->gain_trait(traits::YOUR_DAUGHTER);
        CHECK(freedom::why_not(*girl) == "She is your daughter.");
    }
    SUBCASE("the end of a career") {
        girl->m_Gladiator.Retired = true;
        CHECK(freedom::why_not(*girl) == "She has ended her career in the arena.");
    }
    SUBCASE("a broken word") {
        the_league().transfers().broke_word();
        CHECK(freedom::why_not(*girl) == "You have broken your word, and the prisoners know it. None of them believes you for 52 weeks more.");
        for (int i = 0; i < 51; ++i) g_Game->advance_date();
        CHECK(freedom::why_not(*girl).find("for 1 week more.") != std::string::npos);
        g_Game->advance_date();
        CHECK(freedom::why_not(*girl).empty());
    }
}

TEST_CASE("Arena dungeon: without an arena nobody fights for her freedom") {
    const test_game::sNames names;
    test_game::sHeadlessGame game;
    auto girl = woman(60, "Mira");
    CHECK(freedom::why_not(*girl) == "You have no arena.");
}

TEST_CASE("Arena dungeon: she never refuses a fight, but everything else") {
    sFarmGame game;
    auto girl = game.prisoner("Mira", 20);
    const auto& fight = *g_Game->job_manager().get_job(JOB_FIGHTARENAGIRLS);
    CHECK(fight.EstimateRefuseChance(*girl) > 50);
    girl->m_Gladiator.Wins = 3;
    CHECK(freedom::promise(g_Game->dungeon(), *girl) == "Mira Hale fights for her freedom in The Pit. After 6 wins over other women you decide whether you keep your word.");
    CHECK(g_Game->dungeon().GetNumGirls() == 0);
    CHECK(girl->m_Building == game.arena);
    CHECK(girl->m_NightJob == JOB_FIGHTARENAGIRLS);
    CHECK(girl->house() == 100);
    CHECK(girl->happiness() == 30 + freedom::HOPE_HAPPINESS);
    CHECK(freedom::wins(*girl) == 0);
    CHECK(freedom::status(*girl) == "She fights for her freedom: 0 of 6 wins.");
    CHECK(fight.EstimateRefuseChance(*girl) == 0);
    CHECK(g_Game->job_manager().get_job(JOB_WHOREBROTHEL)->EstimateRefuseChance(*girl) > 50);
    CHECK(the_league().why_not_retire(*girl) != "");

    for (int i = 0; i < 12; ++i) {
        rested(*girl);
        girl->set_stat(STAT_OBEDIENCE, 0);
        girl->m_Gladiator.FreedomFrom = girl->m_Gladiator.Wins;      // she must not win yet
        const bool cup = the_league().cup_week();
        const int fights = girl->m_Gladiator.Wins + girl->m_Gladiator.Losses;
        g_Game->NextWeek();
        CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses >= fights + !cup);
    }
}

TEST_CASE("Arena dungeon: what counts, and who comes to see it") {
    sFarmGame game;
    auto girl = game.with_promise("Mira", 90);
    CHECK(links::last_week(*game.arena) == "Mira Hale fights for her freedom: 0 of 6 wins.");
    const double usual = gladiators::appeal(*girl) / (1 + freedom::CROWD);
    girl->m_Gladiator.Wins += 5;
    CHECK(freedom::status(*girl) == "She fights for her freedom: 5 of 6 wins.");
    CHECK(gladiators::appeal(*girl) == doctest::Approx(usual * (1 + freedom::CROWD_LAST)));
    sArenaOpponent weak;
    weak.Name = "A rat";
    weak.Style = gladiators::SWORD;
    weak.Skills = 1;
    for (int i = 0; i < 10; ++i) {
        rested(*girl);
        gladiators::fight(*girl, weak, true);           // a beast
    }
    CHECK(girl->m_Gladiator.Wins > 5);
    CHECK(freedom::wins(*girl) == 5);
    CHECK(freedom::text().empty());
    auto other = game.with_promise("Sela", 60);
    CHECK(links::last_week(*game.arena) == "2 women fight for their freedom. Mira Hale has 5 of 6 wins.");
    while (freedom::wins(*girl) < 6) {
        rested(*girl);
        gladiators::fight(*girl, weak, false);
    }
    freedom::forget(*other);
    CHECK(gladiators::appeal(*other) < gladiators::appeal(*girl));
    CHECK(freedom::text().rfind("Mira Hale has won 6 fights in your arena", 0) == 0);
}

TEST_CASE("Arena dungeon: the player keeps his word") {
    for (const bool slave : {false, true}) for (const bool stays : {false, true}) {
        CAPTURE(slave);
        CAPTURE(stays);
        sFarmGame game;
        auto girl = game.prisoner("Mira", 70);
        if (slave) girl->set_slave();
        girl->m_Victim.Tortures = 2;
        freedom::promise(g_Game->dungeon(), *girl);
        the_league().fighters();
        g_Game->NextWeek();
        rested(*girl);
        const auto* fighter = the_league().find(*girl);
        REQUIRE(fighter);
        const int id = fighter->Id;
        CHECK(the_league().transfers().text(*fighter).find("\nShe fights for her freedom: ") != std::string::npos);
        girl->m_Gladiator.Wins = girl->m_Gladiator.FreedomFrom + freedom::WINS;
        const int liked = church(), love = girl->pclove(), fame = girl->fame();
        const int chance = the_league().transfers().stay_chance(*girl);
        CHECK(chance >= transfers::CHANCE_LEAST);
        CHECK(chance <= transfers::CHANCE_MOST);
        CHECK(chance >= the_league().transfers().chance(*fighter) + freedom::CHANCE_KEPT + love / freedom::CHANCE_LOVE - 1);

        // the dice decide whether she stays
        std::string end;
        for (int seed = 1;; ++seed) {
            REQUIRE(seed < 200);
            g_Dice.seed(seed);
            if (g_Dice.percent(chance) != stays) continue;
            g_Dice.seed(seed);
            break;
        }
        test_game::cScriptedUI ui(std::deque<int>{0});
        {
            test_game::sScopedUI scoped(ui);
            freedom::ask();
            ui.answer_all();
        }
        CHECK(ui.said("Mira Hale has won 6 fights in your arena"));
        CHECK(ui.said("The chance that she stays with you for good is about " + std::to_string(chance) + " %"));
        REQUIRE(ui.offered.size() == 1);
        CHECK(ui.offered.front() == std::vector<std::string>{"Keep your word: she is free", "Break it: she stays yours"});
        CHECK(freedom::text().empty());
        CHECK(church() == liked + factions::FREEING_CHURCH);
        CHECK_FALSE(girl->is_slave());
        CHECK_FALSE(freedom::promised(*girl));
        CHECK_FALSE(girl->m_Victim.any());
        CHECK(girl->pclove() == std::min(100, love + 35));
        CHECK(girl->fame() == fame + freedom::FAME);
        CHECK(girl->house() == (stays ? freedom::LOYAL_HOUSE : 60));
        CHECK(the_league().transfers().mistrust() == 0);
        const auto* now = the_league().find(id);
        REQUIRE(now);
        if (stays) {
            CHECK(ui.said("she stays with you for good"));
            CHECK(girl->m_Building == game.arena);
            CHECK(the_league().transfers().contracted(*girl));
            CHECK(the_league().transfers().loyal(*girl));
            CHECK(the_league().transfers().why_no_contract(*now) == "She stays with you without a contract.");
            CHECK(the_league().transfers().text(*now).find("she stays with you for good") != std::string::npos);
            CHECK(test_game::sheet(*girl, "Freedom") == "Won, and loyal to you");
            girl->set_stat(STAT_OBEDIENCE, 0);
            CHECK(g_Game->job_manager().get_job(JOB_FIGHTARENAGIRLS)->EstimateRefuseChance(*girl) == 0);
            // no rival lures her and no contract ends, and it is saved
            tinyxml2::XMLDocument doc;
            auto* el = doc.NewElement("League");
            doc.InsertEndChild(el);
            the_league().save(*el);
            the_league().load(el);
            for (int i = 0; i < 40; ++i) the_league().transfers().week(week_now() + i);
            CHECK(the_league().transfers().loyal(*girl));
            CHECK(girl->m_Building == game.arena);
            // but in the dungeon it is over
            g_Game->dungeon().AddGirl(game.arena->remove_girl(girl.get()), DUNGEON_GIRLWHIM);
            CHECK_FALSE(the_league().transfers().loyal(*girl));
            CHECK(the_league().transfers().mistrust() == 0);
        } else {
            CHECK(ui.said("she will not forget that you kept your word"));
            CHECK(game.arena->num_girls() == 0);
            CHECK(the_league().owner(*now) == league::EOwner::FREE);
            CHECK(now->Terms.KeptWeek == week_now());
            CHECK(the_league().transfers().text(*now).find("You kept your word and set her free") != std::string::npos);
            // she comes back more easily, for half a year
            const int remembers = the_league().transfers().chance(*now);
            tinyxml2::XMLDocument doc;
            auto* el = doc.NewElement("League");
            doc.InsertEndChild(el);
            the_league().save(*el);
            the_league().load(el);
            CHECK(the_league().find(id)->Terms.KeptWeek == week_now());
            for (int i = 0; i < transfers::CONTRACT_WEEKS; ++i) g_Game->advance_date();
            CHECK(the_league().transfers().chance(*the_league().find(id)) == remembers - freedom::CHANCE_KEPT);
        }
    }
}

TEST_CASE("Arena dungeon: the player breaks his word") {
    sFarmGame game;
    auto girl = game.with_promise("Mira", 80);
    auto other = game.with_promise("Sela", 60);
    auto third = hire(*game.arena, "Ada", JOB_FIGHTARENAGIRLS);
    for (const auto& one : {girl, other}) {
        one->set_stat(STAT_OBEDIENCE, 60);
        one->set_stat(STAT_HAPPINESS, 80);
        one->set_stat(STAT_PCLOVE, 40);
    }
    girl->m_Gladiator.Wins += freedom::WINS;
    const int liked = church();
    SUBCASE("after her sixth win") {
        test_game::cScriptedUI ui(std::deque<int>{1});
        test_game::sScopedUI scoped(ui);
        freedom::ask();
        ui.answer_all();
        CHECK(ui.said("looks at you for a long time and says nothing"));
        CHECK(girl->house() == 100);
        CHECK(girl->m_Building == game.arena);
    }
    SUBCASE("he throws her back into the dungeon") {
        g_Game->dungeon().AddGirl(game.arena->remove_girl(girl.get()), DUNGEON_GIRLWHIM);
        CHECK(g_Game->dungeon().GetNumGirls() == 1);
    }
    SUBCASE("he sells her") {
        girl->set_slave();
        const int price = the_league().transfers().sale_prices({girl.get()}).front();
        const auto gold = g_Game->gold().ival();
        cGirls::SellSlaves({girl.get()});
        CHECK(game.arena->num_girls() == 2);
        CHECK(g_Game->gold().ival() == gold + price);
        CHECK(game.game.sink->has_message_containing("You have promised Mira Hale her freedom for 6 wins, and you have broken your word."));
    }
    CHECK_FALSE(freedom::promised(*girl));
    CHECK(freedom::text().empty());
    CHECK(girl->happiness() == 80 + freedom::BROKEN_HAPPINESS);
    CHECK(girl->obedience() == 60 + freedom::BROKEN_OBEDIENCE);
    CHECK(girl->pclove() == 40 + freedom::BROKEN_LOVE);
    CHECK(church() == liked + freedom::BROKEN_CHURCH);
    CHECK(the_league().transfers().mistrust() == 52);
    // the other one fights on, but she has heard of it
    CHECK(freedom::promised(*other));
    CHECK(other->happiness() == 80 + freedom::BROKEN_HAPPINESS / freedom::OTHERS_PART);
    CHECK(other->obedience() == 60 + freedom::BROKEN_OBEDIENCE / freedom::OTHERS_PART);
    CHECK(says(other->GetEvents(), "She heard that you did not keep your word to Mira Hale."));
    CHECK(third->happiness() == 100);
}

TEST_CASE("Arena dungeon: a promise that does not matter any more") {
    sFarmGame game;
    auto girl = game.with_promise("Mira", 80);
    const int liked = church();
    SUBCASE("the player lets her go") {
        cGirls::FireGirls({girl.get()});
        CHECK(game.arena->num_girls() == 0);
        CHECK(church() == liked);
    }
    SUBCASE("he sets the slave free before") {
        girl->set_slave();
        cGirls::FreeGirls({girl.get()}, false);
        CHECK(girl->m_Building == game.arena);
        CHECK(church() == liked + factions::FREEING_CHURCH);
        CHECK(girl->house() < 100);
    }
    SUBCASE("she runs away") {
        girl->run_away();
        CHECK(church() == liked);
    }
    CHECK_FALSE(freedom::promised(*girl));
    CHECK(the_league().transfers().mistrust() == 0);
}

TEST_CASE("Arena dungeon: several women win their freedom in the same week") {
    sFarmGame game;
    std::vector<std::shared_ptr<sGirl>> girls;
    for (const char* name : {"Mira", "Sela", "Ivy"}) {
        girls.push_back(game.with_promise(name, 60));
        girls.back()->m_Gladiator.Wins += freedom::WINS + 1;
    }
    test_game::cScriptedUI ui({0, 1, 0});
    test_game::sScopedUI scoped(ui);
    freedom::ask();
    ui.answer_all();
    CHECK(ui.offered.size() == 3);
    for (const auto& girl : girls) CHECK_FALSE(freedom::promised(*girl));
    CHECK(the_league().transfers().mistrust() == 52);
}

TEST_CASE("Arena dungeon: six wins in the game") {
    sFarmGame game;
    auto girl = game.with_promise("Mira", 90);
    test_game::cScriptedUI ui(std::deque<int>{0});
    test_game::sScopedUI scoped(ui);
    int weeks = 0, income = 0;
    while (freedom::promised(*girl) && weeks < 60) {
        rested(*girl);
        girl->m_Gladiator.Experience = 80;
        g_Game->NextWeek();
        ui.answer_all();
        ++weeks;
    }
    CHECK(weeks >= freedom::WINS);
    CHECK(weeks < 25);
    CHECK(ui.said("Mira Hale has won 6 fights in your arena"));
    CHECK(ui.said("You take the collar off Mira Hale"));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena farm: the setup of the farm and the dungeon") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(23);
        g_Dice.seed(23);
        g_Game->gold().misc_credit(500000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
        auto& farm = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Green Hill", BuildingType::FARM});
        ui.open(std::make_shared<cScreenBuildingSetup>(), farm);
        CHECK(ui.text("EquipmentInfo") == "You have no fighters in an arena who could eat it.");
        for (const char* name : {"Wilhelmina", "Hippolyta", "Mira"}) hire(arena, name, JOB_FIGHTARENAGIRLS, 70);
        ui.screen->init(false);
        CHECK_FALSE(ui.widget("HeartyFoodToggle")->IsHidden());
        CHECK(ui.text("EquipmentInfo").find("It costs 240 units more for each fighter, worth 24 gold at the market: 720 for all 3.") == 0);
        ui.check_texts({"ClassInfo", "EquipmentInfo", "HeartyFoodToggle", "AutoSellToggle"});
        ui.click("HeartyFoodToggle");
        CHECK(farm.feeds_fighters());
        ui.save("farm_setup");
        window_manager().SetActiveBuilding(&arena);
        ui.screen->init(false);
        CHECK(ui.widget("HeartyFoodToggle")->IsHidden());

        auto prisoner = woman(60, "Sable");
        g_Game->dungeon().AddGirl(prisoner, DUNGEON_GIRLCAPTURED);
        auto second = woman(40, "Nell");
        g_Game->dungeon().AddGirl(second, DUNGEON_GIRLKIDNAPPED);
        auto dungeon = std::make_shared<cScreenDungeon>();
        ui.open(dungeon, arena);
        cUIWidget* button = ui.widget("FreedomButton");
        dungeon->SetSelectedItemInList(dungeon->list_id(), 0, true);
        CHECK_FALSE(button->IsDisabled());
        CHECK(button->GetTooltipBody().find("she is free after 6 wins over other women") != std::string::npos);
        CHECK(button->GetTooltipBody().size() <= 180);
        ui.save("dungeon_freedom");
        ui.click("FreedomButton");
        CHECK(g_Game->dungeon().GetNumGirls() == 1);
        CHECK(freedom::promised(*prisoner));
        prisoner->m_Gladiator.Wins += 2;
        prisoner->m_Gladiator.FedWeek = week_now();
        CHECK(test_game::sheet(*prisoner, "Freedom") == "2 of 6 wins");
        CHECK(test_game::sheet(*prisoner, "Food") == "Hearty");
        g_Game->league().transfers().broke_word();
        dungeon->SetSelectedItemInList(dungeon->list_id(), 0, true);
        CHECK(button->IsDisabled());
        CHECK(button->GetTooltipBody().find("None of them believes you") != std::string::npos);
    }
}
