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

// Stage 3b of the rebuild: the noble patrons. A patron takes one girl of a townhouse or a salon for himself, spends 2 to
// 3 evenings a week with her and pays for her; the nobility's standing says how many patrons the player may have.

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Establishment.h"
#include "Factions.h"
#include "Patrons.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "events.h"
#include "scripting.h"
#include "character/sGirl.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "jobs/cJobManager.h"
#include "screens/cGirlSheet.h"

extern cRng g_Dice;

using factions::EFaction;
using namespace patrons;

namespace {
    factions::cFactions& town() { return g_Game->factions(); }
    cPatrons& book() { return g_Game->patrons(); }

    int index_of(const std::string& name) {
        for (int i = 0; i < (int)all().size(); ++i) if (all()[i].Name == name) return i;
        FAIL("no patron " << name);
        return -1;
    }

    /// A girl of the townhouse who is good at everything and willing: every patron wants her.
    sGirl& candidate(cBuilding& brothel, int value = 90) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Patron", "", "Candidate");
        for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY,
                           STAT_CONSTITUTION, STAT_STRENGTH, STAT_LIBIDO, STAT_FAME, STAT_REFINEMENT}) {
            girl->set_stat(stat, value);
        }
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, value);   // past the caps of a new girl
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_PCLOVE, 100);
        girl->set_stat(STAT_SPIRIT, 50);
        girl->set_stat(STAT_DIGNITY, 0);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        sGirl& ref = *girl;
        brothel.add_girl(girl);
        ref.m_DayJob = ref.m_NightJob = JOB_RESTING;
        return ref;
    }

    cBuilding& townhouse(test_game::sHeadlessGame& game) {
        game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
        return *game.brothel;
    }

    /// Makes her the girl of this patron, as if the player had said yes.
    void engage(sGirl& girl, int patron) {
        book().offer(girl, patron);
        REQUIRE(book().pending().Kind == EPending::OFFER);
        book().answer(true);
        REQUIRE(book().contract_of(girl.GetID()));
    }
}

TEST_CASE("patrons: fifteen patrons, each with his evenings, his bed, his fetish and his budget") {
    test_game::sHeadlessGame game;
    const auto& list = all();
    REQUIRE(list.size() == 15);
    std::set<std::string> names;
    int women = 0, fetishes = 0, rough = 0;
    for (const sPatron& p : list) {
        INFO(p.Name);
        names.insert(p.Name);
        int total = 0;
        for (int w : p.Weights) total += w;
        CHECK(total == 100);
        // every patron wants the bed, some often, some rarely
        CHECK(p.Weights[(int)EEvening::BED] >= 10);
        CHECK(p.Weights[(int)EEvening::BED] <= 60);
        CHECK_FALSE(p.BedSkills.empty());
        CHECK(p.Budget >= 450);
        CHECK(p.Budget <= 900);
        CHECK_FALSE(p.Intro.empty());
        CHECK_FALSE(p.Description.empty());
        if (p.Female) {
            ++women;
            CHECK(p.BedSkills == std::vector<SKILLS>{SKILL_LESBIAN});
        }
        if (p.Fetish != EFetish::NONE) ++fetishes;
        if (const char* item = fetish_item(p.Fetish)) {
            CHECK(g_Game->inventory_manager().GetItem(item) != nullptr);
        }
        if (p.Rough > 0) ++rough;
    }
    CHECK(names.size() == 15);
    CHECK(women == 3);
    CHECK(fetishes == 12);
    CHECK(rough == 6);
}

