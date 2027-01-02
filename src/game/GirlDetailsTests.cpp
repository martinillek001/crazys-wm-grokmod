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
#include "Gladiators.h"
#include "doctest.h"
#include "IGame.h"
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
#include "screens/cScreenPrison.h"
#include "screens/cScreenRivalGirls.h"
#include "cRival.h"
#include "Factions.h"
#include "Family.h"
#include "buildings/house/cHouse.h"
#include "buildings/cDungeon.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "Poaching.h"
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
        cGirlSheetView& sheet() { return screen->sheet(); }
        const sSheetPage& page(int index) { return sheet().Sheet().pages.at(index); }
        /// The line `label` of the current page: section and row, or {-1, -1}.
        std::pair<int, int> find(const std::string& label) {
            const auto& sections = page(sheet().Page()).sections;
            for (int s = 0; s < (int)sections.size(); ++s) {
                for (int r = 0; r < (int)sections[s].rows.size(); ++r) {
                    if (sections[s].rows[r].label == label) return {s, r};
                }
            }
            return {-1, -1};
        }
        const sSheetRow& row(const std::string& label) {
            auto [s, r] = find(label);
            REQUIRE(s >= 0);
            return page(sheet().Page()).sections[s].rows[r];
        }
        void wheel(int x, int y, bool down) {
            move(x, y);
            window_manager().OnMouseWheel(x, y, down);
        }
        /// The widgets that the player clicks or drags, and the picture, as shown.
        std::vector<std::pair<std::string, SDL_Rect>> controls() {
            std::vector<std::pair<std::string, SDL_Rect>> found;
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                cUIWidget* w = screen->GetWidget(i);
                if (!w || w->IsHidden()) continue;
                std::string kind;
                if (dynamic_cast<cButton*>(w)) kind = "button";
                else if (dynamic_cast<cSlider*>(w)) kind = "slider";
                else if (dynamic_cast<cCheckBox*>(w)) kind = "checkbox";
                else if (dynamic_cast<cImageItem*>(w)) kind = "picture";
                else continue;
                found.emplace_back(kind + " " + std::to_string(i),
                                   SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()});
            }
            return found;
        }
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

TEST_CASE("girl details: a sheet with bars and groups takes the place of the long text") {
    sDetailsUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.top() == "Girl Details");
    cGirlSheetView& sheet = ui.sheet();
    REQUIRE(sheet.Sheet().pages.size() == 3);
    CHECK(ui.page(SHEET_OVERVIEW).name == "Overview");
    CHECK(ui.page(SHEET_STATS).name == "Stats");
    CHECK(ui.page(SHEET_JOBS).name == "Job ratings");
    CHECK(sheet.Page() == SHEET_OVERVIEW);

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

    // skills in their groups, with her cap
    const auto& sections = ui.page(SHEET_OVERVIEW).sections;
    std::vector<std::string> titles;
    for (const auto& section : sections) titles.push_back(section.title);
    CHECK(titles == std::vector<std::string>{"", "Condition", "At a glance", "Skills", "Sex skills"});
    CHECK(sections[3].rows.size() == 11);
    CHECK(sections[4].rows.size() == 11);
    const sSheetRow& magic = ui.row("Magic");
    CHECK(magic.value == "12");
    if (magic.cap >= 0.f) CHECK(magic.tooltip.find("cap") != std::string::npos);

    // the old text and its button are gone; the sheet is where the text was, beside the picture
    SDL_Rect area = sheet.Area();
    CHECK(area.w > 0);
    CHECK(area.h > 0);
    for (auto& [kind, r] : ui.controls()) {
        INFO(kind);
        CHECK_FALSE(overlap(area, r));
    }
    // the first page fits without scrolling
    ui.draw();
    CHECK(sheet.MaxScroll() == 0);
    ui.save("details_overview");
}

