
#include <string>
#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"
#include "traits/ids.h"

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

    sGirl* load(const std::string& file, const std::string& name) {
        g_Game->girl_pool().LoadGirlsXML("src/game/test_data/girls/" + file, "src/game/test_data/girls",
                                         [](const std::string&) {});
        return find_girl(name);
    }
}

TEST_CASE("the Virgin attribute of a girl file makes the girl a virgin") {
    LoaderGame game;
    // Virgin="1" but no Virgin trait listed
    auto* girl = load("virgin_attr_only.girlsx", "VirginAttrOnly");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));
}

TEST_CASE("Virgin attribute and Virgin trait together make the girl a virgin") {
    LoaderGame game;
    // Kasumi-like: Virgin="1" and <Trait Name="Virgin" />
    auto* girl = load("kasumi_like.girlsx", "KasumiTest");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));
}

TEST_CASE("Virgin=0 overrides a listed Virgin trait") {
    LoaderGame game;
    auto* girl = load("virgin_attr_no.girlsx", "VirginAttrNo");
    REQUIRE(girl != nullptr);
    CHECK(!is_virgin(*girl));
}

TEST_CASE("without a Virgin attribute the Virgin trait decides") {
    LoaderGame game;
    auto* girl = load("virgin_trait_only.girlsx", "VirginTraitOnly");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));

    auto* other = load("virgin_none.girlsx", "VirginNone");
    REQUIRE(other != nullptr);
    CHECK(!is_virgin(*other));
}