TEST_CASE("patrons: the pay follows her grade, his satisfaction, and a little his taste for it rough") {
    sPatron p;
    p.Budget = 600;
    CHECK(weekly_pay(p, 5, 50) == 600);         // grade A, half satisfied: his budget
    CHECK(weekly_pay(p, 6, 50) == 600);         // S pays no more than A
    CHECK(weekly_pay(p, 4, 50) == 450);         // B: a quarter less
    CHECK(weekly_pay(p, 3, 50) == 300);
    CHECK(weekly_pay(p, 1, 50) == 0);
    CHECK(weekly_pay(p, 5, 100) == 750);        // delighted: +25%
    CHECK(weekly_pay(p, 5, 0) == 450);          // unhappy: -25%
    p.Rough = 3;
    CHECK(weekly_pay(p, 5, 50) == 690);         // who likes it very rough pays 15% more

    CHECK(grade_points(6) == 10);
    CHECK(grade_points(4) == 5);
    CHECK(grade_points(3) == 0);
    CHECK(grade_points(2) == -5);
    CHECK(grade_points(0) == -10);

    CHECK(max_patrons(70) == 3);
    CHECK(max_patrons(30) == 2);
    CHECK(max_patrons(0) == 1);
    CHECK(max_patrons(-30) == 0);
}

TEST_CASE("patrons: only a good girl of a townhouse or a salon gets an offer") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(*game.brothel);
    // the dive of the headless game: no patron comes there
    CHECK_FALSE(cPatrons::may_have_patron(girl));
    CHECK(book().best_patron_for(girl) == -1);

    townhouse(game);
    CHECK(cPatrons::may_have_patron(girl));
    const int best = book().best_patron_for(girl);
    REQUIRE(best >= 0);
    CHECK(establishment::grade_of(expected_performance(girl, all()[best])) >= OFFER_GRADE);

    // a mediocre girl does not interest them
    sGirl& plain = candidate(*game.brothel, 35);
    CHECK(book().best_patron_for(plain) == -1);

    // nor one who would not go to bed with them: only the patrons who rarely ask for it
    sGirl& prude = candidate(*game.brothel);
    prude.set_stat(STAT_OBEDIENCE, 0);
    prude.set_stat(STAT_HAPPINESS, 20);
    prude.set_stat(STAT_PCLOVE, 0);
    prude.set_stat(STAT_DIGNITY, 100);
    const int choice = book().best_patron_for(prude);
    if (choice >= 0) CHECK(all()[choice].Weights[(int)EEvening::BED] <= LOW_BED);
}

TEST_CASE("patrons: the offer tells his taste, his fetish and his pay; yes makes her his and he gives her the outfit") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    const int baron = index_of("Baron Aldric Venmoor");
    book().offer(girl, baron);
    REQUIRE(book().pending().Kind == EPending::OFFER);
    const std::string text = book().pending_text();
    CHECK(text.find("Baron Aldric Venmoor") != std::string::npos);
    CHECK(text.find("music and dance") != std::string::npos);
    CHECK(text.find("Dancer Costume") != std::string::npos);
    CHECK(text.find("gold a week") != std::string::npos);
    CHECK(text.find("rough") == std::string::npos);

    book().answer(true);
    const sContract* c = book().contract_of(girl.GetID());
    REQUIRE(c);
    CHECK(c->Patron == baron);
    CHECK(c->Satisfaction == START_SATISFACTION);
    CHECK(girl.m_DayJob == JOB_PATRONMISTRESS);
    CHECK(girl.m_NightJob == JOB_PATRONMISTRESS);
    CHECK(girl.has_item("Dancer Costume"));
    CHECK(book().engaged(baron));
    CHECK(book().best_patron_for(girl) == -1);       // one patron is enough

    // the offer tells his taste for it rough
    sGirl& other = candidate(*game.brothel);
    book().offer(other, index_of("Margrave Otto Ravensburg"));
    CHECK(book().pending_text().find("In bed he likes it very rough.") != std::string::npos);
}

TEST_CASE("patrons: a refused patron stays away for half a year") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    const int patron = book().best_patron_for(girl);
    REQUIRE(patron >= 0);
    book().offer(girl, patron);
    book().answer(false);
    CHECK_FALSE(book().contract_of(girl.GetID()));
    CHECK(book().refused_until(patron) == (int)g_Game->get_weeks_played() + REFUSED_WEEKS);
    CHECK(book().best_patron_for(girl) != patron);
}

