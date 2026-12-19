/*
 * Tests for the screen that makes movies: the scenes that are ready on the left, the movie as a timeline of up to five
 * scene cards on the right. Scenes go into the movie with R or by dragging them to a place in the timeline; cards are
 * dragged along it (or moved with Shift and the arrow keys) to change the order, and taken out with F or by dragging
 * them back to the list. The movie is released with its scenes in that order. Drawing uses SDL's "dummy" video driver,
 * so it needs neither a display nor a graphics card. If the video cannot be initialized, the tests do nothing. If the
 * environment variable WM_UI_SHOTS is set to a folder, screenshots are written there.
 */
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <SDL.h>
#include "doctest.h"
#include "IGame.h"
#include "buildings/studio/manager.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "screens/cHud.h"
#include "screens/cKitPainter.h"
#include "screens/cScreenMovieMaker.h"
#include "widgets/cButton.h"
#include "widgets/cCheckBox.h"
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

    MovieScene make_scene(SceneType type, const char* actress, int content, int camera) {
        MovieScene scene{};
        scene.Type = type;
        scene.Category = get_category(type);
        scene.ContentQuality = content;
        scene.TechnicalQuality = camera;
        scene.WasForced = false;
        scene.Actress = actress;
        scene.ActressID = 0;
        scene.Director = "Rowan Hale";
        scene.DirectorID = 0;
        scene.CameraMage = "Tobin Reed";
        scene.CrystalPurifier = "Senna Lark";
        scene.Budget = 100;
        return scene;
    }

    /// Six scenes are ready: 0 Action (Ivy), 1 Comedy (Mela), 2 Music (Lyra), 3 Action (Ada), 4 Chef (Bea),
    /// 5 Horror (Cleo).
    struct sMovieUi {
        explicit sMovieUi(int width = 1920, int height = 1080, const char* theme_name = "Default") :
            width(width), height(height) {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            sink = std::make_shared<sSilentSink>();
            g_Game->set_message_sink(sink);
            g_Game->NewGame([](std::string) {});
            auto& movies = g_Game->movie_manager();
            movies.add_scene(make_scene(SceneType::ACTION, "Ivy Thorne", 62, 48));
            movies.add_scene(make_scene(SceneType::COMEDY, "Mela Ross", 40, 55));
            movies.add_scene(make_scene(SceneType::MUSIC, "Lyra Vale", 71, 30));
            movies.add_scene(make_scene(SceneType::ACTION, "Ada Quill", 35, 64));
            movies.add_scene(make_scene(SceneType::CHEF, "Bea Vane", 50, 50));
            movies.add_scene(make_scene(SceneType::HORROR, "Cleo Marsh", 58, 41));

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load(theme_name);
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetHud(std::make_shared<cHud>());
            for (const char* name : {"Player's Office", "Market Research"}) {
                auto empty = std::make_shared<cEmptyScreen>(name);
                empty->SetHasHud(true);
                window_manager().add_window(empty);
            }
            auto made = std::make_shared<cScreenMovieMaker>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push("Player's Office");
            window_manager().push("Movie Maker");
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sMovieUi() {
            if (ok) ShutdownInterface();
            g_Game = std::move(previous);
        }

        const std::vector<MovieScene>& scenes() { return g_Game->movie_manager().get_scenes(); }
        IListBox& list() { return *screen->GetListBox(screen->scene_list_id()); }
        /// The actresses of the movie's scenes, in their order.
        std::vector<std::string> movie() {
            std::vector<std::string> names;
            for (int index : screen->timeline()) names.push_back(scenes().at(index).Actress);
            return names;
        }
        std::vector<std::string> listed() {
            std::vector<std::string> names;
            for (int i = 0; i < (int)scenes().size(); ++i) {
                if (std::find(screen->timeline().begin(), screen->timeline().end(), i) == screen->timeline().end())
                    names.push_back(scenes()[i].Actress);
            }
            return names;
        }
        int scene_of(const std::string& actress) {
            for (int i = 0; i < (int)scenes().size(); ++i) {
                if (scenes()[i].Actress == actress) return i;
            }
            return -1;
        }
        void select(std::vector<std::string> actresses) {
            bool first = true;
            for (const auto& name : actresses) {
                screen->SetSelectedItemInList(screen->scene_list_id(), scene_of(name), true, first);
                first = false;
            }
            window_manager().UpdateCurrent();
        }
        bool enabled(int id) {
            cUIWidget* w = screen->GetWidget(id);
            return w && !w->IsHidden() && !w->IsDisabled();
        }

        void press(SDL_Keycode key, Uint16 mod = KMOD_NONE) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, mod, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
            window_manager().UpdateCurrent();
        }
        void move(int x, int y) { window_manager().UpdateMouseMovement(x, y); }
        void click(SDL_Point p) {
            move(p.x, p.y);
            window_manager().OnMouseClick(p.x, p.y, true);
            window_manager().OnMouseClick(p.x, p.y, false);
            window_manager().UpdateCurrent();
        }
        void click_widget(int id) {
            cUIWidget* w = screen->GetWidget(id);
            REQUIRE(w);
            REQUIRE_FALSE(w->IsDisabled());
            click(SDL_Point{w->GetXPos() + w->GetWidth() / 2, w->GetYPos() + w->GetHeight() / 2});
        }
        /// Presses the mouse at `from`, moves it to `to` in a few steps, and, if `release`, lets go there.
        void drag(SDL_Point from, SDL_Point to, bool release = true) {
            move(from.x, from.y);
            window_manager().OnMouseClick(from.x, from.y, true);
            for (int step = 1; step <= 4; ++step) {
                move(from.x + (to.x - from.x) * step / 4, from.y + (to.y - from.y) * step / 4);
            }
            if (release) {
                window_manager().OnMouseClick(to.x, to.y, false);
                window_manager().UpdateCurrent();
            }
        }
        SDL_Point row_point(const std::string& actress) {
            SDL_Rect cell = list().GetCellRect(scene_of(actress), "Type");
            REQUIRE(cell.w > 0);
            return SDL_Point{cell.x + cell.w / 3, cell.y + cell.h / 2};
        }
        SDL_Point card_point(int slot) {
            SDL_Rect r = screen->slot_rect(slot);
            return SDL_Point{r.x + r.w / 2, r.y + r.h / 3};
        }
        /// A point in the timeline just before the card at `slot` (or after the last card).
        SDL_Point before_slot(int slot) {
            SDL_Rect r = screen->slot_rect(slot);
            return SDL_Point{r.x + r.w / 5, r.y + r.h / 2};
        }

        void draw() {
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
        }
        void save(const std::string& name) {
            draw();
            const char* folder = std::getenv("WM_UI_SHOTS");
            if (!folder) return;
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(gfx.GetRenderer(), nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }
        std::string text(int id) {
            auto* t = dynamic_cast<cTextItem*>(screen->GetWidget(id));
            return t ? t->GetText() : std::string();
        }
        /// The visible widgets the player reads or uses, as shown.
        std::vector<std::pair<std::string, SDL_Rect>> widgets() {
            std::vector<std::pair<std::string, SDL_Rect>> found;
            for (int i = 0; i < (int)screen->NumWidgets(); ++i) {
                cUIWidget* w = screen->GetWidget(i);
                if (!w || w->IsHidden()) continue;
                std::string kind;
                if (dynamic_cast<cButton*>(w)) kind = "button";
                else if (dynamic_cast<cCheckBox*>(w)) kind = "checkbox";
                else if (dynamic_cast<cListBox*>(w)) kind = "list";
                else if (dynamic_cast<cTextItem*>(w)) kind = "text";
                else continue;
                found.emplace_back(kind + " " + std::to_string(i),
                                   SDL_Rect{w->GetXPos(), w->GetYPos(), w->GetWidth(), w->GetHeight()});
            }
            return found;
        }

        int width;
        int height;
        std::unique_ptr<IGame> previous;
        std::shared_ptr<sSilentSink> sink;
        CGraphics gfx;
        bool ok = false;
        cScreenMovieMaker* screen = nullptr;
    };

    using names = std::vector<std::string>;

    bool overlap(const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
    bool inside(const SDL_Rect& outer, const SDL_Rect& r) {
        return r.x >= outer.x && r.y >= outer.y && r.x + r.w <= outer.x + outer.w && r.y + r.h <= outer.y + outer.h;
    }
}

TEST_CASE("movie maker: the scenes that are ready, and an empty movie") {
    sMovieUi ui;
    if (!ui.ok) return;
    CHECK(ui.list().NumItems() == 6);
    CHECK(ui.screen->timeline().empty());
    CHECK(ui.text(ui.screen->scenes_header()) == "Scenes ready \xC2\xB7 6");
    CHECK(ui.text(ui.screen->movie_header()) == "Your next movie \xC2\xB7 0 of 5 scenes");
    CHECK_FALSE(ui.enabled(ui.screen->release_button()));
    CHECK_FALSE(ui.enabled(ui.screen->add_button()));
    CHECK_FALSE(ui.enabled(ui.screen->remove_button()));
    CHECK(ui.screen->GetListBox(ui.screen->audience_list_id())->NumItems() == 0);
    ui.save("movie_maker_empty");

    ui.select({"Lyra Vale"});
    CHECK(ui.enabled(ui.screen->add_button()));
    CHECK(ui.enabled(ui.screen->scrap_button()));
}

TEST_CASE("movie maker: R adds the selected scenes to the end of the movie") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Lyra Vale"});
    ui.press(SDLK_r);
    CHECK(ui.movie() == names{"Ivy Thorne", "Lyra Vale"});
    CHECK(ui.list().NumItems() == 4);
    CHECK_FALSE(ui.screen->GetEditBoxText(ui.screen->name_id()).empty());
    CHECK(ui.enabled(ui.screen->release_button()));
    // who would watch it: every audience
    CHECK(ui.screen->GetListBox(ui.screen->audience_list_id())->NumItems() ==
          (int)g_Game->movie_manager().get_audience().size());
    ui.select({"Mela Ross"});
    ui.press(SDLK_r);
    CHECK(ui.movie() == names{"Ivy Thorne", "Lyra Vale", "Mela Ross"});
    CHECK(ui.screen->selected_slot() == 2);
}

