// The repairs of the girl files: where a random girl of the newer format appears, ranges that are the wrong way around,
// and traits that exclude each other.
#include <map>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitsManager.h"
#include "traits/ids.h"

extern std::unique_ptr<IGame> g_Game;

namespace {
    const std::string DATA = "src/game/test_data/girls";

    struct FilesGame {
        FilesGame() {
            previous = std::move(g_Game);
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
        ~FilesGame() { g_Game = std::move(previous); }
        std::unique_ptr<IGame> previous;
    };

    void load_random(const std::string& path, const std::string& folder) {
        int errors = 0;
        g_Game->girl_pool().LoadRandomGirl(path, folder, [&](const std::string&) { ++errors; });
        CHECK(errors == 0);
    }

    std::map<std::string, int> spawn(SpawnReason reason, int count) {
        std::map<std::string, int> result;
        for (int i = 0; i < count; ++i) ++result[g_Game->CreateRandomGirl(reason)->m_FileName];
        return result;
    }

    bool born_dormant(sGirl& girl, const char* trait) {
        return girl.raw_traits().has_inherent_trait(trait) == ITraitsCollection::TRAIT_INACTIVE;
    }
}

TEST_CASE("a random girl of the newer format appears where her file says") {
    FilesGame game;
    load_random(DATA + "/version1_random.rgirlsx", DATA);

    // her weight is far above all the others together
    auto market = spawn(SpawnReason::SLAVE_MARKET, 100);
    CHECK(market["SpawnMarketTest"] >= 95);
    CHECK(market["SpawnNowhereTest"] == 0);
    // nowhere else
    CHECK(spawn(SpawnReason::RECRUITED, 300)["SpawnMarketTest"] == 0);
    CHECK(spawn(SpawnReason::CATACOMBS, 100)["SpawnMarketTest"] == 0);
}

TEST_CASE("a random girl of the newer format without a place appears like one of the old format") {
    FilesGame game;
    load_random(DATA + "/version1_random.rgirlsx", DATA);
    // one of about 70 with the same weight: the chance to miss her is below one in a billion
    CHECK(spawn(SpawnReason::RECRUITED, 2000)["SpawnUnsaidTest"] > 0);
    CHECK(spawn(SpawnReason::CATACOMBS, 100)["SpawnUnsaidTest"] == 0);
}

TEST_CASE("a range that is the wrong way around is still a range") {
    FilesGame game;
    load_random(DATA + "/swapped_range.rgirlsx", DATA);
    int seen = 0;
    for (int i = 0; i < 100; ++i) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::CLINIC);
        if (girl->m_FileName != "SwappedRangeTest") continue;
        ++seen;
        CHECK(girl->get_base_stat(STAT_AGE) >= 30);
        CHECK(girl->get_base_stat(STAT_AGE) <= 40);
        CHECK(girl->get_base_skill(SKILL_FARMING) >= 50);
        CHECK(girl->get_base_skill(SKILL_FARMING) <= 60);
        CHECK(girl->m_Money >= 1100);
        CHECK(girl->m_Money <= 1200);
    }
    CHECK(seen >= 95);
}

TEST_CASE("no range in the random girl files of the game is the wrong way around") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.LoadFile("Resources/Characters/randoms.rgirlsx") == tinyxml2::XML_SUCCESS);
    int demons = 0;
    for (auto* girl = doc.RootElement()->FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
        const std::string name = girl->Attribute("Name");
        for (auto* el = girl->FirstChildElement(); el; el = el->NextSiblingElement()) {
            if (!el->Attribute("Min") || !el->Attribute("Max")) continue;
            CAPTURE(name);
            CAPTURE(el->GetLineNum());
            CHECK(el->IntAttribute("Min") <= el->IntAttribute("Max"));
        }
        if (name == "Demon Girl3") ++demons;
    }
    CHECK(demons == 1);
}

TEST_CASE("every trait that a trait excludes exists") {
    FilesGame game;
    g_Game->traits().iterate([](const ITraitSpec& trait) {
        for (const auto& excluded : trait.exclusions()) {
            CAPTURE(trait.name());
            CAPTURE(excluded);
            const ITraitSpec* other = nullptr;
            CHECK_NOTHROW(other = g_Game->traits().lookup(excluded.c_str()));
            // `update` compares the names letter by letter
            if (other) CHECK(other->name() == excluded);
            CHECK(trait.excludes(excluded));
            CHECK(excluded != trait.name());
        }
    });
    CHECK(g_Game->traits().lookup("Tough")->excludes("fragile"));
    CHECK(!g_Game->traits().lookup("Tough")->excludes("Cute"));
    CHECK(g_Game->traits().lookup("Cow Tits")->excludes("Dry Milk"));
}

