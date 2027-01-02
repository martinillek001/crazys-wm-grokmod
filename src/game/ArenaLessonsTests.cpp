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


// Stage 7 of the arena: the second style of a fighter (Gladiators.h), and what the arena has with the school (Scholarship.h) and
// the theatre (HeroPlay.h).
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include "PageProbe.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "ArenaKit.h"
#include "BuildingLinks.h"
#include "Gladiators.h"
#include "HeroPlay.h"
#include "IGame.h"
#include "League.h"
#include "Scholarship.h"
#include "Theatre.h"
#include "Transfers.h"
#include "cGold.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/src/school/cSchool.h"
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "screens/cScreenBuildingSetup.h"
#include "screens/cScreenGirlDetails.h"
#include "screens/cScreenRepertoire.h"

extern cRng g_Dice;

namespace {
    using namespace gladiators;

    league::cLeague& the_league() { return g_Game->league(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }

    template<class T>
    T& add(BuildingType type, const std::string& name, int rooms = 30) {
        return dynamic_cast<T&>(g_Game->buildings().AddBuilding(BrothelCreationData{rooms, name, type}));
    }

    /// She comes to the building and does what she is there for.
    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, JOBS day, JOBS night, int level = 60) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_REFINEMENT,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        return girl;
    }

    std::shared_ptr<sGirl> fighter(cBuilding& arena, const std::string& name, EStyle style, double experience = 70, int level = 60) {
        auto girl = hire(arena, name, JOB_RESTING, JOB_FIGHTARENAGIRLS, level);
        girl->m_Gladiator.Style = style;
        girl->m_Gladiator.Experience = experience;
        return girl;
    }

    /// Fit for another week.
    void rested() {
        for (const auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([](sGirl& girl) {
                for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl.set_stat(stat, 100);
                girl.set_stat(STAT_TIREDNESS, 0);
            });
        }
    }

    sArenaOpponent somebody(EStyle style, double skills = 60) {
        sArenaOpponent other;
        other.Name = "Somebody Else";
        other.Style = style;
        other.Skills = skills;
        other.Experience = 70;
        return other;
    }

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        return false;
    }

    sGladiator reloaded(const sGladiator& her) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Girl");
        doc.InsertEndChild(el);
        her.save(*el);
        sGladiator loaded;
        loaded.load(*el);
        return loaded;
    }

    /// Changes what the league knows, by way of its save.
    void rewrite_league(const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        change(*el);
        the_league().load(el);
    }

    /// She has won the last big tournament.
    void crown(int id, const std::string& name, bool own) {
        rewrite_league([&](tinyxml2::XMLElement& el) {
            auto* node = el.GetDocument()->NewElement("Legend");
            el.InsertEndChild(node);
            node->SetAttribute("Kind", "champion");
            node->SetAttribute("Id", id);
            node->SetAttribute("Name", (name + ", the Needle").c_str());
            node->SetAttribute("Text", "won the big tournament");
            node->SetAttribute("Own", own);
        });
    }

    struct sGame {
        sGame() {
            g_Dice.seed(17);
            the_league().seed(17);
            g_Game->gold().misc_credit(500000);
            arena = &add<sArena>(BuildingType::ARENA, "Sand");
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        sArena* arena = nullptr;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
//  The second style
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena lessons: a second style takes experience, somebody who teaches it and a quarter of a year") {
    sGame game;
    auto girl = fighter(*game.arena, "Mira", SWORD, SECOND_FROM - 1);
    auto& her = girl->m_Gladiator;
    CHECK(why_not_second(*girl, NET) == "She needs an experience of 60 for a second style.");
    her.Experience = SECOND_FROM;
    CHECK(why_not_second(*girl, SWORD) == "It is her own style.");
    CHECK(why_not_second(*girl, NET) == "Only a Doctore in her arena can teach her a style of the weapons.");
    CHECK(why_not_second(*girl, ICE) == "You need a school to teach her a style of magic.");
    choose_second(*girl, NET);
    CHECK(her.Second == NO_STYLE);

    auto doctore = hire(*game.arena, "Dora", JOB_DOCTORE, JOB_DOCTORE);
    CHECK(why_not_second(*girl, NET).empty());
    choose_second(*girl, NET);
    CHECK(her.Second == NET);
    CHECK(her.SecondWeeks == SECOND_WEEKS);
    CHECK(second_style(*girl) == NO_STYLE);
    CHECK(second_waits(*girl).empty());
    CHECK(reloaded(her).Second == NET);
    CHECK(reloaded(her).SecondWeeks == SECOND_WEEKS);

    // once a week, and not without her teacher
    CHECK(practise(*girl).empty());
    CHECK(practise(*girl).empty());
    CHECK(her.SecondWeeks == SECOND_WEEKS - 1);
    g_Game->advance_date();
    doctore->m_DayJob = doctore->m_NightJob = JOB_RESTING;
    CHECK(second_waits(*girl) == "It waits: no Doctore works in her arena.");
    CHECK(practise(*girl).empty());
    CHECK(her.SecondWeeks == SECOND_WEEKS - 1);
    doctore->m_DayJob = JOB_DOCTORE;
    // what she learns to be instead of her own style comes first
    choose_style(*girl, BERSERKER);
    CHECK(second_waits(*girl) == "It waits until she has learned her new style.");
    choose_style(*girl, SWORD);
    std::string learned;
    int weeks = 1;
    for (; learned.empty() && weeks < 40; ++weeks) {
        learned = practise(*girl);
        g_Game->advance_date();
    }
    CHECK(weeks == SECOND_WEEKS);
    CHECK(learned == "She has learned a second style. She is a swordswoman and a netfighter now and takes the better of the two into each fight.");
    CHECK(second_style(*girl) == NET);
    CHECK(second_style(*girl) != style(*girl));
    CHECK(reloaded(her).Second == NET);
    CHECK(reloaded(her).SecondWeeks == 0);

    // she knows both, so she changes them at once; another own style lets her keep the second one
    choose_style(*girl, NET);
    CHECK(style(*girl) == NET);
    CHECK(second_style(*girl) == SWORD);
    CHECK(her.NewStyle == NO_STYLE);
    choose_second(*girl, NO_STYLE);                 // she does not forget it
    CHECK(second_style(*girl) == SWORD);
    // a third one takes the place of the second
    choose_second(*girl, IRONCLAD);
    CHECK(her.Second == IRONCLAD);
    CHECK(second_style(*girl) == NO_STYLE);
    choose_second(*girl, NO_STYLE);
    CHECK(her.Second == NO_STYLE);
}

TEST_CASE("Arena lessons: the school teaches a second style of magic, for gold or by its own teacher") {
    sGame game;
    auto girl = fighter(*game.arena, "Mira", SWORD);
    auto& school = add<sSchool>(BuildingType::SCHOOL, "Lore");
    CHECK(why_not_second(*girl, ICE).empty());
    choose_second(*girl, ICE);
    REQUIRE(girl->m_Gladiator.Second == ICE);
    const int before = game.arena->m_Finance.total_upkeep();
    CHECK(practise(*girl).empty());
    CHECK(game.arena->m_Finance.total_upkeep() == before + MAGIC_FEE);
    CHECK(girl->m_Gladiator.SecondWeeks == SECOND_WEEKS - 1);
    CHECK_FALSE(magic_is_free());

    auto teacher = hire(school, "Tess", JOB_TEACHER, JOB_TEACHER, MAGIC_TEACHER);
    CHECK(magic_is_free());
    g_Game->advance_date();
    practise(*girl);
    CHECK(girl->m_Gladiator.SecondWeeks == SECOND_WEEKS - 2);
    CHECK(game.arena->m_Finance.total_upkeep() == before + MAGIC_FEE);
    CHECK(scholarship::magic_text(school).find("one does now. Your teacher asks nothing for it.") != std::string::npos);
    teacher->set_skill_direct(SKILL_MAGIC, MAGIC_TEACHER - 1);
    CHECK_FALSE(magic_is_free());

    // no gold for the mage
    g_Game->gold().misc_debit(g_Game->gold().ival());
    CHECK(second_waits(*girl) == "It waits: you can not pay the mage of your school.");
    g_Game->advance_date();
    practise(*girl);
    CHECK(girl->m_Gladiator.SecondWeeks == SECOND_WEEKS - 2);
}

TEST_CASE("Arena lessons: she takes the better of her two styles into each fight, and her kit serves both") {
    sGame game;
    auto girl = fighter(*game.arena, "Mira", SWORD);
    auto& her = girl->m_Gladiator;
    her.Kit.Pieces[kit::WEAPON] = {kit::EXCELLENT, false};
    her.Kit.Pieces[kit::ARMOR] = {kit::DECENT, false};
    her.Kit.Accessory = kit::GUARD;
    her.Kit.AccessoryStyle = SWORD;
    her.Kit.Evenings = 5;
    CHECK(kit::grade(*girl, kit::WEAPON, ICE) == kit::NO_GRADE);
    CHECK(kit::guards(*girl, SWORD));
    CHECK_FALSE(kit::guards(*girl, ICE));

    // the ironclad is weak against fire, and fire is good against her
    her.Second = FIRE;
    CHECK(kit::grade(*girl, kit::WEAPON, FIRE) == kit::EXCELLENT);
    CHECK(kit::grade(*girl, kit::ARMOR, FIRE) == kit::DECENT);
    CHECK(kit::grade(*girl, kit::WEAPON, ICE) == kit::NO_GRADE);
    CHECK(style(*girl, somebody(IRONCLAD)) == FIRE);
    CHECK(style(*girl, somebody(NET)) == SWORD);
    CHECK(strength(*girl, somebody(IRONCLAD)).Style == FIRE);
    CHECK(strength(*girl, somebody(IRONCLAD)).Advantage == 8);
    CHECK(strength(*girl, somebody(IRONCLAD)).total() > strength(*girl, SWORD, somebody(IRONCLAD)).total());
    // where neither is better she stays with her own
    CHECK(style(*girl, somebody(BERSERKER)) == SWORD);
    // what is bad for the sword does not count while the guard protects her
    CHECK(strength(*girl, SWORD, somebody(ICE)).Advantage == 0);
    CHECK(strength(*girl, FIRE, somebody(ICE)).Advantage == 4);

    // a fight in the second style
    CHECK(style_today(*girl) == SWORD);
    const auto result = fight(*girl, somebody(IRONCLAD), false);
    CHECK(result.Style == FIRE);
    CHECK(style_today(*girl) == FIRE);
    CHECK(style(*girl) == SWORD);
    g_Game->advance_date();
    CHECK(style_today(*girl) == SWORD);

    // against the styles of the town it is worth a few points
    double alone = 0, both = 0;
    for (int i = 0; i < NUM_STYLES; ++i) {
        alone += strength(*girl, SWORD, somebody(EStyle(i))).total() / NUM_STYLES;
        both += strength(*girl, somebody(EStyle(i))).total() / NUM_STYLES;
    }
    CHECK(both > alone + 1);
    CHECK(both < alone + 6);
}

TEST_CASE("Arena lessons: women with two styles fight for two seasons, each other and the big tournament, too") {
    sGame game;
    add<sSchool>(BuildingType::SCHOOL, "Lore");
    std::vector<std::shared_ptr<sGirl>> women;
    const std::pair<EStyle, EStyle> styles[] = {{SWORD, FIRE}, {ICE, NET}, {WARD, IRONCLAD}, {ILLUSION, BERSERKER}};
    for (const auto& [first, second] : styles) {
        women.push_back(fighter(*game.arena, "Girl" + std::to_string(women.size()), first, 95, 95));
        women.back()->m_Gladiator.Second = second;
    }
    int fights = 0, with_second = 0, in_cup = 0;
    for (int week = 0; week < 3 * league::SEASON_WEEKS; ++week) {
        rested();
        const bool cup = the_league().cup_week();
        g_Game->NextWeek();
        for (const auto& girl : women) {
            const auto& her = girl->m_Gladiator;
            if (her.Kit.WornWeek != week_now() - 1) continue;
            ++fights;
            with_second += her.FoughtStyle == her.Second;
            in_cup += cup;
            CHECK((her.FoughtStyle == her.Second || her.FoughtStyle == her.Style));
        }
    }
    MESSAGE(fights, " fights, ", with_second, " in the second style, ", in_cup, " in the tournament");
    CHECK(fights > 80);
    CHECK(with_second > fights / 6);
    CHECK(with_second < fights * 2 / 3);
    CHECK(in_cup > 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The school
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena lessons: the magic course trains a mage for the ring") {
    sGame game;
    auto& school = add<sSchool>(BuildingType::SCHOOL, "Lore");
    auto mage = hire(school, "Mira", JOB_COURSE_MAGIC, JOB_COURSE_MAGIC, 40);
    auto sword = hire(school, "Runa", JOB_COURSE_MAGIC, JOB_COURSE_MAGIC, 40);
    mage->m_Gladiator.Style = ICE;
    sword->m_Gladiator.Style = SWORD;
    CHECK(magic_lesson(*sword).empty());
    CHECK(sword->m_Gladiator.Experience < 0);
    rested();
    g_Game->NextWeek();
    CHECK(mage->m_Gladiator.Experience == doctest::Approx(2 * MAGIC_STEP));
    CHECK(says(mage->GetEvents(), "She trained for the ring as an ice mage"));
    for (int i = 0; i < 20; ++i) magic_lesson(*mage);
    CHECK(mage->m_Gladiator.Experience == doctest::Approx(TRAINING_LIMIT));
    CHECK(magic_lesson(*mage).empty());
    // another style of magic, too, but no weapon
    choose_style(*mage, FIRE);
    for (int week = 0; week < LEARN_WEEKS - 1; ++week) {
        CHECK(magic_lesson(*mage).empty());
        CHECK(magic_lesson(*mage).empty());
        g_Game->advance_date();
    }
    CHECK(magic_lesson(*mage) == "She has learned a new style and is a fire mage now.");
    choose_style(*mage, NET);
    for (int week = 0; week < 2 * LEARN_WEEKS; ++week) {
        CHECK(magic_lesson(*mage).empty());
        g_Game->advance_date();
    }
    CHECK(style(*mage) == FIRE);
}

TEST_CASE("Arena lessons: without an arena the magic course is only a course") {
    const test_game::sNames names;
    test_game::sHeadlessGame game;
    auto& school = add<sSchool>(BuildingType::SCHOOL, "Lore");
    auto mage = hire(school, "Mira", JOB_COURSE_MAGIC, JOB_COURSE_MAGIC, 40);
    mage->m_Gladiator.Style = ICE;
    CHECK(magic_lesson(*mage).empty());
    CHECK(mage->m_Gladiator.Experience < 0);
    CHECK(scholarship::why_not(school) == "You have no arena where she could fight.");
}

TEST_CASE("Arena lessons: a scholarship turns a gifted girl into a fighter of the player") {
    sGame game;
    auto& school = add<sSchool>(BuildingType::SCHOOL, "Lore");
    CHECK(scholarship::of(*game.arena) == nullptr);
    CHECK(scholarship::why_not(school).empty());
    const auto women = scholarship::candidates(school);
    REQUIRE(women.size() == scholarship::CANDIDATES);
    std::set<std::string> names;
    for (const auto& woman : women) {
        names.insert(woman.Name);
        CHECK(woman.Age >= scholarship::YOUNGEST);
        CHECK(woman.Age <= scholarship::OLDEST);
        CHECK(woman.Skills >= scholarship::LEAST_SKILLS);
        CHECK(woman.Skills <= scholarship::MOST_SKILLS);
    }
    CHECK(names.size() == women.size());
    CHECK(data(EStyle(women[0].Style)).Magic);
    CHECK_FALSE(data(EStyle(women[1].Style)).Magic);
    // the same ones as long as the player thinks about it
    CHECK(scholarship::candidates(school)[2].Name == women[2].Name);

    CHECK_FALSE(scholarship::give(school, 7));
    REQUIRE(scholarship::give(school, 0));
    auto& grant = school.grant();
    CHECK(scholarship::why_not(school) == "The school pays for " + women[0].Name + " already.");
    CHECK_FALSE(scholarship::give(school, 0));

    // alone, with a teacher who has a free place, and with one who has none
    CHECK_FALSE(scholarship::taught(school));
    double gold = g_Game->gold().ival();
    scholarship::week(school);
    CHECK(g_Game->gold().ival() == gold - scholarship::FEE);
    CHECK(grant.Pupil.Skills == doctest::Approx(women[0].Skills + scholarship::ALONE));
    hire(school, "Tess", JOB_TEACHER, JOB_TEACHER);
    CHECK(scholarship::taught(school));
    scholarship::week(school);
    CHECK(grant.LastGain == doctest::Approx(scholarship::TAUGHT));
    std::vector<std::shared_ptr<sGirl>> students;
    for (int i = 0; i < school::STUDENTS_PER_TEACHER; ++i) students.push_back(hire(school, "Pupil" + std::to_string(i), JOB_COURSE_STAGE, JOB_COURSE_STAGE));
    CHECK_FALSE(scholarship::taught(school));
    students[0]->m_DayJob = JOB_RESTING;
    CHECK(scholarship::taught(school));

    // a week without gold is lost
    g_Game->gold().misc_debit(g_Game->gold().ival());
    scholarship::week(school);
    CHECK(grant.WeeksLeft == scholarship::WEEKS - 2);
    CHECK(grant.Paid == 2 * scholarship::FEE);
    CHECK(grant.LastGain == 0);
    CHECK(says(school.m_Events, "she had no lessons this week"));
    g_Game->gold().misc_credit(50000);

    // saved with the school
    {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("School");
        doc.InsertEndChild(el);
        grant.save(*el);
        scholarship::sGrant loaded;
        loaded.load(*el);
        CHECK(loaded.Pupil.Name == grant.Pupil.Name);
        CHECK(loaded.Pupil.Style == grant.Pupil.Style);
        CHECK(loaded.Pupil.Age == grant.Pupil.Age);
        CHECK(loaded.Pupil.Skills == doctest::Approx(grant.Pupil.Skills));
        CHECK(loaded.WeeksLeft == grant.WeeksLeft);
        CHECK(loaded.Paid == grant.Paid);
        CHECK(loaded.SeenWeek == grant.SeenWeek);
    }
    CHECK(links::last_week(school).find(women[0].Name + " learns on your scholarship and fights in your arena in 11 weeks.") != std::string::npos);

    // no room in the arena: she waits, and it costs nothing
    const int rooms = game.arena->m_NumRooms;
    game.arena->m_NumRooms = 0;
    while (grant.WeeksLeft > 0) scholarship::week(school);
    REQUIRE(grant.active());
    CHECK(says(school.m_Events, "waits for a free room in your arena"));
    gold = g_Game->gold().ival();
    const double skills = grant.Pupil.Skills;
    scholarship::week(school);
    CHECK(g_Game->gold().ival() == gold);
    CHECK(grant.Pupil.Skills == skills);
    game.arena->m_NumRooms = rooms;
    scholarship::week(school);
    CHECK_FALSE(grant.active());
    CHECK(grant.Fighters == 1);
    CHECK(says(school.m_Events, "has finished the school on your scholarship of " + std::to_string(scholarship::WEEKS * scholarship::FEE) + " gold"));

    sGirl* her = game.arena->girls().get_first_girl([&](const sGirl& girl) { return girl.FullName() == women[0].Name; });
    REQUIRE(her);
    CHECK(her->is_free());
    CHECK(her->age() == women[0].Age);
    CHECK(style(*her) == women[0].Style);
    CHECK(gladiators::skills(*her, style(*her)) == doctest::Approx(skills).epsilon(0.02));
    CHECK(experience(*her) == doctest::Approx(TRAINING_LIMIT));
    CHECK(her->m_NightJob == JOB_FIGHTARENAGIRLS);
    const auto* record = the_league().find(*her);
    REQUIRE(record);
    CHECK(record->League == league::QUALIFICATION);
    CHECK(the_league().owner(*record) == league::EOwner::PLAYER);
    CHECK(record->Terms.End == week_now() + scholarship::CONTRACT_WEEKS);
    CHECK(the_league().transfers().contracted(*her));

    // the next ones come a quarter after the last ones; whom the player does not want gets nothing
    CHECK(scholarship::why_not(school) == "The school hears of the next gifted women in 13 weeks.");
    for (int week = 0; week < scholarship::WEEKS; ++week) g_Game->advance_date();
    CHECK(scholarship::why_not(school).empty());
    REQUIRE(scholarship::candidates(school).size() == scholarship::CANDIDATES);
    REQUIRE(scholarship::give(school, 1));
    scholarship::end(school);
    CHECK_FALSE(grant.active());
    CHECK(links::last_week(school).find("Its scholarships have given your arena 1 fighter.") != std::string::npos);
    CHECK(scholarship::why_not(school) == "The school hears of the next gifted women in 13 weeks.");
}

// ---------------------------------------------------------------------------------------------------------------------
//  The theatre
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    /// A theatre with everybody it needs.
    struct sStage : sGame {
        sStage() {
            theatre = &add<sTheatre>(BuildingType::THEATRE, "Mask");
            hire(*theatre, "Dita", JOB_DIRECTOR, JOB_DIRECTOR);
            hire(*theatre, "Hera", JOB_HERALD, JOB_HERALD);
            hire(*theatre, "Luna", JOB_LIGHTING, JOB_LIGHTING);
            hire(*theatre, "Stig", JOB_STAGEHAND, JOB_STAGEHAND);
            for (int i = 0; i < 7; ++i) hire(*theatre, "Actress" + std::to_string(i), JOB_ACTRESS, JOB_ACTRESS);
            the_league().fighters();
        }
        int heroic_offer() const {
            const auto& offers = theatre->offers();
            for (int i = 0; i < static_cast<int>(offers.size()); ++i) if (offers[i].heroic()) return i;
            return -1;
        }
        /// A champion of the player who is in the league.
        std::shared_ptr<sGirl> champion() {
            auto girl = fighter(*arena, "Mira", SWORD, 80, 80);
            the_league().sign_up();
            crown(the_league().find(*girl)->Id, "Mira Hale", true);
            return girl;
        }
        void begin_week() { theatre->OnBeginWeek(); }
        sTheatre* theatre = nullptr;
    };
}

TEST_CASE("Arena lessons: the theatre is offered a play about a champion once a year") {
    sStage game;
    game.begin_week();
    CHECK(game.heroic_offer() == -1);
    CHECK(game.theatre->offers().size() == theatre::NUM_GENRES);

    // the champion of somebody else wants gold for her story
    const auto star = *the_league().table(league::GOLD).front();
    crown(star.Id, star.Name, false);
    REQUIRE(heroplay::hero());
    CHECK(heroplay::hero()->Name == star.Name);
    CHECK(heroplay::hero()->Girl == 0);
    game.begin_week();
    int offer = game.heroic_offer();
    REQUIRE(offer == theatre::NUM_GENRES);
    const auto& play = game.theatre->offers()[offer];
    CHECK(play.info().Intensity == 0);
    CHECK(std::string(play.kind()) == "Heroic Play");
    CHECK(play.Title.find(star.Name) != std::string::npos);
    const std::string title = play.Title;
    game.begin_week();
    CHECK(game.theatre->offers()[offer].Title == title);           // it waits for the player
    CHECK(says(game.theatre->m_Events, "The poets of the town write of " + star.Name));
    CHECK(game.theatre->estimate(play).Demand > 0);

    const int gold = g_Game->gold().ival();
    REQUIRE(game.theatre->choose_offer(offer, true));
    CHECK(g_Game->gold().ival() == gold - heroplay::STORY_PRICE);
    REQUIRE(game.theatre->next());
    CHECK(game.theatre->next()->About == star.Name);
    CHECK(game.heroic_offer() == -1);
    game.begin_week();
    CHECK(game.heroic_offer() == -1);
    for (int week = 0; week < heroplay::EVERY; ++week) g_Game->advance_date();
    game.begin_week();
    offer = game.heroic_offer();
    REQUIRE(offer >= 0);

    // without gold there is no play
    g_Game->gold().misc_debit(g_Game->gold().ival());
    CHECK_FALSE(game.theatre->choose_offer(offer));
    CHECK(game.heroic_offer() == offer);

    // the next champion is somebody else
    const auto next = *the_league().table(league::GOLD)[3];
    crown(next.Id, next.Name, false);
    game.begin_week();
    REQUIRE(game.heroic_offer() >= 0);
    CHECK(game.theatre->offers()[game.heroic_offer()].About == next.Name);
}

TEST_CASE("Arena lessons: a heroic play draws more people, and the champion of the player gains from it") {
    using namespace theatre;
    sShowInput in;
    in.RoleQuality = {40, 40, 40};
    in.LightPoints = in.SetPoints = 1;
    in.Seats = 100;
    const double usual = evaluate_show(in).Demand;
    in.Attraction = heroplay::INTEREST;
    CHECK(evaluate_show(in).Demand == doctest::Approx(usual * 1.25));

    sStage game;
    auto girl = game.champion();
    REQUIRE(heroplay::hero());
    CHECK(heroplay::hero()->Girl == girl->GetID());
    game.begin_week();
    const int offer = game.heroic_offer();
    REQUIRE(offer >= 0);
    const int gold = g_Game->gold().ival();
    REQUIRE(game.theatre->choose_offer(offer, true));
    CHECK(g_Game->gold().ival() == gold);
    CHECK(heroplay::girl_of(*game.theatre->next()) == girl.get());
    game.theatre->auto_cast(*game.theatre->next());
    game.theatre->next()->Rehearsed = 100;
    CHECK_FALSE(heroplay::played(*girl));
    const double appeal_before = appeal(*girl);

    // the week of the premiere: she plays, and does not fight
    girl->set_stat(STAT_FAME, 0);
    const int wins = girl->m_Gladiator.Wins, losses = girl->m_Gladiator.Losses, fame = game.theatre->m_Fame;
    rested();
    g_Game->NextWeek();
    REQUIRE(game.theatre->current());
    REQUIRE(game.theatre->current()->heroic());
    CHECK(game.theatre->last_week().Guest);
    CHECK(game.theatre->last_week().Heroic);
    CHECK(girl->m_Gladiator.StageWeek == week_now() - 1);
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == wins + losses);
    CHECK(says(girl->GetEvents(), "plays herself in the theatre this week"));
    CHECK(girl->fame() == heroplay::GUEST_FAME);
    CHECK(game.theatre->m_Fame >= fame + heroplay::THEATRE_FAME);
    CHECK(says(game.theatre->m_Events, ", who played herself."));
    CHECK(links::last_week(*game.theatre).find("Its play about Mira Hale, who played herself, drew 75 % more of the town.") != std::string::npos);
    CHECK_FALSE(on_stage(*girl));

    // after it she fights again, and more people come
    girl->set_stat(STAT_FAME, 0);
    CHECK(heroplay::played(*girl));
    CHECK(appeal(*girl) == doctest::Approx(appeal_before * (1 + heroplay::CROWD)));
    CHECK(links::last_week(*game.arena).find("The play about Mira Hale draws 10 % more people to her fights.") != std::string::npos);
    rested();
    g_Game->NextWeek();
    CHECK_FALSE(game.theatre->last_week().Guest);
    CHECK(girl->m_Gladiator.Wins + girl->m_Gladiator.Losses == wins + losses + 1);
    CHECK(girl->fame() >= 1);

    // the play is saved with the theatre
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Theatre");
    doc.InsertEndChild(el);
    game.theatre->save_xml(*el);
    sTheatre loaded;
    loaded.load_xml(*el);
    REQUIRE(loaded.current());
    CHECK(loaded.current()->About == "Mira Hale");
    CHECK(loaded.current()->AboutGirl == girl->GetID());
    CHECK(loaded.offers().size() == theatre::NUM_GENRES);

    // she is not the player's any more: the play goes on without her
    game.arena->remove_girl(girl.get());
    CHECK(heroplay::girl_of(*game.theatre->current()) == nullptr);
    rested();
    g_Game->NextWeek();
    CHECK(game.theatre->last_week().Heroic);
}

