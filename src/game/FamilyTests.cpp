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

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Audience.h"
#include "Factions.h"
#include "Family.h"
#include "Household.h"
#include "Patrons.h"
#include "Prison.h"
#include "SaveFormat.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRng.h"
#include "scripting.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"

// Stage 3 of the changes to the player's house (December 2026): the evenings, the favourite, the wife, and a slave who
// leaves with honours. The rules are in Family.h.

extern cRng g_Dice;

namespace {
    using factions::EFaction;

    family::cFamily& kin() { return g_Game->family(); }
    cBuilding& house() { return *g_Game->buildings().building_with_type(BuildingType::HOUSE); }
    int standing(EFaction faction) { return g_Game->factions().standing(faction); }

    void set_gold(int gold) {
        g_Game->gold().reset();
        g_Game->gold().misc_credit(gold - g_Game->gold().ival());
    }

    void set_talks(int talks) { g_Game->AddTalkCount(talks - g_Game->GetTalkCount()); }

    void neutral() {
        for (EFaction f : {EFaction::GUARD, EFaction::CITY_HALL, EFaction::NOBILITY, EFaction::CHURCH}) {
            g_Game->factions().change(f, -standing(f), "test");
        }
    }

    std::shared_ptr<sGirl> make_girl(int love = 70, bool slave = false) {
        static int number = 0;
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Nell", "", "Hart " + std::to_string(++number));
        for (SKILLS s : SkillsRange) girl->set_skill_direct(s, 50);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY, STAT_SPIRIT}) girl->set_stat(stat, 50);
        for (STATS stat : {STAT_HEALTH, STAT_OBEDIENCE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_HAPPINESS, 60);
        girl->set_stat(STAT_PCLOVE, love);
        girl->set_stat(STAT_PCFEAR, 0);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_LEVEL, 10);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_AccLevel = 2;
        if (slave) girl->set_slave();
        return girl;
    }

    std::shared_ptr<sGirl> in(cBuilding& building, std::shared_ptr<sGirl> girl) {
        building.add_girl(girl);
        return girl;
    }

    std::shared_ptr<sGirl> daughter() {
        auto girl = make_girl();
        girl->raw_traits().add_inherent_trait(traits::YOUR_DAUGHTER);
        girl->raw_traits().update();
        REQUIRE(is_your_daughter(*girl));
        return girl;
    }

    std::shared_ptr<sGirl> favourite(int love = 70, bool slave = false) {
        auto girl = in(house(), make_girl(love, slave));
        girl->m_Evenings = family::FAVOURITE_EVENINGS;
        REQUIRE(family::why_not_favourite(*girl).empty());
        kin().make_favourite(*girl);
        return girl;
    }

    /// A girl who could marry the player today.
    std::shared_ptr<sGirl> bride(cBuilding& home) {
        auto girl = in(home, make_girl());
        girl->m_WeeksPast = family::WEDDING_WEEKS;
        girl->m_Evenings = family::WEDDING_EVENINGS;
        return girl;
    }

    std::shared_ptr<sGirl> wife() {
        set_gold(50000);
        auto girl = bride(house());
        for (int i = 0; i < 100 && !family::is_wife(*girl); ++i) {
            girl->m_ProposalWeek = -1;
            kin().propose(*girl);
        }
        REQUIRE(family::is_wife(*girl));
        return girl;
    }

    void one_evening(sGirl& girl) {
        REQUIRE(kin().begin_evening(girl));
        kin().end_evening(girl);
    }

    void next_week(int weeks = 1) { for (int i = 0; i < weeks; ++i) g_Game->NextWeek(); }

    bool says(const sGirl& girl, const std::string& text) {
        const auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    void save_and_load(const test_game::sHeadlessGame& game) {
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        g_Game->SaveGame(*root);
        g_Game = IGame::CreateGame();
        g_Game->set_message_sink(game.sink);
        g_Game->LoadGame(*root, [](std::string) {});
    }

    /// Answers each choice box with the first option that begins with one of these, and notes what was asked.
    class cAnswers {
    public:
        explicit cAnswers(std::vector<std::string> starts) {
            m_Previous = scripting::set_headless_chooser(
                    [this, starts = std::move(starts)](const std::string& question, const std::vector<std::string>& options) {
                questions.push_back(question);
                offered.insert(offered.end(), options.begin(), options.end());
                std::vector<std::string> wanted = starts;
                if (const std::string start = first ? first(options) : ""; !start.empty()) wanted.insert(wanted.begin(), start);
                for (const auto& start : wanted) {
                    for (std::size_t i = 0; i < options.size(); ++i) if (options[i].rfind(start, 0) == 0) return (int)i;
                }
                return 0;
            });
        }
        ~cAnswers() { scripting::set_headless_chooser(m_Previous); }
        cAnswers(const cAnswers&) = delete;
        cAnswers& operator=(const cAnswers&) = delete;
        bool offers(const std::string& start) const {
            return std::any_of(offered.begin(), offered.end(), [&](const std::string& o) { return o.rfind(start, 0) == 0; });
        }
        std::vector<std::string> questions;
        std::vector<std::string> offered;
        std::function<std::string(const std::vector<std::string>&)> first;      ///< what to look for before the others
    private:
        scripting::HeadlessChooser m_Previous;
    };

    void talk(sGirl& girl) {
        g_Game->TalkToGirl(girl);
        scripting::answer_headless_dialogs();
    }
}

