/*
 * Tests for the girl's details: the sheet with her condition, skills, stats and job ratings in place of the long
 * text, its pages, scrolling and tooltips, and the screen's buttons around the picture. Drawing uses SDL's "dummy"
 * video driver, so it needs neither a display nor a graphics card. If the video cannot be initialized, the tests do
 * nothing. If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <cstdlib>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "ScreenTestGame.h"
#include <cmath>
#include <RmlUi/Core/Context.h>
#include "interface/cRmlUi.h"
#include "screens/cJobPicker.h"
#include "Gladiators.h"
#include "doctest.h"
#include "IGame.h"
#include "jobs/cJobManager.h"
#include "Prison.h"
#include "buildings/src/clinic/cClinic.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenGirlDetails.h"
#include "screens/cScreenRivalGirls.h"
#include "cRival.h"
#include "Factions.h"
#include "Family.h"
#include "buildings/house/cHouse.h"
#include "buildings/cDungeon.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "Poaching.h"
#include "RivalGirls.h"
#include "character/cGirlPool.h"
#include "cGold.h"
#include "Establishment.h"
#include "Patrons.h"
#include "screens/cGirlSheet.h"
#include "screens/cHud.h"
#include "widgets/cButton.h"
#include "widgets/cDialog.h"
#include "widgets/cImageItem.h"
#include "widgets/cCheckBox.h"
#include "widgets/cSlider.h"
#include "widgets/cListBox.h"
#include "widgets/cTextItem.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    class cEmptyScreen : public cInterfaceWindow {
    public:
        explicit cEmptyScreen(std::string name) : cInterfaceWindow(std::move(name)) {}
        void process() override {}
    };

    struct sSilentSink : public IMessageSink {
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override {}
        std::vector<std::string> messages;
    };

    std::shared_ptr<sGirl> make_girl(const char* first, const char* last) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(first, "", last);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    /// A game with a brothel and two girls, and the details of the first one on top.
    struct sDetailsUi {
        explicit sDetailsUi(int width = 1920, int height = 1080) : width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");

            ivy = make_girl("Ivy", "Thorne");
            ivy->set_stat(STAT_AGE, 23);
            ivy->set_stat(STAT_LEVEL, 3);
            ivy->set_stat(STAT_EXP, 120);
            ivy->set_skill(SKILL_SERVICE, 64);
            ivy->set_skill(SKILL_PERFORMANCE, 41);
            ivy->set_skill(SKILL_MAGIC, 12);
            ivy->set_stat(STAT_CHARISMA, 70);
            ivy->set_stat(STAT_BEAUTY, 80);
            ivy->save_statistics();
            ivy->set_stat(STAT_HEALTH, 22);         // she was hurt this week
            ivy->set_stat(STAT_TIREDNESS, 75);
            ivy->set_skill(SKILL_SERVICE, 67);
            brothel->add_girl(ivy);
            mela = make_girl("Mela", "Ross");
            brothel->add_girl(mela);

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            cRmlUi::set_animated(false);
            for (const char* name : {"Player's Office", "Girl Management", "Gallery", "Item Management",
                                     "Info Traits"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenGirlDetails>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().ResetCycleList();
            window_manager().AddToCycleList(ivy);
            window_manager().AddToCycleList(mela);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Girl Details");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sDetailsUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        std::string top() { return window_manager().GetWindow()->name(); }
        test_game::cPageProbe see() { return test_game::cPageProbe(screen->page()); }
        const sSheetPage& sheet_page(int index) { return screen->sheet().pages.at(index); }
        /// The line `label` of the open page, or nullptr.
        const sSheetRow* find(const std::string& label) {
            for (const auto& section : sheet_page(screen->sheet_page()).sections) {
                for (const auto& row : section.rows) if (row.label == label) return &row;
            }
            return nullptr;
        }
        const sSheetRow& row(const std::string& label) {
            const auto* found = find(label);
            REQUIRE_MESSAGE(found, label);
            return *found;
        }
        /// Clicks on a slider where this value is.
        void slide(const std::string& what, int value) {
            const SDL_Rect at = screen->page().area(what);
            REQUIRE(at.w > 0);
            const double handle = 16.0 * screen->page().query(what)->GetContext()->GetDensityIndependentPixelRatio();
            const int most = screen->page().query(what)->GetAttribute<int>("max", 100);
            click(at.x + int(std::lround(handle / 2 + (at.w - handle) * value / most)), at.y + at.h / 2);
        }
        int slider(const std::string& what) { return int(std::lround(screen->page().query(what)->GetAttribute<float>("value", -1.f))); }
        void wheel(int x, int y, bool down) {
            move(x, y);
            window_manager().OnMouseWheel(x, y, down);
        }
        int scrolled() { return int(screen->page().query("#parts")->GetScrollTop()); }
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(int x, int y) {
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
            window_manager().UpdateCurrent();
        }
        void press(SDL_Keycode key, Uint16 mod = SDL_KMOD_NONE) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, mod};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        void draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
        }
        /// With `cover`, the picture is covered, so that the shot shows only the interface.
        void save(const std::string& name, bool cover = true) {
            draw();
            cInterfaceWindow* top = window_manager().GetWindow();
            for (int i = 0; cover && top && i < (int)top->NumWidgets(); ++i) {
                auto* image = dynamic_cast<cImageItem*>(top->GetWidget(i));
                if (!image || image->IsHidden() || image->GetWidth() < 200) continue;
                SDL_FRect r{(float)image->GetXPos(), (float)image->GetYPos(), (float)image->GetWidth(), (float)image->GetHeight()};
                SDL_SetRenderDrawColor(gfx.GetRenderer(), 42, 36, 49, 255);
                SDL_RenderFillRect(gfx.GetRenderer(), &r);
            }
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = read_screen(gfx.GetRenderer());
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        int width;
        int height;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        std::shared_ptr<sGirl> ivy;
        std::shared_ptr<sGirl> mela;
        CGraphics gfx;
        bool ok = false;
        cScreenGirlDetails* screen = nullptr;
    };
}

namespace {
    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
}

TEST_CASE("girl details: her sheet, with bars and what changed since last week") {
    sDetailsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.top() == "Girl Details");
    auto page = ui.see();
    CHECK(page.text("#name") == "Ivy Thorne");
    REQUIRE(ui.screen->sheet().pages.size() == 3);
    CHECK(page.text("#page-0") == "Overview");
    CHECK(page.text("#page-1") == "Stats");
    CHECK(page.text("#page-2") == "Job ratings");
    CHECK(page.has_class("#page-0", "on"));

    // her condition, with what changed since last week
    const sSheetRow& health = ui.row("Health");
    CHECK(health.kind == sSheetRow::BAR);
    CHECK(health.value == "22");
    CHECK(health.change == -78);
    CHECK(health.tone == ESheetTone::DANGER);
    const sSheetRow& tired = ui.row("Tiredness");
    CHECK(tired.change == 75);
    CHECK(tired.rising_is_bad);
    CHECK(ui.row("Age").value == "23");
    CHECK(ui.row("Level 3").value == "120 / 400 XP");
    CHECK(ui.row("Level 3").tooltip == "She needs 280 more experience for level 4.");
    const std::string condition = page.text("#part-1");
    CHECK(condition.find("Health\xE2\x88\x92" "7822") != std::string::npos);
    CHECK(condition.find("Tiredness+7575") != std::string::npos);

    // skills in their groups, with her cap
    const auto& sections = ui.sheet_page(SHEET_OVERVIEW).sections;
    std::vector<std::string> titles;
    for (const auto& section : sections) titles.push_back(section.title);
    CHECK(titles == std::vector<std::string>{"", "Condition", "At a glance", "Skills", "Sex skills"});
    CHECK(sections[3].rows.size() == 11);
    CHECK(sections[4].rows.size() == 11);
    const sSheetRow& magic = ui.row("Magic");
    CHECK(magic.value == "12");
    if (magic.cap >= 0.f) CHECK(magic.tooltip.find("cap") != std::string::npos);
    // the first page fits without scrolling
    auto* parts = ui.screen->page().query("#parts");
    CHECK(parts->GetScrollHeight() <= parts->GetClientHeight() + 1);
    ui.save("details_overview");
}

TEST_CASE("girl details: tabs, S and the wheel turn and scroll the pages") {
    sDetailsUi ui(1366, 768);
    if (!ui.ok) return;
    auto page = ui.see();
    page.click("#page-1");
    CHECK(ui.screen->sheet_page() == SHEET_STATS);
    CHECK(ui.row("Fear of you").kind == sSheetRow::BAR);
    CHECK(ui.row("Accommodation").kind == sSheetRow::FACT);

    // the stats page is longer than the sheet: the wheel scrolls it, but not from outside
    const SDL_Rect parts = page.area("#parts");
    ui.wheel(parts.x + 20, parts.y + 40, true);
    window_manager().UpdateCurrent();
    CHECK(ui.scrolled() > 0);
    const int scrolled = ui.scrolled();
    ui.wheel(parts.x + parts.w + 200, parts.y + 40, true);
    window_manager().UpdateCurrent();
    CHECK(ui.scrolled() == scrolled);
    ui.save("details_stats");

    ui.press(SDLK_S);
    CHECK(ui.screen->sheet_page() == SHEET_JOBS);
    CHECK(ui.scrolled() == 0);
    ui.press(SDLK_S);
    CHECK(ui.screen->sheet_page() == SHEET_OVERVIEW);
    const sKeyPress shift{SDL_SCANCODE_LSHIFT, SDLK_LSHIFT, SDL_KMOD_LSHIFT};
    window_manager().OnKeyEvent(shift, true);
    ui.press(SDLK_S, SDL_KMOD_LSHIFT);
    window_manager().OnKeyEvent(shift, false);
    CHECK(ui.screen->sheet_page() == SHEET_JOBS);

    // job ratings: her building first, a letter for each job
    const auto& jobs = ui.sheet_page(SHEET_JOBS).sections;
    REQUIRE(jobs.size() >= 3);
    CHECK(jobs.front().title == "Brothel");
    CHECK(jobs.back().title == "How to read this");
    const sSheetRow& cleaning = ui.row("Cleaning");
    CHECK(cleaning.kind == sSheetRow::GRADE);
    CHECK(cleaning.value == "estimate");
    CHECK(cleaning.tooltip.find("estimate") != std::string::npos);
    CHECK(std::string("ISABCDEX\xE2\x80\x93").find(cleaning.grade) != std::string::npos);
    ui.save("details_jobs");

    // the next girl: the same page, from the top
    page.click("#page-1");
    ui.wheel(parts.x + 20, parts.y + 40, true);
    window_manager().UpdateCurrent();
    CHECK(ui.scrolled() > 0);
    ui.press(SDLK_D);
    CHECK(ui.screen->get_image_girl() == ui.mela.get());
    CHECK(page.text("#name") == "Mela Ross");
    CHECK(ui.screen->sheet_page() == SHEET_STATS);
    CHECK(ui.scrolled() == 0);
    ui.press(SDLK_A);
    CHECK(ui.screen->get_image_girl() == ui.ivy.get());
    page.click("#next");
    CHECK(ui.screen->get_image_girl() == ui.mela.get());

    // Space is the gallery, Escape is Back
    ui.press(SDLK_SPACE);
    CHECK(ui.top() == "Gallery");
    window_manager().Pop();
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("girl details: everything fits, beside the whole picture") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1366, 768}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(size.first);
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        for (const char* trait : {"Abnormally Large Boobs", "Elegant", "Nymphomaniac", "Psychic", "Quick Learner", "Strong Magic", "Tough", "Sadistic"}) ui.ivy->gain_trait(trait);
        // the most buttons: a girl of an arena
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Sands", BuildingType::ARENA});
        arena.add_girl(ui.brothel->remove_girl(ui.ivy.get()));
        ui.screen->init(false);
        ui.draw();
        auto page = ui.see();
        const std::vector<const char*> parts{"#previous", "#next", "#pages", "#parts", "#picture", "#back", "#day", "#night", "#forced", "#pills",
                                             "#room-slide", "#share-slide", "#all-traits", "#traits", "#interact", "#talks", "#items", "#gallery",
                                             "#treatment", "#gold", "#arena", "#lock"};
        for (std::size_t a = 0; a < parts.size(); ++a) {
            CAPTURE(parts[a]);
            const SDL_Rect r = page.area(parts[a]);
            CHECK(r.w > 0);
            CHECK(r.h > 0);
            CHECK(r.x >= 0);
            CHECK(r.x + r.w <= size.first);
            CHECK(r.y + r.h <= size.second);
            for (std::size_t b = a + 1; b < parts.size(); ++b) {
                CAPTURE(parts[b]);
                CHECK_FALSE(overlap(r, page.area(parts[b])));
            }
        }
        // at least two lines of traits
        CHECK(page.area("#traits").h >= size.second / 22);
        // the picture is where the page has room for it
        for (int i = 0; i < (int)ui.screen->NumWidgets(); ++i) {
            auto* image = dynamic_cast<cImageItem*>(ui.screen->GetWidget(i));
            if (!image || image->IsHidden()) continue;
            const SDL_Rect at = page.area("#picture");
            CHECK(image->GetXPos() >= at.x);
            CHECK(image->GetXPos() + image->GetWidth() <= at.x + at.w);
        }
        ui.save("details_" + std::to_string(size.first));
        // a talk opens over her sheet, beside the picture; on a 4:3 screen it covers a little of it
        window_manager().PushMessage("She looks up.", 0);
        REQUIRE(window_manager().GetDialog());
        CHECK(window_manager().GetDialog()->IsLeft());
        ui.draw();
        const SDL_Rect box = window_manager().GetDialog()->Find("#box").front();
        if (size.first != 1024) CHECK(box.x + box.w <= page.area("#picture").x);
    }
}

TEST_CASE("girl details: her work is given from the list of jobs") {
    sDetailsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    ui.ivy->set_stat(STAT_HEALTH, 90);
    ui.ivy->set_stat(STAT_TIREDNESS, 0);
    ui.ivy->m_DayJob = ui.ivy->m_NightJob = JOB_RESTING;
    ui.screen->init(false);
    auto& picker = ui.screen->job_picker();
    auto pick = [&](const char* what, const char* job, Uint16 mod) {
        page.click(what);
        REQUIRE(picker.IsOpen());
        for (const char* c = job; *c; ++c) ui.press(SDL_Keycode(*c));
        if (!mod) ui.save("details_job_list");
        ui.press(SDLK_RETURN, mod);
        CHECK_FALSE(picker.IsOpen());
    };
    pick("#day", "cleaning", SDL_KMOD_NONE);
    CHECK(ui.ivy->m_DayJob == JOB_CLEANING);
    CHECK(ui.ivy->m_NightJob == JOB_RESTING);
    CHECK(page.text("#day").find("Cleaning") != std::string::npos);
    CHECK(page.text("#jobs").find("Refuses ") != std::string::npos);
    pick("#night", "cleaning", SDL_KMOD_LSHIFT);
    CHECK(ui.ivy->m_NightJob == JOB_CLEANING);
    // Escape closes the list first
    ui.press(SDLK_Z);
    CHECK(picker.IsOpen());
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(picker.IsOpen());
    CHECK(ui.top() == "Girl Details");

    // the matron has both shifts; given other work by day, she rests at night
    pick("#night", "matron", SDL_KMOD_NONE);
    CHECK(ui.ivy->m_DayJob == JOB_MATRON);
    CHECK(ui.ivy->m_NightJob == JOB_MATRON);
    pick("#day", "cleaning", SDL_KMOD_NONE);
    CHECK(ui.ivy->m_DayJob == JOB_CLEANING);
    CHECK(ui.ivy->m_NightJob == JOB_RESTING);

    // only a slave can be forced
    ui.ivy->remove_status(STATUS_SLAVE);
    ui.screen->init(false);
    CHECK(page.disabled("#forced"));
    ui.ivy->set_slave();
    ui.screen->init(false);
    CHECK_FALSE(page.disabled("#forced"));
    const bool forced = ui.ivy->m_ForcedToWork;
    page.click("#forced");
    CHECK(ui.ivy->m_ForcedToWork != forced);
    CHECK(page.has_class("#forced .check", "on") == !forced);
    const bool pills = ui.ivy->m_UseAntiPreg;
    page.click("#pills");
    CHECK(ui.ivy->m_UseAntiPreg != pills);
}

TEST_CASE("girl details: no better room than her building has") {
    sDetailsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    const int best = ui.brothel->max_accommodation();
    REQUIRE(best < 9);
    ui.slide("#room", 3);
    CHECK(ui.ivy->m_AccLevel == 3);
    ui.slide("#room", 0);
    CHECK(ui.ivy->m_AccLevel == 0);
    CHECK(page.text("#room-text") == cGirls::Accommodation(0));
    ui.slide("#room", 9);
    CHECK(ui.ivy->m_AccLevel == best);
    CHECK(ui.slider("#room") == best);
    CHECK(page.text("#room-text") == cGirls::Accommodation(best) + std::string(" (best here)"));
    // once more, from the best one
    ui.slide("#room", 9);
    CHECK(ui.ivy->m_AccLevel == best);
    CHECK(ui.slider("#room") == best);
}

TEST_CASE("girl details: to the dungeon, and back") {
    sDetailsUi ui;
    if (!ui.ok) return;
    auto page = ui.see();
    page.click("#lock");
    window_manager().UpdateCurrent();
    REQUIRE(ui.top() == "Girl Details");
    CHECK(ui.ivy->m_DayJob == JOB_INDUNGEON);
    CHECK(page.text("#busy") == "She is locked up in your dungeon.");
    CHECK_FALSE(page.shown("#day"));
    CHECK_FALSE(page.shown("#lock"));
    CHECK(page.disabled("#treatment"));
    ui.save("details_dungeon");
    page.click("#release");
    CHECK(ui.ivy->m_Building == ui.brothel);
    CHECK(page.shown("#day"));
    CHECK(page.shown("#lock"));
}

TEST_CASE("girl details: a girl he courted holds him to the share he promised her") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(size.first);
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        sGirl& ivy = *ui.ivy;
        ivy.remove_status(STATUS_SLAVE);
        auto page = ui.see();
        auto text = [&]() { return page.text("#share-text"); };

        // no promise: the share is his to set
        ui.slide("#share", 80);
        CHECK(ivy.house() == 80);
        CHECK(text() == "80%");
        CHECK_FALSE(page.shown("#share-slide .mark"));

        // she came for his promise to take no more than half: the screen says so
        ivy.promise_house(50, (int)g_Game->get_weeks_played() + 26);
        ui.screen->init(false);
        CHECK(ivy.house() == 50);
        CHECK(ui.slider("#share") == 50);
        CHECK(text() == "50%, promised 50%");
        CHECK(page.shown("#share-slide .mark"));
        // more he cannot take: the slider goes back
        ui.slide("#share", 90);
        CHECK(ivy.house() == 50);
        CHECK(ui.slider("#share") == 50);
        CHECK(text() == "50%, promised 50%");
        // less he can
        ui.slide("#share", 30);
        CHECK(ivy.house() == 30);
        CHECK(text() == "30%, promised 50%");
        ui.save("girl_details_promise_" + std::to_string(size.first));

        // another girl, whose share is higher, does not get the one of the first
        ui.mela->remove_status(STATUS_SLAVE);
        ui.mela->house(95);
        ui.press(SDLK_D);
        CHECK(ui.slider("#share") == 95);
        ui.press(SDLK_A);
        window_manager().UpdateCurrent();
        CHECK(ui.mela->house() == 95);
        CHECK(ivy.house() == 30);

        // the promise is over: the share is his to set again
        ivy.end_house_promise();
        ui.screen->init(false);
        ui.slide("#share", 90);
        CHECK(ivy.house() == 90);
        CHECK(text() == "90%");
    }
}

TEST_CASE("girl details: H and J move the share of the house by one percent") {
    sDetailsUi ui;
    if (!ui.ok) return;
    sGirl& ivy = *ui.ivy;
    ivy.remove_status(STATUS_SLAVE);
    auto page = ui.see();
    auto text = [&]() { return page.text("#share-text"); };
    ui.slide("#share", 60);
    REQUIRE(ivy.house() == 60);

    // J: one percent more; the slider and the text follow
    ui.press(SDLK_J);
    CHECK(ivy.house() == 61);
    CHECK(ui.slider("#share") == 61);
    CHECK(text() == "61%");
    // H: one percent less
    ui.press(SDLK_H);
    ui.press(SDLK_H);
    CHECK(ivy.house() == 59);
    CHECK(ui.slider("#share") == 59);

    // they stop at nothing and at everything
    ui.slide("#share", 0);
    ui.press(SDLK_H);
    CHECK(ivy.house() == 0);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 1);
    ui.slide("#share", 100);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 100);
    CHECK(text() == "100%");
    ui.press(SDLK_H);
    CHECK(ivy.house() == 99);

    // and at the share he promised a girl he courted
    ivy.promise_house(50, (int)g_Game->get_weeks_played() + 26);
    ui.screen->init(false);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 50);
    CHECK(ui.slider("#share") == 50);
    CHECK(text() == "50%, promised 50%");
    ui.press(SDLK_H);
    CHECK(ivy.house() == 49);
    CHECK(text() == "49%, promised 50%");
}

TEST_CASE("rival girls: the screen of a rival's girls fits a 16:9 and a 4:3 window") {
    const test_game::sNames names;
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1366, 768}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(size.first);
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::SALON, "brothel_2", 20000, 3, 12, 5);
        REQUIRE(rival.num_girls() > 3);
        auto made = std::make_shared<cScreenRivalGirls>();
        made->SetHasHud(true);
        cScreenRivalGirls* screen = made.get();
        window_manager().add_window(made);
        cScreenRivalGirls::show("brothel_2");
        window_manager().push("Rival Girls");
        window_manager().UpdateCurrent();
        REQUIRE(ui.top() == "Rival Girls");

        test_game::cPageProbe page(screen->page());
        CHECK(page.text("#top h1") == rival.m_BrothelName);
        CHECK(page.text("#about").find("Salon") != std::string::npos);
        for (int i = 0; i < rival.num_girls(); ++i) CHECK(page.area("#row-" + std::to_string(i)).h > 0);
        // the first girl is chosen: her picture and her sheet show
        const sGirl* first = rival.m_Girls.get_girl(0);
        CHECK(screen->girl() == first);
        CHECK(page.has_class("#row-0", "chosen"));
        CHECK(page.text("#sheet .title") == first->FullName());

        // the list, the picture, the sheet, and what he can do about her are side by side, inside the window
        ui.draw();
        const char* deal = first->is_slave() ? "#buy" : "#court";
        CHECK_FALSE(page.shown(first->is_slave() ? "#court" : "#buy"));
        std::vector<SDL_Rect> parts;
        for (const char* what : {"#rows", "#picture", "#pages", "#parts", "#back", "#facts", "#target", "#words", deal, "#gang"}) {
            CAPTURE(what);
            const SDL_Rect r = page.area(what);
            CHECK(r.w > 0);
            CHECK(r.h > 20);
            CHECK(r.x >= 0);
            CHECK(r.y >= window_manager().GetTheme().hud_height());
            CHECK(r.x + r.w <= size.first);
            CHECK(r.y + r.h <= size.second);
            for (const auto& other : parts) CHECK_FALSE(overlap(r, other));
            parts.push_back(r);
        }

        // the keys: the next girl, the pages of her sheet
        ui.press(SDLK_D);
        CHECK(screen->girl() == rival.m_Girls.get_girl(1));
        ui.press(SDLK_UP);
        CHECK(screen->girl() == first);
        ui.press(SDLK_S);
        CHECK(page.has_class("#page-1", "on"));
        ui.press(SDLK_S);
        ui.press(SDLK_S);
        CHECK(page.has_class("#page-0", "on"));

        // the heads sort: who earns the most, and the cheapest; who has no price comes last. The same girl stays chosen.
        const auto top_row = [&]() { return page.text("#rows .row .name"); };
        page.click("#sort-earns");
        int most = 0;
        for (int i = 0; i < rival.num_girls(); ++i) most = std::max(most, rival_girls::weekly_income(*rival.m_Girls.get_girl(i), rival.m_Class));
        CHECK(page.text("#rows .row .c-earns") == std::to_string(most));
        CHECK(screen->girl() == first);
        page.click("#sort-name");
        std::string alphabetical = first->FullName();
        for (int i = 0; i < rival.num_girls(); ++i) alphabetical = std::min(alphabetical, rival.m_Girls.get_girl(i)->FullName());
        CHECK(top_row() == alphabetical);
        CHECK(screen->girl() == first);
        ui.save(size.first == 1920 ? "rival_girls_1080p" : size.first == 1366 ? "rival_girls_768" : "rival_girls_4_3");
    }
}

TEST_CASE("rival girls: the player buys a slave from the screen, and sees why not") {
    const test_game::sNames names;
    sDetailsUi ui;
    if (!ui.ok) return;
    cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
    rival.m_Character = diplomacy::ECharacter::CAUTIOUS;
    cBuilding& second = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    second.m_NumRooms = 20;
    second.set_name("The Second House");
    // a house sells a girl only if half of its rooms stay taken
    rival.m_Rooms = 20;
    // two slaves and a free girl for what follows, whatever the dice made of its girls
    REQUIRE(rival.m_Girls.num() >= 3);
    rival.m_Girls.get_girl(0)->set_slave();
    rival.m_Girls.get_girl(1)->set_slave();
    rival.m_Girls.get_girl(2)->remove_status(STATUS_SLAVE);
    auto made = std::make_shared<cScreenRivalGirls>();
    made->SetHasHud(true);
    cScreenRivalGirls* screen = made.get();
    window_manager().add_window(made);
    cScreenRivalGirls::show("brothel_2");
    window_manager().push("Rival Girls");
    window_manager().UpdateCurrent();
    REQUIRE(ui.top() == "Rival Girls");
    int slave = -1, free_girl = -1;
    for (int i = 0; i < (int)rival.m_Girls.num(); ++i) {
        if (rival.m_Girls.get_girl(i)->is_slave()) { if (slave < 0) slave = i; }
        else if (free_girl < 0) free_girl = i;
    }
    REQUIRE(slave >= 0);
    REQUIRE(free_girl >= 0);
    test_game::cPageProbe page(screen->page());

    // a free girl: no price, an offer
    screen->choose(free_girl);
    CHECK_FALSE(page.shown("#buy"));
    CHECK_FALSE(page.disabled("#court"));

    // a gang for her: the question says how many guards stand before her and what taking her costs
    CHECK(page.tip("#gang") == "You have no gang to send.");
    CHECK(page.disabled("#gang"));                       // no gang to send
    auto men = std::make_unique<sGang>("Night Owls");
    men->m_Num = 12;
    g_Game->gang_manager().AddGang(std::move(men));
    screen->choose(free_girl);
    CHECK_FALSE(page.disabled("#gang"));
    page.click("#gang");
    CHECK(ui.top() == "ModalWindow");
    ui.save("rival_girls_gang_question", false);
    ui.press(SDLK_UP);                                      // the last answer: "Cancel"
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();                       // the answered question closes
    CHECK(ui.top() == "Rival Girls");
    sGang& owls = *g_Game->gang_manager().GetPlayerGangs().front();
    CHECK(owls.m_MissionID != MISS_CAPTURE_RIVAL_GIRL);
    // the girl he looked at stays selected, so the next question is about her again
    CHECK(screen->girl() == rival.m_Girls.get_girl(free_girl));
    page.click("#gang");
    REQUIRE(ui.top() == "ModalWindow");
    ui.press(SDLK_UP);                                      // "Cancel" again
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    // a girl the rival bought back from him once: the question says that it will not pay for her again
    CHECK(screen->gang_question().find("Which gang breaks into " + rival.m_BrothelName + " for ") == 0);
    CHECK(screen->gang_question().find("It bought her back") == std::string::npos);
    rival.m_BoughtBack.push_back(rival.m_Girls.get_girl(free_girl)->GetID());
    CHECK(screen->gang_question().find(" and the town guard counts it as a kidnapping. It bought her back from you "
                                       "once: it will not offer gold for her again.") != std::string::npos);
    page.click("#gang");
    REQUIRE(ui.top() == "ModalWindow");
    ui.save("rival_girls_gang_question_bought_back", false);
    ui.press(SDLK_DOWN);                                    // the first answer: the gang
    ui.press(SDLK_RETURN);
    CHECK(owls.m_MissionID == MISS_CAPTURE_RIVAL_GIRL);
    CHECK(owls.m_TargetGirl == rival.m_Girls.get_girl(free_girl)->GetID());
    while (ui.top() != "Rival Girls") window_manager().Pop();
    CHECK(screen->girl() == rival.m_Girls.get_girl(free_girl));
    CHECK(page.text("#sent") == "Night Owls goes for her this week.");
    g_Game->gang_manager().SetMission(owls, MISS_GUARDING);

    // a slave: the price, and Buy
    screen->choose(slave);
    sGirl* girl = rival.m_Girls.get_girl(slave);
    const std::uint64_t id = girl->GetID();
    const int price = poaching::sale_price(rival, *girl);
    REQUIRE(price > 0);
    g_Game->gold().misc_credit((double)price);
    screen->choose(slave);
    CHECK_FALSE(page.disabled("#buy"));
    CHECK_FALSE(page.shown("#court"));
    CHECK(page.text("#words") == screen->deal_text());
    // she can go to another building than the one in use
    page.click("#target");
    CHECK(page.shown("#place-1"));
    page.click("#place-1");
    CHECK_FALSE(page.shown("#place-1"));
    CHECK(page.text("#target .name") == "The Second House");
    // the text says how the price comes about and what the purchase costs him with the rival
    CHECK(screen->deal_text().find(rival.m_Name + " asks " + std::to_string(price) + " gold for her: the market price of ") == 0);
    CHECK(screen->deal_text().find("Its attitude falls by ") != std::string::npos);
    ui.save("rival_girls_price");
    page.click("#buy");
    CHECK(rival.m_Girls.find_by_id(id) == nullptr);
    CHECK(second.girls().find_by_id(id) != nullptr);
    CHECK(window_manager().GetActiveBuilding() == ui.brothel);

    // it sells him no second girl for 26 weeks: the screen says so, and what she would cost
    int next = -1;
    for (int i = 0; i < (int)rival.m_Girls.num(); ++i) {
        if (rival.m_Girls.get_girl(i)->is_slave()) { next = i; break; }
    }
    REQUIRE(next >= 0);
    g_Game->gold().misc_credit(100000.0);
    screen->choose(next);
    CHECK(page.disabled("#buy"));
    const int asks = poaching::asking_price(rival, *rival.m_Girls.get_girl(next));
    CHECK(asks > 0);
    CHECK(screen->deal_text() == rival.m_Name + " sells you one girl in 26 weeks: the next one in 26 weeks. It would ask " +
                              std::to_string(asks) + " gold for her today.");
    ui.save("rival_girls_pause");

    // a hostile rival sells nothing, and the screen says so
    rival.m_Attitude.change(-60, "test");
    screen->choose(next);
    CHECK(page.disabled("#buy"));
    CHECK(screen->deal_text().find("is hostile and sells you nothing") != std::string::npos);
}

TEST_CASE("rival girls: the player courts a free girl from the screen") {
    sDetailsUi ui;
    if (!ui.ok) return;
    cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
    REQUIRE(rival.m_Girls.num() >= 3);
    rival.m_Girls.get_girl(0)->set_slave();
    rival.m_Girls.get_girl(1)->remove_status(STATUS_SLAVE);
    rival.m_Girls.get_girl(2)->remove_status(STATUS_SLAVE);
    auto made = std::make_shared<cScreenRivalGirls>();
    made->SetHasHud(true);
    cScreenRivalGirls* screen = made.get();
    window_manager().add_window(made);
    cScreenRivalGirls::show("brothel_2");
    window_manager().push("Rival Girls");
    window_manager().UpdateCurrent();
    REQUIRE(ui.top() == "Rival Girls");
    test_game::cPageProbe page(screen->page());
    auto click_court = [&]() { page.click("#court"); };

    // a slave is bought, not courted
    screen->choose(0);
    CHECK_FALSE(page.shown("#court"));

    // a free girl: the screen says what she asks, before he decides
    screen->choose(1);
    sGirl* girl = rival.m_Girls.get_girl(1);
    const std::string name = girl->FullName();
    const int asks = g_Game->rivals().court_asks(rival, *girl);
    REQUIRE(asks > 0);
    CHECK_FALSE(page.disabled("#court"));
    CHECK(screen->deal_text().find("She leaves " + rival.m_BrothelName + " for " + std::to_string(asks) + " gold, given in 3 weekly gifts") == 0);
    ui.save("rival_girls_court_text");

    // the question says it again, and Cancel starts nothing
    const long gold_before = (long)g_Game->gold().ival();
    click_court();
    REQUIRE(ui.top() == "ModalWindow");
    ui.save("rival_girls_court_question", false);
    ui.press(SDLK_UP);                                      // the last answer: "Cancel"
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    CHECK(ui.top() == "Rival Girls");
    CHECK(rival.m_CourtGirl == 0);
    CHECK(screen->girl() == girl);

    // "Court her": the courtship begins, and no gold is given yet
    click_court();
    REQUIRE(ui.top() == "ModalWindow");
    ui.press(SDLK_DOWN);                                    // the first answer: "Court her: ..."
    ui.press(SDLK_RETURN);
    CHECK(rival.m_CourtGirl == girl->GetID());
    CHECK(rival.m_CourtAsks == asks);
    CHECK((long)g_Game->gold().ival() == gold_before);
    while (ui.top() != "Rival Girls") window_manager().Pop();
    CHECK(screen->girl() == girl);
    CHECK(screen->deal_text().find("You court her: 0 of " + std::to_string(asks) + " gold given. She comes to you in 3 weeks") == 0);
    ui.save("rival_girls_courted");

    // one girl of a house at a time: the other free girl cannot be courted, and the screen says why
    screen->choose(2);
    CHECK(page.disabled("#court"));
    CHECK(screen->deal_text().find("You court " + name + " of this house now: one girl at a time.") != std::string::npos);

    // the girl he courts: the button gives her up, which costs nothing before the first gift
    screen->choose(1);
    CHECK_FALSE(page.disabled("#court"));
    click_court();
    REQUIRE(ui.top() == "ModalWindow");
    ui.save("rival_girls_give_up_question", false);
    ui.press(SDLK_UP);                                      // the last answer: "Go on courting her"
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    CHECK(rival.m_CourtGirl == girl->GetID());
    click_court();
    REQUIRE(ui.top() == "ModalWindow");
    ui.press(SDLK_DOWN);                                    // the first answer: "Give her up"
    ui.press(SDLK_RETURN);
    CHECK(rival.m_CourtGirl == 0);
    CHECK(rival.m_Attitude.tenths() == 0);
    while (ui.top() != "Rival Girls") window_manager().Pop();
    screen->choose(2);
    CHECK_FALSE(page.disabled("#court"));
}

TEST_CASE("girl details: a patron's girl shows her patron, his mood and his pay") {
    sDetailsUi ui;
    if (!ui.ok) return;
    ui.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    auto& book = g_Game->patrons();
    int crane = -1;
    for (int i = 0; i < (int)patrons::all().size(); ++i) if (patrons::all()[i].Name == "Edmund Crane") crane = i;
    REQUIRE(crane >= 0);
    book.offer(*ui.ivy, crane);
    book.answer(true);
    REQUIRE(book.contract_of(ui.ivy->GetID()));
    book.record_week(ui.ivy->GetID(), 68, 640);
    // the offer's event showed its dialog over the screen; back to the details
    window_manager().PopAll();
    window_manager().push("Player's Office");
    window_manager().push("Girl Details");
    window_manager().UpdateCurrent();
    REQUIRE(ui.top() == "Girl Details");

    auto page = ui.see();
    page.click("#page-1");
    REQUIRE(ui.screen->sheet_page() == SHEET_STATS);
    CHECK(ui.row("Patron").value == "Edmund Crane");
    CHECK(ui.row("Mood").value == "satisfied (68)");
    CHECK(ui.row("Mood").tone == ESheetTone::GOOD);
    CHECK(ui.row("Pays").value == "640 gold a week");
    // scroll down to it, for the picture
    ui.screen->page().query("#parts")->SetScrollTop(9999);
    ui.save("details_patron");
}

TEST_CASE("girl details: the treatment button sends her to the clinic and takes her out again") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        INFO(size.first);
        auto page = ui.see();
        const auto press_button = [&]() { page.click("#treatment"); };

        // no clinic: a notice, and nothing happens
        press_button();
        CHECK(ui.ivy->m_Building == ui.brothel);
        window_manager().PopAll();
        window_manager().push("Player's Office");

        auto& clinic = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sClinic()));
        clinic.m_NumRooms = 20;
        ui.ivy->m_DayJob = ui.ivy->m_NightJob = JOB_CLEANING;
        window_manager().push("Girl Details");
        window_manager().UpdateCurrent();
        ui.save(size.first == 1920 ? "treatment_button_1080p" : "treatment_button_4_3");
        press_button();
        ui.save(size.first == 1920 ? "treatment_list_1080p" : "treatment_list_4_3");
        // she is hurt and nobody else works there: only rest in the clinic
        ui.press(SDLK_RETURN);
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        CHECK(ui.ivy->m_Building == &clinic);
        CHECK(ui.ivy->m_DayJob == JOB_GETHEALING);
        ui.save(size.first == 1920 ? "treatment_in_1080p" : "treatment_in_4_3");

        press_button();
        ui.press(SDLK_DOWN);
        ui.press(SDLK_DOWN);
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        CHECK(ui.ivy->m_Building == ui.brothel);
        CHECK(ui.ivy->m_DayJob == JOB_CLEANING);
    }
}

TEST_CASE("girl details: the sheet of a fighter shows her strength, and the arena button changes her style and tactics") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        INFO(size.first);
        auto page = ui.see();
        CHECK_FALSE(page.shown("#arena"));             // she is in a brothel
        CHECK_FALSE(ui.find("Strength"));

        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Sands", BuildingType::ARENA});
        for (STATS stat : {STAT_STRENGTH, STAT_SPIRIT, STAT_CONSTITUTION}) ui.mela->set_stat(stat, 70);
        ui.mela->set_skill_direct(SKILL_COMBAT, 70);
        ui.mela->m_Gladiator.Experience = 42;
        ui.mela->m_Gladiator.Style = gladiators::IRONCLAD;
        ui.mela->m_Gladiator.Wins = 9;
        ui.mela->m_Gladiator.Losses = 7;
        auto& other = ui.mela->m_Gladiator.Opponent;
        other.Name = "Kara Vale";
        other.Style = gladiators::NET;
        other.Skills = 60;
        other.Experience = 50;
        arena.add_girl(ui.brothel->remove_girl(ui.mela.get()));
        ui.press(SDLK_D);
        CHECK(page.shown("#arena"));
        CHECK(ui.row("Style").value == "Ironclad");
        CHECK(ui.row("Strength").value == "42");        // 70 x 71 %, and a net is bad for plates
        CHECK(ui.row("Experience").value == "42");
        CHECK(ui.row("Opponent").value == "Kara Vale, 45");
        CHECK(ui.row("Opponent").tone == ESheetTone::WARNING);
        CHECK(ui.row("Chance").value == "45 %");
        ui.save(size.first == 1920 ? "arena_sheet_1080p" : "arena_sheet_4_3");

        const auto choose = [&](int first, int second) {
            page.click("#arena");
            if (first == 0 && second == 5) ui.save(size.first == 1920 ? "arena_what_1080p" : "arena_what_4_3");
            for (int i = 0; i <= first; ++i) ui.press(SDLK_DOWN);
            ui.press(SDLK_RETURN);
            if (second == 5 || second == 0) {
                ui.save(std::string(first ? "arena_tactics_" : "arena_styles_") + (size.first == 1920 ? "1080p" : "4_3"));
            }
            for (int i = 0; i <= second; ++i) ui.press(SDLK_DOWN);
            ui.press(SDLK_RETURN);
            window_manager().UpdateCurrent();
        };
        choose(0, 5);
        CHECK(gladiators::style(*ui.mela) == gladiators::IRONCLAD);
        CHECK(ui.mela->m_Gladiator.NewStyle == gladiators::ICE);
        std::string text;
        for (const auto& section : ui.sheet_page(SHEET_OVERVIEW).sections) text += section.text;
        CHECK(text.find("She learns to be an ice mage: 4 weeks more") != std::string::npos);
        choose(2, 0);       // after her style and her second style
        CHECK(ui.mela->m_Gladiator.Tactics == gladiators::CAREFUL);
        CHECK(ui.row("Strength").value == "38");
        ui.save(size.first == 1920 ? "arena_after_1080p" : "arena_after_4_3");
    }
}

TEST_CASE("girl details: the talk leads to an evening, to the favourite and to the wedding") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        const std::string width = "_" + std::to_string(size.first);
        auto& house = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
        house.m_NumRooms = 20;
        house.set_name("Your House");
        house.add_girl(ui.brothel->remove_girl(ui.ivy.get()));
        g_Game->gold().misc_credit(50000);
        g_Game->AddTalkCount(20 - g_Game->GetTalkCount());
        auto& ivy = *ui.ivy;
        ivy.set_stat(STAT_HEALTH, 90);
        ivy.set_stat(STAT_TIREDNESS, 10);
        ivy.set_stat(STAT_PCLOVE, 85);
        ivy.set_stat(STAT_REFINEMENT, 75);
        ivy.m_Evenings = 2;
        ivy.m_WeeksPast = 30;
        // the shots show the interface, not the pictures
        auto shot = [&](const std::string& name) {
            for (int i = 0; i < (int)ui.screen->NumWidgets(); ++i) {
                auto* image = dynamic_cast<cImageItem*>(ui.screen->GetWidget(i));
                if (image && image->GetWidth() > 200) image->hide();
            }
            ui.save(name + width);
        };
        auto choose = [&](int option) {
            for (int i = 0; i <= option; ++i) ui.press(SDLK_DOWN);
            ui.press(SDLK_RETURN);
        };
        auto talk = [&] {
            ui.see().click("#interact");
            REQUIRE(ui.top() != "Girl Details");
        };
        // the talk: reward, chat, bedroom, office, evening, lesson, you and her
        const int YOU_AND_HER = 6;
        auto until_card = [&] { for (int i = 0; i < 20 && ui.top() != "Girl Details"; ++i) choose(0); };
        ui.screen->init(false);
        shot("family_card");

        talk();
        shot("family_talk");
        choose(YOU_AND_HER);
        shot("family_not_yet");                         // "2 of 3 evenings together"
        choose(2);                                      // "Go Back", and the first options
        until_card();

        ivy.m_Evenings = 9;
        talk();
        choose(YOU_AND_HER);
        shot("family_menu");
        choose(0);
        shot("family_favourite");
        choose(0);
        until_card();
        CHECK(family::is_favourite(ivy));

        for (int i = 0; i < 30 && !family::is_wife(ivy); ++i) {
            g_Game->AddTalkCount(20 - g_Game->GetTalkCount());
            ivy.m_ProposalWeek = -1;
            talk();
            choose(YOU_AND_HER);
            choose(1);
            if (i == 0) shot("family_wedding");
            choose(0);
            until_card();
        }
        REQUIRE(family::is_wife(ivy));
        ui.screen->init(false);
        shot("family_wife");
        const auto& chips = ui.sheet_page(SHEET_OVERVIEW).sections.front().chips;
        for (const char* label : {"Your wife", "Your favourite"}) {
            CHECK(std::any_of(chips.begin(), chips.end(), [&](const sSheetChip& chip) { return chip.label == label; }));
        }
        talk();
        choose(YOU_AND_HER);
        choose(1);
        shot("family_divorce");
        choose(1);                                      // "Stay married"
        CHECK(family::is_wife(ivy));
        choose(2);
        until_card();
    }
}

TEST_CASE("an interaction can be cancelled, and costs nothing if nothing happened") {
    sDetailsUi ui;
    if (!ui.ok) return;
    g_Game->AddTalkCount(5 - g_Game->GetTalkCount());
    auto talk = [&](sGirl& girl) {
        g_Game->TalkToGirl(girl);
        window_manager().UpdateCurrent();
        REQUIRE(window_manager().GetDialog());
        REQUIRE(g_Game->GetTalkCount() == 4);
    };
    auto options = [] { return window_manager().GetDialog()->content().options; };

    // Esc is the way back
    talk(*ui.ivy);
    CHECK(options().back() == "Cancel");
    CHECK(window_manager().GetDialog()->content().title == "Ivy Thorne");
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK(g_Game->GetTalkCount() == 5);

    // from each menu that opens without a word, back to the first one, and out
    talk(*ui.ivy);
    const auto first = options();
    int menus = 0;
    for (std::size_t i = 0; i + 1 < first.size(); ++i) {
        const bool menu = first[i].rfind("Reward", 0) == 0 || first[i].rfind("Punish", 0) == 0 ||
                          first[i].rfind("Call", 0) == 0 || first[i].rfind("Visit", 0) == 0 ||
                          first[i].rfind("Talk about", 0) == 0;
        if (!menu) continue;
        CAPTURE(first[i]);
        ++menus;
        window_manager().GetDialog()->Answer((int)i);
        window_manager().UpdateCurrent();
        REQUIRE(options() != first);
        CHECK(options().back() == "Go Back");
        ui.press(SDLK_ESCAPE);
        REQUIRE(window_manager().GetDialog());
        CHECK(options() == first);
    }
    CHECK(menus == 5);
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK(g_Game->GetTalkCount() == 5);

    // a prisoner: the chat is left before it begins, so it builds no trust
    auto sable = make_girl("Sable", "Night");
    g_Game->dungeon().AddGirl(sable, DUNGEON_GIRLWHIM);
    const int love = sable->get_stat(STAT_PCLOVE);
    talk(*sable);
    const auto dungeon = options();
    for (int i : {1, 5}) {
        window_manager().GetDialog()->Answer(i);
        window_manager().UpdateCurrent();
        ui.press(SDLK_ESCAPE);
        REQUIRE(window_manager().GetDialog());
        CHECK(options() == dungeon);
    }
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK(sable->get_stat(STAT_PCLOVE) == love);
    CHECK(g_Game->GetTalkCount() == 5);

    // what was done is paid
    talk(*ui.ivy);
    window_manager().GetDialog()->Answer(0);
    window_manager().UpdateCurrent();
    window_manager().GetDialog()->Answer(0);    // money
    for (int i = 0; i < 20 && window_manager().GetDialog(); ++i) ui.press(SDLK_RETURN);
    CHECK_FALSE(window_manager().GetDialog());
    CHECK(g_Game->GetTalkCount() == 4);
}

TEST_CASE("a job from the list of all girls: one torturer for all brothels") {
    sDetailsUi ui;
    if (!ui.ok) return;
    auto& manager = g_Game->job_manager();
    for (sGirl* girl : {ui.ivy.get(), ui.mela.get()}) {
        girl->remove_status(STATUS_SLAVE);
        girl->set_stat(STAT_HEALTH, 100);
    }
    CHECK(manager.assign_job(*ui.ivy, JOB_TORTURER, EJobShift::FULL).empty());
    CHECK(manager.assign_job(*ui.ivy, JOB_TORTURER, EJobShift::FULL).empty());      // she is the one
    auto& second = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    second.m_NumRooms = 20;
    second.add_girl(ui.brothel->remove_girl(ui.mela.get()));
    CHECK(manager.assign_job(*ui.mela, JOB_TORTURER, EJobShift::FULL) == "You can only have one torturer among all of your brothels.");
    CHECK(ui.mela->m_DayJob != JOB_TORTURER);
}
