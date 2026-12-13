#include "doctest.h"
#include "IGame.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/pregnancy.h"
#include "character/predicates.h"
#include "character/cPlayer.h"
#include "buildings/cDungeon.h"
#include "traits/ITraitsCollection.h"
#include "Constants.h"
#include "cInventory.h"
#include "utils/sPercent.h"
#include <memory>
#include <string>

namespace settings {
    extern const char* USER_HOUSE_PERCENT_SLAVE;
    extern const char* USER_HOUSE_PERCENT_FREE;
    extern const char* USER_ACCOMODATION_SLAVE;
    extern const char* USER_ACCOMODATION_FREE;
    extern const char* PREG_WEEKS_GROW;
}

namespace {
    void ensure_game() {
        if(!g_Game) {
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
    }

    /// A mother with a single girl child that is just about to grow up.
    std::unique_ptr<sGirl> mother_with_grown_daughter(bool players_child, bool slave) {
        auto mom = std::make_unique<sGirl>(true);
        mom->SetName("Test", "", "Mother");
        if (slave) mom->set_slave();
        auto child = std::make_unique<sChild>(players_child, sChild::Girl, 1);
        child->m_Unborn = 0;
        child->m_MultiBirth = 1;
        child->m_GirlsBorn = 1;
        child->m_Sex = sChild::Girl;
        child->m_Age = g_Game->settings().get_integer(settings::PREG_WEEKS_GROW);
        mom->m_Children.push_back(std::move(child));
        return mom;
    }

    int pool_size() {
        int count = 0;
        while (g_Game->girl_pool().GetGirl(count)) ++count;
        return count;
    }

    sGirl& newest_dungeon_girl() {
        auto& girls = g_Game->dungeon().girls();
        REQUIRE(!girls.empty());
        return *girls.back().m_Girl;
    }
}

TEST_CASE("daughter of a free girl and the player") {
    ensure_game();
    g_Game->player().SetSurname("Playersurname");
    auto mom = mother_with_grown_daughter(true, false);
    int before = g_Game->dungeon().GetNumGirls();

    std::string summary;
    handle_children(*mom, summary, true);

    REQUIRE(g_Game->dungeon().GetNumGirls() == before + 1);
    CHECK(mom->m_Children.empty());
    CHECK(!summary.empty());

    auto& daughter = newest_dungeon_girl();
    CHECK(is_your_daughter(daughter));
    CHECK(daughter.age() == 18);
    CHECK(daughter.health() == 100);
    CHECK(daughter.level() == 0);
    CHECK(daughter.Surname() == "Playersurname");
    CHECK(daughter.m_Desc.find("Daughter of Test Mother") != std::string::npos);
    CHECK(daughter.m_DayJob == JOB_INDUNGEON);
    CHECK(daughter.m_NightJob == JOB_INDUNGEON);
    CHECK(!daughter.is_slave());
    CHECK(daughter.house() == g_Game->settings().get_integer(settings::USER_HOUSE_PERCENT_FREE));
    CHECK(daughter.m_AccLevel == g_Game->settings().get_integer(settings::USER_ACCOMODATION_FREE));
}

TEST_CASE("daughter of a slave is a slave") {
    ensure_game();
    g_Game->player().SetSurname("Playersurname");

    for (bool players_child : {true, false}) {
        CAPTURE(players_child);
        auto mom = mother_with_grown_daughter(players_child, true);
        REQUIRE(mom->is_slave());

        std::string summary;
        handle_children(*mom, summary, true);

        auto& daughter = newest_dungeon_girl();
        CHECK(daughter.is_slave());
        CHECK(daughter.house() == g_Game->settings().get_integer(settings::USER_HOUSE_PERCENT_SLAVE));
        CHECK(daughter.m_AccLevel == g_Game->settings().get_integer(settings::USER_ACCOMODATION_SLAVE));
    }
}

TEST_CASE("daughter of a customer is not your daughter") {
    ensure_game();
    // even if her mother is
    auto mom = mother_with_grown_daughter(false, false);
    mom->gain_trait(traits::YOUR_DAUGHTER);
    REQUIRE(is_your_daughter(*mom));

    std::string summary;
    handle_children(*mom, summary, true);

    auto& daughter = newest_dungeon_girl();
    CHECK(!is_your_daughter(daughter));
    CHECK(daughter.age() == 18);
}

TEST_CASE("daughter of a girl that is not controlled by the player can be found again") {
    ensure_game();
    auto mom = mother_with_grown_daughter(false, false);
    int dungeon_before = g_Game->dungeon().GetNumGirls();
    int pool_before = pool_size();

    std::string summary;
    handle_children(*mom, summary, false);

    // she is not sent to the player's dungeon, but is added to the pool
    CHECK(g_Game->dungeon().GetNumGirls() == dungeon_before);
    REQUIRE(pool_size() == pool_before + 1);
    sGirl* daughter = g_Game->girl_pool().GetGirl(pool_before);
    REQUIRE(daughter);
    CHECK(daughter->age() == 18);
    // only unique girls are ever selected from the pool (and returned to it); otherwise she is lost
    CHECK(daughter->IsUnique());
    CHECK(mom->GetEvents().IsEmpty());
}
