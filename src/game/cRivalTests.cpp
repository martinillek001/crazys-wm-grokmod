/*
* Copyright 2009, 2010, The Pink Petal Development Team.
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*/

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "cRival.h"
#include "cRng.h"
#include "utils/streaming_random_selection.hpp"

namespace {
    /// Adds a rival with the given number of girls and returns a pointer to it. Stage 3a: every rival has one
    /// brothel, and the sabotage goes after the rival with the most girls (before, the most brothels). Stage 5b: the
    /// girls are real girls, so the test needs a game (test_game::sHeadlessGame).
    cRival* add_rival(cRivalManager& mgr, int girls) {
        return &mgr.CreateRival(establishment::EClass::DIVE, "brothel_2", /*gold*/ 5000, /*gangs*/ 3, girls,
                                /*businesses*/ 0);
    }
}

TEST_CASE("GetRandomRivalToSabotage returns nullptr without rivals") {
    cRivalManager mgr;
    REQUIRE(mgr.GetNumRivals() == 0);
    CHECK(mgr.GetRandomRivalToSabotage() == nullptr);
}

TEST_CASE("GetRandomRivalToSabotage returns the only rival") {
    test_game::sHeadlessGame game;
    cRivalManager mgr;
    cRival* only = add_rival(mgr, 2);
    CHECK(mgr.GetRandomRivalToSabotage() == only);

    // even a single rival without girls is still the target (original behaviour)
    cRivalManager mgr2;
    cRival* broke = add_rival(mgr2, 0);
    CHECK(mgr2.GetRandomRivalToSabotage() == broke);
}

TEST_CASE("GetRandomRivalToSabotage picks the rival with the most girls") {
    test_game::sHeadlessGame game;
    for (int pos = 0; pos < 4; ++pos) {
        CAPTURE(pos);
        cRivalManager mgr;
        cRival* rivals[4];
        for (int i = 0; i < 4; ++i) {
            rivals[i] = add_rival(mgr, i == pos ? 5 : 1 + i % 3);
        }
        // the strongest rival is found no matter where it is in the list (first, middle or last)
        for (int rep = 0; rep < 50; ++rep) {
            CHECK(mgr.GetRandomRivalToSabotage() == rivals[pos]);
        }
    }
}

TEST_CASE("GetRandomRivalToSabotage never picks a rival with fewer girls") {
    test_game::sHeadlessGame game;
    cRivalManager mgr;
    cRival* weak   = add_rival(mgr, 0);
    cRival* strong = add_rival(mgr, 4);
    cRival* medium = add_rival(mgr, 3);
    cRival* target = mgr.GetRandomRivalToSabotage();
    CHECK(target == strong);
    CHECK(target != weak);
    CHECK(target != medium);

    // rivals that lost all their girls but still exist are only targeted if nobody has more
    cRivalManager mgr2;
    cRival* a = add_rival(mgr2, 0);
    cRival* b = add_rival(mgr2, 0);
    CHECK(mgr2.GetRandomRivalToSabotage() == a);
    mgr2.add_new_girls(*b, 1);
    CHECK(mgr2.GetRandomRivalToSabotage() == b);
}

TEST_CASE("GetRandomRivalToSabotage is deterministic and keeps the first rival on ties") {
    test_game::sHeadlessGame game;
    cRivalManager mgr;
    cRival* first  = add_rival(mgr, 2);
    cRival* second = add_rival(mgr, 6);
    cRival* third  = add_rival(mgr, 6);
    cRival* fourth = add_rival(mgr, 1);
    for (int rep = 0; rep < 100; ++rep) {
        CHECK(mgr.GetRandomRivalToSabotage() == second);
    }
    mgr.lose_girls(*second, 4);
    mgr.lose_girls(*third, 4);
    // all equal now: the first rival in the list wins, as in the original implementation
    CHECK(mgr.GetRandomRivalToSabotage() == first);
    (void)fourth;
}

