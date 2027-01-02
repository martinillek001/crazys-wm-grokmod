/*
 * Tests for the office: what needs attention (in order, with buttons that open where it is fixed), the buildings, the
 * money of last week, the cards, the keys and the buttons the screen places itself. Drawing uses SDL's "dummy" video
 * driver, so it needs neither a display nor a graphics card. If the video cannot be initialized, the tests do nothing.
 * If the environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <cstdlib>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "IGame.h"
#include "cRng.h"
#include "Audience.h"
#include "Factions.h"
#include "Feasts.h"
#include "TownEvents.h"
#include "Establishment.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "Districts.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenBrothelManagement.h"
#include "screens/cScreenPlayerOffice.h"
#include "screens/cOfficeView.h"
#include "screens/cHud.h"
#include "widgets/cButton.h"
#include "screens/cScreenGameConfig.h"
#include "screens/cScreenGameMenu.h"
#include "screens/cScreenInfoTraits.h"
#include "screens/cScreenBuildingSetup.h"
#include "screens/BuildingScreenManagement.h"
#include "buildings/src/school/cSchool.h"
#include "Family.h"
#include "Audience.h"
#include "Feasts.h"
#include "Household.h"
#include "Residence.h"
#include "widgets/cCheckBox.h"
#include "widgets/IListBox.h"
#include "widgets/cDialog.h"
#include "scripting/src/cLuaScript.h"
#include "scripting/sLuaParameter.h"
#include <fstream>

extern std::unique_ptr<IGame> g_Game;
extern cRng g_Dice;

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

    /// A game with a brothel (a hurt girl, an unhappy one, filth, free rooms, money lost), a house, a gang and a
    /// prisoner, and the office on top.
    struct sOfficeUi {
        explicit sOfficeUi(int width = 1920, int height = 1080, bool problems = true) : width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
            house = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house->m_NumRooms = 20;
            house->set_name("Your House");
            if (problems) add_problems();

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Girl Details", "Girl Management", "Building Management", "Brothel Management",
                                     "Gangs", "Dungeon", "Town", "Slave Market", "Turn Summary",
                                     "UserSettings", "Game Menu", "Item Management"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenPlayerOffice>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sOfficeUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        void add_problems() {
            ivy = make_girl("Ivy", "Thorne");
            ivy->set_stat(STAT_HEALTH, 22);
            brothel->add_girl(ivy);
            mela = make_girl("Mela", "Ross");
            mela->set_stat(STAT_HAPPINESS, 20);
            brothel->add_girl(mela);
            brothel->add_girl(make_girl("Lyra", "Vale"));
            brothel->m_Filthiness = 64;
            brothel->m_SecurityLevel = 50;
            brothel->m_Finance.brothel_work(4200);
            brothel->m_Finance.building_upkeep(5000);
            house->m_Finance.brothel_work(900);

            auto gang = std::make_unique<sGang>("The Red Fist");
            gang->m_Num = 12;
            gang->m_MissionID = MISS_GUARDING;
            g_Game->gang_manager().AddGang(std::move(gang));

            auto prisoner = make_girl("Sable", "Night");
            g_Game->dungeon().AddGirl(prisoner, DUNGEON_GIRLWHIM);
        }

        cOfficeView& view() { return screen->view(); }
        const std::vector<sOfficeAlert>& alerts() { return view().Content().alerts; }
        int alert(const std::string& title) {
            for (std::size_t i = 0; i < alerts().size(); ++i) {
                if (alerts()[i].title == title) return (int)i;
            }
            return -1;
        }
        std::string top() { return window_manager().GetWindow()->name(); }
        void back_to_office() {
            window_manager().PopToWindow("Player's Office");
            window_manager().UpdateCurrent();
        }
        cUIWidget* widget(int id) { return screen->GetWidget(id); }

        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(int x, int y) {
            move(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void click(const SDL_Rect& r) { REQUIRE(r.w > 0); click(r.x + r.w / 2, r.y + r.h / 2); }
        void click(cUIWidget* w) { REQUIRE(w); click(SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()}); }
        void press(SDL_Keycode key, Uint16 mod = SDL_KMOD_NONE) {
            sKeyPress sym{SDL_GetScancodeFromKey(key, nullptr), key, mod};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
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
        cBuilding* brothel = nullptr;
        cBuilding* house = nullptr;
        std::shared_ptr<sGirl> ivy;
        std::shared_ptr<sGirl> mela;
        cScreenPlayerOffice* screen = nullptr;
    };

    bool inside(const SDL_Rect& inner, const SDL_Rect& outer) {
        return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
               inner.y + inner.h <= outer.y + outer.h;
    }

    bool overlaps(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }

    SDL_Rect rect_of(cUIWidget* w) { return SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()}; }
}

TEST_CASE("the office shows what needs attention first") {
    sOfficeUi ui;
    if (!ui.ok) return;
    const auto& alerts = ui.alerts();

    // dangers first, then warnings, then chances
    int hurt = ui.alert("Ivy Thorne is badly hurt");
    int filthy = ui.alert("The Golden Rose is filthy");
    int unhappy = ui.alert("Mela Ross is unhappy");
    int losing = ui.alert("The Golden Rose lost 800 last week");
    int rooms = ui.alert("17 free rooms in The Golden Rose");
    REQUIRE(hurt == 0);
    REQUIRE(filthy > 0);
    REQUIRE(unhappy > 0);
    REQUIRE(losing > 0);
    REQUIRE(rooms > 0);
    CHECK(alerts[hurt].tone == EOfficeTone::DANGER);
    CHECK(alerts[hurt].detail.find("Health 22") == 0);
    CHECK(alerts[filthy].tone == EOfficeTone::WARNING);
    CHECK(alerts[filthy].detail.find("Filth 64") == 0);
    CHECK(alerts[rooms].tone == EOfficeTone::INFO);
    CHECK(losing < rooms);
    CHECK(unhappy < rooms);
    for (std::size_t i = 1; i < alerts.size(); ++i) CHECK(alerts[i - 1].tone >= alerts[i].tone);
    // nothing that is fine
    CHECK(ui.alert("Lyra Vale is unhappy") < 0);
    CHECK(ui.alert("The Golden Rose has low security") < 0);

    // the buildings with their numbers, the money of last week
    const auto& content = ui.view().Content();
    REQUIRE(content.buildings.size() == 2);
    CHECK(content.buildings[0].name == "The Golden Rose");
    CHECK(content.buildings[0].active);
    CHECK(content.buildings[0].girls == 3);
    CHECK(content.buildings[0].dirty);
    CHECK(content.buildings[0].profit == -800);
    CHECK_FALSE(content.buildings[1].active);
    CHECK(content.finance.income == 5100);
    CHECK(content.finance.expenses == 5000);
    CHECK(content.finance.profit == 100);
    REQUIRE(content.finance.income_by.size() == 2);
    CHECK(content.finance.income_by[0].label == "The Golden Rose");

    // the cards
    REQUIRE(content.cards.size() == 6);
    CHECK(content.cards[0].kicker == "Objective");
    CHECK(content.cards[1].kicker == "Gangs");
    CHECK(content.cards[1].title == "1 gang");
    REQUIRE(content.cards[1].lines.size() == 1);
    CHECK(content.cards[1].lines[0].label == "The Red Fist");
    CHECK(content.cards[2].kicker == "Dungeon");
    CHECK(content.cards[2].title == "1 prisoner");
    CHECK(content.cards[3].kicker == "You");
    // stage 3b: the town, with the factions, the suspicion and the raids
    CHECK(content.cards[4].kicker == "Town");
    CHECK(content.cards[4].title == "All neutral");
    REQUIRE(content.cards[4].lines.size() == 6);
    CHECK(content.cards[4].lines[0].label == "Guard");
    CHECK(content.cards[4].lines[0].value == "Neutral 0");
    CHECK(content.cards[4].lines[0].tooltip.find("The guard is neutral to you") == 0);
    CHECK(content.cards[4].lines[4].label == "Suspicion");
    CHECK(content.cards[4].lines[5].label == "Raids");
    // stage 5d: the rule of the town, a line for each district
    CHECK(content.cards[5].kicker == "Rule of the town");
    CHECK(content.cards[5].title == "0 of 5 districts");
    REQUIRE(content.cards[5].lines.size() == 5);
    CHECK(content.cards[5].lines[4].label == "Harbour");
    CHECK(content.cards[5].lines[0].label == "Rose Street");
    CHECK(content.cards[5].lines[0].value == "need " + std::to_string(districts::majority(districts::EDistrict::ROSE_STREET)));
    CHECK(content.cards[5].lines[0].tooltip.find("Rose Street: you hold 0 of") == 0);
    ui.save("office_1080p");
}

TEST_CASE("each line of the office opens where it is fixed") {
    sOfficeUi ui;
    if (!ui.ok) return;
    window_manager().SetActiveBuilding(ui.house);
    ui.screen->refresh();

    // the hurt girl: her details, in her building
    int hurt = ui.alert("Ivy Thorne is badly hurt");
    REQUIRE(hurt >= 0);
    REQUIRE(ui.alerts()[hurt].actions.size() == 2);
    CHECK(ui.alerts()[hurt].actions[0].label == "Open");
    ui.click(ui.view().ActionRect(hurt, 0));
    CHECK(ui.top() == "Girl Details");
    CHECK(window_manager().GetActiveGirl() == ui.ivy);
    CHECK(window_manager().GetActiveBuilding() == ui.brothel);
    ui.back_to_office();

    // or the girls of her building
    ui.click(ui.view().ActionRect(ui.alert("Ivy Thorne is badly hurt"), 1));
    CHECK(ui.top() == "Girl Management");
    ui.back_to_office();

    // a filthy building: its girls, to give one a cleaning job
    window_manager().SetActiveBuilding(ui.house);
    ui.screen->refresh();
    int filthy = ui.alert("The Golden Rose is filthy");
    REQUIRE(filthy >= 0);
    ui.click(ui.view().ActionRect(filthy, 0));
    CHECK(ui.top() == "Girl Management");
    CHECK(window_manager().GetActiveBuilding() == ui.brothel);
    ui.back_to_office();

    // money lost: the building
    ui.click(ui.view().ActionRect(ui.alert("The Golden Rose lost 800 last week"), 0));
    CHECK(ui.top() == "Building Management");
    ui.back_to_office();

    // free rooms: the slave market, over the town
    ui.click(ui.view().ActionRect(ui.alert("17 free rooms in The Golden Rose"), 0));
    CHECK(ui.top() == "Slave Market");
    window_manager().Pop();
    CHECK(ui.top() == "Town");
    ui.back_to_office();

    // a building row opens the building, and makes it the active one
    ui.click(ui.view().BuildingRect(1));
    CHECK(ui.top() == "Building Management");
    CHECK(window_manager().GetActiveBuilding() == ui.house);
    ui.back_to_office();

    // the buttons of the cards
    ui.click(ui.view().CardActionRect(1, 0));
    CHECK(ui.top() == "Gangs");
    ui.back_to_office();

    // the key chips do what their F key does
    ui.click(ui.view().KeyRect(2));
    CHECK(ui.top() == "Dungeon");
    ui.back_to_office();
    CHECK(ui.top() == "Player's Office");
}

TEST_CASE("from the office to a building and back") {
    sOfficeUi ui;
    if (!ui.ok) return;
    // the real building screens instead of the empty ones
    ui.brothel->set_background_image("Brothel0.jpg");
    ui.house->set_background_image("Brothel1.jpg");
    auto dispatch = std::make_shared<CBuildingScreenDispatch>();
    dispatch->set_name("Building Management");
    window_manager().add_window(dispatch);
    for (auto page : {std::pair<const char*, BuildingType>{"Brothel Management", BuildingType::BROTHEL},
                      std::pair<const char*, BuildingType>{"Player House", BuildingType::HOUSE}}) {
        auto screen = std::make_shared<IBuildingScreen>(page.second);
        screen->set_name(page.first);
        screen->SetHasHud(true);
        window_manager().add_window(screen);
    }
    auto only_the_office_left = [&]() {
        // nothing under the office: "Your Office" did not open a second one
        window_manager().Pop();
        return window_manager().GetWindow() == nullptr;
    };

    // a row of the table opens the building's own screen, over the office
    ui.click(ui.view().BuildingRect(0));
    CHECK(ui.top() == "Brothel Management");
    ui.save("building_brothel");
    {
        // the longest summary: a townhouse with gowns, its own goods and the food of its girls
        ui.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
        ui.brothel->m_FoodCost = 120;
        ui.brothel->m_CraftWorth = 300;
        ui.brothel->m_CraftKept = 2;
        ui.brothel->m_FoodEaten = 800;
        window_manager().GetWindow()->init(true);
        ui.save("building_brothel_long");
    }
    // Escape is its "Your Office": the office that is already open
    ui.press(SDLK_ESCAPE);
    REQUIRE(ui.top() == "Player's Office");
    CHECK(only_the_office_left());

    window_manager().push("Player's Office");
    ui.click(ui.view().BuildingRect(1));
    CHECK(ui.top() == "Player House");
    CHECK(window_manager().GetActiveBuilding() == ui.house);
    ui.press(SDLK_ESCAPE);
    REQUIRE(ui.top() == "Player's Office");
    CHECK(only_the_office_left());

    // B, as before, now over the office too
    window_manager().push("Player's Office");
    window_manager().SetActiveBuilding(ui.brothel);
    ui.press(SDLK_B);
    CHECK(ui.top() == "Brothel Management");
    ui.press(SDLK_ESCAPE);
    REQUIRE(ui.top() == "Player's Office");
    CHECK(only_the_office_left());
}

TEST_CASE("the arrow keys pick a line of the office and Enter does its first action") {
    sOfficeUi ui;
    if (!ui.ok) return;
    cOfficeView& view = ui.view();
    REQUIRE(ui.alerts().size() >= 3);
    CHECK(view.Current() == 0);

    ui.press(SDLK_UP);
    CHECK(view.Current() == 0);
    ui.press(SDLK_DOWN);
    ui.press(SDLK_DOWN);
    CHECK(view.Current() == 2);
    const std::string picked = ui.alerts()[2].title;

    // the line stays picked when the office reads the game again
    ui.screen->refresh();
    CHECK(ui.alerts()[view.Current()].title == picked);

    // Enter on the hurt girl opens her
    ui.press(SDLK_UP);
    ui.press(SDLK_UP);
    CHECK(view.Current() == 0);
    ui.press(SDLK_RETURN);
    CHECK(ui.top() == "Girl Details");
    CHECK(window_manager().GetActiveGirl() == ui.ivy);
    ui.back_to_office();

    // the office's letters still work
    ui.press(SDLK_G);
    CHECK(ui.top() == "Gangs");
    ui.back_to_office();
    ui.press(SDLK_D);
    CHECK(ui.top() == "Dungeon");
    ui.back_to_office();
    ui.press(SDLK_M);
    CHECK(ui.top() == "Turn Summary");
    ui.back_to_office();
    ui.press(SDLK_T);
    CHECK(ui.top() == "Town");
    ui.back_to_office();
}

TEST_CASE("buying interactions in the office") {
    sOfficeUi ui;
    if (!ui.ok) return;
    if (g_Game->allow_cheats()) return;
    cUIWidget* one = ui.widget(ui.screen->buy_button());
    cUIWidget* ten = ui.widget(ui.screen->buy10_button());
    REQUIRE(one);
    REQUIRE(ten);

    // both sit at the bottom of the "You" card
    const auto& cards = ui.view().Cards();
    int you = -1;
    for (int c = 0; c < (int)cards.size(); ++c) {
        if (cards[c]->kicker == "You") you = c;
    }
    REQUIRE(you >= 0);
    CHECK(inside(rect_of(one), ui.view().CardRect(you)));
    CHECK(inside(rect_of(ten), ui.view().CardRect(you)));
    CHECK_FALSE(overlaps(rect_of(one), rect_of(ten)));

    g_Game->gold().misc_credit(20000 - g_Game->gold().ival());
    ui.screen->refresh();
    const int talks = g_Game->GetTalkCount();
    CHECK_FALSE(one->IsDisabled());
    ui.click(one);
    CHECK(g_Game->GetTalkCount() == talks + 1);
    CHECK(g_Game->gold().ival() == 19000);
    CHECK(cards[you]->title == std::to_string(talks + 1) + " interactions left");

    ui.click(ten);
    CHECK(g_Game->GetTalkCount() == talks + 11);
    CHECK(g_Game->gold().ival() == 9000);
    // not enough gold for 10 more
    CHECK(ten->IsDisabled());
    CHECK_FALSE(one->IsDisabled());
}

TEST_CASE("the office fits the screen below the HUD") {
    for (auto size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{1366, 768}}) {
        CAPTURE(size.first);
        sOfficeUi ui(size.first, size.second);
        if (!ui.ok) return;
        cOfficeView& view = ui.view();
        const int bar = window_manager().GetTheme().hud_height();
        const SDL_Rect screen{0, bar, size.first, size.second - bar};
        CHECK(view.Area().y == bar);
        CHECK(inside(view.AttentionRect(), screen));
        CHECK(inside(view.BuildingsRect(), screen));
        CHECK_FALSE(overlaps(view.AttentionRect(), view.BuildingsRect()));
        for (int c = 0; c < (int)view.Cards().size(); ++c) {
            CAPTURE(c);
            CHECK(inside(view.CardRect(c), screen));
            CHECK_FALSE(overlaps(view.CardRect(c), view.AttentionRect()));
            CHECK_FALSE(overlaps(view.CardRect(c), view.BuildingsRect()));
        }

        // Week Summary, Game Rules and Menu in the title row, next to each other
        cUIWidget* summary = ui.widget(ui.screen->summary_button());
        cUIWidget* rules = ui.widget(ui.screen->rules_button());
        cUIWidget* menu = ui.widget(ui.screen->menu_button());
        REQUIRE(summary);
        CHECK(summary->GetYPos() >= bar);
        CHECK(summary->GetYPos() < view.AttentionRect().y);
        CHECK(summary->GetXPos() + summary->GetWidth() <= rules->GetXPos());
        CHECK(rules->GetXPos() + rules->GetWidth() <= menu->GetXPos());
        CHECK(menu->GetXPos() + menu->GetWidth() <= size.first);
        for (int k = 0; k < (int)view.Content().keys.size(); ++k) {
            SDL_Rect key = view.KeyRect(k);
            if (key.w > 0) CHECK_FALSE(overlaps(key, rect_of(summary)));
        }

        if (size.first == 1920) {
            // stage 3b: five cards still leave room for "Last week" as a panel, a little narrower; stage 5d: six
            CHECK(view.FinanceAsPanel());
            CHECK(view.Cards().size() == 6);
            CHECK(view.FinanceRect().w >= kit_px(520));
            for (int c = 0; c < (int)view.Cards().size(); ++c) CHECK(view.CardRect(c).w >= kit_px(200));
            CHECK(inside(view.FinanceRect(), screen));
            ui.save("office_1080p_layout");
        } else {
            ui.save("office_768p");
            // too narrow for the panel: "Last week" is the first card, in the first week the guide
            CHECK_FALSE(view.FinanceAsPanel());
            REQUIRE(view.Cards().size() == 7);
            CHECK(view.Cards()[0]->kicker == "Getting started");
            CHECK(view.Content().finance_card.lines.size() == 5);
        }
    }
}

TEST_CASE("the first week: a guide instead of last week's money") {
    sOfficeUi ui(1920, 1080, false);
    if (!ui.ok) return;
    cOfficeView& view = ui.view();
    auto steps = [&]() -> const std::vector<sOfficeGuideStep>& { return view.Content().guide; };
    auto refresh = [&]() { ui.screen->init(true); };
    REQUIRE(steps().size() == 5);
    for (const auto& step : steps()) CHECK_FALSE(step.done);
    CHECK(steps()[0].title == "Get your first girls");
    CHECK(steps()[4].title == "Play the week");
    // the guide is in the panel of last week, its steps one under the other
    REQUIRE(view.FinanceAsPanel());
    for (int i = 0; i < 5; ++i) {
        CAPTURE(i);
        CHECK(inside(view.GuideStepRect(i), view.FinanceRect()));
        CHECK(inside(view.GuideActionRect(i, 0), view.GuideStepRect(i)));
        if (i > 0) CHECK_FALSE(overlaps(view.GuideStepRect(i), view.GuideStepRect(i - 1)));
    }
    ui.save("office_guide_start");

    SUBCASE("the buttons go where the step is done") {
        ui.click(view.GuideActionRect(0, 0));
        CHECK(ui.top() == "Slave Market");
        ui.back_to_office();
        ui.click(view.GuideActionRect(2, 0));
        CHECK(ui.top() == "Gangs");
    }
    SUBCASE("a step's row explains it") {
        const SDL_Rect r = view.GuideStepRect(2);
        const void* key = nullptr;
        sTooltipContent content;
        REQUIRE(ui.screen->GetCustomTooltip(r.x + kit_px(60), r.y + r.h / 2, key, content));
        CHECK(content.title == "Hire a gang");
        CHECK(content.body.find("Gangs guard your buildings") == 0);
    }
    SUBCASE("the steps tick themselves") {
        auto girl = make_girl("Lyra", "Vale");
        ui.brothel->add_girl(girl);
        refresh();
        CHECK(steps()[0].done);
        CHECK_FALSE(steps()[1].done);
        girl->m_DayJob = JOB_CLEANING;
        auto gang = std::make_unique<sGang>("The Red Fist");
        gang->m_Num = 12;
        gang->m_MissionID = MISS_GUARDING;
        sGang* hired = gang.get();
        g_Game->gang_manager().AddGang(std::move(gang));
        refresh();
        CHECK(steps()[1].done);
        CHECK(steps()[2].done);
        CHECK_FALSE(steps()[3].done);
        // a done step has no buttons any more
        CHECK(view.GuideActionRect(0, 0).w == 0);
        hired->m_MissionID = MISS_EXTORTION;
        refresh();
        CHECK(steps()[3].done);
        CHECK_FALSE(steps()[4].done);
        ui.save("office_guide_progress");
    }
}

TEST_CASE("an office with nothing to fix") {
    sOfficeUi ui(1920, 1080, false);
    if (!ui.ok) return;
    // a new game: only the chances
    for (const auto& alert : ui.alerts()) CHECK(alert.tone == EOfficeTone::INFO);
    CHECK(ui.alert("20 free rooms in The Golden Rose") >= 0);
    const auto& cards = ui.view().Content().cards;
    REQUIRE(cards.size() == 6);
    CHECK(cards[1].title == "No gangs");
    CHECK(cards[2].title == "Empty");

    // the tooltips of the drawn parts
    const void* key = nullptr;
    sTooltipContent content;
    SDL_Rect chip = ui.view().KeyRect(0);
    REQUIRE(chip.w > 0);
    CHECK(ui.screen->GetCustomTooltip(chip.x + chip.w / 2, chip.y + chip.h / 2, key, content));
    CHECK(content.title == "Girls");
    CHECK(content.shortcut == "F1");
    SDL_Rect action = ui.view().ActionRect(0, 0);
    REQUIRE(action.w > 0);
    CHECK(ui.screen->GetCustomTooltip(action.x + action.w / 2, action.y + action.h / 2, key, content));
    CHECK(content.shortcut == "Enter");
    ui.save("office_new_game");
}

TEST_CASE("the screens that the redesign came to last: game rules, building setup") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    std::vector<std::pair<std::string, std::shared_ptr<cInterfaceWindow>>> screens{
        {"game_menu", std::make_shared<cScreenGameMenu>()},
        {"game_rules", std::make_shared<cScreenGameConfig>(true)},
        {"traits", std::make_shared<cScreenInfoTraits>()},
        {"building_setup", std::make_shared<cScreenBuildingSetup>()},
    };
    for (auto& s : screens) {
        auto name = s.second->name();
        window_manager().add_window(s.second);
        name = s.second->name();
        window_manager().PopAll();
        window_manager().push("Player's Office");
        window_manager().push(name);
        window_manager().UpdateCurrent();
        // the window fits on the screen
        auto* xml = dynamic_cast<cInterfaceWindowXML*>(s.second.get());
        REQUIRE(xml);
        CHECK(xml->GetXPos() >= 0);
        CHECK(xml->GetYPos() >= 0);
        CHECK(xml->GetXPos() + xml->GetWidth() <= size.first);
        CHECK(xml->GetYPos() + xml->GetHeight() <= size.second);
        ui.save("other_" + s.first + "_" + std::to_string(size.first));
    }
  }
}

TEST_CASE("game rules: nothing of the film studio is left, and every group has a name") {
    sOfficeUi ui(1920, 1080);
    if (!ui.ok) return;
    const cGameSettings settings;
    for (const auto* rule : settings.list_all_settings()) {
        CAPTURE(rule->tag);
        for (const std::string& text : {std::string(rule->name), std::string(rule->description)}) {
            CHECK(text.find("tudio") == std::string::npos);
            CHECK(text.find("ovie") == std::string::npos);
        }
        // the heading of each group is a word for the player, not the first part of the key
        const std::string tag = rule->tag;
        CHECK_FALSE(cScreenGameConfig::heading_of(tag.substr(0, tag.find('.'))).first.empty());
    }
    auto rules = std::make_shared<cScreenGameConfig>(false);
    window_manager().add_window(rules);
    window_manager().push(rules->name());
    window_manager().UpdateCurrent();
    ui.save("other_game_rules_new_game");
}

TEST_CASE("the building setup of a clinic offers the doctor of the town, and only there") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    g_Game->gold().misc_credit(50000);
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Quiet Ward", BuildingType::CLINIC});
    auto& farm = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Long Field", BuildingType::FARM});
    auto setup = std::make_shared<cScreenBuildingSetup>();
    window_manager().add_window(setup);
    for (cBuilding* building : {&clinic, &farm}) {
        window_manager().SetActiveBuilding(building);
        window_manager().PopAll();
        window_manager().push("Player's Office");
        window_manager().push(setup->name());
        window_manager().UpdateCurrent();
        auto* doctor = setup->GetWidget(setup->get_id("TownDoctorToggle"));
        auto* sale = setup->GetWidget(setup->get_id("AutoSellToggle"));
        REQUIRE(doctor);
        REQUIRE(sale);
        CHECK(doctor->IsHidden() == (building != &clinic));
        CHECK(sale->IsHidden() == (building != &farm));
        ui.save(std::string("building_setup_") + (building == &clinic ? "clinic_" : "farm_") + std::to_string(size.first));
    }
  }
}

TEST_CASE("the building setup says where the outfits and the beasts come from") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    g_Game->gold().misc_credit(50000);
    auto& theatre = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Gilded Curtain", BuildingType::THEATRE});
    auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Red Sand", BuildingType::ARENA});
    auto& townhouse = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Silver Swan", BuildingType::BROTHEL});
    townhouse.set_brothel_class(establishment::EClass::TOWNHOUSE);
    auto& dive = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Hole", BuildingType::BROTHEL});
    auto setup = std::make_shared<cScreenBuildingSetup>();
    window_manager().add_window(setup);
    townhouse.set_name("Townhouse");
    dive.set_name("Dive");
    for (cBuilding* building : {&theatre, &arena, &townhouse, &dive}) {
        CAPTURE(building->name());
        window_manager().SetActiveBuilding(building);
        window_manager().PopAll();
        window_manager().push("Player's Office");
        window_manager().push(setup->name());
        window_manager().UpdateCurrent();
        struct sToggle { const char* Name; const cBuilding* On; };
        for (auto toggle : {sToggle{"CostumesToggle", &theatre}, {"ArmorToggle", &arena}, {"BeastsToggle", &arena},
                            {"GownsToggle", &townhouse}}) {
            CAPTURE(toggle.Name);
            auto* box = setup->GetWidget(setup->get_id(toggle.Name));
            REQUIRE(box);
            CHECK(box->IsHidden() == (building != toggle.On));
        }
        ui.save("building_setup_" + building->name() + "_" + std::to_string(size.first));
    }
  }
}

TEST_CASE("the household on the screens: the setup of the house, its girls, the school and the office") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    const std::string width = "_" + std::to_string(size.first);
    g_Game->gold().misc_credit(50000);
    ui.brothel->set_lot("golden_rose");
    ui.house->set_lot("house");
    auto& casino = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Lucky Fool", BuildingType::CASINO});
    casino.set_name("The Lucky Fool");
    casino.set_lot("casino_1");

    // where the new girls go after the onboarding: one building after the other, and at last nowhere
    auto setup = std::make_shared<cScreenBuildingSetup>();
    window_manager().add_window(setup);
    auto open_setup = [&](cBuilding* building) {
        window_manager().SetActiveBuilding(building);
        window_manager().PopAll();
        window_manager().push("Player's Office");
        window_manager().push(setup->name());
        window_manager().UpdateCurrent();
    };
    open_setup(ui.brothel);
    auto* button = setup->GetWidget(setup->get_id("OnboardingTargetButton"));
    REQUIRE(button);
    CHECK(button->IsHidden());
    open_setup(ui.house);
    CHECK_FALSE(button->IsHidden());
    CHECK(g_Game->household().after_onboarding() == ui.brothel);
    ui.save("household_setup" + width);
    ui.click(button);
    CHECK(g_Game->household().after_onboarding() == &casino);
    ui.click(button);
    CHECK(g_Game->household().after_onboarding() == nullptr);
    ui.save("household_setup_stay" + width);
    ui.click(button);
    CHECK(g_Game->household().after_onboarding() == ui.brothel);

    // the girls of the house, and the jobs it offers
    auto add = [](cBuilding& building, const char* first, const char* last, JOBS job) {
        auto girl = make_girl(first, last);
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 60);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CHARISMA, STAT_REFINEMENT, STAT_CONFIDENCE}) girl->set_stat(stat, 70);
        girl->set_stat(STAT_LEVEL, 20);         // so that the caps of her skills do not hold her back
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    };
    add(*ui.house, "Anna", "Reed", JOB_HEADGIRL);
    add(*ui.house, "Bella", "Stone", JOB_MISTRESS);
    add(*ui.house, "Cora", "Lane", JOB_SCRIBE);
    add(*ui.house, "Dina", "Frost", JOB_TRAINING);
    auto free = add(*ui.house, "Elsa", "Wood", JOB_RESTING);
    CHECK(free->m_Building == ui.house);
    window_manager().SetActiveBuilding(ui.house);
    auto house = std::make_shared<cScreenHouseManagement>();
    house->set_name("House Girls");
    house->SetHasHud(true);
    window_manager().add_window(house);
    window_manager().push("House Girls");
    window_manager().UpdateCurrent();
    ui.save("household_girls" + width);
    auto& table = *house->GetListBox(house->girl_table_id());
    for (int row = 0; row < 5; ++row) {
        const SDL_Rect cell = table.GetCellRect(row, "DayJob");
        if (cell.w <= 0) continue;
        ui.click(cell);
        ui.save("household_jobs_" + std::to_string(row) + width);
        ui.press(SDLK_ESCAPE);
        break;
    }

    // the courses of the school
    auto& school = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Silver Quill", BuildingType::SCHOOL});
    school.set_name("The Silver Quill");
    add(school, "Faye", "Marsh", JOB_COURSE_MAGIC);
    add(school, "Greta", "Hill", JOB_TEACHER);
    window_manager().SetActiveBuilding(&school);
    auto courses = std::make_shared<cScreenSchoolManagement>();
    courses->set_name("School Girls");
    courses->SetHasHud(true);
    window_manager().add_window(courses);
    window_manager().push("School Girls");
    window_manager().UpdateCurrent();
    const SDL_Rect cell = courses->GetListBox(courses->girl_table_id())->GetCellRect(0, "DayJob");
    if (cell.w > 0) ui.click(cell);
    ui.save("household_school" + width);
    ui.press(SDLK_ESCAPE);

    // the office counts the lessons
    REQUIRE(g_Game->household().give_lesson(*free, SKILL_ORALSEX) > 0);
    free->m_Evenings = 3;
    g_Game->family().make_favourite(*free);
    ui.back_to_office();
    ui.save("household_office" + width);

    // and the talk offers one
    window_manager().InputChoice("What do you teach Elsa? The lesson costs one more interaction.",
                                 {"Oral Sex: 60, +4 to +6", "Anal: 60, +4 to +6", "Go Back"}, [](int) {});
    ui.save("household_lesson" + width);
  }
}

TEST_CASE("the residence on the screens: the setup of the house rebuilds it, adds the wings and sends the letters") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    const std::string width = "_" + std::to_string(size.first);
    g_Game->gold().misc_credit(100000);
    g_Game->AddTalkCount(5 - g_Game->GetTalkCount());
    auto setup = std::make_shared<cScreenBuildingSetup>();
    window_manager().add_window(setup);
    auto open_setup = [&](cBuilding* building) {
        window_manager().SetActiveBuilding(building);
        window_manager().PopAll();
        window_manager().push("Player's Office");
        window_manager().push(setup->name());
        window_manager().UpdateCurrent();
    };
    auto widget = [&](const char* name) { return setup->GetWidget(setup->get_id(name)); };
    auto choose = [&](int option) {
        window_manager().UpdateCurrent();
        for (int i = 0; i <= option; ++i) ui.press(SDLK_DOWN);
        ui.press(SDLK_RETURN);
        for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();       // the dialog goes, and then its window
    };
    auto read_message = [&]() {                     // what the game says after it
        REQUIRE(ui.top() != setup->name());
        ui.press(SDLK_RETURN);
        for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
    };
    const auto only_house = {"ResidenceInfo", "ResidenceButton"};
    const auto wings = {"LetterButton", "GrandFeastToggle", "MassToggle"};
    const auto elsewhere = {"AdvertisingSlider", "AdvertisingValue", "AdvertisingResult"};

    open_setup(ui.brothel);
    for (const char* name : only_house) CHECK(widget(name)->IsHidden());
    for (const char* name : wings) CHECK(widget(name)->IsHidden());
    for (const char* name : elsewhere) CHECK_FALSE(widget(name)->IsHidden());
    open_setup(ui.house);
    for (const char* name : only_house) CHECK_FALSE(widget(name)->IsHidden());
    for (const char* name : wings) CHECK(widget(name)->IsHidden());
    for (const char* name : elsewhere) CHECK(widget(name)->IsHidden());
    ui.save("residence_before" + width);

    // no, and then yes
    ui.click(widget("ResidenceButton"));
    ui.save("residence_ask" + width);
    choose(1);
    CHECK_FALSE(residence::is_residence(*ui.house));
    ui.click(widget("ResidenceButton"));
    choose(0);
    read_message();
    REQUIRE(residence::is_residence(*ui.house));
    CHECK(ui.top() == setup->name());

    // one wing after the other: the first one that is left
    for (residence::EWing wing : residence::ALL_WINGS) {
        CHECK_FALSE(residence::has(wing));
        ui.click(widget("ResidenceButton"));
        if (wing == residence::GREAT_HALL) ui.save("residence_wings" + width);
        choose(0);
        if (wing == residence::GREAT_HALL) ui.save("residence_hall" + width);
        choose(0);
        read_message();
        CHECK(residence::has(wing));
        CHECK(ui.top() == setup->name());
    }
    CHECK(widget("ResidenceButton")->IsDisabled());
    for (const char* name : wings) CHECK_FALSE(widget(name)->IsHidden());
    // nothing lies on something else
    std::vector<cUIWidget*> shown;
    for (int i = 0; i < (int)setup->NumWidgets(); ++i) {
        cUIWidget* w = setup->GetWidget(i);
        if (w && !w->IsHidden() && (dynamic_cast<cButton*>(w) || dynamic_cast<cCheckBox*>(w))) shown.push_back(w);
    }
    for (std::size_t i = 0; i < shown.size(); ++i) {
        for (std::size_t j = i + 1; j < shown.size(); ++j) CHECK_FALSE(overlaps(rect_of(shown[i]), rect_of(shown[j])));
    }

    ui.click(widget("GrandFeastToggle"));
    CHECK(feasts::of(*ui.house)->grand());
    ui.click(widget("MassToggle"));
    CHECK_FALSE(residence::of(*ui.house)->masses());
    ui.click(widget("MassToggle"));
    CHECK(residence::of(*ui.house)->masses());

    // a letter that cannot be sent now, and one that can
    ui.click(widget("LetterButton"));
    ui.save("residence_letter" + width);
    choose(1);
    read_message();
    CHECK_FALSE(g_Game->audiences().letter());
    ui.click(widget("LetterButton"));
    choose(0);
    CHECK(g_Game->audiences().letter() == audience::EGuest::SHELTER);
    CHECK(g_Game->GetTalkCount() == 4);
    read_message();
    CHECK(ui.top() == setup->name());
    ui.save("residence_after" + width);
  }
}

TEST_CASE("the guests of the house on the screens: the office lists them, the player receives them, the setup invites others") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second, false);
    if (!ui.ok) return;
    const std::string width = "_" + std::to_string(size.first);
    auto& audiences = g_Game->audiences();
    g_Dice.seed(7);
    g_Game->gold().misc_credit(50000);
    g_Game->factions().change(factions::EFaction::NOBILITY, 30, "test");
    g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Silver Quill", BuildingType::SCHOOL}).set_name("The Silver Quill");
    auto hostess = [&](const char* first, const char* last, JOBS job) {
        auto girl = make_girl(first, last);
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 95);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CHARISMA, STAT_REFINEMENT, STAT_CONFIDENCE, STAT_BEAUTY}) girl->set_stat(stat, 95);
        ui.house->add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
    };
    hostess("Anna", "Reed", JOB_HOSTESS);
    hostess("Cora", "Lane", JOB_SCRIBE);

    REQUIRE(audiences.invite(audience::EGuest::SHELTER));
    REQUIRE(audiences.invite(audience::EGuest::RUNAWAY));
    REQUIRE(audiences.invite(audience::EGuest::COMMISSION));
    const char* girls[] = {"Ivy", "Mela", "Lyra"};
    for (int i = 0; i < 3; ++i) if (auto& girl = audiences.waiting()[i].Girl) girl->SetName(girls[i], "", "Thorne");
    REQUIRE(g_Game->town_events().prepare(factions::ETownEvent::BRIDGE));
    audiences.comes(audience::EGuest::TOWN);
    window_manager().UpdateCurrent();
    ui.save("audience_office" + width);
    REQUIRE(ui.alerts().size() >= 4);
    for (int i = 0; i < 4; ++i) {
        CHECK(ui.alerts()[i].title == audience::cAudiences::title(audiences.waiting()[i]));
        REQUIRE(ui.alerts()[i].actions.size() == 1);
        CHECK(ui.alerts()[i].actions[0].label == "Receive");
    }

    // each of them talks to the player, and he wants to think about it: they stay in the list
    auto* picture = ui.widget(ui.screen->get_id("GuestImage"));
    REQUIRE(picture);
    CHECK(picture->IsHidden());
    const char* names[] = {"shelter", "runaway", "commission", "bridge"};
    for (int i = 0; i < 4; ++i) {
        ui.back_to_office();
        const int id = audiences.waiting()[i].Id;
        ui.alerts()[i].actions[0].run();
        window_manager().UpdateCurrent();
        REQUIRE(audiences.present());
        CHECK(audiences.present()->Id == id);
        if (i == 3) {                               // first his words, then the question
            ui.save("audience_words" + width);
            ui.press(SDLK_RETURN);
            window_manager().UpdateCurrent();
        }
        CHECK(picture->IsHidden() == (i == 3));
        ui.save(std::string("audience_") + names[i] + width);
        ui.press(SDLK_UP);                          // the last option: "Let me think about it"
        ui.press(SDLK_RETURN);
        window_manager().UpdateCurrent();
        CHECK_FALSE(audiences.present());
        CHECK(picture->IsHidden());
        CHECK(audiences.waiting().size() == 4);
    }

    // the feasts of the house
    auto setup = std::make_shared<cScreenBuildingSetup>();
    window_manager().add_window(setup);
    window_manager().SetActiveBuilding(ui.house);
    window_manager().PopAll();
    window_manager().push("Player's Office");
    window_manager().push(setup->name());
    window_manager().UpdateCurrent();
    auto* button = setup->GetWidget(setup->get_id("FeastGuestsButton"));
    REQUIRE(button);
    REQUIRE_FALSE(button->IsHidden());
    auto& feasts = *feasts::of(*ui.house);
    CHECK(feasts.guests().Guests == feasts::EGuests::NOBILITY);
    ui.save("feasts_nobility" + width);
    ui.click(button);
    CHECK(feasts.guests().Guests == feasts::EGuests::CITY_HALL);
    ui.click(button);
    CHECK(feasts.guests().Guests == feasts::EGuests::CHURCH);
    for (bool night : {false, true}) feasts.hostess(150, night);
    feasts.week(*ui.house);
    setup->init(false);
    ui.click(button);
    CHECK(feasts.guests().Guests == feasts::EGuests::CHURCH);
    CHECK(feasts.later().Guests == feasts::EGuests::CITY_HALL);
    ui.click(button);                           // the church has the feast before it
    CHECK(feasts.later().Guests == feasts::EGuests::NOBILITY);
    ui.click(button);
    ui.save("feasts_later" + width);
  }
}

TEST_CASE("the story of a girl has her portrait in the dialog, unless the screen shows her already") {
  for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
    sOfficeUi ui(size.first, size.second);
    if (!ui.ok) return;
    const std::string width = "_" + std::to_string(size.first);
    auto girl = make_girl("Arwen", "Undomiel");
    const std::string file = "dialog_portrait_test.lua";
    std::ofstream(file) << R"LUA(
        function Story(girl)
            if wm.Dialog("Arwen: \"You wanted to see me?\"") then coroutine.yield() end
            if wm.Dialog("She sits down on the edge of your desk and looks at the letter in your hand. \"Is that from the city hall? They have asked about me twice this week.\"") then coroutine.yield() end
            wm.ChoiceBox("How do you answer?", "Give her the letter.", "Burn the letter, and pay her for her trouble. (200 gold)", "Send her back to work.")
            return coroutine.yield()
        end
    )LUA";
    scripting::cLuaScript script;
    script.LoadSource(file);
    std::remove(file.c_str());
    int answer = -1;
    auto run = [&] {
        script.RunAsync("Story", {scripting::sLuaParameter(*girl)}, [&](scripting::sScriptValue v) { answer = 1; });
    };
    run();
    REQUIRE(window_manager().GetDialog());
    CHECK_FALSE(window_manager().GetDialog()->IsLeft());
    CHECK(window_manager().GetDialog()->content().picture.name == "Arwen Undomiel");
    REQUIRE_FALSE(window_manager().GetDialog()->content().picture.file.empty());
    CHECK(window_manager().GetDialog()->Find("#picture").size() == 1);
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    ui.save("story_message" + width);
    ui.press(SDLK_RETURN);
    window_manager().UpdateCurrent();
    ui.save("story_choice" + width);
    ui.press(SDLK_3);
    CHECK(answer == 1);

    // as the audiences do
    ui.back_to_office();
    ui.screen->ShowVisitor(girl.get());
    run();
    CHECK(window_manager().GetDialog()->content().picture.file.empty());
    // her picture is at the right, so the dialog is at the left
    CHECK(window_manager().GetDialog()->IsLeft());
    CHECK(window_manager().GetDialog()->Find("#box").front().x < size.first / 2);
    ui.save("story_visitor" + width);
    window_manager().PopAll();
  }
}