TEST_CASE("girl details: tabs, S and the wheel turn and scroll the pages") {
    sDetailsUi ui;
    if (!ui.ok) return;
    cGirlSheetView& sheet = ui.sheet();
    ui.draw();

    SDL_Rect stats = sheet.TabRect(SHEET_STATS);
    REQUIRE(stats.w > 0);
    ui.click(stats.x + stats.w / 2, stats.y + stats.h / 2);
    CHECK(sheet.Page() == SHEET_STATS);
    CHECK(ui.row("Fear of you").kind == sSheetRow::BAR);
    CHECK(ui.row("Accommodation").kind == sSheetRow::FACT);

    // the stats page is longer than the sheet: the wheel scrolls it, but not from outside
    ui.draw();
    REQUIRE(sheet.MaxScroll() > 0);
    const SDL_Rect content = sheet.ContentRect();
    ui.wheel(content.x + 20, content.y + 40, true);
    CHECK(sheet.Scroll() > 0);
    const int scrolled = sheet.Scroll();
    ui.wheel(content.x + content.w + 200, content.y + 40, true);
    CHECK(sheet.Scroll() == scrolled);
    ui.save("details_stats");

    ui.press(SDLK_S);
    CHECK(sheet.Page() == SHEET_JOBS);
    CHECK(sheet.Scroll() == 0);
    ui.press(SDLK_S);
    CHECK(sheet.Page() == SHEET_OVERVIEW);
    ui.press(SDLK_S, SDL_KMOD_LSHIFT);
    CHECK(sheet.Page() == SHEET_JOBS);

    // job ratings: her building first, a letter for each job
    const auto& jobs = ui.page(SHEET_JOBS).sections;
    REQUIRE(jobs.size() >= 3);
    CHECK(jobs.front().title == "Brothel");
    CHECK(jobs.back().title == "How to read this");
    const sSheetRow& cleaning = ui.row("Cleaning");
    CHECK(cleaning.kind == sSheetRow::GRADE);
    CHECK(cleaning.value == "estimate");
    CHECK(std::string("ISABCDEX\xE2\x80\x93").find(cleaning.grade) != std::string::npos);
    ui.save("details_jobs");

    // the next girl: the same page, from the top
    ui.press(SDLK_D);
    CHECK(ui.screen->get_image_girl() == ui.mela.get());
    CHECK(sheet.Page() == SHEET_JOBS);
    CHECK(sheet.Scroll() == 0);
    ui.press(SDLK_A);
    CHECK(ui.screen->get_image_girl() == ui.ivy.get());

    // Escape is Back
    ui.press(SDLK_ESCAPE);
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("girl details: tooltips explain the level, caps and job ratings") {
    sDetailsUi ui;
    if (!ui.ok) return;
    cGirlSheetView& sheet = ui.sheet();
    ui.draw();
    auto [s, r] = ui.find("Level 3");
    REQUIRE(s >= 0);
    SDL_Rect level = sheet.RowRect(s, r);
    const void* key = nullptr;
    sTooltipContent content;
    REQUIRE(sheet.TooltipAt(level.x + 10, level.y + level.h / 2, key, content));
    CHECK(content.title == "Level 3");
    CHECK(content.body == "She needs 280 more experience for level 4.");

    sheet.SetPage(SHEET_JOBS);
    ui.draw();
    std::tie(s, r) = ui.find("Cleaning");
    REQUIRE(s >= 0);
    SDL_Rect cleaning = sheet.RowRect(s, r);
    REQUIRE(sheet.TooltipAt(cleaning.x + 40, cleaning.y + cleaning.h / 2, key, content));
    CHECK(content.body.find("estimate") != std::string::npos);
}

TEST_CASE("girl details: the buttons and sliders do not overlap") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1366, 768}}) {
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        ui.draw();
        auto controls = ui.controls();
        CHECK(controls.size() >= 12);
        for (std::size_t a = 0; a < controls.size(); ++a) {
            for (std::size_t b = a + 1; b < controls.size(); ++b) {
                INFO(size.first << ": " << controls[a].first << " and " << controls[b].first);
                CHECK_FALSE(overlap(controls[a].second, controls[b].second));
            }
        }
        if (size.first == 1366) ui.save("details_768p");
    }
}

