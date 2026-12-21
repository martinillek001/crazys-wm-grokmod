/*
 * Stage 4: the theatre that replaced the film studio. The rules (Theatre.h): the genres, the rehearsal, the show and
 * the titles; the building: the hall, the repertoire, a week of rehearsals and performances, the save; the jobs: the
 * limits, the shifts without work, what the actress is asked for; the repertoire screen; and a measurement of the
 * economy against the model of the study (skipped; run it with --no-skip).
 * The UI test uses SDL's "dummy" video driver. If the environment variable WM_UI_SHOTS is set to a folder,
 * screenshots are written there.
 */
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <SDL.h>
#include <tinyxml2.h>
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
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenRepertoire.h"
#include "screens/cHud.h"
#include "xml/util.h"

extern cRng g_Dice;
extern std::unique_ptr<IGame> g_Game;

using namespace theatre;

namespace {
    sTheatre& add_theatre(int rooms = 20) {
        auto& building = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sTheatre()));
        building.m_NumRooms = rooms;
        building.m_MaxNumRooms = 200;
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

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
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

        cUIWidget* widget(const std::string& name) { return screen->GetWidget(screen->get_id(name)); }
        void click(cUIWidget* w) {
            REQUIRE(w);
            const int x = w->GetXPos() + w->GetWidth() / 2, y = w->GetYPos() + w->GetHeight() / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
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
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sRepertoireUi ui(size.first, size.second);
    if (!ui.ok) return;
    const std::string suffix = "_" + std::to_string(size.first);
    // everything is on the screen, inside the window
    for (const char* name : {"HallTxt", "ExpandButton", "CurrentTxt", "NextTxt", "PremiereButton", "OffersList",
                             "OfferTxt", "ChooseButton", "CastList", "AssignButton", "RemoveButton", "AutoCastButton",
                             "ActressList", "BackButton"}) {
        auto* w = ui.widget(name);
        REQUIRE_MESSAGE(w, name);
        CHECK_MESSAGE(w->GetXPos() + w->GetWidth() <= size.first, name);
        CHECK_MESSAGE(w->GetYPos() + w->GetHeight() <= size.second, name);
    }
    ui.save("theatre_repertoire" + suffix);

    // the burlesque in rehearsal has an empty role: auto cast fills it
    sPlay& next = *ui.theatre->next();
    CHECK_FALSE(next.fully_cast());
    CHECK(ui.widget("PremiereButton")->IsDisabled());       // 45% rehearsed
    ui.click(ui.widget("AutoCastButton"));
    CHECK(next.fully_cast());

    // a role and an actress picked: she gets the role
    ui.screen->SetSelectedItemInList(ui.screen->get_id("CastList"), 0);
    const auto actresses = ui.theatre->actresses();
    REQUIRE(actresses.size() == 5);
    int pick = -1;
    for (int i = 0; i < static_cast<int>(actresses.size()); ++i) {
        if (actresses[i]->GetID() != next.Cast[0]) pick = i;
    }
    ui.screen->SetSelectedItemInList(ui.screen->get_id("ActressList"), pick);
    ui.click(ui.widget("AssignButton"));
    CHECK(next.Cast[0] == actresses[pick]->GetID());
    ui.save("theatre_repertoire_cast" + suffix);

    // an offer chosen becomes the next play, cast at once
    ui.screen->SetSelectedItemInList(ui.screen->get_id("OffersList"), offer_of(*ui.theatre, EGenre::FARCE));
    ui.save("theatre_repertoire_offer" + suffix);
    ui.click(ui.widget("ChooseButton"));
    REQUIRE(ui.theatre->next());
    CHECK(ui.theatre->next()->Genre == EGenre::FARCE);
    CHECK(ui.theatre->next()->Cast[0] != 0);

    // the hall grows
    ui.click(ui.widget("ExpandButton"));
    CHECK(ui.theatre->seats() == START_SEATS + SEATS_STEP);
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
            const sPlay* before = theatre.current();
            const std::string title = before ? before->Title : "";
            g_Game->NextWeek();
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
                        genre(g).Licence, ", upkeep ", SEAT_UPKEEP * START_SEATS, "; building profit ", r.Profit,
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