// ---- the evenings ---------------------------------------------------------------------------------------------------

TEST_CASE("evenings: one costs a talk, brings you closer, and shares your time with the lessons") {
    test_game::sHeadlessGame game;
    set_talks(10);
    auto girl = in(*game.brothel, make_girl(40));
    girl->set_stat(STAT_PCFEAR, 10);
    REQUIRE(family::why_no_evening(*girl).empty());
    REQUIRE(kin().begin_evening(*girl));
    CHECK(g_Game->GetTalkCount() == 9);
    CHECK(kin().end_evening(*girl));
    CHECK(girl->m_Evenings == 1);
    CHECK(girl->pclove() == 40 + family::EVENING_LOVE);
    CHECK(girl->happiness() == 60 + family::EVENING_HAPPINESS);
    CHECK(girl->pcfear() == 10 + family::EVENING_FEAR);
    CHECK(family::why_no_evening(*girl) == "you spent an evening with her this week");
    CHECK_FALSE(kin().begin_evening(*girl));
    CHECK(household::why_no_lesson(*girl).empty());     // a lesson on another day

    // five of both together
    std::vector<std::shared_ptr<sGirl>> others;
    for (int i = 0; i < 5; ++i) others.push_back(in(*game.brothel, make_girl()));
    for (int i = 0; i < 2; ++i) CHECK(g_Game->household().give_lesson(*others[i], SKILL_ANAL) > 0);
    for (int i = 2; i < 4; ++i) one_evening(*others[i]);
    CHECK(g_Game->household().lessons() == household::LESSONS_A_WEEK);
    CHECK(family::why_no_evening(*others[4]) == "you have no more time this week");
    CHECK(household::why_no_lesson(*others[4]) == "you have no more time this week");
    CHECK(g_Game->GetTalkCount() == 5);
    next_week();
    CHECK(g_Game->household().lessons() == 0);
    others[4]->set_stat(STAT_TIREDNESS, 0);
    CHECK(family::why_no_evening(*others[4]).empty());
    others[4]->set_stat(STAT_TIREDNESS, 80);
    CHECK(family::why_no_evening(*others[4]) == "she is too tired");
    others[4]->set_stat(STAT_TIREDNESS, 0);
    others[4]->set_stat(STAT_HEALTH, 30);
    CHECK(family::why_no_evening(*others[4]) == "she is too weak");
    others[4]->set_stat(STAT_HEALTH, 90);
    set_talks(0);
    CHECK(family::why_no_evening(*others[4]) == "you have no interaction left for it");
}

TEST_CASE("evenings: a spoiled one does not count and costs love") {
    test_game::sHeadlessGame game;
    set_talks(10);
    auto girl = in(*game.brothel, make_girl(40));
    REQUIRE(kin().begin_evening(*girl));
    kin().spoil_evening();
    CHECK_FALSE(kin().end_evening(*girl));
    CHECK(girl->m_Evenings == 0);
    CHECK(girl->pclove() == 40 + family::SPOILED_LOVE);
    CHECK(girl->happiness() == 60);
    CHECK_FALSE(kin().begin_evening(*girl));            // the week's evening is gone all the same
    auto other = in(*game.brothel, make_girl(40));
    one_evening(*other);                                // the next one starts anew
    CHECK(other->m_Evenings == 1);
}