TEST_CASE("a new trait takes the place of the ones it excludes") {
    FilesGame game;
    sGirl girl(false);

    SUBCASE("a gained one is gone for good") {
        CHECK(girl.gain_trait(traits::TOUGH));
        CHECK(girl.gain_trait(traits::FRAGILE));
        CHECK(girl.has_active_trait(traits::FRAGILE));
        CHECK(!girl.has_active_trait(traits::TOUGH));
        CHECK(girl.lose_trait(traits::FRAGILE));
        CHECK(!girl.has_active_trait(traits::TOUGH));
    }
    SUBCASE("an inborn one only sleeps") {
        girl.raw_traits().add_inherent_trait(traits::TOUGH);
        girl.raw_traits().update();
        CHECK(girl.gain_trait(traits::FRAGILE));
        CHECK(girl.has_active_trait(traits::FRAGILE));
        CHECK(!girl.has_active_trait(traits::TOUGH));
        CHECK(born_dormant(girl, traits::TOUGH));
    }
    SUBCASE("several at once") {
        // two gained ones in a row, and the last in the list, both have to go
        girl.gain_trait("Fearless");
        girl.gain_trait("Aggressive");
        girl.gain_trait("Audacity");
        CHECK(girl.gain_trait(traits::MEEK));
        CHECK(girl.has_active_trait(traits::MEEK));
        CHECK(!girl.any_active_trait({"Fearless", "Aggressive", "Audacity"}));
        CHECK(girl.raw_traits().get_trait_info().size() == 1);
    }
    SUBCASE("others stay") {
        girl.gain_trait("Cute");
        girl.gain_trait(traits::TOUGH);
        girl.gain_trait(traits::FRAGILE);
        CHECK(girl.has_active_trait("Cute"));
    }
}

TEST_CASE("of traits that exclude each other in a girl file the first one counts, as before") {
    FilesGame game;
    g_Game->girl_pool().LoadGirlsXML(DATA + "/exclusive_traits.girlsx", DATA, [](const std::string&) {});
    sGirl* unique = nullptr;
    for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) {
        if (girl->m_FileName == "ExclusiveTraitsTest") unique = girl;
    }
    REQUIRE(unique != nullptr);

    load_random(DATA + "/version1_random.rgirlsx", DATA);
    std::shared_ptr<sGirl> random;
    for (int i = 0; i < 100 && !random; ++i) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        if (girl->m_FileName == "SpawnMarketTest") random = girl;
    }
    REQUIRE(random);

    for (sGirl* girl : {unique, random.get()}) {
        CHECK(girl->has_active_trait(traits::TOUGH));
        CHECK(girl->has_active_trait("Cute"));
        CHECK(!girl->has_active_trait(traits::FRAGILE));
        CHECK(born_dormant(*girl, traits::FRAGILE));
    }
}

TEST_CASE("an old save with traits that exclude each other keeps the one that had an effect") {
    FilesGame game;
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Traits>
        <Trait Name="Optimist" Active="true" Type="Inherent"/>
        <Trait Name="Tough" Active="true" Type="Permanent"/>
        <Trait Name="Fragile" Active="true" Type="Permanent"/>
        <Trait Name="Pessimist" Active="true" Type="Permanent"/>
    </Traits>)") == tinyxml2::XML_SUCCESS);
    sGirl girl(false);
    girl.raw_traits().load_from_xml(*doc.RootElement());
    CHECK(girl.has_active_trait(traits::TOUGH));
    CHECK(!girl.has_active_trait(traits::FRAGILE));
    CHECK(girl.has_active_trait(traits::PESSIMIST));
    CHECK(!girl.has_active_trait(traits::OPTIMIST));

    // gained again, the one without an effect takes over at last
    CHECK(girl.gain_trait(traits::FRAGILE));
    CHECK(girl.has_active_trait(traits::FRAGILE));
    CHECK(!girl.has_active_trait(traits::TOUGH));
}