TEST_CASE("patrons: the nobility says how many patrons may come") {
    test_game::sHeadlessGame game;
    auto& brothel = townhouse(game);
    g_Dice.seed(11u);
    for (int i = 0; i < 4; ++i) candidate(brothel);
    auto hold_nobility = [](int value) {
        town().change(EFaction::NOBILITY, value - town().standing(EFaction::NOBILITY), "test");
    };
    // neutral: one patron at most, however many weeks pass (content patrons would raise the standing)
    for (int week = 0; week < 30; ++week) {
        hold_nobility(0);
        book().last_offer(-1000);
        book().week_update();
        if (book().pending().Kind == EPending::OFFER) book().answer(true);
        else if (book().pending().Kind != EPending::NONE) book().answer(false);
    }
    CHECK(book().contracts().size() == 1);
    // an ally of the nobility may keep three
    for (int week = 0; week < 30; ++week) {
        hold_nobility(100);
        book().last_offer(-1000);
        book().week_update();
        if (book().pending().Kind == EPending::OFFER) book().answer(true);
        else if (book().pending().Kind != EPending::NONE) book().answer(false);
    }
    CHECK(book().contracts().size() == 3);
    // a hostile nobility sends none
    sGirl& last = candidate(brothel);
    for (auto c : book().contracts()) book().end(c.Girl);
    for (int week = 0; week < 20; ++week) {
        hold_nobility(-40);
        book().last_offer(-1000);
        book().week_update();
        CHECK(book().pending().Kind != EPending::OFFER);
    }
    CHECK(book().best_patron_for(last) >= 0);
}

TEST_CASE("patrons: a week with him is two or three evenings, each with its own message and picture, and he pays") {
    test_game::sHeadlessGame game;
    g_Dice.seed(5u);
    sGirl& girl = candidate(townhouse(game));
    engage(girl, index_of("Lord Admiral Cassian Rook"));
    g_Game->NextWeek();
    // the patron may have asked for something at the end of the week; the test answers no more
    const sContract* c = book().contract_of(girl.GetID());
    REQUIRE(c);
    CHECK(c->LastPay > 0);
    int evenings = 0, verdicts = 0;
    auto& events = girl.GetEvents();
    for (int i = 0; i < events.GetNumEvents(); ++i) {
        const auto& event = events.GetMessage(i);
        if (std::getenv("WM_PATRON_DUMP")) MESSAGE(event.GetMessage());
        if (event.GetEvent() != EVENT_NIGHTSHIFT) continue;
        ++evenings;
        if (event.GetMessage().find("Cassian Rook pays") != std::string::npos) ++verdicts;
    }
    CHECK(evenings >= 2);
    CHECK(evenings <= 3);
    CHECK(verdicts == 1);
    CHECK(book().describe(girl.GetID()).find("Lord Admiral Cassian Rook") == 0);
}