TEST_CASE("girl details: a girl he courted holds him to the share he promised her") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(size.first);
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        sGirl& ivy = *ui.ivy;
        ivy.remove_status(STATUS_SLAVE);
        const int slider_id = ui.screen->get_id_optional("HousePercSlider");
        const int label_id = ui.screen->get_id_optional("HousePercValue");
        REQUIRE(slider_id >= 0);
        REQUIRE(label_id >= 0);
        cSlider* slider = ui.screen->GetSlider(slider_id);
        REQUIRE(slider);
        auto text = [&]() { return ui.screen->GetTextItem(label_id)->GetText(); };

        // no promise: the share is his to set
        slider->Value(80, true);
        CHECK(ivy.house() == 80);
        CHECK(text() == "House Percentage: 80%");

        // she came for his promise to take no more than half: the screen says so
        ivy.promise_house(50, (int)g_Game->get_weeks_played() + 26);
        ui.screen->init(false);
        CHECK(ivy.house() == 50);
        CHECK(slider->Value() == 50);
        CHECK(text() == "House: 50%, promised 50%");
        // more he cannot take: the slider goes back
        slider->Value(90, true);
        CHECK(ivy.house() == 50);
        CHECK(slider->Value() == 50);
        CHECK(text() == "House: 50%, promised 50%");
        // even the widest text fits one line of the label
        ivy.promise_house(100, (int)g_Game->get_weeks_played() + 26);
        ui.screen->init(false);
        slider->Value(100, true);
        CHECK(text() == "House: 100%, promised 100%");
        ui.save(size.first == 1920 ? "girl_details_promise_wide_1080p" : "girl_details_promise_wide_4_3");
        ivy.promise_house(50, (int)g_Game->get_weeks_played() + 26);
        ui.screen->init(false);
        // less he can
        slider->Value(30, true);
        CHECK(ivy.house() == 30);
        CHECK(text() == "House: 30%, promised 50%");
        ui.save(size.first == 1920 ? "girl_details_promise_1080p" : "girl_details_promise_4_3");

        // the promise is over: the share is his to set again
        ivy.end_house_promise();
        ui.screen->init(false);
        slider->Value(90, true);
        CHECK(ivy.house() == 90);
        CHECK(text() == "House Percentage: 90%");
    }
}

TEST_CASE("girl details: H and J move the share of the house by one point") {
    sDetailsUi ui;
    if (!ui.ok) return;
    sGirl& ivy = *ui.ivy;
    ivy.remove_status(STATUS_SLAVE);
    const int slider_id = ui.screen->get_id_optional("HousePercSlider");
    const int label_id = ui.screen->get_id_optional("HousePercValue");
    REQUIRE(slider_id >= 0);
    REQUIRE(label_id >= 0);
    cSlider* slider = ui.screen->GetSlider(slider_id);
    REQUIRE(slider);
    auto text = [&]() { return ui.screen->GetTextItem(label_id)->GetText(); };
    slider->Value(60, true);
    REQUIRE(ivy.house() == 60);

    // J: one point more; the slider and the text follow
    ui.press(SDLK_J);
    CHECK(ivy.house() == 61);
    CHECK(slider->Value() == 61);
    CHECK(text() == "House Percentage: 61%");
    // H: one point less
    ui.press(SDLK_H);
    ui.press(SDLK_H);
    CHECK(ivy.house() == 59);
    CHECK(slider->Value() == 59);
    CHECK(text() == "House Percentage: 59%");

    // they stop at nothing and at everything
    slider->Value(0, true);
    ui.press(SDLK_H);
    CHECK(ivy.house() == 0);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 1);
    slider->Value(100, true);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 100);
    CHECK(text() == "House Percentage: 100%");
    ui.press(SDLK_H);
    CHECK(ivy.house() == 99);

    // and at the share he promised a girl he courted
    ivy.promise_house(50, (int)g_Game->get_weeks_played() + 26);
    ui.screen->init(false);
    ui.press(SDLK_J);
    CHECK(ivy.house() == 50);
    CHECK(slider->Value() == 50);
    CHECK(text() == "House: 50%, promised 50%");
    ui.press(SDLK_H);
    CHECK(ivy.house() == 49);
    CHECK(text() == "House: 49%, promised 50%");
}

