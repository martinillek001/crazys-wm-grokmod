/*
 * Tests for the format of save games and the converter of older saves (save_format, SaveFormat.h).
 */

#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <tinyxml2.h>
#include "doctest.h"
#include "SaveFormat.h"
#include "SavesList.h"
#include "InterfaceProcesses.h"
#include "IGame.h"
#include "Revision.h"
#include "cGold.h"
#include "buildings/cBuildingManager.h"
#include "buildings/IBuilding.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    /// The save that Martin made with Velvet Crown 1.0 alpha before saves had a format number: one brothel ("Dira")
    /// and the house, 22 girls in the brothel, 2 in the dungeon. New converter steps are checked against it.
    const char* REFERENCE_SAVE = "src/game/test_data/saves/Dira.gam";

    tinyxml2::XMLElement& make_root(tinyxml2::XMLDocument& doc) {
        auto* root = doc.NewElement("Root");
        doc.InsertEndChild(root);
        return *root;
    }

    /// What the tests compare of a loaded game.
    struct sSnapshot {
        int buildings = 0;
        std::string first_building;
        int girls = 0;
        int gold = 0;
        Date date{0, 0, 0};
        int disposition = 0;
    };

    sSnapshot snapshot(IGame& game) {
        sSnapshot s;
        s.buildings = game.buildings().num_buildings();
        s.first_building = game.buildings().get_building(0).name();
        s.girls = game.buildings().total_girls();
        s.gold = game.gold().ival();
        s.date = game.date();
        s.disposition = game.player().disposition();
        return s;
    }
}

TEST_CASE("the format of a save is its SaveFormat number; saves without one from 7.2.2 are format 0") {
    tinyxml2::XMLDocument doc;
    auto& root = make_root(doc);
    root.SetAttribute("MajorVersion", 7);
    CHECK(save_format::format_of(root) == 0);

    root.SetAttribute("SaveFormat", 1);
    CHECK(save_format::format_of(root) == 1);

    tinyxml2::XMLDocument other;
    auto& unknown = make_root(other);
    unknown.SetAttribute("MajorVersion", 6);
    CHECK(save_format::format_of(unknown) == -1);

    tinyxml2::XMLDocument wrong;
    auto* list = wrong.NewElement("SavesList");
    wrong.InsertEndChild(list);
    list->SetAttribute("SaveFormat", 1);
    CHECK(save_format::format_of(*list) == -1);
}

TEST_CASE("the converter brings an old save to the current format and refuses newer or foreign saves") {
    SUBCASE("an old save is converted") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("MajorVersion", 7);
        auto report = save_format::upgrade(root);
        CHECK(report.From == 0);
        CHECK(report.converted());
        CHECK(save_format::format_of(root) == save_format::CURRENT);
    }
    SUBCASE("a current save stays as it is") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        save_format::stamp(root);
        auto report = save_format::upgrade(root);
        CHECK_FALSE(report.converted());
        CHECK(report.Notes.empty());
    }
    SUBCASE("a save of a newer version is refused") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("SaveFormat", save_format::CURRENT + 1);
        CHECK_THROWS_AS(save_format::upgrade(root), std::runtime_error);
    }
    SUBCASE("something else is refused") {
        tinyxml2::XMLDocument doc;
        auto& root = make_root(doc);
        root.SetAttribute("MajorVersion", 3);
        CHECK_THROWS_AS(save_format::upgrade(root), std::runtime_error);
    }
}

TEST_CASE("a save carries the version of Velvet Crown and the current format") {
    tinyxml2::XMLDocument doc;
    auto& root = make_root(doc);
    save_format::stamp(root);
    CHECK(root.IntAttribute("SaveFormat") == save_format::CURRENT);
    CHECK(root.IntAttribute("MajorVersion") == g_MajorVersion);
    CHECK(root.IntAttribute("MinorVersion") == g_MinorVersion);
    CHECK(std::string(root.Attribute("ApproxRevision")) == VERSION_STRING);
    // the version is Velvet Crown's own, not the 7.2.2 of the WhoreMaster engine it is based on
    CHECK(g_MajorVersion == 1);
}

