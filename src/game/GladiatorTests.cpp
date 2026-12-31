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


// Stage 2 of the arena: eight styles, experience, a winner in every fight and wounds instead of deaths (Gladiators.h).
// The city guard, whose lost fights end with a wound too, is of stage B6 of the proposal of 26 December.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <numeric>
#include <tinyxml2.h>
#include "Gladiators.h"
#include "League.h"
#include "Outfits.h"
#include "cGirlGangFight.h"
#include "cGold.h"
#include "cInventory.h"
#include "Inventory.h"
#include "cRng.h"
#include "IGame.h"
#include "sStorage.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    using namespace gladiators;

    /// All her skills and stats are `level`.
    std::shared_ptr<sGirl> fighter(int level, int health = 100) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->set_stat(STAT_HEALTH, health);
        return girl;
    }

    sArenaOpponent someone(double skills, double experience = 0, int gear = 0, EStyle style = SWORD) {
        sArenaOpponent other;
        other.Name = "Kara Vale";
        other.Style = style;
        other.Skills = skills;
        other.Experience = experience;
        other.Gear = gear;
        return other;
    }

    cBuilding& new_arena() {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "Sands", BuildingType::ARENA});
    }

    bool says(const sGirl& girl, const std::string& text) {
        for (int i = 0; i < girl.GetEvents().GetNumEvents(); ++i) {
            if (girl.GetEvents().GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    /// Fit for work, whatever the last week did to her.
    void refresh(sGirl& girl, JOBS night) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RESTING;
        girl.m_NightJob = night;
    }
}

TEST_CASE("Gladiators: no style is better than the others from the start") {
    int weapons_against_magic = 0;
    for (int i = 0; i < NUM_STYLES; ++i) {
        CAPTURE(data(EStyle(i)).Name);
        int sum = 0;
        for (int j = 0; j < NUM_STYLES; ++j) {
            const int points = advantage(EStyle(i), EStyle(j));
            CHECK(points == -advantage(EStyle(j), EStyle(i)));
            CHECK(std::abs(points) <= 8);
            CHECK(reason(EStyle(i), EStyle(j)).empty() == (points < 8));
            sum += points;
            if (!data(EStyle(i)).Magic && data(EStyle(j)).Magic) weapons_against_magic += points;
        }
        CHECK(sum == 0);
    }
    CHECK(weapons_against_magic == 0);
    CHECK(advantage(NO_STYLE, ICE) == 0);
}

TEST_CASE("Gladiators: 10 more strength wins 64 of 100 fights, 20 more 76 and 30 more 85") {
    CHECK(win_chance(0) == doctest::Approx(0.5));
    CHECK(win_chance(10) == doctest::Approx(0.64).epsilon(0.01));
    CHECK(win_chance(20) == doctest::Approx(0.76).epsilon(0.01));
    CHECK(win_chance(30) == doctest::Approx(0.85).epsilon(0.01));
    CHECK(win_chance(-10) == doctest::Approx(1 - win_chance(10)));
    CHECK(percent_text(0.004) == "under 1 %");
    CHECK(percent_text(0.644) == "about 64 %");
}

TEST_CASE("Gladiators: her strength is what the player sees in parts") {
    test_game::sHeadlessGame game;
    auto girl = fighter(60);
    CHECK(skills(*girl, SWORD) == doctest::Approx(60));
    auto now = strength(*girl);
    CHECK(now.total() == doctest::Approx(30));          // a new girl uses half of what she can
    CHECK(now.text() == "30 skills");

    girl->m_Gladiator.Experience = 100;
    girl->m_Gladiator.Style = SWORD;
    CHECK(strength(*girl).total() == doctest::Approx(60));
    girl->m_Gladiator.Tactics = ALL_OUT;
    now = strength(*girl, someone(50, 0, 0, NET));
    CHECK(now.total() == doctest::Approx(68));
    CHECK(now.text() == "60 skills + 4 style + 4 tactics");
    girl->m_Gladiator.Tactics = CAREFUL;
    girl->set_stat(STAT_TIREDNESS, 80);
    now = strength(*girl, someone(50, 0, 0, ICE));
    CHECK(now.total() == doctest::Approx(42));
    CHECK(now.text() == "60 skills - 8 style - 4 tactics - 6 tired");

    // only a mage needs mana
    girl->set_stat(STAT_TIREDNESS, 0);
    girl->set_stat(STAT_MANA, 0);
    CHECK(strength(*girl).Tired == doctest::Approx(0));
    girl->m_Gladiator.Style = FIRE;
    CHECK(strength(*girl).Tired == doctest::Approx(10));
}

TEST_CASE("Gladiators: weapons and magic count the same, and her gear counts once") {
    test_game::sHeadlessGame game;
    auto warrior = fighter(70), mage = fighter(70);
    warrior->set_skill_direct(SKILL_MAGIC, 0);
    mage->set_skill_direct(SKILL_COMBAT, 0);
    CHECK_FALSE(data(style(*warrior)).Magic);
    CHECK(data(style(*mage)).Magic);
    CHECK(strength(*warrior).total() == doctest::Approx(strength(*mage).total()));

    auto* sword = g_Game->inventory_manager().GetItem("Long Sword");
    auto* staff = g_Game->inventory_manager().GetItem("Crystal Staff");
    REQUIRE(sword);
    REQUIRE(staff);
    warrior->add_item(sword);
    mage->add_item(staff);
    CHECK(gear(*warrior, SWORD).WeaponPoints == 4);
    CHECK(gear(*mage, ICE).WeaponPoints == 4);
    CHECK(gear(*warrior, SWORD).Weapon == sword);
    CHECK(gear(*warrior, ICE).WeaponPoints == 0);
    const double carried = strength(*warrior).total();
    REQUIRE(warrior->equip(sword, true));
    CHECK(warrior->combat() == 90);
    CHECK(skills(*warrior, SWORD) == doctest::Approx(70));
    CHECK(strength(*warrior).total() == doctest::Approx(carried));
}

TEST_CASE("Gladiators: a masterpiece needs experience") {
    test_game::sHeadlessGame game;
    auto* sword = g_Game->inventory_manager().GetItem("Excalibur");
    auto* armor = g_Game->inventory_manager().GetItem("Godward Shell");
    REQUIRE(sword);
    REQUIRE(armor);
    auto girl = fighter(60);
    girl->add_item(sword);
    girl->add_item(armor);
    girl->m_Gladiator.Experience = MASTER_FROM - 1;
    CHECK(gear(*girl, SWORD).WeaponPoints == 6);
    CHECK(gear(*girl, SWORD).ArmorPoints == 6);
    girl->m_Gladiator.Experience = MASTER_FROM;
    CHECK(gear(*girl, SWORD).WeaponPoints == 9);
    CHECK(gear(*girl, SWORD).ArmorPoints == 9);
}

TEST_CASE("Gladiators: experience takes a year or two, and an old Gladiatrix has some") {
    test_game::sHeadlessGame game;
    double known = 0;
    std::map<int, double> after;
    for (int week = 1; week <= 104; ++week) {
        known += (experience_gain(known, true, 0) + experience_gain(known, false, 0)) / 2;
        after[week] = known;
    }
    CHECK(after[13] == doctest::Approx(24).epsilon(0.1));
    CHECK(after[26] == doctest::Approx(42).epsilon(0.1));
    CHECK(after[52] == doctest::Approx(68).epsilon(0.1));
    CHECK(after[104] == doctest::Approx(94).epsilon(0.06));
    // a win teaches more than a defeat, and a stronger opponent more than a weaker one
    CHECK(experience_gain(20, true, 0) > experience_gain(20, false, 0));
    CHECK(experience_gain(20, true, 20) > experience_gain(20, true, -20));
    CHECK(experience_gain(20, false, -100) > 0);

    auto girl = fighter(60);
    CHECK(experience(*girl) == 0);
    girl->gain_trait(traits::GLADIATRIX);
    CHECK(experience(*girl) == GLADIATRIX_EXPERIENCE);

    // training alone does not make a veteran, not even with the trait it brings
    auto pupil = fighter(60);
    train(*pupil);
    pupil->gain_trait(traits::GLADIATRIX);
    CHECK(experience(*pupil) == doctest::Approx(TRAINING_STEP));
    for (int i = 0; i < 100; ++i) train(*pupil);
    CHECK(experience(*pupil) == doctest::Approx(TRAINING_LIMIT));
}

TEST_CASE("Gladiators: a doctore who was a great fighter teaches a quarter more") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto doctore = fighter(60), pupil = fighter(60);
    arena.add_girl(doctore);
    arena.add_girl(pupil);
    doctore->m_DayJob = doctore->m_NightJob = JOB_DOCTORE;
    doctore->m_Gladiator.Experience = DOCTORE_FROM;
    train(*pupil);
    CHECK(experience(*pupil) == doctest::Approx(TRAINING_STEP));
    doctore->m_Gladiator.Experience = DOCTORE_FROM + 5;
    train(*pupil);
    CHECK(experience(*pupil) == doctest::Approx(TRAINING_STEP * (2 + DOCTORE_BONUS)));
}