TEST_CASE("movie maker: a scene dragged from the list goes to the place it is dropped") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Lyra Vale"});
    ui.press(SDLK_r);
    REQUIRE(ui.movie() == names{"Ivy Thorne", "Lyra Vale"});

    // a click is not a drag: it only selects
    ui.click(ui.row_point("Mela Ross"));
    CHECK(ui.movie().size() == 2);

    ui.drag(ui.row_point("Mela Ross"), ui.before_slot(1), false);
    CHECK(ui.screen->dragging());
    ui.save("movie_maker_drag");
    window_manager().OnMouseClick(ui.before_slot(1).x, ui.before_slot(1).y, false);
    CHECK_FALSE(ui.screen->dragging());
    CHECK(ui.movie() == names{"Ivy Thorne", "Mela Ross", "Lyra Vale"});

    // dropped after the last card: at the end
    ui.drag(ui.row_point("Bea Vane"), ui.before_slot(4));
    CHECK(ui.movie() == names{"Ivy Thorne", "Mela Ross", "Lyra Vale", "Bea Vane"});
    // let go somewhere else: nothing happens
    ui.drag(ui.row_point("Cleo Marsh"), SDL_Point{ui.width / 2, 20});
    CHECK(ui.movie().size() == 4);
}

TEST_CASE("movie maker: the cards are dragged to change the order, or back to the list to take them out") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Mela Ross", "Lyra Vale"});
    ui.press(SDLK_r);
    REQUIRE(ui.movie() == names{"Ivy Thorne", "Mela Ross", "Lyra Vale"});

    // a click selects a card
    ui.click(ui.card_point(1));
    CHECK(ui.screen->selected_slot() == 1);
    CHECK(ui.enabled(ui.screen->remove_button()));

    // the first card, dropped after the last
    ui.drag(ui.card_point(0), ui.before_slot(3));
    CHECK(ui.movie() == names{"Mela Ross", "Lyra Vale", "Ivy Thorne"});
    CHECK(ui.screen->selected_slot() == 2);
    // the last, dropped before the first
    ui.drag(ui.card_point(2), ui.before_slot(0));
    CHECK(ui.movie() == names{"Ivy Thorne", "Mela Ross", "Lyra Vale"});
    // dropped where it is: nothing changes
    ui.drag(ui.card_point(1), SDL_Point{ui.card_point(1).x + 20, ui.card_point(1).y + 30});
    CHECK(ui.movie() == names{"Ivy Thorne", "Mela Ross", "Lyra Vale"});

    // back to the list: out of the movie
    cUIWidget* list = ui.screen->GetWidget(ui.screen->scene_list_id());
    ui.drag(ui.card_point(1), SDL_Point{list->GetXPos() + 100, list->GetYPos() + list->GetHeight() - 40});
    CHECK(ui.movie() == names{"Ivy Thorne", "Lyra Vale"});
    CHECK(ui.list().NumItems() == 4);
}