TEST_CASE("prison: every prisoner is listed, with her sheet and what her release costs") {
    sDetailsUi ui;
    if (!ui.ok) return;
    // three prisoners; the list used to skip every second one
    for (const char* name : {"Ada", "Bea", "Cora"}) {
        prison::lock_up(make_girl(name, "Vane"), prison::EOffence::THEFT, "");
    }
    g_Game->gold().misc_credit(1000000);
    auto made = std::make_shared<cScreenPrison>();
    made->SetHasHud(true);
    cScreenPrison* prison = made.get();
    window_manager().add_window(made);
    window_manager().push("Prison");
    window_manager().UpdateCurrent();
    REQUIRE(ui.top() == "Prison");

    auto* list = prison->GetListBox(prison->list_id());
    REQUIRE(list);
    CHECK(list->NumItems() == 3);

    // the first one is selected and her sheet shows, as a buyer sees her
    cGirlSheetView& sheet = prison->sheet();
    REQUIRE(sheet.Sheet().pages.size() == 3);
    CHECK(sheet.Sheet().pages[SHEET_OVERVIEW].sections[1].title == "At a glance");
    cButton* release = prison->GetButton(prison->release_button_id());
    REQUIRE(release);
    CHECK(release->GetLabel().find("gold") != std::string::npos);
    CHECK_FALSE(release->IsDisabled());

    // another one: her sheet, from the top of the same page
    sheet.SetPage(SHEET_STATS);
    prison->SetSelectedItemInList(prison->list_id(), 2, true);
    CHECK(sheet.Page() == SHEET_STATS);
    ui.press(SDLK_S);
    CHECK(sheet.Page() == SHEET_JOBS);

    // the sheet sits beside the list and the buttons
    ui.draw();
    const SDL_Rect area = sheet.Area();
    REQUIRE(area.w > 0);
    for (int i = 0; i < (int)prison->NumWidgets(); ++i) {
        cUIWidget* w = prison->GetWidget(i);
        if (!w || w->IsHidden()) continue;
        if (!dynamic_cast<cButton*>(w) && !dynamic_cast<cListBox*>(w)) continue;
        INFO("widget " << i);
        CHECK_FALSE(overlap(area, SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()}));
    }
    sheet.SetPage(SHEET_OVERVIEW);
    ui.save("prison_sheet");

    // releasing her takes her out of the prison and the list
    ui.click(release->GetXPos() + release->GetWidth() / 2, release->GetYPos() + release->GetHeight() / 2);
    CHECK(g_Game->GetPrison().num() == 2);
    CHECK(list->NumItems() == 2);
}

