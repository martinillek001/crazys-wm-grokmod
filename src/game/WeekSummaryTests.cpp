/*
 * Tests for the week summary: the feed of the week's events (what needs attention first, the filters, the selection,
 * the keys, the picture on the whole screen) and the buttons that open the girl, the building or the gangs. Drawing
 * uses SDL's "dummy" video driver, so it needs neither a display nor a graphics card. If the video cannot be
 * initialized, the tests do nothing. If the environment variable WM_UI_SHOTS is set to a folder, screenshots are
 * written there.
 */
#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include "ReadScreen.h"
#include "doctest.h"
#include "IGame.h"
#include "Factions.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/brothel/cBrothel.h"
#include "buildings/house/cHouse.h"
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "screens/cScreenTurnSummary.h"
#include "screens/cSummaryFeed.h"
#include "screens/cHud.h"
#include "PageProbe.h"
#include "widgets/cImageItem.h"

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
        return girl;
    }

    /// A game with a brothel, a house, girls, a gang, a prisoner and a rival, each with something to report.
    struct sSummaryUi {
        explicit sSummaryUi(bool reports = true, int width = 1920, int height = 1080) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            brothel = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
            brothel->m_NumRooms = 20;
            brothel->set_name("The Golden Rose");
            brothel->set_background_image("Brothel0.jpg");
            house = &g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sHouse()));
            house->m_NumRooms = 20;
            house->set_name("Your House");
            if (reports) add_reports();

            SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(brothel);
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Office", "Building Management", "Girl Details", "Gangs", "Dungeon"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenTurnSummary>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Office");
            window_manager().push("Turn Summary");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sSummaryUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        void add_reports() {
            brothel->AddMessage("Busy week. 212 customers came, and the bar was full every night.", EVENT_SUMMARY);
            brothel->AddMessage("The building is getting filthy. Nobody is assigned as Cleaner.", EVENT_WARNING);

            auto ivy = make_girl("Ivy", "Thorne");
            ivy->AddMessage("Ivy worked as a whore in the brothel.\nShe served 6 customers.", EImageBaseType::PROFILE, EVENT_DAYSHIFT);
            ivy->AddMessage("A customer turned violent. Ivy's health fell to 22.", EImageBaseType::PROFILE, EVENT_DANGER);
            brothel->add_girl(ivy);
            auto mela = make_girl("Mela", "Ross");
            mela->AddMessage("Mela refused to work as a Masseuse tonight.", EImageBaseType::PROFILE, EVENT_NOWORK);
            brothel->add_girl(mela);
            auto lyra = make_girl("Lyra", "Vale");
            lyra->AddMessage("Lyra sang in the bar.", EImageBaseType::PROFILE, EVENT_DAYSHIFT);
            lyra->AddMessage("Lyra had a great night. The bar was full.", EImageBaseType::PROFILE, EVENT_NIGHTSHIFT);
            lyra->AddMessage("Lyra reached level 3.", EImageBaseType::PROFILE, EVENT_LEVELUP);
            brothel->add_girl(lyra);
            auto quiet = make_girl("Nora", "Still");
            brothel->add_girl(quiet);     // nothing to report: not in the feed

            auto gang = std::make_unique<sGang>("The Red Fist");
            gang->GetEvents().AddMessage("The Red Fist fought off a rival gang.\nThey lost 2 men.",
                                         EVENT_GANG, std::make_shared<CombatReport>(CombatReport{{"Round 1", "Round 2"}}));
            g_Game->gang_manager().AddGang(std::move(gang));

            auto prisoner = make_girl("Sable", "Night");
            prisoner->AddMessage("Sable spent the week in chains.", EImageBaseType::PROFILE, EVENT_DUNGEON);
            g_Game->dungeon().AddGirl(prisoner, DUNGEON_GIRLWHIM);

            g_Game->rivals().AddMessage("The Black Hand bribed the city watch.", EVENT_RIVAL);
        }

        cSummaryFeed& feed() { return screen->feed(); }
        std::string top() { return window_manager().GetWindow()->name(); }
        /// The entry with this title, or -1.
        int entry(const std::string& title) {
            const auto& entries = feed().entries();
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].title == title) return (int)i;
            }
            return -1;
        }
        std::string selected() {
            int s = feed().Selected();
            return s < 0 ? std::string() : feed().entries()[s].title;
        }
        std::vector<std::string> visible() {
            std::vector<std::string> titles;
            for (int e : feed().Visible()) titles.push_back(feed().entries()[e].title);
            return titles;
        }
        test_game::cPageProbe page() { return test_game::cPageProbe(screen->page()); }
        bool shown(const std::string& what) { return page().shown(what); }
        std::string text(const std::string& what) { return page().text(what); }
        void click(const std::string& what, int times = 1) { page().click(what, times); }
        static std::string row(int entry) { return "#entry-" + std::to_string(entry); }
        /// The line of a filter on the left.
        std::string filter(const sFeedFilter& wanted) {
            const auto filters = feed().Filters();
            const auto found = std::find(filters.begin(), filters.end(), wanted);
            REQUIRE(found != filters.end());
            return "#filter-" + std::to_string(found - filters.begin());
        }
        /// The picture on top of the page.
        cImageItem* picture() {
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                if (auto* image = dynamic_cast<cImageItem*>(screen->GetWidget(i))) return image;
            }
            return nullptr;
        }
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
            // the picture itself is not what the shots are for
            if (cImageItem* image = picture(); image && !image->IsHidden()) {
                SDL_FRect r{(float)image->GetXPos(), (float)image->GetYPos(), (float)image->GetWidth(), (float)image->GetHeight()};
                SDL_SetRenderDrawColor(renderer, 42, 36, 49, 255);
                SDL_RenderFillRect(renderer, &r);
            }
            SDL_Surface* shot = read_screen(renderer);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_DestroySurface(shot);
        }

        CGraphics gfx;
        bool ok = false;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        cBuilding* brothel = nullptr;
        cBuilding* house = nullptr;
        cScreenTurnSummary* screen = nullptr;
    };
}