TEST_CASE("movie maker: the keys and buttons move and take out the selected scene") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Mela Ross", "Lyra Vale"});
    ui.press(SDLK_r);
    ui.screen->select_slot(0);
    CHECK_FALSE(ui.enabled(ui.screen->earlier_button()));
    ui.press(SDLK_RIGHT, KMOD_LSHIFT);
    CHECK(ui.movie() == names{"Mela Ross", "Ivy Thorne", "Lyra Vale"});
    CHECK(ui.screen->selected_slot() == 1);
    ui.click_widget(ui.screen->later_button());
    CHECK(ui.movie() == names{"Mela Ross", "Lyra Vale", "Ivy Thorne"});
    CHECK_FALSE(ui.enabled(ui.screen->later_button()));
    ui.click_widget(ui.screen->earlier_button());
    CHECK(ui.movie() == names{"Mela Ross", "Ivy Thorne", "Lyra Vale"});
    // the arrows alone choose another card
    ui.press(SDLK_LEFT);
    CHECK(ui.screen->selected_slot() == 0);
    // F takes it out; the next one is selected
    ui.press(SDLK_f);
    CHECK(ui.movie() == names{"Ivy Thorne", "Lyra Vale"});
    CHECK(ui.screen->selected_slot() == 0);
    CHECK(ui.list().NumItems() == 4);
}

