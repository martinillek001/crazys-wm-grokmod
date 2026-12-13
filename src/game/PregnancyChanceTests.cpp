#include "doctest.h"
#include "IGame.h"
#include "cGameSettings.h"
#include "character/sGirl.h"
#include "character/pregnancy.h"
#include "character/cPlayer.h"
#include "utils/sPercent.h"
#include <memory>
#include <string>

namespace settings {
    extern const char* PREG_CHANCE_PLAYER;
    extern const char* PREG_CHANCE_GIRL;
    extern const char* PREG_CONTRA_FAIL;
}

namespace {
    void ensure_game() {
        if(!g_Game) {
            g_Game = IGame::CreateGame();
            g_Game->NewGame([](std::string) {});
        }
    }

    /// Sets the two chances that determine whether the player gets a girl pregnant. Restores them in the end.
    struct sChanceSettings {
        sChanceSettings(float girl, float player) {
            ensure_game();
            old_girl = g_Game->settings().get_percent(settings::PREG_CHANCE_GIRL);
            old_player = g_Game->settings().get_percent(settings::PREG_CHANCE_PLAYER);
            g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, sPercent(girl));
            g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, sPercent(player));
        }
        ~sChanceSettings() {
            g_Game->settings().set_value(settings::PREG_CHANCE_GIRL, old_girl);
            g_Game->settings().set_value(settings::PREG_CHANCE_PLAYER, old_player);
        }
        sPercent old_girl{0.f};
        sPercent old_player{0.f};
    };

    /// Lets the player have sex with a girl many times and returns the fraction that resulted in a pregnancy.
    double impregnation_rate(double factor, int trials = 10000) {
        sGirl girl(true);
        int pregnancies = 0;
        for (int i = 0; i < trials; ++i) {
            girl.clear_pregnancy();
            girl.m_PregCooldown = 0;
            // calc_pregnancy returns false if she becomes pregnant
            if (!girl.calc_pregnancy(&g_Game->player(), factor, true)) {
                ++pregnancies;
            }
        }
        return double(pregnancies) / trials;
    }
}

TEST_CASE("pregnancy chance calculation") {
    // the chance of the partner is a fraction of the girl's fertility
    CHECK(pregnancy_chance(25, sPercent(0.25f)) == doctest::Approx(6.25));
    CHECK(pregnancy_chance(50, sPercent(0.1f)) == doctest::Approx(5.0));
    CHECK(pregnancy_chance(100, sPercent(1.f)) == doctest::Approx(100.0));

    SUBCASE("a chance of zero stays zero") {
        CHECK(pregnancy_chance(25, sPercent(0.f)) == 0.0);
        CHECK(pregnancy_chance(0, sPercent(0.5f)) == 0.0);
        CHECK(pregnancy_chance(-10, sPercent(0.5f)) == 0.0);
    }
    SUBCASE("factor") {
        CHECK(pregnancy_chance(40, sPercent(0.25f), 0.5) == doctest::Approx(5.0));
        CHECK(pregnancy_chance(40, sPercent(0.25f), 0.0) == 0.0);
        CHECK(pregnancy_chance(40, sPercent(0.25f), 2.0) == doctest::Approx(20.0));
    }
    SUBCASE("never more than 100 percent") {
        CHECK(pregnancy_chance(90, sPercent(1.f), 5.0) == doctest::Approx(100.0));
    }
    SUBCASE("several partners") {
        CHECK(pregnancy_chance(100, sPercent(0.5f), 1.0, 2) == doctest::Approx(75.0));
        CHECK(pregnancy_chance(100, sPercent(0.5f), 1.0, 0) == 0.0);
    }
}

TEST_CASE("the player does not impregnate every girl") {
    SUBCASE("default settings") {
        sChanceSettings settings(0.25f, 0.25f);
        // 25% fertility times 25% player chance
        CHECK(impregnation_rate(1.0) == doctest::Approx(0.0625).epsilon(0.3).scale(0.0));
    }
    SUBCASE("the player chance is respected") {
        sChanceSettings settings(0.5f, 0.1f);
        CHECK(impregnation_rate(1.0) == doctest::Approx(0.05).epsilon(0.3).scale(0.0));
    }
    SUBCASE("player chance of zero") {
        sChanceSettings settings(1.f, 0.f);
        CHECK(impregnation_rate(1.0, 2000) == 0.0);
    }
    SUBCASE("girl chance of zero") {
        sChanceSettings settings(0.f, 1.f);
        CHECK(impregnation_rate(1.0, 2000) == 0.0);
    }
    SUBCASE("factor") {
        sChanceSettings settings(0.5f, 0.25f);
        CHECK(impregnation_rate(0.0, 2000) == 0.0);
        CHECK(impregnation_rate(2.0) == doctest::Approx(0.25).epsilon(0.2).scale(0.0));
    }
    SUBCASE("maximum chances still always result in a pregnancy") {
        sChanceSettings settings(1.f, 1.f);
        CHECK(impregnation_rate(1.0, 1000) == 1.0);
    }
}