TEST_CASE("evenings: the talk invites her, and what you put in her drink spoils it") {
    g_Dice.seed(301u);
    test_game::sHeadlessGame game;
    struct sCase { const char* Mix; bool Counts; };
    for (const auto& c : {sCase{"Weak", true}, sCase{"Aphrodisiac", false}, sCase{"Knock-Out", false}}) {
        CAPTURE(c.Mix);
        int asked = 0;
        for (int i = 0; i < 12; ++i) {
            set_talks(10);
            auto girl = in(*game.brothel, make_girl(90));
            girl->set_stat(STAT_OBEDIENCE, 100);
            cAnswers answers({"Invite", "Cocktails", c.Mix, "Lead her back", "Escort", "Gently", "Polite"});
            talk(*girl);
            CAPTURE(answers.offered);
            if (girl->m_EveningWeek < 0) continue;      // she did not want to come
            CHECK(g_Game->GetTalkCount() == 8);
            // now and then she asks for a drink without alcohol
            const bool mixed = std::find(answers.questions.begin(), answers.questions.end(), "How to mix?") != answers.questions.end();
            if (mixed) ++asked;
            CHECK(girl->m_Evenings == (c.Counts || !mixed ? 1 : 0));
            game.brothel->remove_girl(girl.get());
            next_week();
        }
        CHECK(asked > 0);
    }
}

TEST_CASE("family: your daughter, a prisoner and a lord's maid are out of reach") {
    test_game::sHeadlessGame game;
    set_gold(50000);
    auto child = in(house(), daughter());
    child->m_WeeksPast = 60;
    child->m_Evenings = 20;
    for (auto why : {family::why_no_evening(*child), family::why_not_favourite(*child), family::why_no_wedding(*child)}) {
        CHECK(why == "she is your daughter");
    }
    CHECK_FALSE(kin().begin_evening(*child));
    CHECK_FALSE(kin().propose(*child));
    set_talks(10);
    {
        cAnswers answers({"Invite", "Reward", "Praise"});
        talk(*child);
        CHECK_FALSE(answers.offers("Invite"));
        CHECK_FALSE(answers.offers("Talk about you and her"));
        CHECK(answers.offers("Reward"));
    }
    auto prisoner = make_girl();
    prisoner->m_WeeksPast = 60;
    prisoner->m_Evenings = 20;
    g_Game->dungeon().AddGirl(prisoner, DUNGEON_GIRLWHIM);
    CHECK(family::why_no_evening(*prisoner) == "she is your prisoner");
    CHECK(family::why_no_wedding(*prisoner) == "she is your prisoner");
    CHECK_FALSE(kin().propose(*prisoner));
    CHECK(kin().wife() == nullptr);
}

// ---- your favourite -------------------------------------------------------------------------------------------------

TEST_CASE("favourite: three evenings, love, and she lives in the house") {
    test_game::sHeadlessGame game;
    bool slave = false;
    SUBCASE("a free girl") {}
    SUBCASE("a slave") { slave = true; }
    auto girl = in(*game.brothel, make_girl(40, slave));
    CHECK(family::why_not_favourite(*girl) == "she does not live in your house");
    house().add_girl(game.brothel->remove_girl(girl.get()));
    girl->m_Evenings = 2;
    CHECK(family::why_not_favourite(*girl) == "2 of 3 evenings together");
    girl->m_Evenings = 3;
    CHECK(family::why_not_favourite(*girl) == "she does not love you enough");
    girl->set_stat(STAT_PCLOVE, 50);
    CHECK(family::why_not_favourite(*girl).empty());

    kin().make_favourite(*girl);
    CHECK(family::is_favourite(*girl));
    CHECK(kin().favourite() == girl.get());
    CHECK(girl->m_AccLevel == house().max_accommodation());
    set_talks(1);
    girl->m_AccLevel = 0;                               // the player may not take the room from her
    girl->set_stat(STAT_TIREDNESS, 0);
    set_talks(0);
    CHECK(family::why_no_evening(*girl).empty());       // an evening with her costs no more than the talk
    one_evening(*girl);
    CHECK(g_Game->GetTalkCount() == 0);
    const int love = girl->pclove();
    kin().begin_week();
    CHECK(girl->m_AccLevel == house().max_accommodation());
    kin().week_end();
    CHECK(girl->pclove() == love + family::WEEK_LOVE);
}

TEST_CASE("favourite: there is one, and to be replaced hurts") {
    test_game::sHeadlessGame game;
    auto first = favourite();
    auto second = in(house(), make_girl());
    second->m_Evenings = 3;
    kin().make_favourite(*second);
    CHECK_FALSE(family::is_favourite(*first));
    CHECK(family::is_favourite(*second));
    CHECK(first->pclove() == 70 + family::DROPPED_LOVE);
    CHECK(first->happiness() == 60 + family::DROPPED_HAPPINESS);
    CHECK(first->m_AccLevel == 2);
    CHECK(second->pclove() == 70);
    kin().end_favourite();
    CHECK(kin().favourite() == nullptr);
    CHECK(second->m_AccLevel == 2);
    CHECK(second->pclove() == 70 + family::DROPPED_LOVE);
    kin().end_favourite();                              // nobody left
    CHECK(second->pclove() == 70 + family::DROPPED_LOVE);
}