TEST_CASE("prison: the button says what can be done for each prisoner, in a 16:9 and a 4:3 window") {
    using namespace prison;
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        CAPTURE(size.first);
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        g_Game->gold().misc_credit(1000000);
        sGirl* debtor = nullptr;
        while (!debtor) debtor = add_from_town(EOffence::PROSTITUTION);
        while (!add_from_town(EOffence::RUNAWAY)) {}
        while (!add_from_town(EOffence::HELD_SLAVE)) {}
        lock_up(make_girl("Ada", "Vane"), EOffence::DRUGS, "");
        g_Game->prison().gang_men().push_back({"Slow Rabbit Dogs", 5, 3});
        auto made = std::make_shared<cScreenPrison>();
        made->SetHasHud(true);
        cScreenPrison* screen = made.get();
        window_manager().add_window(made);
        window_manager().push("Prison");
        window_manager().UpdateCurrent();
        auto* list = screen->GetListBox(screen->list_id());
        REQUIRE(list->NumItems() == 5);
        cButton* button = screen->GetButton(screen->release_button_id());
        auto label = [&](int row) {
            screen->SetSelectedItemInList(screen->list_id(), row, true);
            return button->GetLabel();
        };
        CHECK(label(0).find("Make an offer") == 0);
        CHECK(label(0).find("%") != std::string::npos);
        CHECK(button->GetTooltipBody().find("Chance that she agrees") != std::string::npos);
        ui.draw();
        ui.save(size.first == 1920 ? "prison_offer" : "prison_offer_43");
        CHECK(label(1).find("Buy") == 0);
        CHECK_FALSE(button->IsDisabled());
        CHECK(label(2) == "Belongs to someone");
        CHECK(button->IsDisabled());
        CHECK(label(3).find("Pay her release") == 0);
        CHECK(label(3).find("200 gold") != std::string::npos);
        CHECK(label(1000).find("Pay their bail") == 0);
        CHECK(button->IsDisabled());        // the gang does not work for the player
        ui.draw();
        ui.save(size.first == 1920 ? "prison_gang" : "prison_gang_43");

        // a rival's people: its free girl can be offered, tried or sent back, its slave only sent back
        cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 5, 6, 0);
        for (bool slave : {false, true}) {
            auto girl = make_girl(slave ? "Berta" : "Cora", "Lane");
            if (slave) girl->set_slave();
            sGirl& ref = *girl;
            g_Game->rivals().give_girl(rival, std::move(girl));
            arrest_rival_girl(rival, ref);
        }
        arrest_rival_gang(rival);
        g_Game->prison().gang_men().push_back({"Brawlers", 3, 4, "", true});
        g_Game->buildings().AddBuilding(BrothelCreationData{10, "", BuildingType::FARM});
        auto& factions = g_Game->factions();
        factions.change(factions::EFaction::GUARD, 40, "test");
        screen->init(false);
        REQUIRE(list->NumItems() == 9);
        cButton* ask = screen->GetButton(screen->ask_button_id());
        cButton* hire = screen->GetButton(screen->hire_button_id());
        CHECK(label(1002).find("Recruit 3 men") == 0);
        CHECK(ask->IsDisabled());
        CHECK(hire->IsDisabled());
        cButton* rig = screen->GetButton(screen->rig_button_id());
        cButton* back = screen->GetButton(screen->send_back_button_id());
        CHECK(label(1001) == "Belong to someone");
        CHECK(button->IsDisabled());
        CHECK(label(5) == "Belongs to someone");
        CHECK(rig->IsDisabled());
        CHECK_FALSE(back->IsDisabled());
        CHECK(label(4).find("Make an offer") == 0);
        CHECK(rig->GetLabel().find("Rig her trial") == 0);
        CHECK(rig->GetLabel().find("50%") != std::string::npos);
        CHECK_FALSE(rig->IsDisabled());
        CHECK(back->GetLabel().find("340 gold") != std::string::npos);      // a favourable guard asks less
        ui.draw();
        ui.save(size.first == 1920 ? "prison_rival" : "prison_rival_43");
        // the trial asks first
        ui.click(rig->GetXPos() + rig->GetWidth() / 2, rig->GetYPos() + rig->GetHeight() / 2);
        CHECK(ui.top() != "Prison");
        ui.draw();
        ui.save(size.first == 1920 ? "prison_trial" : "prison_trial_43");
        CHECK(g_Game->GetPrison().num() == 6);
        ui.press(SDLK_UP);              // the last answer: "Cancel"
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        REQUIRE(ui.top() == "Prison");
        CHECK(g_Game->GetPrison().num() == 6);
        label(5);
        ui.click(back->GetXPos() + back->GetWidth() / 2, back->GetYPos() + back->GetHeight() / 2);
        CHECK(list->NumItems() == 8);
        CHECK(rival.m_Attitude.points() == prison::SEND_BACK_THANKS);
        label(0);
        // a woman from the town: to the church, or hired and sent back to her cell
        CHECK(back->GetLabel().find("Church shelter") == 0);
        CHECK_FALSE(back->IsDisabled());
        CHECK_FALSE(hire->IsDisabled());
        ui.draw();
        ui.save(size.first == 1920 ? "prison_town" : "prison_town_43");
        ui.click(hire->GetXPos() + hire->GetWidth() / 2, hire->GetYPos() + hire->GetHeight() / 2);
        CHECK(is_hired(*screen->get_selected_girl()));
        CHECK(hire->GetLabel() == "Back to her cell");
        ui.click(hire->GetXPos() + hire->GetWidth() / 2, hire->GetYPos() + hire->GetHeight() / 2);
        CHECK_FALSE(is_hired(*screen->get_selected_girl()));

        // buying takes her off the list
        label(1);
        ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
        CHECK(list->NumItems() == 7);
        CHECK(ui.brothel->num_girls() == 3);

        // the player's own girl can be broken out, after a question
        auto& gangs = g_Game->gang_manager();
        gangs.AddNewGang(false);
        gangs.HireGang(0);
        gangs.GetPlayerGangs().back()->m_Num = 10;
        CHECK(label(2).find("Pay her release") == 0);
        CHECK(rig->GetLabel().find("Break her out") == 0);
        CHECK(rig->GetLabel().find("%") != std::string::npos);
        CHECK_FALSE(rig->IsDisabled());
        ui.draw();
        ui.save(size.first == 1920 ? "prison_break" : "prison_break_43");
        ui.click(rig->GetXPos() + rig->GetWidth() / 2, rig->GetYPos() + rig->GetHeight() / 2);
        CHECK(ui.top() != "Prison");
        ui.draw();
        ui.save(size.first == 1920 ? "prison_break_ask" : "prison_break_ask_43");
        ui.press(SDLK_UP);
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        REQUIRE(ui.top() == "Prison");
        CHECK(g_Game->prison().alert() == 0);
        // the men of a gang too
        CHECK(label(1000).find("Pay their bail") == 0);
        CHECK(rig->GetLabel().find("Break them out") == 0);
        CHECK(rig->IsDisabled());           // their gang does not work for the player

        // the auction: a rival answers the first bid, and she stays selected
        REQUIRE(open_auction());
        rival.m_Gold = 1000000;
        auto& auction = g_Game->prison().auction();
        auction.Bidders = {{rival.m_Name, auction.Start + auction.Step}};
        screen->init(false);
        CHECK(label(4).find("Bid") == 0);
        CHECK(button->GetLabel().find(std::to_string(auction.Start) + " gold") != std::string::npos);
        CHECK_FALSE(button->IsDisabled());
        CHECK(rig->GetLabel() == "Rig her trial");
        const int second = auction.Start + 2 * auction.Step;
        ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
        CHECK(button->GetLabel().find(std::to_string(second) + " gold") != std::string::npos);
        ui.draw();
        ui.save(size.first == 1920 ? "prison_auction" : "prison_auction_43");
        ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
        CHECK(auction.Girl == 0);
        CHECK(ui.brothel->num_girls() == 4);
    }
}