TEST_CASE("Arena lessons: in the week of the big tournament the champion fights and plays later") {
    sStage game;
    auto girl = game.champion();
    game.begin_week();
    REQUIRE(game.theatre->choose_offer(game.heroic_offer(), true));
    game.theatre->auto_cast(*game.theatre->next());
    while (!the_league().cup_week()) {
        the_league().week_end();
        g_Game->advance_date();
    }
    game.theatre->premiere();
    REQUIRE(game.theatre->current());
    CHECK(game.theatre->current()->Guest);
    CHECK_FALSE(on_stage(*girl));
    CHECK(theatre::sPlay::load([&]() -> const tinyxml2::XMLElement& {
        static tinyxml2::XMLDocument doc;
        doc.Clear();
        auto* el = doc.NewElement("Play");
        doc.InsertEndChild(el);
        game.theatre->current()->save(*el);
        return *el;
    }()).Guest);
    the_league().week_end();
    g_Game->advance_date();
    REQUIRE_FALSE(the_league().cup_week());
    game.begin_week();
    CHECK(on_stage(*girl));
    CHECK_FALSE(game.theatre->current()->Guest);
    CHECK_FALSE(league::planned(*girl));
}

TEST_CASE("Arena lessons: the mages of the arena light the stage") {
    sStage game;
    auto light = hire(*game.theatre, "Iris", JOB_LIGHTING, JOB_LIGHTING);
    const auto* job = g_Game->job_manager().get_job(JOB_LIGHTING);
    light->m_Gladiator.Style = ICE;
    light->m_Gladiator.Experience = heroplay::STAGE_FROM - 1;
    const double usual = job->GetPerformance(*light, true);
    REQUIRE(usual > 0);
    light->m_Gladiator.Experience = heroplay::STAGE_FROM;
    CHECK(job->GetPerformance(*light, true) == doctest::Approx(usual * 1.25));
    CHECK_FALSE(heroplay::conjures(*light));
    light->m_Gladiator.Style = ILLUSION;
    CHECK(job->GetPerformance(*light, true) == doctest::Approx(usual * 1.25));
    CHECK(heroplay::conjures(*light));
    light->m_Gladiator.Style = SWORD;
    CHECK(job->GetPerformance(*light, true) == doctest::Approx(usual));

    // an illusionist on the stage
    game.theatre->girls().apply([](sGirl& girl) { if (girl.m_DayJob == JOB_LIGHTING) girl.m_DayJob = girl.m_NightJob = JOB_RESTING; });
    theatre::sPlay play;
    play.Genre = theatre::EGenre::ROMANCE;
    const double dark = game.theatre->estimate(play).Strength;
    for (auto* girl : game.theatre->actresses()) {
        girl->m_Gladiator.Style = ILLUSION;
        girl->m_Gladiator.Experience = 50;
    }
    CHECK(game.theatre->estimate(play).Strength > dark * 1.1);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    const std::pair<int, int> SIZES[] = {{1920, 1080}, {1024, 768}};
}