TEST_CASE("the week summary shows what needs attention first") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();

    // one line for each building, girl, gang and prisoner with all their reports, and one for the rivals
    CHECK(feed.entries().size() == 7);
    CHECK(ui.entry("Nora Still") < 0);
    int lyra = ui.entry("Lyra Vale");
    REQUIRE(lyra >= 0);
    CHECK(feed.entries()[lyra].reports.size() == 3);
    CHECK(feed.entries()[lyra].reports[1].label == "Night shift");
    CHECK(feed.entries()[lyra].tone() == EFeedTone::GOOD);
    CHECK(feed.entries()[lyra].tag.empty() == false);
    int rose = ui.entry("The Golden Rose");
    REQUIRE(rose >= 0);
    CHECK(feed.entries()[rose].kind == EFeedKind::BUILDING);
    CHECK(feed.entries()[rose].tag == "Brothel");
    REQUIRE(feed.entries()[rose].reports.size() == 2);
    // warnings first
    CHECK(feed.entries()[rose].reports[0].label == "Warning");
    CHECK(feed.entries()[rose].reports[1].label == "Summary");

    // dangers, then warnings, then each building with its girls, then gangs, the dungeon and the rivals
    std::vector<std::string> order = ui.visible();
    REQUIRE(order.size() == 7);
    CHECK(order[0] == "Ivy Thorne");
    CHECK(order[1] == "The Golden Rose");
    CHECK(order[2] == "Mela Ross");
    CHECK(order[3] == "Lyra Vale");
    CHECK(order[4] == "The Red Fist");
    CHECK(order[5] == "Sable Night");
    CHECK(order[6] == "Your rivals");

    // the first one is open, on its worst report
    CHECK(ui.selected() == "Ivy Thorne");
    int ivy = ui.entry("Ivy Thorne");
    CHECK(feed.SelectedReport() == 1);
    CHECK(feed.entries()[ivy].reports[1].tone == EFeedTone::DANGER);
    CHECK(feed.Count(sFeedFilter::important_only()) == 3);

    // its buttons open her, and her building
    CHECK(ui.text("#open") == "Open Ivy");
    CHECK(ui.text("#place") == "Go to The Golden Rose");
    CHECK_FALSE(ui.shown("#fight"));
    CHECK(ui.shown("#continue"));
    CHECK(ui.text("#title") == "Ivy Thorne");
    CHECK(ui.text("#report").find("turned violent") != std::string::npos);
    CHECK(ui.text("#kicker").find("The Golden Rose") != std::string::npos);

    // the line says who it is, where she works, and the worst that happened
    const std::string line = ui.row(ivy);
    CHECK(ui.page().has_class(line, "danger"));
    CHECK(ui.page().has_class(line, "chosen"));
    CHECK(ui.text(line + " .what").find("Danger") == 0);
    CHECK(ui.text(line + " .tag").find("The Golden Rose") == 0);
    CHECK(ui.text(line + " .reports") == "2 reports");
    ui.save("summary_feed");
}

