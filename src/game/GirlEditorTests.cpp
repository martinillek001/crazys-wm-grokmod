// Girls made by the editor of girl files (Docs&Tools/GirlEditor) are read here by the game itself. The files come from
// tests/export_samples.js there. GIRL_EDITOR_FILES may name another folder with more of them.
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "Constants.h"
#include "cRandomGirl.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/cGirlPool.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitsManager.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    struct EditorGame {
        EditorGame() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
        ~EditorGame() { g_Game = std::move(previous); }
        std::unique_ptr<IGame> previous;
    };

    std::string folder() {
        const char* other = std::getenv("GIRL_EDITOR_FILES");
        return other ? other : "src/game/test_data/girl_editor";
    }

    /// The warnings and errors in the log. The lists of names are not loaded in the tests, which has nothing to do with the files.
    int complaints() {
        std::ifstream log("gamelog.txt");
        int count = 0;
        for (std::string line; std::getline(log, line);) {
            if (line.find("cNameList") != std::string::npos) continue;
            if (line.rfind("WARNING", 0) == 0 || line.rfind("ERROR", 0) == 0) ++count;
        }
        return count;
    }

    std::map<std::string, sGirl*> girls_by_file_name() {
        std::map<std::string, sGirl*> result;
        for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) result[girl->m_FileName] = girl;
        return result;
    }
}

TEST_CASE("unique girls made by the editor load as the editor shows them") {
    EditorGame game;
    int errors = 0;
    const int before = complaints();
    g_Game->girl_pool().LoadGirlsXML(folder() + "/generated.girlsx", folder(), [&](const std::string&) { ++errors; });
    CHECK(errors == 0);
    CHECK(complaints() == before);

    auto girls = girls_by_file_name();
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.LoadFile((folder() + "/generated.girlsx").c_str()) == tinyxml2::XML_SUCCESS);
    int count = 0;
    for (auto* el = doc.RootElement()->FirstChildElement("Girl"); el; el = el->NextSiblingElement("Girl")) {
        const std::string name = el->Attribute("Name");
        CAPTURE(name);
        REQUIRE(girls.count(name) == 1);
        auto& girl = *girls[name];
        ++count;
        CHECK(girl.FullName() == name);
        CHECK(girl.m_Desc == el->Attribute("Desc"));
        CHECK(!girl.is_dead());
        CHECK(girl.age() >= 18);
        for (auto stat : StatsRange) CHECK(girl.get_base_stat(stat) == el->IntAttribute(get_stat_name(stat), -1000));
        for (auto skill : SkillsRange) CHECK(girl.get_base_skill(skill) == el->IntAttribute(get_skill_name(skill), -1000));
        for (auto* trait = el->FirstChildElement("Trait"); trait; trait = trait->NextSiblingElement("Trait"))
            CHECK(girl.has_active_trait(trait->Attribute("Name")));
        const std::string status = el->Attribute("Status") ? el->Attribute("Status") : "";
        CHECK(girl.is_slave() == (status == "Slave"));
        CHECK(girl.has_status(STATUS_ARENA) == (status == "Arena"));
        CHECK(girl.has_status(STATUS_CATACOMBS) == (status == "Catacombs"));
    }
    CHECK(count >= 12);

    // the numbers with the effects of the traits
    std::ifstream expected(folder() + "/generated.expected.txt");
    int numbers = 0;
    for (std::string line; std::getline(expected, line); ++numbers) {
        std::istringstream parts(line);
        std::string name, attribute, value;
        std::getline(parts, name, '|');
        std::getline(parts, attribute, '|');
        std::getline(parts, value, '|');
        CAPTURE(line);
        REQUIRE(girls.count(name) == 1);
        const auto id = get_stat_skill_id(attribute);
        const int real = id.index() == 0 ? girls[name]->get_stat(std::get<STATS>(id)) : girls[name]->get_skill(std::get<SKILLS>(id));
        CHECK(real == std::stoi(value));
    }
    CHECK(numbers == count * (NUM_STATS + NUM_SKILLS));
}

TEST_CASE("random girls made by the editor are rolled within their ranges") {
    EditorGame game;
    cRandomGirls types;
    int errors = 0;
    const int before = complaints();
    types.load_from_file(folder() + "/generated.rgirlsx", folder(), [&](const std::string&) { ++errors; });
    CHECK(errors == 0);

    tinyxml2::XMLDocument doc;
    REQUIRE(doc.LoadFile((folder() + "/generated.rgirlsx").c_str()) == tinyxml2::XML_SUCCESS);
    int count = 0;
    for (auto* el = doc.RootElement()->FirstChildElement("Girl"); el; el = el->NextSiblingElement("Girl")) {
        const std::string name = el->Attribute("Name");
        CAPTURE(name);
        ++count;
        for (int i = 0; i < 10; ++i) {
            auto girl = types.spawn(SpawnReason::RECRUITED, -1, name);
            REQUIRE(girl);
            CHECK(!girl->is_dead());
            CHECK(girl->age() >= 18);
            for (auto* child = el->FirstChildElement(); child; child = child->NextSiblingElement()) {
                const std::string tag = child->Name();
                if (tag != "Stat" && tag != "Skill") {
                    if (tag == "Trait") CHECK_NOTHROW(g_Game->traits().lookup(child->Attribute("Name")));
                    if (tag == "Trait" && child->IntAttribute("Percent") == 100) CHECK(girl->raw_traits().has_active_trait(child->Attribute("Name")));
                    continue;
                }
                const auto id = get_stat_skill_id(child->Attribute("Name"));
                const int value = id.index() == 0 ? girl->get_base_stat(std::get<STATS>(id)) : girl->get_base_skill(std::get<SKILLS>(id));
                const std::string attribute = child->Attribute("Name");
                CAPTURE(attribute);
                const int min = child->IntAttribute("Min"), max = child->IntAttribute("Max");
                CHECK(value >= min);
                // cRng::in_range gives one more than asked for if the range goes from below zero to above it
                CHECK(value <= (min < 0 && max >= 0 ? max + 1 : max));
            }
        }
    }
    CHECK(count >= 4);
    CHECK(complaints() == before);
}