TEST_CASE("rival girls: the screen of a rival's girls fits a 16:9 and a 4:3 window") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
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

        auto* list = screen->GetListBox(screen->list_id());
        REQUIRE(list);
        CHECK(list->NumItems() == rival.num_girls());
        // the first girl is selected: her picture and her sheet show
        CHECK(screen->sheet_girl() == rival.m_Girls.get_girl(0));
        cUIWidget* picture = screen->GetWidget(screen->image_id());
        REQUIRE(picture);
        CHECK_FALSE(picture->IsHidden());

        // the list, the picture, the sheet, the Back button and (stage 5c) the text of the deal, the To, Buy, Offer and
        // Gang buttons sit side by side, inside the window
        ui.draw();
        std::vector<SDL_Rect> parts{screen->sheet().Area()};
        if (cUIWidget* deal = screen->GetWidget(screen->deal_id())) {
            parts.push_back(SDL_Rect{deal->GetXPos(), deal->GetYPos(), deal->GetWidth(), deal->GetHeight()});
        }
        for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
            cUIWidget* w = screen->GetWidget(i);
            if (!w || w->IsHidden()) continue;
            if (!dynamic_cast<cButton*>(w) && !dynamic_cast<cListBox*>(w) && !dynamic_cast<cImageItem*>(w)) continue;
            parts.push_back(SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()});
        }
        CHECK(parts.size() == 9);
        for (std::size_t a = 0; a < parts.size(); ++a) {
            const SDL_Rect& r = parts[a];
            INFO("part " << a);
            CHECK(r.w > 0);
            CHECK(r.x >= 0);
            CHECK(r.y >= 0);
            CHECK(r.x + r.w <= size.first);
            CHECK(r.y + r.h <= size.second);
            for (std::size_t b = a + 1; b < parts.size(); ++b) CHECK_FALSE(overlap(r, parts[b]));
        }
        ui.save(size.first == 1920 ? "rival_girls_1080p" : "rival_girls_4_3", false);
    }
}