TEST_CASE("stage 3a: GetRandomRivalToSabotage goes after the rival at war, whatever the others have") {
    test_game::sHeadlessGame game;
    cRivalManager mgr;
    cRival* weak = add_rival(mgr, 1);
    cRival* strong = add_rival(mgr, 20);
    CHECK(mgr.GetRandomRivalToSabotage() == strong);
    mgr.declare_war(*weak);
    CHECK(mgr.enemy() == weak);
    CHECK(mgr.GetRandomRivalToSabotage() == weak);
    // one war at a time: a new war ends the old one
    mgr.declare_war(*strong);
    CHECK(mgr.enemy() == strong);
    CHECK_FALSE(weak->at_war());
    mgr.make_peace();
    CHECK(mgr.enemy() == nullptr);
    CHECK(mgr.GetRandomRivalToSabotage() == strong);
}

TEST_CASE("percent(double) succeeds for exactly p * 1000 of 100000 rolls") {
    // every roll succeeds for 100%, and none for 0%
    CHECK(cRng::percent_roll(0, 100.0));
    CHECK(cRng::percent_roll(99999, 100.0));
    CHECK(!cRng::percent_roll(0, 0.0));
    // 0.001% is one roll in 100000
    CHECK(cRng::percent_roll(0, 0.001));
    CHECK(!cRng::percent_roll(1, 0.001));
    // 50% is half of the rolls
    int count = 0;
    for(int roll = 0; roll < 100000; ++roll) {
        if(cRng::percent_roll(roll, 50.0)) ++count;
    }
    CHECK(count == 50000);
    CHECK(cRng::percent_roll(49999, 50.0));
    CHECK(!cRng::percent_roll(50000, 50.0));
}

TEST_CASE("RandomSelector always selects something if there is a candidate") {
    // the first candidate has a chance of 100% to be selected; this failed one time in 100000
    int dummy = 0;
    int misses = 0;
    for(int i = 0; i < 500000; ++i) {
        RandomSelector<int> selector;
        selector.process(&dummy);
        if(selector.selection() != &dummy) ++misses;
    }
    CHECK(misses == 0);
}

TEST_CASE("GetRandomRivalWithGangs and GetRandomRivalWithBusinesses find the only candidate") {
    test_game::sHeadlessGame game;
    cRivalManager mgr;
    cRival* none = add_rival(mgr, 1);
    none->m_NumGangs = 0;
    none->m_Businesses = districts::Counts{};
    cRival* only = add_rival(mgr, 1);
    only->m_NumGangs = 2;
    only->m_Businesses = districts::Counts{3, 0, 0, 0};

    int gang_misses = 0;
    int business_misses = 0;
    for(int i = 0; i < 200000; ++i) {
        if(mgr.GetRandomRivalWithGangs() != only) ++gang_misses;
        if(mgr.GetRandomRivalWithBusinesses() != only) ++business_misses;
    }
    CHECK(gang_misses == 0);
    CHECK(business_misses == 0);

    // and nobody if there is no candidate
    only->m_NumGangs = 0;
    only->m_Businesses = districts::Counts{};
    CHECK(mgr.GetRandomRivalWithGangs() == nullptr);
    CHECK(mgr.GetRandomRivalWithBusinesses() == nullptr);
}

TEST_CASE("RandomSelector selects uniformly") {
    int items[4] = {0, 1, 2, 3};
    int counts[4] = {0, 0, 0, 0};
    const int N = 200000;
    int nothing = 0;
    for(int i = 0; i < N; ++i) {
        RandomSelector<int> selector;
        for(auto& item : items) selector.process(&item);
        if(!selector.selection()) {
            ++nothing;
            continue;
        }
        ++counts[*selector.selection()];
    }
    CHECK(nothing == 0);
    for(int c : counts) {
        CHECK(c > N / 4 - 2000);
        CHECK(c < N / 4 + 2000);
    }
}
