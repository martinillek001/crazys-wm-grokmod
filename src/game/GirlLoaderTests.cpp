
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "traits/ids.h"
#include "character/predicates.h"
#include "images/sImageSpec.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "images/ids.h"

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

    std::vector<std::string> load(const std::string& file) {
        std::vector<std::string> errors;
        g_Game->girl_pool().LoadGirlsXML("src/game/test_data/girls/" + file, "src/game/test_data/girls",
                                         [&](const std::string& e) { errors.push_back(e); });
        return errors;
    }
    sGirl* load_named(const std::string& file, const std::string& name) {
        load(file);
        return find_girl(name);
    }
}

TEST_CASE("a Kasumi-like girl file loads with its known traits") {
    LoaderGame game;
    auto errors = load("kasumi_like.girlsx");
    CHECK(errors.empty());
    auto* girl = find_girl("KasumiTest");
    REQUIRE(girl != nullptr);
    CHECK(girl->has_active_trait(traits::DEPENDENT));   // written as "Dependant"
    CHECK(girl->has_active_trait("Cute"));
    CHECK(girl->has_active_trait(traits::VIRGIN));
}

TEST_CASE("the misspelled trait Incorporial is read as Incorporeal") {
    LoaderGame game;
    auto errors = load("incorporial.girlsx");
    CHECK(errors.empty());
    auto* girl = find_girl("IncorporialTest");
    REQUIRE(girl != nullptr);
    CHECK(girl->has_active_trait(traits::INCORPOREAL));
    CHECK(girl->has_active_trait("Cute"));
}

TEST_CASE("an unknown trait is skipped and the girl is still loaded") {
    LoaderGame game;
    auto errors = load("unknown_trait.girlsx");
    CHECK(errors.empty());
    auto* girl = find_girl("UnknownTraitTest");
    REQUIRE(girl != nullptr);
    CHECK(girl->has_active_trait("Cute"));
    CHECK(girl->has_active_trait(traits::DEPENDENT));
    CHECK(!girl->has_active_trait("Nervous"));
}

TEST_CASE("random girl templates accept Incorporial and skip unknown traits") {
    LoaderGame game;
    std::vector<std::string> errors;
    g_Game->girl_pool().LoadRandomGirl("src/game/test_data/girls/incorporial_random.rgirlsx",
                                       "src/game/test_data/girls",
                                       [&](const std::string& e) { errors.push_back(e); });
    CHECK(errors.empty());
    // Spawning must not fail because of the unknown trait, whichever template is chosen.
    int incorporeal = 0;
    for (int i = 0; i < 300; ++i) {
        std::shared_ptr<sGirl> girl;
        CHECK_NOTHROW(girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20));
        if (girl && girl->m_FileName == "IncorporialRandomTest") {
            ++incorporeal;
            CHECK(girl->has_active_trait(traits::INCORPOREAL));
        }
    }
    MESSAGE("spawned IncorporialRandomTest ", incorporeal, " times");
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

TEST_CASE("the Mistress job loads from Mistress.xml") {
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->NewGame([](std::string) {});

    const IGenericJob* job = g_Game->job_manager().get_job(JOB_MISTRESS);
    REQUIRE(job != nullptr);
    const auto& info = job->get_info();
    // A job whose XML failed to load is replaced by an empty placeholder without a name.
    CHECK(info.ShortName == "Msts");
    CHECK(info.Title == "Mistress");
    CHECK(info.DefaultImage == sImagePreset(EImageBaseType::DOM));

    g_Game = std::move(previous);
}

TEST_CASE("the Virgin attribute of a girl file makes the girl a virgin") {
    LoaderGame game;
    // Virgin="1" but no Virgin trait listed
    auto* girl = load_named("virgin_attr_only.girlsx", "VirginAttrOnly");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));
}

TEST_CASE("Virgin attribute and Virgin trait together make the girl a virgin") {
    LoaderGame game;
    // Kasumi-like: Virgin="1" and <Trait Name="Virgin" />
    auto* girl = load_named("kasumi_like.girlsx", "KasumiTest");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));
}

TEST_CASE("Virgin=0 overrides a listed Virgin trait") {
    LoaderGame game;
    auto* girl = load_named("virgin_attr_no.girlsx", "VirginAttrNo");
    REQUIRE(girl != nullptr);
    CHECK(!is_virgin(*girl));
}

TEST_CASE("without a Virgin attribute the Virgin trait decides") {
    LoaderGame game;
    auto* girl = load_named("virgin_trait_only.girlsx", "VirginTraitOnly");
    REQUIRE(girl != nullptr);
    CHECK(is_virgin(*girl));

    auto* other = load_named("virgin_none.girlsx", "VirginNone");
    REQUIRE(other != nullptr);
    CHECK(!is_virgin(*other));
}

namespace lognoise {
    std::string read_log() {
        std::ifstream in("gamelog.txt");
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    // Counts lines that contain needle and start with the given level.
    int count_lines(const std::string& log, const std::string& level, const std::string& needle) {
        int n = 0;
        std::istringstream in(log);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind(level, 0) == 0 && line.find(needle) != std::string::npos) ++n;
        }
        return n;
    }
}

using namespace lognoise;
TEST_CASE("harmless messages while loading Kasumi-like girl files are logged as DEBUG") {
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->NewGame([](std::string) {});
    g_Game->girl_pool().LoadGirlsXML("src/game/test_data/girls/kasumi_like.girlsx", "src/game/test_data/girls",
                                     [](const std::string&) {});
    g_Game = std::move(previous);

    std::string log = read_log();
    // Missing optional stats of old girl files: default is used, so this is not an error.
    CHECK(count_lines(log, "ERROR", "Can't find stat 'Lust' for girl 'KasumiTest'") == 0);
    CHECK(count_lines(log, "DEBUG", "Can't find stat 'Lust' for girl 'KasumiTest'") >= 1);
    // The file stores experience as "Exp"; since Exp is read as Experience, it is no longer reported missing.
    CHECK(count_lines(log, "DEBUG", "Can't find stat 'Experience' for girl 'KasumiTest'") == 0);
    CHECK(count_lines(log, "ERROR", "Can't find stat 'Experience' for girl 'KasumiTest'") == 0);
    // Missing first/last name and the old "Dependant" spelling are harmless.
    CHECK(count_lines(log, "WARNING", "Girl file for 'KasumiTest' does not specify first and last name") == 0);
    CHECK(count_lines(log, "DEBUG", "Girl file for 'KasumiTest' does not specify first and last name") >= 1);
    CHECK(count_lines(log, "WARNING", "Found misspelled trait \`Dependant\` for girl KasumiTest") == 0);
    CHECK(count_lines(log, "DEBUG", "Found misspelled trait \`Dependant\` for girl KasumiTest") >= 1);
    // Empty trait-modifier blocks and obsolete stats of random girl files.
    CHECK(count_lines(log, "WARNING", "Did not find any <Trait> element for modifier") == 0);
    CHECK(count_lines(log, "DEBUG", "Did not find any <Trait> element for modifier") >= 1);
}