TEST_CASE("patrons: the rules of your building bind his nights in bed too") {
    test_game::sHeadlessGame game;
    g_Dice.seed(6u);
    auto& brothel = townhouse(game);
    sGirl& girl = candidate(brothel, 100);
    girl.set_stat(STAT_LEVEL, 10);                                      // skills grow up to a cap by her level
    const int patron = index_of("Roderick Hale");                       // normal or oral sex
    CHECK(all()[patron].BedSkills == std::vector<SKILLS>{SKILL_NORMALSEX, SKILL_ORALSEX});
    engage(girl, patron);
    // the skills of a few weeks with him
    auto spend = [&](int& forbidden) {
        girl.set_skill_direct(SKILL_NORMALSEX, 50);
        girl.set_skill_direct(SKILL_ORALSEX, 50);
        for (int week = 0; week < 6; ++week) {
            book().contract_of(girl.GetID())->Satisfaction = 100;        // or he may leave after three such nights
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_PCLOVE, STAT_CHARISMA, STAT_BEAUTY,
                               STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH}) {
                girl.set_stat(stat, 100);
            }
            girl.set_stat(STAT_TIREDNESS, 0);
            girl.clear_pregnancy();
            g_Game->NextWeek();
            REQUIRE(book().contract_of(girl.GetID()));
            auto& events = girl.GetEvents();
            for (int i = 0; i < events.GetNumEvents(); ++i) {
                forbidden += events.GetMessage(i).GetMessage().find("the rules of your building forbid it") != std::string::npos;
            }
        }
    };
    int forbidden = 0;
    brothel.set_sex_type_allowed(SKILL_NORMALSEX, false);
    spend(forbidden);
    CHECK(girl.get_skill(SKILL_NORMALSEX) <= 50);
    CHECK(girl.get_skill(SKILL_ORALSEX) > 50);
    CHECK(forbidden == 0);
    brothel.set_sex_type_allowed(SKILL_ORALSEX, false);
    spend(forbidden);
    CHECK(girl.get_skill(SKILL_NORMALSEX) <= 50);
    CHECK(girl.get_skill(SKILL_ORALSEX) <= 50);
    CHECK(forbidden > 0);
}

TEST_CASE("patrons: a girl who is good at his evenings pleases him, a poor one tires him") {
    test_game::sHeadlessGame game;
    g_Dice.seed(7u);
    auto& brothel = townhouse(game);
    sGirl& good = candidate(brothel, 100);
    sGirl& poor = candidate(brothel, 100);
    engage(good, index_of("Edmund Crane"));
    engage(poor, index_of("Viscount Percival Dunmere"));
    // she lost everything he liked in her after the contract began
    for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_INTELLIGENCE, STAT_CONFIDENCE, STAT_AGILITY, STAT_CONSTITUTION,
                       STAT_STRENGTH, STAT_LIBIDO, STAT_FAME, STAT_REFINEMENT}) {
        poor.set_stat(stat, 20);
    }
    for (SKILLS skill : SkillsRange) poor.set_skill_direct(skill, 20);
    for (int week = 0; week < 3; ++week) {
        g_Game->NextWeek();
        good.set_stat(STAT_HEALTH, 100);
        good.set_stat(STAT_TIREDNESS, 0);
    }
    const sContract* pleased = book().contract_of(good.GetID());
    REQUIRE(pleased);
    CHECK(pleased->Satisfaction > START_SATISFACTION);
    // the poor girl: he lost interest (below grade C), with no harm done to the standing
    CHECK_FALSE(book().contract_of(poor.GetID()));
    CHECK(poor.m_DayJob == JOB_RESTING);
}

TEST_CASE("patrons: he leaves when he is unhappy, when you take her from him, and a scandal when she is sold off") {
    test_game::sHeadlessGame game;
    auto& brothel = townhouse(game);
    sGirl& unhappy = candidate(brothel);
    sGirl& taken = candidate(brothel);
    sGirl& jailed = candidate(brothel);
    town().change(EFaction::NOBILITY, 100, "test");     // room for three patrons
    engage(unhappy, index_of("Sir Gawen Holt"));
    engage(taken, index_of("Edmund Crane"));
    engage(jailed, index_of("Lucan Thorne"));

    book().contract_of(unhappy.GetID())->Satisfaction = LEAVES_BELOW - 1;
    taken.m_NightJob = JOB_WHOREBROTHEL;
    g_Game->dungeon().AddGirl(brothel.remove_girl(&jailed), DUNGEON_GIRLWHIM);

    const int nobility = town().standing(EFaction::NOBILITY);
    const int city_hall = town().standing(EFaction::CITY_HALL);
    book().last_offer((int)g_Game->get_weeks_played());     // no new patron in this week
    book().week_update();
    CHECK(book().contracts().empty());
    CHECK(unhappy.m_DayJob == JOB_RESTING);
    CHECK(unhappy.m_NightJob == JOB_RESTING);
    CHECK(taken.m_DayJob == JOB_RESTING);                   // his job is empty now
    CHECK(taken.m_NightJob == JOB_WHOREBROTHEL);
    CHECK(town().standing(EFaction::NOBILITY) == nobility + 2 * LEFT_NOBILITY + SCANDAL_NOBILITY);
    CHECK(town().standing(EFaction::CITY_HALL) == city_hall + SCANDAL_CITY_HALL);
    CHECK(game.sink->has_message_containing("Lucan Thorne hears that"));
}