TEST_CASE("favourite: who moves out, is sold, locked up or dies is no longer the one") {
    test_game::sHeadlessGame game;
    auto girl = favourite(70, true);
    SUBCASE("she moves out") {
        game.brothel->add_girl(house().remove_girl(girl.get()));
        kin().begin_week();
        CHECK(girl->pclove() == 70 + family::DROPPED_LOVE);
        CHECK(girl->m_AccLevel == 2);
    }
    SUBCASE("a treatment in the clinic is no move") {
        auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Building.jpg", BuildingType::CLINIC});
        clinic.add_girl(house().remove_girl(girl.get()));
        girl->m_Stay = {&house(), JOB_RESTING, JOB_RESTING};
        kin().begin_week();
        CHECK(family::is_favourite(*girl));
        return;
    }
    SUBCASE("she is sold") {
        cGirls::SellSlaves({girl.get()});
        kin().begin_week();
    }
    SUBCASE("the dungeon") {
        g_Game->dungeon().AddGirl(house().remove_girl(girl.get()), DUNGEON_GIRLWHIM);
        kin().begin_week();
        CHECK(girl->m_AccLevel == 2);
    }
    SUBCASE("she dies") {
        girl->set_stat(STAT_HEALTH, 0);
        kin().week_end();
    }
    CHECK_FALSE(family::is_favourite(*girl));
    CHECK(kin().favourite() == nullptr);
}

TEST_CASE("favourite: at most one of the others is jealous in a week") {
    g_Dice.seed(302u);
    test_game::sHeadlessGame game;
    auto best = favourite();
    std::vector<std::shared_ptr<sGirl>> others;
    for (int i = 0; i < 8; ++i) others.push_back(in(house(), make_girl(70)));
    auto cold = in(house(), make_girl(50));             // does not love you
    auto child = in(house(), daughter());
    auto away = in(*game.brothel, make_girl(70));       // does not see it
    int jealous = 0;
    for (int week = 0; week < 300; ++week) {
        for (auto& girl : others) girl->set_stat(STAT_PCLOVE, 70);
        kin().week_end();
        const int now = (int)std::count_if(others.begin(), others.end(), [](const auto& g) { return g->pclove() < 70; });
        CHECK(now <= 1);
        jealous += now;
    }
    CHECK(jealous > 60);                                // 30 % of 300 weeks
    CHECK(jealous < 120);
    CHECK(cold->pclove() == 50);
    CHECK(child->pclove() == 70);
    CHECK(away->pclove() == 70);
}

// ---- your wife ------------------------------------------------------------------------------------------------------

TEST_CASE("wedding: the chance is that of the design") {
    test_game::sHeadlessGame game;
    neutral();
    auto girl = bride(house());
    auto chance = [&](int love, int disposition, int church, int evenings, int spirit) {
        girl->set_stat(STAT_PCLOVE, love);
        girl->set_stat(STAT_SPIRIT, spirit);
        girl->m_Evenings = evenings;
        auto& player = g_Game->player();
        for (int i = 0; i < 1000 && player.disposition() != disposition; ++i) player.disposition(player.disposition() < disposition ? 1 : -1);
        g_Game->factions().change(EFaction::CHURCH, church - standing(EFaction::CHURCH), "test");
        REQUIRE(standing(EFaction::CHURCH) == church);
        REQUIRE(g_Game->player().disposition() == disposition);
        return family::yes_chance(*girl);
    };
    CHECK(chance(80, 0, 0, 8, 50) == 46);               // a beginner
    CHECK(chance(90, 60, 50, 13, 50) == 75);            // good and loved by the church
    CHECK(chance(80, -30, 0, 8, 50) == 40);             // a feared extortionist
    CHECK(chance(60, -80, -100, 8, 50) == 16);          // cruel, the church against him
    CHECK(chance(80, 0, 0, 8, 100) == 34);              // her spirit
    CHECK(chance(80, 0, 0, 8, 0) == 58);
    CHECK(chance(80, 0, 0, 40, 50) == 56);              // the evenings count up to ten points
    CHECK(chance(100, 80, 100, 40, 0) == 95);
    CHECK(chance(-100, -80, -100, 8, 100) == 5);
}

