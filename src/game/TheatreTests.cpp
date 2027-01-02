/*
 * Stage 4: the theatre that replaced the film studio. The rules (Theatre.h): the genres, the rehearsal, the show and
 * the titles; the building: the hall, the repertoire, a week of rehearsals and performances, the save; the jobs: the
 * limits, the shifts without work, what the actress is asked for; the repertoire screen; and a measurement of the
 * economy against the model of the study (skipped; run it with --no-skip).
 * The UI test uses SDL's "dummy" video driver. If the environment variable WM_UI_SHOTS is set to a folder,
 * screenshots are written there.
 */
#include <algorithm>
#include <cmath>
#include <deque>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include <tinyxml2.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
#include "cRng.h"
#include "Theatre.h"
#include "SaveFormat.h"
#include "Establishment.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuildingManager.h"
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cTextItem.h"
#include "PageProbe.h"
#include "screens/cScreenRepertoire.h"
#include "screens/cHud.h"
#include "xml/util.h"
#include "Factions.h"
#include "cGirls.h"
#include "TheatreIncidents.h"
#include "TheatrePatrons.h"
#include "TownEvents.h"
#include "ScriptedUI.h"
#include "scripting.h"

extern cRng g_Dice;
extern std::unique_ptr<IGame> g_Game;

using namespace theatre;

namespace {
    sTheatre& add_theatre(int rooms = 20) {
        auto& building = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sTheatre()));
        building.m_NumRooms = rooms;
        building.set_name("Test Theatre");
        return dynamic_cast<sTheatre&>(building);
    }

    /// Not a random girl: random traits could make her refuse work or run away. Her stats and the skills of the
    /// stage are all `value`.
    std::shared_ptr<sGirl> stage_girl(cBuilding& building, JOBS job, int value, const char* name = "Stage") {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Girl");
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 50);
        for (auto stat : {STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY, STAT_CONFIDENCE, STAT_AGILITY,
                          STAT_REFINEMENT, STAT_STRENGTH}) {
            girl->set_stat(stat, value);
        }
        for (auto skill : {SKILL_PERFORMANCE, SKILL_MAGIC, SKILL_CRAFTING, SKILL_SERVICE, SKILL_STRIP}) {
            girl->set_skill(skill, value);
        }
        building.add_girl(girl);
        girl->m_DayJob = job;
        girl->m_NightJob = job;
        return girl;
    }

    void rest(cBuilding& building) {
        building.girls().apply([](sGirl& girl) {
            girl.set_stat(STAT_HEALTH, 100);
            girl.set_stat(STAT_TIREDNESS, 0);
            girl.set_stat(STAT_HAPPINESS, 100);
        });
    }

    int offer_of(const sTheatre& theatre, EGenre genre) {
        for (int i = 0; i < static_cast<int>(theatre.offers().size()); ++i) {
            if (theatre.offers()[i].Genre == genre) return i;
        }
        return -1;
    }

    /// how many of the girl's events of last week contain this text
    int events_with(const sGirl& girl, const std::string& part) {
        int found = 0;
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(part) != std::string::npos) ++found;
        }
        return found;
    }

    sShowInput good_show(EGenre genre, int roles) {
        sShowInput in;
        in.Genre = genre;
        in.Roles = roles;
        in.RoleQuality.assign(roles, 50);
        in.LightPoints = in.SetPoints = crew_need(roles, START_SEATS);
        in.Rehearsed = 100;
        in.TheatreFame = 50;
        in.HeraldPerformance = 100;
        in.CastFame = 20;
        return in;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the rules
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("theatre: six genres, two that ask little, two that ask for caresses and two that ask for sex") {
    std::multiset<int> levels;
    std::set<std::string> keys;
    for (EGenre g : ALL_GENRES) {
        const sGenre& info = genre(g);
        CHECK(info.Genre == g);
        levels.insert(info.Intensity);
        keys.insert(info.Key);
        CHECK(genre_by_key(info.Key) == &info);
        CHECK(info.MinRoles >= 2);
        CHECK(info.MinRoles <= info.MaxRoles);
        // the erotic genres pay a licence to the city hall, and their regulars come back
        CHECK((info.Licence > 0) == (info.Intensity >= 4));
        CHECK(info.Decay <= 0.05);
    }
    CHECK(levels == std::multiset<int>{0, 1, 3, 3, 4, 4});
    CHECK(keys.size() == NUM_GENRES);
    CHECK(genre_by_key("movie") == nullptr);
    // the erotic genres reach a smaller audience, which is easier to please
    CHECK(genre(EGenre::BOUDOIR).Pool < genre(EGenre::FARCE).Pool);
    CHECK(genre(EGenre::BOUDOIR).Threshold < genre(EGenre::ROMANCE).Threshold);
    CHECK(role_demand(EGenre::FARCE).Level == 0);
    CHECK(role_demand(EGenre::BURLESQUE).Primary == EActivity::TEASING);
    CHECK(role_demand(EGenre::BOUDOIR).Primary == EActivity::FUCKING);
}

TEST_CASE("theatre: a bigger or harder play needs more rehearsal; clever actresses and a good director learn faster") {
    sPlay play;
    play.Roles = 3;
    play.Difficulty = 100;
    CHECK(work_needed(play) == doctest::Approx(100));
    play.Roles = 5;
    CHECK(work_needed(play) == doctest::Approx(120));
    play.Difficulty = 120;
    CHECK(work_needed(play) == doctest::Approx(144));

    play.Roles = 3;
    play.Difficulty = 100;
    // an average cast and director learn a three-role play in four weeks, opening it after three
    CHECK(rehearsal_gain(play, 1.0, 1.0) == doctest::Approx(REHEARSAL_PER_WEEK));
    CHECK(rehearsal_gain(play, 1.4, 1.25) == doctest::Approx(REHEARSAL_PER_WEEK * 1.75));
    CHECK(rehearsal_gain(play, 0.5, 1.0) == doctest::Approx(REHEARSAL_PER_WEEK / 2));

    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    auto average = stage_girl(theatre, JOB_ACTRESS, 50);
    auto clever = stage_girl(theatre, JOB_ACTRESS, 90);
    CHECK(learning(*average) == doctest::Approx(1.0));
    CHECK(learning(*clever) == doctest::Approx(1.4));
    clever->gain_trait("Quick Learner");
    CHECK(learning(*clever) == doctest::Approx(1.75));

    CHECK(director_tempo(*average, 100) == doctest::Approx(1.0));
    CHECK(director_tempo(*average, 200) == doctest::Approx(1.25));
    CHECK(director_bonus(*average, 50) == doctest::Approx(0));
    CHECK(director_bonus(*average, 250) == doctest::Approx(0.20));
}

TEST_CASE("theatre: the show draws more spectators with a better cast, a herald, crew and a fresh play") {
    const auto base = evaluate_show(good_show(EGenre::FARCE, 4));
    CHECK(base.Capacity == START_SEATS * EVENINGS);
    CHECK(base.Spectators > 0);
    CHECK(base.Spectators <= base.Capacity);
    CHECK(base.Revenue == static_cast<int>(std::lround(base.Spectators * base.Ticket)));

    auto better = good_show(EGenre::FARCE, 4);
    better.RoleQuality.assign(4, 80);
    CHECK(evaluate_show(better).Demand > base.Demand);
    CHECK(evaluate_show(better).Ticket >= base.Ticket);

    auto no_crew = good_show(EGenre::FARCE, 4);
    no_crew.LightPoints = no_crew.SetPoints = 0;
    CHECK(evaluate_show(no_crew).Strength < base.Strength);

    auto no_herald = good_show(EGenre::FARCE, 4);
    no_herald.HeraldPerformance = -1;
    CHECK(evaluate_show(no_herald).Demand == doctest::Approx(base.Demand * 0.8));

    auto old = good_show(EGenre::FARCE, 4);
    old.Weeks = 10;
    CHECK(evaluate_show(old).Demand < base.Demand);

    // a bigger hall only helps when the town wants more seats than there are
    auto big = good_show(EGenre::FARCE, 4);
    big.RoleQuality.assign(4, 90);
    big.Seats = 60;
    big.LightPoints = big.SetPoints = crew_need(4, 60);
    auto small = big;
    small.Seats = START_SEATS;
    CHECK(evaluate_show(big).Capacity == 360);
    CHECK(evaluate_show(small).Spectators == evaluate_show(small).Capacity);
    CHECK(evaluate_show(big).Spectators > evaluate_show(small).Spectators);

    // the crew a play needs: a quarter of a girl a role, and more above 50 seats
    CHECK(crew_need(4, 30) == doctest::Approx(1.0));
    CHECK(crew_need(4, 100) == doctest::Approx(2.0));
    CHECK(herald_reach(-1) == doctest::Approx(0.8));
    CHECK(herald_reach(100) == doctest::Approx(1.0));
    CHECK(herald_reach(300) == doctest::Approx(1.2));
}

TEST_CASE("theatre: the title of a play comes from the word lists of its genre") {
    test_game::sHeadlessGame game;
    for (EGenre g : ALL_GENRES) {
        std::set<std::string> titles;
        for (int i = 0; i < 20; ++i) {
            auto title = generate_title(g, g_Dice);
            CHECK(title.find(" No. ") == std::string::npos);
            titles.insert(title);
        }
        CHECK(titles.size() >= 10);
    }
    auto offers = generate_offers(g_Dice);
    REQUIRE(offers.size() == NUM_GENRES);
    for (int i = 0; i < NUM_GENRES; ++i) {
        const sPlay& offer = offers[i];
        CHECK(offer.Genre == ALL_GENRES[i]);
        CHECK(offer.Roles >= offer.info().MinRoles);
        CHECK(offer.Roles <= offer.info().MaxRoles);
        CHECK(offer.Difficulty >= 80);
        CHECK(offer.Difficulty <= 120);
        CHECK(static_cast<int>(offer.Cast.size()) == offer.Roles);
    }
}

TEST_CASE("theatre: an actress plays one role of a play; the cast and the run are saved") {
    sPlay play;
    play.Genre = EGenre::ROMANCE;
    play.Title = "The Moonlit Ball";
    play.Roles = 3;
    play.Cast.assign(3, 0);
    play.cast(0, 7);
    play.cast(1, 8);
    CHECK(play.role_of(7) == 0);
    CHECK_FALSE(play.fully_cast());
    play.cast(2, 7);                // she moves to the third role
    CHECK(play.role_of(7) == 2);
    CHECK(play.Cast[0] == 0);
    play.cast(0, 9);
    play.Understudy = 10;
    CHECK(play.fully_cast());
    CHECK(play.in_cast(10));
    play.Rehearsed = 72.5;
    play.Weeks = 3;
    play.TotalRevenue = 2400;

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Play");
    doc.InsertEndChild(el);
    play.save(*el);
    sPlay loaded = sPlay::load(*el);
    CHECK(loaded.Genre == EGenre::ROMANCE);
    CHECK(loaded.Title == play.Title);
    CHECK(loaded.Cast == play.Cast);
    CHECK(loaded.Understudy == 10);
    CHECK(loaded.Rehearsed == doctest::Approx(72.5));
    CHECK(loaded.Weeks == 3);
    CHECK(loaded.TotalRevenue == 2400);

    play.remove_girl(9);
    play.remove_girl(10);
    CHECK(play.Cast[0] == 0);
    CHECK(play.Understudy == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the building and the jobs
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("theatre: the hall grows by ten seats for the price of five rooms, up to 100") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    CHECK(theatre.seats() == START_SEATS);
    CHECK(theatre.offers().size() == NUM_GENRES);       // the first play can be chosen at once
    const int cost = theatre.expansion_cost();
    CHECK(cost > 0);
    g_Game->gold().misc_debit(g_Game->gold().ival());
    CHECK_FALSE(theatre.expand_hall());
    CHECK(theatre.seats() == START_SEATS);
    g_Game->gold().misc_credit(100 * cost);
    CHECK(theatre.expand_hall());
    CHECK(theatre.seats() == START_SEATS + SEATS_STEP);
    while (theatre.expand_hall()) {}
    CHECK(theatre.seats() == MAX_SEATS);
    CHECK_FALSE(theatre.can_expand());
}

TEST_CASE("theatre: one director and at most one herald") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    auto& jobs = g_Game->job_manager();
    auto first = stage_girl(theatre, JOB_RESTING, 50);
    auto second = stage_girl(theatre, JOB_RESTING, 50);
    CHECK(jobs.assign_job(*first, JOB_DIRECTOR, EJobShift::DAY).empty());
    CHECK(first->m_NightJob == JOB_DIRECTOR);       // the theatre jobs are full time
    CHECK_FALSE(jobs.assign_job(*second, JOB_DIRECTOR, EJobShift::DAY).empty());
    CHECK(jobs.assign_job(*second, JOB_HERALD, EJobShift::NIGHT).empty());
    CHECK(second->m_DayJob == JOB_HERALD);
    auto third = stage_girl(theatre, JOB_RESTING, 50);
    CHECK_FALSE(jobs.assign_job(*third, JOB_HERALD, EJobShift::DAY).empty());
    CHECK(jobs.assign_job(*third, JOB_LIGHTING, EJobShift::DAY).empty());
    CHECK(jobs.assign_job(*third, JOB_ACTRESS, EJobShift::DAY).empty());
}

TEST_CASE("theatre: the actress is asked for what the genre of her play shows") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    auto girl = stage_girl(theatre, JOB_ACTRESS, 50);
    const auto* job = dynamic_cast<const cBasicJob*>(g_Game->job_manager().get_job(JOB_ACTRESS));
    REQUIRE(job);
    CHECK(job->demand_for(*girl).Level == 0);       // in no play yet

    theatre.choose_offer(offer_of(theatre, EGenre::BOUDOIR));
    theatre.next()->cast(0, girl->GetID());
    CHECK(job->demand_for(*girl).Level == 4);
    CHECK(job->demand_for(*girl).Primary == EActivity::FUCKING);

    theatre.choose_offer(offer_of(theatre, EGenre::FARCE));
    CHECK(job->demand_for(*girl).Level == 0);       // the boudoir play was dropped
    theatre.next()->cast(0, girl->GetID());
    CHECK(job->demand_for(*girl).Level == 0);

    // how well she plays depends on the genre: beauty counts in a burlesque, not in a farce
    const double farce = theatre_role_performance(*girl, EGenre::FARCE, true);
    const double burlesque = theatre_role_performance(*girl, EGenre::BURLESQUE, true);
    girl->set_stat(STAT_BEAUTY, 100);
    CHECK(theatre_role_performance(*girl, EGenre::FARCE, true) == doctest::Approx(farce));
    CHECK(theatre_role_performance(*girl, EGenre::BURLESQUE, true) > burlesque);
}

