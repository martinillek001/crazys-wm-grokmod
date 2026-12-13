/*
* Copyright 2009, 2010, The Pink Petal Development Team.
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*/

#include "doctest.h"
#include "cRival.h"

namespace {
    /// Adds a rival with the given number of brothels and returns a pointer to it.
    cRival* add_rival(cRivalManager& mgr, int brothels) {
        mgr.CreateRival(/*bribeRate*/ 0, /*extort*/ 0, /*gold*/ 5000, /*bars*/ 0, /*gambHalls*/ 0,
                        /*Girls*/ 8, brothels, /*gangs*/ 3, /*power*/ 0);
        return mgr.GetRivals().back().get();
    }
}

TEST_CASE("GetRandomRivalToSabotage returns nullptr without rivals") {
    cRivalManager mgr;
    REQUIRE(mgr.GetNumRivals() == 0);
    CHECK(mgr.GetRandomRivalToSabotage() == nullptr);
}

TEST_CASE("GetRandomRivalToSabotage returns the only rival") {
    cRivalManager mgr;
    cRival* only = add_rival(mgr, 2);
    CHECK(mgr.GetRandomRivalToSabotage() == only);

    // even a single rival without brothels is still the target (original behaviour)
    cRivalManager mgr2;
    cRival* broke = add_rival(mgr2, 0);
    CHECK(mgr2.GetRandomRivalToSabotage() == broke);
}

TEST_CASE("GetRandomRivalToSabotage picks the rival with the most brothels") {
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

TEST_CASE("GetRandomRivalToSabotage never picks a rival with fewer brothels") {
    cRivalManager mgr;
    cRival* weak   = add_rival(mgr, 0);
    cRival* strong = add_rival(mgr, 4);
    cRival* medium = add_rival(mgr, 3);
    cRival* target = mgr.GetRandomRivalToSabotage();
    CHECK(target == strong);
    CHECK(target != weak);
    CHECK(target != medium);

    // rivals that lost all their brothels but still exist are only targeted if nobody has more
    cRivalManager mgr2;
    cRival* a = add_rival(mgr2, 0);
    cRival* b = add_rival(mgr2, 0);
    CHECK(mgr2.GetRandomRivalToSabotage() == a);
    b->m_NumBrothels = 1;
    CHECK(mgr2.GetRandomRivalToSabotage() == b);
}

TEST_CASE("GetRandomRivalToSabotage is deterministic and keeps the first rival on ties") {
    cRivalManager mgr;
    cRival* first  = add_rival(mgr, 2);
    cRival* second = add_rival(mgr, 6);
    cRival* third  = add_rival(mgr, 6);
    cRival* fourth = add_rival(mgr, 1);
    for (int rep = 0; rep < 100; ++rep) {
        CHECK(mgr.GetRandomRivalToSabotage() == second);
    }
    second->m_NumBrothels = 2;
    third->m_NumBrothels = 2;
    // all equal now: the first rival in the list wins, as in the original implementation
    CHECK(mgr.GetRandomRivalToSabotage() == first);
    (void)fourth;
}
