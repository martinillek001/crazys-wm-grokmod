/*
 * Tests for the fixes of stage 1 of the rebuild (see CHANGES.md): money that was charged twice or never, the town
 * prison, the time bonus of objectives.
 */

#include <memory>
#include <string>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "PrisonActions.h"
#include "cGold.h"
#include "cGirls.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "buildings/cDungeon.h"

namespace {
    std::shared_ptr<sGirl> prisoner() {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        g_Game->girl_pool().TakeGirl(girl.get());
        return girl;
    }
}

TEST_CASE("buying a girl out of the town prison is paid once") {
    test_game::sHeadlessGame game;
    auto girl = prisoner();
    sGirl* inmate = girl.get();
    g_Game->GetPrison().AddGirl(girl);

    const int cost = prison::release_cost(*inmate);
    REQUIRE(cost > 0);
    g_Game->gold().misc_credit(cost + 1000 - g_Game->gold().ival());
    REQUIRE(g_Game->gold().ival() == cost + 1000);

    REQUIRE(prison::buy_release(*inmate, *game.brothel));
    CHECK(g_Game->GetPrison().num() == 0);
    CHECK(game.brothel->num_girls() == 1);
    CHECK(g_Game->gold().ival() == 1000);
    // the end of the week must not charge her release a second time
    g_Game->gold().week_end();
    CHECK(g_Game->gold().ival() == 1000);
}

TEST_CASE("a prisoner the player cannot afford stays in prison") {
    test_game::sHeadlessGame game;
    auto girl = prisoner();
    sGirl* inmate = girl.get();
    g_Game->GetPrison().AddGirl(girl);
    g_Game->gold().misc_credit(-g_Game->gold().ival());

    CHECK_FALSE(prison::buy_release(*inmate, *game.brothel));
    CHECK(g_Game->GetPrison().num() == 1);
    CHECK(g_Game->gold().ival() == 0);
}

TEST_CASE("the player is told when the town lets a prisoner go") {
    test_game::sHeadlessGame game;
    g_Game->GetPrison().AddGirl(prisoner());
    // 10% a week; after 300 weeks the chance that she is still there is below 1e-13
    for (int week = 0; week < 300 && g_Game->GetPrison().num() > 0; ++week) {
        prison::weekly_release();
    }
    REQUIRE(g_Game->GetPrison().num() == 0);
    CHECK(game.sink->has_message_containing("was let go from the town prison"));
}