TEST_CASE("wedding: each of the conditions") {
    test_game::sHeadlessGame game;
    set_gold(50000);
    auto girl = bride(*game.brothel);
    REQUIRE(family::why_no_wedding(*girl).empty());
    SUBCASE("a slave") { girl->set_slave(); CHECK(family::why_no_wedding(*girl) == "she is a slave, set her free first"); }
    SUBCASE("weeks") { girl->m_WeeksPast = 25; CHECK(family::why_no_wedding(*girl) == "with you for 25 of 26 weeks"); }
    SUBCASE("evenings") { girl->m_Evenings = 7; CHECK(family::why_no_wedding(*girl) == "7 of 8 evenings together"); }
    SUBCASE("gold") { set_gold(4999); CHECK(family::why_no_wedding(*girl) == "a wedding costs 5000 gold"); }
    SUBCASE("room") {
        house().m_NumRooms = house().num_girls();
        CHECK(family::why_no_wedding(*girl) == "your house has no room for her");
    }
    SUBCASE("a debt from the prison") { girl->m_PrisonDebt = 100; CHECK(family::why_no_wedding(*girl) == "she still works off her debt"); }
    SUBCASE("a wife") {
        auto other = wife();
        CHECK(family::why_no_wedding(*girl) == "you are married");
        CHECK(family::why_no_wedding(*other) == "she is your wife");
        girl->m_ProposalWeek = -1;
    }
    const int gold = g_Game->gold().ival();
    CHECK_FALSE(kin().propose(*girl));
    CHECK(g_Game->gold().ival() == gold);
    CHECK(girl->m_ProposalWeek == -1);
}

TEST_CASE("wedding: a no costs nothing, a yes changes everything") {
    g_Dice.seed(303u);
    test_game::sHeadlessGame game;
    neutral();
    set_gold(20000);
    auto old = favourite();
    auto girl = bride(*game.brothel);
    girl->m_DayJob = girl->m_NightJob = JOB_BARMAID;
    girl->set_stat(STAT_REFINEMENT, 80);
    CHECK(family::wedding_nobility(*girl) == 3);

    int no = 0;
    while (!kin().propose(*girl)) {
        REQUIRE(++no < 50);
        CHECK(g_Game->gold().ival() == 20000);
        CHECK(girl->pclove() == 70);
        CHECK(family::why_no_wedding(*girl) == "she said no, ask her again in 8 weeks");
        girl->m_ProposalWeek = (int)g_Game->get_weeks_played() - family::ASK_AGAIN_WEEKS;
        CHECK(family::why_no_wedding(*girl).empty());
    }
    CHECK(family::is_wife(*girl));
    CHECK(kin().wife() == girl.get());
    CHECK(girl->has_active_trait(traits::YOUR_WIFE));
    CHECK(g_Game->gold().ival() == 15000);
    CHECK(standing(EFaction::CHURCH) == family::WEDDING_CHURCH);
    CHECK(standing(EFaction::NOBILITY) == 3);
    CHECK(girl->m_Building == &house());
    CHECK(girl->m_DayJob == JOB_RESTING);
    CHECK(family::is_favourite(*girl));
    CHECK(old->pclove() == 70 + family::DROPPED_LOVE);
    CHECK_FALSE(patrons::cPatrons::may_have_patron(*girl));

    // she cannot marry twice, and 44 % of the others would have said yes
    CHECK_FALSE(kin().propose(*girl));
    CHECK(family::yes_chance(*bride(house())) == 45);
}

TEST_CASE("wife: her position is beside the three of the others") {
    g_Dice.seed(304u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    auto assign = [](sGirl& girl, JOBS job) { return g_Game->job_manager().assign_job(girl, job, EJobShift::FULL); };
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 4; ++i) girls.push_back(in(house(), make_girl()));
    CHECK(assign(*mine, JOB_SCRIBE).empty());
    CHECK(assign(*girls[0], JOB_HEADGIRL).empty());
    CHECK(assign(*girls[1], JOB_MISTRESS).empty());
    CHECK(assign(*girls[2], JOB_HOSTESS).empty());      // the fourth in all
    CHECK(assign(*girls[3], JOB_SCRIBE) == "There can be only one Scribe.");
    kin().begin_week();
    g_Game->household().begin_week();
    CHECK(mine->m_DayJob == JOB_SCRIBE);
    CHECK(girls[2]->m_DayJob == JOB_HOSTESS);
    CHECK(household::positions(house()).size() == 4);
    CHECK(household::positions_beside_wife(house()).size() == 3);

    // she may take a place among the hostesses too; without her there would be three positions again
    CHECK(assign(*mine, JOB_HOSTESS).empty());
    CHECK(assign(*girls[3], JOB_SCRIBE) == "Your house has room for three positions, a residence for four.");
    // the only hostess: her position is hers, and another girl cannot join her as the fourth
    CHECK(assign(*girls[2], JOB_SCRIBE).empty());       // she changes hers
    CHECK(assign(*girls[3], JOB_HOSTESS) == "Your house has room for three positions, a residence for four.");

    // when the marriage is over, the fourth position goes
    kin().divorce();
    mine->m_DayJob = mine->m_NightJob = JOB_HOSTESS;
    g_Game->household().begin_week();
    CHECK(household::positions(house()).size() == 3);
}