TEST_CASE("the reference save loads, and saved again it loads the same in the current format") {
    auto previous = std::move(g_Game);

    std::vector<std::string> log;
    auto first = IGame::CreateGame();
    REQUIRE(SavesList::LoadGame(REFERENCE_SAVE, [&](std::string m) { log.push_back(std::move(m)); }, *first));
    CHECK(std::find(log.begin(), log.end(), "Converted a save of an older version") != log.end());

    auto before = snapshot(*first);
    // the brothel, the house and the casino that the converter gave for the girls of the bar and the gambling hall
    CHECK(before.buildings == 3);
    CHECK(before.first_building == "Dira");
    CHECK(before.girls == 22);
    CHECK(before.gold == 5057);
    CHECK(before.date.year == 1209);
    CHECK(before.date.month == 8);
    CHECK(before.date.day == 29);
    CHECK(before.disposition == -27);

    // save it again: the save now has the current format
    const std::string resaved = "saveformat_test_tmp.gam";
    g_Game = std::move(first);
    SaveGameXML(resaved);
    {
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile(resaved.c_str()) == tinyxml2::XML_SUCCESS);
        CHECK(save_format::format_of(*doc.FirstChildElement("Root")) == save_format::CURRENT);
    }

    log.clear();
    auto second = IGame::CreateGame();
    REQUIRE(SavesList::LoadGame(resaved, [&](std::string m) { log.push_back(std::move(m)); }, *second));
    CHECK(std::find(log.begin(), log.end(), "Converted a save of an older version") == log.end());
    auto after = snapshot(*second);
    CHECK(after.buildings == before.buildings);
    CHECK(after.first_building == before.first_building);
    CHECK(after.girls == before.girls);
    CHECK(after.gold == before.gold);
    CHECK(after.date.year == before.date.year);
    CHECK(after.date.month == before.date.month);
    CHECK(after.date.day == before.date.day);
    CHECK(after.disposition == before.disposition);

    std::remove(resaved.c_str());
    g_Game = std::move(previous);
}

TEST_CASE("stage 2a: the converter moves the bar and the gambling hall of the reference save into a free casino") {
    SUBCASE("in the save: new job names, a casino with the girls of the bar and the gambling hall, a note") {
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile(REFERENCE_SAVE) == tinyxml2::XML_SUCCESS);
        auto& root = *doc.FirstChildElement("Root");
        auto report = save_format::upgrade(root);
        // the casino, (stage R2) the class of the brothels and (stage 3a) the rivals on the map
        REQUIRE(report.Notes.size() == 3);
        CHECK(report.Notes.front().find("the Casino") != std::string::npos);
        CHECK(report.Notes[1].find("yours are dives") != std::string::npos);
        CHECK(report.Notes.back().find("brothel street") != std::string::npos);
        CHECK(report.Notes.front().find("Emilie De Rochefort") != std::string::npos);

        auto* buildings = root.FirstChildElement("Buildings");
        REQUIRE(buildings->FirstChildElement("Casino"));
        CHECK_FALSE(buildings->FirstChildElement("Centre"));
        const char* removed[] = {"Hall Whore", "Strip Club Whore", "Strip Club Barmaid", "Strip Club Waitress",
                                 "Strip Club Stripper", "Peep Show"};
        int girls = 0;
        for (auto* building = buildings->FirstChildElement(); building; building = building->NextSiblingElement()) {
            for (auto* girl = building->FirstChildElement("Girls")->FirstChildElement("Girl"); girl;
                 girl = girl->NextSiblingElement("Girl")) {
                ++girls;
                for (const char* job : removed) {
                    CAPTURE(job);
                    CHECK(std::string(girl->Attribute("DayJob")) != job);
                    CHECK(std::string(girl->Attribute("NightJob")) != job);
                    CHECK(std::string(girl->Attribute("YesterDayJob")) != job);
                    CHECK(std::string(girl->Attribute("YesterNightJob")) != job);
                }
            }
        }
        CHECK(girls == 22);
    }

    SUBCASE("in the game: seven girls work in the casino, the rest stays in the brothel on the merged jobs") {
        auto previous = std::move(g_Game);
        auto game = IGame::CreateGame();
        std::vector<std::string> log;
        REQUIRE(SavesList::LoadGame(REFERENCE_SAVE, [&](std::string m) { log.push_back(std::move(m)); }, *game));
        g_Game = std::move(game);

        auto* casino = g_Game->buildings().building_with_type(BuildingType::CASINO);
        auto* brothel = g_Game->buildings().building_with_type(BuildingType::BROTHEL);
        REQUIRE(casino);
        REQUIRE(brothel);
        CHECK(casino->num_girls() == 7);
        CHECK(brothel->num_girls() == 15);
        CHECK(g_Game->buildings().total_girls() == 22);

        auto job_of = [](cBuilding& building, const std::string& name, bool night) {
            const sGirl* girl = building.girls().get_first_girl([&](const sGirl& g) { return g.FullName() == name; });
            REQUIRE(girl);
            return night ? girl->m_NightJob : girl->m_DayJob;
        };
        CHECK(job_of(*casino, "Emilie De Rochefort", false) == JOB_DEALER);
        CHECK(job_of(*casino, "Kurenai Yuhi", true) == JOB_DEALER);
        CHECK(job_of(*casino, "Kae Kuder", false) == JOB_WAITRESS);
        CHECK(job_of(*casino, "Kirishima", false) == JOB_XXXENTERTAINMENT);
        CHECK(job_of(*casino, "Sonoko Suzuki", true) == JOB_SINGER);
        CHECK(job_of(*casino, "Nefertari Vivi", false) == JOB_CASINOSTRIPPER);
        CHECK(job_of(*brothel, "Bonne Jenet", true) == JOB_WHOREBROTHEL);
        CHECK(job_of(*brothel, "Bellows", false) == JOB_WHOREBROTHEL);
        CHECK(job_of(*brothel, "Yuria Misaki", true) == JOB_BROTHELSTRIPPER);
        CHECK(job_of(*brothel, "Alicia Florence", true) == JOB_BROTHELBARMAID);
        CHECK(job_of(*brothel, "Bianca Whitaker", false) == JOB_BROTHELBARMAID);

        // a week runs in the converted game
        CHECK_NOTHROW(g_Game->NextWeek());
        g_Game = std::move(previous);
    }
}