TEST_CASE("the week summary filters") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();

    SUBCASE("number keys pick a type, and the same key shows everything again") {
        ui.press(SDLK_2);
        CHECK(feed.filter() == sFeedFilter::kind(EFeedKind::GIRL));
        CHECK(ui.visible() == std::vector<std::string>{"Ivy Thorne", "Mela Ross", "Lyra Vale"});
        ui.save("summary_filter_girls");
        ui.press(SDLK_2);
        CHECK(feed.filter() == sFeedFilter::all());
        ui.press(SDLK_3);
        CHECK(ui.visible() == std::vector<std::string>{"The Red Fist"});
        CHECK(ui.selected() == "The Red Fist");
        ui.press(SDLK_0);
        CHECK(ui.visible().size() == 7);
    }
    SUBCASE("I shows only what is important") {
        ui.press(SDLK_I);
        CHECK(feed.filter() == sFeedFilter::important_only());
        CHECK(ui.visible().size() == 3);
        ui.press(SDLK_I);
        CHECK(ui.visible().size() == 7);
    }
    SUBCASE("a click on a building shows its reports and girls") {
        ui.click(ui.filter(sFeedFilter::section(0)));
        CHECK(feed.filter() == sFeedFilter::section(0));
        CHECK(ui.visible() == std::vector<std::string>{"Ivy Thorne", "The Golden Rose", "Mela Ross", "Lyra Vale"});
        // the house has nothing this week
        CHECK(feed.Count(sFeedFilter::section(1)) == 0);
        ui.click(ui.filter(sFeedFilter::all()));
        CHECK(ui.visible().size() == 7);
    }
    SUBCASE("Q and E step through the filters") {
        CHECK(feed.filter() == sFeedFilter::all());
        ui.press(SDLK_Q);
        CHECK(feed.filter() == sFeedFilter::important_only());
        ui.press(SDLK_Q);
        CHECK(feed.filter() == sFeedFilter::important_only());
        ui.press(SDLK_E);
        ui.press(SDLK_E);
        CHECK(feed.filter() == sFeedFilter::kind(EFeedKind::BUILDING));
    }
    SUBCASE("a filter without entries says so") {
        ui.press(SDLK_4);
        CHECK(ui.visible() == std::vector<std::string>{"Sable Night"});
        ui.click(ui.filter(sFeedFilter::section(1)));
        CHECK(ui.visible().empty());
        CHECK(feed.Selected() == -1);
        CHECK_FALSE(ui.shown("#open"));
        CHECK(ui.picture()->IsHidden());
        CHECK(ui.text("#none").find("Nothing here this week") == 0);
        ui.save("summary_empty_filter");
    }
}