TEST_CASE("movie maker: a movie has at most five scenes") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Mela Ross", "Lyra Vale", "Ada Quill", "Bea Vane", "Cleo Marsh"});
    ui.press(SDLK_r);
    CHECK(ui.movie().size() == 5);
    CHECK(ui.list().NumItems() == 1);
    CHECK_FALSE(ui.enabled(ui.screen->add_button()));
    // a scene dragged on a full movie stays where it is
    ui.drag(ui.row_point("Cleo Marsh"), ui.before_slot(2));
    CHECK(ui.movie().size() == 5);
    CHECK(ui.list().NumItems() == 1);
}

TEST_CASE("movie maker: the movie is released with its scenes in the timeline's order") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Lyra Vale", "Ada Quill"});
    ui.press(SDLK_r);
    ui.drag(ui.card_point(2), ui.before_slot(0));
    REQUIRE(ui.movie() == names{"Ada Quill", "Ivy Thorne", "Lyra Vale"});
    ui.screen->SetEditBoxText(ui.screen->name_id(), "Night Watch");
    // a name the player typed stays when the scenes change
    ui.select({"Bea Vane"});
    ui.press(SDLK_r);
    CHECK(ui.screen->GetEditBoxText(ui.screen->name_id()) == "Night Watch");
    ui.screen->select_slot(3);
    ui.press(SDLK_f);
    // the second Action scene counts less: the card says so
    ui.save("movie_maker_movie");

    const auto before = g_Game->movie_manager().get_movies().size();
    ui.click_widget(ui.screen->release_button());
    const auto& movies = g_Game->movie_manager().get_movies();
    REQUIRE(movies.size() == before + 1);
    const Movie& movie = movies.back();
    CHECK(movie.Name == "Night Watch");
    REQUIRE(movie.Scenes.size() == 3);
    CHECK(movie.Scenes[0].Actress == "Ada Quill");
    CHECK(movie.Scenes[1].Actress == "Ivy Thorne");
    CHECK(movie.Scenes[2].Actress == "Lyra Vale");
    CHECK(ui.screen->timeline().empty());
    CHECK(ui.list().NumItems() == 3);
    CHECK(ui.scenes().size() == 3);
    CHECK(ui.screen->GetEditBoxText(ui.screen->name_id()).empty());
    CHECK_FALSE(ui.enabled(ui.screen->release_button()));
}

