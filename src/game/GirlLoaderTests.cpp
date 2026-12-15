
#include <string>
#include <vector>
#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    struct LoaderGame {
        LoaderGame() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
        ~LoaderGame() { g_Game = std::move(previous); }
        std::unique_ptr<IGame> previous;
    };

    sGirl* find_girl(const std::string& file_name) {
        for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) {
            if (girl->m_FileName == file_name) return girl;
        }
        return nullptr;
    }

    void load(const std::string& file) {
        g_Game->girl_pool().LoadGirlsXML("src/game/test_data/girls/" + file, "src/game/test_data/girls",
                                         [](const std::string&) {});
    }
}

TEST_CASE("girl files can store experience as the old Exp attribute") {
    LoaderGame game;
    load("exp_old.girlsx");
    auto* girl = find_girl("ExpOldTest");
    REQUIRE(girl != nullptr);
    CHECK(girl->exp() == 321);
}

TEST_CASE("girl files can store experience as the Experience attribute") {
    LoaderGame game;
    load("exp_new.girlsx");
    auto* girl = find_girl("ExpNewTest");
    REQUIRE(girl != nullptr);
    CHECK(girl->exp() == 654);
}