TEST_CASE("wife: she does not work for customers, and does not share you") {
    g_Dice.seed(305u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    neutral();
    mine->set_stat(STAT_PCLOVE, 80);
    mine->set_stat(STAT_HAPPINESS, 50);
    SUBCASE("she works in the brothel") {
        game.brothel->add_girl(house().remove_girl(mine.get()));
        mine->m_DayJob = JOB_RESTING;
        mine->m_NightJob = JOB_WHOREBROTHEL;
        kin().begin_week();
        CHECK(kin().favourite() == nullptr);            // she does not live in the house any more
        mine->set_stat(STAT_PCLOVE, 80);
        mine->m_NightJob = JOB_RESTING;                 // too tired at the end of the week
        kin().week_end();
        CHECK(mine->pclove() == 80 + family::WORKS_LOVE);
        CHECK(standing(EFaction::CHURCH) == family::WORKS_CHURCH);
        CHECK(says(*mine, "to work for customers"));
        CHECK(family::is_wife(*mine));
    }
    SUBCASE("other work is no matter") {
        mine->m_DayJob = mine->m_NightJob = JOB_HOSTESS;
        kin().begin_week();
        kin().week_end();
        CHECK(standing(EFaction::CHURCH) == 0);
        CHECK(mine->pclove() == 80 + family::WEEK_LOVE);
    }
    SUBCASE("another favourite") {
        favourite();
        CHECK(mine->pclove() == 80 + family::DROPPED_LOVE);
        kin().begin_week();
        kin().week_end();
        CHECK(mine->pclove() == 80 + family::DROPPED_LOVE + family::RIVAL_LOVE);
        CHECK(standing(EFaction::CHURCH) == 0);
    }
}

TEST_CASE("wife: a divorce costs a tenth of your gold and the church") {
    g_Dice.seed(306u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    neutral();
    set_gold(3000);
    g_Game->DepositInBank(97000 - g_Game->GetBankMoney());
    CHECK(family::divorce_share() == 10000);
    kin().divorce();
    CHECK(g_Game->gold().ival() == 0);
    CHECK(g_Game->GetBankMoney() == 90000);
    CHECK(standing(EFaction::CHURCH) == family::DIVORCE_CHURCH);
    CHECK_FALSE(family::is_wife(*mine));
    CHECK_FALSE(mine->has_active_trait(traits::YOUR_WIFE));
    CHECK_FALSE(family::is_favourite(*mine));
    CHECK(kin().leaving(*mine));
    CHECK(family::why_no_evening(*mine) == "she is leaving you");
    CHECK(mine->m_Building == &house());
    kin().divorce();                                    // nobody to part from
    CHECK(g_Game->GetBankMoney() == 90000);
    kin().week_end();
    CHECK(mine->m_Building == nullptr);
    CHECK_FALSE(kin().leaving(*mine));

    g_Game->DepositInBank(1000000);
    CHECK(family::divorce_share() == family::DIVORCE_MAX);
}

TEST_CASE("wife: she runs away, is locked up, enslaved, lost or dead") {
    g_Dice.seed(307u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    neutral();
    set_gold(10000);
    g_Game->WithdrawFromBank(g_Game->GetBankMoney());
    kin().begin_week();
    int church = family::DIVORCE_CHURCH, gold = 10000;
    bool trait = false;
    SUBCASE("she runs away") { mine->run_away(); gold = 9000; }
    SUBCASE("the dungeon") { g_Game->dungeon().AddGirl(house().remove_girl(mine.get()), DUNGEON_GIRLWHIM); }
    SUBCASE("a slave") { mine->set_slave(); }
    SUBCASE("gone") { g_Game->girl_pool().GiveGirl(house().remove_girl(mine.get())); }
    SUBCASE("dead") { mine->set_stat(STAT_HEALTH, 0); church = 0; trait = true; }
    kin().week_end();
    CHECK(kin().wife() == nullptr);
    CHECK_FALSE(family::is_wife(*mine));
    CHECK(mine->has_active_trait(traits::YOUR_WIFE) == trait);
    CHECK(standing(EFaction::CHURCH) == church);
    CHECK(g_Game->gold().ival() == gold);
    kin().week_end();
    CHECK(standing(EFaction::CHURCH) == church);        // once
}

TEST_CASE("wife: the prison of the town does not end the marriage") {
    g_Dice.seed(308u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    neutral();
    g_Game->GetPrison().AddGirl(house().remove_girl(mine.get()));
    kin().begin_week();
    kin().week_end();
    CHECK(family::is_wife(*mine));
    CHECK(kin().wife() == mine.get());
    CHECK(kin().favourite() == nullptr);
    CHECK(standing(EFaction::CHURCH) == 0);
}

// ---- a slave leaves with honours ------------------------------------------------------------------------------------

TEST_CASE("release: after a year she stays or goes, and the others see it") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(2000);
    auto girl = in(house(), make_girl(30, true));
    auto slave = in(*game.brothel, make_girl(70, true));
    auto free = in(*game.brothel, make_girl());
    slave->set_stat(STAT_OBEDIENCE, 50);
    free->set_stat(STAT_OBEDIENCE, 50);
    CHECK(family::why_no_release(*free) == "she is free");
    girl->m_WeeksPast = 51;
    CHECK(family::why_no_release(*girl) == "she has served you for 51 of 52 weeks");
    CHECK(kin().release(*girl, true));
    CHECK(girl->is_slave());
    girl->m_WeeksPast = 52;
    REQUIRE(family::why_no_release(*girl).empty());

    bool stays = false;
    int gold = 2000;
    SUBCASE("she does not love you and leaves") { CHECK_FALSE(kin().release(*girl, true)); }
    SUBCASE("she loves you and stays") { girl->set_stat(STAT_PCLOVE, 40); CHECK(kin().release(*girl, true)); stays = true; }
    SUBCASE("you let her go") { girl->set_stat(STAT_PCLOVE, 90); CHECK_FALSE(kin().release(*girl, false)); gold -= family::FAREWELL_GOLD; }
    CHECK_FALSE(girl->is_slave());
    CHECK(standing(EFaction::CHURCH) == factions::FREEING_CHURCH);
    CHECK(g_Game->gold().ival() == gold);
    CHECK(slave->happiness() == 60 + family::EXAMPLE_HAPPINESS);
    CHECK(slave->obedience() == 50 + family::EXAMPLE_OBEDIENCE);
    CHECK(free->happiness() == 60);
    CHECK(kin().leaving(*girl) == !stays);
    kin().week_end();
    CHECK((girl->m_Building == &house()) == stays);

    // the example works once in eight weeks
    auto next = in(house(), make_girl(70, true));
    next->m_WeeksPast = 60;
    kin().release(*next, true);
    CHECK(slave->happiness() == 60 + family::EXAMPLE_HAPPINESS);
}

// ---- the talk -------------------------------------------------------------------------------------------------------

TEST_CASE("family: the talk about you and her") {
    g_Dice.seed(309u);
    test_game::sHeadlessGame game;
    set_gold(20000);
    set_talks(20);
    auto girl = in(house(), make_girl());
    {
        // the second time she only chats, or "Go Back" would lead here for ever
        cAnswers answers({"Go Back", "Casual"});
        int talks = 0;
        answers.first = [&](const std::vector<std::string>& options) {
            return options[0].rfind("Reward", 0) != 0 ? std::string() : std::string(talks++ == 0 ? "Talk about you" : "Chat");
        };
        talk(*girl);
        CHECK(answers.offers("Make her your favourite (0 of 3 evenings together)"));
        CHECK(answers.offers("Ask her to marry you (with you for 0 of 26 weeks)"));
        CHECK_FALSE(answers.offers("Set her free"));
    }
    girl->m_Evenings = 8;
    girl->m_WeeksPast = 30;
    {
        cAnswers answers({"Talk about you", "Make her your favourite", "Give"});
        talk(*girl);
        CHECK(family::is_favourite(*girl));
    }
    {
        cAnswers answers({"Talk about you", "Ask her"});
        for (int i = 0; i < 30 && !family::is_wife(*girl); ++i) {
            girl->m_ProposalWeek = -1;
            set_talks(5);
            talk(*girl);
        }
        CHECK(family::is_wife(*girl));
        const std::string chance = "says yes with a chance of ";
        CHECK(std::any_of(answers.questions.begin(), answers.questions.end(),
                          [&](const std::string& q) { return q.find(chance) != std::string::npos; }));
    }
    {
        cAnswers answers({"Talk about you", "Divorce her"});
        talk(*girl);
        CHECK_FALSE(family::is_wife(*girl));
        CHECK(kin().leaving(*girl));
    }
    auto slave = in(house(), make_girl(90, true));
    slave->m_WeeksPast = 55;
    {
        cAnswers answers({"Talk about you", "Set her free"});
        talk(*slave);
        CHECK(answers.offers("Set her free and let her go with 500 gold"));
        CHECK_FALSE(slave->is_slave());
        CHECK_FALSE(kin().leaving(*slave));
    }
}

// ---- the week and the save ------------------------------------------------------------------------------------------

TEST_CASE("family: whole weeks run, and the save keeps everything") {
    g_Dice.seed(310u);
    test_game::sHeadlessGame game;
    auto mine = wife();
    mine->m_Evenings = 11;
    auto other = favourite();
    auto slave = in(house(), make_girl(10, true));
    slave->m_WeeksPast = 52;
    CHECK_FALSE(kin().release(*slave, true));
    const auto wife_id = mine->GetID(), other_id = other->GetID(), slave_id = slave->GetID();
    const int proposal = mine->m_ProposalWeek;
    save_and_load(game);

    REQUIRE(kin().wife());
    CHECK(kin().wife()->GetID() == wife_id);
    CHECK(kin().wife()->m_Evenings == 11);
    CHECK(kin().wife()->m_ProposalWeek == proposal);
    CHECK(kin().wife()->has_active_trait(traits::YOUR_WIFE));
    REQUIRE(kin().favourite());
    CHECK(kin().favourite()->GetID() == other_id);
    auto* leaves = house().girls().find_by_id(slave_id);
    REQUIRE(leaves);
    CHECK(kin().leaving(*leaves));
    next_week();
    CHECK(house().girls().find_by_id(slave_id) == nullptr);
    CHECK(says(*kin().wife(), "in the best room of your house"));
    kin().end_favourite();
    CHECK(house().girls().find_by_id(other_id)->m_AccLevel == 2);
    next_week(3);
    CHECK(kin().wife());
}

TEST_CASE("save format 16: the bed warmer who loves you most is your favourite") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="15"><Buildings>
        <Brothel Name="B"><Girls>
            <Girl Name="Ann" ID="11" DayJob="Free Time" NightJob="Bed Warmer" AccLevel="1"><Name Full="Ann Lee"/><Stats><Stat Name="PCLove" Value="99"/></Stats></Girl>
        </Girls></Brothel>
        <House Name="H" NumRooms="8"><Girls>
            <Girl Name="Bea" ID="12" DayJob="Free Time" NightJob="Bed Warmer" AccLevel="3"><Name Full="Bea Moss"/><Stats><Stat Name="PCLove" Value="40"/></Stats></Girl>
            <Girl Name="Cyd" ID="13" DayJob="Free Time" NightJob="Bed Warmer" AccLevel="4"><Name Full="Cyd Fox"/><Stats><Stat Name="PCLove" Value="60"/></Stats></Girl>
            <Girl Name="Dot" ID="14" DayJob="Head Girl" NightJob="Head Girl" PrevNightJob="Bed Warmer"><Name Full="Dot Ray"/></Girl>
        </Girls></House>
    </Buildings></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    const auto report = save_format::upgrade(root);
    CHECK(save_format::format_of(root) == save_format::CURRENT);
    tinyxml2::XMLPrinter printer;
    root.Accept(&printer);
    CHECK(std::string(printer.CStr()).find("Bed Warmer") == std::string::npos);
    const auto* family = root.FirstChildElement("Family");
    REQUIRE(family);
    CHECK(std::string(family->Attribute("Favourite")) == "13");
    CHECK(family->IntAttribute("RoomBefore") == 4);
    REQUIRE(report.Notes.size() == 1);
    CAPTURE(report.Notes[0]);
    CHECK(report.Notes[0].find("Ann Lee, Bea Moss and Cyd Fox have free time now.") != std::string::npos);
    CHECK(report.Notes[0].find("Cyd Fox is your favourite.") != std::string::npos);

    tinyxml2::XMLDocument quiet;
    REQUIRE(quiet.Parse(R"(<Root SaveFormat="15"><Buildings><House Name="H"><Girls/></House></Buildings></Root>)") == tinyxml2::XML_SUCCESS);
    CHECK(save_format::upgrade(*quiet.FirstChildElement("Root")).Notes.empty());
}