TEST_CASE("the week summary keys move through the entries and reports") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();
    REQUIRE(ui.selected() == "Ivy Thorne");

    ui.press(SDLK_S);
    std::string second = ui.selected();
    CHECK(second != "Ivy Thorne");
    ui.press(SDLK_UP);
    CHECK(ui.selected() == "Ivy Thorne");
    ui.press(SDLK_UP);
    CHECK(ui.selected() == "Ivy Thorne");

    // A and D switch between her reports
    CHECK(feed.SelectedReport() == 1);
    ui.press(SDLK_A);
    CHECK(feed.SelectedReport() == 0);
    ui.press(SDLK_A);
    CHECK(feed.SelectedReport() == 0);
    ui.press(SDLK_RIGHT);
    CHECK(feed.SelectedReport() == 1);

    // a click on a chip too
    ui.click("#tab-0");
    CHECK(feed.SelectedReport() == 0);

    ui.press(SDLK_END);
    CHECK(ui.selected() == "Your rivals");
    // rivals lead nowhere: no buttons, and Space does nothing
    CHECK_FALSE(ui.shown("#open"));
    CHECK_FALSE(ui.shown("#place"));
    ui.press(SDLK_SPACE);
    CHECK(ui.top() == "Turn Summary");
    ui.press(SDLK_HOME);
    CHECK(ui.selected() == "Ivy Thorne");
}

TEST_CASE("the week summary shows every event of a shift with its own picture") {
    sSummaryUi ui;
    if (!ui.ok) return;
    auto nyx = make_girl("Nyx", "Vale");
    ui.brothel->add_girl(nyx);
    nyx->AddMessage("Customer one wanted her mouth.", EImageBaseType::ORAL, EVENT_NIGHTSHIFT);
    nyx->AddMessage("Customer two paid extra for anal.", EImageBaseType::ANAL, EVENT_NIGHTSHIFT);
    nyx->AddMessage("Nyx saw 2 customers this shift.", EImageBaseType::PROFILE, EVENT_NIGHTSHIFT);
    nyx->AddMessage("Nyx made 120 gold.", EImageBaseType::PROFILE, EVENT_SUMMARY);
    nyx->AddMessage("Obedience +1 this week.", EImageBaseType::PROFILE, EVENT_SUMMARY);
    ui.screen->rebuild(true);

    cSummaryFeed& feed = ui.feed();
    int found = -1;
    for (std::size_t i = 0; i < feed.entries().size(); ++i) {
        if (feed.entries()[i].title == "Nyx Vale") found = (int)i;
    }
    REQUIRE(found >= 0);
    const sFeedEntry& entry = feed.entries()[found];
    // one report per event, as the old summary had them; nothing is merged into one long text
    REQUIRE(entry.reports.size() == 5);
    CHECK(entry.reports[0].text == "Customer one wanted her mouth.");
    CHECK(entry.reports[1].text == "Customer two paid extra for anal.");
    // the shift is one tab, what she made belongs to it; the week's obedience is a tab of its own
    REQUIRE(entry.groups.size() == 2);
    CHECK(entry.groups[0].label == "Night shift");
    CHECK(entry.groups[1].label == "This week");
    for (int i = 0; i < 4; ++i) CHECK(entry.reports[i].group == 0);
    CHECK(entry.reports[4].group == 1);
    CHECK(entry.reports[0].sublabel == "Oral");
    CHECK(entry.reports[1].sublabel == "Anal");
    CHECK(entry.reports[3].sublabel == "Pay");
    // each customer has the picture of what she did
    REQUIRE(ui.screen->report_image(found, 0));
    CHECK(ui.screen->report_image(found, 0)->BasicImage == EImageBaseType::ORAL);
    CHECK(ui.screen->report_image(found, 1)->BasicImage == EImageBaseType::ANAL);
    CHECK(ui.screen->report_image(found, 3)->BasicImage == EImageBaseType::PROFILE);

    // two tabs, and the pages of the shift
    feed.Select(found, 0);
    window_manager().UpdateCurrent();
    CHECK(ui.shown("#tab-0"));
    CHECK(ui.shown("#tab-1"));
    CHECK_FALSE(ui.shown("#tab-2"));
    CHECK(ui.text("#page") == "1 of 4");
    CHECK(ui.text("#page-name") == "Oral");
    ui.click("#after");
    CHECK(feed.SelectedReport() == 1);
    ui.click("#before");
    CHECK(feed.SelectedReport() == 0);
    // the pager stays in its tab
    ui.click("#before");
    CHECK(feed.SelectedReport() == 0);
    ui.save("summary_shift_pages");
    // D goes through every report of the week, into the next tab
    for (int i = 0; i < 4; ++i) ui.press(SDLK_D);
    CHECK(feed.SelectedReport() == 4);
    window_manager().UpdateCurrent();
    CHECK_FALSE(ui.shown("#after"));
    ui.click("#tab-0");
    CHECK(feed.SelectedReport() == 0);
    ui.click("#tab-1");
    CHECK(feed.SelectedReport() == 4);
    // the picture on the whole screen says which customer it is
    feed.Select(found, 1);
    ui.press(SDLK_F);
    CHECK(feed.IsFullscreen());
    ui.save("summary_shift_pages_fullscreen");
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(feed.IsFullscreen());
}