TEST_CASE("theatre: a season: rehearsals by day, the premiere, the shows at night") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    g_Game->gold().misc_credit(20000);
    auto director = stage_girl(theatre, JOB_DIRECTOR, 60, "Director");
    auto herald = stage_girl(theatre, JOB_HERALD, 60, "Herald");
    auto light = stage_girl(theatre, JOB_LIGHTING, 60, "Light");
    auto hand = stage_girl(theatre, JOB_STAGEHAND, 60, "Hand");
    std::vector<std::shared_ptr<sGirl>> cast;
    for (int i = 0; i < 6; ++i) cast.push_back(stage_girl(theatre, JOB_ACTRESS, 50 + 5 * i, "Actress"));

    // nothing chosen: nothing happens, and the player is told
    rest(theatre);
    g_Game->NextWeek();
    CHECK(theatre.current() == nullptr);
    CHECK(events_with(*herald, "did not work") == 0);       // nothing to do is not a refusal

    theatre.choose_offer(offer_of(theatre, EGenre::FARCE));
    REQUIRE(theatre.next());
    theatre.next()->Roles = 4;      // the offer has 3 to 6 roles; with 4, one of the six actresses is left over
    theatre.auto_cast(*theatre.next());
    CHECK(theatre.next()->fully_cast());
    CHECK(theatre.next()->Understudy != 0);
    const std::string title = theatre.next()->Title;

    double last = 0;
    int weeks = 0;
    while (!theatre.current() && weeks < 10) {
        rest(theatre);
        g_Game->NextWeek();
        ++weeks;
        if (theatre.next()) {
            CHECK(theatre.next()->Rehearsed > last);
            last = theatre.next()->Rehearsed;
        }
    }
    MESSAGE("the farce opened after ", weeks, " weeks of rehearsal");
    REQUIRE(theatre.current());
    CHECK(theatre.current()->Title == title);
    CHECK(weeks >= 3);
    CHECK(weeks <= 7);

    // the weeks of the run: the shows sell tickets; the herald works by day only
    int revenue = 0;
    for (int week = 0; week < 3; ++week) {
        rest(theatre);
        g_Game->NextWeek();
        CHECK(theatre.last_week().Played);
        revenue += theatre.current()->Revenue;
        CHECK(theatre.current()->Spectators <= theatre.seats() * EVENINGS);
    }
    MESSAGE("three weeks of the farce: ", theatre.current()->TotalSpectators, " spectators, ", revenue, " gold");
    CHECK(theatre.current()->Weeks >= 3);
    CHECK(revenue > 0);
    CHECK(events_with(*herald, "did not work") == 0);
    CHECK(events_with(*herald, "crying") + events_with(*herald, "called the town") >= 1);
    CHECK(events_with(*light, "did not work") == 0);
}

TEST_CASE("theatre: without a director nothing is rehearsed; without its lead the theatre stays dark") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    std::vector<std::shared_ptr<sGirl>> cast;
    for (int i = 0; i < 6; ++i) cast.push_back(stage_girl(theatre, JOB_ACTRESS, 60));
    theatre.choose_offer(offer_of(theatre, EGenre::BOUDOIR));
    theatre.auto_cast(*theatre.next());
    rest(theatre);
    g_Game->NextWeek();
    CHECK(theatre.next()->Rehearsed == doctest::Approx(0));

    // the play is rehearsed; its lead leaves the theatre and nobody steps in
    theatre.next()->Rehearsed = 100;
    theatre.premiere();
    REQUIRE(theatre.current());
    auto lead = theatre.current()->Cast[0];
    theatre.current()->Understudy = 0;
    theatre.girls().apply([&](sGirl& girl) { if (girl.GetID() == lead) girl.m_DayJob = girl.m_NightJob = JOB_RESTING; });
    rest(theatre);
    g_Game->NextWeek();
    CHECK_FALSE(theatre.last_week().Played);
    CHECK(theatre.current()->Weeks == 0);
}

// stage 4d: the actress practises the genre she plays, as the girls of the brothel practise their work
TEST_CASE("theatre: an actress learns what the genre of her play asks") {
    for (EGenre g : {EGenre::FARCE, EGenre::BURLESQUE}) {
        const std::string name = genre(g).Name;
        CAPTURE(name);
        test_game::sHeadlessGame game;
        auto& theatre = add_theatre();
        g_Game->gold().misc_credit(20000);
        stage_girl(theatre, JOB_DIRECTOR, 60, "Director");
        std::vector<std::shared_ptr<sGirl>> cast;
        for (int i = 0; i < 3; ++i) cast.push_back(stage_girl(theatre, JOB_ACTRESS, 20, "Actress"));
        REQUIRE(theatre.choose_offer(offer_of(theatre, g)));
        theatre.next()->Roles = 3;
        theatre.auto_cast(*theatre.next());
        theatre.next()->Rehearsed = 100;
        theatre.premiere();
        const sGirl& lead = *cast[0];
        const int strip = lead.get_skill(SKILL_STRIP), performance = lead.get_skill(SKILL_PERFORMANCE);
        for (int week = 0; week < 4; ++week) {
            rest(theatre);
            g_Game->NextWeek();
            REQUIRE(theatre.last_week().Played);
        }
        const int strip_gain = lead.get_skill(SKILL_STRIP) - strip;
        const int performance_gain = lead.get_skill(SKILL_PERFORMANCE) - performance;
        MESSAGE(name, ": strip +", strip_gain, ", performance +", performance_gain, " in four weeks");
        if (g == EGenre::FARCE) {
            CHECK(strip_gain <= 0);             // a farce teaches no stripping (an unused skill may fade)
            CHECK(performance_gain >= 4);       // its main skill: 1.5 a night while she is bad at it
        } else {
            CHECK(strip_gain >= 4);             // the main skill of the burlesque
            CHECK(performance_gain < strip_gain);
        }
    }
}

// stage 4d: the overview of the repertoire screen; with girls who are rested and do not refuse it is about the first
// week
TEST_CASE("theatre: the estimate of an offer is what its first week brings") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    g_Game->gold().misc_credit(20000);
    stage_girl(theatre, JOB_DIRECTOR, 60, "Director");
    stage_girl(theatre, JOB_HERALD, 60, "Herald");
    stage_girl(theatre, JOB_LIGHTING, 60, "Light");
    stage_girl(theatre, JOB_STAGEHAND, 60, "Hand");
    for (int i = 0; i < 5; ++i) stage_girl(theatre, JOB_ACTRESS, 40 + 10 * i, "Actress");

    const int index = offer_of(theatre, EGenre::FARCE);
    sPlay offer = theatre.offers()[index];
    const sShowResult estimate = theatre.estimate(offer);
    CHECK(estimate.Spectators > 0);
    CHECK(estimate.Capacity == START_SEATS * EVENINGS);

    REQUIRE(theatre.choose_offer(index));
    theatre.auto_cast(*theatre.next());
    theatre.next()->Rehearsed = 100;
    theatre.premiere();
    rest(theatre);
    g_Game->NextWeek();
    REQUIRE(theatre.last_week().Played);
    const sShowResult& real = theatre.last_week().Show;
    MESSAGE("estimated ", estimate.Spectators, " spectators and ", estimate.Revenue, " gold; the week had ",
            real.Spectators, " and ", real.Revenue);
    // the events of the shifts may move a performance a little
    CHECK(real.Quality == doctest::Approx(estimate.Quality).epsilon(0.05));
    CHECK(real.Spectators == doctest::Approx(estimate.Spectators).epsilon(0.1));
    CHECK(real.Revenue == doctest::Approx(estimate.Revenue).epsilon(0.1));

    // a weaker cast is worth less
    theatre.girls().apply([](sGirl& girl) {
        if (girl.m_NightJob == JOB_ACTRESS) girl.set_skill(SKILL_PERFORMANCE, 10);
    });
    CHECK(theatre.estimate(offer).Revenue < estimate.Revenue);
}

TEST_CASE("theatre: saving and loading keeps the hall, the plays and their casts") {
    test_game::sHeadlessGame game;
    auto& theatre = add_theatre();
    g_Game->gold().misc_credit(100000);
    theatre.expand_hall();
    auto girl = stage_girl(theatre, JOB_ACTRESS, 50);
    theatre.choose_offer(offer_of(theatre, EGenre::TABLEAUX));
    theatre.next()->cast(0, girl->GetID());
    theatre.next()->Rehearsed = 100;
    theatre.premiere();
    theatre.choose_offer(offer_of(theatre, EGenre::FARCE));
    theatre.next()->Rehearsed = 30;

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Theatre");
    doc.InsertEndChild(root);
    theatre.save_xml(*root);

    sTheatre loaded;
    loaded.load_xml(*root);
    CHECK(loaded.seats() == START_SEATS + SEATS_STEP);
    REQUIRE(loaded.current());
    REQUIRE(loaded.next());
    CHECK(loaded.current()->Genre == EGenre::TABLEAUX);
    CHECK(loaded.current()->Title == theatre.current()->Title);
    CHECK(loaded.current()->Cast[0] == girl->GetID());
    CHECK(loaded.next()->Genre == EGenre::FARCE);
    CHECK(loaded.next()->Rehearsed == doctest::Approx(30));
    CHECK(loaded.offers().size() == NUM_GENRES);
    CHECK(std::string(loaded.type_str()) == "Theatre");
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the repertoire screen
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    struct sSilentSink : public IMessageSink {
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override {}
        std::vector<std::string> messages;
    };

    /// A game with a theatre (a director, a herald, the crew and five actresses, one play running and one in
    /// rehearsal), and the repertoire screen on top.
    struct sRepertoireUi {
        sRepertoireUi(int width, int height) : width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            g_Game->gold().misc_credit(50000);
            theatre = &add_theatre();
            theatre->set_name("The Velvet Curtain");
            const char* names[] = {"Ilse", "Maren", "Odile", "Rosa", "Sabine"};
            stage_girl(*theatre, JOB_DIRECTOR, 70, "Vera");
            stage_girl(*theatre, JOB_HERALD, 60, "Lotte");
            stage_girl(*theatre, JOB_LIGHTING, 60, "Agnes");
            stage_girl(*theatre, JOB_STAGEHAND, 60, "Berta");
            for (int i = 0; i < 5; ++i) stage_girl(*theatre, JOB_ACTRESS, 45 + 8 * i, names[i]);
            theatre->choose_offer(offer_of(*theatre, EGenre::ROMANCE));
            theatre->auto_cast(*theatre->next());
            theatre->next()->Rehearsed = 100;
            theatre->premiere();
            theatre->current()->Weeks = 2;
            theatre->current()->Spectators = 164;
            theatre->current()->Revenue = 1066;
            theatre->current()->TotalSpectators = 340;
            theatre->current()->TotalRevenue = 2210;
            theatre->choose_offer(offer_of(*theatre, EGenre::BURLESQUE));
            theatre->auto_cast(*theatre->next());
            theatre->next()->Rehearsed = 45;
            theatre->next()->Cast[1] = 0;

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(theatre);
            window_manager().SetHud(std::make_shared<cHud>());
            auto made = std::make_shared<cScreenRepertoire>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push(made->name());
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sRepertoireUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        test_game::cPageProbe page() { return test_game::cPageProbe(screen->page()); }
        std::string text(const std::string& what) { return page().text(what); }
        void press(SDL_Keycode key) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, SDL_KMOD_NONE};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        /// The row of an actress in the list on the right.
        std::string actress(const sGirl& girl) {
            for (int i = 0; i < static_cast<int>(theatre->actresses().size()); ++i) {
                const std::string row = "#actress-" + std::to_string(i);
                if (text(row + " .name") == girl.FullName()) return row;
            }
            FAIL("she is not in the list");
            return "";
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = read_screen(renderer);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        sTheatre* theatre = nullptr;
        cScreenRepertoire* screen = nullptr;
    };
}