TEST_CASE("Gladiators: a new girl who can do everything does not beat the best") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto girl = fighter(90);
    girl->add_item(g_Game->inventory_manager().GetItem("Long Sword"));
    girl->add_item(g_Game->inventory_manager().GetItem("Chain Mail"));
    girl->m_Gladiator.Style = SWORD;
    CHECK(strength(*girl).total() == doctest::Approx(53));

    constexpr int FIGHTS = 4000;
    double wins[NUM_LEVELS] = {}, strongest = 0;
    for (int level = 0; level < NUM_LEVELS; ++level) {
        for (int i = 0; i < FIGHTS; ++i) {
            const auto other = draw_opponent(ELevel(level));
            wins[level] += win_chance(strength(*girl, other).total() - strength(other)) / FIGHTS;
            strongest = std::max(strongest, strength(other));
        }
    }
    CHECK(wins[BRONZE] == doctest::Approx(0.68).epsilon(0.05));
    CHECK(wins[SILVER] == doctest::Approx(0.42).epsilon(0.08));
    CHECK(wins[GOLD] < 0.25);
    CHECK(wins[NEWCOMER] > 0.75);

    // the 24 stars of the gold league are stronger still
    const auto against_the_stars = [&](sGirl& her) {
        auto& league = g_Game->league();
        double sum = 0;
        for (const auto* star : league.table(league::GOLD)) {
            const auto other = league.as_opponent(*star);
            strongest = std::max(strongest, strength(other));
            sum += win_chance(strength(her, other).total() - strength(other)) / league::PLACES[league::GOLD];
        }
        return sum;
    };
    CHECK(against_the_stars(*girl) < 0.11);
    CHECK(win_chance(53 - strongest) < 0.05);
    // two years later she is one of them
    girl->m_Gladiator.Experience = 95;
    CHECK(against_the_stars(*girl) > 0.4);
}