TEST_CASE("the week summary opens what an entry is about") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();

    SUBCASE("Space opens the girl, and coming back keeps the place") {
        ui.press(SDLK_S);
        ui.press(SDLK_S);
        std::string third = ui.selected();
        feed.Select(ui.entry("Lyra Vale"), 2);
        ui.press(SDLK_SPACE);
        CHECK(ui.top() == "Girl Details");
        REQUIRE(window_manager().GetActiveGirl());
        CHECK(window_manager().GetActiveGirl()->FullName() == "Lyra Vale");
        window_manager().Pop();
        CHECK(ui.top() == "Turn Summary");
        CHECK(ui.selected() == "Lyra Vale");
        CHECK(feed.SelectedReport() == 2);
    }
    SUBCASE("a double click on a building opens it") {
        window_manager().SetActiveBuilding(ui.house);
        int rose = ui.entry("The Golden Rose");
        ui.click(ui.row(rose) + " .who");
        CHECK(ui.selected() == "The Golden Rose");
        CHECK(ui.top() == "Turn Summary");
        CHECK(ui.text("#open") == "Go to The Golden Rose");
        CHECK_FALSE(ui.shown("#place"));
        ui.click(ui.row(rose) + " .who");
        CHECK(ui.top() == "Building Management");
        CHECK(window_manager().GetActiveBuilding() == ui.brothel);
    }
    SUBCASE("Go to on a line opens it at once") {
        int gang = ui.entry("The Red Fist");
        ui.click("#go-" + std::to_string(gang));
        CHECK(ui.top() == "Gangs");
    }
    SUBCASE("the gang's fight can be read round by round") {
        feed.Select(ui.entry("The Red Fist"));
        window_manager().UpdateCurrent();
        CHECK(ui.shown("#fight"));
        CHECK(ui.text("#open") == "Open gangs");
        ui.click("#fight");
        // the rounds come as messages over the summary
        CHECK(ui.top() != "Turn Summary");
    }
    SUBCASE("a prisoner opens her, or the dungeon") {
        feed.Select(ui.entry("Sable Night"));
        window_manager().UpdateCurrent();
        CHECK(ui.text("#open") == "Open Sable");
        CHECK(ui.text("#place") == "Open the dungeon");
        ui.click("#place");
        CHECK(ui.top() == "Dungeon");
    }
    SUBCASE("Enter continues to where the player was") {
        ui.press(SDLK_RETURN);
        CHECK(ui.top() == "Office");
    }
    SUBCASE("Escape too") {
        ui.press(SDLK_ESCAPE);
        CHECK(ui.top() == "Office");
    }
}