TEST_CASE("Arena lessons: the setup of the school") {
    for (const auto& size : SIZES) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(17);
        auto& school = add<sSchool>(BuildingType::SCHOOL, "Lore");
        auto setup = std::make_shared<cScreenBuildingSetup>();
        ui.open(setup, school);
        test_game::cPageProbe page(setup->page());
        CHECK(page.text("#card-scholarship .title") == "A scholarship for the arena");
        CHECK_FALSE(page.shown("#card-beds"));
        CHECK(page.text("#card-scholarship").find("You have no arena where she could fight.") != std::string::npos);
        CHECK(page.disabled("#scholar"));
        CHECK_FALSE(school.grant().active());

        auto& arena = add<sArena>(BuildingType::ARENA, "Sand");
        g_Game->gold().misc_credit(50000);
        ui.screen->init(false);
        ui.save("school_empty");
        page.click("#scholar");
        ui.save("school_candidates");
        ui.choose(1);
        REQUIRE(school.grant().active());
        CHECK_FALSE(data(EStyle(school.grant().Pupil.Style)).Magic);
        for (int i = 0; i < 2; ++i) scholarship::week(school);
        school.grant().Pupil.Name = "Wilhelmina Featherstonehaugh";
        auto girl = fighter(arena, "Mira", SWORD);
        choose_second(*girl, ILLUSION);
        ui.screen->init(false);
        CHECK(page.text("#card-scholarship").find("11 weeks more for 200 gold each. She learned 0.9 last week.") != std::string::npos);
        CHECK(page.text("#card-mages").find("one does now") != std::string::npos);
        ui.save("school_pupil");
        page.click("#scholar");
        ui.save("school_end");
        ui.choose(0);
        CHECK(school.grant().active());
        page.click("#scholar");
        ui.choose(1);
        CHECK_FALSE(school.grant().active());
    }
}