TEST_CASE("patrons: a content patron raises the nobility, and every patron the city hall") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    engage(girl, index_of("Sir Gawen Holt"));
    book().contract_of(girl.GetID())->Satisfaction = 60;
    const int nobility = town().standing(EFaction::NOBILITY);
    const int city_hall = town().standing(EFaction::CITY_HALL);
    book().last_offer((int)g_Game->get_weeks_played());
    book().week_update();
    if (book().pending().Kind != EPending::NONE) book().answer(false);
    CHECK(town().standing(EFaction::NOBILITY) >= nobility + CONTENT_NOBILITY);
    CHECK(town().standing(EFaction::CITY_HALL) == city_hall + CITY_HALL_PER_PATRON);
}

TEST_CASE("patrons: while she rests he waits, less happy each week") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    engage(girl, index_of("Sir Gawen Holt"));
    girl.m_DayJob = girl.m_NightJob = JOB_RESTING;          // after a birth, as the building does it
    const int nobility = town().standing(EFaction::NOBILITY);
    book().last_offer((int)g_Game->get_weeks_played());
    book().week_update();
    const sContract* c = book().contract_of(girl.GetID());
    REQUIRE(c);
    CHECK(c->Satisfaction == START_SATISFACTION + ABSENT_SATISFACTION);
    CHECK(town().standing(EFaction::NOBILITY) == nobility);
}

TEST_CASE("patrons: his demands: a better room, a ball at court, buying her out") {
    test_game::sHeadlessGame game;
    auto& brothel = townhouse(game);
    brothel.set_rooms_standard(establishment::ERooms::LUXURY);
    sGirl& girl = candidate(brothel);
    engage(girl, index_of("Viscount Percival Dunmere"));
    sContract* c = book().contract_of(girl.GetID());

    SUBCASE("a better room") {
        girl.m_AccLevel = 0;
        REQUIRE(brothel.max_accommodation() > 0);
        book().demand(girl, EPending::ROOM);
        CHECK(book().pending_text().find("better") != std::string::npos);
        book().answer(true);
        CHECK(girl.m_AccLevel == 1);
        CHECK(c->Satisfaction == START_SATISFACTION + ROOM_SATISFACTION);
        book().demand(girl, EPending::ROOM);
        book().answer(false);
        CHECK(c->Satisfaction == START_SATISFACTION + ROOM_SATISFACTION + REFUSED_DEMAND);
    }
    SUBCASE("the ball: the belle of it, or a faux pas") {
        const int nobility = town().standing(EFaction::NOBILITY);
        book().demand(girl, EPending::BALL);
        book().answer(true);
        CHECK(town().standing(EFaction::NOBILITY) == nobility + BALL_NOBILITY);
        for (STATS stat : {STAT_BEAUTY, STAT_FAME}) girl.set_stat(stat, 0);
        girl.set_stat(STAT_REFINEMENT, -50);
        book().demand(girl, EPending::BALL);
        book().answer(true);
        CHECK(town().standing(EFaction::NOBILITY) == nobility + BALL_NOBILITY + BALL_FAUX_PAS);
    }
    SUBCASE("a free girl who loves you stays; a slave goes for twenty weeks of his pay") {
        c->LastPay = 500;
        book().demand(girl, EPending::BUYOUT);
        CHECK(book().pending().Gold == 500 * BUYOUT_WEEKS);
        book().answer(true);
        CHECK(book().contract_of(girl.GetID()));                // she loves you (100)
        girl.set_slave();
        const long gold = g_Game->gold().ival();
        const int nobility = town().standing(EFaction::NOBILITY);
        const auto id = girl.GetID();
        book().demand(girl, EPending::BUYOUT);
        book().answer(true);
        CHECK_FALSE(book().contract_of(id));
        CHECK(g_Game->gold().ival() == gold + 500 * BUYOUT_WEEKS);
        CHECK(town().standing(EFaction::NOBILITY) == nobility + BUYOUT_NOBILITY);
        CHECK(g_Game->FindGirlByID(id) == nullptr);
    }
}