TEST_CASE("Gladiators: each style wins half of its fights") {
    g_Dice.seed(9);
    test_game::sHeadlessGame game;
    constexpr int FIGHTS = 3000;
    double weapons = 0, all[NUM_STYLES] = {};
    for (int i = 0; i < NUM_STYLES; ++i) {
        auto girl = fighter(60);
        girl->m_Gladiator.Experience = 50;
        girl->m_Gladiator.Style = i;
        for (int j = 0; j < FIGHTS; ++j) {
            const auto other = draw_opponent(j % 2 ? BRONZE : SILVER);
            all[i] += win_chance(strength(*girl, other).total() - strength(other)) / FIGHTS;
        }
        CAPTURE(data(EStyle(i)).Name);
        CHECK(all[i] > 0.42);
        CHECK(all[i] < 0.55);
        if (!data(EStyle(i)).Magic) weapons += all[i] / 4;
    }
    CHECK(*std::max_element(all, all + NUM_STYLES) - *std::min_element(all, all + NUM_STYLES) < 0.02);
    CHECK(weapons == doctest::Approx(std::accumulate(all + 4, all + 8, 0.0) / 4).epsilon(0.03));
}

TEST_CASE("Gladiators: every fight has a winner, and nobody dies") {
    g_Dice.seed(3);
    test_game::sHeadlessGame game;
    int wins = 0, wounds = 0;
    constexpr int FIGHTS = 4000;
    for (int i = 0; i < FIGHTS; ++i) {
        auto girl = fighter(50, 1 + i % 100);
        girl->m_Gladiator.Experience = 50;
        girl->m_Gladiator.Tactics = i % 3 - 1;
        const auto result = fight(*girl, someone(50, 50, 0, SWORD), i % 2 == 0);
        wins += result.Won;
        wounds += result.Wounded;
        REQUIRE_FALSE(girl->is_dead());
        REQUIRE(girl->health() > 0);
        REQUIRE(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == 1);
        REQUIRE(wounded(*girl) == result.Wounded);
        REQUIRE(experience(*girl) > 50);
    }
    CHECK(wins > FIGHTS / 3);
    CHECK(wins < FIGHTS * 2 / 3);
    CHECK(wounds > 0);
}