TEST_CASE("rival girls: the player buys a slave from the screen, and sees why not") {
    sDetailsUi ui;
    if (!ui.ok) return;
    cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
    rival.m_Character = diplomacy::ECharacter::CAUTIOUS;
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
    cUIWidget* buy = screen->GetWidget(screen->buy_id());
    cUIWidget* offer = screen->GetWidget(screen->offer_id());
    cUIWidget* deal = screen->GetWidget(screen->deal_id());
    REQUIRE(buy);
    REQUIRE(offer);
    REQUIRE(deal);

    // a free girl: no price, an offer
    screen->selection_change(free_girl);
    CHECK(buy->IsDisabled());
    CHECK_FALSE(offer->IsDisabled());

    // a gang for her: the question says how many guards stand before her and what taking her costs
    cUIWidget* gang_button = screen->GetWidget(screen->gang_id());
    REQUIRE(gang_button);
    CHECK(gang_button->IsDisabled());                       // no gang to send
    auto men = std::make_unique<sGang>("Night Owls");
    men->m_Num = 12;
    g_Game->gang_manager().AddGang(std::move(men));
    screen->selection_change(free_girl);
    CHECK_FALSE(gang_button->IsDisabled());
    ui.draw();
    ui.click(gang_button->GetXPos() + gang_button->GetWidth() / 2, gang_button->GetYPos() + gang_button->GetHeight() / 2);
    CHECK(ui.top() == "ModalWindow");
    ui.save("rival_girls_gang_question", false);
    ui.press(SDLK_UP);                                      // the last answer: "Cancel"
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();                       // the answered question closes
    CHECK(ui.top() == "Rival Girls");
    sGang& owls = *g_Game->gang_manager().GetPlayerGangs().front();
    CHECK(owls.m_MissionID != MISS_CAPTURE_RIVAL_GIRL);
    // the girl he looked at stays selected, so the next question is about her again
    CHECK(screen->sheet_girl() == rival.m_Girls.get_girl(free_girl));
    ui.click(gang_button->GetXPos() + gang_button->GetWidth() / 2, gang_button->GetYPos() + gang_button->GetHeight() / 2);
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
    ui.click(gang_button->GetXPos() + gang_button->GetWidth() / 2, gang_button->GetYPos() + gang_button->GetHeight() / 2);
    REQUIRE(ui.top() == "ModalWindow");
    ui.save("rival_girls_gang_question_bought_back", false);
    ui.press(SDLK_DOWN);                                    // the first answer: the gang
    ui.press(SDLK_RETURN);
    CHECK(owls.m_MissionID == MISS_CAPTURE_RIVAL_GIRL);
    CHECK(owls.m_TargetGirl == rival.m_Girls.get_girl(free_girl)->GetID());
    while (ui.top() != "Rival Girls") window_manager().Pop();
    CHECK(screen->sheet_girl() == rival.m_Girls.get_girl(free_girl));
    g_Game->gang_manager().SetMission(owls, MISS_GUARDING);

    // a slave: the price, and Buy
    screen->selection_change(slave);
    sGirl* girl = rival.m_Girls.get_girl(slave);
    const std::uint64_t id = girl->GetID();
    const int price = poaching::sale_price(rival, *girl);
    REQUIRE(price > 0);
    g_Game->gold().misc_credit((double)price);
    screen->selection_change(slave);
    CHECK_FALSE(buy->IsDisabled());
    CHECK(offer->IsDisabled());
    // the text says how the price comes about and what the purchase costs him with the rival
    CHECK(screen->deal_text().find(rival.m_Name + " asks " + std::to_string(price) + " gold for her: the market price of ") == 0);
    CHECK(screen->deal_text().find("Its attitude falls by ") != std::string::npos);
    ui.save("rival_girls_price", false);
    ui.click(buy->GetXPos() + buy->GetWidth() / 2, buy->GetYPos() + buy->GetHeight() / 2);
    CHECK(rival.m_Girls.find_by_id(id) == nullptr);
    CHECK(ui.brothel->girls().find_by_id(id) != nullptr);

    // it sells him no second girl for 26 weeks: the screen says so, and what she would cost
    int next = -1;
    for (int i = 0; i < (int)rival.m_Girls.num(); ++i) {
        if (rival.m_Girls.get_girl(i)->is_slave()) { next = i; break; }
    }
    REQUIRE(next >= 0);
    g_Game->gold().misc_credit(100000.0);
    screen->selection_change(next);
    CHECK(buy->IsDisabled());
    const int asks = poaching::asking_price(rival, *rival.m_Girls.get_girl(next));
    CHECK(asks > 0);
    CHECK(screen->deal_text() == rival.m_Name + " sells you one girl in 26 weeks: the next one in 26 weeks. It would ask " +
                              std::to_string(asks) + " gold for her today.");
    ui.save("rival_girls_pause", false);

    // a hostile rival sells nothing, and the screen says so
    rival.m_Attitude.change(-60, "test");
    screen->selection_change(next);
    CHECK(buy->IsDisabled());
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
    cUIWidget* court = screen->GetWidget(screen->offer_id());
    REQUIRE(court);
    auto click_court = [&]() {
        ui.draw();
        ui.click(court->GetXPos() + court->GetWidth() / 2, court->GetYPos() + court->GetHeight() / 2);
    };

    // a slave is bought, not courted
    screen->selection_change(0);
    CHECK(court->IsDisabled());

    // a free girl: the screen says what she asks, before he decides
    screen->selection_change(1);
    sGirl* girl = rival.m_Girls.get_girl(1);
    const std::string name = girl->FullName();
    const int asks = g_Game->rivals().court_asks(rival, *girl);
    REQUIRE(asks > 0);
    CHECK_FALSE(court->IsDisabled());
    CHECK(screen->deal_text().find("She leaves " + rival.m_BrothelName + " for " + std::to_string(asks) + " gold, given in 3 weekly gifts") == 0);
    ui.save("rival_girls_court_text", false);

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
    CHECK(screen->sheet_girl() == girl);

    // "Court her": the courtship begins, and no gold is given yet
    click_court();
    REQUIRE(ui.top() == "ModalWindow");
    ui.press(SDLK_DOWN);                                    // the first answer: "Court her: ..."
    ui.press(SDLK_RETURN);
    CHECK(rival.m_CourtGirl == girl->GetID());
    CHECK(rival.m_CourtAsks == asks);
    CHECK((long)g_Game->gold().ival() == gold_before);
    while (ui.top() != "Rival Girls") window_manager().Pop();
    CHECK(screen->sheet_girl() == girl);
    CHECK(screen->deal_text().find("You court her: 0 of " + std::to_string(asks) + " gold given. She comes to you in 3 weeks") == 0);
    ui.save("rival_girls_courted", false);

    // one girl of a house at a time: the other free girl cannot be courted, and the screen says why
    screen->selection_change(2);
    CHECK(court->IsDisabled());
    CHECK(screen->deal_text().find("You court " + name + " of this house now: one girl at a time.") != std::string::npos);

    // the girl he courts: the button gives her up, which costs nothing before the first gift
    screen->selection_change(1);
    CHECK_FALSE(court->IsDisabled());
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
    screen->selection_change(2);
    CHECK_FALSE(court->IsDisabled());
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

    cGirlSheetView& sheet = ui.sheet();
    ui.draw();
    SDL_Rect stats = sheet.TabRect(SHEET_STATS);
    ui.click(stats.x + stats.w / 2, stats.y + stats.h / 2);
    REQUIRE(sheet.Page() == SHEET_STATS);
    CHECK(ui.row("Patron").value == "Edmund Crane");
    CHECK(ui.row("Mood").value == "satisfied (68)");
    CHECK(ui.row("Mood").tone == ESheetTone::GOOD);
    CHECK(ui.row("Pays").value == "640 gold a week");
    // scroll down to it, for the picture
    ui.draw();
    const SDL_Rect content = sheet.ContentRect();
    for (int i = 0; i < 40 && sheet.Scroll() < sheet.MaxScroll(); ++i) ui.wheel(content.x + 20, content.y + 40, true);
    ui.save("details_patron");
}