TEST_CASE("theatre: the repertoire screen casts the plays and chooses the next one") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1366, 768), std::make_pair(1024, 768)}) {
    CAPTURE(size.first);
    sRepertoireUi ui(size.first, size.second);
    if (!ui.ok) return;
    auto page = ui.page();
    const std::string suffix = "_" + std::to_string(size.first);
    const auto inside = [&](std::initializer_list<const char*> parts) {
        for (const char* what : parts) {
            CAPTURE(what);
            const SDL_Rect at = page.area(what);
            CHECK(at.w > 0);
            CHECK(at.h > 0);
            CHECK(at.x + at.w <= size.first);
            CHECK(at.y + at.h <= size.second);
        }
    };
    // the play in rehearsal is shown first, with a role that nobody plays
    CHECK(ui.screen->shown() == cScreenRepertoire::NEXT);
    CHECK(ui.screen->role() == 1);
    inside({"#house", "#expand", "#nobility", "#no-patrons", "#back", "#show-0", "#show-1", "#show-2", "#premiere-1", "#roles", "#actresses", "#remove", "#fill", "#foot"});
    // what a card says is inside of it
    for (int i = 0; i < 3; ++i) {
        const std::string card = "#show-" + std::to_string(i);
        const SDL_Rect box = page.area(card), note = page.area(card + " .note");
        CHECK(note.y + note.h <= box.y + box.h);
        if (i == 1) CHECK(note.y + note.h <= page.area("#premiere-1").y);
    }
    CHECK(ui.text("#show-0").find("164 of 180 seats, 1 066 gold") != std::string::npos);
    CHECK(ui.text("#show-1").find("45 % learned") != std::string::npos);
    CHECK(ui.text("#show-1 .note") == "Some roles have nobody.");
    CHECK(ui.text("#cast-note").find(" has nobody.") != std::string::npos);
    CHECK(ui.text("#no-patrons").find("No patron supports the theatre yet") == 0);
    CHECK(ui.text("#nobility").find("Neutral 0") == 0);
    ui.save("theatre_repertoire" + suffix);

    // 45 % rehearsed: it cannot open yet
    CHECK(page.disabled("#premiere-1"));
    CHECK(page.tip("#premiere-1") == "It can open from 60 % learned.");

    // the patrons: what each likes and how he feels; the types of the actresses beside them
    {
        namespace tp = theatre::patrons;
        const int sallow = tp::index_of("Baron Evander Sallow");
        const int lark = tp::index_of("Dame Hester Lark");
        ui.theatre->patrons().join(sallow, 0);
        ui.theatre->patrons().member(sallow)->Attitude = 64;
        ui.theatre->patrons().member(sallow)->LastGift = 128;
        ui.theatre->patrons().join(lark, 0);
        ui.theatre->patrons().member(lark)->Attitude = 12;
        const auto cast = ui.theatre->actresses();
        cast[0]->gain_trait("Elegant");
        cast[1]->gain_trait("Cute");
        cast[1]->gain_trait("Tall");
        for (auto* girl : cast) cGirls::CalculateGirlType(*girl);
        ui.screen->init(true);
        const std::string patrons = ui.text("#patrons");
        CHECK(patrons.find("Baron Evander Sallow") != std::string::npos);
        CHECK(patrons.find("Enchanted Romance, Elegant, not Freaky, grade B") != std::string::npos);
        CHECK(patrons.find("delighted 64") != std::string::npos);
        CHECK(patrons.find("Gave 128 gold") != std::string::npos);
        CHECK(patrons.find("Dame Hester Lark") != std::string::npos);
        if (size.first != 1024) CHECK(ui.text(ui.actress(*cast[0]) + " .c-types").find("Elegant") != std::string::npos);
    }

    // a click on an actress gives her the chosen role, and the next role without anybody is chosen
    sPlay& next = *ui.theatre->next();
    CHECK_FALSE(next.fully_cast());
    page.click("#fill");
    CHECK(next.fully_cast());
    CHECK(page.disabled("#remove") == false);
    const auto actresses = ui.theatre->actresses();
    REQUIRE(actresses.size() == 5);
    const auto other = std::find_if(actresses.begin(), actresses.end(), [&](const sGirl* girl) { return girl->GetID() != next.Cast[0]; });
    page.click("#role-0");
    CHECK(ui.text("#role-name") == "Lead");
    page.click(ui.actress(**other) + " .name");
    CHECK(next.Cast[0] == (*other)->GetID());
    CHECK(ui.text("#role-0 .name") == (*other)->FullName());
    page.click("#role-0");
    ui.press(SDLK_DELETE);
    CHECK(next.Cast[0] == 0);
    CHECK(page.disabled("#remove"));
    ui.press(SDLK_F);
    CHECK(next.fully_cast());
    for (int i = 0; i < 20; ++i) ui.press(SDLK_DOWN);
    CHECK(ui.screen->role() == next.Roles);     // the understudy
    page.click(ui.actress(**other) + " .name");
    CHECK(next.Understudy == (*other)->GetID());
    CHECK(next.role_of((*other)->GetID()) == -1);
    ui.press(SDLK_F);
    ui.save("theatre_repertoire_cast" + suffix);

    // the order of the actresses
    page.click("#actresses .c-who");
    CHECK(ui.text("#actress-0 .name") < ui.text("#actress-4 .name"));
    page.click("#actresses .c-who");
    CHECK(ui.text("#actress-0 .name") > ui.text("#actress-4 .name"));

    // the cast of the play now playing
    page.click("#show-0 .title");
    CHECK(ui.screen->shown() == cScreenRepertoire::CURRENT);
    CHECK(ui.text("#roles .top .name") == ui.theatre->current()->Title);

    // a sex genre needs the licence of the city hall; a hostile one does not grant it, and the church minds it
    ui.press(SDLK_3);
    CHECK(ui.screen->shown() == cScreenRepertoire::OFFERS);
    inside({"#offers", "#offer", "#rehearse", "#offer-facts"});
    {
        auto& f = g_Game->factions();
        f.change_tenths(factions::EFaction::CITY_HALL, -50 - f.tenths(factions::EFaction::CITY_HALL), "test");
        const std::string boudoir = "#offer-" + std::to_string(offer_of(*ui.theatre, EGenre::BOUDOIR));
        page.click(boudoir);
        CHECK(ui.text("#notes").find("The church minds it: 2 of its standing each week") != std::string::npos);
        CHECK(ui.text("#notes").find("only from a standing of 0, now -5") != std::string::npos);
        // the overview (stage 4d): the first week with the best cast, the patrons who mind the genre
        CHECK(ui.text("#offer-facts").find("First week") != std::string::npos);
        CHECK(ui.text("#notes").find("for 150 gold a week") != std::string::npos);
        CHECK(ui.text("#offer-patrons").find("Your patrons: Baron Evander Sallow and Dame Hester Lark cannot sit through it.") == 0);
        CHECK(page.disabled("#rehearse"));
        CHECK(page.has_class(boudoir, "off"));
        ui.save("theatre_repertoire_licence" + suffix);
        f.change_tenths(factions::EFaction::CITY_HALL, -f.tenths(factions::EFaction::CITY_HALL), "test");
        page.click(boudoir);
        CHECK(ui.text("#notes").find("the city hall grants it (standing 0)") != std::string::npos);
        CHECK_FALSE(page.disabled("#rehearse"));
    }

    // an offer chosen becomes the next play, cast at once; a patron of the farce loves it
    page.click("#offer-" + std::to_string(offer_of(*ui.theatre, EGenre::FARCE)));
    CHECK(ui.text("#offer-patrons").find("Your patrons: Dame Hester Lark loves it.") == 0);
    CHECK(ui.text("#offer-patrons").find("Of those who may still come, ") != std::string::npos);
    ui.save("theatre_repertoire_offer" + suffix);
    // what was rehearsed is lost, so it asks first
    page.click("#rehearse");
    REQUIRE(window_manager().GetDialog());
    ui.save("theatre_repertoire_drop" + suffix);
    ui.press(SDLK_ESCAPE);
    CHECK(ui.theatre->next()->Genre == EGenre::BURLESQUE);
    page.click("#rehearse");
    ui.press(SDLK_LEFT);
    ui.press(SDLK_RETURN);
    REQUIRE(ui.theatre->next());
    CHECK(ui.theatre->next()->Genre == EGenre::FARCE);
    CHECK(ui.theatre->next()->Cast[0] != 0);
    CHECK(ui.screen->shown() == cScreenRepertoire::NEXT);

    // it opens, and the next one has to be chosen
    ui.theatre->next()->Rehearsed = 70;
    ui.screen->init(true);
    page.click("#premiere-1");
    CHECK(ui.theatre->current()->Genre == EGenre::FARCE);
    CHECK_FALSE(ui.theatre->next());
    CHECK(ui.screen->shown() == cScreenRepertoire::CURRENT);
    ui.press(SDLK_2);
    CHECK(ui.screen->shown() == cScreenRepertoire::OFFERS);

    // the hall grows, if it can be paid
    page.click("#expand");
    CHECK(ui.theatre->seats() == START_SEATS + SEATS_STEP);
    g_Game->gold().reset();
    g_Game->gold().misc_debit(g_Game->gold().ival());
    ui.screen->init(true);
    CHECK(page.disabled("#expand"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       old saves
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("theatre: save format 10: the film studio becomes a theatre, its crew keeps its work") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="9"><Buildings>
        <Brothel Name="The Rose"><Girls>
            <Girl Name="Rosa" DayJob="Brothel Whore" NightJob="Brothel Whore" PrevNightJob="Film Sex"/>
        </Girls></Brothel>
        <MovieStudio Name="Studio" Lot="studio"><Girls>
            <Girl Name="Vera" DayJob="Free Time" NightJob="Director"/>
            <Girl Name="Wanda" DayJob="Free Time" NightJob="Director"/>
            <Girl Name="Lotte" DayJob="Free Time" NightJob="Promoter"/>
            <Girl Name="Agnes" DayJob="Free Time" NightJob="Camera Mage"/>
            <Girl Name="Berta" DayJob="Free Time" NightJob="Crystal Purifier"/>
            <Girl Name="Cora" DayJob="Free Time" NightJob="Stagehand"/>
            <Girl Name="Dora" DayJob="Free Time" NightJob="Film Sex"/>
            <Girl Name="Erna" DayJob="Free Time" NightJob="Fluffer"/>
            <Girl Name="Frida" DayJob="Free Time" NightJob="Free Time"/>
            <Girl Name="Greta" DayJob="Executive" NightJob="Executive"/>
        </Girls></MovieStudio>
    </Buildings>
    <Settings><Setting Name="movies.hype-decay" Value="5"/><Setting Name="user.movies.auto" Value="1"/>
              <Setting Name="balancing.fatigue.regain" Value="2"/></Settings>
    <Movies><Movie Name="Hot Nights"/></Movies></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(report.From == 9);
    CHECK(root.IntAttribute("SaveFormat") == save_format::CURRENT);
    auto* buildings = root.FirstChildElement("Buildings");
    CHECK(buildings->FirstChildElement("MovieStudio") == nullptr);
    auto* theatre = buildings->FirstChildElement("Theatre");
    REQUIRE(theatre);
    CHECK(std::string(theatre->Attribute("Lot")) == "studio");
    CHECK(root.FirstChildElement("Movies") == nullptr);
    int settings = 0;
    for (auto* s = root.FirstChildElement("Settings")->FirstChildElement(); s; s = s->NextSiblingElement()) ++settings;
    CHECK(settings == 1);

    auto job_of = [&](const char* name) {
        for (auto* girl = theatre->FirstChildElement("Girls")->FirstChildElement("Girl"); girl;
             girl = girl->NextSiblingElement("Girl")) {
            if (std::string(girl->Attribute("Name")) == name) {
                CHECK(std::string(girl->Attribute("DayJob")) == girl->Attribute("NightJob"));     // full time
                return std::string(girl->Attribute("NightJob"));
            }
        }
        return std::string("missing");
    };
    CHECK(job_of("Vera") == "Director");
    CHECK(job_of("Wanda") == "Free Time");      // one director
    CHECK(job_of("Lotte") == "Herald");
    CHECK(job_of("Agnes") == "Lighting");
    CHECK(job_of("Berta") == "Lighting");
    CHECK(job_of("Cora") == "Stagehand");
    CHECK(job_of("Dora") == "Free Time");
    CHECK(job_of("Erna") == "Free Time");
    CHECK(job_of("Frida") == "Free Time");
    CHECK(job_of("Greta") == "Executive");
    auto* rosa = buildings->FirstChildElement("Brothel")->FirstChildElement("Girls")->FirstChildElement("Girl");
    CHECK(std::string(rosa->Attribute("PrevNightJob")) == "Free Time");
    CHECK(std::string(rosa->Attribute("NightJob")) == "Brothel Whore");

    REQUIRE(report.Notes.size() == 1);
    MESSAGE(report.Notes.front());
    CHECK(report.Notes.front().find("Wanda") != std::string::npos);
    CHECK(report.Notes.front().find("Dora") != std::string::npos);
    CHECK(report.Notes.front().find("Frida") == std::string::npos);     // she had nothing to do before either
    CHECK(report.Notes.front().find("Repertoire") != std::string::npos);

    // the building loads as a theatre with offers to choose from (the girls of this test are too bare to load)
    test_game::sHeadlessGame game;
    tinyxml2::XMLDocument only_theatre;
    auto* root2 = only_theatre.NewElement("Root");
    only_theatre.InsertEndChild(root2);
    auto* list = only_theatre.NewElement("Buildings");
    root2->InsertEndChild(list);
    auto* clone = theatre->DeepClone(&only_theatre)->ToElement();
    clone->FirstChildElement("Girls")->DeleteChildren();
    list->InsertEndChild(clone);
    g_Game->buildings().LoadXML(*root2);
    auto* th = dynamic_cast<sTheatre*>(g_Game->buildings().building_with_type(BuildingType::THEATRE));
    REQUIRE(th);
    CHECK(th->seats() == START_SEATS);
    CHECK(th->offers().size() == NUM_GENRES);
    CHECK(th->current() == nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the patrons (stage 4b)
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    namespace tp = theatre::patrons;

    int patron_named(const std::string& name) {
        const int index = tp::index_of(name);
        REQUIRE(index >= 0);
        return index;
    }

    /// The study's example: the baron loves Enchanted Romance and elegant actresses, expects grade B, 200 gold.
    tp::sPatron example_baron() {
        tp::sPatron p;
        p.Name = "Example Baron";
        p.Genre = EGenre::ROMANCE;
        p.MaxIntensity = 1;
        p.Likes = FETISH_ELEGANT;
        p.Dislikes = FETISH_FREAKYGIRLS;
        p.Grade = 4;
        p.Budget = 200;
        return p;
    }

    /// A theatre whose play of this genre is running, with its director, lighting girl and stagehand and five
    /// actresses (four roles and the understudy) of this value; the first actress is the lead.
    struct sRunningTheatre {
        sTheatre* Theatre = nullptr;
        std::vector<std::shared_ptr<sGirl>> Actresses;
    };

    sRunningTheatre running_theatre(EGenre g, int value, int fame = 50) {
        sRunningTheatre result;
        g_Game->gold().misc_credit(100000);
        auto& theatre = add_theatre();
        theatre.m_Fame = static_cast<unsigned char>(fame);
        stage_girl(theatre, JOB_DIRECTOR, 60, "Director");
        stage_girl(theatre, JOB_LIGHTING, 60, "Light");
        stage_girl(theatre, JOB_STAGEHAND, 60, "Hand");
        for (int i = 0; i < 5; ++i) {
            auto girl = stage_girl(theatre, JOB_ACTRESS, value, "Actress");
            girl->set_stat(STAT_LEVEL, 10);
            girl->set_skill(SKILL_PERFORMANCE, value);
            result.Actresses.push_back(girl);
        }
        theatre.choose_offer(offer_of(theatre, g));
        sPlay& play = *theatre.next();
        play.Roles = 4;
        play.Cast.assign(4, 0);
        for (int i = 0; i < 4; ++i) play.Cast[i] = result.Actresses[i]->GetID();
        play.Understudy = result.Actresses[4]->GetID();
        play.Rehearsed = 100;
        theatre.premiere();
        result.Theatre = &theatre;
        return result;
    }

    /// The trait, and the types of actress it gives her.
    void give_trait(sGirl& girl, const char* trait) {
        girl.gain_trait(trait);
        cGirls::CalculateGirlType(girl);
    }

    int building_events_with(const cBuilding& building, const std::string& part) {
        int found = 0;
        for (int i = 0; i < building.m_Events.GetNumEvents(); ++i) {
            if (building.m_Events.GetMessage(i).GetMessage().find(part) != std::string::npos) ++found;
        }
        return found;
    }
}

TEST_CASE("theatre patrons: twenty patrons, ten for the clean genres, six for nudity and four for sex") {
    const auto& list = tp::all();
    REQUIRE(list.size() == 20);
    int clean = 0, nude = 0, sex = 0;
    std::set<std::string> names;
    for (const auto& p : list) {
        INFO(p.Name);
        names.insert(p.Name);
        const int intensity = genre(p.Genre).Intensity;
        if (intensity <= 1) ++clean;
        else if (intensity == 3) ++nude;
        else ++sex;
        CHECK(p.MaxIntensity >= intensity);
        CHECK(p.Budget >= 50);
        CHECK(p.Budget <= 300);
        CHECK(p.Grade >= 3);
        CHECK(p.Grade <= 5);
        CHECK(std::string(tp::type_name(p.Likes)) != "");
        CHECK(std::string(tp::type_name(p.Dislikes)) != "");
        CHECK(p.Likes != p.Dislikes);
        CHECK(p.Intro.size() > 40);
        CHECK(tp::evening_level(p) <= p.MaxIntensity);
    }
    CHECK(names.size() == 20);
    CHECK(clean == 10);
    CHECK(nude == 6);
    CHECK(sex == 4);
    // they are not the patrons of the brothels
    CHECK(tp::index_of("Baron Aldric Venmoor") < 0);
}

TEST_CASE("theatre patrons: the rating of a week, as in the study's example of the baron") {
    const tp::sPatron baron = example_baron();
    const std::set<Fetishs> elegant = {FETISH_ELEGANT};
    const std::set<Fetishs> plain;
    const std::set<Fetishs> freaky = {FETISH_FREAKYGIRLS};

    // the lead counts twice: an elegant lead in four roles is 2 of 5
    CHECK(tp::type_share({elegant, plain, plain, plain}, FETISH_ELEGANT) == doctest::Approx(0.4));
    CHECK(tp::type_share({plain, elegant, plain, plain}, FETISH_ELEGANT) == doctest::Approx(0.2));
    CHECK(tp::type_share({plain, plain, plain, plain}, FETISH_ELEGANT) == doctest::Approx(0));
    CHECK(tp::type_share({}, FETISH_ELEGANT) == doctest::Approx(0));

    // Romance of grade B with an elegant lead: 15 + 0 + 16
    CHECK(tp::rate(baron, EGenre::ROMANCE, 4, {elegant, plain, plain, plain}, 0) == 31);
    // the same Romance with a cast of grade C and no elegant actress: 15 - 15 + 0
    CHECK(tp::rate(baron, EGenre::ROMANCE, 3, {plain, plain, plain, plain}, 0) == 0);
    // grade A: +10; a freaky actress in a role: -30 x 1/5
    CHECK(tp::rate(baron, EGenre::ROMANCE, 5, {plain, freaky, plain, plain}, 0) == 15 + 10 - 6);
    // a farce he sits through: 0; a burlesque is beyond what he sits through
    CHECK(tp::genre_points(baron, EGenre::FARCE) == 0);
    CHECK(tp::genre_points(baron, EGenre::BURLESQUE) == -50);
    // the mood of the evening, at most 25 either way
    CHECK(tp::rate(baron, EGenre::ROMANCE, 4, {plain, plain, plain, plain}, 99) == 15 + 25);
    CHECK(tp::rate(baron, EGenre::ROMANCE, 4, {plain, plain, plain, plain}, -99) == 15 - 25);
    // a play he has seen too often: the interest the town lost in it, times 40
    CHECK(tp::stale_points(EGenre::ROMANCE, 0) == 0);
    CHECK(tp::stale_points(EGenre::ROMANCE, 12) == -18);
    CHECK(tp::stale_points(EGenre::ROMANCE, 26) == -29);
    CHECK(tp::stale_points(EGenre::BURLESQUE, 26) == -16);
    CHECK(tp::stale_points(EGenre::FARCE, 1000) == -tp::STALE_PLAY);
    CHECK(tp::rate(baron, EGenre::ROMANCE, 4, {elegant, plain, plain, plain}, 0, 12) == 31 - 18);

    // the attitude moves by a fifth, between -100 and 100
    CHECK(tp::next_attitude(20, 31) == 26);
    CHECK(tp::next_attitude(20, -50) == 10);
    CHECK(tp::next_attitude(98, 40) == 100);
    CHECK(tp::next_attitude(-95, -50) == -100);
    // the gift: budget x attitude / 100 from attitude 20
    CHECK(tp::weekly_gift(baron, 19) == 0);
    CHECK(tp::weekly_gift(baron, 20) == 40);
    CHECK(tp::weekly_gift(baron, 50) == 100);
    CHECK(tp::weekly_gift(baron, 100) == 200);
    // his evening is a dinner; the gifts of the audience
    CHECK(tp::evening_level(baron) == 1);
    CHECK(tp::audience_share(true, 0) == doctest::Approx(0.04));
    CHECK(tp::audience_share(true, 100) == doctest::Approx(0.08));
    CHECK(tp::audience_share(false, 30) == doctest::Approx(0));
    CHECK(tp::audience_share(false, 100) == doctest::Approx(0.03));
    CHECK(tp::taste_text(baron) ==
          "loves Enchanted Romance and elegant actresses, cannot stand freaky ones, expects grade B");
}

TEST_CASE("theatre patrons: who comes, and who does not come back") {
    tp::cBoard board;
    CHECK_FALSE(board.may_offer(29, 100));
    CHECK(board.may_offer(30, 100));

    // a patron who comes to a burlesque sits through it; those who love it come three times as often
    std::map<int, int> seen;
    for (int roll = 0; roll < 1000; ++roll) ++seen[board.candidate(EGenre::BURLESQUE, 100, roll)];
    int fans = 0, others = 0;
    for (const auto& entry : seen) {
        REQUIRE(entry.first >= 0);
        const tp::sPatron& p = tp::all()[entry.first];
        CHECK(p.MaxIntensity >= 3);
        if (p.Genre == EGenre::BURLESQUE) fans += entry.second;
        else others += entry.second;
    }
    CHECK(fans > 0);
    CHECK(others > 0);

    // a member and a refused patron do not come
    const int quill = patron_named("Master Bertram Quill");
    const int lark = patron_named("Dame Hester Lark");
    board.join(quill, 100);
    board.refuse(lark, 100);
    for (int roll = 0; roll < 1000; roll += 7) {
        const int c = board.candidate(EGenre::FARCE, 101, roll);
        CHECK(c != quill);
        CHECK(c != lark);
    }
    CHECK(board.refused_until(lark) == 100 + tp::REFUSED_WEEKS);
    // at most once in four weeks, and at most five patrons
    board.last_offer(100);
    CHECK_FALSE(board.may_offer(50, 103));
    CHECK(board.may_offer(50, 104));
    for (int i = 0; static_cast<int>(board.members().size()) < tp::MAX_PATRONS; ++i) board.join(i, 100);
    CHECK_FALSE(board.may_offer(100, 200));

    // saved by name
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Patrons");
    doc.InsertEndChild(el);
    board.member(quill)->Attitude = 47;
    board.save(*el);
    tp::cBoard loaded;
    loaded.load(el);
    CHECK(loaded.members().size() == board.members().size());
    REQUIRE(loaded.member(quill));
    CHECK(loaded.member(quill)->Attitude == 47);
    CHECK(loaded.refused_until(lark) == 100 + tp::REFUSED_WEEKS);
    CHECK(loaded.last_offer() == 100);
}

TEST_CASE("theatre patrons: a week of the play: the patron rates it, gives, and leaves when he is disappointed") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::ROMANCE, 70);
    sTheatre& theatre = *run.Theatre;
    const int sallow = patron_named("Baron Evander Sallow");     // romance, elegant, grade B, 200 gold
    theatre.patrons().join(sallow, 0);
    for (auto& girl : run.Actresses) give_trait(*girl, "Elegant");
    REQUIRE(run.Actresses[0]->m_FetishTypes.count(FETISH_ELEGANT));

    rest(theatre);
    g_Game->NextWeek();
    REQUIRE(theatre.last_week().Played);
    const tp::sMember* member = theatre.patrons().member(sallow);
    REQUIRE(member);
    MESSAGE("the baron rated the romance ", member->LastRating, " and is at ", member->Attitude);
    // his genre and his type in every role: 15 + 40, and the grade of the cast, +-25 for the evening
    CHECK(member->LastRating >= 15 + 40 - 15 - 25);
    CHECK(member->Attitude > tp::START_ATTITUDE);
    CHECK(member->LastGift == tp::weekly_gift(tp::all()[sallow], member->Attitude));
    CHECK(theatre.last_week().PatronGifts == member->LastGift);
    CHECK(building_events_with(theatre, "Baron Evander Sallow") >= 1);

    // a dark week: no gift, and he minds it
    const int before = member->Attitude;
    theatre.current()->Cast.assign(4, 0);
    theatre.current()->Understudy = 0;
    rest(theatre);
    g_Game->NextWeek();
    CHECK_FALSE(theatre.last_week().Played);
    CHECK(theatre.patrons().member(sallow)->Attitude == before + tp::DARK_WEEK);
    CHECK(theatre.last_week().PatronGifts == 0);

    // a play beyond what he sits through, without his type: at best -50 + 10 for the grade + 25 for his mood, -3
    // or worse; he leaves, and says so
    theatre.patrons().member(sallow)->Attitude = -18;
    for (auto& girl : run.Actresses) {
        girl->lose_trait("Elegant");
        cGirls::CalculateGirlType(*girl);
        REQUIRE_FALSE(girl->m_FetishTypes.count(FETISH_ELEGANT));
    }
    theatre.choose_offer(offer_of(theatre, EGenre::BURLESQUE));
    sPlay& burlesque = *theatre.next();
    burlesque.Roles = 4;
    burlesque.Cast.assign(4, 0);
    for (int i = 0; i < 4; ++i) burlesque.Cast[i] = run.Actresses[i]->GetID();
    burlesque.Rehearsed = 100;
    theatre.premiere();
    for (auto& girl : run.Actresses) girl->set_skill(SKILL_STRIP, 70);
    rest(theatre);
    g_Game->NextWeek();
    REQUIRE(theatre.last_week().Played);
    CHECK_FALSE(theatre.patrons().is_member(sallow));
    CHECK(building_events_with(theatre, "no longer supports") == 1);
}

TEST_CASE("theatre patrons: a play that runs too long bores the patrons, and they say so") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::ROMANCE, 70);
    const int sallow = patron_named("Baron Evander Sallow");
    run.Theatre->patrons().join(sallow, 0);
    run.Theatre->patrons().member(sallow)->Attitude = 80;
    rest(*run.Theatre);
    g_Game->NextWeek();
    CHECK(building_events_with(*run.Theatre, "bores them") == 0);

    // half a year later the same play: -29, more than his genre gives him
    run.Theatre->current()->Weeks = 26;
    int ratings = 0;
    const int weeks = 6;
    for (int week = 0; week < weeks; ++week) {
        rest(*run.Theatre);
        g_Game->NextWeek();
        REQUIRE(run.Theatre->patrons().member(sallow));
        ratings += run.Theatre->patrons().member(sallow)->LastRating;
    }
    CHECK(building_events_with(*run.Theatre, "bores them") == 1);
    MESSAGE("the baron rated the stale romance ", ratings / weeks, " on average");
    // at best his genre, a grade above what he expects and the best mood: 15 + 10 + 25 - 29
    CHECK(ratings / weeks <= tp::FAVOURITE_GENRE + tp::GRADE_ABOVE + tp::MOOD + tp::stale_points(EGenre::ROMANCE, 26));
}