TEST_CASE("the week summary shows a report's picture on the whole screen") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();
    feed.Select(ui.entry("The Golden Rose"), 1);
    window_manager().UpdateCurrent();
    REQUIRE(feed.HasPicture());
    auto* image = ui.picture();
    REQUIRE(image);
    CHECK_FALSE(image->IsHidden());
    CHECK(image->GetImageFileName().find("Brothel0.jpg") != std::string::npos);
    const int small_w = image->GetWidth();
    CHECK(image->GetXPos() >= ui.page().area("#right").x);
    ui.save("summary_building_report");

    // a click on the picture: the whole screen
    ui.click("#frame");
    CHECK(feed.IsFullscreen());
    window_manager().UpdateCurrent();
    CHECK(image->GetWidth() > small_w * 2);
    ui.save("summary_picture_full");
    // a key does not reach the screen below
    ui.press(SDLK_RETURN);
    CHECK_FALSE(feed.IsFullscreen());
    CHECK(ui.top() == "Turn Summary");

    // F and Escape
    ui.press(SDLK_F);
    CHECK(feed.IsFullscreen());
    ui.press(SDLK_ESCAPE);
    CHECK_FALSE(feed.IsFullscreen());
    CHECK(ui.top() == "Turn Summary");
    ui.press(SDLK_F);
    CHECK(ui.text("#full h1").find("The Golden Rose") == 0);
    ui.click("#full");
    CHECK_FALSE(feed.IsFullscreen());
    CHECK(ui.top() == "Turn Summary");

    // the gang's report has no picture
    feed.Select(ui.entry("The Red Fist"));
    window_manager().UpdateCurrent();
    CHECK_FALSE(feed.HasPicture());
    CHECK(image->IsHidden());
    ui.press(SDLK_F);
    CHECK_FALSE(feed.IsFullscreen());
}

TEST_CASE("the week summary tooltips") {
    sSummaryUi ui;
    if (!ui.ok) return;
    cSummaryFeed& feed = ui.feed();
    const void* key = nullptr;
    sTooltipContent content;
    auto tooltip_at = [&](const std::string& what) {
        const SDL_Rect at = ui.page().area(what);
        REQUIRE(at.w > 0);
        return ui.screen->GetCustomTooltip(at.x + at.w / 2, at.y + at.h / 2, key, content);
    };
    CHECK(tooltip_at(ui.filter(sFeedFilter::important_only())));
    CHECK(content.title == "Important");
    CHECK(content.shortcut == "I");
    // the numbers at the top explain themselves
    CHECK(tooltip_at("#numbers .value"));
    CHECK(content.title == "Building profit");
}

TEST_CASE("the week summary scrolls a long week") {
    sSummaryUi ui(false);
    if (!ui.ok) return;
    for (int i = 0; i < 30; ++i) {
        auto girl = make_girl("Girl", std::to_string(i).c_str());
        girl->AddMessage("A quiet night.", EImageBaseType::PROFILE, EVENT_NIGHTSHIFT);
        ui.brothel->add_girl(girl);
    }
    ui.screen->rebuild(true);
    cSummaryFeed& feed = ui.feed();
    REQUIRE(feed.Visible().size() == 30);
    auto* list = ui.screen->page().find("feed");
    REQUIRE(list);
    auto in_view = [&](int entry) {
        const SDL_Rect r = ui.page().area(ui.row(entry)), c = ui.page().area("#feed");
        return r.y >= c.y - 1 && r.y + r.h <= c.y + c.h + 1;
    };
    CHECK(list->GetScrollTop() == 0);
    const int last = feed.Visible().back();
    CHECK_FALSE(in_view(last));

    // the wheel over the feed
    const SDL_Rect c = ui.page().area("#feed");
    window_manager().UpdateMouseMovement(c.x + c.w / 2, c.y + c.h / 2);
    window_manager().OnMouseWheel(c.x + c.w / 2, c.y + c.h / 2, true);
    window_manager().Draw();
    CHECK(list->GetScrollTop() > 0);

    // the selection stays in view
    ui.press(SDLK_END);
    CHECK(feed.Selected() == last);
    CHECK(in_view(last));
    ui.press(SDLK_HOME);
    CHECK(list->GetScrollTop() == 0);
    ui.save("summary_long");
}

TEST_CASE("the week summary of an empty week") {
    sSummaryUi ui(false);
    if (!ui.ok) return;
    CHECK(ui.feed().entries().empty());
    CHECK(ui.feed().Selected() == -1);
    CHECK_FALSE(ui.shown("#open"));
    CHECK(ui.shown("#continue"));
    ui.save("summary_nothing");
}

