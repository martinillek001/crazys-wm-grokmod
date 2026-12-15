
#include <fstream>
#include <sstream>
#include <string>
#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/cGirlPool.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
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
    CHECK(count_lines(log, "DEBUG", "Can't find stat 'Experience' for girl 'KasumiTest'") >= 1);
    // Missing first/last name and the old "Dependant" spelling are harmless.
    CHECK(count_lines(log, "WARNING", "Girl file for 'KasumiTest' does not specify first and last name") == 0);
    CHECK(count_lines(log, "DEBUG", "Girl file for 'KasumiTest' does not specify first and last name") >= 1);
    CHECK(count_lines(log, "WARNING", "Found misspelled trait \`Dependant\` for girl KasumiTest") == 0);
    CHECK(count_lines(log, "DEBUG", "Found misspelled trait \`Dependant\` for girl KasumiTest") >= 1);
    // Empty trait-modifier blocks and obsolete stats of random girl files.
    CHECK(count_lines(log, "WARNING", "Did not find any <Trait> element for modifier") == 0);
    CHECK(count_lines(log, "DEBUG", "Did not find any <Trait> element for modifier") >= 1);
}