TEST_CASE("theatre patrons: a content patron speaks well of the theatre at court") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70);
    const int quill = patron_named("Master Bertram Quill");
    run.Theatre->patrons().join(quill, 0);
    run.Theatre->patrons().member(quill)->Attitude = 80;
    const int nobility = g_Game->factions().standing(factions::EFaction::NOBILITY);
    rest(*run.Theatre);
    g_Game->NextWeek();
    REQUIRE(run.Theatre->patrons().member(quill)->Attitude >= tp::CONTENT_FROM);
    CHECK(g_Game->factions().standing(factions::EFaction::NOBILITY) > nobility);
}

TEST_CASE("theatre: a well played week wins the nobility without any patron, and the week's report says so") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70);
    rest(*run.Theatre);
    g_Game->NextWeek();
    const int won = run.Theatre->last_week().Nobility;
    CHECK(won >= 2);
    bool told = false;
    auto& events = run.Theatre->m_Events;
    for (int i = 0; i < events.GetNumEvents(); ++i) {
        if (events.GetMessage(i).GetMessage().find("points with the nobility this week") != std::string::npos) told = true;
    }
    CHECK(told);
}

TEST_CASE("theatre patrons: a new patron offers his support after a performance; the answer goes through the script") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70, 25);
    sTheatre& theatre = *run.Theatre;

    // fame 25: nobody hears of the theatre
    for (int week = 0; week < 8; ++week) {
        rest(theatre);
        theatre.m_Fame = 25;
        g_Game->NextWeek();
        CHECK(theatre.patrons().members().empty());
    }

    // fame 60: a patron offers; the headless game answers the script's question the way a player clicking through
    // it would, with the first answer: he joins
    theatre.m_Fame = 60;
    int weeks = 0;
    while (theatre.patrons().members().empty() && weeks < 40) {
        rest(theatre);
        g_Game->NextWeek();
        ++weeks;
    }
    REQUIRE(theatre.patrons().members().size() == 1);
    MESSAGE("the first patron came after ", weeks, " weeks");
    const tp::sMember& member = theatre.patrons().members().front();
    const tp::sPatron& p = tp::all()[member.Patron];
    CHECK(p.MaxIntensity >= genre(EGenre::FARCE).Intensity);
    CHECK(member.Attitude == tp::START_ATTITUDE);
    CHECK(theatre.patrons().question().Kind == tp::EQuestion::NONE);
    CHECK(theatre.patrons().last_offer() == static_cast<int>(g_Game->get_weeks_played()) - 1);

    // the words of an offer: his introduction, what he loves and what he gives (another than the one who joined)
    tp::sQuestion offer;
    offer.Kind = tp::EQuestion::OFFER;
    offer.Patron = patron_named("Alderman Josiah Pell");
    if (theatre.patrons().is_member(offer.Patron)) offer.Patron = patron_named("Master Bertram Quill");
    const tp::sPatron& pell = tp::all()[offer.Patron];
    REQUIRE_FALSE(theatre.patrons().is_member(offer.Patron));
    theatre.patrons().ask(offer);
    const std::string text = tp::script_question_text();
    CHECK(text.find(pell.Intro) == 0);
    CHECK(text.find(tp::taste_text(pell)) != std::string::npos);
    CHECK(text.find(std::to_string(pell.Budget) + " gold a week") != std::string::npos);
    CHECK(tp::script_yes_text() == "Welcome the patron");
    CHECK(tp::script_no_text() == "Decline politely");

    // a refused one stays away
    const std::string refused = tp::script_answer(false);
    CHECK(refused.find("half a year") != std::string::npos);
    CHECK(theatre.patrons().question().Kind == tp::EQuestion::NONE);
    CHECK_FALSE(theatre.patrons().is_member(offer.Patron));
    CHECK(theatre.patrons().refused_until(offer.Patron) > static_cast<int>(g_Game->get_weeks_played()));
}

