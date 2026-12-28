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
#include <vector>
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

    /// The template of a daughter is random. A girl of an ageless race (an Asari, say) stays 100, which the game shows as
    /// an unknown age, see sGirl::set_stat.
    bool just_of_age(const sGirl& girl) { return girl.age() == 18 || girl.age() == 100; }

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
    CHECK(just_of_age(daughter));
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
    CHECK(just_of_age(daughter));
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
    CHECK(just_of_age(*daughter));
    // only unique girls are ever selected from the pool (and returned to it); otherwise she is lost
    CHECK(daughter->IsUnique());
    CHECK(mom->GetEvents().IsEmpty());
}

TEST_CASE("unique daughters of the player can be picked by human or monster") {
    ensure_game();
    auto& pool = g_Game->girl_pool();
    auto make = [](const char* name, bool monster) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Daughter");
        girl->raw_traits().add_inherent_trait(traits::YOUR_DAUGHTER);
        girl->raw_traits().update();
        if (monster) girl->set_status(STATUS_CATACOMBS);
        girl->SetUnique(true);
        return girl;
    };
    auto human = make("Human", false);
    auto monster = make("Monster", true);
    REQUIRE(is_your_daughter(*human));
    REQUIRE(human->is_human());
    REQUIRE(monster->is_monster());
    // put away daughters that other tests may have left in the pool
    std::vector<std::shared_ptr<sGirl>> stash;
    while (auto other = pool.GetUniqueYourDaughterGirl(-1)) stash.push_back(std::move(other));
    int before = pool.GetNumYourDaughterGirls();
    REQUIRE(before == 0);
    pool.AddGirl(human);
    pool.AddGirl(monster);
    REQUIRE(pool.GetNumYourDaughterGirls() == before + 2);

    // 0 asks for a human daughter, 1 for a monster daughter. The documentation used to say the opposite.
    for (int i = 0; i < 20; ++i) {
        auto picked = pool.GetUniqueYourDaughterGirl(1);
        REQUIRE(picked);
        if (picked == monster) {
            pool.AddGirl(picked);
            continue;
        }
        pool.AddGirl(picked);
        FAIL("a human girl was returned when a monster was requested");
    }
    for (int i = 0; i < 20; ++i) {
        auto picked = pool.GetUniqueYourDaughterGirl(0);
        REQUIRE(picked);
        CHECK(picked == human);
        pool.AddGirl(picked);
    }
    // -1 takes any of them
    auto any = pool.GetUniqueYourDaughterGirl(-1);
    REQUIRE(any);
    CHECK((any == human || any == monster));

    // clean up for the other tests
    while (auto rest = pool.GetUniqueYourDaughterGirl(-1)) {
        if (rest != human && rest != monster) FAIL("unexpected girl");
    }
    CHECK(pool.GetNumYourDaughterGirls() == 0);
    for (auto& girl : stash) pool.AddGirl(std::move(girl));
}