TEST_CASE("Gladiators: tactics, plates and armor change the risk of a wound") {
    test_game::sHeadlessGame game;
    auto girl = fighter(60);
    girl->m_Gladiator.Style = SWORD;
    const double usual = wound_chance(*girl, false);
    CHECK(wound_chance(*girl, true) < usual);
    girl->m_Gladiator.Tactics = ALL_OUT;
    CHECK(wound_chance(*girl, false) == doctest::Approx(3 * usual));
    girl->m_Gladiator.Tactics = CAREFUL;
    CHECK(wound_chance(*girl, false) == doctest::Approx(usual / 3));
    girl->m_Gladiator.Tactics = NORMAL;
    girl->m_Gladiator.Style = IRONCLAD;
    CHECK(wound_chance(*girl, false) == doctest::Approx(usual / 2));
    girl->m_Gladiator.Style = SWORD;
    girl->add_item(g_Game->inventory_manager().GetItem("Chain Mail"));
    CHECK(wound_chance(*girl, false) == doctest::Approx(usual * (100 - outfits::ARMOR_PERCENT) / 100));
}

TEST_CASE("Gladiators: the player chooses her style, and a fighter learns a new one for four weeks") {
    test_game::sHeadlessGame game;
    auto girl = fighter(50);
    girl->set_stat(STAT_STRENGTH, 90);
    girl->set_stat(STAT_SPIRIT, 80);
    CHECK((suggested(*girl) == IRONCLAD || suggested(*girl) == BERSERKER));
    // it is her name that decides between the two, not how many girls there were before her
    for (int i = 0; i < 2; ++i) {
        auto twin = fighter(50);
        twin->set_stat(STAT_STRENGTH, 90);
        twin->set_stat(STAT_SPIRIT, 80);
        CHECK(suggested(*twin) == suggested(*girl));
    }
    girl->set_skill_direct(SKILL_MAGIC, 90);
    CHECK(data(suggested(*girl)).Magic);

    // before her first fight she just takes it
    choose_style(*girl, NET);
    CHECK(style(*girl) == NET);
    CHECK(girl->m_Gladiator.NewStyle == NO_STYLE);

    girl->m_Gladiator.Experience = 10;
    choose_style(*girl, FIRE);
    CHECK(style(*girl) == NET);
    for (int week = 0; week < LEARN_WEEKS; ++week) {
        CHECK(girl->m_Gladiator.NewStyle == FIRE);
        const bool done = practise_style(*girl);
        CHECK(done == (week == LEARN_WEEKS - 1));
        CHECK_FALSE(practise_style(*girl));     // a week counts once
        g_Game->NextWeek();
    }
    CHECK(style(*girl) == FIRE);
    CHECK(girl->m_Gladiator.NewStyle == NO_STYLE);

    // her own style ends the learning
    choose_style(*girl, ICE);
    CHECK(girl->m_Gladiator.NewStyle == ICE);
    choose_style(*girl, FIRE);
    CHECK(girl->m_Gladiator.NewStyle == NO_STYLE);
}

TEST_CASE("Gladiators: her next opponent waits for her, and looking at her changes no dice") {
    test_game::sHeadlessGame game;
    auto girl = fighter(60);
    g_Dice.seed(77);
    const int expected = g_Dice.random(1000000);
    g_Dice.seed(77);
    const auto first = opponent(*girl);
    const auto look = outlook(*girl, JOB_FIGHTARENAGIRLS);
    outlook(*girl, JOB_FIGHTBEASTS);
    CHECK(g_Dice.random(1000000) == expected);
    CHECK(look.Wins > 0);
    CHECK(look.Wins < 1);
    // new armor or tactics do not bring another one
    girl->m_Gladiator.Tactics = ALL_OUT;
    CHECK(opponent(*girl).Name == first.Name);
    CHECK(opponent(*girl).Skills == first.Skills);
    CHECK(outlook(*girl, JOB_FIGHTARENAGIRLS).Wins > look.Wins);
    CHECK(is_fight(JOB_FIGHTARENAGIRLS));
    CHECK(is_fight(JOB_FIGHTBEASTS));
    CHECK_FALSE(is_fight(JOB_CITYGUARD));
    CHECK_FALSE(is_fight(JOB_FIGHTTRAIN));
}