TEST_CASE("stage 3b: the week summary says how the factions of the town moved") {
    sSummaryUi ui(false);
    if (!ui.ok) return;
    g_Game->factions().guard_bribe(200);
    REQUIRE_NOTHROW(g_Game->NextWeek());
    window_manager().PopAll();
    window_manager().push("Office");
    window_manager().push("Turn Summary");
    window_manager().UpdateCurrent();
    cSummaryFeed& feed = ui.feed();
    // the town report, and the news of the week (the messages that need no answer)
    REQUIRE(feed.Count(sFeedFilter::kind(EFeedKind::TOWN)) == 2);
    const sFeedEntry* town = nullptr;
    const sFeedEntry* news = nullptr;
    for (const auto& entry : feed.entries()) {
        if (entry.kind == EFeedKind::TOWN) (entry.title == "News of the week" ? news : town) = &entry;
    }
    REQUIRE(news);
    CHECK_FALSE(news->reports.empty());
    REQUIRE(town);
    CHECK(town->title == "The town");
    REQUIRE(town->reports.size() == 1);
    CHECK(town->reports[0].text.find("Bribes to the captain +4") != std::string::npos);
    ui.save("summary_town");
}

TEST_CASE("the week summary of real weeks") {
    sSummaryUi ui(false);
    if (!ui.ok) return;
    const JOBS jobs[] = {JOB_WHOREBROTHEL, JOB_BARMAID, JOB_WAITRESS, JOB_MASSEUSE, JOB_CLEANING, JOB_SECURITY};
    for (int i = 0; i < 12; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        ui.brothel->add_girl(girl);
        girl->m_DayJob = jobs[i % 6];
        girl->m_NightJob = jobs[(i + 1) % 6];
    }
    std::map<EFeedTone, int> tones;
    for (int week = 1; week <= 3; ++week) {
        // as the HUD does it: the summary is already open while the week is played
        REQUIRE_NOTHROW(g_Game->NextWeek());
        window_manager().PopAll();
        window_manager().push("Office");
        window_manager().push("Turn Summary");
        window_manager().UpdateCurrent();
        cSummaryFeed& feed = ui.feed();
        CHECK(feed.entries().size() > 0);
        CHECK(feed.Selected() >= 0);
        // every girl who worked reported something, and her entry opens her
        int girls = feed.Count(sFeedFilter::kind(EFeedKind::GIRL));
        CHECK(girls > 0);
        for (const auto& entry : feed.entries()) {
            for (const auto& report : entry.reports) ++tones[report.tone];
            // every event is a report of its own, and a shift is one tab with all of them
            if (entry.kind == EFeedKind::GIRL) {
                CHECK(std::count_if(entry.groups.begin(), entry.groups.end(),
                                    [](const sFeedGroup& g) { return g.label == "Night shift"; }) <= 1);
                int previous = -1;
                for (const auto& report : entry.reports) {
                    CHECK(report.group >= 0);
                    CHECK(report.group < (int)entry.groups.size());
                    // the reports of a tab follow each other
                    CHECK(report.group >= previous);
                    previous = report.group;
                }
            }
        }
        ui.press(SDLK_2);
        CHECK(feed.Visible().size() == (std::size_t)girls);
        ui.press(SDLK_SPACE);
        CHECK(ui.top() == "Girl Details");
        window_manager().Pop();
        CHECK(ui.top() == "Turn Summary");
        ui.press(SDLK_END);
        ui.press(SDLK_D);
        ui.save("summary_real_week_" + std::to_string(week));
    }
    // most of a week is quiet: the important part stays short
    CHECK(tones[EFeedTone::NEUTRAL] > tones[EFeedTone::WARNING] + tones[EFeedTone::DANGER]);
}

TEST_CASE("the week summary behind a question shows the new week") {
    sSummaryUi ui;
    if (!ui.ok) return;
    REQUIRE(ui.entry("Your rivals") >= 0);
    // the screen opens before the week is played; a question above it keeps its process() from being called
    g_Game->NextWeek();
    ui.brothel->AddMessage("The new week has come.", EVENT_WARNING);
    window_manager().Draw();
    const int rose = ui.entry("The Golden Rose");
    REQUIRE(rose >= 0);
    bool found = false;
    for (const auto& report : ui.feed().entries()[rose].reports) {
        if (report.text.find("The new week has come.") != std::string::npos) found = true;
    }
    CHECK(found);
}