TEST_CASE("theatre patrons: a delighted patron invites his protégée; she goes, or the patron is offended") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70, 20);
    sTheatre& theatre = *run.Theatre;
    const int quill = patron_named("Master Bertram Quill");     // farce, cool actresses, 80 gold
    const tp::sPatron& p = tp::all()[quill];
    theatre.patrons().join(quill, 0);
    // the protégée is the actress of his type with the best role
    CHECK(theatre.protegee_of(p) == nullptr);
    give_trait(*run.Actresses[2], "Cool Person");
    give_trait(*run.Actresses[1], "Cool Person");
    REQUIRE(run.Actresses[1]->m_FetishTypes.count(FETISH_COOLGIRLS));
    sGirl& girl = *run.Actresses[1];
    CHECK(theatre.protegee_of(p) == &girl);

    // at attitude 60 he asks (the headless game says yes for the player); she is willing (obedience and happiness
    // 100, a dinner) and comes back with his gift
    int weeks = 0;
    while (theatre.patrons().member(quill)->LastEvening < 0 && weeks < 30) {
        rest(theatre);
        theatre.m_Fame = 20;            // no new patron
        theatre.patrons().member(quill)->Attitude = 90;
        g_Game->NextWeek();
        ++weeks;
    }
    REQUIRE(theatre.patrons().member(quill)->LastEvening >= 0);
    MESSAGE("he asked after ", weeks, " weeks");
    CHECK(events_with(girl, "spent dinner and an evening of conversation at his house with Master Bertram Quill") == 1);
    // not again for eight weeks
    const int asked = theatre.patrons().member(quill)->LastEvening;
    for (int week = 0; week < tp::EVENING_EVERY_WEEKS - 1; ++week) {
        rest(theatre);
        theatre.patrons().member(quill)->Attitude = 90;
        g_Game->NextWeek();
        CHECK(theatre.patrons().member(quill)->LastEvening == asked);
    }

    // the gift: half for her, half for the theatre, and fame
    tp::sQuestion evening;
    evening.Kind = tp::EQuestion::EVENING;
    evening.Patron = quill;
    evening.Girl = girl.GetID();
    theatre.patrons().ask(evening);
    CHECK(theatre.question_text().find("dinner and an evening of conversation at his house") != std::string::npos);
    const int money = girl.m_Money;
    const int fame = girl.fame();
    const int gold = g_Game->gold().ival();
    const int attitude = theatre.patrons().member(quill)->Attitude;
    const std::string result = theatre.answer(true);
    CHECK(result.find("delighted") != std::string::npos);
    CHECK(girl.m_Money == money + p.Budget - p.Budget / 2);
    CHECK(g_Game->gold().ival() == gold + p.Budget / 2);
    CHECK(girl.fame() == fame + tp::EVENING_FAME);
    CHECK(theatre.patrons().member(quill)->Attitude == std::min(100, attitude + tp::EVENING_THANKS));

    // the player declines: the patron is offended
    theatre.patrons().ask(evening);
    const int before = theatre.patrons().member(quill)->Attitude;
    theatre.answer(false);
    CHECK(theatre.patrons().member(quill)->Attitude == before + tp::EVENING_REFUSED);
}

TEST_CASE("theatre patrons: the audience gives the lead and the famous actresses gifts; the theatre keeps half") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70);
    sTheatre& theatre = *run.Theatre;
    run.Actresses[0]->set_stat(STAT_FAME, 0);
    run.Actresses[1]->set_stat(STAT_FAME, 80);
    run.Actresses[2]->set_stat(STAT_FAME, 20);
    rest(theatre);
    g_Game->NextWeek();
    REQUIRE(theatre.last_week().Played);
    const int revenue = theatre.last_week().Show.Revenue;
    MESSAGE("takings ", revenue, ", the theatre's half of the gifts ", theatre.last_week().AudienceGifts);
    CHECK(events_with(*run.Actresses[0], "showered") == 1);     // the lead
    CHECK(events_with(*run.Actresses[1], "showered") == 1);     // famous
    CHECK(events_with(*run.Actresses[2], "showered") == 0);     // neither
    CHECK(theatre.last_week().AudienceGifts > 0);
    CHECK(theatre.last_week().AudienceGifts <= revenue * tp::MAX_GIFTS * tp::THEATRE_SHARE + 2);
}

TEST_CASE("theatre patrons: the patrons of a theatre are saved with it") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70);
    const int quill = patron_named("Master Bertram Quill");
    run.Theatre->patrons().join(quill, 3);
    run.Theatre->patrons().member(quill)->Attitude = 64;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Theatre");
    doc.InsertEndChild(root);
    run.Theatre->save_xml(*root);
    sTheatre loaded;
    loaded.load_xml(*root);
    REQUIRE(loaded.patrons().member(quill));
    CHECK(loaded.patrons().member(quill)->Attitude == 64);
    CHECK(loaded.patrons().member(quill)->Since == 3);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       censorship and the incidents (stage 4c)
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    namespace ti = theatre::incidents;

    void set_standing(factions::EFaction faction, int points) {
        auto& f = g_Game->factions();
        f.change_tenths(faction, points * 10 - f.tenths(faction), "test");
    }

    /// Starts the incident after the week and answers it with the choices given.
    test_game::cScriptedUI run_incident(sTheatre& theatre, ti::EIncident incident, std::deque<int> choices) {
        test_game::cScriptedUI ui(std::move(choices));
        {
            test_game::sScopedUI scoped(ui);
            REQUIRE(theatre.start_incident(incident));
            ui.answer_all();
        }
        CHECK(theatre.incident().Kind == ti::EIncident::NONE);
        return ui;
    }

    /// A week of the play, without the random incidents.
    void play_week(sTheatre& theatre) {
        rest(theatre);
        g_Game->NextWeek();
        REQUIRE(theatre.last_week().Played);
    }
}

TEST_CASE("theatre censorship: a week of nudity costs the church half a point of its standing, a week of sex two") {
    CHECK(genre(EGenre::FARCE).ChurchTenths == 0);
    CHECK(genre(EGenre::ROMANCE).ChurchTenths == 0);
    CHECK(genre(EGenre::BURLESQUE).ChurchTenths == 5);
    CHECK(genre(EGenre::TABLEAUX).ChurchTenths == 5);
    CHECK(genre(EGenre::BACCHANALIA).ChurchTenths == 20);
    CHECK(genre(EGenre::BOUDOIR).ChurchTenths == 20);

    for (EGenre g : {EGenre::FARCE, EGenre::BURLESQUE, EGenre::BACCHANALIA}) {
        test_game::sHeadlessGame game;
        auto run = running_theatre(g, 70);
        set_standing(factions::EFaction::CHURCH, 0);
        play_week(*run.Theatre);
        const std::string name = genre(g).Name;
        CAPTURE(name);
        CHECK(run.Theatre->last_week().Church == genre(g).ChurchTenths);
        // the standing began the week at 0, so it did not drift; the girls do not go to church
        CHECK(g_Game->factions().tenths(factions::EFaction::CHURCH) == -genre(g).ChurchTenths);
        if (g != EGenre::FARCE) CHECK(building_events_with(*run.Theatre, "The church preaches against it") == 1);
    }
}

TEST_CASE("theatre censorship: the city hall grants the licence for sex on the stage, and withdraws it") {
    test_game::sHeadlessGame game;
    using factions::EFaction;
    auto run = running_theatre(EGenre::FARCE, 70);
    sTheatre& theatre = *run.Theatre;
    CHECK_FALSE(theatre.licensed());
    const int bacchanalia = offer_of(theatre, EGenre::BACCHANALIA);

    // below 0 the city hall grants no licence: the sex genres cannot be chosen
    set_standing(EFaction::CITY_HALL, -5);
    CHECK_FALSE(theatre.licence_available());
    CHECK_FALSE(theatre.may_choose(bacchanalia));
    CHECK(theatre.may_choose(offer_of(theatre, EGenre::BURLESQUE)));
    CHECK_FALSE(theatre.choose_offer(bacchanalia));
    CHECK_FALSE(theatre.next());

    // from 0 it does
    set_standing(EFaction::CITY_HALL, 0);
    REQUIRE(theatre.choose_offer(bacchanalia));
    CHECK(theatre.licensed());
    sPlay& next = *theatre.next();
    next.Roles = 4;
    next.Cast.assign(4, 0);
    for (int i = 0; i < 4; ++i) next.Cast[i] = run.Actresses[i]->GetID();
    next.Rehearsed = 100;
    for (auto& girl : run.Actresses) {
        for (auto skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_GROUP, SKILL_LESBIAN}) girl->set_skill(skill, 70);
        girl->set_stat(STAT_LIBIDO, 90);
    }
    REQUIRE(theatre.can_premiere());
    theatre.premiere();
    play_week(theatre);
    CHECK(theatre.last_week().Licence == genre(EGenre::BACCHANALIA).Licence);

    // a hostile city hall withdraws it: the play is not played, the girls of the night have no work
    set_standing(EFaction::CITY_HALL, -25);
    rest(theatre);
    g_Game->NextWeek();
    CHECK_FALSE(theatre.licensed());
    CHECK_FALSE(theatre.last_week().Played);
    CHECK(theatre.last_week().Suspended);
    CHECK(theatre.last_week().Licence == 0);
    CHECK(theatre.playing() == nullptr);
    CHECK(building_events_with(theatre, "withdraws the licence") == 1);

    // between -20 and 0 it does not grant it again
    set_standing(EFaction::CITY_HALL, -10);
    rest(theatre);
    g_Game->NextWeek();
    CHECK_FALSE(theatre.licensed());
    CHECK(theatre.last_week().Suspended);

    // nor can another sex play be chosen
    CHECK_FALSE(theatre.may_choose(offer_of(theatre, EGenre::BOUDOIR)));

    // from 0 again
    set_standing(EFaction::CITY_HALL, 0);
    play_week(theatre);
    CHECK(theatre.licensed());
    CHECK(building_events_with(theatre, "grants the theatre the licence for sex on the stage again") == 1);

    // without a sex play the licence lapses
    REQUIRE(theatre.choose_offer(offer_of(theatre, EGenre::FARCE)));
    theatre.next()->Cast.assign(theatre.next()->Roles, 0);
    theatre.auto_cast(*theatre.next());
    theatre.next()->Rehearsed = 100;
    theatre.premiere();
    play_week(theatre);
    CHECK_FALSE(theatre.licensed());
}