TEST_CASE("Gladiators: the save keeps everything, and an old save starts anew") {
    test_game::sHeadlessGame game;
    auto save = [](sGirl& girl) {
        auto doc = std::make_unique<tinyxml2::XMLDocument>();
        doc->InsertEndChild(doc->NewElement("Root"));
        girl.SaveGirlXML(*doc->RootElement());
        return doc;
    };
    auto girl = fighter(60);
    CHECK(save(*girl)->RootElement()->FirstChildElement("Girl")->FirstChildElement("Gladiator") == nullptr);

    auto& her = girl->m_Gladiator;
    settle(*girl);
    her.Experience = 41.5;
    her.Style = WARD;
    choose_style(*girl, BERSERKER);
    her.StyleWeeks = 3;
    her.Tactics = CAREFUL;
    her.HealedWeek = 12;
    her.Wins = 7;
    her.Losses = 5;
    her.Opponent = someone(63.25, 44.5, 11, ILLUSION);
    her.Opponent.Free = true;
    her.Opponent.Week = 9;
    const auto doc = save(*girl);
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(doc->RootElement()->FirstChildElement("Girl")));
    const auto& back = loaded.m_Gladiator;
    CHECK(back.Experience == doctest::Approx(41.5));
    CHECK(back.Style == WARD);
    CHECK(back.NewStyle == BERSERKER);
    CHECK(back.StyleWeeks == 3);
    CHECK(back.Tactics == CAREFUL);
    CHECK(back.HealedWeek == 12);
    CHECK(back.Wins == 7);
    CHECK(back.Losses == 5);
    CHECK(back.Opponent.Name == "Kara Vale");
    CHECK(back.Opponent.Style == ILLUSION);
    CHECK(back.Opponent.Skills == doctest::Approx(63.25));
    CHECK(back.Opponent.Experience == doctest::Approx(44.5));
    CHECK(back.Opponent.Gear == 11);
    CHECK(back.Opponent.Free);
    CHECK(back.Opponent.Week == 9);

    // an old save knows nothing of this
    auto old = fighter(60);
    old->gain_trait(traits::GLADIATRIX);
    const auto old_doc = save(*old);
    sGirl veteran(false);
    REQUIRE(veteran.LoadGirlXML(old_doc->RootElement()->FirstChildElement("Girl")));
    CHECK(experience(veteran) == GLADIATRIX_EXPERIENCE);
    CHECK(style(veteran) == suggested(veteran));
}

TEST_CASE("Arena: weeks of fights without a draw, a death or a wrong sum") {
    g_Dice.seed(21);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 8; ++i) {
        girls.push_back(fighter(35 + 8 * i));
        girls.back()->SetName("Girl" + std::to_string(i), "", "Hale");
        arena.add_girl(girls.back());
    }
    int fights = 0, wounds = 0, healing = 0;
    for (int week = 0; week < 30; ++week) {
        g_Game->storage().add_to_beasts(10);
        for (int i = 0; i < 8; ++i) refresh(*girls[i], i % 2 ? JOB_FIGHTARENAGIRLS : JOB_FIGHTBEASTS);
        // in its last week the season has the big tournament instead of a round
        const bool cup = g_Game->league().cup_week();
        std::vector<int> before;
        std::vector<bool> could;
        for (auto& girl : girls) {
            before.push_back(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses);
            could.push_back(!wounded(*girl));
        }
        g_Game->NextWeek();
        for (int i = 0; i < 8; ++i) {
            CAPTURE(week);
            CAPTURE(i);
            auto& girl = *girls[i];
            REQUIRE_FALSE(girl.is_dead());
            CHECK_FALSE(says(girl, "draw."));
            const int fought = girl.m_Gladiator.Wins + girl.m_Gladiator.Losses - before[i];
            const bool tournament = cup && i % 2;
            CHECK(fought <= (tournament ? league::CUP_ROUNDS : 1));
            fights += fought;
            if (fought && !tournament) {
                CHECK(says(girl, "drew in "));
                CHECK(says(girl, "She had "));
            }
            if (says(girl, "She was wounded.")) ++wounds;
            // a wound keeps her out
            if (!could[i]) {
                CHECK(fought == 0);
                CHECK(says(girl, "before her wound has closed"));
                ++healing;
            }
        }
    }
    CHECK(fights > 180);
    CHECK(wounds > 0);
    // two weeks each, but for those of the last weeks
    CHECK(healing <= 2 * wounds);
    CHECK(healing >= 2 * wounds - 4);
    for (auto& girl : girls) CHECK(experience(*girl) > 5);
}