TEST_CASE("stage 2a: an owned community centre is sold for 5000 gold, its counselor goes to the clinic") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="1"><Gold value="100"/><Buildings>
        <Brothel Name="B"><Girls/></Brothel>
        <House Name="H"><Girls/></House>
        <Clinic Name="C"><Girls/></Clinic>
        <Centre Name="Old Centre"><Girls>
            <Girl Name="Ann" DayJob="Counselor" NightJob="Counselor" PrevDayJob="255" PrevNightJob="255"
                  YesterDayJob="Counselor" YesterNightJob="Counselor"><Name Full="Ann Lee"/></Girl>
            <Girl Name="Bea" DayJob="Feed Poor" NightJob="Community Service" PrevDayJob="255" PrevNightJob="255"
                  YesterDayJob="Clean Centre" YesterNightJob="Centre Manager"><Name Full="Bea Moss"/></Girl>
        </Girls></Centre>
    </Buildings></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(save_format::format_of(root) == save_format::CURRENT);

    auto* buildings = root.FirstChildElement("Buildings");
    CHECK_FALSE(buildings->FirstChildElement("Centre"));
    CHECK(root.FirstChildElement("Gold")->DoubleAttribute("value") == doctest::Approx(5100));
    auto* in_clinic = buildings->FirstChildElement("Clinic")->FirstChildElement("Girls")->FirstChildElement("Girl");
    REQUIRE(in_clinic);
    CHECK(std::string(in_clinic->Attribute("Name")) == "Ann");
    CHECK(std::string(in_clinic->Attribute("DayJob")) == "Counselor");
    auto* in_house = buildings->FirstChildElement("House")->FirstChildElement("Girls")->FirstChildElement("Girl");
    REQUIRE(in_house);
    CHECK(std::string(in_house->Attribute("Name")) == "Bea");
    for (const char* attribute : {"DayJob", "NightJob", "YesterDayJob", "YesterNightJob"}) {
        CHECK(std::string(in_house->Attribute(attribute)) == "Free Time");
    }
    // no casino: nobody worked in the bar or the gambling hall
    CHECK_FALSE(buildings->FirstChildElement("Casino"));
    // the centre, (stage R2) the class of the brothels, (stage 3a) the rivals on the map and the household
    REQUIRE(report.Notes.size() == 4);
    CHECK(report.Notes.front().find("5000 gold") != std::string::npos);
    CHECK(report.Notes.front().find("Ann Lee") != std::string::npos);
    CHECK(report.Notes.front().find("Bea Moss moved to your house") != std::string::npos);
}