TEST_CASE("theatre censorship: the licence is saved; a theatre of an older save keeps the licence of its sex play") {
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::BOUDOIR, 70);
    REQUIRE(run.Theatre->licensed());
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Building");
    doc.InsertEndChild(root);
    run.Theatre->save_xml(*root);
    {
        sTheatre loaded;
        loaded.load_xml(*root);
        CHECK(loaded.licensed());
    }
    // stage 4b saved no licence and no incidents
    auto* stage = root->FirstChildElement("Stage");
    stage->DeleteAttribute("Licensed");
    stage->DeleteChild(stage->FirstChildElement("Incidents"));
    sTheatre older;
    older.load_xml(*root);
    CHECK(older.licensed());
}

TEST_CASE("theatre incidents: the rules") {
    CHECK(ti::critic_verdict(6, 100) == 2);     // S
    CHECK(ti::critic_verdict(5, 100) == 2);     // A
    CHECK(ti::critic_verdict(4, 100) == 1);     // B
    CHECK(ti::critic_verdict(3, 100) == 1);     // C
    CHECK(ti::critic_verdict(2, 100) == 0);     // D
    CHECK(ti::critic_verdict(5, 70) == 1);      // rushed
    CHECK(ti::critic_verdict(3, 60) == 0);
    CHECK(ti::critic_verdict(2, 60) == 0);
    CHECK(ti::review_of(2) == 1);
    CHECK(ti::review_of(0) == -1);
    CHECK(ti::dinner_chance(100, 100) == 90);
    CHECK(ti::dinner_chance(40, 60) == 50);
    CHECK(ti::dinner_chance(0, 0) == 10);
    CHECK(ti::taming_chance(0) == 20);
    CHECK(ti::taming_chance(40) == 50);
    CHECK(ti::taming_chance(100) == 95);
    CHECK(ti::admirer_offer(20, 50) == 260);
    CHECK(ti::admirer_offer(60, 80) == 470);
    CHECK(ti::wants_the_lead(80, 10, 60, 10));
    CHECK_FALSE(ti::wants_the_lead(70, 10, 60, 10));
    CHECK(ti::wants_the_lead(50, 40, 60, 20));

    // the review raises or lowers the interest of the town for the whole run
    sShowInput in;
    in.Genre = EGenre::ROMANCE;
    in.Roles = 4;
    in.RoleQuality = {30, 30, 30, 30};
    const double plain = evaluate_show(in).Interest;
    in.Review = 1;
    CHECK(evaluate_show(in).Interest == doctest::Approx(plain * (1 + REVIEW_EFFECT)));
    in.Review = -1;
    CHECK(evaluate_show(in).Interest == doctest::Approx(plain * (1 - REVIEW_EFFECT)));

    // the critic comes to every premiere; the others not too soon after another, nor after themselves
    ti::cLog log;
    CHECK(log.may_come(ti::EIncident::CRYSTALS, 0));
    log.came(ti::EIncident::CRYSTALS, 10);
    CHECK_FALSE(log.may_come(ti::EIncident::ADMIRER, 10 + ti::PAUSE_WEEKS - 1));
    CHECK(log.may_come(ti::EIncident::ADMIRER, 10 + ti::PAUSE_WEEKS));
    CHECK_FALSE(log.may_come(ti::EIncident::CRYSTALS, 10 + ti::REPEAT_WEEKS - 1));
    CHECK(log.may_come(ti::EIncident::CRYSTALS, 10 + ti::REPEAT_WEEKS));
    CHECK(log.may_come(ti::EIncident::CRITIC, 11));
    log.came(ti::EIncident::CRITIC, 12);
    CHECK(log.last_week() == 10);
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Incidents");
    doc.InsertEndChild(el);
    log.save(*el);
    ti::cLog loaded;
    loaded.load(el);
    CHECK(loaded.week_of(ti::EIncident::CRYSTALS) == 10);
    CHECK(loaded.week_of(ti::EIncident::CRITIC) == 12);
    CHECK(loaded.week_of(ti::EIncident::ADMIRER) == -1000);
    CHECK(loaded.last_week() == 10);
}

TEST_CASE("theatre incidents: the critic reviews the premiere") {
    for (int choice : {0, 1, 2}) {
        CAPTURE(choice);
        test_game::sHeadlessGame game;
        auto run = running_theatre(EGenre::ROMANCE, 70);
        sTheatre& theatre = *run.Theatre;
        play_week(theatre);
        REQUIRE(theatre.last_week().Premiere);
        CHECK(theatre.incident_fits(ti::EIncident::CRITIC));
        const int honest = ti::critic_verdict(establishment::grade_of(2 * theatre.last_week().Show.Quality),
                                              theatre.current()->Rehearsed);
        const int fame = theatre.m_Fame;
        const long gold = g_Game->gold().ival();
        const int tired = run.Actresses[0]->tiredness();

        auto ui = run_incident(theatre, ti::EIncident::CRITIC, {choice});
        REQUIRE(ui.offered.size() == 1);
        CHECK(ui.offered[0].size() == 3);
        CHECK(ui.offered[0][1].find("dine with") != std::string::npos);
        CHECK(ui.said("critic of the town gazette"));
        const int review = theatre.current()->Review;
        MESSAGE("honest verdict ", honest, " (cast quality ", theatre.last_week().Show.Quality, "), review ", review);
        if (choice == 0) {
            CHECK(review == ti::review_of(honest));
            CHECK(theatre.m_Fame == fame + (review > 0 ? ti::REVIEW_FAME : review < 0 ? -ti::REVIEW_FAME : 0));
            CHECK(g_Game->gold().ival() == gold);
        } else if (choice == 1) {
            CHECK(run.Actresses[0]->tiredness() == tired + ti::DINNER_TIREDNESS);
            CHECK(review >= ti::review_of(honest));
        } else if (ui.said("pockets")) {
            CHECK(review == std::min(1, ti::review_of(honest) + 1));
            CHECK(g_Game->gold().ival() == gold - ti::CRITIC_BRIBE);
        } else {
            CHECK(ui.said("tried to buy its critic"));
            CHECK(review == -1);
            CHECK(g_Game->gold().ival() == gold);
        }
        // the next weeks: no premiere, no critic
        play_week(theatre);
        CHECK_FALSE(theatre.incident_fits(ti::EIncident::CRITIC));
        CHECK(theatre.current()->Review == review);
    }
}

TEST_CASE("theatre incidents: a crystal cracks; the lighting girl tames it with her magic, or the evening is lost") {
    for (int choice : {0, 1}) {
        CAPTURE(choice);
        test_game::sHeadlessGame game;
        auto run = running_theatre(EGenre::FARCE, 70);
        sTheatre& theatre = *run.Theatre;
        sGirl* light = theatre.girls().get_first_girl([](const sGirl& g) { return g.m_NightJob == JOB_LIGHTING; });
        REQUIRE(light);
        light->set_stat(STAT_LEVEL, 30);
        light->set_skill(SKILL_MAGIC, 100);
        light->set_stat(STAT_FAME, 0);
        play_week(theatre);
        REQUIRE(theatre.incident_fits(ti::EIncident::CRYSTALS));
        const int chance = ti::taming_chance(light->get_skill(SKILL_MAGIC));
        MESSAGE("magic ", light->get_skill(SKILL_MAGIC), ": ", chance, "%");
        theatre.m_Fame = 50;
        light->set_stat(STAT_HEALTH, 100);
        const long gold = g_Game->gold().ival();
        const int refund = static_cast<int>(std::lround(theatre.last_week().Show.Revenue / double(EVENINGS)));

        auto ui = run_incident(theatre, ti::EIncident::CRYSTALS, {choice});
        CHECK(ui.offered[0][0].find(std::to_string(chance) + "%") != std::string::npos);
        if (choice == 1) {
            CHECK(g_Game->gold().ival() == gold - refund);
            CHECK(theatre.m_Fame == 50 + ti::STOPPED_FAME);
            CHECK(light->health() == 100);
        } else if (ui.said("sings the crystal quiet")) {
            CHECK(theatre.m_Fame == 50 + ti::TAMED_FAME);
            CHECK(light->fame() == ti::TAMED_FAME);
            CHECK(g_Game->gold().ival() == gold);
        } else {
            CHECK(theatre.m_Fame == 50 + ti::BURST_FAME);
            CHECK(light->health() == 100 + ti::BURST_HEALTH);
            CHECK(g_Game->gold().ival() == gold - refund);
        }
    }
    // without a lighting girl nothing cracks
    test_game::sHeadlessGame game;
    auto run = running_theatre(EGenre::FARCE, 70);
    run.Theatre->girls().apply([](sGirl& g) { if (g.m_NightJob == JOB_LIGHTING) g.m_DayJob = g.m_NightJob = JOB_RESTING; });
    play_week(*run.Theatre);
    CHECK_FALSE(run.Theatre->incident_fits(ti::EIncident::CRYSTALS));
}

TEST_CASE("theatre incidents: an admirer wants the most famous actress of the cast") {
    {
        test_game::sHeadlessGame game;
        auto run = running_theatre(EGenre::FARCE, 70);
        play_week(*run.Theatre);
        CHECK_FALSE(run.Theatre->incident_fits(ti::EIncident::ADMIRER));     // nobody has fame 20
    }
    for (int choice : {0, 1, 2}) {
        for (int libido : {20, 80}) {
            CAPTURE(choice);
            CAPTURE(libido);
            test_game::sHeadlessGame game;
            auto run = running_theatre(EGenre::FARCE, 70);
            sGirl& star = *run.Actresses[2];
            star.set_stat(STAT_FAME, 40);
            play_week(*run.Theatre);
            REQUIRE(run.Theatre->incident_fits(ti::EIncident::ADMIRER));
            star.set_stat(STAT_LIBIDO, libido);
            star.set_stat(STAT_HAPPINESS, 50);
            star.set_stat(STAT_TIREDNESS, 0);
            star.m_Money = 0;
            const long gold = g_Game->gold().ival();
            const int offer = ti::admirer_offer(star.fame(), star.beauty());

            auto ui = run_incident(*run.Theatre, ti::EIncident::ADMIRER, {choice});
            CHECK(ui.said(std::to_string(offer) + " gold for a night with her"));
            CHECK(ui.said(star.FullName()));
            if (choice == 0) {
                if (ui.said("refuses to be sold")) {
                    CHECK(g_Game->gold().ival() == gold);
                } else {
                    CHECK(g_Game->gold().ival() == gold + offer);
                    CHECK(star.tiredness() == ti::NIGHT_TIREDNESS);
                    CHECK(star.happiness() == (libido >= ti::NIGHT_LIBIDO ? 53 : 45));
                }
            } else if (choice == 1) {
                CHECK(g_Game->gold().ival() == gold);
                CHECK(star.m_Money == (libido >= ti::OWN_CHOICE_LIBIDO ? offer : 0));
                CHECK(star.happiness() == (libido >= ti::OWN_CHOICE_LIBIDO ? 55 : 52));
            } else {
                CHECK(g_Game->gold().ival() == gold);
                CHECK(star.happiness() == 53);
            }
        }
    }
}

TEST_CASE("theatre incidents: an actress who plays better than the lead wants the lead") {
    for (int choice : {0, 1, 2}) {
        CAPTURE(choice);
        test_game::sHeadlessGame game;
        auto run = running_theatre(EGenre::FARCE, 70);
        sTheatre& theatre = *run.Theatre;
        sGirl& lead = *run.Actresses[0];
        sGirl& rival = *run.Actresses[2];
        rival.SetName("Rival", "", "Girl");
        play_week(theatre);
        CHECK_FALSE(theatre.incident_fits(ti::EIncident::JEALOUSY));     // all of them alike

        // the lead falls behind, and the rival plays best of the others
        for (auto stat : {STAT_CHARISMA, STAT_AGILITY, STAT_CONFIDENCE, STAT_BEAUTY}) {
            lead.set_stat(stat, 40);
            rival.set_stat(stat, 95);
        }
        lead.set_skill(SKILL_PERFORMANCE, 40);
        rival.set_skill(SKILL_PERFORMANCE, 95);
        play_week(theatre);
        REQUIRE(theatre.incident_fits(ti::EIncident::JEALOUSY));
        if (choice == 2) {
            REQUIRE(theatre.choose_offer(offer_of(theatre, EGenre::ROMANCE)));
            theatre.auto_cast(*theatre.next());
        }
        for (auto* girl : {&lead, &rival}) girl->set_stat(STAT_HAPPINESS, 50);
        const std::uint64_t next_lead = theatre.next() ? theatre.next()->Cast[0] : 0;

        auto ui = run_incident(theatre, ti::EIncident::JEALOUSY, {choice});
        CHECK(ui.said(rival.FullName() + " storms into your office"));
        CHECK(ui.offered[0].size() == (choice == 2 ? 3u : 2u));
        if (choice == 0) {
            CHECK(theatre.current()->Cast[0] == rival.GetID());
            CHECK(theatre.current()->Cast[2] == lead.GetID());
            CHECK(rival.happiness() == 60);
            CHECK(lead.happiness() == 40);
        } else if (choice == 1) {
            CHECK(theatre.current()->Cast[0] == lead.GetID());
            CHECK(rival.happiness() == 40);
        } else {
            CHECK(theatre.current()->Cast[0] == lead.GetID());
            CHECK(theatre.next()->Cast[0] == rival.GetID());
            CHECK(theatre.next()->in_cast(next_lead));
            CHECK(rival.happiness() == 55);
        }
    }
}