TEST_CASE("Arena: a fight teaches a warrior and a mage the same, each what her style needs") {
    g_Dice.seed(23);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    std::map<EStyle, std::shared_ptr<sGirl>> girls;
    for (const EStyle style : {SWORD, IRONCLAD, FIRE, ICE}) {
        girls[style] = fighter(50);
        girls[style]->SetName(data(style).Id, "", "Hale");
        girls[style]->m_Gladiator.Style = style;
        arena.add_girl(girls[style]);
    }
    for (int week = 0; week < 40; ++week) {
        for (auto& [style, girl] : girls) refresh(*girl, JOB_FIGHTARENAGIRLS);
        g_Game->NextWeek();
    }
    for (auto& [style, girl] : girls) {
        CAPTURE(data(style).Id);
        const SKILLS main = data(style).Magic ? SKILL_MAGIC : SKILL_COMBAT, other = data(style).Magic ? SKILL_COMBAT : SKILL_MAGIC;
        CHECK(girl->get_base_skill(main) >= 68);
        CHECK(girl->get_base_skill(main) <= 86);
        CHECK(girl->get_base_skill(other) <= 52);
        CHECK(girl->get_base_stat(data(style).First) >= 50);
    }
    // nobody learns from a night without a fight
    auto& wounded = *girls[SWORD];
    refresh(wounded, JOB_FIGHTARENAGIRLS);
    wounded.m_Gladiator.HealedWeek = static_cast<int>(g_Game->get_weeks_played()) + 3;
    const int combat = wounded.get_base_skill(SKILL_COMBAT);
    g_Game->NextWeek();
    CHECK(wounded.get_base_skill(SKILL_COMBAT) == combat);
}

TEST_CASE("Arena: a fighter in a bad state is sent home") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(60);
    arena.add_girl(girl);
    refresh(*girl, JOB_FIGHTARENAGIRLS);
    girl->m_DayJob = JOB_FIGHTTRAIN;        // a day of rest would heal her enough
    girl->set_stat(STAT_HEALTH, 3);
    g_Game->NextWeek();
    CHECK(says(*girl, "in no state to fight"));
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == 0);
    CHECK_FALSE(girl->is_dead());
}

namespace {
    /// The beaten opponent as a girl of the player, wherever she lives.
    sGirl* kara() {
        sGirl* found = nullptr;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) { if (girl.FullName() == "Kara Vale") found = &girl; });
        }
        return found;
    }

    /// One fight of the strongest girl against this one, who has just come.
    void meet(sGirl& girl, sArenaOpponent other) {
        refresh(girl, JOB_FIGHTARENAGIRLS);
        girl.m_Gladiator.HealedWeek = 0;
        other.Week = (int)g_Game->get_weeks_played();
        girl.m_Gladiator.Opponent = other;
        g_Game->NextWeek();
    }
}

TEST_CASE("Arena: your daughter fights in the league, but never against beasts") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(70);
    arena.add_girl(girl);
    const auto* beasts = g_Game->job_manager().get_job(JOB_FIGHTBEASTS);
    const auto* league = g_Game->job_manager().get_job(JOB_FIGHTARENAGIRLS);
    CHECK(beasts->IsJobValid(*girl, true).IsValid);
    girl->gain_trait(traits::YOUR_DAUGHTER);
    CHECK_FALSE(beasts->IsJobValid(*girl, true).IsValid);
    CHECK(league->IsJobValid(*girl, true).IsValid);
    // an old game in which she has the job
    g_Game->storage().add_to_beasts(20);
    refresh(*girl, JOB_FIGHTBEASTS);
    g_Game->NextWeek();
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == 0);
    refresh(*girl, JOB_FIGHTARENAGIRLS);
    g_Game->NextWeek();
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == 1);
}