TEST_CASE("patrons: the event asks the player, and the answer goes back to the patrons") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    const int patron = book().best_patron_for(girl);
    REQUIRE(patron >= 0);
    book().offer(girl, patron);
    // the headless game picks the first choice: "She is yours."
    CHECK(scripting::answer_headless_dialogs() >= 2);
    CHECK(book().contract_of(girl.GetID()));
    CHECK(book().pending().Kind == EPending::NONE);
    CHECK(game.sink->has_message_containing(all()[patron].Name + " is " + girl.FullName() + "'s patron now"));
}

TEST_CASE("patrons: the contracts, his satisfaction and the refused patrons are saved") {
    test_game::sHeadlessGame game;
    auto& brothel = townhouse(game);
    sGirl& girl = candidate(brothel);
    sGirl& other = candidate(brothel);
    const int crane = index_of("Edmund Crane");
    const int holt = index_of("Sir Gawen Holt");
    engage(girl, crane);
    book().contract_of(girl.GetID())->Satisfaction = 72;
    book().record_week(girl.GetID(), 72, 512);
    book().offer(other, holt);
    book().answer(false);
    book().last_offer(3);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Patrons");
    doc.InsertEndChild(root);
    book().save(*root);
    book().reset();
    CHECK(book().contracts().empty());
    book().load(root);
    const sContract* c = book().contract_of(girl.GetID());
    REQUIRE(c);
    CHECK(c->Patron == crane);
    CHECK(c->Satisfaction == 72);
    CHECK(c->LastPay == 512);
    CHECK(book().refused_until(holt) == (int)g_Game->get_weeks_played() + REFUSED_WEEKS);
    CHECK(book().last_offer() == 3);
    CHECK(book().describe(girl.GetID()) == "Edmund Crane, satisfied (72), 512 gold a week");
}

TEST_CASE("patrons: the matron does not send a patron's girl to rest") {
    CHECK_FALSE(auto_rest::may_interrupt_job(JOB_PATRONMISTRESS));
    CHECK(auto_rest::may_interrupt_job(JOB_ESCORT));
}


TEST_CASE("patrons: the nobility's favour brings noble guests to your brothels, its scorn keeps them away") {
    using establishment::EClass;
    int poor = 0, middle = 0, rich = 0;
    establishment::clientele(EClass::TOWNHOUSE, 25, poor, middle, rich, 100);
    CHECK(rich == 20);
    CHECK(poor == 20);
    CHECK(middle == 60);
    establishment::clientele(EClass::TOWNHOUSE, 25, poor, middle, rich, -100);
    CHECK(rich == 0);
    CHECK(poor == 40);
    establishment::clientele(EClass::SALON, 25, poor, middle, rich, 50);
    CHECK(rich == 65);
    CHECK(middle == 35);
    // with a rich week of the town
    establishment::clientele(EClass::TOWNHOUSE, 40, poor, middle, rich, 100);
    CHECK(rich == 30);
    CHECK(poor == 10);

    test_game::sHeadlessGame game;
    CHECK(town().explain(EFaction::NOBILITY).find("Up to 1 noble patron may keep") != std::string::npos);
    town().change(EFaction::NOBILITY, 70, "test");
    const std::string text = town().explain(EFaction::NOBILITY);
    CHECK(text.find("Up to 3 noble patrons") != std::string::npos);
    CHECK(text.find("7 points more rich customers") != std::string::npos);
    town().change(EFaction::NOBILITY, -100, "test");
    CHECK(town().explain(EFaction::NOBILITY).find("No noble patron comes") != std::string::npos);
}

