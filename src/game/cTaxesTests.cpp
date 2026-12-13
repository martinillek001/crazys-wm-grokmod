#include "cTaxes.h"
#include "doctest.h"

TEST_CASE("effective tax rate is reduced by city hall influence") {
    const double rate = 0.06;
    const double min_rate = 0.01;

    CHECK(effective_tax_rate(rate, min_rate, 0) == doctest::Approx(0.06));
    CHECK(effective_tax_rate(rate, min_rate, 19) == doctest::Approx(0.06));
    CHECK(effective_tax_rate(rate, min_rate, 20) == doctest::Approx(0.05));
    CHECK(effective_tax_rate(rate, min_rate, 39) == doctest::Approx(0.05));
    CHECK(effective_tax_rate(rate, min_rate, 40) == doctest::Approx(0.04));
    CHECK(effective_tax_rate(rate, min_rate, 60) == doctest::Approx(0.03));
    CHECK(effective_tax_rate(rate, min_rate, 80) == doctest::Approx(0.02));
    CHECK(effective_tax_rate(rate, min_rate, 100) == doctest::Approx(0.01));
}

TEST_CASE("effective tax rate never drops below the minimum") {
    // 100 influence would subtract 0.05, but the minimum is 0.03
    CHECK(effective_tax_rate(0.06, 0.03, 100) == doctest::Approx(0.03));
    CHECK(effective_tax_rate(0.07, 0.01, 100) == doctest::Approx(0.02));
    // a minimum above the base rate raises the rate only when influence applies (unchanged behaviour)
    CHECK(effective_tax_rate(0.02, 0.03, 20) == doctest::Approx(0.03));
    CHECK(effective_tax_rate(0.02, 0.03, 0) == doctest::Approx(0.02));
}

TEST_CASE("bribery hint is shown only without influence") {
    CHECK(should_suggest_bribing_officials(0));
    CHECK(should_suggest_bribing_officials(-1));
    CHECK_FALSE(should_suggest_bribing_officials(1));
    CHECK_FALSE(should_suggest_bribing_officials(19));
    CHECK_FALSE(should_suggest_bribing_officials(100));
}

TEST_CASE("rival tax rate uses the same fraction scale (hardcoded 6% base, 1% minimum)") {
    // cRival.cpp: effective_tax_rate(0.06, 0.01, rival->m_Influence)
    CHECK(effective_tax_rate(0.06, 0.01, 0) == doctest::Approx(0.06));
    CHECK(effective_tax_rate(0.06, 0.01, 20) == doctest::Approx(0.05));
    CHECK(effective_tax_rate(0.06, 0.01, 60) == doctest::Approx(0.03));
    CHECK(effective_tax_rate(0.06, 0.01, 100) == doctest::Approx(0.01));
    // exactly at the minimum stays at the minimum (old rival code used <= 0.01)
    CHECK(effective_tax_rate(0.06, 0.01, 100) >= 0.01);
}