TEST_CASE("the week summary fits in every window size") {
    for (auto [width, height] : {std::pair{1920, 1080}, {1366, 768}, {1024, 768}}) {
        CAPTURE(width);
        sSummaryUi ui(true, width, height);
        if (!ui.ok) return;
        auto nyx = make_girl("Nyx", "Vale");
        for (int i = 0; i < 6; ++i) nyx->AddMessage("A customer stayed for the night.\nHe paid well.", EImageBaseType::PROFILE, EVENT_NIGHTSHIFT);
        nyx->AddMessage("Nyx worked in the bar.", EImageBaseType::PROFILE, EVENT_DAYSHIFT);
        nyx->AddMessage("Nyx made 120 gold.", EImageBaseType::PROFILE, EVENT_SUMMARY);
        nyx->AddMessage("Nyx was hurt.", EImageBaseType::PROFILE, EVENT_DANGER);
        nyx->AddMessage("Nyx reached level 3.", EImageBaseType::PROFILE, EVENT_LEVELUP);
        ui.brothel->add_girl(nyx);
        ui.screen->rebuild(true);
        ui.feed().Select(ui.entry("Nyx Vale"), 0);
        auto page = ui.page();
        const SDL_Rect right = page.area("#right"), middle = page.area("#middle");
        CHECK(middle.x + middle.w < right.x);
        CHECK(right.x + right.w <= width);
        CHECK(page.area("#left").x + page.area("#left").w < middle.x);
        CHECK(page.area("#left").y >= window_manager().GetTheme().hud_height());
        const std::vector<std::string> parts{"#kicker", "#title", "#parts", "#pages", "#frame", "#report", "#doing", "#foot"};
        int bottom = right.y;
        for (const auto& part : parts) {
            CAPTURE(part);
            const SDL_Rect at = page.area(part);
            CHECK(at.h > 0);
            CHECK(at.y >= bottom);
            CHECK(at.x >= right.x);
            CHECK(at.x + at.w <= right.x + right.w);
            bottom = at.y + at.h;
        }
        CHECK(bottom <= right.y + right.h);
        CHECK(page.area("#frame").h >= height / 5);
        const SDL_Rect button = page.area("#continue");
        CHECK(button.x + button.w <= right.x + right.w);
        for (const char* what : {"#open", "#place"}) CHECK(page.area(what).w >= right.w / 3);
        ui.save("summary_" + std::to_string(width));
        ui.press(SDLK_F);
        CHECK(page.area("#whole").w > right.w);
        ui.save("summary_full_" + std::to_string(width));
    }
}

TEST_CASE("the week summary sorts the girls of a theatre by job") {
    sSummaryUi ui(false);
    if (!ui.ok) return;
    auto& theatre = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sTheatre()));
    theatre.set_name("The Lantern");
    auto star = make_girl("Ada", "Star"), director = make_girl("Bea", "Lead");
    for (auto& girl : {star, director}) theatre.add_girl(girl);
    star->AddMessage("Ada was cheered.", EImageBaseType::PROFILE, EVENT_GOODNEWS);
    director->AddMessage("Bea led the play.", EImageBaseType::PROFILE, EVENT_NIGHTSHIFT);
    star->m_NightJob = JOB_RESTING;
    director->m_NightJob = JOB_DIRECTOR;
    ui.screen->rebuild(true);
    CHECK(ui.visible() == std::vector<std::string>{"Ada Star", "Bea Lead"});
    CHECK(ui.text("#sort-0") == "By news");
    ui.click("#sort-0");
    CHECK(ui.visible() == std::vector<std::string>{"Bea Lead", "Ada Star"});
    CHECK(ui.text("#sort-0") == "By job");
    CHECK(ui.selected() == "Ada Star");
    ui.press(SDLK_O);
    CHECK(ui.visible() == std::vector<std::string>{"Ada Star", "Bea Lead"});
}
