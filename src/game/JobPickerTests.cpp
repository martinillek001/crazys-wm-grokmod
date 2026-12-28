/*
 * Tests for changing jobs in the girls table: the rows of the job list, and the list on the real brothel screen
 * (open it from a job cell, filter by typing, pick with the mouse or the keys, several girls at once, the keys of the
 * old job lists). Drawing uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the
 * video cannot be initialized, those tests do nothing. If the environment variable WM_UI_SHOTS is set to a folder,
 * screenshots are written there.
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/IListBox.h"
#include "screens/BuildingScreenManagement.h"
#include "screens/cJobPicker.h"
#include "screens/cHud.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    struct sSilentSink : public IMessageSink {
        void message(const std::string& text, int) override { messages.push_back(text); }
        void error(const std::string&) override {}
        std::vector<std::string> messages;
    };

    /// A girl who does not refuse and whose traits are not random.
    sGirl& add_girl(cBuilding& building, const char* first, const char* last, JOBS day, JOBS night) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(first, "", last);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_HAPPINESS, 100);
        girl->set_stat(STAT_OBEDIENCE, 100);
        girl->set_stat(STAT_PCLOVE, 100);
        girl->set_stat(STAT_CHARISMA, 70);
        girl->set_stat(STAT_INTELLIGENCE, 60);
        girl->set_skill_direct(SKILL_SERVICE, 80);
        building.add_girl(girl);
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        return *girl;
    }

    std::vector<EJobFilter> brothel_groups() {
        std::vector<EJobFilter> groups;
        for (int i = 0; i <= JOBFILTER_BROTHEL; ++i) groups.push_back((EJobFilter)i);
        return groups;
    }

    struct sGame {
        sGame() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
        }
        ~sGame() { g_Game = std::move(previous); }

        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
    };

    int find_job(const std::vector<sJobPickerRow>& rows, JOBS job, int from = 0) {
        for (int i = from; i < (int)rows.size(); ++i) {
            if (!rows[i].heading && rows[i].job == job) return i;
        }
        return -1;
    }
}

TEST_CASE("the rows of the job list") {
    sGame game;
    sGirl& mela = add_girl(*game.brothel, "Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID);
    sGirl& kira = add_girl(*game.brothel, "Kira", "Moon", JOB_CLEANING, JOB_BROTHELBARMAID);
    auto& jobs = g_Game->job_manager();

    auto rows = make_job_picker_rows(brothel_groups(), {&mela}, *game.brothel, true, "");
    REQUIRE(rows.size() > 10);
    // her best jobs come first, then each group under its heading
    CHECK(rows[0].heading);
    CHECK(rows[0].text == "Best fit for Mela");
    // best fit, the general jobs and the brothel's own (the bar and the gambling hall moved to the casino)
    CHECK(std::count_if(rows.begin(), rows.end(), [](auto& r) { return r.heading; }) >= 3);
    for (auto& row : rows) {
        if (row.heading) continue;
        CHECK_FALSE(row.text.empty());
        CHECK_FALSE(row.rating.empty());
        // only jobs that can be done at night
        CHECK(jobs.get_job_info(row.job).Shift != EJobShift::DAY);
    }

    int barmaid = find_job(rows, JOB_BROTHELBARMAID, 5);
    REQUIRE(barmaid >= 0);
    CHECK(rows[barmaid].current);
    CHECK(rows[barmaid].here == 2);
    CHECK_FALSE(rows[barmaid].locked);
    int masseuse = find_job(rows, JOB_MASSEUSE, 5);
    REQUIRE(masseuse >= 0);
    CHECK_FALSE(rows[masseuse].current);
    CHECK(rows[masseuse].here == 0);

    SUBCASE("a search keeps only the matching jobs, in any case") {
        auto found = make_job_picker_rows(brothel_groups(), {&mela}, *game.brothel, true, "BAR");
        REQUIRE_FALSE(found.empty());
        for (auto& row : found) {
            if (row.heading) {
                CHECK(row.text.find("Best fit") == std::string::npos);
                continue;
            }
            std::string name = row.text;
            for (auto& c : name) c = (char)std::tolower((unsigned char)c);
            CHECK(name.find("bar") != std::string::npos);
        }
        CHECK(find_job(found, JOB_BROTHELBARMAID) >= 0);
        CHECK(make_job_picker_rows(brothel_groups(), {&mela}, *game.brothel, true, "no such job").empty());
    }
    SUBCASE("several girls") {
        auto both = make_job_picker_rows(brothel_groups(), {&mela, &kira}, *game.brothel, true, "");
        // no best fit and no single rating
        CHECK(both.front().text != "Best fit for Mela");
        for (auto& row : both) CHECK(row.rating.empty());
        // one who is not protected is enough for the mark
        game.brothel->m_AntiPreg.AutoBuy = true;
        kira.m_UseAntiPreg = false;
        both = make_job_picker_rows(brothel_groups(), {&mela, &kira}, *game.brothel, true, "");
        CHECK(both[find_job(both, JOB_WHOREBROTHEL)].pregnancy == EPregnancyRisk::OFTEN);
        kira.m_UseAntiPreg = true;
        both = make_job_picker_rows(brothel_groups(), {&mela, &kira}, *game.brothel, true, "");
        CHECK(both[find_job(both, JOB_WHOREBROTHEL)].pregnancy == EPregnancyRisk::NONE);
        CHECK(both[find_job(both, JOB_BROTHELBARMAID)].current);
        auto day = make_job_picker_rows(brothel_groups(), {&mela, &kira}, *game.brothel, false, "");
        CHECK_FALSE(day[find_job(day, JOB_MASSEUSE)].current);
    }
    SUBCASE("the jobs that can make her pregnant are marked, if nothing protects her") {
        auto risk = [&](JOBS job) {
            auto now = make_job_picker_rows(brothel_groups(), {&mela}, *game.brothel, true, "");
            return now[find_job(now, job)].pregnancy;
        };
        CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::OFTEN);
        CHECK(risk(JOB_MASSEUSE) == EPregnancyRisk::SELDOM);
        CHECK(risk(JOB_CLEANING) == EPregnancyRisk::NONE);
        game.brothel->m_AntiPreg.Potions = 1;
        CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::NONE);
        mela.m_UseAntiPreg = false;
        CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::OFTEN);
        mela.m_PregCooldown = 3;
        CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::NONE);
    }
    SUBCASE("a job she cannot do is locked, with the game's reason") {
        mela.set_slave();
        auto slave = make_job_picker_rows(brothel_groups(), {&mela}, *game.brothel, false, "");
        int matron = find_job(slave, JOB_MATRON);
        REQUIRE(matron >= 0);
        CHECK(slave[matron].locked);
        CHECK_FALSE(slave[matron].reason.empty());
        // a locked job is not among her best (as a slave she may have no best jobs at all)
        if (slave.front().text.rfind("Best fit", 0) == 0) {
            for (int i = 1; i < (int)slave.size() && !slave[i].heading; ++i) CHECK(slave[i].job != JOB_MATRON);
        }
    }
}

TEST_CASE("job ratings") {
    sGame game;
    sGirl& mela = add_girl(*game.brothel, "Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID);
    auto rating = job_rating(mela, JOB_MASSEUSE);
    CHECK(std::string("ISABCDEX").find(rating.letter) != std::string::npos);
    CHECK(rating.letter.size() == 1);
    CHECK(rating.rank >= -1);
    CHECK(job_rating_color("S").g > job_rating_color("S").r);
    CHECK(job_rating_color("E").r > job_rating_color("E").g);
}

namespace {
    /// The game above, with the interface, the HUD and the real brothel screen.
    struct sScreenUi : sGame {
        explicit sScreenUi(int width = 1920, int height = 1080) : width(width), height(height) {
            mela = &add_girl(*brothel, "Mela", "Ross", JOB_MASSEUSE, JOB_BROTHELBARMAID);
            kira = &add_girl(*brothel, "Kira", "Moon", JOB_CLEANING, JOB_RESTING);
            lyra = &add_girl(*brothel, "Lyra", "Vale", JOB_RESTING, JOB_MASSEUSE);

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            auto made = std::make_shared<cScreenGirlManagement>();
            made->set_name("Girl Management Brothel");
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Girl Management Brothel");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sScreenUi() {
            if (ok) ShutdownInterface();
        }

        IListBox& table() { return *screen->GetListBox(screen->girl_table_id()); }
        cJobPicker& picker() { return screen->job_picker(); }

        void click(int x, int y) {
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void click_cell(int row, const char* column) {
            SDL_Rect r = table().GetCellRect(row, column);
            REQUIRE(r.w > 0);
            click(r.x + r.w / 2, r.y + r.h / 2);
        }
        void click_row(int index) {
            SDL_Rect r = picker().RowRect(index);
            REQUIRE(r.w > 0);
            click(r.x + r.w / 2, r.y + r.h / 2);
        }
        void press(SDL_Keycode key, Uint16 mod = KMOD_NONE) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, mod, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
        }
        void type(const std::string& text) {
            for (char c : text) press((SDL_Keycode)c);
        }
        void hold(SDL_Keycode key, bool down) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, KMOD_NONE, 0};
            window_manager().OnKeyEvent(sym, down);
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
        IBuildingScreenManagement* screen = nullptr;
        sGirl* mela = nullptr;
        sGirl* kira = nullptr;
        sGirl* lyra = nullptr;
    };
}

TEST_CASE("a click on a job cell opens the job list for that shift") {
    sScreenUi ui;
    if (!ui.ok) return;
    CHECK_FALSE(ui.picker().IsOpen());
    ui.save("girls_table");

    ui.click_cell(0, "NightJob");
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.picker().IsNight());
    CHECK(ui.screen->is_night_shift());
    CHECK(ui.table().GetActiveColumn() == "NightJob");
    // it starts on her job, and hangs below the cell
    int highlighted = ui.picker().Highlighted();
    REQUIRE(highlighted >= 0);
    CHECK(ui.picker().Rows()[highlighted].job == JOB_BROTHELBARMAID);
    SDL_Rect cell = ui.table().GetCellRect(0, "NightJob");
    CHECK(ui.picker().Rect().y >= cell.y + cell.h);
    CHECK(ui.picker().Rect().y + ui.picker().Rect().h <= 1080);
    ui.save("girls_job_picker");

    SUBCASE("a click on a job gives it to her and closes the list") {
        ui.type("mass");
        int masseuse = find_job(ui.picker().Rows(), JOB_MASSEUSE);
        REQUIRE(masseuse >= 0);
        ui.click_row(masseuse);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mela->m_NightJob == JOB_MASSEUSE);
        CHECK(ui.mela->m_DayJob == JOB_MASSEUSE);   // unchanged: she was a masseuse by day already
        CHECK(ui.kira->m_NightJob == JOB_RESTING);
    }
    SUBCASE("typing filters the list, Enter gives the job") {
        ui.type("clean");
        CHECK(ui.picker().Search() == "clean");
        REQUIRE(ui.picker().Highlighted() >= 0);
        CHECK(ui.picker().Rows()[ui.picker().Highlighted()].job == JOB_CLEANING);
        ui.save("girls_job_picker_search");
        ui.press(SDLK_RETURN);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mela->m_NightJob == JOB_CLEANING);
        CHECK(ui.mela->m_DayJob == JOB_MASSEUSE);
    }
    SUBCASE("Shift+Enter gives the job for the day and the night") {
        ui.type("clean");
        ui.press(SDLK_RETURN, KMOD_LSHIFT);
        CHECK(ui.mela->m_NightJob == JOB_CLEANING);
        CHECK(ui.mela->m_DayJob == JOB_CLEANING);
    }
    SUBCASE("arrows move, Escape closes without a change and without leaving the screen") {
        int before = ui.picker().Highlighted();
        ui.press(SDLK_DOWN);
        CHECK(ui.picker().Highlighted() != before);
        CHECK_FALSE(ui.picker().Rows()[ui.picker().Highlighted()].heading);
        ui.press(SDLK_ESCAPE);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mela->m_NightJob == JOB_BROTHELBARMAID);
        CHECK(window_manager().GetWindow() == ui.screen);
    }
    SUBCASE("N types into the search and does not end the week") {
        ui.press(SDLK_n);
        CHECK(ui.picker().Search() == "n");
        CHECK(g_Game->get_weeks_played() == 0);
    }
    SUBCASE("a click outside closes it") {
        ui.click(200, 1000);
        CHECK_FALSE(ui.picker().IsOpen());
        CHECK(ui.mela->m_NightJob == JOB_BROTHELBARMAID);
    }
    SUBCASE("a locked job cannot be picked") {
        ui.press(SDLK_ESCAPE);
        ui.mela->set_slave();
        ui.click_cell(0, "DayJob");
        REQUIRE(ui.picker().IsOpen());
        int matron = find_job(ui.picker().Rows(), JOB_MATRON);
        REQUIRE(matron >= 0);
        CHECK(ui.picker().Rows()[matron].locked);
        SDL_Rect r = ui.picker().RowRect(matron);
        if (r.w > 0) {
            ui.click_row(matron);
            CHECK(ui.mela->m_DayJob == JOB_MASSEUSE);
        }
    }
}

TEST_CASE("the job list warns of a pregnancy") {
    for (auto [width, height] : {std::pair{1920, 1080}, std::pair{1024, 768}}) {
        CAPTURE(width);
        sScreenUi ui(width, height);
        if (!ui.ok) return;
        const std::string size = std::to_string(width);
        ui.click_cell(0, "NightJob");
        REQUIRE(ui.picker().IsOpen());
        ui.save("job_pregnancy_seldom_" + size);
        auto highlight = [&](JOBS job) {
            const auto& rows = ui.picker().Rows();
            for (int i = 0; i < (int)rows.size() && rows[ui.picker().Highlighted()].job != job; ++i) ui.press(SDLK_DOWN);
            REQUIRE(rows[ui.picker().Highlighted()].job == job);
            return rows[ui.picker().Highlighted()].pregnancy;
        };
        CHECK(highlight(JOB_WHOREBROTHEL) == EPregnancyRisk::OFTEN);
        ui.save("job_pregnancy_often_" + size);
        ui.press(SDLK_ESCAPE);
        ui.brothel->m_AntiPreg.AutoBuy = true;
        ui.click_cell(0, "NightJob");
        CHECK(highlight(JOB_WHOREBROTHEL) == EPregnancyRisk::NONE);
        ui.save("job_pregnancy_protected_" + size);
    }
}

TEST_CASE("one job for several selected girls") {
    sScreenUi ui;
    if (!ui.ok) return;
    // Ctrl+click adds Kira to the selection
    ui.hold(SDLK_LCTRL, true);
    SDL_Rect name = ui.table().GetCellRect(1, "Name");
    ui.click(name.x + 20, name.y + name.h / 2);
    ui.hold(SDLK_LCTRL, false);
    CHECK(ui.table().NumSelectedElements() == 2);

    // a click on a job of a selected girl keeps the selection
    ui.click_cell(1, "DayJob");
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.table().NumSelectedElements() == 2);
    CHECK_FALSE(ui.picker().IsNight());
    ui.save("girls_job_picker_bulk");
    ui.type("security");
    ui.press(SDLK_RETURN);
    CHECK(ui.mela->m_DayJob == JOB_SECURITY);
    CHECK(ui.kira->m_DayJob == JOB_SECURITY);
    CHECK(ui.lyra->m_DayJob == JOB_RESTING);
    CHECK(ui.mela->m_NightJob == JOB_BROTHELBARMAID);

    // a click on a girl who is not selected works on her alone
    ui.click_cell(2, "DayJob");
    REQUIRE(ui.picker().IsOpen());
    CHECK(ui.table().NumSelectedElements() == 1);
    ui.press(SDLK_ESCAPE);
}

TEST_CASE("the keys of the old job lists still work") {
    sScreenUi ui;
    if (!ui.ok) return;
    // Mela is selected, the day shift is active
    CHECK_FALSE(ui.screen->is_night_shift());
    CHECK(ui.table().GetActiveColumn() == "DayJob");

    ui.press(SDLK_c);
    CHECK(ui.screen->is_night_shift());
    CHECK(ui.table().GetActiveColumn() == "NightJob");
    JOBS before = ui.mela->m_NightJob;
    ui.press(SDLK_q);
    CHECK(ui.mela->m_NightJob != before);
    ui.press(SDLK_e);
    CHECK(ui.mela->m_NightJob == before);
    // W / S jump to another group of jobs: from the brothel back to the general jobs
    ui.press(SDLK_w);
    CHECK_FALSE(g_Game->job_manager().is_in_filter(JOBFILTER_BROTHEL, ui.mela->m_NightJob));
    CHECK(ui.mela->m_DayJob == JOB_MASSEUSE);

    ui.press(SDLK_z);
    CHECK_FALSE(ui.screen->is_night_shift());
    // Enter opens the list for the active shift
    ui.press(SDLK_RETURN);
    REQUIRE(ui.picker().IsOpen());
    CHECK_FALSE(ui.picker().IsNight());
    ui.press(SDLK_ESCAPE);
}