TEST_CASE("theatre incidents: they come after a week played, at most one a week; the log is saved") {
    test_game::sHeadlessGame game;
    g_Game->town_events().enabled(true);
    g_Dice.seed(4242);
    auto run = running_theatre(EGenre::FARCE, 70);
    run.Actresses[1]->set_stat(STAT_FAME, 40);
    int weeks = 0;
    test_game::cScriptedUI ui;
    {
        test_game::sScopedUI scoped(ui);
        for (; weeks < 80; ++weeks) {
            rest(*run.Theatre);
            g_Game->NextWeek();
            ui.answer_all();
        }
    }
    const auto& log = run.Theatre->incident_log();
    int came = 0;
    for (ti::EIncident incident : ti::ALL) {
        if (log.week_of(incident) > -1000) ++came;
        MESSAGE(std::string(ti::key(incident)), " last came in week ", log.week_of(incident));
    }
    CHECK(came >= 2);
    CHECK(ui.said("storms into your office") + ui.said("crystal") + ui.said("roses") + ui.said("gazette") >= 2);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Building");
    doc.InsertEndChild(root);
    run.Theatre->save_xml(*root);
    sTheatre loaded;
    loaded.load_xml(*root);
    for (ti::EIncident incident : ti::ALL) CHECK(loaded.incident_log().week_of(incident) == log.week_of(incident));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       measurement
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    /// One run of the measurements: a theatre with a fully rehearsed play and its crew.
    struct sMeasure {
        EGenre Genre = EGenre::FARCE;
        int Fame = 50;
        int Cast = 65;              ///< stats and skills of the actresses (level 10)
        int Roles = 4;              ///< the actresses are one more: the understudy
        int Crew = 50;              ///< stats and skills of the director, the herald and the stagehands (level 10)
        int Light = 50;             ///< stats and skills of the lighting girls (level 10)
        int Lights = 1;
        int Stagehands = 1;
        int Weeks = 6;
        bool Rest = true;           ///< the test rests the girls before every week (no tiredness)
        bool AutoRest = false;      ///< the switch of the building
        bool RehearseNext = false;  ///< the cast rehearses the next play of the genre by day (one after the other)
        int Run = 0;                ///< a fresh play of the genre, rehearsed, opens every this many weeks (0: never)
        /// Whether patrons come. The headless game answers every question yes, so with patrons every offer is
        /// accepted and every protégée is sent: the most the patrons can give. Off, the theatre has none (the tables
        /// of stage 4a); the gifts of the audience stay.
        bool Patrons = false;
        /// Each actress of the cast has one type, in the order of her role: elegant, cute, shapely, tall, cool.
        bool CastTypes = false;
        /// Whether the incidents of the theatre (and the events of the town) come; the headless game takes the first
        /// option: the honest critic, the lighting girl tames the crystal, the night is sold, the rival gets the lead.
        bool Incidents = false;
    };

    struct sMeasured {
        double Lead = 0;            ///< the performance of the lead in her role
        double LightGrade = 0;      ///< the performance of a lighting girl
        double DirectorGrade = 0;   ///< the performance of the director
        double HeraldGrade = 0;     ///< the performance of the herald
        double Spectators = 0;      ///< a week
        double Revenue = 0;         ///< a week
        double Profit = 0;          ///< of the building, a week (with the wages and the rooms of the girls)
        int Fame = 0;               ///< of the theatre at the end
        int Refusals = 0;
        int DarkWeeks = 0;
        int Premieres = 0;          ///< of the plays rehearsed during the run
        int RestingNights = 0;      ///< nights an actress was resting instead (auto rest)
        double Tiredness = 0;       ///< of the actresses at the end, on average
        int MaxTiredness = 0;
        double PatronGifts = 0;     ///< a week
        double AudienceGifts = 0;   ///< the part of the theatre, a week
        int Members = 0;            ///< patrons at the end
        int Joined = 0;
        int Left = 0;
        int Evenings = 0;           ///< protégées who spent the evening with a patron
        int EveningGold = 0;        ///< the part of the house, outside the building's profit
        int Nobility = 0;           ///< the change of the standing with the nobility
        int Church = 0;             ///< the change of the standing with the church
        int Incidents[theatre::incidents::COUNT] = {};
        int Reviews[3] = {};        ///< harsh, fair, rave
    };

    /// An experienced girl: the caps of her skills grow with her level, and Group is capped by the other sex
    /// skills, so it comes last.
    std::shared_ptr<sGirl> experienced_girl(cBuilding& building, JOBS job, int value, const char* name) {
        auto girl = stage_girl(building, job, value, name);
        girl->set_stat(STAT_LEVEL, 10);
        girl->set_stat(STAT_CONSTITUTION, value);
        for (auto skill : {SKILL_PERFORMANCE, SKILL_MAGIC, SKILL_CRAFTING, SKILL_SERVICE, SKILL_STRIP, SKILL_LESBIAN,
                           SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_TITTYSEX, SKILL_HANDJOB, SKILL_FOOTJOB,
                           SKILL_GROUP}) {
            girl->set_skill(skill, value);
        }
        girl->set_stat(STAT_LIBIDO, 60);
        return girl;
    }

    void choose_and_cast(sTheatre& theatre, const sMeasure& m) {
        theatre.choose_offer(offer_of(theatre, m.Genre));
        sPlay& play = *theatre.next();
        play.Roles = m.Roles;
        play.Difficulty = 100;
        play.Effects = 100;
        play.Cast.assign(m.Roles, 0);
        theatre.auto_cast(play);
    }

    sMeasured measure(const sMeasure& m) {
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(100000);
        g_Game->town_events().enabled(m.Incidents);
        auto& theatre = add_theatre();
        theatre.m_Fame = static_cast<unsigned char>(m.Fame);
        theatre.set_auto_rest_girls(m.AutoRest);
        auto director = experienced_girl(theatre, JOB_DIRECTOR, m.Crew, "Director");
        auto herald = experienced_girl(theatre, JOB_HERALD, m.Crew, "Herald");
        std::shared_ptr<sGirl> light;
        for (int i = 0; i < m.Lights; ++i) light = experienced_girl(theatre, JOB_LIGHTING, m.Light, "Light");
        for (int i = 0; i < m.Stagehands; ++i) experienced_girl(theatre, JOB_STAGEHAND, m.Crew, "Hand");
        for (int i = 0; i <= m.Roles; ++i) experienced_girl(theatre, JOB_ACTRESS, m.Cast, "Actress");
        choose_and_cast(theatre, m);
        theatre.next()->Rehearsed = 100;
        theatre.premiere();
        if (m.CastTypes) {
            const char* traits[] = {"Elegant", "Cute", "Great Figure", "Tall", "Cool Person"};
            std::vector<std::uint64_t> ids = theatre.current()->Cast;
            ids.push_back(theatre.current()->Understudy);
            for (std::size_t i = 0; i < ids.size() && i < 5; ++i) {
                theatre.girls().apply([&](sGirl& girl) {
                    if (girl.GetID() == ids[i]) give_trait(girl, traits[i]);
                });
            }
        }
        const int nobility = g_Game->factions().standing(factions::EFaction::NOBILITY);
        const int church = g_Game->factions().standing(factions::EFaction::CHURCH);

        sMeasured result;
        theatre.girls().apply([&](const sGirl& girl) {
            if (girl.GetID() == theatre.current()->Cast[0]) {
                result.Lead = theatre_role_performance(girl, m.Genre, true);
            }
        });
        auto& jobs = g_Game->job_manager();
        if (light) result.LightGrade = jobs.get_job(JOB_LIGHTING)->GetPerformance(*light, true);
        result.DirectorGrade = jobs.get_job(JOB_DIRECTOR)->GetPerformance(*director, true);
        result.HeraldGrade = jobs.get_job(JOB_HERALD)->GetPerformance(*herald, true);
        for (int week = 0; week < m.Weeks; ++week) {
            if (m.Rest) rest(theatre);
            if (m.RehearseNext && !theatre.next()) choose_and_cast(theatre, m);
            if (m.Run > 0 && week > 0 && week % m.Run == 0) {
                choose_and_cast(theatre, m);
                theatre.next()->Rehearsed = 100;
                theatre.premiere();
            }
            const sPlay* before = theatre.current();
            const std::string title = before ? before->Title : "";
            if (!m.Patrons) {
                while (!theatre.patrons().members().empty()) {
                    theatre.patrons().leave(theatre.patrons().members().front().Patron);
                }
            }
            int came_before[theatre::incidents::COUNT];
            for (int i = 0; i < theatre::incidents::COUNT; ++i) {
                came_before[i] = theatre.incident_log().week_of(theatre::incidents::ALL[i]);
            }
            std::set<int> members_before;
            std::vector<std::pair<int, int>> evenings_before;
            for (const auto& member : theatre.patrons().members()) {
                members_before.insert(member.Patron);
                evenings_before.emplace_back(member.Patron, member.LastEvening);
            }
            g_Game->NextWeek();
            for (const auto& member : theatre.patrons().members()) {
                if (!members_before.count(member.Patron)) ++result.Joined;
            }
            for (int patron : members_before) {
                if (!theatre.patrons().is_member(patron)) ++result.Left;
            }
            int evening_patron = -1;
            for (const auto& before_evening : evenings_before) {
                const auto* member = theatre.patrons().member(before_evening.first);
                if (member && member->LastEvening != before_evening.second) evening_patron = member->Patron;
            }
            if (evening_patron >= 0) {
                int went = 0;
                theatre.girls().apply([&](const sGirl& girl) { went += events_with(girl, "came back with a gift"); });
                if (went > 0) {
                    ++result.Evenings;
                    result.EveningGold += static_cast<int>(std::lround(tp::all()[evening_patron].Budget *
                                                                       tp::THEATRE_SHARE));
                }
            }
            for (int i = 0; i < theatre::incidents::COUNT; ++i) {
                if (theatre.incident_log().week_of(theatre::incidents::ALL[i]) != came_before[i]) {
                    ++result.Incidents[i];
                    if (i == 0 && theatre.current()) ++result.Reviews[theatre.current()->Review + 1];
                }
            }
            result.PatronGifts += theatre.last_week().PatronGifts;
            result.AudienceGifts += theatre.last_week().AudienceGifts;
            if (theatre.current() && theatre.current()->Title != title) ++result.Premieres;
            if (!theatre.last_week().Played) ++result.DarkWeeks;
            result.Spectators += theatre.last_week().Show.Spectators;
            result.Revenue += theatre.last_week().Show.Revenue;
            result.Profit += theatre.m_Finance.total_profit();
            theatre.girls().apply([&](const sGirl& girl) {
                if (girl.m_NightJob == JOB_ACTRESS) result.Refusals += events_with(girl, "refused");
                if (auto_rest::original_job(girl, true) == JOB_ACTRESS) ++result.RestingNights;
            });
        }
        result.Spectators /= m.Weeks;
        result.Revenue /= m.Weeks;
        result.Profit /= m.Weeks;
        result.PatronGifts /= m.Weeks;
        result.AudienceGifts /= m.Weeks;
        result.Members = static_cast<int>(theatre.patrons().members().size());
        result.Nobility = g_Game->factions().standing(factions::EFaction::NOBILITY) - nobility;
        result.Church = g_Game->factions().standing(factions::EFaction::CHURCH) - church;
        result.Fame = theatre.m_Fame;
        int actresses = 0;
        theatre.girls().apply([&](const sGirl& girl) {
            if (girl.m_DayJob == JOB_ACTRESS || girl.m_NightJob == JOB_ACTRESS ||
                auto_rest::original_job(girl, true) == JOB_ACTRESS) {
                ++actresses;
                result.Tiredness += girl.tiredness();
                result.MaxTiredness = std::max(result.MaxTiredness, girl.tiredness());
            }
        });
        if (actresses > 0) result.Tiredness /= actresses;
        return result;
    }

    std::string grade_of(double performance) {
        return establishment::grade_letter(establishment::grade_of(performance));
    }

    int weeks_from_env(int fallback) {
        const char* env = std::getenv("WM_RUNS");
        return env ? std::max(1, std::atoi(env)) : fallback;
    }
}

// The economy of the theatre against the model of the study (chapter "Ekonomika", the table of the profit by genre:
// a hall of 30, fame 50 and the fame of a new theatre, four roles, two in the boudoir play, one director, herald,
// lighting girl and stagehand). For each genre and three casts it prints the grade of the lead, the spectators and the
// revenue a week, and the profit of the building (with the wages and the rooms of the girls). Run with --no-skip;
// WM_RUNS sets the weeks of the run (12, as in the model), WM_CREW the stats and skills of the crew (50: grade C, as
// in the model).
TEST_CASE("theatre measurement: a week of each genre against the model of the study" * doctest::skip()) {
    const int weeks = weeks_from_env(12);
    const char* crew_env = std::getenv("WM_CREW");
    const int crew = crew_env ? std::atoi(crew_env) : sMeasure{}.Crew;
    bool crew_shown = false;
    for (int fame : {STARTING_FAME, 50}) {
        for (EGenre g : ALL_GENRES) {
            for (int value : {45, 65, 85}) {
                sMeasure m;
                m.Genre = g;
                m.Fame = fame;
                m.Cast = value;
                m.Roles = g == EGenre::BOUDOIR ? 2 : 4;
                m.Weeks = weeks;
                m.Crew = m.Light = crew;
                const auto r = measure(m);
                if (!crew_shown) {
                    crew_shown = true;
                    MESSAGE("crew ", crew, ": director ", grade_of(r.DirectorGrade), " (", r.DirectorGrade,
                            "), herald ", grade_of(r.HeraldGrade), " (", r.HeraldGrade, "), lighting ",
                            grade_of(r.LightGrade), " (", r.LightGrade, ")");
                }
                MESSAGE("fame ", fame, ": ", std::string(genre(g).Name), " cast ", value, " (lead ",
                        static_cast<int>(r.Lead), ", grade ", grade_of(r.Lead), "): ", r.Spectators,
                        " spectators and ", r.Revenue, " gold a week of ", START_SEATS * EVENINGS, " seats; licence ",
                        genre(g).Licence, ", upkeep ", hall_upkeep(START_SEATS), "; building profit ", r.Profit,
                        " a week; fame now ", r.Fame, "; refusals ", r.Refusals);
            }
        }
    }
}