TEST_CASE("movie maker: scrapping scenes keeps the movie's scenes right") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Bea Vane", "Cleo Marsh"});
    ui.press(SDLK_r);
    REQUIRE(ui.movie() == names{"Bea Vane", "Cleo Marsh"});
    ui.select({"Mela Ross", "Ada Quill"});
    ui.click_widget(ui.screen->scrap_button());
    CHECK(ui.scenes().size() == 4);
    CHECK(ui.movie() == names{"Bea Vane", "Cleo Marsh"});
    CHECK(ui.listed() == names{"Ivy Thorne", "Lyra Vale"});
    CHECK(ui.list().NumItems() == 2);
}

TEST_CASE("movie maker: a card's tooltip names the crew and warns about a repeat") {
    sMovieUi ui;
    if (!ui.ok) return;
    ui.select({"Ivy Thorne", "Ada Quill"});
    ui.press(SDLK_r);
    const void* key = nullptr;
    sTooltipContent content;
    SDL_Point second = ui.card_point(1);
    REQUIRE(ui.screen->GetCustomTooltip(second.x, second.y, key, content));
    CHECK(content.title == "Action scene with Ada Quill");
    CHECK(content.body.find("Rowan Hale") != std::string::npos);
    CHECK(content.body.find("counts less") != std::string::npos);
    SDL_Point first = ui.card_point(0);
    REQUIRE(ui.screen->GetCustomTooltip(first.x, first.y, key, content));
    CHECK(content.body.find("counts less") == std::string::npos);
}

TEST_CASE("movie maker: nothing overlaps") {
    struct sSize { int w; int h; const char* theme; };
    for (auto [w, h, theme] : {sSize{1920, 1080, "Default"}, sSize{1366, 768, "Default"}, sSize{1024, 768, "Default"},
                               sSize{1024, 768, "Light-4-3"}}) {
        sMovieUi ui(w, h, theme);
        if (!ui.ok) return;
        INFO(w << "x" << h << " " << theme);
        ui.select({"Ivy Thorne", "Lyra Vale", "Ada Quill"});
        ui.press(SDLK_r);
        ui.draw();
        auto found = ui.widgets();
        CHECK(found.size() > 12);
        for (size_t a = 0; a < found.size(); ++a) {
            for (size_t b = a + 1; b < found.size(); ++b) {
                INFO(found[a].first << " and " << found[b].first);
                CHECK_FALSE(overlap(found[a].second, found[b].second));
            }
            INFO(found[a].first);
            CHECK(inside(SDL_Rect{0, kit_theme().hud_height(), w, h - kit_theme().hud_height()}, found[a].second));
            CHECK_FALSE(overlap(ui.screen->timeline_area(), found[a].second));
        }
        ui.save(std::string("movie_maker_") + std::to_string(w) + "x" + std::to_string(h) + "_" + theme);
    }
}