TEST_CASE("girl details: the treatment button sends her to the clinic and takes her out again") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1024, 768}}) {
        sDetailsUi ui(size.first, size.second);
        if (!ui.ok) return;
        INFO(size.first);
        const int id = ui.screen->get_id_optional("TreatmentButton");
        REQUIRE(id >= 0);
        cUIWidget* button = ui.screen->GetWidget(id);
        const auto press_button = [&]() {
            ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
        };
        // it covers nothing else
        const SDL_Rect own{button->GetXPos(), button->GetYPos(), button->GetWidth(), button->GetHeight()};
        int covered = 0;
        for (auto& control : ui.controls()) covered += overlap(own, control.second);
        CHECK(covered == 1);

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
        const int id = ui.screen->get_id_optional("ArenaButton");
        REQUIRE(id >= 0);
        cUIWidget* button = ui.screen->GetWidget(id);
        CHECK(button->IsHidden());                      // she is in a brothel
        CHECK(ui.find("Strength").first == -1);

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
        CHECK_FALSE(button->IsHidden());
        const SDL_Rect own{button->GetXPos(), button->GetYPos(), button->GetWidth(), button->GetHeight()};
        int covered = 0;
        for (auto& control : ui.controls()) covered += overlap(own, control.second);
        CHECK(covered == 1);
        CHECK(ui.row("Style").value == "Ironclad");
        CHECK(ui.row("Strength").value == "42");        // 70 x 71 %, and a net is bad for plates
        CHECK(ui.row("Experience").value == "42");
        CHECK(ui.row("Opponent").value == "Kara Vale, 45");
        CHECK(ui.row("Opponent").tone == ESheetTone::WARNING);
        CHECK(ui.row("Chance").value == "45 %");
        ui.save(size.first == 1920 ? "arena_sheet_1080p" : "arena_sheet_4_3");

        const auto choose = [&](int first, int second) {
            ui.click(own.x + own.w / 2, own.y + own.h / 2);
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
        const auto& text = ui.page(SHEET_OVERVIEW).sections.at(ui.find("Style").first).text;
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
            cButton* button = nullptr;
            for (int i = 0; i < (int)ui.screen->NumWidgets(); ++i) {
                auto* made = dynamic_cast<cButton*>(ui.screen->GetWidget(i));
                if (made && made->GetLabel() == "Interact") button = made;
            }
            REQUIRE(button);
            ui.click(button->GetXPos() + button->GetWidth() / 2, button->GetYPos() + button->GetHeight() / 2);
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
        const auto& chips = ui.page(SHEET_OVERVIEW).sections.front().chips;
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