TEST_CASE("patrons: her sheet names her patron, his mood, his pay and his taste") {
    test_game::sHeadlessGame game;
    sGirl& girl = candidate(townhouse(game));
    engage(girl, index_of("Edmund Crane"));
    book().record_week(girl.GetID(), 64, 480);
    const sGirlSheet sheet = build_girl_sheet(girl);
    const sSheetSection* found = nullptr;
    for (const auto& page : sheet.pages) {
        for (const auto& section : page.sections) if (section.title == "Patron") found = &section;
    }
    REQUIRE(found);
    auto value = [&](const std::string& label) {
        for (const auto& row : found->rows) if (row.label == label) return row.value;
        return std::string("(none)");
    };
    CHECK(value("Patron") == "Edmund Crane");
    CHECK(value("Mood") == "satisfied (64)");
    CHECK(value("Pays") == "480 gold a week");
    CHECK(found->text.find("Wants mostly company") == 0);
    CHECK(found->text.find("dressed as a maid") != std::string::npos);

    // a girl without a patron has no such section
    sGirl& other = candidate(*game.brothel);
    for (const auto& page : build_girl_sheet(other).pages) {
        for (const auto& section : page.sections) CHECK(section.title != "Patron");
    }
}

// Not run with the other tests: it measures, it does not check. The patron should pay about what the same girl earns
// at her best job (100% to 133% of a grade-A whore: she leaves that work, and the nobility's favour is the rest).
//   WhoreMasterTest -tc="patrons measurement*" --no-skip
// The same refined girls of grade A (all 90, level 5, fame 50, free, love 100, the house takes all), kept healthy, in a
// townhouse and in a salon: four as whores, four as escorts, and fifteen with a patron each, 20 weeks, 3 runs.
TEST_CASE("patrons measurement: the patron's pay against the girl's earnings at work" * doctest::skip()) {
    constexpr int RUNS = 3;
    constexpr int WEEKS = 20;
    constexpr int FROM_WEEK = 5;
    auto prepare = [](sGirl& girl) {
        girl.set_stat(STAT_LEVEL, 5);
        girl.set_stat(STAT_FAME, 50);
        girl.house(100);
    };
    auto keep_healthy = [](cBuilding& brothel) {
        brothel.girls().apply([](sGirl& g) {
            g.set_stat(STAT_HEALTH, 100);
            g.set_stat(STAT_TIREDNESS, 0);
        });
    };
    for (auto c : {establishment::EClass::TOWNHOUSE, establishment::EClass::SALON}) {
        for (JOBS job : {JOB_WHOREBROTHEL, JOB_ESCORT}) {
            double income = 0;
            for (int run = 0; run < RUNS; ++run) {
                g_Dice.seed(7919u * (run + 1));
                test_game::sHeadlessGame game;
                cBuilding& brothel = *game.brothel;
                brothel.set_brothel_class(c);
                for (int i = 0; i < 4; ++i) {
                    sGirl& girl = candidate(brothel);
                    prepare(girl);
                    girl.m_DayJob = girl.m_NightJob = job;
                }
                for (int week = 0; week < WEEKS; ++week) {
                    keep_healthy(brothel);
                    g_Game->NextWeek();
                    scripting::answer_headless_dialogs();
                    if (week >= FROM_WEEK) income += brothel.m_Finance.total_income() / 4.0;
                }
            }
            std::printf("%s, %s: %.0f gold a week for each girl\n", establishment::class_data(c).Name,
                        job == JOB_WHOREBROTHEL ? "whore" : "escort", income / (RUNS * (WEEKS - FROM_WEEK)));
        }
        std::vector<double> pay(all().size()), satisfaction(all().size()), kept(all().size()), health(all().size());
        for (int run = 0; run < RUNS; ++run) {
            g_Dice.seed(104729u * (run + 1));
            test_game::sHeadlessGame game;
            cBuilding& brothel = *game.brothel;
            brothel.set_brothel_class(c);
            std::vector<std::uint64_t> girls;
            for (int p = 0; p < (int)all().size(); ++p) {
                sGirl& girl = candidate(brothel);
                prepare(girl);
                engage(girl, p);
                girls.push_back(girl.GetID());
            }
            // WM_PATRON_HURT=1: the girls heal only as the game heals them, so the rough nights cost their health
            const bool hurt = std::getenv("WM_PATRON_HURT") != nullptr;
            for (int week = 0; week < WEEKS; ++week) {
                if (!hurt) keep_healthy(brothel);
                g_Game->NextWeek();
                scripting::answer_headless_dialogs();
                if (week < FROM_WEEK) continue;
                for (int p = 0; p < (int)all().size(); ++p) {
                    if (const sContract* contract = book().contract_of(girls[p])) pay[p] += contract->LastPay;
                }
            }
            for (int p = 0; p < (int)all().size(); ++p) {
                if (const sContract* contract = book().contract_of(girls[p])) {
                    satisfaction[p] += contract->Satisfaction;
                    kept[p] += 1;
                    if (auto girl = g_Game->FindGirlByID(girls[p])) health[p] += girl->health();
                }
            }
            // why the others left
            for (const auto& message : game.sink->messages) {
                for (const auto& p : all()) {
                    if (message.first.rfind(p.Name, 0) == 0 && message.first.find("patron now") == std::string::npos) {
                        std::printf("    %s\n", message.first.c_str());
                    }
                }
            }
        }
        std::printf("%s, patrons: pay a week (weeks %d-%d), satisfaction and her health at the end, runs he stayed\n",
                    establishment::class_data(c).Name, FROM_WEEK + 1, WEEKS);
        double total = 0;
        for (int p = 0; p < (int)all().size(); ++p) {
            const double mean = pay[p] / (RUNS * (WEEKS - FROM_WEEK));
            total += mean;
            std::printf("  %-28s budget %3d: %4.0f gold, satisfaction %3.0f, health %3.0f, stayed %.0f of %d\n",
                        all()[p].Name.c_str(), all()[p].Budget, mean, kept[p] > 0 ? satisfaction[p] / kept[p] : 0.0,
                        kept[p] > 0 ? health[p] / kept[p] : 0.0, kept[p], RUNS);
        }
        std::printf("  mean %.0f gold a week\n", total / all().size());
    }
}

TEST_CASE("patrons: a taste for it rough is like a fetish: a few bruises, the spanking picture, a happier patron") {
    test_game::sHeadlessGame game;
    g_Dice.seed(13u);
    sGirl& girl = candidate(townhouse(game));
    engage(girl, index_of("Margrave Otto Ravensburg"));
    int rough_nights = 0;
    for (int week = 0; week < 8; ++week) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        g_Game->NextWeek();
        REQUIRE(book().contract_of(girl.GetID()));
        auto& events = girl.GetEvents();
        int nights = 0;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            const auto& event = events.GetMessage(i);
            const std::string& text = event.GetMessage();
            if (text.find("likes it rough") == std::string::npos && text.find("rough with her tonight") == std::string::npos &&
                text.find("spanks her hard") == std::string::npos) continue;
            ++nights;
            const auto image = event.GetImage().BasicImage;
            CHECK((image == EImageBaseType::SPANKING || image == EImageBaseType::BDSM));
        }
        rough_nights += nights;
        // at most 5 health a night, and the weekly healing on top
        CHECK(girl.health() >= 100 - ROUGH_HEALTH[3] * nights - 5);
    }
    CHECK(rough_nights >= 3);
}