TEST_CASE("Arena lessons: the repertoire offers the play about the champion") {
    for (const auto& size : SIZES) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(17);
        g_Game->gold().misc_credit(50000);
        auto& arena = add<sArena>(BuildingType::ARENA, "Sand");
        auto& theatre = add<sTheatre>(BuildingType::THEATRE, "Mask");
        hire(theatre, "Dita", JOB_DIRECTOR, JOB_DIRECTOR);
        for (int i = 0; i < 6; ++i) hire(theatre, "Actress" + std::to_string(i), JOB_ACTRESS, JOB_ACTRESS);
        auto girl = fighter(arena, "Mira", SWORD, 80, 80);
        the_league().fighters();
        the_league().sign_up();
        const auto star = *the_league().table(league::GOLD).front();
        crown(star.Id, star.Name, false);
        theatre.OnBeginWeek();
        auto screen = std::make_shared<cScreenRepertoire>();
        ui.open(screen, theatre);
        test_game::cPageProbe page(screen->page());
        // without any play the offers are shown
        CHECK(screen->shown() == cScreenRepertoire::OFFERS);
        const auto pick = [&] {
            screen->init(false);
            page.click("#offer-" + std::to_string(theatre::NUM_GENRES));
        };
        pick();
        CHECK(page.text("#notes").find("She is not yours, so she wants 500 gold for her story.") != std::string::npos);
        ui.save("repertoire_star");

        crown(the_league().find(*girl)->Id, "Mira Hale", true);
        theatre.OnBeginWeek();
        pick();
        CHECK(page.text("#notes").find("While it is played, she becomes more famous and 10 % more people come to her fights.") != std::string::npos);
        ui.save("repertoire_own");
        page.click("#rehearse");
        ui.save("repertoire_guest");
        ui.choose(2);
        CHECK_FALSE(theatre.next());
        page.click("#rehearse");
        ui.choose(0);
        REQUIRE(theatre.next());
        CHECK(theatre.next()->heroic());
        CHECK(theatre.next()->Guest);
        CHECK(theatre.next()->fully_cast());
        CHECK(page.text("#show-1 .kind") == "Heroic Play");
        ui.save("repertoire_rehearsed");
    }
}