TEST_CASE("stage 2a: the crafts of the arena and the farm move to a free workshop") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="2"><Buildings>
        <Brothel Name="B"><Girls/></Brothel>
        <Arena Name="A"><Girls>
            <Girl Name="Ann" DayJob="Blacksmith" NightJob="Jeweler" PrevDayJob="255" PrevNightJob="255"
                  YesterDayJob="Blacksmith" YesterNightJob="Fight Beasts"><Name Full="Ann Lee"/></Girl>
            <Girl Name="Bea" DayJob="Fight Beasts" NightJob="Cobbler" PrevDayJob="255" PrevNightJob="255"
                  YesterDayJob="Fight Beasts" YesterNightJob="Cobbler"><Name Full="Bea Moss"/></Girl>
            <Girl Name="Cyd" DayJob="Cage Match" NightJob="Free Time" PrevDayJob="Jeweler" PrevNightJob="255"
                  YesterDayJob="Cage Match" YesterNightJob="Free Time"><Name Full="Cyd Fox"/></Girl>
        </Girls></Arena>
        <Farm Name="F"><Girls>
            <Girl Name="Dot" DayJob="Tailor" NightJob="Cleaning" PrevDayJob="255" PrevNightJob="255"
                  YesterDayJob="Make Items" YesterNightJob="Farmer"><Name Full="Dot Ray"/></Girl>
        </Girls></Farm>
    </Buildings></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(save_format::format_of(root) == save_format::CURRENT);

    auto* buildings = root.FirstChildElement("Buildings");
    auto* workshop = buildings->FirstChildElement("Workshop");
    REQUIRE(workshop);
    CHECK(workshop->IntAttribute("NumRooms") == 20);
    std::vector<std::string> in_workshop;
    for (auto* girl = workshop->FirstChildElement("Girls")->FirstChildElement("Girl"); girl;
         girl = girl->NextSiblingElement("Girl")) {
        in_workshop.emplace_back(girl->Attribute("Name"));
    }
    CHECK(in_workshop == std::vector<std::string>{"Ann", "Dot"});
    auto* ann = workshop->FirstChildElement("Girls")->FirstChildElement("Girl");
    CHECK(std::string(ann->Attribute("DayJob")) == "Blacksmith");
    CHECK(std::string(ann->Attribute("NightJob")) == "Jeweler");
    CHECK(std::string(ann->Attribute("YesterNightJob")) == "Free Time");   // the arena's job is not offered there
    auto* dot = ann->NextSiblingElement("Girl");
    CHECK(std::string(dot->Attribute("DayJob")) == "Tailor");
    CHECK(std::string(dot->Attribute("NightJob")) == "Cleaning");
    CHECK(std::string(dot->Attribute("YesterNightJob")) == "Free Time");

    // Bea fights on her other shift, so she stays in the arena and rests instead of making shoes
    auto* arena_girls = buildings->FirstChildElement("Arena")->FirstChildElement("Girls");
    auto* bea = arena_girls->FirstChildElement("Girl");
    REQUIRE(bea);
    CHECK(std::string(bea->Attribute("Name")) == "Bea");
    CHECK(std::string(bea->Attribute("DayJob")) == "Fight Beasts");
    CHECK(std::string(bea->Attribute("NightJob")) == "Free Time");
    CHECK(std::string(bea->Attribute("YesterNightJob")) == "Free Time");
    // Cyd does not craft now, but she once did: that job is gone
    auto* cyd = bea->NextSiblingElement("Girl");
    REQUIRE(cyd);
    CHECK(std::string(cyd->Attribute("PrevDayJob")) == "Free Time");
    CHECK(std::string(cyd->Attribute("DayJob")) == "Cage Match");

    // the workshop, (stage R2) the class of the brothels, (stage 3a) the rivals on the map and (stage 6b) the
    // workshop's own lot
    REQUIRE(report.Notes.size() == 5);
    CHECK(report.Notes[0].find("Ann Lee and Dot Ray work there now") != std::string::npos);
    CHECK(report.Notes[1].find("Bea Moss has a shift at a craft") != std::string::npos);
    CHECK(report.Notes[2].find("yours are dives") != std::string::npos);
    CHECK(report.Notes[3].find("brothel street") != std::string::npos);
    CHECK(report.Notes[4].find("stands on a new lot") != std::string::npos);
    CHECK(std::string(workshop->Attribute("Lot")) == "workshop");
}

TEST_CASE("stage 2a: a save without crafters gets no workshop") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="2"><Buildings>
        <Arena Name="A"><Girls><Girl Name="Ann" DayJob="Fight Beasts" NightJob="Free Time"/></Girls></Arena>
    </Buildings></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK_FALSE(root.FirstChildElement("Buildings")->FirstChildElement("Workshop"));
    // nothing about a workshop; only the rivals of stage 3a
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes[0].find("brothel street") != std::string::npos);
}