TEST_CASE("Arena: a newcomer who lost may join you, with what she can and what she knows") {
    g_Dice.seed(4);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(100);
    girl->m_Gladiator.Experience = 100;
    arena.add_girl(girl);
    auto weak = someone(44, 12, 3, ICE);
    weak.Free = true;
    int weeks = 0;
    for (; weeks < 150 && !kara(); ++weeks) meet(*girl, weak);
    CHECK(weeks > 1);
    REQUIRE(kara());
    CHECK(kara()->magic() == 44);
    CHECK(style(*kara()) == ICE);
    CHECK(experience(*kara()) == doctest::Approx(12));
    CHECK(kara()->age() >= 18);
}

TEST_CASE("Arena: a veteran or somebody's slave does not join") {
    g_Dice.seed(4);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(100);
    girl->m_Gladiator.Experience = 100;
    arena.add_girl(girl);
    for (int week = 0; week < 100; ++week) {
        auto other = someone(44, week % 2 ? 60 : 5);
        other.Free = week % 2;
        meet(*girl, other);
    }
    CHECK(girl->m_Gladiator.Wins > 50);
    CHECK_FALSE(kara());
}

TEST_CASE("Arena: the crowd pays more for better fights, for a win and for a girl it likes") {
    test_game::sHeadlessGame game;
    CHECK(spectators(80, 80) > 2 * spectators(45, 45));
    CHECK(spectators(0, 0) == 0);
    auto girl = fighter(50);
    CHECK(appeal(*girl) == doctest::Approx(0.9));
    girl->gain_trait(traits::IDOL);
    const double idol = appeal(*girl);
    CHECK(idol > 0.9);
    girl->gain_trait(traits::BLIND);
    CHECK(appeal(*girl) < idol);
}

TEST_CASE("Arena: her rating follows her style") {
    test_game::sHeadlessGame game;
    const auto* job = g_Game->job_manager().get_job(JOB_FIGHTARENAGIRLS);
    auto warrior = fighter(70), mage = fighter(70), weak = fighter(30);
    warrior->set_skill_direct(SKILL_MAGIC, 0);
    mage->set_skill_direct(SKILL_COMBAT, 0);
    CHECK(job->GetPerformance(*warrior, true) == doctest::Approx(job->GetPerformance(*mage, true)));
    CHECK(job->GetPerformance(*warrior, true) > job->GetPerformance(*weak, true) + 40);
}

TEST_CASE("City guard: a lost fight ends with a wound, and she goes home until she heals") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(50000);
    auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", BuildingType::ARENA});

    auto dead = fighter(20, 0);
    CHECK(first_aid(*dead));
    CHECK(dead->health() == WOUNDED_HEALTH);
    auto healthy = fighter(20, 50);
    CHECK_FALSE(first_aid(*healthy));
    CHECK(healthy->health() == 50);

    // weak and hurt girls, who would often die in a fight
    std::vector<std::shared_ptr<sGirl>> guards;
    for (int i = 0; i < 15; ++i) {
        guards.push_back(fighter(10, 35));
        arena.add_girl(guards.back());
    }
    int wounded = 0;
    for (int week = 0; week < 12; ++week) {
        for (auto& girl : guards) {
            girl->set_stat(STAT_HEALTH, 35);
            girl->set_stat(STAT_TIREDNESS, 0);
            girl->set_stat(STAT_HAPPINESS, 100);
            girl->m_DayJob = girl->m_NightJob = JOB_CITYGUARD;
        }
        g_Game->NextWeek();
        for (auto& girl : guards) {
            REQUIRE_FALSE(girl->is_dead());
            for (int i = 0; i < girl->GetEvents().GetNumEvents(); ++i) {
                if (girl->GetEvents().GetMessage(i).GetMessage().find("badly wounded") != std::string::npos) ++wounded;
            }
        }
    }
    CHECK(wounded > 0);
}