// The lighting girl and the crew (chapter "Ekonomika", the tables of the crew and of the lighting): the profit of the
// genres that need the light most and least, by the grade of the lighting girl, and by the number of lighting girls
// and stagehands. Run with --no-skip; WM_RUNS sets the weeks.
TEST_CASE("theatre measurement: what the lighting girl and the crew bring" * doctest::skip()) {
    const int weeks = weeks_from_env(12);
    struct sPlayCase { EGenre Genre; int Cast; };
    for (sPlayCase c : {sPlayCase{EGenre::ROMANCE, 45}, sPlayCase{EGenre::ROMANCE, 65},
                        sPlayCase{EGenre::TABLEAUX, 35}, sPlayCase{EGenre::FARCE, 45}}) {
        for (int light : {-1, 30, 50, 70, 90}) {
            sMeasure m;
            m.Genre = c.Genre;
            m.Cast = c.Cast;
            m.Weeks = weeks;
            m.Lights = light < 0 ? 0 : 1;
            m.Light = std::max(0, light);
            const auto r = measure(m);
            MESSAGE(std::string(genre(c.Genre).Name), " cast ", c.Cast, " (lead ", grade_of(r.Lead), "), lighting ",
                    light < 0 ? std::string("none") : std::to_string(light) + " (" +
                    std::to_string(static_cast<int>(r.LightGrade)) + ", grade " + grade_of(r.LightGrade) + ")",
                    ": ", r.Spectators, " spectators, profit ", r.Profit, " a week");
        }
    }
    for (int crew : {0, 1, 2, 3}) {
        for (int roles : {4, 6}) {
            sMeasure m;
            m.Genre = EGenre::ROMANCE;
            m.Cast = 65;
            m.Roles = roles;
            m.Weeks = weeks;
            m.Lights = m.Stagehands = crew;
            const auto r = measure(m);
            MESSAGE("Enchanted Romance cast 65, ", roles, " roles, ", crew, " lighting + ", crew, " stagehands: ",
                    r.Spectators, " spectators, profit ", r.Profit, " a week");
        }
    }
}

// Tiredness (the study, "Rizika"): an actress who rehearses by day and plays at night works both shifts. The same five
// actresses play a farce and rehearse the next one, play after play, for half a year, without the rest the other
// measurements give them; with and without the auto rest of the building. Run with --no-skip; WM_RUNS sets the weeks.
TEST_CASE("theatre measurement: the cast that rehearses by day and plays at night" * doctest::skip()) {
    const int weeks = weeks_from_env(26);
    for (bool auto_rest_on : {false, true}) {
        for (bool rehearse : {false, true}) {
            sMeasure m;
            m.Genre = EGenre::FARCE;
            m.Cast = 65;
            m.Weeks = weeks;
            m.Rest = false;
            m.AutoRest = auto_rest_on;
            m.RehearseNext = rehearse;
            const auto r = measure(m);
            const std::string setup = std::string("auto rest ") + (auto_rest_on ? "on" : "off") + ", " +
                                      (rehearse ? "rehearsing the next play" : "only playing");
            MESSAGE(setup, ": tiredness ", r.Tiredness, " on average (at most ", r.MaxTiredness, "), ",
                    r.RestingNights, " nights resting, ", r.Refusals, " refusals, ", r.DarkWeeks, " dark weeks, ",
                    r.Premieres, " premieres; ", r.Spectators, " spectators and profit ", r.Profit, " a week");
        }
    }
}

// The patrons (stage 4b): a year of each genre at fame 50, with a fresh play every 12 weeks (as in the model of the
// study) and with one play the whole year, with a cast of no types and with a cast of five types (elegant, cute,
// shapely, tall, cool). The headless game says yes to every patron and sends every protégée, so this is the most the
// patrons give. Against the same run without patrons it prints the gifts of the patrons and of the audience a week, the
// profit of the building, who came and who left, the evenings and their gold for the house, and the standing with the
// nobility. Run with --no-skip; WM_RUNS sets the weeks (52), WM_RUN the weeks of a play (12; 0 for one play).
TEST_CASE("theatre measurement: what the patrons and the audience give" * doctest::skip()) {
    const int weeks = weeks_from_env(52);
    const char* run_env = std::getenv("WM_RUN");
    const int run = run_env ? std::atoi(run_env) : 12;
    MESSAGE(weeks, " weeks, ", run > 0 ? "a fresh play every " + std::to_string(run) + " weeks" : std::string("one play"));
    for (EGenre g : ALL_GENRES) {
        for (bool types : {false, true}) {
            sMeasure m;
            m.Genre = g;
            m.Roles = g == EGenre::BOUDOIR ? 2 : 4;
            m.Weeks = weeks;
            m.Run = run;
            m.CastTypes = types;
            g_Dice.seed(1234);
            const auto without = measure(m);
            m.Patrons = true;
            g_Dice.seed(1234);
            const auto with = measure(m);
            MESSAGE(std::string(genre(g).Name), std::string(types ? ", cast with types" : ", cast without types"), ": profit ",
                    static_cast<int>(without.Profit), " a week without patrons (audience gifts ",
                    static_cast<int>(without.AudienceGifts), "), ", static_cast<int>(with.Profit),
                    " with them (patrons ", static_cast<int>(with.PatronGifts), ", audience ",
                    static_cast<int>(with.AudienceGifts), "); ", with.Joined, " came, ", with.Left, " left, ",
                    with.Members, " at the end; ", with.Evenings, " evenings, ", with.EveningGold,
                    " gold for the house; nobility ", std::string(with.Nobility > 0 ? "+" : ""), with.Nobility);
        }
    }
}

// Censorship and the incidents (stage 4c): a year of each genre at fame 50 with a fresh play every 12 weeks, for a cast
// of three grades. It prints the standing with the church after the year, and with the incidents on (the headless game takes their first option, and the
// events of the town come too) the profit against the same year without them, and which incidents came. Run with
// --no-skip; WM_RUNS sets the weeks (52).
TEST_CASE("theatre measurement: censorship and the incidents" * doctest::skip()) {
    const int weeks = weeks_from_env(52);
    for (EGenre g : ALL_GENRES) {
        for (int value : {45, 65, 85}) {
            sMeasure m;
            m.Genre = g;
            m.Cast = value;
            m.Roles = g == EGenre::BOUDOIR ? 2 : 4;
            m.Weeks = weeks;
            m.Run = 12;
            g_Dice.seed(777);
            const auto without = measure(m);
            m.Incidents = true;
            g_Dice.seed(777);
            const auto with = measure(m);
            MESSAGE(std::string(genre(g).Name), " cast ", value, " (lead ", grade_of(without.Lead), "): church ",
                    without.Church, " after the year; profit ",
                    static_cast<int>(without.Profit), " a week, with the incidents ", static_cast<int>(with.Profit),
                    "; critic ", with.Incidents[0], " (harsh ", with.Reviews[0], ", fair ", with.Reviews[1], ", rave ",
                    with.Reviews[2], "), crystals ", with.Incidents[1], ", admirer ", with.Incidents[2],
                    ", jealousy ", with.Incidents[3]);
        }
    }
}

// Stage 4d: the theatre against the brothel. Nine random slaves (recruited at 20, as in the measurement of the brothels
// of stage R2) work 30 weeks in a brothel of each class (four whores, a masseuse, a stripper, a barmaid and two
// cleaners) or in a new theatre (a director, a herald, a lighting girl and a stagehand by what each job needs most,
// five actresses; a fresh play of the genre every 12 weeks, fully rehearsed). It prints the profit of the building a
// week in the first, second and last third of the run, averaged over WM_RUNS runs (8).
// The girls are healed and rested each week, unless WM_TIRED is set: then the brothel earns a third as much at the start
// and a tenth by the end (its girls tire), the theatre about as much. Run with --no-skip.
TEST_CASE("theatre measurement: the theatre against the brothel" * doctest::skip()) {
    const int runs = weeks_from_env(8);
    constexpr int WEEKS = 30;
    const auto recruit = [](cBuilding& building, JOBS job) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        girl->set_stat(STAT_OBEDIENCE, 80);
        girl->set_stat(STAT_PCLOVE, 30);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_slave();
        girl->m_AccLevel = 1;
        auto* her = girl.get();
        building.add_girl(girl);
        her->m_DayJob = her->m_NightJob = job;
        return her;
    };
    const bool tired = std::getenv("WM_TIRED") != nullptr;
    const auto heal = [tired](cBuilding& building) {
        if (tired) return;
        building.girls().apply([](sGirl& girl) {
            girl.set_stat(STAT_HEALTH, 100);
            girl.set_stat(STAT_TIREDNESS, 0);
        });
    };
    const auto week = [&](cBuilding& building) {
        heal(building);
        g_Game->NextWeek();
        scripting::answer_headless_dialogs();
        return building.m_Finance.total_profit();
    };
    struct sRun {
        double Profit[WEEKS] = {};
        double Spectators = 0, Dark = 0, Fame = 0;
    };
    const auto report = [&](const std::string& what, const sRun& r, bool theatre) {
        double thirds[3] = {};
        for (int w = 0; w < WEEKS; ++w) thirds[w * 3 / WEEKS] += r.Profit[w] / (WEEKS / 3) / runs;
        MESSAGE(what, ": ", static_cast<int>(thirds[0]), " / ", static_cast<int>(thirds[1]), " / ",
                static_cast<int>(thirds[2]), " gold a week (weeks 1-10 / 11-20 / 21-30)");
        if (theatre) {
            MESSAGE("    ", static_cast<int>(r.Spectators / WEEKS / runs), " spectators a week, ", r.Dark / runs,
                    " weeks dark; the fame of the theatre at the end ", static_cast<int>(r.Fame / runs));
        }
    };
    // the theatre with its nine girls: the crew by what each job needs most, the others act
    const auto play_theatre = [&](sTheatre& theatre, std::vector<sGirl*> girls, EGenre g, sRun& r) {
        const auto take_best = [&](JOBS job, auto score) {
            auto best = std::max_element(girls.begin(), girls.end(),
                                         [&](sGirl* a, sGirl* b) { return score(*a) < score(*b); });
            (*best)->m_DayJob = (*best)->m_NightJob = job;
            girls.erase(best);
        };
        for (sGirl* girl : girls) girl->m_DayJob = girl->m_NightJob = JOB_ACTRESS;
        take_best(JOB_LIGHTING, [](const sGirl& girl) { return girl.get_skill(SKILL_MAGIC); });
        take_best(JOB_DIRECTOR, [](const sGirl& girl) { return girl.intelligence() + girl.charisma(); });
        take_best(JOB_HERALD, [](const sGirl& girl) { return girl.charisma() + girl.get_skill(SKILL_PERFORMANCE); });
        take_best(JOB_STAGEHAND, [](const sGirl& girl) { return girl.strength() + girl.get_skill(SKILL_CRAFTING); });
        for (int w = 0; w < WEEKS; ++w) {
            if (w % 12 == 0) {
                REQUIRE(theatre.choose_offer(offer_of(theatre, g)));
                theatre.auto_cast(*theatre.next());
                theatre.next()->Rehearsed = 100;
                theatre.premiere();
            }
            r.Profit[w] += week(theatre);
            if (theatre.last_week().Played) r.Spectators += theatre.last_week().Show.Spectators;
            else if (!theatre.last_week().Suspended) r.Dark += 1;
        }
        r.Fame += theatre.m_Fame;
    };

    for (int c = 0; c < establishment::NUM_CLASSES; ++c) {
        sRun r;
        for (int run = 0; run < runs; ++run) {
            g_Dice.seed(7919u * (run + 1));
            test_game::sHeadlessGame game;
            cBuilding& brothel = *game.brothel;
            for (int i = 0; i < 4; ++i) recruit(brothel, JOB_WHOREBROTHEL);
            for (JOBS job : {JOB_MASSEUSE, JOB_BROTHELSTRIPPER, JOB_BROTHELBARMAID, JOB_CLEANING, JOB_CLEANING}) {
                recruit(brothel, job);
            }
            brothel.set_brothel_class(static_cast<establishment::EClass>(c));
            for (int w = 0; w < WEEKS; ++w) r.Profit[w] += week(brothel);
        }
        report(std::string("brothel, ") + establishment::class_data(static_cast<establishment::EClass>(c)).Name, r,
               false);
    }

    for (EGenre g : ALL_GENRES) {
        sRun r;
        for (int run = 0; run < runs; ++run) {
            g_Dice.seed(7919u * (run + 1));
            test_game::sHeadlessGame game;
            g_Game->gold().misc_credit(100000);
            auto& theatre = add_theatre();
            std::vector<sGirl*> girls;
            for (int i = 0; i < 9; ++i) girls.push_back(recruit(theatre, JOB_ACTRESS));
            play_theatre(theatre, girls, g, r);
        }
        report(std::string("theatre, ") + genre(g).Name, r, true);
    }
}