TEST_CASE("Arena lessons: the player chooses the second style on the sheet of the girl") {
    for (const auto& size : SIZES) {
        CAPTURE(size.first);
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(17);
        g_Game->gold().misc_credit(50000);
        auto& arena = add<sArena>(BuildingType::ARENA, "Sand");
        auto girl = fighter(arena, "Mira", SWORD, 70, 70);
        window_manager().ResetCycleList();
        window_manager().AddToCycleList(girl);
        auto details = std::make_shared<cScreenGirlDetails>();
        ui.open(details, arena);
        test_game::cPageProbe page(details->page());
        hire(arena, "Dora", JOB_DOCTORE, JOB_DOCTORE);
        ui.screen->init(false);
        page.click("#arena");
        ui.choose(1);
        ui.save("second_weapons");
        ui.choose(1);                                       // ironclad, net, berserker
        CHECK(girl->m_Gladiator.Second == NET);
        add<sSchool>(BuildingType::SCHOOL, "Lore");
        page.click("#arena");
        ui.choose(1);
        ui.save("second_all");
        ui.choose(3);
        CHECK(girl->m_Gladiator.Second == FIRE);
        ui.screen->init(false);
        ui.save("second_learns");
        girl->m_Gladiator.SecondWeeks = 0;
        CHECK(test_game::sheet(*girl, "Style") == "Swordswoman");
        CHECK(test_game::sheet(*girl, "Also") == "Fire mage");
        ui.screen->init(false);
        ui.save("second_known");

        girl->m_Gladiator.Second = NO_STYLE;
        girl->m_Gladiator.Experience = 40;
        ui.screen->init(false);
        page.click("#arena");
        ui.save("second_novice");
        ui.choose(1);
        CHECK(girl->m_Gladiator.Second == NO_STYLE);
    }
}
